#pragma once

#include "project/ProjectModel.h"
#include "timeline/TimelineModel.h"

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

struct ExportJobSpec {
    QString id;
    QString title;
    QString outputPath;
    QString container = QStringLiteral("mp4");
    QString videoEncoder = QStringLiteral("libx264");
    QString audioCodec = QStringLiteral("aac");
    int width = 1920;
    int height = 1080;
    int fpsNum = 30;
    int fpsDen = 1;
    int videoBitrateKbps = 8000;
    int crf = 20;
    bool useCrf = true;
    int audioBitrateKbps = 192;
    int audioSampleRate = 48000;
    bool useInOutRange = false;
    bool burnSubtitles = true;
    QString status = QStringLiteral("Queued"); // Queued, Rendering, Completed, Failed, Cancelled
    double progress = 0.0;
    double fps = 0.0;
    double totalDurationSec = 0.0;
    QString speedText;
    QString etaText;
    QString errorText;
    qint64 outputBytes = 0;
    QVariantMap verifyInfo;

    QVariantMap toVariantMap() const;
};

class ExportEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList availableEncoders READ availableEncoders NOTIFY encodersChanged)
    Q_PROPERTY(QVariantList availableAudioCodecs READ availableAudioCodecs NOTIFY encodersChanged)
    Q_PROPERTY(QVariantList presets READ presetsVariant CONSTANT)
    Q_PROPERTY(QVariantList jobs READ jobsVariant NOTIFY jobsChanged)
    Q_PROPERTY(bool rendering READ rendering NOTIFY jobsChanged)
    Q_PROPERTY(QString statusSummary READ statusSummary NOTIFY jobsChanged)
    Q_PROPERTY(QString defaultOutputDir READ defaultOutputDir CONSTANT)

public:
    ExportEngine(TimelineModel* timeline, ProjectModel* project,
                 QString ffmpegPath, QString ffprobePath, QObject* parent = nullptr);
    ~ExportEngine() override;

    QVariantList availableEncoders() const { return m_videoEncoders; }
    QVariantList availableAudioCodecs() const { return m_audioCodecs; }
    QVariantList presetsVariant() const;
    QVariantList jobsVariant() const;
    bool rendering() const { return m_activeProcess != nullptr; }
    QString statusSummary() const;
    QString defaultOutputDir() const;

    Q_INVOKABLE void probeEncoders();
    Q_INVOKABLE QString enqueueExport(const QVariantMap& specMap);
    Q_INVOKABLE void cancelJob(const QString& jobId);
    Q_INVOKABLE void retryJob(const QString& jobId);
    Q_INVOKABLE void removeJob(const QString& jobId);
    Q_INVOKABLE void clearCompletedJobs();
    Q_INVOKABLE void revealOutputFile(const QString& path);

    // Builds exact FFmpeg argument list for a timeline export job.
    QStringList buildFfmpegArgs(const ExportJobSpec& job, double* outDurationSec = nullptr,
                                QString* outTempSrt = nullptr) const;
    // Runs a synchronous export + ffprobe verification (used in tests and CLI automation).
    bool exportSyncAndVerify(const ExportJobSpec& job, QVariantMap* outProbe = nullptr,
                             QString* outError = nullptr) const;
    QVariantMap verifyOutputWithFfprobe(const QString& outputPath) const;

signals:
    void encodersChanged();
    void jobsChanged();
    void jobFinished(const QString& jobId, bool ok, const QString& outputPath);

private:
    void startNextJob();
    void parseProgressChunk(const QString& chunk);
    bool verifyHardwareEncoder(const QString& encoderId) const;
    static QString escapeFilterPath(const QString& path);

    TimelineModel* m_timeline = nullptr;
    ProjectModel* m_project = nullptr;
    QString m_ffmpegPath;
    QString m_ffprobePath;
    QVariantList m_videoEncoders;
    QVariantList m_audioCodecs;
    QList<ExportJobSpec> m_jobs;
    int m_activeJobIdx = -1;
    QProcess* m_activeProcess = nullptr;
    QString m_activeTempSrt;
    QString m_activeStdErrTail;
    QElapsedTimer m_jobTimer;
};

} // namespace orstudio
