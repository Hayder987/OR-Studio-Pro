#include "motion/SubtitleCodec.h"
#include "core/RationalTime.h"
#include "media/MediaManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>

namespace orstudio {

namespace {

int64_t parseTimestampMs(const QString& ts) {
    // Supports HH:MM:SS,mmm | HH:MM:SS.mmm | MM:SS.mmm
    QString clean = ts.trimmed();
    clean.replace(QLatin1Char(','), QLatin1Char('.'));
    const QStringList parts = clean.split(QLatin1Char(':'));
    if (parts.size() < 2) return -1;
    int h = 0, m = 0;
    double sec = 0.0;
    if (parts.size() == 3) {
        h = parts[0].toInt();
        m = parts[1].toInt();
        sec = parts[2].toDouble();
    } else {
        m = parts[0].toInt();
        sec = parts[1].toDouble();
    }
    return static_cast<int64_t>(std::llround(((h * 3600) + (m * 60) + sec) * 1000.0));
}

QString formatTimestamp(int64_t ms, QChar sep) {
    const int64_t clamped = std::max<int64_t>(0, ms);
    const int64_t h = clamped / 3600000;
    const int64_t m = (clamped % 3600000) / 60000;
    const int64_t s = (clamped % 60000) / 1000;
    const int64_t rem = clamped % 1000;
    return QStringLiteral("%1:%2:%3%4%5")
        .arg(h, 2, 10, QLatin1Char('0'))
        .arg(m, 2, 10, QLatin1Char('0'))
        .arg(s, 2, 10, QLatin1Char('0'))
        .arg(sep)
        .arg(rem, 3, 10, QLatin1Char('0'));
}

QList<SubtitleCue> parseBlocks(const QString& raw) {
    QString text = raw;
    if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1); // UTF-8 BOM
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    QList<SubtitleCue> cues;
    const QStringList blocks = text.split(QRegularExpression(QStringLiteral("\n{2,}")), Qt::SkipEmptyParts);
    int autoIdx = 1;
    for (const QString& blk : blocks) {
        const QStringList lines = blk.split(QLatin1Char('\n'));
        int timeLineIdx = -1;
        for (int i = 0; i < lines.size(); ++i) {
            if (lines[i].contains(QStringLiteral("-->"))) {
                timeLineIdx = i;
                break;
            }
        }
        if (timeLineIdx < 0) continue;
        const QString tLine = lines[timeLineIdx];
        const int arrow = tLine.indexOf(QStringLiteral("-->"));
        const QString startStr = tLine.left(arrow).trimmed();
        QString endStr = tLine.mid(arrow + 3).trimmed();
        // Strip optional WebVTT cue settings (e.g. "align:start position:10%")
        const int spaceIdx = endStr.indexOf(QLatin1Char(' '));
        if (spaceIdx > 0) endStr = endStr.left(spaceIdx);

        const int64_t startMs = parseTimestampMs(startStr);
        const int64_t endMs = parseTimestampMs(endStr);
        if (startMs < 0 || endMs <= startMs) continue;

        QStringList body;
        for (int i = timeLineIdx + 1; i < lines.size(); ++i) {
            if (!lines[i].trimmed().isEmpty()) body << lines[i].trimmed();
        }
        if (body.isEmpty()) continue;
        cues.append(SubtitleCue{autoIdx++, startMs, endMs, body.join(QLatin1Char('\n'))});
    }
    return cues;
}

} // namespace

SubtitleCodec::SubtitleCodec(QObject* parent) : QObject(parent) {}

QList<SubtitleCue> SubtitleCodec::parseSrt(const QString& text) {
    return parseBlocks(text);
}

QList<SubtitleCue> SubtitleCodec::parseVtt(const QString& text) {
    return parseBlocks(text);
}

QList<SubtitleCue> SubtitleCodec::parseFile(const QString& filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QString text = QString::fromUtf8(f.readAll());
    if (filePath.toLower().endsWith(QStringLiteral(".vtt")) || text.trimmed().startsWith(QStringLiteral("WEBVTT"))) {
        return parseVtt(text);
    }
    return parseSrt(text);
}

QString SubtitleCodec::serializeSrt(const QList<SubtitleCue>& cues) {
    QStringList blocks;
    for (int i = 0; i < cues.size(); ++i) {
        blocks << QStringLiteral("%1\n%2 --> %3\n%4")
                      .arg(i + 1)
                      .arg(formatTimestamp(cues[i].startMs, QLatin1Char(',')))
                      .arg(formatTimestamp(cues[i].endMs, QLatin1Char(',')))
                      .arg(cues[i].text);
    }
    return blocks.join(QStringLiteral("\n\n")) + QStringLiteral("\n");
}

QString SubtitleCodec::serializeVtt(const QList<SubtitleCue>& cues) {
    QStringList blocks;
    blocks << QStringLiteral("WEBVTT");
    for (const auto& c : cues) {
        blocks << QStringLiteral("%1 --> %2\n%3")
                      .arg(formatTimestamp(c.startMs, QLatin1Char('.')))
                      .arg(formatTimestamp(c.endMs, QLatin1Char('.')))
                      .arg(c.text);
    }
    return blocks.join(QStringLiteral("\n\n")) + QStringLiteral("\n");
}

int SubtitleCodec::importToTimeline(TimelineModel* timeline, const QString& filePath) {
    if (!timeline) return 0;
    const QList<SubtitleCue> cues = parseFile(filePath);
    if (cues.isEmpty()) return 0;

    QString subTrackId = timeline->firstTrackIdByKind(QStringLiteral("subtitle"));
    if (subTrackId.isEmpty()) {
        subTrackId = timeline->addTrack(QStringLiteral("subtitle"), QStringLiteral("Subtitles"));
    }
    int added = 0;
    for (const auto& c : cues) {
        const qlonglong startTicks = (c.startMs * RationalTime::kTicksPerSecond) / 1000LL;
        const qlonglong durTicks = std::max<qlonglong>(10000LL, ((c.endMs - c.startMs) * RationalTime::kTicksPerSecond) / 1000LL);
        const QString id = timeline->addClip(subTrackId, {
            {QStringLiteral("name"), c.text.left(28)},
            {QStringLiteral("kind"), QStringLiteral("subtitle")},
            {QStringLiteral("textContent"), c.text},
            {QStringLiteral("sourcePath"), filePath},
            {QStringLiteral("startTicks"), startTicks},
            {QStringLiteral("durationTicks"), durTicks}
        });
        if (!id.isEmpty()) ++added;
    }
    return added;
}

bool SubtitleCodec::exportFromTimeline(TimelineModel* timeline, const QString& destPath, const QString& format) {
    if (!timeline || destPath.isEmpty()) return false;
    QList<SubtitleCue> cues;
    for (const auto& t : timeline->rawTracks()) {
        if (t.kind != TrackKind::Subtitle && t.kind != TrackKind::Text) continue;
        for (const auto& c : t.clips) {
            if (c.textContent.trimmed().isEmpty()) continue;
            const int64_t sMs = (c.startTicks * 1000LL) / RationalTime::kTicksPerSecond;
            const int64_t eMs = ((c.startTicks + c.durationTicks) * 1000LL) / RationalTime::kTicksPerSecond;
            cues.append(SubtitleCue{0, sMs, eMs, c.textContent});
        }
    }
    std::sort(cues.begin(), cues.end(), [](const SubtitleCue& a, const SubtitleCue& b) {
        return a.startMs < b.startMs;
    });
    const QString data = (format.toLower() == QStringLiteral("vtt") || destPath.toLower().endsWith(QStringLiteral(".vtt")))
                             ? serializeVtt(cues)
                             : serializeSrt(cues);
    QFile f(destPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(data.toUtf8());
    return true;
}

QVariantList SubtitleCodec::stickerPresetsVariant() const {
    return {
        QVariantMap{{QStringLiteral("id"), QStringLiteral("lower_bar")}, {QStringLiteral("name"), QStringLiteral("Accent Bar")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("rec_badge")}, {QStringLiteral("name"), QStringLiteral("REC Badge")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("frame_box")}, {QStringLiteral("name"), QStringLiteral("Cinema Frame")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("callout_arrow")}, {QStringLiteral("name"), QStringLiteral("Cyan Arrow")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("star_burst")}, {QStringLiteral("name"), QStringLiteral("Highlight Star")}}
    };
}

QString SubtitleCodec::generateStickerSvg(const QString& stickerId) {
    const QString dir = MediaManager::cacheBaseDir() + QStringLiteral("/stickers");
    QDir().mkpath(dir);
    const QString outPath = dir + QStringLiteral("/%1.svg").arg(stickerId);
    QString svg;
    if (stickerId == QStringLiteral("lower_bar")) {
        svg = QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1280 720'><rect x='64' y='560' width='480' height='84' rx='10' fill='#0B1220' fill-opacity='0.82'/><rect x='64' y='560' width='10' height='84' rx='4' fill='#22B8E6'/></svg>");
    } else if (stickerId == QStringLiteral("rec_badge")) {
        svg = QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1280 720'><rect x='48' y='44' width='136' height='46' rx='23' fill='#0B0E14' fill-opacity='0.78' stroke='#EF4444' stroke-width='2'/><circle cx='78' cy='67' r='10' fill='#EF4444'/><text x='100' y='74' font-family='Segoe UI,Arial' font-size='22' font-weight='700' fill='#FFFFFF'>REC</text></svg>");
    } else if (stickerId == QStringLiteral("frame_box")) {
        svg = QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1280 720'><rect x='42' y='42' width='1196' height='636' fill='none' stroke='#22B8E6' stroke-width='6' stroke-opacity='0.75'/></svg>");
    } else if (stickerId == QStringLiteral("callout_arrow")) {
        svg = QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1280 720'><path d='M420 260 L640 360 L600 300 L640 360 L570 375' fill='none' stroke='#38BDF8' stroke-width='14' stroke-linecap='round' stroke-linejoin='round'/></svg>");
    } else {
        svg = QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1280 720'><polygon points='1130,60 1148,108 1198,110 1158,140 1172,188 1130,160 1088,188 1102,140 1062,110 1112,108' fill='#FBBF24' stroke='#0B0E14' stroke-width='4'/></svg>");
    }
    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return {};
    f.write(svg.toUtf8());
    return outPath;
}

} // namespace orstudio
