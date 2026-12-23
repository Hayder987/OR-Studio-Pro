#pragma once

#include "timeline/TimelineModel.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>

namespace orstudio {

struct SubtitleCue {
    int index = 0;
    int64_t startMs = 0;
    int64_t endMs = 0;
    QString text;
};

class SubtitleCodec : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList stickerPresets READ stickerPresetsVariant CONSTANT)

public:
    explicit SubtitleCodec(QObject* parent = nullptr);

    static QList<SubtitleCue> parseSrt(const QString& text);
    static QList<SubtitleCue> parseVtt(const QString& text);
    static QList<SubtitleCue> parseFile(const QString& filePath);
    static QString serializeSrt(const QList<SubtitleCue>& cues);
    static QString serializeVtt(const QList<SubtitleCue>& cues);

    Q_INVOKABLE int importToTimeline(TimelineModel* timeline, const QString& filePath);
    Q_INVOKABLE bool exportFromTimeline(TimelineModel* timeline, const QString& destPath,
                                        const QString& format = QStringLiteral("srt"));
    Q_INVOKABLE QVariantList stickerPresetsVariant() const;
    Q_INVOKABLE QString generateStickerSvg(const QString& stickerId);
};

} // namespace orstudio
