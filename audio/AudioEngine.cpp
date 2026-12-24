#include "audio/AudioEngine.h"
#include "core/Logger.h"
#include "core/RationalTime.h"

#include <QAudioDevice>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMediaDevices>
#include <QMediaFormat>
#include <QUrl>
#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#include <mmdeviceapi.h>
#include <objbase.h>
#include <propsys.h>
namespace {
// Standard Win32 PKEY_Device_FriendlyName ({a45c254e-df1c-4efd-8020-67d146a850e0}, 14)
const PROPERTYKEY kOrPkeyDeviceFriendlyName = {
    {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14
};
}
#endif

namespace orstudio {

QVariantMap AudioDeviceInfo::toVariantMap() const {
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("isInput"), isInput},
        {QStringLiteral("isDefault"), isDefault}
    };
}

QList<AudioDeviceInfo> AudioEngine::enumerateWasapiDevices(bool capture) {
    QList<AudioDeviceInfo> list;
#ifdef Q_OS_WIN
    const HRESULT initHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool didInit = SUCCEEDED(initHr);

    IMMDeviceEnumerator* enumerator = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
    if (SUCCEEDED(hr) && enumerator) {
        const EDataFlow flow = capture ? eCapture : eRender;
        QString defaultId;
        IMMDevice* defDev = nullptr;
        if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(flow, eConsole, &defDev)) && defDev) {
            LPWSTR defW = nullptr;
            if (SUCCEEDED(defDev->GetId(&defW)) && defW) {
                defaultId = QString::fromWCharArray(defW);
                CoTaskMemFree(defW);
            }
            defDev->Release();
        }

        IMMDeviceCollection* col = nullptr;
        if (SUCCEEDED(enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &col)) && col) {
            UINT count = 0;
            col->GetCount(&count);
            for (UINT i = 0; i < count; ++i) {
                IMMDevice* dev = nullptr;
                if (FAILED(col->Item(i, &dev)) || !dev) continue;
                AudioDeviceInfo info;
                info.isInput = capture;

                LPWSTR devId = nullptr;
                if (SUCCEEDED(dev->GetId(&devId)) && devId) {
                    info.id = QString::fromWCharArray(devId);
                    info.isDefault = (info.id == defaultId);
                    CoTaskMemFree(devId);
                }

                IPropertyStore* props = nullptr;
                if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &props)) && props) {
                    PROPVARIANT val;
                    PropVariantInit(&val);
                    if (SUCCEEDED(props->GetValue(kOrPkeyDeviceFriendlyName, &val)) && val.vt == VT_LPWSTR && val.pwszVal) {
                        info.name = QString::fromWCharArray(val.pwszVal);
                    }
                    PropVariantClear(&val);
                    props->Release();
                }
                if (info.name.isEmpty()) info.name = capture ? QStringLiteral("Audio Input") : QStringLiteral("Audio Output");
                list.append(info);
                dev->Release();
            }
            col->Release();
        }
        enumerator->Release();
    }
    if (didInit) CoUninitialize();
#else
    Q_UNUSED(capture);
#endif
    return list;
}

AudioEngine::AudioEngine(TimelineModel* timeline, MediaManager* media,
                         PlaybackController* playback, QObject* parent)
    : QObject(parent)
    , m_timeline(timeline)
    , m_media(media)
    , m_playback(playback) {
    refreshDevices();
    m_meterTimer.setInterval(50);
    connect(&m_meterTimer, &QTimer::timeout, this, &AudioEngine::updateMeters);
    m_meterTimer.start();
}

AudioEngine::~AudioEngine() {
    m_meterTimer.stop();
    if (m_recording) stopVoiceoverRecording();
}

QVariantList AudioEngine::outputDevicesVariant() const {
    QVariantList out;
    for (const auto& d : m_outputs) out.append(d.toVariantMap());
    return out;
}

QVariantList AudioEngine::inputDevicesVariant() const {
    QVariantList out;
    for (const auto& d : m_inputs) out.append(d.toVariantMap());
    return out;
}

void AudioEngine::setSelectedInputDevice(const QString& id) {
    if (m_selectedInput == id) return;
    m_selectedInput = id;
    emit devicesChanged();
}

void AudioEngine::setSelectedOutputDevice(const QString& id) {
    if (m_selectedOutput == id) return;
    m_selectedOutput = id;
    emit devicesChanged();
}

void AudioEngine::refreshDevices() {
    m_outputs = enumerateWasapiDevices(false);
    m_inputs = enumerateWasapiDevices(true);
    if (m_selectedOutput.isEmpty()) {
        for (const auto& d : m_outputs) if (d.isDefault) { m_selectedOutput = d.id; break; }
    }
    if (m_selectedInput.isEmpty()) {
        for (const auto& d : m_inputs) if (d.isDefault) { m_selectedInput = d.id; break; }
    }
    Logger::info(QStringLiteral("audio"),
                 QStringLiteral("WASAPI probe: %1 output(s), %2 input(s)").arg(m_outputs.size()).arg(m_inputs.size()));
    emit devicesChanged();
}

void AudioEngine::updateMeters() {
    if (m_recording && m_recorder) {
        m_recordingDurationSec = m_recorder->duration() / 1000.0;
        emit recordingChanged();
    }

    double targetL = 0.0;
    double targetR = 0.0;
    if (m_playback && m_playback->playing() && !m_playback->muted() && m_timeline) {
        const qlonglong ph = m_timeline->playheadTicks();
        auto samplePeak = [ph](const QVariantMap& clip) {
            const double gain = clip.value(QStringLiteral("effectiveGain"), 0.0).toDouble();
            if (gain <= 0.001) return 0.0;
            const QVariantList peaks = clip.value(QStringLiteral("waveformPeaks")).toList();
            if (peaks.isEmpty()) return std::min(1.0, 0.35 * gain);
            const qlonglong st = clip.value(QStringLiteral("startTicks")).toLongLong();
            const qlonglong dur = std::max<qlonglong>(1, clip.value(QStringLiteral("durationTicks")).toLongLong());
            const double ratio = std::clamp(static_cast<double>(ph - st) / dur, 0.0, 0.999);
            const int idx = std::clamp(static_cast<int>(ratio * peaks.size()), 0, static_cast<int>(peaks.size()) - 1);
            return std::clamp(peaks[idx].toDouble() * gain, 0.0, 1.0);
        };

        for (const auto& v : m_playback->activeAudioLayers()) {
            const QVariantMap m = v.toMap();
            const double pk = samplePeak(m);
            const double pan = std::clamp(m.value(QStringLiteral("pan")).toDouble(), -1.0, 1.0);
            targetL = std::max(targetL, pk * std::min(1.0, 1.0 - pan));
            targetR = std::max(targetR, pk * std::min(1.0, 1.0 + pan));
        }
        const QVariantMap vid = m_playback->activeVideoClip();
        if (!vid.isEmpty() && vid.value(QStringLiteral("kind")).toString() == QStringLiteral("video")) {
            const double pk = samplePeak(vid);
            targetL = std::max(targetL, pk);
            targetR = std::max(targetR, pk);
        }
    }

    // Smooth decay ballistics + clipping detection (>0.98 peak / >0 dBFS pre-limiter)
    m_meterLeft = (targetL > m_meterLeft) ? targetL : (m_meterLeft * 0.80);
    m_meterRight = (targetR > m_meterRight) ? targetR : (m_meterRight * 0.80);
    const double peak = std::max(m_meterLeft, m_meterRight);
    m_meterPeakDb = peak > 0.001 ? std::max(-60.0, 20.0 * std::log10(peak)) : -60.0;
    m_clippingDetected = (peak >= 0.98);
    if (peak > 0.001 || (m_playback && m_playback->playing())) {
        emit metersChanged();
    }
}

bool AudioEngine::startVoiceoverRecording() {
    if (m_recording) return false;
    const QList<QAudioDevice> inputs = QMediaDevices::audioInputs();
    if (inputs.isEmpty()) {
        m_recordingStatus = QStringLiteral("No microphone detected on this system.");
        emit recordingChanged();
        Logger::warn(QStringLiteral("audio.vo"), m_recordingStatus);
        return false;
    }

    const QString voDir = MediaManager::cacheBaseDir() + QStringLiteral("/voiceover");
    QDir().mkpath(voDir);
    m_recordingPath = voDir + QStringLiteral("/vo_%1.m4a")
                                  .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_hhmmss")));
    m_recordStartTimelineTicks = m_timeline ? m_timeline->playheadTicks() : 0;

    if (!m_captureSession) {
        m_captureSession = new QMediaCaptureSession(this);
        m_audioInput = new QAudioInput(inputs.first(), this);
        m_recorder = new QMediaRecorder(this);
        QMediaFormat fmt(QMediaFormat::MPEG4);
        fmt.setAudioCodec(QMediaFormat::AudioCodec::AAC);
        m_recorder->setMediaFormat(fmt);
        m_captureSession->setAudioInput(m_audioInput);
        m_captureSession->setRecorder(m_recorder);
        connect(m_recorder, &QMediaRecorder::errorOccurred, this,
                [this](QMediaRecorder::Error, const QString& err) {
                    m_recordingStatus = err;
                    m_recording = false;
                    emit recordingChanged();
                });
    }

    m_recorder->setOutputLocation(QUrl::fromLocalFile(m_recordingPath));
    m_recorder->record();
    m_recording = true;
    m_recordingDurationSec = 0.0;
    m_recordingStatus = QStringLiteral("Recording voiceover...");
    emit recordingChanged();
    Logger::info(QStringLiteral("audio.vo"), QStringLiteral("Started recording -> %1").arg(m_recordingPath));
    return true;
}

void AudioEngine::stopVoiceoverRecording() {
    if (!m_recording) return;
    if (m_recorder) m_recorder->stop();
    m_recording = false;
    m_recordingStatus = QStringLiteral("Voiceover saved");
    emit recordingChanged();

    if (m_media && !m_recordingPath.isEmpty() && QFileInfo::exists(m_recordingPath) && QFileInfo(m_recordingPath).size() > 0) {
        m_media->importFiles({m_recordingPath}, QStringLiteral("Audio"));
        m_media->waitForIdle(10000);
        if (m_timeline) {
            const QString aTrack = m_timeline->firstTrackIdByKind(QStringLiteral("audio"));
            if (!aTrack.isEmpty()) {
                m_timeline->addClip(aTrack, {
                    {QStringLiteral("name"), QFileInfo(m_recordingPath).fileName()},
                    {QStringLiteral("kind"), QStringLiteral("audio")},
                    {QStringLiteral("sourcePath"), m_recordingPath},
                    {QStringLiteral("startTicks"), m_recordStartTimelineTicks},
                    {QStringLiteral("durationTicks"), std::max<qlonglong>(60000LL, static_cast<qlonglong>(m_recordingDurationSec * RationalTime::kTicksPerSecond))}
                });
            }
        }
        emit voiceoverAdded(m_recordingPath);
    }
}

void AudioEngine::toggleVoiceoverRecording() {
    if (m_recording) stopVoiceoverRecording();
    else startVoiceoverRecording();
}

QStringList AudioEngine::buildFfmpegAudioFilters(const QVariantMap& clipParams,
                                                 double trackVolume,
                                                 double clipDurationSec) {
    QStringList f;
    const double rawGain = clipParams.value(QStringLiteral("volume"), 1.0).toDouble() * trackVolume;
    const double vol = std::clamp(rawGain, 0.0, 4.0);
    if (std::abs(vol - 1.0) > 0.01) {
        f << QStringLiteral("volume=%1").arg(vol, 0, 'f', 3);
    }

    // High-pass / Low-pass filters
    const double hpHz = clipParams.value(QStringLiteral("highPassHz"), 0.0).toDouble();
    if (hpHz >= 20.0) {
        f << QStringLiteral("highpass=f=%1").arg(std::clamp(hpHz, 20.0, 500.0), 0, 'f', 0);
    }
    const double lpHz = clipParams.value(QStringLiteral("lowPassHz"), 0.0).toDouble();
    if (lpHz >= 500.0 && lpHz <= 19500.0) {
        f << QStringLiteral("lowpass=f=%1").arg(lpHz, 0, 'f', 0);
    }

    // 3-band parametric EQ
    const double eqL = clipParams.value(QStringLiteral("eqLow"), 0.0).toDouble();
    const double eqM = clipParams.value(QStringLiteral("eqMid"), 0.0).toDouble();
    const double eqH = clipParams.value(QStringLiteral("eqHigh"), 0.0).toDouble();
    const double eqMidFreq = std::clamp(clipParams.value(QStringLiteral("eqMidFreq"), 1000.0).toDouble(), 200.0, 6000.0);
    if (std::abs(eqL) > 0.1) f << QStringLiteral("equalizer=f=120:t=q:w=1.0:g=%1").arg(std::clamp(eqL, -18.0, 18.0), 0, 'f', 1);
    if (std::abs(eqM) > 0.1) f << QStringLiteral("equalizer=f=%1:t=q:w=1.2:g=%2").arg(eqMidFreq, 0, 'f', 0).arg(std::clamp(eqM, -18.0, 18.0), 0, 'f', 1);
    if (std::abs(eqH) > 0.1) f << QStringLiteral("equalizer=f=8000:t=q:w=1.0:g=%1").arg(std::clamp(eqH, -18.0, 18.0), 0, 'f', 1);

    // Voice enhancement (high-pass rumble cut + presence boost + light compression)
    const double voice = clipParams.value(QStringLiteral("voiceEnhance"), 0.0).toDouble();
    if (voice > 0.05) {
        const double v = std::clamp(voice, 0.0, 1.0);
        f << QStringLiteral("highpass=f=85,equalizer=f=3200:t=q:w=1.4:g=%1,acompressor=threshold=-20dB:ratio=%2:attack=8:release=100")
                 .arg(v * 5.0, 0, 'f', 1).arg(1.5 + v * 2.5, 0, 'f', 1);
    }

    // Pitch shift (preserves duration via compensating atempo)
    const double pitchSt = std::clamp(clipParams.value(QStringLiteral("pitchSemitones"), 0.0).toDouble(), -12.0, 12.0);
    if (std::abs(pitchSt) > 0.1) {
        const double ratio = std::pow(2.0, pitchSt / 12.0);
        f << QStringLiteral("asetrate=48000*%1,aresample=48000").arg(ratio, 0, 'f', 4);
        double inv = 1.0 / ratio;
        while (inv > 2.0) { f << QStringLiteral("atempo=2.0"); inv /= 2.0; }
        while (inv < 0.5) { f << QStringLiteral("atempo=0.5"); inv /= 0.5; }
        f << QStringLiteral("atempo=%1").arg(inv, 0, 'f', 4);
    }

    const double denoise = clipParams.value(QStringLiteral("denoiseAmount"), 0.0).toDouble();
    if (denoise > 0.05) {
        const double nf = -50.0 + std::clamp(denoise, 0.0, 1.0) * 30.0;
        f << QStringLiteral("afftdn=nf=%1").arg(nf, 0, 'f', 1);
    }
    const double gate = clipParams.value(QStringLiteral("gateAmount"), 0.0).toDouble();
    if (gate > 0.05) {
        f << QStringLiteral("agate=threshold=%1:ratio=4").arg(std::clamp(gate * 0.25, 0.005, 0.25), 0, 'f', 3);
    }
    const double comp = clipParams.value(QStringLiteral("compAmount"), 0.0).toDouble();
    if (comp > 0.05) {
        const double ratio = 1.0 + std::clamp(comp, 0.0, 1.0) * 7.0;
        f << QStringLiteral("acompressor=threshold=-18dB:ratio=%1:attack=10:release=120").arg(ratio, 0, 'f', 1);
    }
    const double duck = clipParams.value(QStringLiteral("duckingAmount"), 0.0).toDouble();
    if (duck > 0.05) {
        f << QStringLiteral("acompressor=threshold=-26dB:ratio=%1:attack=15:release=300").arg(1.0 + std::clamp(duck, 0.0, 1.0) * 6.0, 0, 'f', 1);
    }
    const double rev = clipParams.value(QStringLiteral("reverbAmount"), 0.0).toDouble();
    if (rev > 0.05) {
        f << QStringLiteral("aecho=0.8:0.88:60:%1").arg(std::clamp(rev * 0.5, 0.05, 0.5), 0, 'f', 2);
    }
    if (clipParams.value(QStringLiteral("normalizeEnabled"), false).toBool()) {
        f << QStringLiteral("dynaudnorm=f=150:g=15");
    }
    if (clipParams.value(QStringLiteral("monoDownmix"), false).toBool()) {
        f << QStringLiteral("pan=stereo|c0=0.5*c0+0.5*c1|c1=0.5*c0+0.5*c1");
    } else {
        const double pan = std::clamp(clipParams.value(QStringLiteral("pan"), 0.0).toDouble(), -1.0, 1.0);
        if (std::abs(pan) > 0.02) {
            const double lGain = std::min(1.0, 1.0 - pan);
            const double rGain = std::min(1.0, 1.0 + pan);
            f << QStringLiteral("pan=stereo|c0=%1*c0|c1=%2*c1").arg(lGain, 0, 'f', 2).arg(rGain, 0, 'f', 2);
        }
    }

    // Safe gain-staging limiter protection (always enforced when explicitly enabled OR when gain > 1.0)
    if (clipParams.value(QStringLiteral("limiterEnabled"), true).toBool() || rawGain > 1.02) {
        f << QStringLiteral("alimiter=limit=0.95:attack=5:release=50");
    }

    const double fadeIn = std::max(clipParams.value(QStringLiteral("fadeInSec"), 0.0).toDouble(),
                                   clipParams.value(QStringLiteral("crossfadeSec"), 0.0).toDouble() * 0.5);
    if (fadeIn > 0.02) {
        f << QStringLiteral("afade=t=in:st=0:d=%1").arg(fadeIn, 0, 'f', 2);
    }
    const double fadeOut = std::max(clipParams.value(QStringLiteral("fadeOutSec"), 0.0).toDouble(),
                                    clipParams.value(QStringLiteral("crossfadeSec"), 0.0).toDouble() * 0.5);
    if (fadeOut > 0.02 && clipDurationSec > fadeOut + 0.05) {
        f << QStringLiteral("afade=t=out:st=%1:d=%2").arg(clipDurationSec - fadeOut, 0, 'f', 2).arg(fadeOut, 0, 'f', 2);
    }
    return f;
}

} // namespace orstudio
