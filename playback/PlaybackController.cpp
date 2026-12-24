#include "playback/PlaybackController.h"
#include "color/ColorEngine.h"
#include "core/Logger.h"
#include "core/RationalTime.h"
#include "effects/EffectRegistry.h"
#include "motion/SubtitleCodec.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QPointer>
#include <QProcess>
#include <QThread>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>
#include <cmath>

namespace orstudio {

PlaybackController::PlaybackController(TimelineModel* timeline, ProjectModel* project,
                                       MediaManager* media, D3D11Backend* renderBackend,
                                       QString ffmpegPath, QObject* parent)
    : QObject(parent)
    , m_timeline(timeline)
    , m_project(project)
    , m_media(media)
    , m_render(renderBackend)
    , m_ffmpegPath(std::move(ffmpegPath)) {
    m_timer.setInterval(16);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &PlaybackController::onTick);

    if (m_timeline) {
        connect(m_timeline, &TimelineModel::playheadChanged, this, &PlaybackController::refreshLayers);
        connect(m_timeline, &TimelineModel::timelineChanged, this, &PlaybackController::refreshLayers);
    }
    if (m_project) {
        connect(m_project, &ProjectModel::mediaChanged, this, &PlaybackController::refreshLayers);
    }

    // Keep disk preview cache bounded (max 300 files / 200 MB, oldest pruned first).
    const QString previewDir = MediaManager::cacheBaseDir() + QStringLiteral("/preview");
    if (QDir(previewDir).exists()) {
        QFileInfoList files = QDir(previewDir).entryInfoList(QDir::Files, QDir::Time); // newest first
        qint64 totalBytes = 0;
        for (int i = 0; i < files.size(); ++i) {
            totalBytes += files[i].size();
            if (i >= 300 || totalBytes > (200LL * 1024 * 1024)) {
                QFile::remove(files[i].absoluteFilePath());
            }
        }
    }
    refreshLayers();
}

PlaybackController::~PlaybackController() {
    m_shuttingDown.storeRelease(1);
    m_timer.stop();
    QThreadPool::globalInstance()->waitForDone(3000);
}

void PlaybackController::setLooping(bool loop) {
    if (m_looping == loop) return;
    m_looping = loop;
    emit stateChanged();
}

void PlaybackController::setMuted(bool m) {
    if (m_muted == m) return;
    m_muted = m;
    emit audioChanged();
    refreshLayers();
}

void PlaybackController::setMasterVolume(double vol) {
    const double clamped = std::clamp(vol, 0.0, 2.0);
    if (std::abs(m_masterVolume - clamped) < 0.001) return;
    m_masterVolume = clamped;
    emit audioChanged();
    refreshLayers();
}

void PlaybackController::setPlaybackSpeed(double speed) {
    const double clamped = std::clamp(speed, 0.25, 4.0);
    if (std::abs(m_playbackSpeed - clamped) < 0.001) return;
    m_playbackSpeed = clamped;
    emit stateChanged();
}

void PlaybackController::setPreviewRes(const QString& res) {
    if (m_previewRes == res) return;
    m_previewRes = res;
    if (res == QStringLiteral("1/4")) m_previewScale = 0.25;
    else if (res == QStringLiteral("1/2")) m_previewScale = 0.5;
    else m_previewScale = 1.0;
    m_lastScrubKey.clear();
    emit previewChanged();
    scheduleScrubFrame();
}

void PlaybackController::setScopesEnabled(bool enabled) {
    if (m_scopesEnabled == enabled) return;
    m_scopesEnabled = enabled;
    if (m_scopesEnabled && !m_scrubFramePath.isEmpty()) {
        QImage img(m_scrubFramePath);
        if (!img.isNull()) m_liveScopes = ColorEngine::computeScopes(img);
    }
    emit scopesChanged();
}

void PlaybackController::play() {
    if (!m_timeline || m_playing) return;
    const qlonglong endLimit = (m_timeline->outPointTicks() > m_timeline->inPointTicks() && m_timeline->inPointTicks() >= 0)
                                   ? m_timeline->outPointTicks()
                                   : m_timeline->durationTicks();
    if (m_timeline->playheadTicks() >= endLimit) {
        m_timeline->setPlayheadTicks(std::max<qlonglong>(0, m_timeline->inPointTicks()));
    }
    m_playing = true;
    m_clock.restart();
    m_fpsClock.restart();
    m_fpsFrames = 0;
    m_droppedFrames = 0;
    m_timer.start();
    emit stateChanged();
    emit statsChanged();
}

void PlaybackController::pause() {
    if (!m_playing) return;
    m_playing = false;
    m_timer.stop();
    m_currentFps = 0.0;
    emit stateChanged();
    emit statsChanged();
    scheduleScrubFrame();
}

void PlaybackController::togglePlayPause() {
    if (m_playing) pause();
    else play();
}

void PlaybackController::stop() {
    pause();
    if (m_timeline) {
        m_timeline->setPlayheadTicks(std::max<qlonglong>(0, m_timeline->inPointTicks()));
    }
}

void PlaybackController::stepFrames(int deltaFrames) {
    pause();
    if (m_timeline) m_timeline->stepFrames(deltaFrames);
}

void PlaybackController::seekTicks(qlonglong ticks) {
    if (!m_timeline) return;
    m_timeline->setPlayheadTicks(ticks);
}

void PlaybackController::shuttle(int direction) {
    if (direction == 0) {
        pause();
        return;
    }
    if (direction > 0) {
        if (!m_playing) {
            setPlaybackSpeed(1.0);
            play();
        } else {
            setPlaybackSpeed(std::min(4.0, m_playbackSpeed * 2.0));
        }
    } else {
        pause();
        stepFrames(-5);
    }
}

void PlaybackController::onTick() {
    if (!m_timeline || !m_playing) return;
    const qint64 elapsedMs = m_clock.restart();
    if (elapsedMs > 80) {
        ++m_droppedFrames;
    }
    const int64_t deltaTicks = static_cast<int64_t>(std::llround((elapsedMs / 1000.0) * m_playbackSpeed * RationalTime::kTicksPerSecond));
    const qlonglong startBound = (m_timeline->inPointTicks() >= 0 && m_timeline->outPointTicks() > m_timeline->inPointTicks())
                                     ? m_timeline->inPointTicks()
                                     : 0;
    const qlonglong endBound = (m_timeline->outPointTicks() > startBound)
                                   ? m_timeline->outPointTicks()
                                   : m_timeline->durationTicks();

    const qlonglong next = m_timeline->playheadTicks() + deltaTicks;
    if (next >= endBound) {
        if (m_looping) {
            m_timeline->setPlayheadTicks(startBound);
        } else {
            m_timeline->setPlayheadTicks(endBound);
            pause();
            return;
        }
    } else {
        m_timeline->setPlayheadTicks(next);
    }

    ++m_fpsFrames;
    if (m_fpsClock.elapsed() >= 450) {
        m_currentFps = (m_fpsFrames * 1000.0) / std::max<qint64>(1, m_fpsClock.elapsed());
        m_fpsFrames = 0;
        m_fpsClock.restart();
        emit statsChanged();
    }
}

QString PlaybackController::resolvePlaybackSource(const ClipItem& c) const {
    if (m_media && !c.mediaId.isEmpty()) {
        const QString resolved = m_media->activePlaybackPath(c.mediaId);
        if (!resolved.isEmpty()) return resolved;
    }
    return c.sourcePath;
}

double PlaybackController::computeClipAudioGain(const ClipItem& c, const TrackItem& t,
                                                  bool anySolo, qlonglong phTicks) const {
    if (m_muted || c.disabled || t.muted) return 0.0;
    if (anySolo && !t.solo) return 0.0;

    const double baseVol = m_timeline ? m_timeline->evaluatePropertyAt(c.id, QStringLiteral("volume"), phTicks) : c.volume;
    double env = 1.0;
    const double relSec = static_cast<double>(phTicks - c.startTicks) / RationalTime::kTicksPerSecond;
    const double durSec = static_cast<double>(c.durationTicks) / RationalTime::kTicksPerSecond;
    if (c.fadeInSec > 0.001 && relSec < c.fadeInSec) {
        env = std::min(env, std::clamp(relSec / c.fadeInSec, 0.0, 1.0));
    }
    if (c.fadeOutSec > 0.001 && relSec > (durSec - c.fadeOutSec)) {
        env = std::min(env, std::clamp((durSec - relSec) / c.fadeOutSec, 0.0, 1.0));
    }
    return std::clamp(m_masterVolume * t.volume * baseVol * env, 0.0, 4.0);
}

void PlaybackController::refreshLayers() {
    QVariantMap nextVideoClip;
    QVariantList nextVisuals;
    QVariantList nextBelow;
    QVariantList nextAbove;
    QVariantList nextTexts;
    QVariantList nextAudios;
    if (!m_timeline) return;

    const qlonglong ph = m_timeline->playheadTicks();
    const auto& tracks = m_timeline->rawTracks();
    bool anySolo = false;
    for (const auto& t : tracks) {
        if (t.solo) {
            anySolo = true;
            break;
        }
    }

    int primaryVideoIdx = -1;
    // Iterate bottom-to-top so overlays draw on top of Main Video
    for (int ti = tracks.size() - 1; ti >= 0; --ti) {
        const auto& t = tracks[ti];
        if (!t.visible && (t.kind != TrackKind::Audio)) continue;

        for (const auto& c : t.clips) {
            if (c.disabled) continue;
            if (ph < c.startTicks || ph > c.startTicks + c.durationTicks) continue;

            const double relSec = static_cast<double>(ph - c.startTicks) / RationalTime::kTicksPerSecond;
            double srcSec = (static_cast<double>(c.sourceInTicks) / RationalTime::kTicksPerSecond) + (relSec * c.speed);
            if (c.freezeFrameSec >= 0.0) {
                srcSec = c.freezeFrameSec;
            } else if (c.reversed) {
                const double totalSpan = (static_cast<double>(c.durationTicks) / RationalTime::kTicksPerSecond) * c.speed;
                srcSec = std::max(0.0, (static_cast<double>(c.sourceInTicks) / RationalTime::kTicksPerSecond) + totalSpan - (relSec * c.speed));
            }

            if (t.kind == TrackKind::Text || t.kind == TrackKind::Subtitle) {
                QVariantMap layer = c.toVariantMap();
                layer.insert(QStringLiteral("clipTimeSec"), relSec);
                layer.insert(QStringLiteral("evalOpacity"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("opacity"), ph));
                nextTexts.append(layer);
            } else if (t.kind == TrackKind::Audio) {
                QVariantMap layer = c.toVariantMap();
                layer.insert(QStringLiteral("playbackPath"), resolvePlaybackSource(c));
                layer.insert(QStringLiteral("sourcePositionMs"), static_cast<qlonglong>(std::llround(srcSec * 1000.0)));
                layer.insert(QStringLiteral("effectiveGain"), computeClipAudioGain(c, t, anySolo, ph));
                nextAudios.append(layer);
            } else {
                QVariantMap layer = c.toVariantMap();
                layer.insert(QStringLiteral("playbackPath"), resolvePlaybackSource(c));
                layer.insert(QStringLiteral("clipTimeSec"), relSec);
                layer.insert(QStringLiteral("sourceSec"), srcSec);
                layer.insert(QStringLiteral("sourcePositionMs"), static_cast<qlonglong>(std::llround(srcSec * 1000.0)));
                layer.insert(QStringLiteral("evalOpacity"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("opacity"), ph));
                layer.insert(QStringLiteral("evalScale"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("scale"), ph));
                layer.insert(QStringLiteral("evalRotation"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("rotation"), ph));
                layer.insert(QStringLiteral("evalPosX"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("posX"), ph));
                layer.insert(QStringLiteral("evalPosY"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("posY"), ph));
                layer.insert(QStringLiteral("evalExposure"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("exposure"), ph));
                layer.insert(QStringLiteral("evalContrast"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("contrast"), ph));
                layer.insert(QStringLiteral("evalSaturation"), m_timeline->evaluatePropertyAt(c.id, QStringLiteral("saturation"), ph));
                layer.insert(QStringLiteral("effectiveGain"), computeClipAudioGain(c, t, anySolo, ph));
                if (c.kind == QStringLiteral("video")) {
                    primaryVideoIdx = nextVisuals.size();
                }
                nextVisuals.append(layer);
            }
        }
    }

    if (primaryVideoIdx >= 0) {
        nextVideoClip = nextVisuals[primaryVideoIdx].toMap();
        for (int i = 0; i < nextVisuals.size(); ++i) {
            if (i < primaryVideoIdx) nextBelow.append(nextVisuals[i]);
            else if (i > primaryVideoIdx) nextAbove.append(nextVisuals[i]);
        }
    } else if (!nextVisuals.isEmpty()) {
        nextVideoClip = nextVisuals.last().toMap();
        nextBelow = nextVisuals;
    }

    // Build structural signature to avoid thrashing QML Repeater delegates on 60Hz ticks
    QStringList sigParts;
    for (const auto& v : nextVisuals) {
        const QVariantMap m = v.toMap();
        sigParts << QStringLiteral("V:%1:%2:%3:%4:%5:%6:%7:%8:%9:%10")
                        .arg(m.value(QStringLiteral("id")).toString(),
                             m.value(QStringLiteral("playbackPath")).toString())
                        .arg(m.value(QStringLiteral("evalOpacity")).toDouble(), 0, 'f', 3)
                        .arg(m.value(QStringLiteral("evalScale")).toDouble(), 0, 'f', 3)
                        .arg(m.value(QStringLiteral("evalRotation")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("evalPosX")).toDouble(), 0, 'f', 1)
                        .arg(m.value(QStringLiteral("evalPosY")).toDouble(), 0, 'f', 1)
                        .arg(m.value(QStringLiteral("evalExposure")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("evalContrast")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("evalSaturation")).toDouble(), 0, 'f', 2);
        sigParts << QStringLiteral("C:%1:%2:%3:%4:%5:%6:%7:%8:%9:%10")
                        .arg(m.value(QStringLiteral("highlights")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("shadows")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("whites")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("blacks")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("temperature")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("tint")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("vibrance")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("liftR")).toDouble() + m.value(QStringLiteral("liftG")).toDouble() + m.value(QStringLiteral("liftB")).toDouble()
                             + m.value(QStringLiteral("gammaR")).toDouble() + m.value(QStringLiteral("gammaG")).toDouble() + m.value(QStringLiteral("gammaB")).toDouble()
                             + m.value(QStringLiteral("gainR")).toDouble() + m.value(QStringLiteral("gainG")).toDouble() + m.value(QStringLiteral("gainB")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("lutPath")).toString(),
                             EffectRegistry::buildFfmpegVideoFilters(QJsonArray::fromVariantList(m.value(QStringLiteral("effects")).toList())).join(QLatin1Char(',')));
    }
    for (const auto& tx : nextTexts) {
        const QVariantMap m = tx.toMap();
        sigParts << QStringLiteral("T:%1:%2:%3:%4:%5:%6:%7:%8:%9")
                        .arg(m.value(QStringLiteral("id")).toString(),
                             m.value(QStringLiteral("textContent")).toString())
                        .arg(m.value(QStringLiteral("evalOpacity")).toDouble(), 0, 'f', 3)
                        .arg(m.value(QStringLiteral("textColor")).toString())
                        .arg(m.value(QStringLiteral("textFontSize")).toInt())
                        .arg(m.value(QStringLiteral("textVertical")).toBool() ? 1 : 0)
                        .arg(m.value(QStringLiteral("textAnimationIn")).toString())
                        .arg(m.value(QStringLiteral("textBgOpacity")).toDouble(), 0, 'f', 2)
                        .arg(m.value(QStringLiteral("clipTimeSec")).toDouble(), 0, 'f', 2);
    }
    for (const auto& au : nextAudios) {
        const QVariantMap m = au.toMap();
        sigParts << QStringLiteral("A:%1:%2:%3")
                        .arg(m.value(QStringLiteral("id")).toString(),
                             m.value(QStringLiteral("playbackPath")).toString())
                        .arg(m.value(QStringLiteral("effectiveGain")).toDouble(), 0, 'f', 2);
    }
    sigParts << QStringLiteral("VG:%1:%2")
                    .arg(nextVideoClip.value(QStringLiteral("id")).toString())
                    .arg(nextVideoClip.value(QStringLiteral("effectiveGain")).toDouble(), 0, 'f', 2);

    const QString sig = sigParts.join(QLatin1Char('|'));
    const bool structChanged = (sig != m_lastLayerSignature);

    m_activeVideoClip = nextVideoClip;
    m_activeAudioLayers = nextAudios;

    if (structChanged) {
        m_lastLayerSignature = sig;
        m_activeVisualLayers = nextVisuals;
        m_activeVisualBelowVideo = nextBelow;
        m_activeVisualAboveVideo = nextAbove;
        m_activeTextLayers = nextTexts;
        emit frameChanged();
    } else {
        emit playbackSyncTick();
    }
    if (!m_playing) {
        scheduleScrubFrame();
    }
}

QString PlaybackController::maskOverlayPathForClip(const QVariantMap& clipParams) {
    const QString shape = clipParams.value(QStringLiteral("maskShape"), QStringLiteral("none")).toString();
    if (shape == QStringLiteral("none") || shape.isEmpty()) return {};
    const QString cid = clipParams.value(QStringLiteral("id")).toString();
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11")
                            .arg(cid, shape)
                            .arg(clipParams.value(QStringLiteral("maskWidth"), 0.72).toDouble(), 0, 'f', 3)
                            .arg(clipParams.value(QStringLiteral("maskHeight"), 0.72).toDouble(), 0, 'f', 3)
                            .arg(clipParams.value(QStringLiteral("maskX"), 0.0).toDouble(), 0, 'f', 3)
                            .arg(clipParams.value(QStringLiteral("maskY"), 0.0).toDouble(), 0, 'f', 3)
                            .arg(clipParams.value(QStringLiteral("maskRotation"), 0.0).toDouble(), 0, 'f', 1)
                            .arg(clipParams.value(QStringLiteral("maskFeather"), 0.0).toDouble(), 0, 'f', 3)
                            .arg(clipParams.value(QStringLiteral("maskCornerRadius"), 0.12).toDouble(), 0, 'f', 3)
                            .arg(clipParams.value(QStringLiteral("maskInverted"), false).toBool() ? 1 : 0)
                            .arg(clipParams.value(QStringLiteral("maskOpacity"), 1.0).toDouble(), 0, 'f', 2);
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex().left(14));
    const QString outPath = MediaManager::cacheBaseDir() + QStringLiteral("/preview/mask_%1.png").arg(hash);
    if (QFileInfo::exists(outPath) && QFileInfo(outPath).size() > 0) return outPath;
    ClipItem c = ClipItem::fromJson(QJsonObject::fromVariantMap(clipParams));
    return SubtitleCodec::renderMaskAlphaPng(c, 320, 180, outPath);
}

QString PlaybackController::extractGradedFrameSync(const QString& sourcePath, double sourceSec,
                                                   const QVariantMap& clipParams, int targetWidth) {
    if (sourcePath.isEmpty() || !QFileInfo::exists(sourcePath)) return {};

    const bool isImage = clipParams.value(QStringLiteral("kind")).toString() == QStringLiteral("image");
    const QString cacheDir = MediaManager::cacheBaseDir() + QStringLiteral("/preview");
    QDir().mkpath(cacheDir);

    const float exp = static_cast<float>(clipParams.value(QStringLiteral("evalExposure"), clipParams.value(QStringLiteral("exposure"), 0.0)).toDouble());
    const float con = static_cast<float>(clipParams.value(QStringLiteral("evalContrast"), clipParams.value(QStringLiteral("contrast"), 1.0)).toDouble());
    const float hi = static_cast<float>(clipParams.value(QStringLiteral("highlights"), 0.0).toDouble());
    const float sh = static_cast<float>(clipParams.value(QStringLiteral("shadows"), 0.0).toDouble());
    const float wht = static_cast<float>(clipParams.value(QStringLiteral("whites"), 0.0).toDouble());
    const float blk = static_cast<float>(clipParams.value(QStringLiteral("blacks"), 0.0).toDouble());
    const float sat = static_cast<float>(clipParams.value(QStringLiteral("evalSaturation"), clipParams.value(QStringLiteral("saturation"), 1.0)).toDouble());
    const float vib = static_cast<float>(clipParams.value(QStringLiteral("vibrance"), 0.0).toDouble());
    const float temp = static_cast<float>(clipParams.value(QStringLiteral("temperature"), 0.0).toDouble());
    const float tint = static_cast<float>(clipParams.value(QStringLiteral("tint"), 0.0).toDouble());
    const float liftR = static_cast<float>(clipParams.value(QStringLiteral("liftR"), 0.0).toDouble());
    const float liftG = static_cast<float>(clipParams.value(QStringLiteral("liftG"), 0.0).toDouble());
    const float liftB = static_cast<float>(clipParams.value(QStringLiteral("liftB"), 0.0).toDouble());
    const float gammaR = static_cast<float>(clipParams.value(QStringLiteral("gammaR"), 0.0).toDouble());
    const float gammaG = static_cast<float>(clipParams.value(QStringLiteral("gammaG"), 0.0).toDouble());
    const float gammaB = static_cast<float>(clipParams.value(QStringLiteral("gammaB"), 0.0).toDouble());
    const float gainR = static_cast<float>(clipParams.value(QStringLiteral("gainR"), 0.0).toDouble());
    const float gainG = static_cast<float>(clipParams.value(QStringLiteral("gainG"), 0.0).toDouble());
    const float gainB = static_cast<float>(clipParams.value(QStringLiteral("gainB"), 0.0).toDouble());
    const QString lutPath = clipParams.value(QStringLiteral("lutPath")).toString();

    const QJsonArray fxArr = QJsonArray::fromVariantList(clipParams.value(QStringLiteral("effects")).toList());
    const QString fxJoined = EffectRegistry::buildFfmpegVideoFilterChain(fxArr, QStringLiteral("pv"));

    // Frame-accurate timestamp key (exact millisecond precision rounded to timeline frame grid)
    const double fps = m_timeline ? (static_cast<double>(std::max(1, m_timeline->fpsNum())) / std::max(1, m_timeline->fpsDen())) : 30.0;
    const double frameAlignedSec = isImage ? 0.0 : (std::llround(std::max(0.0, sourceSec) * fps) / fps);
    const QString rawKeyRaw = QStringLiteral("%1|%2|%3").arg(sourcePath).arg(frameAlignedSec, 0, 'f', 3).arg(targetWidth);
    const QString rawHash = QString::fromLatin1(QCryptographicHash::hash(rawKeyRaw.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    const QString cachedRawPath = cacheDir + QStringLiteral("/raw_%1.jpg").arg(rawHash);

    const QString keyRaw = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16")
                               .arg(rawKeyRaw, lutPath, fxJoined)
                               .arg(exp, 0, 'f', 2).arg(con, 0, 'f', 2)
                               .arg(hi, 0, 'f', 2).arg(sh, 0, 'f', 2)
                               .arg(wht, 0, 'f', 2).arg(blk, 0, 'f', 2)
                               .arg(sat, 0, 'f', 2).arg(vib, 0, 'f', 2)
                               .arg(temp, 0, 'f', 2).arg(tint, 0, 'f', 2)
                               .arg(liftR + liftG + liftB, 0, 'f', 2)
                               .arg(gammaR + gammaG + gammaB, 0, 'f', 2)
                               .arg(gainR + gainG + gainB, 0, 'f', 2);
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(keyRaw.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    const QString outPath = cacheDir + QStringLiteral("/prv_%1.jpg").arg(hash);
    if (QFileInfo::exists(outPath) && QFileInfo(outPath).size() > 0) {
        return outPath;
    }

    QImage img;
    if (isImage && fxJoined.isEmpty() && !sourcePath.toLower().endsWith(QStringLiteral(".avif"))) {
        img.load(sourcePath);
        if (!img.isNull() && img.width() > targetWidth) {
            img = img.scaledToWidth(targetWidth, Qt::SmoothTransformation);
        }
    } else if (!m_ffmpegPath.isEmpty()) {
        // Keep ungraded raw frame cached for instant Before/After split-screen comparison
        if (!QFileInfo::exists(cachedRawPath) || QFileInfo(cachedRawPath).size() == 0) {
            QStringList rawArgs = {QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error")};
            if (!isImage) rawArgs << QStringLiteral("-ss") << QString::number(frameAlignedSec, 'f', 3);
            rawArgs << QStringLiteral("-i") << sourcePath
                    << QStringLiteral("-frames:v") << QStringLiteral("1")
                    << QStringLiteral("-vf") << QStringLiteral("scale=%1:-2:flags=fast_bilinear").arg(std::max(160, targetWidth))
                    << QStringLiteral("-q:v") << QStringLiteral("4")
                    << cachedRawPath;
            QProcess rp;
            rp.start(m_ffmpegPath, rawArgs);
            rp.waitForFinished(8000);
        }

        if (fxJoined.isEmpty() && QFileInfo::exists(cachedRawPath)) {
            img.load(cachedRawPath);
        } else {
            const QString fxTmp = cacheDir + QStringLiteral("/fx_%1.jpg").arg(hash);
            QString vf = QStringLiteral("scale=%1:-2:flags=fast_bilinear").arg(std::max(160, targetWidth));
            if (!fxJoined.isEmpty()) vf += QLatin1Char(',') + fxJoined;
            QStringList args = {QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error")};
            if (!isImage) args << QStringLiteral("-ss") << QString::number(frameAlignedSec, 'f', 3);
            args << QStringLiteral("-i") << sourcePath
                 << QStringLiteral("-frames:v") << QStringLiteral("1")
                 << QStringLiteral("-vf") << vf
                 << QStringLiteral("-q:v") << QStringLiteral("4")
                 << fxTmp;
            QProcess proc;
            proc.start(m_ffmpegPath, args);
            if (proc.waitForFinished(10000) && proc.exitCode() == 0 && QFileInfo::exists(fxTmp)) {
                img.load(fxTmp);
                QFile::remove(fxTmp);
            }
        }
    }
    if (img.isNull()) return {};

    const bool needsGrade = std::abs(exp) > 1e-3f || std::abs(con - 1.0f) > 1e-3f ||
                            std::abs(hi) > 1e-3f || std::abs(sh) > 1e-3f ||
                            std::abs(sat - 1.0f) > 1e-3f || std::abs(temp) > 1e-3f;
    const bool needsExtended = std::abs(wht) > 1e-3f || std::abs(blk) > 1e-3f || std::abs(tint) > 1e-3f ||
                               std::abs(vib) > 1e-3f || std::abs(liftR) > 1e-3f || std::abs(liftG) > 1e-3f ||
                               std::abs(liftB) > 1e-3f || std::abs(gammaR) > 1e-3f || std::abs(gammaG) > 1e-3f ||
                               std::abs(gammaB) > 1e-3f || std::abs(gainR) > 1e-3f || std::abs(gainG) > 1e-3f ||
                               std::abs(gainB) > 1e-3f || !lutPath.isEmpty();

    QImage finalImg = img;
    bool usedGpu = false;
    if (needsExtended) {
        ExtendedColorParams ep;
        ep.exposure = exp; ep.contrast = con; ep.highlights = hi; ep.shadows = sh;
        ep.whites = wht; ep.blacks = blk; ep.temperature = temp; ep.tint = tint;
        ep.saturation = sat; ep.vibrance = vib;
        ep.liftR = liftR; ep.liftG = liftG; ep.liftB = liftB;
        ep.gammaR = gammaR; ep.gammaG = gammaG; ep.gammaB = gammaB;
        ep.gainR = gainR; ep.gainG = gainG; ep.gainB = gainB;
        CubeLut3D lut = lutPath.isEmpty() ? CubeLut3D{} : ColorEngine::parseCubeFile(lutPath);
        finalImg = ColorEngine::applyGradeAndLutCpu(img, ep, lut.isValid() ? &lut : nullptr);
    } else if (needsGrade) {
        D3D11Backend::ColorAdjustParams params{exp, con, hi, sh, sat, temp, 1.0f};
        finalImg = m_render ? m_render->applyColorAdjust(img, params, false, &usedGpu)
                            : D3D11Backend::applyColorAdjustCpu(img, params);
    }
    m_lastGradeUsedGpu.storeRelease(usedGpu ? 1 : 0);
    if (!finalImg.save(outPath, "JPG", 90)) return {};
    return outPath;
}

void PlaybackController::scheduleScrubFrame() {
    if (m_activeVideoClip.isEmpty() || m_activeVideoClip.value(QStringLiteral("kind")).toString() != QStringLiteral("video")) {
        if (!m_scrubFramePath.isEmpty() || !m_rawFramePath.isEmpty()) {
            m_scrubFramePath.clear();
            m_rawFramePath.clear();
            m_lastScrubKey.clear();
            m_latestDesiredScrubKey.clear();
            m_lastScrubClipId.clear();
            m_scrubRequestSeq.fetchAndAddOrdered(1);
            emit scrubFrameChanged();
        }
        return;
    }

    const QString clipId = m_activeVideoClip.value(QStringLiteral("id")).toString();
    // Clear previous clip's frame immediately on clip boundary so adjacent footage never leaks
    if (clipId != m_lastScrubClipId) {
        m_lastScrubClipId = clipId;
        if (!m_scrubFramePath.isEmpty() || !m_rawFramePath.isEmpty()) {
            m_scrubFramePath.clear();
            m_rawFramePath.clear();
            emit scrubFrameChanged();
        }
    }

    const QString srcPath = m_activeVideoClip.value(QStringLiteral("playbackPath")).toString();
    const double fps = m_timeline ? (static_cast<double>(std::max(1, m_timeline->fpsNum())) / std::max(1, m_timeline->fpsDen())) : 30.0;
    const double srcSec = std::llround(std::max(0.0, m_activeVideoClip.value(QStringLiteral("sourceSec")).toDouble()) * fps) / fps;
    const int targetW = (m_previewRes == QStringLiteral("1/4")) ? 320
                        : ((m_previewRes == QStringLiteral("1/2")) ? 640 : 1280);
    const QJsonArray fxArr = QJsonArray::fromVariantList(m_activeVideoClip.value(QStringLiteral("effects")).toList());
    const QString fxSig = EffectRegistry::buildFfmpegVideoFilterChain(fxArr, QStringLiteral("pv"));
    const QString scrubKey = QStringLiteral("%1|%2@%3w%4e%5c%6h%7sh%8wt%9bk%10s%11v%12t%13tn%14l%15g%16gn%17lut%18fx%19")
                                 .arg(clipId, srcPath)
                                 .arg(srcSec, 0, 'f', 3)
                                 .arg(targetW)
                                 .arg(m_activeVideoClip.value(QStringLiteral("evalExposure")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("evalContrast")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("highlights")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("shadows")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("whites")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("blacks")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("evalSaturation")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("vibrance")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("temperature")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("tint")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("liftR")).toDouble() + m_activeVideoClip.value(QStringLiteral("liftG")).toDouble() + m_activeVideoClip.value(QStringLiteral("liftB")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("gammaR")).toDouble() + m_activeVideoClip.value(QStringLiteral("gammaG")).toDouble() + m_activeVideoClip.value(QStringLiteral("gammaB")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("gainR")).toDouble() + m_activeVideoClip.value(QStringLiteral("gainG")).toDouble() + m_activeVideoClip.value(QStringLiteral("gainB")).toDouble(), 0, 'f', 2)
                                 .arg(m_activeVideoClip.value(QStringLiteral("lutPath")).toString(), fxSig);

    const QString rawKeyRaw = QStringLiteral("%1|%2|%3").arg(srcPath).arg(srcSec, 0, 'f', 3).arg(targetW);
    const QString rawHash = QString::fromLatin1(QCryptographicHash::hash(rawKeyRaw.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    const QString rawPathExpected = MediaManager::cacheBaseDir() + QStringLiteral("/preview/raw_%1.jpg").arg(rawHash);

    m_latestDesiredScrubKey = scrubKey;

    // Instant in-memory LRU cache hit (refresh recency & preserve ungraded raw frame path)
    if (m_framePathCache.contains(scrubKey)) {
        const QString cached = m_framePathCache.value(scrubKey);
        if (QFileInfo::exists(cached)) {
            m_frameCacheOrder.removeOne(scrubKey);
            m_frameCacheOrder.enqueue(scrubKey);
            m_lastScrubKey = scrubKey;
            m_pendingScrub = false;
            m_scrubRequestSeq.fetchAndAddOrdered(1);
            const QString rawHit = QFileInfo::exists(rawPathExpected) ? rawPathExpected : cached;
            if (m_scrubFramePath != cached || m_rawFramePath != rawHit) {
                m_scrubFramePath = cached;
                m_rawFramePath = rawHit;
                emit scrubFrameChanged();
            }
            return;
        }
        m_framePathCache.remove(scrubKey);
        m_frameCacheOrder.removeOne(scrubKey);
    }

    if (scrubKey == m_lastScrubKey && !m_scrubFramePath.isEmpty()) {
        return;
    }
    if (m_decodeInFlight.loadAcquire() > 0) {
        m_pendingScrub = true;
        m_scrubRequestSeq.fetchAndAddOrdered(1);
        return;
    }
    m_pendingScrub = false;
    m_lastScrubKey = scrubKey;
    const int reqSeq = m_scrubRequestSeq.fetchAndAddOrdered(1) + 1;

    const QVariantMap clipCopy = m_activeVideoClip;
    const bool wantScopes = m_scopesEnabled;
    QPointer<PlaybackController> self(this);
    m_decodeInFlight.storeRelease(1);
    (void)QtConcurrent::run([self, reqSeq, scrubKey, srcPath, srcSec, clipCopy, targetW, rawPathExpected, wantScopes]() {
        if (!self || self->m_shuttingDown.loadAcquire()) return;
        const QString out = self->extractGradedFrameSync(srcPath, srcSec, clipCopy, targetW);
        QVariantMap scopes;
        if (wantScopes && !out.isEmpty()) {
            QImage img(out);
            if (!img.isNull()) scopes = ColorEngine::computeScopes(img);
        }
        QMetaObject::invokeMethod(self.data(), [self, reqSeq, scrubKey, out, rawPathExpected, scopes, wantScopes]() {
            if (!self) return;
            self->m_decodeInFlight.storeRelease(0);
            if (!out.isEmpty()) {
                self->m_framePathCache.insert(scrubKey, out);
                self->m_frameCacheOrder.removeOne(scrubKey);
                self->m_frameCacheOrder.enqueue(scrubKey);
                while (self->m_frameCacheOrder.size() > 60) {
                    const QString old = self->m_frameCacheOrder.dequeue();
                    self->m_framePathCache.remove(old);
                }
            }
            // Only publish if this decoded result matches the latest requested clip + frame!
            if (reqSeq == self->m_scrubRequestSeq.loadAcquire()
                    && scrubKey == self->m_latestDesiredScrubKey
                    && !self->m_pendingScrub) {
                bool changed = false;
                if (!out.isEmpty() && self->m_scrubFramePath != out) {
                    self->m_scrubFramePath = out;
                    changed = true;
                }
                const QString rawOut = QFileInfo::exists(rawPathExpected) ? rawPathExpected : out;
                if (!rawOut.isEmpty() && self->m_rawFramePath != rawOut) {
                    self->m_rawFramePath = rawOut;
                    changed = true;
                }
                if (changed) emit self->scrubFrameChanged();
                if (wantScopes && !scopes.isEmpty()) {
                    self->m_liveScopes = scopes;
                    emit self->scopesChanged();
                }
            } else if (scrubKey != self->m_latestDesiredScrubKey && !self->m_playing) {
                self->m_pendingScrub = true;
            }
            if (self->m_pendingScrub && !self->m_playing) {
                self->m_pendingScrub = false;
                self->scheduleScrubFrame();
            }
        }, Qt::QueuedConnection);
    });
}

void PlaybackController::waitForPreviewFrame(int timeoutMs) {
    QElapsedTimer timer;
    timer.start();
    while (m_decodeInFlight.loadAcquire() > 0 && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 40);
        QThread::msleep(15);
    }
}

} // namespace orstudio
