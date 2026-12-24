#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <cstdint>

namespace orstudio {

enum class TrackKind {
    Text,
    Subtitle,
    Image,
    Video,
    Audio,
    Adjustment,
    Effects
};

inline QString trackKindToString(TrackKind k) {
    switch (k) {
        case TrackKind::Text:       return QStringLiteral("text");
        case TrackKind::Subtitle:   return QStringLiteral("subtitle");
        case TrackKind::Image:      return QStringLiteral("image");
        case TrackKind::Video:      return QStringLiteral("video");
        case TrackKind::Audio:      return QStringLiteral("audio");
        case TrackKind::Adjustment: return QStringLiteral("adjustment");
        case TrackKind::Effects:    return QStringLiteral("effects");
    }
    return QStringLiteral("video");
}

inline TrackKind trackKindFromString(const QString& s) {
    if (s == QStringLiteral("text")) return TrackKind::Text;
    if (s == QStringLiteral("subtitle")) return TrackKind::Subtitle;
    if (s == QStringLiteral("image")) return TrackKind::Image;
    if (s == QStringLiteral("audio")) return TrackKind::Audio;
    if (s == QStringLiteral("adjustment")) return TrackKind::Adjustment;
    if (s == QStringLiteral("effects")) return TrackKind::Effects;
    return TrackKind::Video;
}

struct KeyframeItem {
    QString id;
    QString property; // "opacity", "scale", "rotation", "posX", "posY", "volume", "exposure", "contrast", "saturation", ...
    int64_t timeTicks = 0; // relative to clip start (0..durationTicks)
    double value = 0.0;
    QString easing = QStringLiteral("linear"); // "linear", "ease_in", "ease_out", "ease_in_out", "hold", "bezier"
    double bezierX1 = 0.42;
    double bezierY1 = 0.0;
    double bezierX2 = 0.58;
    double bezierY2 = 1.0;

    QJsonObject toJson() const;
    static KeyframeItem fromJson(const QJsonObject& obj);
    QVariantMap toVariantMap() const;
};

struct ClipItem {
    QString id;
    QString trackId;
    QString mediaId;
    QString name;
    QString kind; // "video", "audio", "image", "text", "subtitle", "compound"
    QString sourcePath;
    QString thumbnailPath;
    QStringList filmstripFrames; // ordered frame JPG paths for tiled clip filmstrip
    QVariantList waveformPeaks; // normalized 0..1 floats
    int64_t startTicks = 0;
    int64_t durationTicks = 0;
    int64_t sourceInTicks = 0;
    double speed = 1.0;
    bool reversed = false;
    double freezeFrameSec = -1.0;
    double opacity = 1.0;
    double scale = 1.0;
    double rotation = 0.0;
    double posX = 0.0;
    double posY = 0.0;
    double volume = 1.0;
    double pan = 0.0;
    double fadeInSec = 0.0;
    double fadeOutSec = 0.0;
    double eqLow = 0.0;
    double eqMid = 0.0;
    double eqHigh = 0.0;
    double eqMidFreq = 1000.0;
    double highPassHz = 0.0;
    double lowPassHz = 0.0;
    double voiceEnhance = 0.0;
    double duckingAmount = 0.0;
    double pitchSemitones = 0.0;
    double crossfadeSec = 0.0;
    bool monoDownmix = false;
    double compAmount = 0.0;
    double gateAmount = 0.0;
    double denoiseAmount = 0.0;
    double reverbAmount = 0.0;
    bool limiterEnabled = true;
    bool normalizeEnabled = false;
    QString textContent;
    QString linkedClipId;
    QString groupId;
    bool disabled = false;
    bool isCompound = false;
    QJsonArray nestedClips; // saved ClipItem JSON payloads when isCompound == true

    // Basic & extended color grading parameters
    double exposure = 0.0;
    double contrast = 1.0;
    double highlights = 0.0;
    double shadows = 0.0;
    double whites = 0.0;
    double blacks = 0.0;
    double saturation = 1.0;
    double vibrance = 0.0;
    double temperature = 0.0;
    double tint = 0.0;
    double liftR = 0.0, liftG = 0.0, liftB = 0.0;
    double gammaR = 0.0, gammaG = 0.0, gammaB = 0.0;
    double gainR = 0.0, gainG = 0.0, gainB = 0.0;
    QString lutPath;

    // Compositing, overlay, mask, text style & FX stack
    QString blendMode = QStringLiteral("normal");
    QString fitMode = QStringLiteral("fit");
    double cropLeft = 0.0, cropRight = 0.0, cropTop = 0.0, cropBottom = 0.0;
    double borderWidth = 0.0;
    QString borderColor = QStringLiteral("#FFFFFF");
    double shadowBlur = 0.0;
    QString shadowColor = QStringLiteral("#000000");
    double anchorX = 0.5, anchorY = 0.5;
    QString maskShape = QStringLiteral("none");
    double maskWidth = 0.72, maskHeight = 0.72;
    double maskX = 0.0, maskY = 0.0;
    double maskRotation = 0.0;
    double maskFeather = 0.0;
    double maskCornerRadius = 0.12;
    double maskOpacity = 1.0;
    bool maskInverted = false;
    QString maskCustomPoints;

    QString stickerId;
    QString stickerAnim = QStringLiteral("none");

    QString textTemplateId;
    QString fontFamily = QStringLiteral("Segoe UI");
    int textFontWeight = 700;
    QString textAlign = QStringLiteral("center");
    double textLetterSpacing = 0.0;
    double textLineHeight = 1.15;
    bool textGradientEnabled = false;
    QString textGradientStart = QStringLiteral("#FFFFFF");
    QString textGradientEnd = QStringLiteral("#38BDF8");
    QString textShadowColor = QStringLiteral("#000000");
    double textShadowBlur = 6.0;
    QString textBgColor = QStringLiteral("#000000");
    double textBgOpacity = 0.0;
    QString textAnchor = QStringLiteral("bottom");
    QString textAnimationIn = QStringLiteral("none");
    QString textAnimationOut = QStringLiteral("none");
    double textAnimDurationSec = 0.6;
    QString textAnimEasing = QStringLiteral("ease_out");

    QString textColor = QStringLiteral("#FFFFFF");
    QString textStrokeColor = QStringLiteral("#000000");
    double textStrokeWidth = 2.0;
    int textFontSize = 48;
    bool textVertical = false;
    QJsonArray effects;

    QList<KeyframeItem> keyframes;

    double basePropertyValue(const QString& key) const;
    QJsonObject toJson() const;
    static ClipItem fromJson(const QJsonObject& obj);
    QVariantMap toVariantMap() const;
};

struct TransitionItem {
    QString id;
    QString trackId;
    QString type; // 30 transition ids registered in EffectRegistry
    QString label;
    int64_t startTicks = 0;
    int64_t durationTicks = 0;
    double softness = 0.15;
    QString color = QStringLiteral("#000000");
    bool enabled = true;

    QJsonObject toJson() const;
    static TransitionItem fromJson(const QJsonObject& obj);
    QVariantMap toVariantMap() const;
};

struct TrackItem {
    QString id;
    QString name;
    TrackKind kind = TrackKind::Video;
    bool locked = false;
    bool visible = true;
    bool muted = false;
    bool solo = false;
    bool syncLocked = true;
    double volume = 1.0;
    double pan = 0.0;
    int heightPx = 56;
    bool isMainTrack = false;
    QList<ClipItem> clips;
    QList<TransitionItem> transitions;

    QJsonObject toJson() const;
    static TrackItem fromJson(const QJsonObject& obj);
    QVariantMap toVariantMap() const;
};

struct MarkerItem {
    QString id;
    QString label;
    QString color;
    int64_t positionTicks = 0;

    QJsonObject toJson() const;
    static MarkerItem fromJson(const QJsonObject& obj);
    QVariantMap toVariantMap() const;
};

} // namespace orstudio
