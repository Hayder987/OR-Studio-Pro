#include "export/ExportEngine.h"
#include "audio/AudioEngine.h"
#include "core/Logger.h"
#include "core/RationalTime.h"
#include "effects/EffectRegistry.h"
#include "media/MediaManager.h"
#include "motion/SubtitleCodec.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace orstudio {

QVariantMap ExportJobSpec::toVariantMap() const {
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("title"), title},
        {QStringLiteral("outputPath"), outputPath},
        {QStringLiteral("container"), container},
        {QStringLiteral("videoEncoder"), videoEncoder},
        {QStringLiteral("audioCodec"), audioCodec},
        {QStringLiteral("width"), width},
        {QStringLiteral("height"), height},
        {QStringLiteral("fpsNum"), fpsNum},
        {QStringLiteral("fpsDen"), fpsDen},
        {QStringLiteral("crf"), crf},
        {QStringLiteral("useCrf"), useCrf},
        {QStringLiteral("videoBitrateKbps"), videoBitrateKbps},
        {QStringLiteral("status"), status},
        {QStringLiteral("progress"), progress},
        {QStringLiteral("fps"), fps},
        {QStringLiteral("speedText"), speedText},
        {QStringLiteral("etaText"), etaText},
        {QStringLiteral("errorText"), errorText},
        {QStringLiteral("outputSizeMB"), outputBytes / (1024.0 * 1024.0)},
        {QStringLiteral("verifyInfo"), verifyInfo}
    };
}

ExportEngine::ExportEngine(TimelineModel* timeline, ProjectModel* project,
                           QString ffmpegPath, QString ffprobePath, QObject* parent)
    : QObject(parent)
    , m_timeline(timeline)
    , m_project(project)
    , m_ffmpegPath(std::move(ffmpegPath))
    , m_ffprobePath(std::move(ffprobePath)) {
    probeEncoders();
}

ExportEngine::~ExportEngine() {
    if (m_activeProcess) {
        m_activeProcess->disconnect(this);
        if (m_activeProcess->state() != QProcess::NotRunning) {
            m_activeProcess->kill();
            m_activeProcess->waitForFinished(2000);
        }
        delete m_activeProcess;
        m_activeProcess = nullptr;
    }
}

QString ExportEngine::escapeFilterPath(const QString& path) {
    QString s = QDir::fromNativeSeparators(path);
    s.replace(QLatin1Char(':'), QStringLiteral("\\:"));
    s.replace(QLatin1Char('\''), QStringLiteral("\\'"));
    return s;
}

bool ExportEngine::verifyHardwareEncoder(const QString& encoderId) const {
    if (m_ffmpegPath.isEmpty()) return false;
    QProcess p;
    p.start(m_ffmpegPath, {
        QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-f"), QStringLiteral("lavfi"),
        QStringLiteral("-i"), QStringLiteral("testsrc=duration=0.2:size=320x240:rate=30"),
        QStringLiteral("-frames:v"), QStringLiteral("2"),
        QStringLiteral("-c:v"), encoderId,
        QStringLiteral("-f"), QStringLiteral("null"),
        QStringLiteral("-")
    });
    if (!p.waitForFinished(4000)) {
        p.kill();
        p.waitForFinished(500);
        return false;
    }
    return p.exitCode() == 0;
}

void ExportEngine::probeEncoders() {
    m_videoEncoders.clear();
    m_audioCodecs.clear();
    if (m_ffmpegPath.isEmpty()) {
        emit encodersChanged();
        return;
    }

    QProcess p;
    p.start(m_ffmpegPath, {QStringLiteral("-hide_banner"), QStringLiteral("-encoders")});
    if (!p.waitForFinished(8000)) {
        emit encodersChanged();
        return;
    }
    const QString out = QString::fromUtf8(p.readAllStandardOutput());

    const QList<QPair<QString, QString>> vCandidates = {
        {QStringLiteral("libx264"), QStringLiteral("H.264 (CPU x264)")},
        {QStringLiteral("h264_amf"), QStringLiteral("H.264 (AMD AMF GPU)")},
        {QStringLiteral("h264_nvenc"), QStringLiteral("H.264 (NVIDIA NVENC)")},
        {QStringLiteral("h264_mf"), QStringLiteral("H.264 (MediaFoundation)")},
        {QStringLiteral("libx265"), QStringLiteral("HEVC H.265 (CPU x265)")},
        {QStringLiteral("hevc_amf"), QStringLiteral("HEVC H.265 (AMD AMF GPU)")},
        {QStringLiteral("hevc_nvenc"), QStringLiteral("HEVC H.265 (NVIDIA NVENC)")},
        {QStringLiteral("libsvtav1"), QStringLiteral("AV1 (SVT-AV1 CPU)")},
        {QStringLiteral("libvpx-vp9"), QStringLiteral("VP9 (WebM)")},
        {QStringLiteral("prores_ks"), QStringLiteral("Apple ProRes 422")},
        {QStringLiteral("dnxhd"), QStringLiteral("DNxHR / DNxHD")}
    };
    for (const auto& [id, label] : vCandidates) {
        if (!out.contains(QStringLiteral(" %1 ").arg(id))) continue;
        const bool isHw = id.contains(QStringLiteral("_amf")) || id.contains(QStringLiteral("_nvenc")) || id.contains(QStringLiteral("_mf"));
        if (isHw && !verifyHardwareEncoder(id)) {
            Logger::info(QStringLiteral("export"),
                         QStringLiteral("Hardware encoder '%1' listed by FFmpeg but unavailable on this GPU/driver - skipped").arg(id));
            continue;
        }
        m_videoEncoders.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("label"), label},
            {QStringLiteral("hardware"), isHw}
        });
    }

    const QList<QPair<QString, QString>> aCandidates = {
        {QStringLiteral("aac"), QStringLiteral("AAC (Stereo)")},
        {QStringLiteral("libmp3lame"), QStringLiteral("MP3 (LAME)")},
        {QStringLiteral("libopus"), QStringLiteral("Opus (WebM / MKV)")},
        {QStringLiteral("flac"), QStringLiteral("FLAC (Lossless)")},
        {QStringLiteral("pcm_s16le"), QStringLiteral("PCM 16-bit (WAV/MOV)")}
    };
    for (const auto& [id, label] : aCandidates) {
        if (out.contains(QStringLiteral(" %1 ").arg(id))) {
            m_audioCodecs.append(QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("label"), label}});
        }
    }

    Logger::info(QStringLiteral("export"),
                 QStringLiteral("Encoder probe: %1 verified video, %2 audio").arg(m_videoEncoders.size()).arg(m_audioCodecs.size()));
    emit encodersChanged();
}

QVariantList ExportEngine::presetsVariant() const {
    return {
        QVariantMap{{QStringLiteral("id"), QStringLiteral("yt_1080p")}, {QStringLiteral("name"), QStringLiteral("YouTube 1080p H.264")},
                    {QStringLiteral("container"), QStringLiteral("mp4")}, {QStringLiteral("encoder"), QStringLiteral("libx264")},
                    {QStringLiteral("width"), 1920}, {QStringLiteral("height"), 1080}, {QStringLiteral("fpsNum"), 30}, {QStringLiteral("crf"), 19}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("yt_4k")}, {QStringLiteral("name"), QStringLiteral("YouTube 4K H.264")},
                    {QStringLiteral("container"), QStringLiteral("mp4")}, {QStringLiteral("encoder"), QStringLiteral("libx264")},
                    {QStringLiteral("width"), 3840}, {QStringLiteral("height"), 2160}, {QStringLiteral("fpsNum"), 30}, {QStringLiteral("crf"), 18}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("reels_916")}, {QStringLiteral("name"), QStringLiteral("Shorts / Reels 9:16")},
                    {QStringLiteral("container"), QStringLiteral("mp4")}, {QStringLiteral("encoder"), QStringLiteral("libx264")},
                    {QStringLiteral("width"), 1080}, {QStringLiteral("height"), 1920}, {QStringLiteral("fpsNum"), 30}, {QStringLiteral("crf"), 20}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("draft_720p")}, {QStringLiteral("name"), QStringLiteral("Fast 720p Draft")},
                    {QStringLiteral("container"), QStringLiteral("mp4")}, {QStringLiteral("encoder"), QStringLiteral("libx264")},
                    {QStringLiteral("width"), 1280}, {QStringLiteral("height"), 720}, {QStringLiteral("fpsNum"), 30}, {QStringLiteral("crf"), 24}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("prores_mov")}, {QStringLiteral("name"), QStringLiteral("Master ProRes 422")},
                    {QStringLiteral("container"), QStringLiteral("mov")}, {QStringLiteral("encoder"), QStringLiteral("prores_ks")},
                    {QStringLiteral("width"), 1920}, {QStringLiteral("height"), 1080}, {QStringLiteral("fpsNum"), 30}, {QStringLiteral("crf"), 0}}
    };
}

QVariantList ExportEngine::jobsVariant() const {
    QVariantList out;
    for (const auto& j : m_jobs) out.append(j.toVariantMap());
    return out;
}

QString ExportEngine::statusSummary() const {
    if (m_activeJobIdx >= 0 && m_activeJobIdx < m_jobs.size()) {
        const auto& j = m_jobs[m_activeJobIdx];
        return QStringLiteral("Rendering %1 (%2%)").arg(j.title).arg(std::round(j.progress * 100.0));
    }
    return m_jobs.isEmpty() ? QStringLiteral("Idle") : QStringLiteral("%1 job(s) in queue").arg(m_jobs.size());
}

QString ExportEngine::defaultOutputDir() const {
    QString d = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if (d.isEmpty()) d = QDir::homePath();
    return QDir::fromNativeSeparators(d);
}

QStringList ExportEngine::buildFfmpegArgs(const ExportJobSpec& job, double* outDurationSec,
                                          QString* outTempSrt) const {
    if (!m_timeline) return {};
    const auto& tracks = m_timeline->rawTracks();

    int64_t contentEnd = 0;
    for (const auto& t : tracks) {
        for (const auto& c : t.clips) {
            if (!c.disabled) contentEnd = std::max(contentEnd, c.startTicks + c.durationTicks);
        }
    }
    const int64_t rangeStart = (job.useInOutRange && m_timeline->inPointTicks() >= 0) ? m_timeline->inPointTicks() : 0;
    const int64_t rangeEnd = (job.useInOutRange && m_timeline->outPointTicks() > rangeStart)
                                 ? m_timeline->outPointTicks()
                                 : std::max<int64_t>(RationalTime::kTicksPerSecond, contentEnd);
    const double totalDur = std::max(0.5, static_cast<double>(rangeEnd - rangeStart) / RationalTime::kTicksPerSecond);
    if (outDurationSec) *outDurationSec = totalDur;

    const double fps = static_cast<double>(std::max(1, job.fpsNum)) / std::max(1, job.fpsDen);
    const int outW = std::max(64, (job.width / 2) * 2);
    const int outH = std::max(64, (job.height / 2) * 2);

    struct InputItem {
        ClipItem clip;
        TrackItem track;
        bool isImage = false;
        bool hasAudio = false;
        double startSec = 0.0;
        double durSec = 0.0;
        double srcInSec = 0.0;
        int inputIdx = 0;
    };

    QList<InputItem> visualInputs;
    QList<InputItem> audioInputs;
    QList<SubtitleCue> subCues;
    bool anySolo = false;
    for (const auto& t : tracks) if (t.solo) anySolo = true;

    // Bottom-to-top track iteration for proper overlay compositing
    for (int ti = tracks.size() - 1; ti >= 0; --ti) {
        const auto& t = tracks[ti];
        for (const auto& c : t.clips) {
            if (c.disabled) continue;
            const int64_t cEnd = c.startTicks + c.durationTicks;
            if (cEnd <= rangeStart || c.startTicks >= rangeEnd) continue;

            if (t.kind == TrackKind::Text || t.kind == TrackKind::Subtitle) {
                if (t.kind == TrackKind::Subtitle && job.burnSubtitles && !c.textContent.trimmed().isEmpty()) {
                    const int64_t sMs = std::max<int64_t>(0, ((c.startTicks - rangeStart) * 1000LL) / RationalTime::kTicksPerSecond);
                    const int64_t eMs = std::max<int64_t>(sMs + 200, ((std::min(cEnd, rangeEnd) - rangeStart) * 1000LL) / RationalTime::kTicksPerSecond);
                    subCues.append(SubtitleCue{0, sMs, eMs, c.textContent});
                } else if (t.kind == TrackKind::Text && t.visible && !c.textContent.trimmed().isEmpty()) {
                    // Render styled editable text template as high-DPI transparent PNG overlay!
                    const QString tmpDir = MediaManager::cacheBaseDir() + QStringLiteral("/export_tmp");
                    QDir().mkpath(tmpDir);
                    const QString txtPng = tmpDir + QStringLiteral("/txt_%1.png").arg(c.id);
                    const QString rendered = SubtitleCodec::renderStyledTextPng(c, outW, outH, txtPng, -1.0);
                    if (!rendered.isEmpty()) {
                        ClipItem copy = c;
                        copy.sourcePath = rendered;
                        copy.scale = 1.0; copy.posX = 0.0; copy.posY = 0.0; copy.rotation = 0.0;
                        const int64_t clippedStart = std::max(c.startTicks, rangeStart);
                        const int64_t clippedEnd = std::min(cEnd, rangeEnd);
                        const double stSec = static_cast<double>(clippedStart - rangeStart) / RationalTime::kTicksPerSecond;
                        const double dSec = static_cast<double>(clippedEnd - clippedStart) / RationalTime::kTicksPerSecond;
                        visualInputs.append(InputItem{copy, t, true, false, stSec, dSec, 0.0, 0});
                    }
                }
                continue;
            }

            if (c.sourcePath.isEmpty() || !QFileInfo::exists(c.sourcePath)) continue;

            const int64_t clippedStart = std::max(c.startTicks, rangeStart);
            const int64_t clippedEnd = std::min(cEnd, rangeEnd);
            const double stSec = static_cast<double>(clippedStart - rangeStart) / RationalTime::kTicksPerSecond;
            const double dSec = static_cast<double>(clippedEnd - clippedStart) / RationalTime::kTicksPerSecond;
            const double offsetInClip = static_cast<double>(clippedStart - c.startTicks) / RationalTime::kTicksPerSecond;
            const double srcIn = (static_cast<double>(c.sourceInTicks) / RationalTime::kTicksPerSecond) + offsetInClip * c.speed;

            if (t.kind == TrackKind::Audio) {
                if (!t.muted && (!anySolo || t.solo)) {
                    audioInputs.append(InputItem{c, t, false, true, stSec, dSec, srcIn, 0});
                }
            } else if (t.visible) {
                const bool isImg = (c.kind == QStringLiteral("image") || c.kind == QStringLiteral("sticker"));
                const bool isSvg = c.sourcePath.toLower().endsWith(QStringLiteral(".svg"));
                ClipItem renderClip = c;
                if (isSvg) {
                    SubtitleCodec sc;
                    const QString pngPath = sc.rasterizeStickerPng(c.sourcePath, 512, 512);
                    if (pngPath.isEmpty()) continue;
                    renderClip.sourcePath = pngPath;
                }
                visualInputs.append(InputItem{renderClip, t, isImg, false, stSec, dSec, srcIn, 0});
                if (!isImg && !t.muted && (!anySolo || t.solo)) {
                    const QString probeAudio = m_project ? m_project->findMediaByPath(c.sourcePath).value(QStringLiteral("audioCodec")).toString() : QString();
                    if (!probeAudio.isEmpty() && c.linkedClipId.isEmpty()) {
                        audioInputs.append(InputItem{c, t, false, true, stSec, dSec, srcIn, 0});
                    }
                }
            }
        }
    }

    QStringList args = {QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                        QStringLiteral("-progress"), QStringLiteral("pipe:1"), QStringLiteral("-nostats")};

    int nextIdx = 0;
    for (auto& v : visualInputs) {
        v.inputIdx = nextIdx++;
        if (v.isImage) {
            args << QStringLiteral("-loop") << QStringLiteral("1")
                 << QStringLiteral("-t") << QString::number(v.durSec, 'f', 3)
                 << QStringLiteral("-i") << v.clip.sourcePath;
        } else {
            args << QStringLiteral("-ss") << QString::number(std::max(0.0, v.srcInSec), 'f', 3)
                 << QStringLiteral("-t") << QString::number(std::max(0.1, v.durSec * v.clip.speed), 'f', 3)
                 << QStringLiteral("-i") << v.clip.sourcePath;
        }
    }
    for (auto& a : audioInputs) {
        a.inputIdx = nextIdx++;
        args << QStringLiteral("-ss") << QString::number(std::max(0.0, a.srcInSec), 'f', 3)
             << QStringLiteral("-t") << QString::number(std::max(0.1, a.durSec * a.clip.speed), 'f', 3)
             << QStringLiteral("-i") << a.clip.sourcePath;
    }

    // Register optional mask PNG inputs for clips with shape masks
    QHash<int, int> maskInputIdxByVisual;
    for (int i = 0; i < visualInputs.size(); ++i) {
        const auto& v = visualInputs[i];
        if (v.clip.maskShape != QStringLiteral("none") && !v.clip.maskShape.isEmpty()) {
            const QString tmpDir = MediaManager::cacheBaseDir() + QStringLiteral("/export_tmp");
            QDir().mkpath(tmpDir);
            const QString maskPng = tmpDir + QStringLiteral("/mask_%1.png").arg(v.clip.id);
            const int mw = std::max(64, (static_cast<int>(std::llround(outW * v.clip.scale)) / 2) * 2);
            const int mh = std::max(64, (static_cast<int>(std::llround(outH * v.clip.scale)) / 2) * 2);
            if (!SubtitleCodec::renderMaskAlphaPng(v.clip, mw, mh, maskPng).isEmpty()) {
                maskInputIdxByVisual.insert(i, nextIdx++);
                args << QStringLiteral("-loop") << QStringLiteral("1")
                     << QStringLiteral("-t") << QString::number(v.durSec, 'f', 3)
                     << QStringLiteral("-i") << maskPng;
            }
        }
    }

    // Build filter_complex graph
    QStringList fc;
    fc << QStringLiteral("color=c=black:s=%1x%2:r=%3:d=%4[base0]")
              .arg(outW).arg(outH).arg(fps, 0, 'f', 3).arg(totalDur, 0, 'f', 3);

    QString lastV = QStringLiteral("base0");
    for (int i = 0; i < visualInputs.size(); ++i) {
        const auto& v = visualInputs[i];
        QStringList vf;
        const int scaledW = std::max(16, (static_cast<int>(std::llround(outW * v.clip.scale)) / 2) * 2);
        const int scaledH = std::max(16, (static_cast<int>(std::llround(outH * v.clip.scale)) / 2) * 2);
        // Optional crop
        if (v.clip.cropLeft > 0.005 || v.clip.cropRight > 0.005 || v.clip.cropTop > 0.005 || v.clip.cropBottom > 0.005) {
            const double wFrac = std::clamp(1.0 - v.clip.cropLeft - v.clip.cropRight, 0.1, 1.0);
            const double hFrac = std::clamp(1.0 - v.clip.cropTop - v.clip.cropBottom, 0.1, 1.0);
            vf << QStringLiteral("crop=iw*%1:ih*%2:iw*%3:ih*%4")
                      .arg(wFrac, 0, 'f', 3).arg(hFrac, 0, 'f', 3)
                      .arg(v.clip.cropLeft, 0, 'f', 3).arg(v.clip.cropTop, 0, 'f', 3);
        }
        const QString aspectRule = (v.clip.fitMode == QStringLiteral("fill"))
                                       ? QStringLiteral("increase")
                                       : ((v.clip.fitMode == QStringLiteral("stretch")) ? QStringLiteral("disable") : QStringLiteral("decrease"));
        vf << QStringLiteral("scale=%1:%2:force_original_aspect_ratio=%3").arg(scaledW).arg(scaledH).arg(aspectRule);
        if (v.clip.fitMode == QStringLiteral("fill")) {
            vf << QStringLiteral("crop=%1:%2").arg(scaledW).arg(scaledH);
        }
        if (v.clip.borderWidth >= 1.0) {
            const int bw = static_cast<int>(std::llround(v.clip.borderWidth));
            vf << QStringLiteral("pad=iw+%1:ih+%1:%2:%2:color=%3").arg(bw * 2).arg(bw).arg(v.clip.borderColor);
        }
        if (!v.isImage && std::abs(v.clip.speed - 1.0) > 0.01) {
            vf << QStringLiteral("setpts=(PTS-STARTPTS)/%1").arg(v.clip.speed, 0, 'f', 3);
        } else {
            vf << QStringLiteral("setpts=PTS-STARTPTS");
        }
        if (!v.isImage && v.clip.reversed) {
            vf << QStringLiteral("reverse") << QStringLiteral("setpts=PTS-STARTPTS");
        }

        // Color grading eq + temperature/tint/highlights/shadows + optional .cube LUT + EffectRegistry FX stack (30 effects)
        const bool needsEq = std::abs(v.clip.exposure) > 0.01 || std::abs(v.clip.contrast - 1.0) > 0.01
                             || std::abs(v.clip.saturation - 1.0) > 0.01 || std::abs(v.clip.vibrance) > 0.01;
        if (needsEq) {
            const double sat = std::clamp(v.clip.saturation + v.clip.vibrance * 0.35, 0.0, 3.0);
            vf << QStringLiteral("eq=brightness=%1:contrast=%2:saturation=%3")
                      .arg(std::clamp(v.clip.exposure * 0.18, -0.8, 0.8), 0, 'f', 3)
                      .arg(std::clamp(v.clip.contrast, 0.1, 3.0), 0, 'f', 3)
                      .arg(sat, 0, 'f', 3);
        }
        if (std::abs(v.clip.temperature) > 0.02 || std::abs(v.clip.tint) > 0.02) {
            const double tShift = std::clamp(v.clip.temperature * 0.25, -0.4, 0.4);
            const double gShift = std::clamp(-v.clip.tint * 0.20, -0.4, 0.4);
            vf << QStringLiteral("colorbalance=rm=%1:gm=%2:bm=%3")
                      .arg(tShift, 0, 'f', 3).arg(gShift, 0, 'f', 3).arg(-tShift, 0, 'f', 3);
        }
        if (!v.clip.lutPath.isEmpty() && QFileInfo::exists(v.clip.lutPath)) {
            vf << QStringLiteral("lut3d='%1'").arg(escapeFilterPath(v.clip.lutPath));
        }
        vf << EffectRegistry::buildFfmpegVideoFilters(v.clip.effects, QStringLiteral("ex%1").arg(i));

        // Optional rotation, opacity & track transition fades (while clip PTS starts at 0)
        bool hasAlpha = false;
        if (std::abs(v.clip.rotation) > 0.1) {
            const double rad = v.clip.rotation * 3.14159265358979323846 / 180.0;
            vf << QStringLiteral("format=yuva420p");
            vf << QStringLiteral("rotate=%1:c=none:ow='rotw(%1)':oh='roth(%1)'").arg(rad, 0, 'f', 4);
            hasAlpha = true;
        }
        if (v.clip.opacity < 0.999) {
            if (!hasAlpha) { vf << QStringLiteral("format=yuva420p"); hasAlpha = true; }
            vf << QStringLiteral("colorchannelmixer=aa=%1").arg(std::clamp(v.clip.opacity, 0.0, 1.0), 0, 'f', 3);
        }

        const int64_t clipEndTicks = v.clip.startTicks + v.clip.durationTicks;
        for (const auto& tr : v.track.transitions) {
            if (!tr.enabled) continue;
            const int64_t trEnd = tr.startTicks + tr.durationTicks;
            const double trDurSec = std::max(0.1, static_cast<double>(tr.durationTicks) / RationalTime::kTicksPerSecond);
            const double fadeDur = std::min(v.durSec * 0.48, trDurSec * 0.5);
            const bool overlapsStart = (tr.startTicks < v.clip.startTicks + tr.durationTicks && trEnd > v.clip.startTicks
                                        && std::abs((tr.startTicks + tr.durationTicks / 2) - v.clip.startTicks) <= tr.durationTicks);
            const bool overlapsEnd = (tr.startTicks < clipEndTicks && trEnd > clipEndTicks - tr.durationTicks
                                      && std::abs((tr.startTicks + tr.durationTicks / 2) - clipEndTicks) <= tr.durationTicks);
            const QString customKind = EffectRegistry::transitionCustomKind(tr.type);
            if (fadeDur >= 0.05 && overlapsStart) {
                if (customKind == QStringLiteral("dip_black")) {
                    vf << QStringLiteral("fade=t=in:st=0:d=%1:color=black").arg(fadeDur, 0, 'f', 3);
                } else if (customKind == QStringLiteral("dip_white")) {
                    vf << QStringLiteral("fade=t=in:st=0:d=%1:color=white").arg(fadeDur, 0, 'f', 3);
                } else if (customKind == QStringLiteral("color_fade")) {
                    vf << QStringLiteral("fade=t=in:st=0:d=%1:color=%2").arg(fadeDur, 0, 'f', 3).arg(tr.color);
                } else {
                    if (!hasAlpha) { vf << QStringLiteral("format=yuva420p"); hasAlpha = true; }
                    vf << QStringLiteral("fade=t=in:st=0:d=%1:alpha=1").arg(fadeDur, 0, 'f', 3);
                }
            }
            if (fadeDur >= 0.05 && overlapsEnd) {
                const double fadeSt = std::max(0.0, v.durSec - fadeDur);
                if (customKind == QStringLiteral("dip_black")) {
                    vf << QStringLiteral("fade=t=out:st=%1:d=%2:color=black").arg(fadeSt, 0, 'f', 3).arg(fadeDur, 0, 'f', 3);
                } else if (customKind == QStringLiteral("dip_white")) {
                    vf << QStringLiteral("fade=t=out:st=%1:d=%2:color=white").arg(fadeSt, 0, 'f', 3).arg(fadeDur, 0, 'f', 3);
                } else if (customKind == QStringLiteral("color_fade")) {
                    vf << QStringLiteral("fade=t=out:st=%1:d=%2:color=%3").arg(fadeSt, 0, 'f', 3).arg(fadeDur, 0, 'f', 3).arg(tr.color);
                } else {
                    if (!hasAlpha) { vf << QStringLiteral("format=yuva420p"); hasAlpha = true; }
                    vf << QStringLiteral("fade=t=out:st=%1:d=%2:alpha=1").arg(fadeSt, 0, 'f', 3).arg(fadeDur, 0, 'f', 3);
                }
            }
        }

        const QString preMaskTag = QStringLiteral("vpre%1").arg(i);
        const QString vTag = QStringLiteral("vclip%1").arg(i);
        if (maskInputIdxByVisual.contains(i)) {
            if (!hasAlpha) { vf << QStringLiteral("format=yuva420p"); }
            fc << QStringLiteral("[%1:v]%2,format=rgba,scale=w=%3:h=%4:force_original_aspect_ratio=decrease,pad=w=%3:h=%4:x=(ow-iw)/2:y=(oh-ih)/2:color=black@0[%5]")
                      .arg(v.inputIdx).arg(vf.join(QLatin1Char(','))).arg(scaledW).arg(scaledH).arg(preMaskTag);
            const QString mTag = QStringLiteral("vmask%1").arg(i);
            fc << QStringLiteral("[%1:v]scale=w=%2:h=%3,format=gray[%4]")
                      .arg(maskInputIdxByVisual.value(i)).arg(scaledW).arg(scaledH).arg(mTag);
            const QString shiftPts = (v.startSec > 0.001)
                                         ? QStringLiteral(",setpts=PTS+%1/TB").arg(v.startSec, 0, 'f', 3)
                                         : QString();
            fc << QStringLiteral("[%1][%2]alphamerge%3[%4]").arg(preMaskTag, mTag, shiftPts, vTag);
        } else {
            if (v.startSec > 0.001) {
                vf << QStringLiteral("setpts=PTS+%1/TB").arg(v.startSec, 0, 'f', 3);
            }
            fc << QStringLiteral("[%1:v]%2[%3]").arg(v.inputIdx).arg(vf.join(QLatin1Char(',')), vTag);
        }

        // Check if there is an adjacent previous clip on the same track with an active xfade transition
        QString outTag = QStringLiteral("base%1").arg(i + 1);
        const int ox = static_cast<int>(std::llround(v.clip.posX * (outW / 1920.0)));
        const int oy = static_cast<int>(std::llround(v.clip.posY * (outH / 1080.0)));
        bool usedXfade = false;
        if (i > 0 && visualInputs[i - 1].track.id == v.track.id && !v.isImage && !visualInputs[i - 1].isImage) {
            const auto& prev = visualInputs[i - 1];
            const double prevEnd = prev.startSec + prev.durSec;
            if (std::abs(v.startSec - prevEnd) < 0.25 || v.startSec < prevEnd) {
                for (const auto& tr : v.track.transitions) {
                    if (!tr.enabled) continue;
                    const double trMid = static_cast<double>(tr.startTicks + tr.durationTicks / 2) / RationalTime::kTicksPerSecond;
                    if (std::abs(trMid - v.startSec) <= std::max(0.5, static_cast<double>(tr.durationTicks) / RationalTime::kTicksPerSecond)) {
                        const QString cKind = EffectRegistry::transitionCustomKind(tr.type);
                        if (cKind == QStringLiteral("xfade")) {
                            const QString xfName = EffectRegistry::ffmpegXfadeName(tr.type);
                            const double xfDur = std::clamp(static_cast<double>(tr.durationTicks) / RationalTime::kTicksPerSecond,
                                                            0.15, std::min(prev.durSec, v.durSec) * 0.6);
                            const double offset = std::max(0.0, v.startSec - xfDur * 0.5);
                            const QString normBase = QStringLiteral("xfb%1").arg(i);
                            const QString normClip = QStringLiteral("xfc%1").arg(i);
                            fc << QStringLiteral("[%1]fps=%2,format=yuv420p,setsar=1[%3]").arg(lastV).arg(fps, 0, 'f', 3).arg(normBase);
                            fc << QStringLiteral("[%1]scale=%2:%3:force_original_aspect_ratio=decrease,pad=%2:%3:(ow-iw)/2:(oh-ih)/2,fps=%4,format=yuv420p,setsar=1,setpts=PTS-STARTPTS[%5]")
                                      .arg(vTag).arg(outW).arg(outH).arg(fps, 0, 'f', 3).arg(normClip);
                            fc << QStringLiteral("[%1][%2]xfade=transition=%3:duration=%4:offset=%5[%6]")
                                      .arg(normBase, normClip, xfName)
                                      .arg(xfDur, 0, 'f', 3).arg(offset, 0, 'f', 3).arg(outTag);
                            usedXfade = true;
                            break;
                        }
                    }
                }
            }
        }
        if (!usedXfade) {
            fc << QStringLiteral("[%1][%2]overlay=x=(W-w)/2+%3:y=(H-h)/2+%4:enable='between(t,%5,%6)':eof_action=pass[%7]")
                      .arg(lastV, vTag)
                      .arg(ox).arg(oy)
                      .arg(v.startSec, 0, 'f', 3)
                      .arg(v.startSec + v.durSec, 0, 'f', 3)
                      .arg(outTag);
        }
        lastV = outTag;
    }

    // Optional burned-in subtitles (UTF-8 incl. Bengali via FFmpeg libass)
    if (job.burnSubtitles && !subCues.isEmpty()) {
        std::sort(subCues.begin(), subCues.end(), [](const SubtitleCue& a, const SubtitleCue& b) {
            return a.startMs < b.startMs;
        });
        const QString tmpDir = MediaManager::cacheBaseDir() + QStringLiteral("/export_tmp");
        QDir().mkpath(tmpDir);
        const QString srtPath = tmpDir + QStringLiteral("/sub_%1.srt").arg(job.id.isEmpty() ? QStringLiteral("sync") : job.id);
        QFile sf(srtPath);
        if (sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            sf.write(SubtitleCodec::serializeSrt(subCues).toUtf8());
            sf.close();
            if (outTempSrt) *outTempSrt = srtPath;
            fc << QStringLiteral("[%1]subtitles='%2'[vsub]").arg(lastV, escapeFilterPath(srtPath));
            lastV = QStringLiteral("vsub");
        }
    }

    // Audio mix branch
    QString finalAudioTag;
    if (!audioInputs.isEmpty()) {
        QStringList aTags;
        for (int i = 0; i < audioInputs.size(); ++i) {
            const auto& a = audioInputs[i];
            QStringList af;
            if (a.clip.reversed) {
                af << QStringLiteral("areverse");
            }
            if (std::abs(a.clip.speed - 1.0) > 0.01) {
                double rem = std::clamp(a.clip.speed, 0.25, 4.0);
                while (rem > 2.0) { af << QStringLiteral("atempo=2.0"); rem /= 2.0; }
                while (rem < 0.5) { af << QStringLiteral("atempo=0.5"); rem /= 0.5; }
                af << QStringLiteral("atempo=%1").arg(rem, 0, 'f', 3);
            }
            af << AudioEngine::buildFfmpegAudioFilters(a.clip.toVariantMap(), a.track.volume, a.durSec);
            af << QStringLiteral("aresample=%1").arg(job.audioSampleRate);
            const qint64 delayMs = static_cast<qint64>(std::llround(a.startSec * 1000.0));
            if (delayMs > 0) af << QStringLiteral("adelay=%1|%1").arg(delayMs);
            const QString tag = QStringLiteral("aclip%1").arg(i);
            fc << QStringLiteral("[%1:a]%2[%3]").arg(a.inputIdx).arg(af.join(QLatin1Char(',')), tag);
            aTags << QStringLiteral("[%1]").arg(tag);
        }
        if (aTags.size() == 1) {
            fc << QStringLiteral("%1apad,atrim=0:%2[aout]").arg(aTags[0]).arg(totalDur, 0, 'f', 3);
        } else {
            fc << QStringLiteral("%1amix=inputs=%2:duration=longest:dropout_transition=0:normalize=0,atrim=0:%3[aout]")
                      .arg(aTags.join(QString()))
                      .arg(aTags.size())
                      .arg(totalDur, 0, 'f', 3);
        }
        finalAudioTag = QStringLiteral("[aout]");
    }

    args << QStringLiteral("-filter_complex") << fc.join(QLatin1Char(';'))
         << QStringLiteral("-map") << QStringLiteral("[%1]").arg(lastV);
    if (!finalAudioTag.isEmpty()) {
        args << QStringLiteral("-map") << finalAudioTag;
    } else {
        args << QStringLiteral("-an");
    }

    args << QStringLiteral("-c:v") << job.videoEncoder;
    if ((job.videoEncoder == QStringLiteral("libx264") || job.videoEncoder == QStringLiteral("libx265")) && job.useCrf) {
        args << QStringLiteral("-preset") << QStringLiteral("medium")
             << QStringLiteral("-crf") << QString::number(std::clamp(job.crf, 12, 35))
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p");
    } else if (job.videoEncoder == QStringLiteral("libvpx-vp9") && job.useCrf) {
        args << QStringLiteral("-crf") << QString::number(std::clamp(job.crf + 8, 15, 45))
             << QStringLiteral("-b:v") << QStringLiteral("0")
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p");
    } else if (job.videoEncoder == QStringLiteral("prores_ks")) {
        args << QStringLiteral("-profile:v") << QStringLiteral("2")
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuv422p10le");
    } else if (job.videoEncoder == QStringLiteral("dnxhd")) {
        args << QStringLiteral("-profile:v") << QStringLiteral("dnxhr_hq")
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuv422p");
    } else {
        args << QStringLiteral("-b:v") << QStringLiteral("%1k").arg(std::max(500, job.videoBitrateKbps))
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p");
    }

    if (!finalAudioTag.isEmpty()) {
        const QString resolvedAudioCodec = (job.container == QStringLiteral("webm") && job.audioCodec == QStringLiteral("aac"))
                                               ? QStringLiteral("libopus")
                                               : job.audioCodec;
        args << QStringLiteral("-c:a") << resolvedAudioCodec;
        if (resolvedAudioCodec != QStringLiteral("pcm_s16le") && resolvedAudioCodec != QStringLiteral("flac")) {
            args << QStringLiteral("-b:a") << QStringLiteral("%1k").arg(job.audioBitrateKbps);
        }
    }
    if (job.container == QStringLiteral("mp4") || job.container == QStringLiteral("mov")) {
        args << QStringLiteral("-movflags") << QStringLiteral("+faststart");
    }
    args << QStringLiteral("-t") << QString::number(totalDur, 'f', 3)
         << job.outputPath;
    return args;
}

QVariantMap ExportEngine::verifyOutputWithFfprobe(const QString& outputPath) const {
    QVariantMap info{{QStringLiteral("valid"), false}, {QStringLiteral("path"), outputPath}};
    const QFileInfo fi(outputPath);
    if (!fi.exists() || fi.size() <= 0) {
        info.insert(QStringLiteral("error"), QStringLiteral("Output file missing or empty"));
        return info;
    }
    info.insert(QStringLiteral("bytes"), fi.size());
    if (m_ffprobePath.isEmpty()) {
        info.insert(QStringLiteral("valid"), true);
        return info;
    }
    QProcess p;
    p.start(m_ffprobePath, {
        QStringLiteral("-v"), QStringLiteral("error"),
        QStringLiteral("-print_format"), QStringLiteral("json"),
        QStringLiteral("-show_format"),
        QStringLiteral("-show_streams"),
        outputPath
    });
    if (!p.waitForFinished(10000) || p.exitCode() != 0) {
        info.insert(QStringLiteral("error"), QString::fromUtf8(p.readAllStandardError()));
        return info;
    }
    const QJsonObject root = QJsonDocument::fromJson(p.readAllStandardOutput()).object();
    const QJsonObject fmt = root.value(QStringLiteral("format")).toObject();
    const QJsonArray streams = root.value(QStringLiteral("streams")).toArray();
    bool hasVideo = false, hasAudio = false;
    int width = 0, height = 0;
    QString vCodec, aCodec;
    for (const auto& sv : streams) {
        const QJsonObject s = sv.toObject();
        if (s.value(QStringLiteral("codec_type")).toString() == QStringLiteral("video")) {
            hasVideo = true;
            width = s.value(QStringLiteral("width")).toInt();
            height = s.value(QStringLiteral("height")).toInt();
            vCodec = s.value(QStringLiteral("codec_name")).toString();
        } else if (s.value(QStringLiteral("codec_type")).toString() == QStringLiteral("audio")) {
            hasAudio = true;
            aCodec = s.value(QStringLiteral("codec_name")).toString();
        }
    }
    info.insert(QStringLiteral("valid"), hasVideo);
    info.insert(QStringLiteral("hasVideo"), hasVideo);
    info.insert(QStringLiteral("hasAudio"), hasAudio);
    info.insert(QStringLiteral("width"), width);
    info.insert(QStringLiteral("height"), height);
    info.insert(QStringLiteral("videoCodec"), vCodec);
    info.insert(QStringLiteral("audioCodec"), aCodec);
    info.insert(QStringLiteral("durationSec"), fmt.value(QStringLiteral("duration")).toString().toDouble());
    return info;
}

bool ExportEngine::exportSyncAndVerify(const ExportJobSpec& job, QVariantMap* outProbe, QString* outError) const {
    if (m_ffmpegPath.isEmpty()) {
        if (outError) *outError = QStringLiteral("FFmpeg not found");
        return false;
    }
    QDir().mkpath(QFileInfo(job.outputPath).absolutePath());
    QString tmpSrt;
    const QStringList args = buildFfmpegArgs(job, nullptr, &tmpSrt);
    QProcess p;
    p.start(m_ffmpegPath, args);
    const bool ok = p.waitForFinished(120000) && p.exitCode() == 0;
    if (!tmpSrt.isEmpty()) QFile::remove(tmpSrt);
    if (!ok) {
        if (outError) *outError = QString::fromUtf8(p.readAllStandardError());
        return false;
    }
    const QVariantMap probe = verifyOutputWithFfprobe(job.outputPath);
    if (outProbe) *outProbe = probe;
    return probe.value(QStringLiteral("valid")).toBool();
}

QString ExportEngine::enqueueExport(const QVariantMap& specMap) {
    ExportJobSpec j;
    j.id = QStringLiteral("exp_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
    j.outputPath = specMap.value(QStringLiteral("outputPath")).toString();
    j.title = QFileInfo(j.outputPath).fileName();
    j.container = specMap.value(QStringLiteral("container"), QStringLiteral("mp4")).toString();
    j.videoEncoder = specMap.value(QStringLiteral("videoEncoder"), QStringLiteral("libx264")).toString();
    j.audioCodec = specMap.value(QStringLiteral("audioCodec"), QStringLiteral("aac")).toString();
    j.width = specMap.value(QStringLiteral("width"), m_project ? m_project->width() : 1920).toInt();
    j.height = specMap.value(QStringLiteral("height"), m_project ? m_project->height() : 1080).toInt();
    j.fpsNum = specMap.value(QStringLiteral("fpsNum"), 30).toInt();
    j.fpsDen = specMap.value(QStringLiteral("fpsDen"), 1).toInt();
    j.crf = specMap.value(QStringLiteral("crf"), 20).toInt();
    j.useCrf = specMap.value(QStringLiteral("useCrf"), true).toBool();
    j.videoBitrateKbps = specMap.value(QStringLiteral("videoBitrateKbps"), 8000).toInt();
    j.audioBitrateKbps = specMap.value(QStringLiteral("audioBitrateKbps"), 192).toInt();
    j.useInOutRange = specMap.value(QStringLiteral("useInOutRange"), false).toBool();
    j.burnSubtitles = specMap.value(QStringLiteral("burnSubtitles"), true).toBool();
    m_jobs.append(j);
    emit jobsChanged();
    if (!m_activeProcess) startNextJob();
    return j.id;
}

void ExportEngine::startNextJob() {
    if (m_activeProcess || m_ffmpegPath.isEmpty()) return;
    int next = -1;
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i].status == QStringLiteral("Queued")) {
            next = i;
            break;
        }
    }
    if (next < 0) return;

    m_activeJobIdx = next;
    auto& job = m_jobs[m_activeJobIdx];
    job.status = QStringLiteral("Rendering");
    job.progress = 0.0;
    job.errorText.clear();
    m_activeStdErrTail.clear();
    m_activeTempSrt.clear();
    QDir().mkpath(QFileInfo(job.outputPath).absolutePath());

    double durSec = 1.0;
    const QStringList args = buildFfmpegArgs(job, &durSec, &m_activeTempSrt);
    job.totalDurationSec = durSec;

    auto* proc = new QProcess(this);
    m_activeProcess = proc;
    m_jobTimer.restart();

    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc]() {
        parseProgressChunk(QString::fromUtf8(proc->readAllStandardOutput()));
    });
    connect(proc, &QProcess::readyReadStandardError, this, [this, proc]() {
        m_activeStdErrTail += QString::fromUtf8(proc->readAllStandardError());
        if (m_activeStdErrTail.size() > 4000) m_activeStdErrTail = m_activeStdErrTail.right(3000);
    });
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int code, QProcess::ExitStatus status) {
        const QString jobId = (m_activeJobIdx >= 0 && m_activeJobIdx < m_jobs.size()) ? m_jobs[m_activeJobIdx].id : QString();
        const QString outPath = (m_activeJobIdx >= 0 && m_activeJobIdx < m_jobs.size()) ? m_jobs[m_activeJobIdx].outputPath : QString();
        bool ok = false;
        if (m_activeJobIdx >= 0 && m_activeJobIdx < m_jobs.size()) {
            auto& j = m_jobs[m_activeJobIdx];
            if (j.status != QStringLiteral("Cancelled")) {
                if (status == QProcess::NormalExit && code == 0) {
                    j.verifyInfo = verifyOutputWithFfprobe(j.outputPath);
                    j.outputBytes = j.verifyInfo.value(QStringLiteral("bytes")).toLongLong();
                    ok = j.verifyInfo.value(QStringLiteral("valid")).toBool();
                    j.status = ok ? QStringLiteral("Completed") : QStringLiteral("Failed");
                    j.progress = ok ? 1.0 : j.progress;
                    if (!ok) j.errorText = j.verifyInfo.value(QStringLiteral("error")).toString();
                } else {
                    j.status = QStringLiteral("Failed");
                    j.errorText = m_activeStdErrTail.trimmed();
                }
            }
        }
        if (!m_activeTempSrt.isEmpty()) {
            QFile::remove(m_activeTempSrt);
            m_activeTempSrt.clear();
        }
        m_activeProcess->deleteLater();
        m_activeProcess = nullptr;
        m_activeJobIdx = -1;
        emit jobsChanged();
        emit jobFinished(jobId, ok, outPath);
        startNextJob();
    });

    Logger::info(QStringLiteral("export"), QStringLiteral("Starting render -> %1 (%2)").arg(job.outputPath, job.videoEncoder));
    proc->start(m_ffmpegPath, args);
    emit jobsChanged();
}

void ExportEngine::parseProgressChunk(const QString& chunk) {
    if (m_activeJobIdx < 0 || m_activeJobIdx >= m_jobs.size()) return;
    auto& j = m_jobs[m_activeJobIdx];
    const QStringList lines = chunk.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        const QString k = line.left(eq).trimmed();
        const QString v = line.mid(eq + 1).trimmed();
        if (k == QStringLiteral("out_time_us") || k == QStringLiteral("out_time_ms")) {
            const double sec = v.toDouble() / 1000000.0;
            if (j.totalDurationSec > 0.05) {
                j.progress = std::clamp(sec / j.totalDurationSec, 0.0, 0.99);
                const double elapsed = m_jobTimer.elapsed() / 1000.0;
                if (j.progress > 0.02 && elapsed > 0.3) {
                    const double rem = (elapsed / j.progress) - elapsed;
                    j.etaText = QStringLiteral("%1s left").arg(std::max(0, static_cast<int>(std::llround(rem))));
                }
            }
        } else if (k == QStringLiteral("fps")) {
            j.fps = v.toDouble();
        } else if (k == QStringLiteral("speed")) {
            j.speedText = v;
        } else if (k == QStringLiteral("total_size")) {
            j.outputBytes = v.toLongLong();
        }
    }
    emit jobsChanged();
}

void ExportEngine::cancelJob(const QString& jobId) {
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i].id != jobId) continue;
        if (i == m_activeJobIdx && m_activeProcess) {
            m_jobs[i].status = QStringLiteral("Cancelled");
            m_activeProcess->kill();
        } else if (m_jobs[i].status == QStringLiteral("Queued")) {
            m_jobs[i].status = QStringLiteral("Cancelled");
        }
        emit jobsChanged();
        return;
    }
}

void ExportEngine::retryJob(const QString& jobId) {
    for (auto& j : m_jobs) {
        if (j.id == jobId && (j.status == QStringLiteral("Failed") || j.status == QStringLiteral("Cancelled"))) {
            j.status = QStringLiteral("Queued");
            j.progress = 0.0;
            j.errorText.clear();
            emit jobsChanged();
            if (!m_activeProcess) startNextJob();
            return;
        }
    }
}

void ExportEngine::removeJob(const QString& jobId) {
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i].id == jobId && i != m_activeJobIdx) {
            m_jobs.removeAt(i);
            if (m_activeJobIdx > i) --m_activeJobIdx;
            emit jobsChanged();
            return;
        }
    }
}

void ExportEngine::clearCompletedJobs() {
    for (int i = m_jobs.size() - 1; i >= 0; --i) {
        if (i != m_activeJobIdx && m_jobs[i].status == QStringLiteral("Completed")) {
            m_jobs.removeAt(i);
            if (m_activeJobIdx > i) --m_activeJobIdx;
        }
    }
    emit jobsChanged();
}

void ExportEngine::revealOutputFile(const QString& path) {
    const QFileInfo fi(path);
    if (fi.exists()) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
    }
}

} // namespace orstudio
