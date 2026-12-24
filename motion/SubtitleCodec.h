#pragma once

#include "timeline/TimelineModel.h"

#include <QImage>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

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
    Q_PROPERTY(QVariantList titleTemplates READ titleTemplatesVariant CONSTANT)
    Q_PROPERTY(QVariantList userTextPresets READ userTextPresetsVariant NOTIFY userPresetsChanged)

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

    // 30 original colorful animated stickers
    Q_INVOKABLE QVariantList stickerPresetsVariant() const;
    Q_INVOKABLE QString generateStickerSvg(const QString& stickerId);
    Q_INVOKABLE QString rasterizeStickerPng(const QString& svgPath, int width = 512, int height = 512) const;

    // 30 editable professional title templates + reusable presets
    Q_INVOKABLE QVariantList titleTemplatesVariant() const;
    Q_INVOKABLE QVariantList userTextPresetsVariant() const { return listUserTextPresets(); }
    Q_INVOKABLE QVariantList listUserTextPresets() const;
    Q_INVOKABLE bool saveUserTextPreset(const QString& name, const QVariantMap& style);
    Q_INVOKABLE bool removeUserTextPreset(const QString& name);

    // High-DPI transparent overlay rendering for export/compositing parity
    static QImage renderStyledTextImage(const ClipItem& clip, int canvasW, int canvasH,
                                        double clipTimeSec = -1.0);
    static QString renderStyledTextPng(const ClipItem& clip, int canvasW, int canvasH,
                                       const QString& outPath, double clipTimeSec = -1.0);
    static QImage renderMaskAlphaImage(const ClipItem& clip, int width, int height);
    static QString renderMaskAlphaPng(const ClipItem& clip, int width, int height,
                                      const QString& outPath);

signals:
    void userPresetsChanged();

private:
    static QString userPresetsFilePath();
};

} // namespace orstudio
