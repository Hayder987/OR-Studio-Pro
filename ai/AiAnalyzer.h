#pragma once

#include "timeline/TimelineModel.h"

#include <QAtomicInt>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

struct SilenceRegion {
    double startSec = 0.0;
    double endSec = 0.0;
    QVariantMap toVariantMap() const;
};

class AiAnalyzer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QVariantMap capabilities READ capabilities NOTIFY capabilitiesChanged)

public:
    explicit AiAnalyzer(TimelineModel* timeline, QString ffmpegPath, QObject* parent = nullptr);
    ~AiAnalyzer() override;

    bool busy() const { return m_busy; }
    QString statusText() const { return m_statusText; }
    QVariantMap capabilities() const { return m_capabilities; }

    Q_INVOKABLE void probeCapabilities();
    Q_INVOKABLE bool detectScenesIntoMarkers(const QString& clipId, double threshold = 0.30);
    Q_INVOKABLE bool detectSilenceIntoMarkers(const QString& clipId, double noiseDb = -35.0, double minDurSec = 0.5);
    Q_INVOKABLE bool applyVoiceCleanupPreset(const QString& clipId);

    static QList<double> parseSceneTimestamps(const QString& ffmpegLog);
    static QList<SilenceRegion> parseSilenceRegions(const QString& ffmpegLog);
    QList<double> detectScenesSync(const QString& mediaPath, double threshold = 0.30) const;
    QList<SilenceRegion> detectSilenceSync(const QString& mediaPath, double noiseDb = -35.0, double minDurSec = 0.5) const;

signals:
    void busyChanged();
    void statusChanged();
    void capabilitiesChanged();
    void analysisCompleted(const QString& kind, int itemCount);

private:
    TimelineModel* m_timeline = nullptr;
    QString m_ffmpegPath;
    bool m_busy = false;
    QString m_statusText;
    QVariantMap m_capabilities;
    QAtomicInt m_shuttingDown{0};
};

} // namespace orstudio
