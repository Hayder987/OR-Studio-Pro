#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

struct GpuInfo {
    int index = 0;
    QString name;
    unsigned int vendorId = 0;
    unsigned int deviceId = 0;
    qint64 dedicatedVramMB = 0;
    qint64 sharedSysMemMB = 0;
    bool isSoftware = false;
};

class HardwareInfo : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString osName READ osName CONSTANT)
    Q_PROPERTY(QString cpuName READ cpuName CONSTANT)
    Q_PROPERTY(int logicalCores READ logicalCores CONSTANT)
    Q_PROPERTY(qint64 totalRamMB READ totalRamMB CONSTANT)
    Q_PROPERTY(qint64 availableRamMB READ availableRamMB NOTIFY memoryUpdated)
    Q_PROPERTY(QVariantList gpus READ gpusVariant CONSTANT)
    Q_PROPERTY(QString ffmpegPath READ ffmpegPath CONSTANT)
    Q_PROPERTY(QString ffprobePath READ ffprobePath CONSTANT)
    Q_PROPERTY(QString ffmpegVersion READ ffmpegVersion CONSTANT)
    Q_PROPERTY(QStringList detectedAiClis READ detectedAiClis CONSTANT)
    Q_PROPERTY(QString summaryText READ summaryText CONSTANT)

public:
    explicit HardwareInfo(QObject* parent = nullptr);

    void probe();
    Q_INVOKABLE void refreshMemory();

    QString osName() const { return m_osName; }
    QString cpuName() const { return m_cpuName; }
    int logicalCores() const { return m_logicalCores; }
    qint64 totalRamMB() const { return m_totalRamMB; }
    qint64 availableRamMB() const { return m_availableRamMB; }
    const QList<GpuInfo>& gpuList() const { return m_gpus; }
    QVariantList gpusVariant() const;
    QString ffmpegPath() const { return m_ffmpegPath; }
    QString ffprobePath() const { return m_ffprobePath; }
    QString ffmpegVersion() const { return m_ffmpegVersion; }
    QStringList detectedAiClis() const { return m_detectedAiClis; }
    QString summaryText() const;
    Q_INVOKABLE QVariantMap toVariantMap() const;

signals:
    void memoryUpdated();

private:
    QString m_osName;
    QString m_cpuName;
    int m_logicalCores = 1;
    qint64 m_totalRamMB = 0;
    qint64 m_availableRamMB = 0;
    QList<GpuInfo> m_gpus;
    QString m_ffmpegPath;
    QString m_ffprobePath;
    QString m_ffmpegVersion;
    QStringList m_detectedAiClis;
};

} // namespace orstudio
