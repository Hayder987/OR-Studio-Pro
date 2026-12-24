#include "motion/SubtitleCodec.h"
#include "core/RationalTime.h"
#include "media/MediaManager.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <algorithm>
#include <cmath>

namespace orstudio {

namespace {

constexpr double kPi = 3.14159265358979323846;

int64_t parseTimestampMs(const QString& ts) {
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
    if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1);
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

QVariantMap makeTemplate(const QString& id, const QString& name, const QString& category,
                         const QString& sampleText, const QString& font, int size, int weight,
                         const QString& color, const QString& stroke, double strokeW,
                         const QString& bgColor, double bgOpacity,
                         bool grad, const QString& gStart, const QString& gEnd,
                         const QString& anchor, const QString& animIn, double animDur,
                         const QString& align = QStringLiteral("center"),
                         double letterSpacing = 0.0, bool vertical = false) {
    return {
        {QStringLiteral("textTemplateId"), id},
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("category"), category},
        {QStringLiteral("sampleText"), sampleText},
        {QStringLiteral("fontFamily"), font},
        {QStringLiteral("textFontSize"), size},
        {QStringLiteral("textFontWeight"), weight},
        {QStringLiteral("textColor"), color},
        {QStringLiteral("textStrokeColor"), stroke},
        {QStringLiteral("textStrokeWidth"), strokeW},
        {QStringLiteral("textBgColor"), bgColor},
        {QStringLiteral("textBgOpacity"), bgOpacity},
        {QStringLiteral("textGradientEnabled"), grad},
        {QStringLiteral("textGradientStart"), gStart},
        {QStringLiteral("textGradientEnd"), gEnd},
        {QStringLiteral("textAnchor"), anchor},
        {QStringLiteral("textAnimationIn"), animIn},
        {QStringLiteral("textAnimationOut"), QStringLiteral("fade")},
        {QStringLiteral("textAnimDurationSec"), animDur},
        {QStringLiteral("textAlign"), align},
        {QStringLiteral("textLetterSpacing"), letterSpacing},
        {QStringLiteral("textVertical"), vertical},
        {QStringLiteral("textShadowColor"), QStringLiteral("#000000")},
        {QStringLiteral("textShadowBlur"), 8.0},
        {QStringLiteral("durationSec"), 4.0}
    };
}

QString stickerBodyForId(const QString& id) {
    if (id == QStringLiteral("subscribe")) {
        return QStringLiteral(
            "<rect x='26' y='186' width='460' height='140' rx='26' fill='#E11D48' stroke='#FFFFFF' stroke-width='8'/>"
            "<polygon points='72,224 72,288 126,256' fill='#FFFFFF'/>"
            "<text x='294' y='272' text-anchor='middle' font-family='Segoe UI,Arial' font-size='44' font-weight='800' fill='#FFFFFF'>SUBSCRIBE</text>");
    }
    if (id == QStringLiteral("like")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='190' fill='#2563EB' stroke='#93C5FD' stroke-width='14'/>"
            "<path d='M165 250 h50 v115 h-50 z M225 250 l45 -90 c12 -18 42 -6 36 22 l-12 48 h66 c22 0 36 20 30 44 l-18 68 c-5 16 -18 23 -36 23 h-111 z' fill='#FFFFFF'/>");
    }
    if (id == QStringLiteral("follow")) {
        return QStringLiteral(
            "<rect x='46' y='184' width='420' height='144' rx='72' fill='url(#g1)' stroke='#FFFFFF' stroke-width='8'/>"
            "<circle cx='126' cy='256' r='34' fill='#FFFFFF'/>"
            "<path d='M126 238 v36 M108 256 h36' stroke='#7C3AED' stroke-width='10' stroke-linecap='round'/>"
            "<text x='300' y='273' text-anchor='middle' font-family='Segoe UI,Arial' font-size='48' font-weight='800' fill='#FFFFFF'>FOLLOW</text>");
    }
    if (id == QStringLiteral("bell")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='186' fill='#1E293B' stroke='#FBBF24' stroke-width='14'/>"
            "<path d='M256 122 c-58 0 -98 46 -98 106 v64 l-30 44 h256 l-30 -44 v-64 c0 -60 -40 -106 -98 -106 z' fill='#FBBF24'/>"
            "<circle cx='256' cy='366' r='28' fill='#F59E0B'/>"
            "<path d='M120 180 q-28 50 0 100 M392 180 q28 50 0 100' fill='none' stroke='#FDE68A' stroke-width='14' stroke-linecap='round'/>");
    }
    if (id == QStringLiteral("heart")) {
        return QStringLiteral(
            "<path d='M256 420 C120 326 68 250 68 176 C68 112 118 68 176 68 C216 68 242 90 256 122 C270 90 296 68 336 68 C394 68 444 112 444 176 C444 250 392 326 256 420 Z' fill='#F43F5E' stroke='#FFE4E6' stroke-width='14'/>"
            "<circle cx='168' cy='150' r='22' fill='#FDA4AF' fill-opacity='0.7'/>");
    }
    if (id == QStringLiteral("star")) {
        return QStringLiteral(
            "<polygon points='256,48 318,176 460,196 356,294 382,436 256,368 130,436 156,294 52,196 194,176' fill='#FACC15' stroke='#FEF9C3' stroke-width='14' stroke-linejoin='round'/>");
    }
    if (id == QStringLiteral("fire")) {
        return QStringLiteral(
            "<path d='M264 56 c26 78 -34 114 -16 174 c18 -18 46 -44 52 -90 c68 62 96 138 72 220 c-20 72 -82 104 -136 104 c-82 0 -138 -62 -128 -148 c8 -72 58 -124 94 -176 c18 -26 42 -58 62 -84 z' fill='#F97316' stroke='#FEF08A' stroke-width='10'/>"
            "<path d='M256 238 c24 44 64 78 52 134 c-10 42 -42 62 -72 62 c-36 0 -64 -26 -58 -68 c6 -44 46 -80 78 -128 z' fill='#FACC15'/>");
    }
    if (id == QStringLiteral("sparkles")) {
        return QStringLiteral(
            "<path d='M230 72 l30 112 l112 30 l-112 30 l-30 112 l-30 -112 l-112 -30 l112 -30 z' fill='#38BDF8' stroke='#E0F2FE' stroke-width='8'/>"
            "<path d='M388 124 l16 52 l52 16 l-52 16 l-16 52 l-16 -52 l-52 -16 l52 -16 z' fill='#FACC15'/>"
            "<path d='M356 320 l14 42 l42 14 l-42 14 l-14 42 l-14 -42 l-42 -14 l42 -14 z' fill='#F472B6'/>");
    }
    if (id == QStringLiteral("thumbs_up")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='194' fill='#10B981' stroke='#D1FAE5' stroke-width='12'/>"
            "<path d='M162 248 h46 v124 h-46 z M222 248 l48 -98 c12 -18 40 -4 34 24 l-10 44 h66 c22 0 36 22 28 46 l-20 74 c-6 20 -20 34 -42 34 h-104 z' fill='#FFFFFF'/>");
    }
    if (id == QStringLiteral("check_mark")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='192' fill='#22C55E' stroke='#DCFCE7' stroke-width='14'/>"
            "<path d='M156 264 l72 72 l136 -152' fill='none' stroke='#FFFFFF' stroke-width='38' stroke-linecap='round' stroke-linejoin='round'/>");
    }
    if (id == QStringLiteral("arrow_pointer")) {
        return QStringLiteral(
            "<path d='M72 256 h276 M258 148 l118 108 l-118 108' fill='none' stroke='#38BDF8' stroke-width='46' stroke-linecap='round' stroke-linejoin='round'/>"
            "<path d='M72 256 h276 M258 148 l118 108 l-118 108' fill='none' stroke='#E0F2FE' stroke-width='14' stroke-linecap='round' stroke-linejoin='round'/>");
    }
    if (id == QStringLiteral("speech_bubble")) {
        return QStringLiteral(
            "<path d='M76 112 h360 a48 48 0 0 1 48 48 v168 a48 48 0 0 1 -48 48 h-216 l-96 76 v-76 h-48 a48 48 0 0 1 -48 -48 v-168 a48 48 0 0 1 48 -48 z' fill='#FFFFFF' stroke='#0EA5E9' stroke-width='14'/>"
            "<circle cx='182' cy='244' r='22' fill='#0EA5E9'/><circle cx='256' cy='244' r='22' fill='#0EA5E9'/><circle cx='330' cy='244' r='22' fill='#0EA5E9'/>");
    }
    if (id == QStringLiteral("laughing_emoji")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='196' fill='#FACC15' stroke='#CA8A04' stroke-width='10'/>"
            "<path d='M150 206 q32 -32 64 0 M298 206 q32 -32 64 0' fill='none' stroke='#1E293B' stroke-width='18' stroke-linecap='round'/>"
            "<path d='M148 266 h216 c-6 90 -58 128 -108 128 c-50 0 -102 -38 -108 -128 z' fill='#1E293B'/>"
            "<path d='M168 278 h176 v22 h-176 z' fill='#FFFFFF'/>"
            "<path d='M132 232 q-36 30 -16 66 q30 -14 28 -44 z M380 232 q36 30 16 66 q-30 -14 -28 -44 z' fill='#38BDF8'/>");
    }
    if (id == QStringLiteral("thinking_emoji")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='196' fill='#FACC15' stroke='#CA8A04' stroke-width='10'/>"
            "<circle cx='190' cy='210' r='22' fill='#1E293B'/><circle cx='322' cy='210' r='22' fill='#1E293B'/>"
            "<path d='M166 168 q28 -22 52 -6 M294 156 q28 8 54 22' fill='none' stroke='#1E293B' stroke-width='14' stroke-linecap='round'/>"
            "<path d='M202 312 q54 -18 112 6' fill='none' stroke='#1E293B' stroke-width='18' stroke-linecap='round'/>"
            "<path d='M196 364 l38 -42 l16 14 l-38 42 z' fill='#EAB308' stroke='#92400E' stroke-width='8'/>");
    }
    if (id == QStringLiteral("surprise_emoji")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='196' fill='#FACC15' stroke='#CA8A04' stroke-width='10'/>"
            "<circle cx='186' cy='204' r='26' fill='#FFFFFF' stroke='#1E293B' stroke-width='10'/><circle cx='186' cy='204' r='10' fill='#1E293B'/>"
            "<circle cx='326' cy='204' r='26' fill='#FFFFFF' stroke='#1E293B' stroke-width='10'/><circle cx='326' cy='204' r='10' fill='#1E293B'/>"
            "<ellipse cx='256' cy='330' rx='46' ry='58' fill='#1E293B'/>");
    }
    if (id == QStringLiteral("celebration")) {
        return QStringLiteral(
            "<polygon points='110,410 194,160 356,322' fill='#F59E0B' stroke='#FEF3C7' stroke-width='10'/>"
            "<path d='M260 176 q50 -70 110 -20 M316 232 q76 -40 110 26 M218 124 l22 -48 M396 118 l48 -24' fill='none' stroke='#F472B6' stroke-width='18' stroke-linecap='round'/>"
            "<circle cx='324' cy='92' r='16' fill='#38BDF8'/><circle cx='426' cy='214' r='18' fill='#34D399'/>");
    }
    if (id == QStringLiteral("confetti")) {
        return QStringLiteral(
            "<rect x='84' y='92' width='36' height='18' rx='6' transform='rotate(28 102 101)' fill='#F43F5E'/>"
            "<rect x='220' y='64' width='42' height='18' rx='6' transform='rotate(-22 241 73)' fill='#38BDF8'/>"
            "<rect x='366' y='118' width='38' height='18' rx='6' transform='rotate(45 385 127)' fill='#FACC15'/>"
            "<circle cx='146' cy='256' r='18' fill='#A855F7'/><circle cx='316' cy='268' r='22' fill='#34D399'/>"
            "<rect x='214' y='344' width='46' height='18' rx='6' transform='rotate(-35 237 353)' fill='#FB923C'/>"
            "<polygon points='384,344 410,388 358,388' fill='#22D3EE'/>"
            "<polygon points='110,378 136,418 84,418' fill='#F472B6'/>");
    }
    if (id == QStringLiteral("loading")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='152' fill='none' stroke='#1E293B' stroke-width='36'/>"
            "<path d='M256 104 A152 152 0 0 1 408 256' fill='none' stroke='#38BDF8' stroke-width='36' stroke-linecap='round'/>"
            "<path d='M408 256 A152 152 0 0 1 256 408' fill='none' stroke='#A855F7' stroke-width='36' stroke-linecap='round'/>");
    }
    if (id == QStringLiteral("new_badge")) {
        return QStringLiteral(
            "<rect x='76' y='170' width='360' height='172' rx='36' fill='#10B981' stroke='#ECFDF5' stroke-width='12'/>"
            "<text x='256' y='286' text-anchor='middle' font-family='Segoe UI,Arial' font-size='96' font-weight='900' fill='#FFFFFF'>NEW</text>");
    }
    if (id == QStringLiteral("sale_badge")) {
        return QStringLiteral(
            "<polygon points='256,42 308,96 382,82 406,154 468,198 446,272 478,340 416,382 396,456 320,446 256,486 192,446 116,456 96,382 34,340 66,272 44,198 106,154 130,82 204,96' fill='#EF4444' stroke='#FEE2E2' stroke-width='10'/>"
            "<text x='256' y='292' text-anchor='middle' font-family='Segoe UI,Arial' font-size='88' font-weight='900' fill='#FEF08A'>SALE</text>");
    }
    if (id == QStringLiteral("location_pin")) {
        return QStringLiteral(
            "<path d='M256 64 c-90 0 -152 68 -152 150 c0 108 152 238 152 238 s152 -130 152 -238 c0 -82 -62 -150 -152 -150 z' fill='#F43F5E' stroke='#FFE4E6' stroke-width='14'/>"
            "<circle cx='256' cy='214' r='58' fill='#FFFFFF'/>");
    }
    if (id == QStringLiteral("camera")) {
        return QStringLiteral(
            "<rect x='66' y='158' width='380' height='244' rx='36' fill='#1E293B' stroke='#38BDF8' stroke-width='14'/>"
            "<path d='M178 158 l30 -52 h96 l30 52 z' fill='#334155' stroke='#38BDF8' stroke-width='10'/>"
            "<circle cx='256' cy='280' r='74' fill='#0EA5E9' stroke='#E0F2FE' stroke-width='14'/>"
            "<circle cx='256' cy='280' r='34' fill='#0F172A'/>"
            "<circle cx='392' cy='206' r='16' fill='#EF4444'/>");
    }
    if (id == QStringLiteral("microphone")) {
        return QStringLiteral(
            "<rect x='194' y='72' width='124' height='220' rx='62' fill='#38BDF8' stroke='#E0F2FE' stroke-width='12'/>"
            "<path d='M138 242 a118 118 0 0 0 236 0' fill='none' stroke='#F8FAFC' stroke-width='20' stroke-linecap='round'/>"
            "<path d='M256 360 v82 M186 442 h140' fill='none' stroke='#F8FAFC' stroke-width='22' stroke-linecap='round'/>");
    }
    if (id == QStringLiteral("music_note")) {
        return QStringLiteral(
            "<circle cx='164' cy='378' r='62' fill='#EC4899' stroke='#FCE7F3' stroke-width='12'/>"
            "<circle cx='356' cy='336' r='62' fill='#A855F7' stroke='#F3E8FF' stroke-width='12'/>"
            "<path d='M218 370 v-234 l192 -52 v244' fill='none' stroke='#F8FAFC' stroke-width='28' stroke-linejoin='round' stroke-linecap='round'/>");
    }
    if (id == QStringLiteral("play_button")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='196' fill='url(#g1)' stroke='#FFFFFF' stroke-width='14'/>"
            "<polygon points='208,160 368,256 208,352' fill='#FFFFFF' stroke='#E0F2FE' stroke-width='8' stroke-linejoin='round'/>");
    }
    if (id == QStringLiteral("social_icons")) {
        return QStringLiteral(
            "<rect x='48' y='168' width='116' height='116' rx='28' fill='#2563EB'/>"
            "<circle cx='106' cy='226' r='26' fill='#FFFFFF'/>"
            "<rect x='198' y='168' width='116' height='116' rx='28' fill='#EC4899'/>"
            "<polygon points='256,198 286,250 226,250' fill='#FFFFFF'/>"
            "<rect x='348' y='168' width='116' height='116' rx='28' fill='#10B981'/>"
            "<rect x='382' y='202' width='48' height='48' rx='12' fill='#FFFFFF'/>");
    }
    if (id == QStringLiteral("animated_ring")) {
        return QStringLiteral(
            "<circle cx='256' cy='256' r='186' fill='none' stroke='#38BDF8' stroke-width='18' stroke-dasharray='64 26'/>"
            "<circle cx='256' cy='256' r='138' fill='none' stroke='#F472B6' stroke-width='14' stroke-dasharray='40 30'/>"
            "<circle cx='256' cy='256' r='90' fill='none' stroke='#FACC15' stroke-width='10'/>");
    }
    if (id == QStringLiteral("neon_line")) {
        return QStringLiteral(
            "<rect x='38' y='232' width='436' height='48' rx='24' fill='#0EA5E9' fill-opacity='0.35'/>"
            "<rect x='54' y='246' width='404' height='20' rx='10' fill='#7DD3FC'/>"
            "<rect x='76' y='252' width='360' height='8' rx='4' fill='#FFFFFF'/>");
    }
    if (id == QStringLiteral("animated_frame")) {
        return QStringLiteral(
            "<path d='M52 172 v-120 h120 M340 52 h120 v120 M460 340 v120 h-120 M172 460 h-120 v-120' fill='none' stroke='#22B8E6' stroke-width='28' stroke-linecap='round' stroke-linejoin='round'/>"
            "<rect x='72' y='72' width='368' height='368' fill='none' stroke='#F8FAFC' stroke-width='4' stroke-dasharray='16 14' stroke-opacity='0.65'/>");
    }
    // decorative_particle (30th)
    return QStringLiteral(
        "<circle cx='120' cy='140' r='24' fill='#38BDF8'/><circle cx='390' cy='120' r='18' fill='#F472B6'/>"
        "<circle cx='260' cy='240' r='32' fill='#FACC15'/><circle cx='140' cy='380' r='20' fill='#34D399'/>"
        "<circle cx='380' cy='360' r='28' fill='#A855F7'/><circle cx='280' cy='110' r='14' fill='#FB923C'/>"
        "<circle cx='240' cy='410' r='16' fill='#7DD3FC'/>");
}

QPainterPath buildMaskPath(const ClipItem& clip, int width, int height) {
    const double cx = width * (0.5 + clip.maskX);
    const double cy = height * (0.5 + clip.maskY);
    const double mw = std::max(8.0, width * std::clamp(clip.maskWidth, 0.05, 1.0));
    const double mh = std::max(8.0, height * std::clamp(clip.maskHeight, 0.05, 1.0));
    const QRectF r(cx - mw / 2.0, cy - mh / 2.0, mw, mh);

    QPainterPath path;
    const QString shape = clip.maskShape;
    if (shape == QStringLiteral("rect")) {
        path.addRect(r);
    } else if (shape == QStringLiteral("rounded_rect")) {
        const double rad = std::min(mw, mh) * std::clamp(clip.maskCornerRadius, 0.0, 0.5);
        path.addRoundedRect(r, rad, rad);
    } else if (shape == QStringLiteral("circle")) {
        const double d = std::min(mw, mh);
        path.addEllipse(QRectF(cx - d / 2.0, cy - d / 2.0, d, d));
    } else if (shape == QStringLiteral("ellipse")) {
        path.addEllipse(r);
    } else if (shape == QStringLiteral("triangle")) {
        path.moveTo(cx, r.top());
        path.lineTo(r.right(), r.bottom());
        path.lineTo(r.left(), r.bottom());
        path.closeSubpath();
    } else if (shape == QStringLiteral("diamond")) {
        path.moveTo(cx, r.top());
        path.lineTo(r.right(), cy);
        path.lineTo(cx, r.bottom());
        path.lineTo(r.left(), cy);
        path.closeSubpath();
    } else if (shape == QStringLiteral("hexagon")) {
        for (int i = 0; i < 6; ++i) {
            const double ang = (i * 60.0 - 90.0) * kPi / 180.0;
            const QPointF pt(cx + (mw / 2.0) * std::cos(ang), cy + (mh / 2.0) * std::sin(ang));
            if (i == 0) path.moveTo(pt);
            else path.lineTo(pt);
        }
        path.closeSubpath();
    } else if (shape == QStringLiteral("star")) {
        for (int i = 0; i < 10; ++i) {
            const double radScale = (i % 2 == 0) ? 1.0 : 0.44;
            const double ang = (i * 36.0 - 90.0) * kPi / 180.0;
            const QPointF pt(cx + (mw / 2.0) * radScale * std::cos(ang),
                             cy + (mh / 2.0) * radScale * std::sin(ang));
            if (i == 0) path.moveTo(pt);
            else path.lineTo(pt);
        }
        path.closeSubpath();
    } else if (shape == QStringLiteral("heart")) {
        const double sx = mw / 2.0, sy = mh / 2.0;
        path.moveTo(cx, cy + sy * 0.85);
        path.cubicTo(cx - sx * 1.15, cy + sy * 0.15, cx - sx * 1.10, cy - sy * 0.85, cx, cy - sy * 0.28);
        path.cubicTo(cx + sx * 1.10, cy - sy * 0.85, cx + sx * 1.15, cy + sy * 0.15, cx, cy + sy * 0.85);
        path.closeSubpath();
    } else if (shape == QStringLiteral("custom") && !clip.maskCustomPoints.trimmed().isEmpty()) {
        const QStringList pts = clip.maskCustomPoints.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        bool first = true;
        for (const QString& token : pts) {
            const QStringList xy = token.split(QLatin1Char(','));
            if (xy.size() != 2) continue;
            const QPointF pt(xy[0].toDouble() * width, xy[1].toDouble() * height);
            if (first) { path.moveTo(pt); first = false; }
            else path.lineTo(pt);
        }
        if (!first) path.closeSubpath();
    } else {
        path.addRect(QRectF(0, 0, width, height));
    }

    if (std::abs(clip.maskRotation) > 0.1) {
        QTransform tr;
        tr.translate(cx, cy);
        tr.rotate(clip.maskRotation);
        tr.translate(-cx, -cy);
        path = tr.map(path);
    }
    return path;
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
        subTrackId = timeline->addTrack(QStringLiteral("subtitle"), QStringLiteral("Captions 1"));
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
        QVariantMap{{QStringLiteral("id"), QStringLiteral("subscribe")}, {QStringLiteral("name"), QStringLiteral("Subscribe")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#E11D48")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("like")}, {QStringLiteral("name"), QStringLiteral("Like")}, {QStringLiteral("anim"), QStringLiteral("pop")}, {QStringLiteral("accent"), QStringLiteral("#2563EB")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("follow")}, {QStringLiteral("name"), QStringLiteral("Follow")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#7C3AED")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("bell")}, {QStringLiteral("name"), QStringLiteral("Bell Notification")}, {QStringLiteral("anim"), QStringLiteral("wiggle")}, {QStringLiteral("accent"), QStringLiteral("#FBBF24")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("heart")}, {QStringLiteral("name"), QStringLiteral("Heart")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#F43F5E")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("star")}, {QStringLiteral("name"), QStringLiteral("Star")}, {QStringLiteral("anim"), QStringLiteral("spin")}, {QStringLiteral("accent"), QStringLiteral("#FACC15")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("fire")}, {QStringLiteral("name"), QStringLiteral("Fire")}, {QStringLiteral("anim"), QStringLiteral("wiggle")}, {QStringLiteral("accent"), QStringLiteral("#F97316")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("sparkles")}, {QStringLiteral("name"), QStringLiteral("Sparkles")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#38BDF8")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("thumbs_up")}, {QStringLiteral("name"), QStringLiteral("Thumbs Up")}, {QStringLiteral("anim"), QStringLiteral("bounce")}, {QStringLiteral("accent"), QStringLiteral("#10B981")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("check_mark")}, {QStringLiteral("name"), QStringLiteral("Check Mark")}, {QStringLiteral("anim"), QStringLiteral("pop")}, {QStringLiteral("accent"), QStringLiteral("#22C55E")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("arrow_pointer")}, {QStringLiteral("name"), QStringLiteral("Arrow Pointer")}, {QStringLiteral("anim"), QStringLiteral("float")}, {QStringLiteral("accent"), QStringLiteral("#38BDF8")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("speech_bubble")}, {QStringLiteral("name"), QStringLiteral("Speech Bubble")}, {QStringLiteral("anim"), QStringLiteral("float")}, {QStringLiteral("accent"), QStringLiteral("#0EA5E9")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("laughing_emoji")}, {QStringLiteral("name"), QStringLiteral("Laughing Emoji")}, {QStringLiteral("anim"), QStringLiteral("bounce")}, {QStringLiteral("accent"), QStringLiteral("#FACC15")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("thinking_emoji")}, {QStringLiteral("name"), QStringLiteral("Thinking Emoji")}, {QStringLiteral("anim"), QStringLiteral("wiggle")}, {QStringLiteral("accent"), QStringLiteral("#FACC15")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("surprise_emoji")}, {QStringLiteral("name"), QStringLiteral("Surprise Emoji")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#FACC15")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("celebration")}, {QStringLiteral("name"), QStringLiteral("Celebration")}, {QStringLiteral("anim"), QStringLiteral("wiggle")}, {QStringLiteral("accent"), QStringLiteral("#F59E0B")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("confetti")}, {QStringLiteral("name"), QStringLiteral("Confetti")}, {QStringLiteral("anim"), QStringLiteral("float")}, {QStringLiteral("accent"), QStringLiteral("#F472B6")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("loading")}, {QStringLiteral("name"), QStringLiteral("Loading")}, {QStringLiteral("anim"), QStringLiteral("spin")}, {QStringLiteral("accent"), QStringLiteral("#38BDF8")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("new_badge")}, {QStringLiteral("name"), QStringLiteral("New Badge")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#10B981")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("sale_badge")}, {QStringLiteral("name"), QStringLiteral("Sale Badge")}, {QStringLiteral("anim"), QStringLiteral("wiggle")}, {QStringLiteral("accent"), QStringLiteral("#EF4444")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("location_pin")}, {QStringLiteral("name"), QStringLiteral("Location Pin")}, {QStringLiteral("anim"), QStringLiteral("bounce")}, {QStringLiteral("accent"), QStringLiteral("#F43F5E")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("camera")}, {QStringLiteral("name"), QStringLiteral("Camera")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#38BDF8")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("microphone")}, {QStringLiteral("name"), QStringLiteral("Microphone")}, {QStringLiteral("anim"), QStringLiteral("float")}, {QStringLiteral("accent"), QStringLiteral("#38BDF8")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("music_note")}, {QStringLiteral("name"), QStringLiteral("Music Note")}, {QStringLiteral("anim"), QStringLiteral("float")}, {QStringLiteral("accent"), QStringLiteral("#EC4899")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("play_button")}, {QStringLiteral("name"), QStringLiteral("Play Button")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#2563EB")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("social_icons")}, {QStringLiteral("name"), QStringLiteral("Social Media Icons")}, {QStringLiteral("anim"), QStringLiteral("float")}, {QStringLiteral("accent"), QStringLiteral("#EC4899")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("animated_ring")}, {QStringLiteral("name"), QStringLiteral("Animated Ring")}, {QStringLiteral("anim"), QStringLiteral("spin")}, {QStringLiteral("accent"), QStringLiteral("#38BDF8")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("neon_line")}, {QStringLiteral("name"), QStringLiteral("Neon Line")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#7DD3FC")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("animated_frame")}, {QStringLiteral("name"), QStringLiteral("Animated Frame")}, {QStringLiteral("anim"), QStringLiteral("pulse")}, {QStringLiteral("accent"), QStringLiteral("#22B8E6")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("decorative_particle")}, {QStringLiteral("name"), QStringLiteral("Decorative Particle")}, {QStringLiteral("anim"), QStringLiteral("float")}, {QStringLiteral("accent"), QStringLiteral("#A855F7")}}
    };
}

QString SubtitleCodec::generateStickerSvg(const QString& stickerId) {
    const QString dir = MediaManager::cacheBaseDir() + QStringLiteral("/stickers");
    QDir().mkpath(dir);
    const QString outPath = dir + QStringLiteral("/%1.svg").arg(stickerId);
    const QString svg = QStringLiteral(
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 512 512'>"
        "<defs><linearGradient id='g1' x1='0%' y1='0%' x2='100%' y2='100%'>"
        "<stop offset='0%' stop-color='#2563EB'/><stop offset='100%' stop-color='#A855F7'/>"
        "</linearGradient></defs>%1</svg>").arg(stickerBodyForId(stickerId));
    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return {};
    f.write(svg.toUtf8());
    return outPath;
}

QString SubtitleCodec::rasterizeStickerPng(const QString& svgPath, int width, int height) const {
    if (svgPath.isEmpty() || !QFileInfo::exists(svgPath)) return {};
    const QString outDir = MediaManager::cacheBaseDir() + QStringLiteral("/stickers/png");
    QDir().mkpath(outDir);
    const QString outPath = outDir + QStringLiteral("/%1_%2x%3.png")
                                         .arg(QFileInfo(svgPath).completeBaseName()).arg(width).arg(height);
    if (QFileInfo::exists(outPath) && QFileInfo(outPath).size() > 0) return outPath;

    QSvgRenderer renderer(svgPath);
    if (!renderer.isValid()) return {};
    QImage img(width, height, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderer.render(&p, QRectF(0, 0, width, height));
    p.end();
    if (!img.save(outPath, "PNG")) return {};
    return outPath;
}

QVariantList SubtitleCodec::titleTemplatesVariant() const {
    // 30 editable professional title templates with genuine typography, colors, gradients, anchors, & animations
    return {
        makeTemplate(QStringLiteral("minimal_lower_third"), QStringLiteral("Minimal Lower Third"), QStringLiteral("Lower Third"), QStringLiteral("Speaker Name — Role"), QStringLiteral("Segoe UI"), 42, 600, QStringLiteral("#F8FAFC"), QStringLiteral("#000000"), 1.5, QStringLiteral("#0F172A"), 0.72, false, QStringLiteral("#FFFFFF"), QStringLiteral("#38BDF8"), QStringLiteral("bottom_left"), QStringLiteral("slide_left"), 0.5, QStringLiteral("left"), 0.5),
        makeTemplate(QStringLiteral("modern_lower_third"), QStringLiteral("Modern Lower Third"), QStringLiteral("Lower Third"), QStringLiteral("ALEX RIVERA · DIRECTOR"), QStringLiteral("Segoe UI"), 44, 800, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 0.0, QStringLiteral("#2563EB"), 0.88, false, QStringLiteral("#38BDF8"), QStringLiteral("#2563EB"), QStringLiteral("bottom_left"), QStringLiteral("slide_left"), 0.45, QStringLiteral("left"), 1.5),
        makeTemplate(QStringLiteral("cinematic_title"), QStringLiteral("Cinematic Title"), QStringLiteral("Title"), QStringLiteral("THE HORIZON"), QStringLiteral("Georgia"), 74, 600, QStringLiteral("#F8FAFC"), QStringLiteral("#000000"), 1.0, QStringLiteral("#000000"), 0.0, false, QStringLiteral("#FFFFFF"), QStringLiteral("#CBD5E1"), QStringLiteral("center"), QStringLiteral("fade"), 1.1, QStringLiteral("center"), 10.0),
        makeTemplate(QStringLiteral("bold_intro"), QStringLiteral("Bold Intro"), QStringLiteral("Intro"), QStringLiteral("LET'S BEGIN"), QStringLiteral("Segoe UI"), 88, 900, QStringLiteral("#FACC15"), QStringLiteral("#0F172A"), 5.0, QStringLiteral("#000000"), 0.0, false, QStringLiteral("#FACC15"), QStringLiteral("#F97316"), QStringLiteral("center"), QStringLiteral("pop"), 0.45, QStringLiteral("center"), 2.0),
        makeTemplate(QStringLiteral("subtitle_bar"), QStringLiteral("Subtitle Bar"), QStringLiteral("Caption"), QStringLiteral("Clean readable subtitle bar"), QStringLiteral("Segoe UI"), 38, 600, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 0.0, QStringLiteral("#000000"), 0.72, false, QStringLiteral("#FFFFFF"), QStringLiteral("#FFFFFF"), QStringLiteral("bottom"), QStringLiteral("fade"), 0.25),
        makeTemplate(QStringLiteral("social_caption"), QStringLiteral("Social Media Caption"), QStringLiteral("Social"), QStringLiteral("WATCH UNTIL THE END"), QStringLiteral("Segoe UI"), 56, 900, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 6.0, QStringLiteral("#000000"), 0.0, false, QStringLiteral("#FFFFFF"), QStringLiteral("#38BDF8"), QStringLiteral("center"), QStringLiteral("bounce"), 0.4),
        makeTemplate(QStringLiteral("gradient_title"), QStringLiteral("Gradient Title"), QStringLiteral("Title"), QStringLiteral("FUTURE VISION"), QStringLiteral("Segoe UI"), 78, 800, QStringLiteral("#38BDF8"), QStringLiteral("#0F172A"), 2.0, QStringLiteral("#000000"), 0.0, true, QStringLiteral("#38BDF8"), QStringLiteral("#A855F7"), QStringLiteral("center"), QStringLiteral("slide_up"), 0.65, QStringLiteral("center"), 2.0),
        makeTemplate(QStringLiteral("neon_title"), QStringLiteral("Neon Title"), QStringLiteral("Stylize"), QStringLiteral("NIGHT DRIVE"), QStringLiteral("Segoe UI"), 76, 800, QStringLiteral("#7DD3FC"), QStringLiteral("#0EA5E9"), 4.0, QStringLiteral("#020617"), 0.35, true, QStringLiteral("#22D3EE"), QStringLiteral("#F472B6"), QStringLiteral("center"), QStringLiteral("pop"), 0.5, QStringLiteral("center"), 4.0),
        makeTemplate(QStringLiteral("glowing_title"), QStringLiteral("Glowing Title"), QStringLiteral("Stylize"), QStringLiteral("PURE ENERGY"), QStringLiteral("Segoe UI"), 72, 700, QStringLiteral("#FEF08A"), QStringLiteral("#F59E0B"), 3.0, QStringLiteral("#000000"), 0.0, true, QStringLiteral("#FEF08A"), QStringLiteral("#FB923C"), QStringLiteral("center"), QStringLiteral("fade"), 0.8, QStringLiteral("center"), 3.0),
        makeTemplate(QStringLiteral("3d_style_title"), QStringLiteral("3D-style Title"), QStringLiteral("Stylize"), QStringLiteral("EPIC MOMENT"), QStringLiteral("Segoe UI"), 82, 900, QStringLiteral("#FFFFFF"), QStringLiteral("#1D4ED8"), 7.0, QStringLiteral("#000000"), 0.0, true, QStringLiteral("#E0F2FE"), QStringLiteral("#38BDF8"), QStringLiteral("center"), QStringLiteral("zoom"), 0.55),
        makeTemplate(QStringLiteral("kinetic_typography"), QStringLiteral("Kinetic Typography"), QStringLiteral("Animation"), QStringLiteral("MOVE FAST CREATE"), QStringLiteral("Segoe UI"), 72, 900, QStringLiteral("#F8FAFC"), QStringLiteral("#000000"), 3.0, QStringLiteral("#0EA5E9"), 0.82, false, QStringLiteral("#FFFFFF"), QStringLiteral("#38BDF8"), QStringLiteral("center"), QStringLiteral("slide_up"), 0.4, QStringLiteral("center"), 3.0),
        makeTemplate(QStringLiteral("typewriter_title"), QStringLiteral("Typewriter Title"), QStringLiteral("Animation"), QStringLiteral("Day 01 — The Journey Begins"), QStringLiteral("Consolas"), 48, 700, QStringLiteral("#E2E8F0"), QStringLiteral("#000000"), 2.0, QStringLiteral("#0F172A"), 0.55, false, QStringLiteral("#FFFFFF"), QStringLiteral("#38BDF8"), QStringLiteral("center"), QStringLiteral("typewriter"), 1.6, QStringLiteral("left"), 1.0),
        makeTemplate(QStringLiteral("word_highlight"), QStringLiteral("Word Highlight"), QStringLiteral("Social"), QStringLiteral("KEY INSIGHT"), QStringLiteral("Segoe UI"), 62, 900, QStringLiteral("#0F172A"), QStringLiteral("#000000"), 0.0, QStringLiteral("#FACC15"), 0.96, false, QStringLiteral("#FACC15"), QStringLiteral("#FDE047"), QStringLiteral("center"), QStringLiteral("pop"), 0.35),
        makeTemplate(QStringLiteral("animated_headline"), QStringLiteral("Animated Headline"), QStringLiteral("Animation"), QStringLiteral("BREAKING STORY"), QStringLiteral("Segoe UI"), 66, 900, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 2.0, QStringLiteral("#DC2626"), 0.92, false, QStringLiteral("#FFFFFF"), QStringLiteral("#FCA5A5"), QStringLiteral("top"), QStringLiteral("reveal"), 0.55, QStringLiteral("center"), 2.0),
        makeTemplate(QStringLiteral("news_headline"), QStringLiteral("News Headline"), QStringLiteral("Broadcast"), QStringLiteral("LIVE UPDATE · WORLD DESK"), QStringLiteral("Segoe UI"), 44, 800, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 0.0, QStringLiteral("#1E3A8A"), 0.92, false, QStringLiteral("#FFFFFF"), QStringLiteral("#93C5FD"), QStringLiteral("bottom"), QStringLiteral("slide_left"), 0.4, QStringLiteral("left"), 1.2),
        makeTemplate(QStringLiteral("documentary_title"), QStringLiteral("Documentary Title"), QStringLiteral("Title"), QStringLiteral("ARCHIVE 1998"), QStringLiteral("Georgia"), 58, 400, QStringLiteral("#F1F5F9"), QStringLiteral("#000000"), 1.0, QStringLiteral("#000000"), 0.42, false, QStringLiteral("#FFFFFF"), QStringLiteral("#CBD5E1"), QStringLiteral("bottom_left"), QStringLiteral("fade"), 1.0, QStringLiteral("left"), 6.0),
        makeTemplate(QStringLiteral("film_credits"), QStringLiteral("Film Credits"), QStringLiteral("Credits"), QStringLiteral("Directed by\nOR Studio Creator"), QStringLiteral("Georgia"), 42, 400, QStringLiteral("#E2E8F0"), QStringLiteral("#000000"), 0.0, QStringLiteral("#000000"), 0.0, false, QStringLiteral("#FFFFFF"), QStringLiteral("#CBD5E1"), QStringLiteral("center"), QStringLiteral("slide_up"), 1.4, QStringLiteral("center"), 2.5),
        makeTemplate(QStringLiteral("podcast_title"), QStringLiteral("Podcast Title"), QStringLiteral("Social"), QStringLiteral("EP. 12 · CREATIVE TALK"), QStringLiteral("Segoe UI"), 52, 800, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 2.0, QStringLiteral("#6D28D9"), 0.85, true, QStringLiteral("#C4B5FD"), QStringLiteral("#FFFFFF"), QStringLiteral("bottom_left"), QStringLiteral("slide_up"), 0.5, QStringLiteral("left"), 1.5),
        makeTemplate(QStringLiteral("youtube_subscribe"), QStringLiteral("YouTube Subscribe"), QStringLiteral("Social"), QStringLiteral("SUBSCRIBE & LIKE"), QStringLiteral("Segoe UI"), 52, 900, QStringLiteral("#FFFFFF"), QStringLiteral("#7F1D1D"), 2.0, QStringLiteral("#E11D48"), 0.95, false, QStringLiteral("#FFFFFF"), QStringLiteral("#FECDD3"), QStringLiteral("bottom"), QStringLiteral("bounce"), 0.45),
        makeTemplate(QStringLiteral("callout_label"), QStringLiteral("Callout Label"), QStringLiteral("Label"), QStringLiteral("Important Detail"), QStringLiteral("Segoe UI"), 38, 700, QStringLiteral("#7DD3FC"), QStringLiteral("#0F172A"), 2.0, QStringLiteral("#0F172A"), 0.82, false, QStringLiteral("#7DD3FC"), QStringLiteral("#38BDF8"), QStringLiteral("top_left"), QStringLiteral("reveal"), 0.45, QStringLiteral("left"), 0.8),
        makeTemplate(QStringLiteral("location_tag"), QStringLiteral("Location Tag"), QStringLiteral("Label"), QStringLiteral("DHAKA · BANGLADESH"), QStringLiteral("Segoe UI"), 36, 700, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 0.0, QStringLiteral("#0EA5E9"), 0.82, false, QStringLiteral("#FFFFFF"), QStringLiteral("#BAE6FD"), QStringLiteral("top_left"), QStringLiteral("slide_left"), 0.45, QStringLiteral("left"), 2.5),
        makeTemplate(QStringLiteral("chapter_title"), QStringLiteral("Chapter Title"), QStringLiteral("Title"), QStringLiteral("CHAPTER 02 · DISCOVERY"), QStringLiteral("Segoe UI"), 60, 700, QStringLiteral("#F8FAFC"), QStringLiteral("#000000"), 2.0, QStringLiteral("#000000"), 0.35, true, QStringLiteral("#F8FAFC"), QStringLiteral("#38BDF8"), QStringLiteral("center"), QStringLiteral("reveal"), 0.7, QStringLiteral("center"), 4.0),
        makeTemplate(QStringLiteral("split_title"), QStringLiteral("Split Title"), QStringLiteral("Title"), QStringLiteral("BEFORE  |  AFTER"), QStringLiteral("Segoe UI"), 64, 800, QStringLiteral("#FFFFFF"), QStringLiteral("#0F172A"), 4.0, QStringLiteral("#000000"), 0.0, true, QStringLiteral("#34D399"), QStringLiteral("#38BDF8"), QStringLiteral("center"), QStringLiteral("zoom"), 0.55, QStringLiteral("center"), 3.0),
        makeTemplate(QStringLiteral("vertical_social_title"), QStringLiteral("Vertical Social Title"), QStringLiteral("Social"), QStringLiteral("TOP TIP"), QStringLiteral("Segoe UI"), 56, 900, QStringLiteral("#FDE047"), QStringLiteral("#0F172A"), 4.0, QStringLiteral("#0F172A"), 0.7, false, QStringLiteral("#FDE047"), QStringLiteral("#F97316"), QStringLiteral("center"), QStringLiteral("pop"), 0.4, QStringLiteral("center"), 2.0, true),
        makeTemplate(QStringLiteral("minimal_quote"), QStringLiteral("Minimal Quote"), QStringLiteral("Quote"), QStringLiteral("“Design is intelligence made visible.”"), QStringLiteral("Georgia"), 48, 500, QStringLiteral("#F8FAFC"), QStringLiteral("#000000"), 1.0, QStringLiteral("#0F172A"), 0.38, false, QStringLiteral("#FFFFFF"), QStringLiteral("#CBD5E1"), QStringLiteral("center"), QStringLiteral("fade"), 0.9, QStringLiteral("center"), 0.5),
        makeTemplate(QStringLiteral("number_counter"), QStringLiteral("Animated Number Counter"), QStringLiteral("Animation"), QStringLiteral("100%"), QStringLiteral("Consolas"), 96, 900, QStringLiteral("#34D399"), QStringLiteral("#064E3B"), 4.0, QStringLiteral("#000000"), 0.0, true, QStringLiteral("#34D399"), QStringLiteral("#38BDF8"), QStringLiteral("center"), QStringLiteral("pop"), 0.5, QStringLiteral("center"), 4.0),
        makeTemplate(QStringLiteral("retro_title"), QStringLiteral("Retro Title"), QStringLiteral("Stylize"), QStringLiteral("REWIND 1989"), QStringLiteral("Consolas"), 70, 900, QStringLiteral("#FB923C"), QStringLiteral("#4C0519"), 4.5, QStringLiteral("#1E1B4B"), 0.45, true, QStringLiteral("#FACC15"), QStringLiteral("#EC4899"), QStringLiteral("center"), QStringLiteral("zoom"), 0.6, QStringLiteral("center"), 3.5),
        makeTemplate(QStringLiteral("elegant_serif"), QStringLiteral("Elegant Serif Title"), QStringLiteral("Title"), QStringLiteral("Timeless Moments"), QStringLiteral("Georgia"), 68, 500, QStringLiteral("#FEF3C7"), QStringLiteral("#000000"), 1.5, QStringLiteral("#000000"), 0.0, true, QStringLiteral("#FEF3C7"), QStringLiteral("#F59E0B"), QStringLiteral("center"), QStringLiteral("fade"), 1.0, QStringLiteral("center"), 3.0),
        makeTemplate(QStringLiteral("modern_tech"), QStringLiteral("Modern Tech Title"), QStringLiteral("Title"), QStringLiteral("SYSTEM // ONLINE"), QStringLiteral("Consolas"), 60, 800, QStringLiteral("#38BDF8"), QStringLiteral("#082F49"), 3.0, QStringLiteral("#020617"), 0.78, true, QStringLiteral("#22D3EE"), QStringLiteral("#60A5FA"), QStringLiteral("center"), QStringLiteral("typewriter"), 1.0, QStringLiteral("center"), 3.5),
        makeTemplate(QStringLiteral("cinematic_end_screen"), QStringLiteral("Cinematic End Screen"), QStringLiteral("Credits"), QStringLiteral("Thanks for Watching"), QStringLiteral("Georgia"), 64, 600, QStringLiteral("#FFFFFF"), QStringLiteral("#000000"), 1.0, QStringLiteral("#090D16"), 0.72, false, QStringLiteral("#FFFFFF"), QStringLiteral("#94A3B8"), QStringLiteral("center"), QStringLiteral("fade"), 1.2, QStringLiteral("center"), 4.0)
    };
}

QString SubtitleCodec::userPresetsFilePath() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/ORStudioPro");
    QDir().mkpath(base);
    return base + QStringLiteral("/text_presets.json");
}

QVariantList SubtitleCodec::listUserTextPresets() const {
    QFile f(userPresetsFilePath());
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return {};
    QVariantList out;
    for (const auto& v : doc.array()) out.append(v.toObject().toVariantMap());
    return out;
}

bool SubtitleCodec::saveUserTextPreset(const QString& name, const QVariantMap& style) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return false;
    QJsonArray arr;
    for (const auto& v : listUserTextPresets()) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("name")).toString() != trimmed) {
            arr.append(QJsonObject::fromVariantMap(m));
        }
    }
    QVariantMap entry = style;
    entry.insert(QStringLiteral("name"), trimmed);
    entry.insert(QStringLiteral("id"), QStringLiteral("usr_%1").arg(trimmed.toLower().replace(QLatin1Char(' '), QLatin1Char('_'))));
    arr.append(QJsonObject::fromVariantMap(entry));
    QSaveFile sf(userPresetsFilePath());
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    sf.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    if (!sf.commit()) return false;
    emit userPresetsChanged();
    return true;
}

bool SubtitleCodec::removeUserTextPreset(const QString& name) {
    QJsonArray arr;
    bool removed = false;
    for (const auto& v : listUserTextPresets()) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("name")).toString() == name) {
            removed = true;
            continue;
        }
        arr.append(QJsonObject::fromVariantMap(m));
    }
    if (!removed) return false;
    QSaveFile sf(userPresetsFilePath());
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    sf.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    if (!sf.commit()) return false;
    emit userPresetsChanged();
    return true;
}

QImage SubtitleCodec::renderStyledTextImage(const ClipItem& clip, int canvasW, int canvasH, double clipTimeSec) {
    QImage img(std::max(64, canvasW), std::max(64, canvasH), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QString text = clip.textContent.isEmpty() ? clip.name : clip.textContent;
    if (text.isEmpty()) return img;
    if (clip.textVertical) {
        QStringList chars;
        for (const QChar ch : text) chars << QString(ch);
        text = chars.join(QLatin1Char('\n'));
    }

    // Compute animation progress
    double alpha = std::clamp(clip.opacity, 0.0, 1.0);
    double dx = 0.0, dy = 0.0, scaleMul = 1.0, clipReveal = 1.0;
    const double durSec = std::max(0.2, static_cast<double>(clip.durationTicks) / RationalTime::kTicksPerSecond);
    const double animDur = std::clamp(clip.textAnimDurationSec, 0.1, durSec * 0.6);

    if (clipTimeSec >= 0.0) {
        if (clip.textAnimationIn != QStringLiteral("none") && clipTimeSec < animDur) {
            const double t = std::clamp(clipTimeSec / animDur, 0.0, 1.0);
            const double e = TimelineModel::applyEasing(clip.textAnimEasing, t);
            if (clip.textAnimationIn == QStringLiteral("fade")) {
                alpha *= e;
            } else if (clip.textAnimationIn == QStringLiteral("slide_up")) {
                dy += (1.0 - e) * canvasH * 0.08;
                alpha *= e;
            } else if (clip.textAnimationIn == QStringLiteral("slide_left")) {
                dx += (1.0 - e) * canvasW * 0.10;
                alpha *= e;
            } else if (clip.textAnimationIn == QStringLiteral("pop")) {
                scaleMul *= (0.45 + 0.55 * e);
                alpha *= std::min(1.0, t * 2.5);
            } else if (clip.textAnimationIn == QStringLiteral("bounce")) {
                const double b = (t < 0.7) ? (1.12 * (t / 0.7)) : (1.12 - 0.12 * ((t - 0.7) / 0.3));
                scaleMul *= std::max(0.2, b);
                alpha *= std::min(1.0, t * 3.0);
            } else if (clip.textAnimationIn == QStringLiteral("zoom")) {
                scaleMul *= (1.45 - 0.45 * e);
                alpha *= e;
            } else if (clip.textAnimationIn == QStringLiteral("reveal")) {
                clipReveal = e;
            } else if (clip.textAnimationIn == QStringLiteral("typewriter")) {
                const int keep = std::max(1, static_cast<int>(std::llround(text.size() * t)));
                text = text.left(keep);
            }
        }
        if (clip.textAnimationOut == QStringLiteral("fade") && clipTimeSec > (durSec - animDur)) {
            const double t = std::clamp((durSec - clipTimeSec) / animDur, 0.0, 1.0);
            alpha *= t;
        }
    }

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setOpacity(std::clamp(alpha, 0.0, 1.0));

    const int pxSize = std::max(14, static_cast<int>(std::llround(clip.textFontSize * (canvasH / 1080.0))));
    QFont font(clip.fontFamily.isEmpty() ? QStringLiteral("Segoe UI") : clip.fontFamily);
    font.setPixelSize(pxSize);
    font.setWeight(static_cast<QFont::Weight>(std::clamp(clip.textFontWeight, 300, 900)));
    if (std::abs(clip.textLetterSpacing) > 0.05) {
        font.setLetterSpacing(QFont::AbsoluteSpacing, clip.textLetterSpacing * (canvasH / 1080.0));
    }
    p.setFont(font);

    const QStringList lines = text.split(QLatin1Char('\n'));
    QFontMetrics fm(font);
    int maxW = 0;
    for (const QString& ln : lines) maxW = std::max(maxW, fm.horizontalAdvance(ln));
    const int lineH = static_cast<int>(std::llround(fm.height() * std::clamp(clip.textLineHeight, 0.8, 2.5)));
    const int blockH = std::max(lineH, lineH * static_cast<int>(lines.size()));

    double cx = canvasW * 0.5;
    double cy = canvasH * 0.82;
    if (clip.textAnchor == QStringLiteral("center")) { cy = canvasH * 0.50; }
    else if (clip.textAnchor == QStringLiteral("top")) { cy = canvasH * 0.16; }
    else if (clip.textAnchor == QStringLiteral("bottom_left")) { cx = canvasW * 0.08 + maxW * 0.5; cy = canvasH * 0.82; }
    else if (clip.textAnchor == QStringLiteral("top_left")) { cx = canvasW * 0.08 + maxW * 0.5; cy = canvasH * 0.15; }
    cx += clip.posX * (canvasW / 1920.0) + dx;
    cy += clip.posY * (canvasH / 1080.0) + dy;

    p.translate(cx, cy);
    p.rotate(clip.rotation);
    p.scale(clip.scale * scaleMul, clip.scale * scaleMul);

    const int padX = std::max(14, pxSize / 2);
    const int padY = std::max(8, pxSize / 4);
    const QRectF box(-maxW / 2.0 - padX, -blockH / 2.0 - padY, maxW + padX * 2.0, blockH + padY * 2.0);

    if (clipReveal < 0.999) {
        p.setClipRect(QRectF(box.left(), box.top(), box.width() * clipReveal, box.height()));
    }

    if (clip.textBgOpacity > 0.01) {
        QColor bg(clip.textBgColor);
        bg.setAlphaF(std::clamp(clip.textBgOpacity, 0.0, 1.0));
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(box, 10.0, 10.0);
    }

    QPainterPath textPath;
    for (int i = 0; i < lines.size(); ++i) {
        const QString& ln = lines[i];
        const int lw = fm.horizontalAdvance(ln);
        double lx = -lw / 2.0;
        if (clip.textAlign == QStringLiteral("left")) lx = -maxW / 2.0;
        else if (clip.textAlign == QStringLiteral("right")) lx = maxW / 2.0 - lw;
        const double ly = -blockH / 2.0 + i * lineH + fm.ascent();
        textPath.addText(lx, ly, font, ln);
    }

    // Shadow pass
    if (clip.textShadowBlur > 0.5) {
        p.save();
        QColor sc(clip.textShadowColor);
        sc.setAlphaF(0.65);
        p.translate(3, 4);
        p.fillPath(textPath, sc);
        p.restore();
    }

    // Outline stroke pass
    if (clip.textStrokeWidth > 0.1) {
        QPen pen(QColor(clip.textStrokeColor), clip.textStrokeWidth * (canvasH / 1080.0) * 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.strokePath(textPath, pen);
    }

    // Fill (solid or gradient)
    if (clip.textGradientEnabled) {
        QLinearGradient grad(box.left(), box.top(), box.right(), box.bottom());
        grad.setColorAt(0.0, QColor(clip.textGradientStart));
        grad.setColorAt(1.0, QColor(clip.textGradientEnd));
        p.fillPath(textPath, grad);
    } else {
        p.fillPath(textPath, QColor(clip.textColor));
    }

    p.end();
    return img;
}

QString SubtitleCodec::renderStyledTextPng(const ClipItem& clip, int canvasW, int canvasH,
                                           const QString& outPath, double clipTimeSec) {
    const QImage img = renderStyledTextImage(clip, canvasW, canvasH, clipTimeSec);
    if (img.isNull()) return {};
    QDir().mkpath(QFileInfo(outPath).absolutePath());
    return img.save(outPath, "PNG") ? outPath : QString();
}

QImage SubtitleCodec::renderMaskAlphaImage(const ClipItem& clip, int width, int height) {
    QImage img(std::max(16, width), std::max(16, height), QImage::Format_Grayscale8);
    const int bgVal = clip.maskInverted ? 255 : 0;
    const int fgVal = clip.maskInverted ? 0 : static_cast<int>(std::llround(std::clamp(clip.maskOpacity, 0.0, 1.0) * 255.0));
    img.fill(QColor(bgVal, bgVal, bgVal));

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPainterPath path = buildMaskPath(clip, width, height);

    if (clip.maskFeather > 0.005) {
        const int steps = 10;
        const double maxSpread = std::min(width, height) * clip.maskFeather * 0.5;
        for (int i = steps; i >= 1; --i) {
            const double t = static_cast<double>(i) / steps;
            const int v = static_cast<int>(std::llround(bgVal + (fgVal - bgVal) * (1.0 - t * 0.82)));
            QPen pen(QColor(v, v, v), maxSpread * t * 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.strokePath(path, pen);
        }
    }
    p.fillPath(path, QColor(fgVal, fgVal, fgVal));
    p.end();
    return img;
}

QString SubtitleCodec::renderMaskAlphaPng(const ClipItem& clip, int width, int height, const QString& outPath) {
    const QImage img = renderMaskAlphaImage(clip, width, height);
    if (img.isNull()) return {};
    QDir().mkpath(QFileInfo(outPath).absolutePath());
    return img.save(outPath, "PNG") ? outPath : QString();
}

} // namespace orstudio
