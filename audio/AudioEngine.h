#pragma once

#include "media/MediaManager.h"
#include "playback/PlaybackController.h"
#include "timeline/TimelineModel.h"

#include <QAudioInput>
#include <QMediaCaptureSession>
#include <QMediaRecorder>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

struct AudioDeviceInfo {
    QString id;
    QString name;
    bool isInput = false;
    bool isDefault = false;
    QVariantMap toVariantMap() const;
};

class AudioEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList outputDevices READ outputDevicesVariant NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList inputDevices READ inputDevicesVariant NOTIFY devicesChanged)
    Q_PROPERTY(QString selectedInputDevice READ selectedInputDevice WRITE setSelectedInputDevice NOTIFY devicesChanged)
    Q_PROPERTY(QString selectedOutputDevice READ selectedOutputDevice WRITE setSelectedOutputDevice NOTIFY devicesChanged)
    Q_PROPERTY(double meterLeft READ meterLeft NOTIFY metersChanged)
    Q_PROPERTY(double meterRight READ meterRight NOTIFY metersChanged)
    Q_PROPERTY(double meterPeakDb READ meterPeakDb NOTIFY metersChanged)
    Q_PROPERTY(bool clippingDetected READ clippingDetected NOTIFY metersChanged)
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(QString recordingStatus READ recordingStatus NOTIFY recordingChanged)
    Q_PROPERTY(double recordingDurationSec READ recordingDurationSec NOTIFY recordingChanged)

public:
    explicit AudioEngine(TimelineModel* timeline, MediaManager* media,
                         PlaybackController* playback, QObject* parent = nullptr);
    ~AudioEngine() override;

    QVariantList outputDevicesVariant() const;
    QVariantList inputDevicesVariant() const;
    const QList<AudioDeviceInfo>& rawOutputDevices() const { return m_outputs; }
    const QList<AudioDeviceInfo>& rawInputDevices() const { return m_inputs; }

    QString selectedInputDevice() const { return m_selectedInput; }
    void setSelectedInputDevice(const QString& id);
    QString selectedOutputDevice() const { return m_selectedOutput; }
    void setSelectedOutputDevice(const QString& id);

    double meterLeft() const { return m_meterLeft; }
    double meterRight() const { return m_meterRight; }
    double meterPeakDb() const { return m_meterPeakDb; }
    bool clippingDetected() const { return m_clippingDetected; }
    bool recording() const { return m_recording; }
    QString recordingStatus() const { return m_recordingStatus; }
    double recordingDurationSec() const { return m_recordingDurationSec; }

    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE bool startVoiceoverRecording();
    Q_INVOKABLE void stopVoiceoverRecording();
    Q_INVOKABLE void toggleVoiceoverRecording();

    // Builds FFmpeg -af filter chain for a clip + track mix (reused by Phase 9 ExportEngine).
    static QStringList buildFfmpegAudioFilters(const QVariantMap& clipParams,
                                               double trackVolume = 1.0,
                                               double clipDurationSec = 0.0);

    static QList<AudioDeviceInfo> enumerateWasapiDevices(bool capture);

signals:
    void devicesChanged();
    void metersChanged();
    void recordingChanged();
    void voiceoverAdded(const QString& filePath);

private:
    void updateMeters();

    TimelineModel* m_timeline = nullptr;
    MediaManager* m_media = nullptr;
    PlaybackController* m_playback = nullptr;

    QList<AudioDeviceInfo> m_outputs;
    QList<AudioDeviceInfo> m_inputs;
    QString m_selectedInput;
    QString m_selectedOutput;

    QTimer m_meterTimer;
    double m_meterLeft = 0.0;
    double m_meterRight = 0.0;
    double m_meterPeakDb = -60.0;
    bool m_clippingDetected = false;

    bool m_recording = false;
    QString m_recordingStatus;
    QString m_recordingPath;
    qlonglong m_recordStartTimelineTicks = 0;
    double m_recordingDurationSec = 0.0;

    QMediaCaptureSession* m_captureSession = nullptr;
    QAudioInput* m_audioInput = nullptr;
    QMediaRecorder* m_recorder = nullptr;
};

} // namespace orstudio
