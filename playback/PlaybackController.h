#pragma once

#include "media/MediaManager.h"
#include "project/ProjectModel.h"
#include "render/D3D11Backend.h"
#include "timeline/TimelineModel.h"

#include <QAtomicInt>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QQueue>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

class PlaybackController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool looping READ looping WRITE setLooping NOTIFY stateChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY audioChanged)
    Q_PROPERTY(double masterVolume READ masterVolume WRITE setMasterVolume NOTIFY audioChanged)
    Q_PROPERTY(double playbackSpeed READ playbackSpeed WRITE setPlaybackSpeed NOTIFY stateChanged)
    Q_PROPERTY(QString previewRes READ previewRes WRITE setPreviewRes NOTIFY previewChanged)
    Q_PROPERTY(double previewScale READ previewScale NOTIFY previewChanged)
    Q_PROPERTY(double currentFps READ currentFps NOTIFY statsChanged)
    Q_PROPERTY(int droppedFrames READ droppedFrames NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap activeVideoClip READ activeVideoClip NOTIFY frameChanged)
    Q_PROPERTY(QVariantList activeVisualLayers READ activeVisualLayers NOTIFY frameChanged)
    Q_PROPERTY(QVariantList activeVisualBelowVideo READ activeVisualBelowVideo NOTIFY frameChanged)
    Q_PROPERTY(QVariantList activeVisualAboveVideo READ activeVisualAboveVideo NOTIFY frameChanged)
    Q_PROPERTY(QVariantList activeTextLayers READ activeTextLayers NOTIFY frameChanged)
    Q_PROPERTY(QVariantList activeAudioLayers READ activeAudioLayers NOTIFY frameChanged)
    Q_PROPERTY(QString scrubFramePath READ scrubFramePath NOTIFY scrubFrameChanged)
    Q_PROPERTY(QString rawFramePath READ rawFramePath NOTIFY scrubFrameChanged)
    Q_PROPERTY(bool lastGradeUsedGpu READ lastGradeUsedGpu NOTIFY scrubFrameChanged)
    Q_PROPERTY(bool scopesEnabled READ scopesEnabled WRITE setScopesEnabled NOTIFY scopesChanged)
    Q_PROPERTY(QVariantMap liveScopes READ liveScopes NOTIFY scopesChanged)

public:
    explicit PlaybackController(TimelineModel* timeline, ProjectModel* project,
                                MediaManager* media, D3D11Backend* renderBackend,
                                QString ffmpegPath, QObject* parent = nullptr);
    ~PlaybackController() override;

    bool playing() const { return m_playing; }
    bool looping() const { return m_looping; }
    void setLooping(bool loop);
    bool muted() const { return m_muted; }
    void setMuted(bool m);
    double masterVolume() const { return m_masterVolume; }
    void setMasterVolume(double vol);
    double playbackSpeed() const { return m_playbackSpeed; }
    void setPlaybackSpeed(double speed);
    QString previewRes() const { return m_previewRes; }
    void setPreviewRes(const QString& res);
    double previewScale() const { return m_previewScale; }
    double currentFps() const { return m_currentFps; }
    int droppedFrames() const { return m_droppedFrames; }
    QVariantMap activeVideoClip() const { return m_activeVideoClip; }
    QVariantList activeVisualLayers() const { return m_activeVisualLayers; }
    QVariantList activeVisualBelowVideo() const { return m_activeVisualBelowVideo; }
    QVariantList activeVisualAboveVideo() const { return m_activeVisualAboveVideo; }
    QVariantList activeTextLayers() const { return m_activeTextLayers; }
    QVariantList activeAudioLayers() const { return m_activeAudioLayers; }
    QString scrubFramePath() const { return m_scrubFramePath; }
    QString rawFramePath() const { return m_rawFramePath; }
    bool lastGradeUsedGpu() const { return m_lastGradeUsedGpu.loadAcquire() != 0; }
    bool scopesEnabled() const { return m_scopesEnabled; }
    void setScopesEnabled(bool enabled);
    QVariantMap liveScopes() const { return m_liveScopes; }

    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void stepFrames(int deltaFrames);
    Q_INVOKABLE void seekTicks(qlonglong ticks);
    Q_INVOKABLE void shuttle(int direction); // -1 rewind, 0 pause, +1 forward
    Q_INVOKABLE void refreshLayers();
    Q_INVOKABLE QString extractGradedFrameSync(const QString& sourcePath, double sourceSec,
                                               const QVariantMap& clipParams, int targetWidth = 960);
    Q_INVOKABLE QString maskOverlayPathForClip(const QVariantMap& clipParams);
    Q_INVOKABLE void waitForPreviewFrame(int timeoutMs = 5000);

signals:
    void stateChanged();
    void audioChanged();
    void previewChanged();
    void statsChanged();
    void frameChanged();
    void playbackSyncTick();
    void scrubFrameChanged();
    void scopesChanged();

private:
    void onTick();
    void scheduleScrubFrame();
    QString resolvePlaybackSource(const ClipItem& c) const;
    double computeClipAudioGain(const ClipItem& c, const TrackItem& t, bool anySolo, qlonglong phTicks) const;

    TimelineModel* m_timeline = nullptr;
    ProjectModel* m_project = nullptr;
    MediaManager* m_media = nullptr;
    D3D11Backend* m_render = nullptr;
    QString m_ffmpegPath;

    QTimer m_timer;
    QElapsedTimer m_clock;
    QElapsedTimer m_fpsClock;
    int m_fpsFrames = 0;

    bool m_playing = false;
    bool m_looping = false;
    bool m_muted = false;
    double m_masterVolume = 1.0;
    double m_playbackSpeed = 1.0;
    QString m_previewRes = QStringLiteral("Full");
    double m_previewScale = 1.0;
    double m_currentFps = 0.0;
    int m_droppedFrames = 0;

    QVariantMap m_activeVideoClip;
    QVariantList m_activeVisualLayers;
    QVariantList m_activeVisualBelowVideo;
    QVariantList m_activeVisualAboveVideo;
    QVariantList m_activeTextLayers;
    QVariantList m_activeAudioLayers;
    QString m_lastLayerSignature;

    QString m_scrubFramePath;
    QString m_rawFramePath;
    QString m_lastScrubKey;
    QString m_latestDesiredScrubKey;
    QString m_lastScrubClipId;
    QHash<QString, QString> m_framePathCache;
    QQueue<QString> m_frameCacheOrder;
    QAtomicInt m_scrubRequestSeq{0};
    QAtomicInt m_lastGradeUsedGpu{0};
    bool m_scopesEnabled = false;
    QVariantMap m_liveScopes;
    QAtomicInt m_decodeInFlight{0};
    bool m_pendingScrub = false;
    QAtomicInt m_shuttingDown{0};
};

} // namespace orstudio
