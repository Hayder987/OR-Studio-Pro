#pragma once

#include "project/ProjectModel.h"
#include "storage/StorageDb.h"
#include "timeline/TimelineModel.h"

#include <QAtomicInt>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

class MediaManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(int pendingJobs READ pendingJobs NOTIFY busyChanged)

public:
    explicit MediaManager(ProjectModel* project, TimelineModel* timeline,
                          StorageDb* storageDb, QString ffmpegPath, QString ffprobePath,
                          QObject* parent = nullptr);
    ~MediaManager() override;

    bool busy() const { return m_pendingJobs > 0; }
    int pendingJobs() const { return m_pendingJobs; }
    QString statusText() const { return m_statusText; }

    static QString cacheBaseDir();
    static QString mediaHashKey(const QString& filePath, qint64 fileSize, qint64 mtimeMs);
    static QString contentQuickHash(const QString& filePath, qint64 fileSize);
    static QVariantMap parseFfprobeJson(const QByteArray& jsonBytes, const QString& filePath);
    static int countCaptionCues(const QString& filePath);
    static bool isSupportedMediaFile(const QString& filePath);

    Q_INVOKABLE QVariantMap probeFileSync(const QString& filePath);
    Q_INVOKABLE int importFiles(const QStringList& filePaths, const QString& binOverride = QString());
    Q_INVOKABLE int importUrls(const QList<QUrl>& urls);
    Q_INVOKABLE int importFolder(const QString& folderPath, bool recursive = true);
    Q_INVOKABLE bool relinkMedia(const QString& mediaId, const QString& newFilePath);
    Q_INVOKABLE void removeMedia(const QString& mediaId);
    Q_INVOKABLE bool toggleFavorite(const QString& mediaId);
    Q_INVOKABLE bool toggleUseProxy(const QString& mediaId);
    Q_INVOKABLE QString activePlaybackPath(const QString& mediaId) const;
    Q_INVOKABLE void addMediaToTimeline(const QString& mediaId, qlonglong startTicks = -1,
                                        const QString& targetTrackId = QString());
    Q_INVOKABLE void generateProxyForMedia(const QString& mediaId);
    Q_INVOKABLE bool extractAudioFromSelectedClip();
    Q_INVOKABLE void checkMissingMedia();
    Q_INVOKABLE void waitForIdle(int timeoutMs = 15000);

signals:
    void busyChanged();
    void statusChanged();
    void mediaImported(const QString& mediaId);
    void assetReady(const QString& mediaId, const QString& assetType);
    void audioExtracted(const QString& outputPath, const QString& clipId);

private:
    void beginJob(const QString& label);
    void endJob(const QString& label = QString());
    void scheduleMediaAssets(const QString& mediaId, const QString& filePath,
                             const QString& mediaType, const QString& hashKey,
                             double durationSec, bool hasAudio);
    void applyAssetsToTimelineClips(const QString& mediaId, const QString& thumbnailPath,
                                    const QStringList& filmstripFrames, const QVariantList& waveformPeaks);
    static QVariantList computeWaveformSync(const QString& ffmpegPath, const QString& filePath,
                                            const QString& outJsonPath, int bucketCount = 160);
    static QString generateThumbnailSync(const QString& ffmpegPath, const QString& filePath,
                                         const QString& mediaType, double durationSec,
                                         const QString& outJpgPath);
    static QStringList generateFilmstripSync(const QString& ffmpegPath, const QString& filePath,
                                             double durationSec, const QString& outDir,
                                             const QString& hashKey, int frameCount = 10);

    ProjectModel* m_project = nullptr;
    TimelineModel* m_timeline = nullptr;
    StorageDb* m_db = nullptr;
    QString m_ffmpegPath;
    QString m_ffprobePath;
    int m_pendingJobs = 0;
    QString m_statusText;
    QAtomicInt m_shuttingDown{0};
};

} // namespace orstudio
