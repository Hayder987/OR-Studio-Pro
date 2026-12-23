#include "color/ColorEngine.h"
#include "media/MediaManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>
#include <cmath>

namespace orstudio {

namespace {
float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
}

bool ExtendedColorParams::isIdentity() const {
    return std::abs(exposure) < 1e-4f && std::abs(contrast - 1.0f) < 1e-4f &&
           std::abs(highlights) < 1e-4f && std::abs(shadows) < 1e-4f &&
           std::abs(whites) < 1e-4f && std::abs(blacks) < 1e-4f &&
           std::abs(temperature) < 1e-4f && std::abs(tint) < 1e-4f &&
           std::abs(saturation - 1.0f) < 1e-4f && std::abs(vibrance) < 1e-4f &&
           std::abs(liftR) < 1e-4f && std::abs(liftG) < 1e-4f && std::abs(liftB) < 1e-4f &&
           std::abs(gammaR) < 1e-4f && std::abs(gammaG) < 1e-4f && std::abs(gammaB) < 1e-4f &&
           std::abs(gainR) < 1e-4f && std::abs(gainG) < 1e-4f && std::abs(gainB) < 1e-4f &&
           std::abs(opacity - 1.0f) < 1e-4f;
}

std::array<float, 3> CubeLut3D::sampleTrilinear(float r, float g, float b) const {
    if (!isValid()) return {r, g, b};
    const float nr = clamp01((r - domainMin[0]) / std::max(1e-5f, domainMax[0] - domainMin[0]));
    const float ng = clamp01((g - domainMin[1]) / std::max(1e-5f, domainMax[1] - domainMin[1]));
    const float nb = clamp01((b - domainMin[2]) / std::max(1e-5f, domainMax[2] - domainMin[2]));

    const float maxIdx = static_cast<float>(size - 1);
    const float rf = nr * maxIdx;
    const float gf = ng * maxIdx;
    const float bf = nb * maxIdx;
    const int r0 = std::min(static_cast<int>(rf), size - 2);
    const int g0 = std::min(static_cast<int>(gf), size - 2);
    const int b0 = std::min(static_cast<int>(bf), size - 2);
    const float dr = rf - r0;
    const float dg = gf - g0;
    const float db = bf - b0;

    auto at = [this](int ri, int gi, int bi) -> const float* {
        const size_t idx = (static_cast<size_t>(bi) * size * size + static_cast<size_t>(gi) * size + static_cast<size_t>(ri)) * 3;
        return &rgb[idx];
    };

    std::array<float, 3> out{0.0f, 0.0f, 0.0f};
    for (int ch = 0; ch < 3; ++ch) {
        const float c000 = at(r0, g0, b0)[ch];
        const float c100 = at(r0 + 1, g0, b0)[ch];
        const float c010 = at(r0, g0 + 1, b0)[ch];
        const float c110 = at(r0 + 1, g0 + 1, b0)[ch];
        const float c001 = at(r0, g0, b0 + 1)[ch];
        const float c101 = at(r0 + 1, g0, b0 + 1)[ch];
        const float c011 = at(r0, g0 + 1, b0 + 1)[ch];
        const float c111 = at(r0 + 1, g0 + 1, b0 + 1)[ch];

        const float c00 = c000 + (c100 - c000) * dr;
        const float c10 = c010 + (c110 - c010) * dr;
        const float c01 = c001 + (c101 - c001) * dr;
        const float c11 = c011 + (c111 - c011) * dr;
        const float c0 = c00 + (c10 - c00) * dg;
        const float c1 = c01 + (c11 - c01) * dg;
        out[ch] = clamp01(c0 + (c1 - c0) * db);
    }
    return out;
}

ColorEngine::ColorEngine(QObject* parent) : QObject(parent) {}

CubeLut3D ColorEngine::parseCubeText(const QString& text, QString* errorOut) {
    CubeLut3D lut;
    const QStringList lines = text.split(QRegularExpression(QStringLiteral("\\r?\\n")));
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        if (line.startsWith(QStringLiteral("TITLE"), Qt::CaseInsensitive)) {
            QString t = line.mid(5).trimmed();
            if (t.startsWith(QLatin1Char('"')) && t.endsWith(QLatin1Char('"')) && t.size() >= 2) {
                t = t.mid(1, t.size() - 2);
            }
            lut.title = t;
            continue;
        }
        if (line.startsWith(QStringLiteral("LUT_3D_SIZE"), Qt::CaseInsensitive)) {
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 2) lut.size = parts[1].toInt();
            continue;
        }
        if (line.startsWith(QStringLiteral("DOMAIN_MIN"), Qt::CaseInsensitive)) {
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 4) {
                lut.domainMin = {parts[1].toFloat(), parts[2].toFloat(), parts[3].toFloat()};
            }
            continue;
        }
        if (line.startsWith(QStringLiteral("DOMAIN_MAX"), Qt::CaseInsensitive)) {
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 4) {
                lut.domainMax = {parts[1].toFloat(), parts[2].toFloat(), parts[3].toFloat()};
            }
            continue;
        }
        if (line.startsWith(QStringLiteral("LUT_1D_SIZE"), Qt::CaseInsensitive)) {
            if (errorOut) *errorOut = QStringLiteral("Only 3D .cube LUTs are supported");
            return {};
        }
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() == 3) {
            bool okR = false, okG = false, okB = false;
            const float r = parts[0].toFloat(&okR);
            const float g = parts[1].toFloat(&okG);
            const float b = parts[2].toFloat(&okB);
            if (okR && okG && okB) {
                lut.rgb.push_back(r);
                lut.rgb.push_back(g);
                lut.rgb.push_back(b);
            }
        }
    }
    if (!lut.isValid()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Invalid 3D LUT (size=%1, values=%2)")
                            .arg(lut.size).arg(static_cast<int>(lut.rgb.size() / 3));
        }
        return {};
    }
    return lut;
}

CubeLut3D ColorEngine::parseCubeFile(const QString& filePath, QString* errorOut) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorOut) *errorOut = QStringLiteral("Cannot open LUT file: %1").arg(filePath);
        return {};
    }
    return parseCubeText(QString::fromUtf8(f.readAll()), errorOut);
}

bool ColorEngine::saveCubeFile(const QString& filePath, const CubeLut3D& lut, QString* errorOut) {
    if (!lut.isValid()) {
        if (errorOut) *errorOut = QStringLiteral("Cannot save invalid 3D LUT");
        return false;
    }
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (errorOut) *errorOut = QStringLiteral("Cannot write LUT file: %1").arg(filePath);
        return false;
    }
    QTextStream out(&f);
    out << "# Generated by OR Studio Pro\n";
    out << "TITLE \"" << (lut.title.isEmpty() ? QStringLiteral("OR Studio Pro LUT") : lut.title) << "\"\n";
    out << "LUT_3D_SIZE " << lut.size << "\n";
    out << "DOMAIN_MIN " << lut.domainMin[0] << " " << lut.domainMin[1] << " " << lut.domainMin[2] << "\n";
    out << "DOMAIN_MAX " << lut.domainMax[0] << " " << lut.domainMax[1] << " " << lut.domainMax[2] << "\n\n";
    const size_t count = static_cast<size_t>(lut.size) * lut.size * lut.size;
    for (size_t i = 0; i < count; ++i) {
        out << QString::number(lut.rgb[i * 3 + 0], 'f', 6) << ' '
            << QString::number(lut.rgb[i * 3 + 1], 'f', 6) << ' '
            << QString::number(lut.rgb[i * 3 + 2], 'f', 6) << '\n';
    }
    return true;
}

CubeLut3D ColorEngine::generatePresetLut(const QString& presetId, int size) {
    CubeLut3D lut;
    lut.size = std::clamp(size, 2, 33);
    lut.title = presetId;
    lut.rgb.reserve(static_cast<size_t>(lut.size) * lut.size * lut.size * 3);

    const float denom = static_cast<float>(lut.size - 1);
    for (int bi = 0; bi < lut.size; ++bi) {
        for (int gi = 0; gi < lut.size; ++gi) {
            for (int ri = 0; ri < lut.size; ++ri) {
                float r = ri / denom;
                float g = gi / denom;
                float b = bi / denom;
                const float luma = r * 0.2126f + g * 0.7152f + b * 0.0722f;

                if (presetId == QStringLiteral("teal_orange")) {
                    const float sh = clamp01(1.0f - luma * 1.6f);
                    const float hi = clamp01((luma - 0.35f) * 1.6f);
                    r = clamp01((r - 0.5f) * 1.12f + 0.5f + hi * 0.09f - sh * 0.05f);
                    g = clamp01((g - 0.5f) * 1.08f + 0.5f + sh * 0.02f);
                    b = clamp01((b - 0.5f) * 1.10f + 0.5f + sh * 0.11f - hi * 0.07f);
                } else if (presetId == QStringLiteral("cinematic_warm")) {
                    r = clamp01(std::pow(r, 0.94f) * 1.06f);
                    g = clamp01(std::pow(g, 0.98f) * 1.01f);
                    b = clamp01(std::pow(b, 1.06f) * 0.92f);
                } else if (presetId == QStringLiteral("noir_bw")) {
                    const float c = clamp01((luma - 0.5f) * 1.38f + 0.5f);
                    r = g = b = c;
                } else if (presetId == QStringLiteral("faded_film")) {
                    r = clamp01(0.06f + r * 0.88f);
                    g = clamp01(0.05f + g * 0.86f);
                    b = clamp01(0.08f + b * 0.80f);
                }
                lut.rgb.push_back(r);
                lut.rgb.push_back(g);
                lut.rgb.push_back(b);
            }
        }
    }
    return lut;
}

QImage ColorEngine::applyGradeAndLutCpu(const QImage& input, const ExtendedColorParams& p,
                                         const CubeLut3D* lut) {
    if (input.isNull()) return {};
    const bool hasLut = (lut && lut->isValid());
    if (p.isIdentity() && !hasLut) return input;

    QImage img = input.convertToFormat(QImage::Format_RGBA8888);
    const float expMult = std::pow(2.0f, p.exposure);
    const int w = img.width();
    const int h = img.height();

    for (int y = 0; y < h; ++y) {
        auto* row = img.scanLine(y);
        for (int x = 0; x < w; ++x) {
            float r = (row[x * 4 + 0] / 255.0f) * expMult;
            float g = (row[x * 4 + 1] / 255.0f) * expMult;
            float b = (row[x * 4 + 2] / 255.0f) * expMult;
            const float a = row[x * 4 + 3] / 255.0f;

            // Contrast
            r = (r - 0.5f) * p.contrast + 0.5f;
            g = (g - 0.5f) * p.contrast + 0.5f;
            b = (b - 0.5f) * p.contrast + 0.5f;

            // Tonal regions
            float luma = r * 0.2126f + g * 0.7152f + b * 0.0722f;
            const float shMask = clamp01(1.0f - luma * 2.0f);
            const float hiMask = clamp01((luma - 0.5f) * 2.0f);
            const float blkMask = clamp01(1.0f - luma * 4.0f);
            const float whtMask = clamp01((luma - 0.75f) * 4.0f);
            const float toneDelta = shMask * p.shadows * 0.25f + hiMask * p.highlights * 0.25f
                                    + blkMask * p.blacks * 0.20f + whtMask * p.whites * 0.20f;
            r += toneDelta + p.temperature * 0.12f;
            g += toneDelta + p.tint * 0.09f;
            b += toneDelta - p.temperature * 0.12f - p.tint * 0.04f;

            // Lift / Gamma / Gain wheels
            r = clamp01(r + p.liftR * shMask * 0.3f + p.gainR * hiMask * 0.3f);
            g = clamp01(g + p.liftG * shMask * 0.3f + p.gainG * hiMask * 0.3f);
            b = clamp01(b + p.liftB * shMask * 0.3f + p.gainB * hiMask * 0.3f);
            const float gmR = std::max(0.25f, 1.0f - p.gammaR * 0.6f);
            const float gmG = std::max(0.25f, 1.0f - p.gammaG * 0.6f);
            const float gmB = std::max(0.25f, 1.0f - p.gammaB * 0.6f);
            r = std::pow(clamp01(r), gmR);
            g = std::pow(clamp01(g), gmG);
            b = std::pow(clamp01(b), gmB);

            // Saturation & vibrance
            luma = r * 0.2126f + g * 0.7152f + b * 0.0722f;
            const float maxC = std::max({r, g, b});
            const float minC = std::min({r, g, b});
            const float curSat = maxC - minC;
            const float vibScale = 1.0f + p.vibrance * (1.0f - curSat);
            const float satMult = p.saturation * std::max(0.0f, vibScale);
            r = clamp01(luma + (r - luma) * satMult);
            g = clamp01(luma + (g - luma) * satMult);
            b = clamp01(luma + (b - luma) * satMult);

            // Optional 3D LUT pass
            if (hasLut) {
                const auto mapped = lut->sampleTrilinear(r, g, b);
                r = mapped[0];
                g = mapped[1];
                b = mapped[2];
            }

            row[x * 4 + 0] = static_cast<uchar>(clamp01(r) * 255.0f + 0.5f);
            row[x * 4 + 1] = static_cast<uchar>(clamp01(g) * 255.0f + 0.5f);
            row[x * 4 + 2] = static_cast<uchar>(clamp01(b) * 255.0f + 0.5f);
            row[x * 4 + 3] = static_cast<uchar>(clamp01(a * p.opacity) * 255.0f + 0.5f);
        }
    }
    return img;
}

QVariantMap ColorEngine::computeScopes(const QImage& input) {
    QVariantMap result;
    if (input.isNull()) return result;

    const QImage img = input.scaled(128, 72, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                            .convertToFormat(QImage::Format_RGBA8888);
    constexpr int kBins = 64;
    constexpr int kWfCols = 64;
    constexpr int kWfRows = 24;
    std::array<int, kBins> histR{}, histG{}, histB{}, histL{};
    std::vector<int> wfL(kWfCols * kWfRows, 0);
    std::vector<int> pR(kWfCols * kWfRows, 0), pG(kWfCols * kWfRows, 0), pB(kWfCols * kWfRows, 0);
    QVariantList vecPts;

    const int w = img.width();
    const int h = img.height();
    for (int y = 0; y < h; ++y) {
        const auto* row = img.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const int r = row[x * 4 + 0];
            const int g = row[x * 4 + 1];
            const int b = row[x * 4 + 2];
            const int l = std::clamp(static_cast<int>(0.2126 * r + 0.7152 * g + 0.0722 * b), 0, 255);
            ++histR[r * (kBins - 1) / 255];
            ++histG[g * (kBins - 1) / 255];
            ++histB[b * (kBins - 1) / 255];
            ++histL[l * (kBins - 1) / 255];

            const int col = (x * kWfCols) / w;
            const int rl = (l * (kWfRows - 1)) / 255;
            ++wfL[rl * kWfCols + col];
            ++pR[((r * (kWfRows - 1)) / 255) * kWfCols + col];
            ++pG[((g * (kWfRows - 1)) / 255) * kWfCols + col];
            ++pB[((b * (kWfRows - 1)) / 255) * kWfCols + col];

            if ((x % 4 == 0) && (y % 4 == 0)) {
                const double rf = r / 255.0, gf = g / 255.0, bf = b / 255.0;
                const double cb = (-0.168736 * rf - 0.331264 * gf + 0.5 * bf) * 2.0;
                const double cr = (0.5 * rf - 0.418688 * gf - 0.081312 * bf) * 2.0;
                vecPts.append(QVariantList{cb, cr});
            }
        }
    }

    auto normHist = [](const std::array<int, kBins>& arr) {
        int mx = 1;
        for (int v : arr) mx = std::max(mx, v);
        QVariantList out;
        out.reserve(kBins);
        for (int v : arr) out.append(static_cast<double>(v) / mx);
        return out;
    };
    auto normGrid = [](const std::vector<int>& grid) {
        int mx = 1;
        for (int v : grid) mx = std::max(mx, v);
        QVariantList out;
        out.reserve(static_cast<int>(grid.size()));
        for (int v : grid) out.append(std::min(1.0, std::sqrt(static_cast<double>(v) / mx)));
        return out;
    };

    result.insert(QStringLiteral("histR"), normHist(histR));
    result.insert(QStringLiteral("histG"), normHist(histG));
    result.insert(QStringLiteral("histB"), normHist(histB));
    result.insert(QStringLiteral("histL"), normHist(histL));
    result.insert(QStringLiteral("wfCols"), kWfCols);
    result.insert(QStringLiteral("wfRows"), kWfRows);
    result.insert(QStringLiteral("waveform"), normGrid(wfL));
    result.insert(QStringLiteral("paradeR"), normGrid(pR));
    result.insert(QStringLiteral("paradeG"), normGrid(pG));
    result.insert(QStringLiteral("paradeB"), normGrid(pB));
    result.insert(QStringLiteral("vectorscope"), vecPts);
    return result;
}

QVariantList ColorEngine::presetLutsVariant() const {
    return {
        QVariantMap{{QStringLiteral("id"), QStringLiteral("teal_orange")}, {QStringLiteral("name"), QStringLiteral("Teal & Orange")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("cinematic_warm")}, {QStringLiteral("name"), QStringLiteral("Cinematic Warm")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("noir_bw")}, {QStringLiteral("name"), QStringLiteral("Noir B&W")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("faded_film")}, {QStringLiteral("name"), QStringLiteral("Faded Film")}}
    };
}

QString ColorEngine::exportPresetLut(const QString& presetId, const QString& destPath) {
    const CubeLut3D lut = generatePresetLut(presetId, 17);
    QString outPath = destPath;
    if (outPath.isEmpty()) {
        const QString lutDir = MediaManager::cacheBaseDir() + QStringLiteral("/luts");
        QDir().mkpath(lutDir);
        outPath = lutDir + QStringLiteral("/%1.cube").arg(presetId);
    }
    if (!saveCubeFile(outPath, lut)) return {};
    return outPath;
}

bool ColorEngine::validateCubeFile(const QString& filePath) {
    return parseCubeFile(filePath).isValid();
}

QVariantMap ColorEngine::computeScopesFromFile(const QString& imagePath) {
    if (imagePath.isEmpty() || !QFileInfo::exists(imagePath)) return {};
    QImage img(imagePath);
    if (img.isNull()) return {};
    return computeScopes(img);
}

QVariantMap ColorEngine::extractLutMeta(const QString& filePath) {
    QString err;
    const CubeLut3D lut = parseCubeFile(filePath, &err);
    if (!lut.isValid()) return {{QStringLiteral("valid"), false}, {QStringLiteral("error"), err}};
    return {
        {QStringLiteral("valid"), true},
        {QStringLiteral("title"), lut.title},
        {QStringLiteral("size"), lut.size},
        {QStringLiteral("path"), filePath}
    };
}

} // namespace orstudio
