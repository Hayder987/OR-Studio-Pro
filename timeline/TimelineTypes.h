#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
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

struct ClipItem {
    QString id;
    QString trackId;
    QString mediaId;
    QString name;
    QString kind; // "video", "audio", "image", "text", "subtitle"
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
    double fadeInSec = 0.0;
    double fadeOutSec = 0.0;
    QString textContent;
    QString linkedClipId;
    QString groupId;
    bool disabled = false;

    // Basic color grading parameters
    double exposure = 0.0;
    double contrast = 1.0;
    double highlights = 0.0;
    double shadows = 0.0;
    double saturation = 1.0;
    double temperature = 0.0;

    QJsonObject toJson() const;
    static ClipItem fromJson(const QJsonObject& obj);
    QVariantMap toVariantMap() const;
};

struct TransitionItem {
    QString id;
    QString trackId;
    QString type; // "dissolve", "dip_black", "dip_white", "slide", "zoom", "wipe", "glitch"
    QString label;
    int64_t startTicks = 0;
    int64_t durationTicks = 0;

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
