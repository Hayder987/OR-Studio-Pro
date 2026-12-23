#include "ai/AiAnalyzer.h"
#include "core/Logger.h"
#include "core/RationalTime.h"

#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>
#include <cmath>

namespace orstudio {

QVariantMap SilenceRegion::toVariantMap() const {
    return {
        {QStringLiteral("startSec"), startSec},
        {QStringLiteral("endSec"), endSec},
        {QStringLiteral("durationSec"), std::max(0.0, endSec - startSec)}
    };
}

AiAnalyzer::AiAnalyzer(TimelineModel* timeline, QString ffmpegPath, QObject* parent)
    : QObject(parent)
    , m_timeline(timeline)
    , m_ffmpegPath(std::move(ffmpegPath)) {
    probeCapabilities();
}

AiAnalyzer::~AiAnalyzer() {
    m_shuttingDown.storeRelease(1);
    QThreadPool::globalInstance()->waitForDone(2000);
}

void AiAnalyzer::probeCapabilities() {
    const bool hasFfmpeg = !m_ffmpegPath.isEmpty() && QFileInfo::exists(m_ffmpegPath);
    const bool hasWhisperCli = !QStandardPaths::findExecutable(QStringLiteral("whisper")).isEmpty()
                               || !QStandardPaths::findExecutable(QStringLiteral("whisper-cli")).isEmpty();
    const bool hasOllama = !QStandardPaths::findExecutable(QStringLiteral("ollama")).isEmpty();

    m_capabilities = {
        {QStringLiteral("sceneDetection"), hasFfmpeg},
        {QStringLiteral("silenceDetection"), hasFfmpeg},
        {QStringLiteral("voiceCleanupPresets"), true},
        {QStringLiteral("localWhisperCaptions"), hasWhisperCli},
        {QStringLiteral("localOllama"), hasOllama},
        {QStringLiteral("whisperNote"), hasWhisperCli
                                            ? QStringLiteral("Whisper CLI detected on PATH.")
                                            : QStringLiteral("Local Whisper model not installed. Import SRT/VTT captions manually or install whisper-cli.")}
    };
    emit capabilitiesChanged();
}

QList<double> AiAnalyzer::parseSceneTimestamps(const QString& ffmpegLog) {
    QList<double> times;
    static const QRegularExpression re(QStringLiteral("pts_time:([0-9]+(?:\\.[0-9]+)?)"));
    auto it = re.globalMatch(ffmpegLog);
    while (it.hasNext()) {
        const auto m = it.next();
        bool ok = false;
        const double t = m.captured(1).toDouble(&ok);
        if (ok && t >= 0.0) times.append(t);
    }
    return times;
}

QList<SilenceRegion> AiAnalyzer::parseSilenceRegions(const QString& ffmpegLog) {
    QList<SilenceRegion> out;
    static const QRegularExpression startRe(QStringLiteral("silence_start:\\s*(-?[0-9]+(?:\\.[0-9]+)?)"));
    static const QRegularExpression endRe(QStringLiteral("silence_end:\\s*([0-9]+(?:\\.[0-9]+)?)"));

    QList<double> starts;
    auto si = startRe.globalMatch(ffmpegLog);
    while (si.hasNext()) starts.append(std::max(0.0, si.next().captured(1).toDouble()));

    QList<double> ends;
    auto ei = endRe.globalMatch(ffmpegLog);
    while (ei.hasNext()) ends.append(ei.next().captured(1).toDouble());

    const int n = std::min(starts.size(), ends.size());
    for (int i = 0; i < n; ++i) {
        if (ends[i] > starts[i]) out.append(SilenceRegion{starts[i], ends[i]});
    }
    return out;
}

QList<double> AiAnalyzer::detectScenesSync(const QString& mediaPath, double threshold) const {
    if (m_ffmpegPath.isEmpty() || !QFileInfo::exists(mediaPath)) return {};
    const double th = std::clamp(threshold, 0.05, 0.95);
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(m_ffmpegPath, {
        QStringLiteral("-hide_banner"),
        QStringLiteral("-i"), mediaPath,
        QStringLiteral("-vf"), QStringLiteral("select='gt(scene,%1)',showinfo").arg(th, 0, 'f', 2),
        QStringLiteral("-an"),
        QStringLiteral("-f"), QStringLiteral("null"),
        QStringLiteral("-")
    });
    if (!p.waitForFinished(30000)) {
        p.kill();
        return {};
    }
    return parseSceneTimestamps(QString::fromUtf8(p.readAll()));
}

QList<SilenceRegion> AiAnalyzer::detectSilenceSync(const QString& mediaPath, double noiseDb, double minDurSec) const {
    if (m_ffmpegPath.isEmpty() || !QFileInfo::exists(mediaPath)) return {};
    const double ndb = std::clamp(noiseDb, -70.0, -5.0);
    const double md = std::clamp(minDurSec, 0.1, 10.0);
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(m_ffmpegPath, {
        QStringLiteral("-hide_banner"),
        QStringLiteral("-i"), mediaPath,
        QStringLiteral("-vn"),
        QStringLiteral("-af"), QStringLiteral("silencedetect=noise=%1dB:d=%2").arg(ndb, 0, 'f', 1).arg(md, 0, 'f', 2),
        QStringLiteral("-f"), QStringLiteral("null"),
        QStringLiteral("-")
    });
    if (!p.waitForFinished(30000)) {
        p.kill();
        return {};
    }
    return parseSilenceRegions(QString::fromUtf8(p.readAll()));
}

bool AiAnalyzer::detectScenesIntoMarkers(const QString& clipId, double threshold) {
    if (!m_timeline || m_busy) return false;
    const QVariantMap clip = m_timeline->findClip(clipId);
    const QString path = clip.value(QStringLiteral("sourcePath")).toString();
    if (path.isEmpty() || !QFileInfo::exists(path)) return false;

    const qlonglong startTicks = clip.value(QStringLiteral("startTicks")).toLongLong();
    const qlonglong srcInTicks = clip.value(QStringLiteral("sourceInTicks")).toLongLong();
    const qlonglong durTicks = clip.value(QStringLiteral("durationTicks")).toLongLong();
    const double speed = std::max(0.1, clip.value(QStringLiteral("speed"), 1.0).toDouble());

    m_busy = true;
    m_statusText = QStringLiteral("Detecting scene cuts...");
    emit busyChanged();
    emit statusChanged();

    QPointer<AiAnalyzer> self(this);
    (void)QtConcurrent::run([self, path, threshold, startTicks, srcInTicks, durTicks, speed]() {
        if (!self || self->m_shuttingDown.loadAcquire()) return;
        const QList<double> pts = self->detectScenesSync(path, threshold);
        QMetaObject::invokeMethod(self.data(), [self, pts, startTicks, srcInTicks, durTicks, speed]() {
            if (!self) return;
            int added = 0;
            if (self->m_timeline) {
                const qlonglong oldPh = self->m_timeline->playheadTicks();
                const double srcInSec = static_cast<double>(srcInTicks) / RationalTime::kTicksPerSecond;
                for (double t : pts) {
                    const double clipRel = (t - srcInSec) / speed;
                    const qlonglong tlTicks = startTicks + static_cast<qlonglong>(std::llround(clipRel * RationalTime::kTicksPerSecond));
                    if (tlTicks >= startTicks && tlTicks <= startTicks + durTicks) {
                        self->m_timeline->setPlayheadTicks(tlTicks);
                        self->m_timeline->addMarkerAtPlayhead(QStringLiteral("Scene %1").arg(added + 1));
                        ++added;
                    }
                }
                self->m_timeline->setPlayheadTicks(oldPh);
            }
            self->m_busy = false;
            self->m_statusText = QStringLiteral("Detected %1 scene cut(s)").arg(added);
            emit self->busyChanged();
            emit self->statusChanged();
            emit self->analysisCompleted(QStringLiteral("scenes"), added);
            Logger::info(QStringLiteral("ai.scenes"), self->m_statusText);
        }, Qt::QueuedConnection);
    });
    return true;
}

bool AiAnalyzer::detectSilenceIntoMarkers(const QString& clipId, double noiseDb, double minDurSec) {
    if (!m_timeline || m_busy) return false;
    const QVariantMap clip = m_timeline->findClip(clipId);
    const QString path = clip.value(QStringLiteral("sourcePath")).toString();
    if (path.isEmpty() || !QFileInfo::exists(path)) return false;

    const qlonglong startTicks = clip.value(QStringLiteral("startTicks")).toLongLong();
    const qlonglong srcInTicks = clip.value(QStringLiteral("sourceInTicks")).toLongLong();
    const qlonglong durTicks = clip.value(QStringLiteral("durationTicks")).toLongLong();
    const double speed = std::max(0.1, clip.value(QStringLiteral("speed"), 1.0).toDouble());

    m_busy = true;
    m_statusText = QStringLiteral("Detecting silence segments...");
    emit busyChanged();
    emit statusChanged();

    QPointer<AiAnalyzer> self(this);
    (void)QtConcurrent::run([self, path, noiseDb, minDurSec, startTicks, srcInTicks, durTicks, speed]() {
        if (!self || self->m_shuttingDown.loadAcquire()) return;
        const QList<SilenceRegion> regions = self->detectSilenceSync(path, noiseDb, minDurSec);
        QMetaObject::invokeMethod(self.data(), [self, regions, startTicks, srcInTicks, durTicks, speed]() {
            if (!self) return;
            int added = 0;
            if (self->m_timeline) {
                const qlonglong oldPh = self->m_timeline->playheadTicks();
                const double srcInSec = static_cast<double>(srcInTicks) / RationalTime::kTicksPerSecond;
                for (const auto& r : regions) {
                    const double clipRel = (r.startSec - srcInSec) / speed;
                    const qlonglong tlTicks = startTicks + static_cast<qlonglong>(std::llround(clipRel * RationalTime::kTicksPerSecond));
                    if (tlTicks >= startTicks && tlTicks <= startTicks + durTicks) {
                        self->m_timeline->setPlayheadTicks(tlTicks);
                        self->m_timeline->addMarkerAtPlayhead(QStringLiteral("Silence %1s").arg(r.endSec - r.startSec, 0, 'f', 1));
                        ++added;
                    }
                }
                self->m_timeline->setPlayheadTicks(oldPh);
            }
            self->m_busy = false;
            self->m_statusText = QStringLiteral("Detected %1 silence region(s)").arg(added);
            emit self->busyChanged();
            emit self->statusChanged();
            emit self->analysisCompleted(QStringLiteral("silence"), added);
            Logger::info(QStringLiteral("ai.silence"), self->m_statusText);
        }, Qt::QueuedConnection);
    });
    return true;
}

bool AiAnalyzer::applyVoiceCleanupPreset(const QString& clipId) {
    if (!m_timeline || clipId.isEmpty()) return false;
    bool ok = true;
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("denoiseAmount"), 0.45);
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("gateAmount"), 0.25);
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("compAmount"), 0.50);
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("eqLow"), -2.0);
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("eqMid"), 2.5);
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("eqHigh"), 1.5);
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("limiterEnabled"), true);
    ok &= m_timeline->updateClipProperty(clipId, QStringLiteral("normalizeEnabled"), true);
    m_statusText = ok ? QStringLiteral("Applied Voice Cleanup Preset") : QStringLiteral("Voice cleanup failed (locked/missing clip)");
    emit statusChanged();
    return ok;
}

} // namespace orstudio
