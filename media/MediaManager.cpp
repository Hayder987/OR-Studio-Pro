#include "media/MediaManager.h"
#include "core/Logger.h"
#include "core/RationalTime.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>
#include <QThreadPool>
#include <QUuid>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace orstudio {
namespace {

QStringList supportedExtensions() {
    static const QStringList exts = {
        QStringLiteral("mp4"), QStringLiteral("mov"), QStringLiteral("mkv"),
        QStringLiteral("avi"), QStringLiteral("webm"), QStringLiteral("m4v"),
        QStringLiteral("mp3"), QStringLiteral("wav"), QStringLiteral("aac"),
        QStringLiteral("flac"), QStringLiteral("m4a"), QStringLiteral("ogg"),
        QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
        QStringLiteral("tiff"), QStringLiteral("tif"), QStringLiteral("webp"),
        QStringLiteral("gif"), QStringLiteral("avif"), QStringLiteral("svg"),
        QStringLiteral("exr"), QStringLiteral("srt"), QStringLiteral("vtt")
    };
    return exts;
}

QString classifyByExtension(const QString& ext) {
    const QString e = ext.toLower();
    if (e == QStringLiteral("mp3") || e == QStringLiteral("wav") || e == QStringLiteral("aac") ||
        e == QStringLiteral("flac") || e == QStringLiteral("m4a") || e == QStringLiteral("ogg")) {
        return QStringLiteral("audio");
    }
    if (e == QStringLiteral("srt") || e == QStringLiteral("vtt")) {
        return QStringLiteral("caption");
    }
    if (e == QStringLiteral("png") || e == QStringLiteral("jpg") || e == QStringLiteral("jpeg") ||
        e == QStringLiteral("tiff") || e == QStringLiteral("tif") || e == QStringLiteral("webp") ||
        e == QStringLiteral("gif") || e == QStringLiteral("avif") || e == QStringLiteral("svg") ||
        e == QStringLiteral("exr")) {
        return QStringLiteral("image");
    }
    return QStringLiteral("video");
}

QString binForMediaType(const QString& mediaType) {
    if (mediaType == QStringLiteral("audio")) return QStringLiteral("Audio");
    if (mediaType == QStringLiteral("caption")) return QStringLiteral("Captions");
    if (mediaType == QStringLiteral("image")) return QStringLiteral("Graphics");
    return QStringLiteral("Footage");
}

void parseFraction(const QString& frac, int& num, int& den) {
    const QStringList parts = frac.split(QLatin1Char('/'));
    if (parts.size() == 2) {
        bool ok1 = false, ok2 = false;
        const int n = parts[0].toInt(&ok1);
        const int d = parts[1].toInt(&ok2);
        if (ok1 && ok2 && n > 0 && d > 0) {
            num = n;
            den = d;
            return;
        }
    }
    const double fps = frac.toDouble();
    if (fps > 0.0) {
        num = static_cast<int>(std::llround(fps * 1000.0));
        den = 1000;
    } else {
        num = 0;
        den = 1;
    }
}

QVariantList loadWaveformJson(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return {};
    QVariantList out;
    for (const auto& v : doc.array()) out.append(v.toDouble());
    return out;
}

bool saveWaveformJson(const QString& path, const QVariantList& peaks) {
    QJsonArray arr;
    for (const auto& v : peaks) arr.append(v.toDouble());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    return true;
}

QStringList loadExistingFilmstripFrames(const QString& stripDir, const QString& hashKey, int maxCount = 12) {
    QStringList frames;
    if (stripDir.isEmpty() || !QDir(stripDir).exists()) return frames;
    for (int i = 1; i <= maxCount; ++i) {
        const QString fp = stripDir + QStringLiteral("/%1_f%2.jpg").arg(hashKey).arg(i, 2, 10, QLatin1Char('0'));
        if (QFileInfo::exists(fp) && QFileInfo(fp).size() > 0) {
            frames.append(fp);
        }
    }
    return frames;
}

} // namespace

MediaManager::MediaManager(ProjectModel* project, TimelineModel* timeline,
                           StorageDb* storageDb, QString ffmpegPath, QString ffprobePath,
                           QObject* parent)
    : QObject(parent)
    , m_project(project)
    , m_timeline(timeline)
    , m_db(storageDb)
    , m_ffmpegPath(std::move(ffmpegPath))
    , m_ffprobePath(std::move(ffprobePath)) {}

MediaManager::~MediaManager() {
    m_shuttingDown.storeRelease(1);
    QThreadPool::globalInstance()->waitForDone(5000);
}

QString MediaManager::cacheBaseDir() {
    const QString overrideDir = qEnvironmentVariable("ORSTUDIO_TEST_DATA_DIR");
    const QString base = overrideDir.isEmpty()
                             ? (QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/ORStudioPro/cache"))
                             : (overrideDir + QStringLiteral("/cache"));
    QDir().mkpath(base + QStringLiteral("/thumbnails"));
    QDir().mkpath(base + QStringLiteral("/filmstrips"));
    QDir().mkpath(base + QStringLiteral("/waveforms"));
    QDir().mkpath(base + QStringLiteral("/proxies"));
    QDir().mkpath(base + QStringLiteral("/extracted"));
    return base;
}

QString MediaManager::mediaHashKey(const QString& filePath, qint64 fileSize, qint64 mtimeMs) {
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(QDir::fromNativeSeparators(filePath).toLower().toUtf8());
    h.addData(QByteArray::number(fileSize));
    h.addData(QByteArray::number(mtimeMs));
    return QString::fromLatin1(h.result().toHex().left(16));
}

QString MediaManager::contentQuickHash(const QString& filePath, qint64 fileSize) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return {};
    constexpr qint64 kChunk = 65536;
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(QByteArray::number(fileSize));
    h.addData(f.read(kChunk));
    if (fileSize > kChunk * 2) {
        f.seek(fileSize - kChunk);
        h.addData(f.read(kChunk));
    } else if (fileSize > kChunk) {
        h.addData(f.readAll());
    }
    return QString::fromLatin1(h.result().toHex().left(16));
}

bool MediaManager::isSupportedMediaFile(const QString& filePath) {
    return supportedExtensions().contains(QFileInfo(filePath).suffix().toLower());
}

int MediaManager::countCaptionCues(const QString& filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return 0;
    const QString content = QString::fromUtf8(f.readAll());
    static const QRegularExpression re(QStringLiteral("-->"));
    int count = 0;
    auto it = re.globalMatch(content);
    while (it.hasNext()) {
        it.next();
        ++count;
    }
    return count;
}

QVariantMap MediaManager::parseFfprobeJson(const QByteArray& jsonBytes, const QString& filePath) {
    QFileInfo fi(filePath);
    QVariantMap out;
    const QString ext = fi.suffix().toLower();
    QString mediaType = classifyByExtension(ext);
    out.insert(QStringLiteral("filePath"), QDir::fromNativeSeparators(fi.absoluteFilePath()));
    out.insert(QStringLiteral("name"), fi.fileName());
    out.insert(QStringLiteral("fileSize"), fi.size());
    out.insert(QStringLiteral("mtimeMs"), fi.lastModified().toMSecsSinceEpoch());
    out.insert(QStringLiteral("mediaType"), mediaType);
    out.insert(QStringLiteral("width"), 0);
    out.insert(QStringLiteral("height"), 0);
    out.insert(QStringLiteral("fpsNum"), 0);
    out.insert(QStringLiteral("fpsDen"), 1);
    out.insert(QStringLiteral("videoCodec"), QStringLiteral(""));
    out.insert(QStringLiteral("audioCodec"), QStringLiteral(""));
    out.insert(QStringLiteral("pixFmt"), QStringLiteral(""));
    out.insert(QStringLiteral("sampleRate"), 0);
    out.insert(QStringLiteral("channels"), 0);
    out.insert(QStringLiteral("hasVideo"), false);
    out.insert(QStringLiteral("hasAudio"), false);
    out.insert(QStringLiteral("durationSec"), 0.0);

    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject()) return out;
    const QJsonObject root = doc.object();
    const QJsonObject fmt = root.value(QStringLiteral("format")).toObject();
    double durSec = fmt.value(QStringLiteral("duration")).toString().toDouble();
    if (durSec <= 0.0) durSec = fmt.value(QStringLiteral("duration")).toDouble();

    int width = 0, height = 0, fpsNum = 0, fpsDen = 1, sr = 0, ch = 0;
    bool hasVideo = false, hasAudio = false;
    QString vCodec, aCodec, pixFmt;

    for (const auto& sv : root.value(QStringLiteral("streams")).toArray()) {
        const QJsonObject s = sv.toObject();
        const QString ct = s.value(QStringLiteral("codec_type")).toString();
        if (ct == QStringLiteral("video") && !hasVideo) {
            hasVideo = true;
            vCodec = s.value(QStringLiteral("codec_name")).toString();
            pixFmt = s.value(QStringLiteral("pix_fmt")).toString();
            width = s.value(QStringLiteral("width")).toInt();
            height = s.value(QStringLiteral("height")).toInt();
            parseFraction(s.value(QStringLiteral("r_frame_rate")).toString(), fpsNum, fpsDen);
        } else if (ct == QStringLiteral("audio") && !hasAudio) {
            hasAudio = true;
            aCodec = s.value(QStringLiteral("codec_name")).toString();
            sr = s.value(QStringLiteral("sample_rate")).toString().toInt();
            if (sr <= 0) sr = s.value(QStringLiteral("sample_rate")).toInt();
            ch = s.value(QStringLiteral("channels")).toInt();
        }
    }

    if (mediaType == QStringLiteral("image")) {
        durSec = 5.0; // Default still-image duration on timeline
    }
    if (mediaType == QStringLiteral("video") && !hasVideo && hasAudio) {
        mediaType = QStringLiteral("audio");
    }

    out.insert(QStringLiteral("mediaType"), mediaType);
    out.insert(QStringLiteral("width"), width);
    out.insert(QStringLiteral("height"), height);
    out.insert(QStringLiteral("fpsNum"), fpsNum);
    out.insert(QStringLiteral("fpsDen"), fpsDen);
    out.insert(QStringLiteral("videoCodec"), vCodec);
    out.insert(QStringLiteral("audioCodec"), aCodec);
    out.insert(QStringLiteral("pixFmt"), pixFmt);
    out.insert(QStringLiteral("sampleRate"), sr);
    out.insert(QStringLiteral("channels"), ch);
    out.insert(QStringLiteral("hasVideo"), hasVideo);
    out.insert(QStringLiteral("hasAudio"), hasAudio);
    out.insert(QStringLiteral("durationSec"), durSec);
    out.insert(QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(std::max(0.04, durSec)).ticks));

    QString resLabel;
    if (mediaType == QStringLiteral("video")) {
        const double fps = (fpsDen > 0) ? (static_cast<double>(fpsNum) / fpsDen) : 0.0;
        resLabel = QStringLiteral("%1x%2 · %3 fps · %4")
                       .arg(width).arg(height)
                       .arg(fps > 0.0 ? QString::number(fps, 'f', std::abs(fps - std::round(fps)) > 0.01 ? 2 : 0) : QStringLiteral("?"))
                       .arg(vCodec.toUpper());
    } else if (mediaType == QStringLiteral("image")) {
        resLabel = QStringLiteral("%1x%2 · %3").arg(width).arg(height).arg(ext.toUpper());
    } else if (mediaType == QStringLiteral("audio")) {
        resLabel = QStringLiteral("%1 kHz · %2ch · %3")
                       .arg(sr > 0 ? QString::number(sr / 1000.0, 'f', sr % 1000 == 0 ? 0 : 1) : QStringLiteral("?"))
                       .arg(ch).arg(aCodec.toUpper());
    }
    out.insert(QStringLiteral("resolutionLabel"), resLabel);
    out.insert(QStringLiteral("metadataJson"), QString::fromUtf8(jsonBytes));
    return out;
}

QVariantMap MediaManager::probeFileSync(const QString& filePath) {
    QFileInfo fi(filePath);
    if (!fi.exists()) {
        return {};
    }
    const QString norm = QDir::fromNativeSeparators(fi.absoluteFilePath());
    const QString ext = fi.suffix().toLower();
    const QString typeHint = classifyByExtension(ext);

    if (typeHint == QStringLiteral("caption")) {
        const int cues = countCaptionCues(norm);
        const double estDur = std::max(5.0, cues * 2.5);
        return {
            {QStringLiteral("filePath"), norm},
            {QStringLiteral("name"), fi.fileName()},
            {QStringLiteral("fileSize"), fi.size()},
            {QStringLiteral("mtimeMs"), fi.lastModified().toMSecsSinceEpoch()},
            {QStringLiteral("mediaType"), QStringLiteral("caption")},
            {QStringLiteral("cueCount"), cues},
            {QStringLiteral("durationSec"), estDur},
            {QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(estDur).ticks)},
            {QStringLiteral("hasVideo"), false},
            {QStringLiteral("hasAudio"), false},
            {QStringLiteral("resolutionLabel"), QStringLiteral("%1 · %2 cues").arg(ext.toUpper()).arg(cues)},
            {QStringLiteral("metadataJson"), QStringLiteral("{}")}
        };
    }

    if (m_ffprobePath.isEmpty()) {
        Logger::warn(QStringLiteral("media"), QStringLiteral("ffprobe unavailable; using basic metadata for %1").arg(norm));
        return parseFfprobeJson({}, norm);
    }

    QProcess proc;
    proc.start(m_ffprobePath, {
        QStringLiteral("-v"), QStringLiteral("error"),
        QStringLiteral("-print_format"), QStringLiteral("json"),
        QStringLiteral("-show_format"),
        QStringLiteral("-show_streams"),
        norm
    });
    if (!proc.waitForFinished(10000)) {
        proc.kill();
        Logger::warn(QStringLiteral("media"), QStringLiteral("ffprobe timeout for %1").arg(norm));
        return parseFfprobeJson({}, norm);
    }
    const QByteArray raw = proc.readAllStandardOutput();
    return parseFfprobeJson(raw, norm);
}

void MediaManager::beginJob(const QString& label) {
    ++m_pendingJobs;
    m_statusText = label;
    emit busyChanged();
    emit statusChanged();
}

void MediaManager::endJob(const QString& label) {
    m_pendingJobs = std::max(0, m_pendingJobs - 1);
    m_statusText = (m_pendingJobs == 0) ? (label.isEmpty() ? QStringLiteral("Ready") : label) : m_statusText;
    emit busyChanged();
    emit statusChanged();
}

int MediaManager::importFiles(const QStringList& filePaths, const QString& binOverride) {
    if (!m_project) return 0;
    int imported = 0;

    for (const QString& rawPath : filePaths) {
        QString path = QDir::fromNativeSeparators(rawPath.trimmed());
        QFileInfo fi(path);
        if (!fi.exists() || !isSupportedMediaFile(path)) {
            continue;
        }
        const QString norm = QDir::fromNativeSeparators(fi.absoluteFilePath());
        const qint64 fsize = fi.size();
        const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();

        // Duplicate detection by canonical path OR (fileSize + quick content hash)
        if (!m_project->findMediaByPath(norm).isEmpty()) {
            Logger::info(QStringLiteral("media"), QStringLiteral("Skipped duplicate path: %1").arg(norm));
            continue;
        }
        const QString qHash = contentQuickHash(norm, fsize);
        bool dupByContent = false;
        if (!qHash.isEmpty()) {
            for (const auto& existingVar : m_project->mediaItemsVariant()) {
                const QVariantMap em = existingVar.toMap();
                if (em.value(QStringLiteral("fileSize")).toLongLong() == fsize &&
                    !em.value(QStringLiteral("contentHash")).toString().isEmpty() &&
                    em.value(QStringLiteral("contentHash")).toString() == qHash) {
                    dupByContent = true;
                    break;
                }
            }
        }
        if (dupByContent) {
            Logger::info(QStringLiteral("media"), QStringLiteral("Skipped duplicate content: %1").arg(norm));
            continue;
        }

        const QString hashKey = mediaHashKey(norm, fsize, mtime);
        QVariantMap meta;
        QString cachedThumb;
        QString cachedProxy;
        QString cachedWavePath;
        QString cachedStripDir;

        if (m_db) {
            const QVariantMap cached = m_db->findMediaCache(norm, fsize, mtime);
            if (!cached.isEmpty() && cached.value(QStringLiteral("mediaType")).toString() != QStringLiteral("caption")) {
                const QByteArray rawMeta = cached.value(QStringLiteral("metadataJson")).toString().toUtf8();
                if (rawMeta.size() > 10) {
                    meta = parseFfprobeJson(rawMeta, norm);
                    const QString tp = cached.value(QStringLiteral("thumbnailPath")).toString();
                    if (!tp.isEmpty() && QFileInfo::exists(tp)) cachedThumb = tp;
                    const QString pp = cached.value(QStringLiteral("proxyPath")).toString();
                    if (!pp.isEmpty() && QFileInfo::exists(pp)) cachedProxy = pp;
                    const QString wp = cached.value(QStringLiteral("waveformPath")).toString();
                    if (!wp.isEmpty() && QFileInfo::exists(wp)) cachedWavePath = wp;
                    const QString sp = cached.value(QStringLiteral("filmstripPath")).toString();
                    if (!sp.isEmpty() && QDir(sp).exists()) cachedStripDir = sp;
                }
            }
        }
        if (meta.isEmpty()) {
            meta = probeFileSync(norm);
        }
        if (meta.isEmpty()) continue;

        const QString mediaId = QStringLiteral("med_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
        const QString mediaType = meta.value(QStringLiteral("mediaType")).toString();

        meta.insert(QStringLiteral("id"), mediaId);
        meta.insert(QStringLiteral("bin"), binOverride.isEmpty() ? binForMediaType(mediaType) : binOverride);
        meta.insert(QStringLiteral("hashKey"), hashKey);
        meta.insert(QStringLiteral("contentHash"), qHash);
        meta.insert(QStringLiteral("missing"), false);
        meta.insert(QStringLiteral("favorite"), false);
        meta.insert(QStringLiteral("useProxy"), false);
        meta.insert(QStringLiteral("thumbnailPath"), cachedThumb);
        meta.insert(QStringLiteral("proxyPath"), cachedProxy);
        meta.insert(QStringLiteral("filmstripPath"), cachedStripDir);
        meta.insert(QStringLiteral("waveformPath"), cachedWavePath);
        meta.insert(QStringLiteral("filmstripFrames"),
                    cachedStripDir.isEmpty() ? QStringList{} : loadExistingFilmstripFrames(cachedStripDir, hashKey, 12));
        meta.insert(QStringLiteral("waveformPeaks"),
                    cachedWavePath.isEmpty() ? QVariantList{} : loadWaveformJson(cachedWavePath));

        if (m_db) {
            m_db->upsertMediaCache(meta);
        }
        m_project->addMediaItem(meta);
        ++imported;
        emit mediaImported(mediaId);

        const double durSec = meta.value(QStringLiteral("durationSec")).toDouble();
        const bool hasAudio = meta.value(QStringLiteral("hasAudio")).toBool() || mediaType == QStringLiteral("audio");
        scheduleMediaAssets(mediaId, norm, mediaType, hashKey, durSec, hasAudio);
    }

    if (imported > 0) {
        Logger::info(QStringLiteral("media"), QStringLiteral("Imported %1 media item(s)").arg(imported));
    }
    return imported;
}

int MediaManager::importUrls(const QList<QUrl>& urls) {
    QStringList files;
    int total = 0;
    for (const QUrl& u : urls) {
        const QString local = u.toLocalFile();
        if (local.isEmpty()) continue;
        QFileInfo fi(local);
        if (fi.isDir()) total += importFolder(local, true);
        else files.append(local);
    }
    if (!files.isEmpty()) total += importFiles(files);
    return total;
}

int MediaManager::importFolder(const QString& folderPath, bool recursive) {
    QStringList paths;
    const QDirIterator::IteratorFlags flags = recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags;
    QDirIterator it(folderPath, QDir::Files, flags);
    while (it.hasNext()) {
        const QString fp = it.next();
        if (isSupportedMediaFile(fp)) {
            paths.append(fp);
        }
    }
    paths.sort();
    return importFiles(paths);
}

bool MediaManager::relinkMedia(const QString& mediaId, const QString& newFilePath) {
    if (!m_project) return false;
    QFileInfo fi(newFilePath);
    if (!fi.exists()) return false;
    const QVariantMap existing = m_project->findMediaItem(mediaId);
    if (existing.isEmpty()) return false;

    const QString norm = QDir::fromNativeSeparators(fi.absoluteFilePath());
    QVariantMap meta = probeFileSync(norm);
    const qint64 fsize = fi.size();
    const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();
    const QString hashKey = mediaHashKey(norm, fsize, mtime);

    meta.insert(QStringLiteral("missing"), false);
    meta.insert(QStringLiteral("hashKey"), hashKey);
    meta.insert(QStringLiteral("contentHash"), contentQuickHash(norm, fsize));
    meta.insert(QStringLiteral("thumbnailPath"), QString());
    meta.insert(QStringLiteral("filmstripFrames"), QStringList{});
    meta.insert(QStringLiteral("waveformPeaks"), QVariantList{});
    meta.insert(QStringLiteral("proxyPath"), QString());
    meta.insert(QStringLiteral("useProxy"), false);

    m_project->updateMediaItem(mediaId, meta);
    if (m_db) {
        m_db->upsertMediaCache(meta);
    }
    if (m_timeline) {
        for (auto& t : m_timeline->rawTracks()) {
            for (auto& c : t.clips) {
                if (c.mediaId == mediaId) {
                    c.sourcePath = norm;
                    c.thumbnailPath.clear();
                    c.filmstripFrames.clear();
                    c.waveformPeaks.clear();
                }
            }
        }
        emit m_timeline->timelineChanged();
    }
    const QString mediaType = meta.value(QStringLiteral("mediaType")).toString();
    const double durSec = meta.value(QStringLiteral("durationSec")).toDouble();
    const bool hasAudio = meta.value(QStringLiteral("hasAudio")).toBool() || mediaType == QStringLiteral("audio");
    scheduleMediaAssets(mediaId, norm, mediaType, hashKey, durSec, hasAudio);
    return true;
}

void MediaManager::removeMedia(const QString& mediaId) {
    if (!m_project) return;
    m_project->removeMediaItem(mediaId);
}

bool MediaManager::toggleFavorite(const QString& mediaId) {
    if (!m_project) return false;
    const QVariantMap item = m_project->findMediaItem(mediaId);
    if (item.isEmpty()) return false;
    const bool next = !item.value(QStringLiteral("favorite")).toBool();
    m_project->updateMediaItem(mediaId, {{QStringLiteral("favorite"), next}});
    return next;
}

bool MediaManager::toggleUseProxy(const QString& mediaId) {
    if (!m_project) return false;
    const QVariantMap item = m_project->findMediaItem(mediaId);
    if (item.isEmpty()) return false;
    const QString proxyPath = item.value(QStringLiteral("proxyPath")).toString();
    if (proxyPath.isEmpty() || !QFileInfo::exists(proxyPath)) {
        return false;
    }
    const bool next = !item.value(QStringLiteral("useProxy")).toBool();
    m_project->updateMediaItem(mediaId, {{QStringLiteral("useProxy"), next}});
    return next;
}

QString MediaManager::activePlaybackPath(const QString& mediaId) const {
    if (!m_project) return {};
    const QVariantMap item = m_project->findMediaItem(mediaId);
    if (item.isEmpty()) return {};
    if (item.value(QStringLiteral("useProxy")).toBool()) {
        const QString proxyPath = item.value(QStringLiteral("proxyPath")).toString();
        if (!proxyPath.isEmpty() && QFileInfo::exists(proxyPath)) return proxyPath;
    }
    return item.value(QStringLiteral("filePath")).toString();
}

void MediaManager::checkMissingMedia() {
    if (!m_project) return;
    const QVariantList items = m_project->mediaItemsVariant();
    for (const auto& v : items) {
        const QVariantMap m = v.toMap();
        const QString fp = m.value(QStringLiteral("filePath")).toString();
        const bool missing = !QFileInfo::exists(fp);
        if (m.value(QStringLiteral("missing")).toBool() != missing) {
            m_project->updateMediaItem(m.value(QStringLiteral("id")).toString(),
                                       {{QStringLiteral("missing"), missing}});
        }
    }
}

void MediaManager::scheduleMediaAssets(const QString& mediaId, const QString& filePath,
                                       const QString& mediaType, const QString& hashKey,
                                       double durationSec, bool hasAudio) {
    if (m_ffmpegPath.isEmpty() || mediaType == QStringLiteral("caption")) {
        return;
    }
    const QString cacheDir = cacheBaseDir();
    const QString ffmpeg = m_ffmpegPath;
    QPointer<MediaManager> self(this);

    if (mediaType == QStringLiteral("video") || mediaType == QStringLiteral("image")) {
        const QString thumbOut = cacheDir + QStringLiteral("/thumbnails/%1.jpg").arg(hashKey);
        const QString stripDir = cacheDir + QStringLiteral("/filmstrips/%1").arg(hashKey);
        beginJob(QStringLiteral("Generating thumbnails..."));
        (void)QtConcurrent::run([self, ffmpeg, mediaId, filePath, mediaType, durationSec, thumbOut, stripDir, hashKey]() {
            const QString thumb = generateThumbnailSync(ffmpeg, filePath, mediaType, durationSec, thumbOut);
            QStringList frames;
            if (mediaType == QStringLiteral("video")) {
                frames = generateFilmstripSync(ffmpeg, filePath, durationSec, stripDir, hashKey, 10);
            } else if (!thumb.isEmpty()) {
                frames.append(thumb);
            }
            if (!self || self->m_shuttingDown.loadAcquire()) return;
            QMetaObject::invokeMethod(self.data(), [self, mediaId, filePath, thumb, stripDir, frames]() {
                if (!self || self->m_shuttingDown.loadAcquire()) return;
                if (self->m_project && (!thumb.isEmpty() || !frames.isEmpty())) {
                    self->m_project->updateMediaItem(mediaId, {
                        {QStringLiteral("thumbnailPath"), thumb},
                        {QStringLiteral("filmstripPath"), stripDir},
                        {QStringLiteral("filmstripFrames"), frames}
                    });
                    self->applyAssetsToTimelineClips(mediaId, thumb, frames, {});
                }
                if (self->m_db) {
                    if (!thumb.isEmpty()) {
                        self->m_db->updateMediaCacheAsset(filePath, QStringLiteral("thumbnail_path"), thumb);
                    }
                    if (!frames.isEmpty()) {
                        self->m_db->updateMediaCacheAsset(filePath, QStringLiteral("filmstrip_path"), stripDir);
                    }
                }
                emit self->assetReady(mediaId, QStringLiteral("thumbnail"));
                self->endJob();
            }, Qt::QueuedConnection);
        });
    }

    if (hasAudio) {
        const QString waveOut = cacheDir + QStringLiteral("/waveforms/%1.json").arg(hashKey);
        beginJob(QStringLiteral("Generating waveform..."));
        (void)QtConcurrent::run([self, ffmpeg, mediaId, filePath, waveOut]() {
            const QVariantList peaks = computeWaveformSync(ffmpeg, filePath, waveOut, 160);
            if (!self || self->m_shuttingDown.loadAcquire()) return;
            QMetaObject::invokeMethod(self.data(), [self, mediaId, filePath, waveOut, peaks]() {
                if (!self || self->m_shuttingDown.loadAcquire()) return;
                if (self->m_project && !peaks.isEmpty()) {
                    self->m_project->updateMediaItem(mediaId, {
                        {QStringLiteral("waveformPeaks"), peaks},
                        {QStringLiteral("waveformPath"), waveOut}
                    });
                    self->applyAssetsToTimelineClips(mediaId, QString(), {}, peaks);
                }
                if (self->m_db && !peaks.isEmpty()) {
                    self->m_db->updateMediaCacheAsset(filePath, QStringLiteral("waveform_path"), waveOut);
                }
                emit self->assetReady(mediaId, QStringLiteral("waveform"));
                self->endJob();
            }, Qt::QueuedConnection);
        });
    }
}

QString MediaManager::generateThumbnailSync(const QString& ffmpegPath, const QString& filePath,
                                            const QString& mediaType, double durationSec,
                                            const QString& outJpgPath) {
    if (QFileInfo::exists(outJpgPath) && QFileInfo(outJpgPath).size() > 0) {
        return outJpgPath;
    }
    QStringList args = {QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error")};
    if (mediaType == QStringLiteral("video")) {
        const double seek = std::min(15.0, std::max(0.5, durationSec * 0.22));
        args << QStringLiteral("-ss") << QString::number(seek, 'f', 2);
    }
    args << QStringLiteral("-i") << filePath
         << QStringLiteral("-frames:v") << QStringLiteral("1")
         << QStringLiteral("-vf") << QStringLiteral("scale=320:-2")
         << QStringLiteral("-q:v") << QStringLiteral("4")
         << outJpgPath;

    QProcess proc;
    proc.start(ffmpegPath, args);
    if (!proc.waitForFinished(15000) || proc.exitCode() != 0 || !QFileInfo::exists(outJpgPath)) {
        proc.kill();
        return {};
    }
    return outJpgPath;
}

QStringList MediaManager::generateFilmstripSync(const QString& ffmpegPath, const QString& filePath,
                                                double durationSec, const QString& outDir,
                                                const QString& hashKey, int frameCount) {
    QDir().mkpath(outDir);
    const int n = std::max(1, frameCount);
    QStringList cached = loadExistingFilmstripFrames(outDir, hashKey, n + 2);
    if (cached.size() >= std::min(n, 2)) {
        return cached;
    }

    QStringList result;
    const double safeDur = std::max(0.5, durationSec);
    // Fast input-seeking per frame avoids decoding 16,000+ frames on long 1080p60/AV1 clips
    for (int i = 0; i < n; ++i) {
        const double frac = (n == 1) ? 0.20 : (0.04 + 0.90 * (static_cast<double>(i) / static_cast<double>(n - 1)));
        const double t = safeDur * frac;
        const QString outFrame = outDir + QStringLiteral("/%1_f%2.jpg").arg(hashKey).arg(i + 1, 2, 10, QLatin1Char('0'));
        QProcess proc;
        proc.start(ffmpegPath, {
            QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
            QStringLiteral("-ss"), QString::number(t, 'f', 3),
            QStringLiteral("-i"), filePath,
            QStringLiteral("-frames:v"), QStringLiteral("1"),
            QStringLiteral("-vf"), QStringLiteral("scale=160:-2"),
            QStringLiteral("-q:v"), QStringLiteral("6"),
            outFrame
        });
        if (!proc.waitForFinished(10000)) {
            proc.kill();
            continue;
        }
        if (proc.exitCode() == 0 && QFileInfo::exists(outFrame) && QFileInfo(outFrame).size() > 0) {
            result.append(outFrame);
        }
    }
    return result;
}

QVariantList MediaManager::computeWaveformSync(const QString& ffmpegPath, const QString& filePath,
                                               const QString& outJsonPath, int bucketCount) {
    if (QFileInfo::exists(outJsonPath) && QFileInfo(outJsonPath).size() > 2) {
        const QVariantList cached = loadWaveformJson(outJsonPath);
        if (!cached.isEmpty()) return cached;
    }

    QProcess proc;
    proc.start(ffmpegPath, {
        QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-i"), filePath,
        QStringLiteral("-vn"),
        QStringLiteral("-ac"), QStringLiteral("1"),
        QStringLiteral("-ar"), QStringLiteral("4000"),
        QStringLiteral("-f"), QStringLiteral("s16le"),
        QStringLiteral("pipe:1")
    });
    if (!proc.waitForFinished(25000)) {
        proc.kill();
        return {};
    }
    const QByteArray pcm = proc.readAllStandardOutput();
    const int totalSamples = static_cast<int>(pcm.size() / 2);
    if (totalSamples <= 0) return {};

    const auto* samples = reinterpret_cast<const int16_t*>(pcm.constData());
    const int buckets = std::clamp(bucketCount, 16, 400);
    const int perBucket = std::max(1, totalSamples / buckets);

    QVariantList peaks;
    peaks.reserve(buckets);
    double maxVal = 0.001;
    std::vector<double> raw;
    raw.reserve(static_cast<size_t>(buckets));

    for (int b = 0; b < buckets; ++b) {
        const int start = b * perBucket;
        const int end = std::min(totalSamples, start + perBucket);
        double peak = 0.0;
        for (int i = start; i < end; ++i) {
            const double v = std::abs(static_cast<double>(samples[i])) / 32768.0;
            if (v > peak) peak = v;
        }
        raw.push_back(peak);
        if (peak > maxVal) maxVal = peak;
    }
    for (double v : raw) {
        peaks.append(std::clamp(v / maxVal, 0.05, 1.0));
    }
    saveWaveformJson(outJsonPath, peaks);
    return peaks;
}

void MediaManager::applyAssetsToTimelineClips(const QString& mediaId, const QString& thumbnailPath,
                                              const QStringList& filmstripFrames, const QVariantList& waveformPeaks) {
    if (!m_timeline) return;
    bool changed = false;
    for (auto& t : m_timeline->rawTracks()) {
        for (auto& c : t.clips) {
            if (c.mediaId != mediaId) continue;
            if (!thumbnailPath.isEmpty()) {
                c.thumbnailPath = thumbnailPath;
                changed = true;
            }
            if (!filmstripFrames.isEmpty()) {
                c.filmstripFrames = filmstripFrames;
                changed = true;
            }
            if (!waveformPeaks.isEmpty()) {
                c.waveformPeaks = waveformPeaks;
                changed = true;
            }
        }
    }
    if (changed) {
        emit m_timeline->timelineChanged();
    }
}

void MediaManager::addMediaToTimeline(const QString& mediaId, qlonglong startTicks, const QString& targetTrackId) {
    if (!m_project || !m_timeline) return;
    const QVariantMap item = m_project->findMediaItem(mediaId);
    if (item.isEmpty()) return;
    const QString mediaType = item.value(QStringLiteral("mediaType")).toString();
    const QString clipKind = (mediaType == QStringLiteral("caption")) ? QStringLiteral("subtitle") : mediaType;
    const qlonglong pos = (startTicks >= 0) ? startTicks : m_timeline->playheadTicks();
    const qlonglong dur = std::max<qlonglong>(60000LL, item.value(QStringLiteral("durationTicks"), 240000LL).toLongLong());
    const QString trackId = m_timeline->findOrCreateCompatibleTrack(clipKind, pos, dur, targetTrackId);
    if (trackId.isEmpty()) return;

    m_timeline->addClip(trackId, {
        {QStringLiteral("mediaId"), mediaId},
        {QStringLiteral("name"), item.value(QStringLiteral("name"))},
        {QStringLiteral("kind"), clipKind},
        {QStringLiteral("sourcePath"), item.value(QStringLiteral("filePath"))},
        {QStringLiteral("thumbnailPath"), item.value(QStringLiteral("thumbnailPath"))},
        {QStringLiteral("filmstripFrames"), item.value(QStringLiteral("filmstripFrames"))},
        {QStringLiteral("waveformPeaks"), item.value(QStringLiteral("waveformPeaks"))},
        {QStringLiteral("startTicks"), pos},
        {QStringLiteral("durationTicks"), dur}
    });
}

void MediaManager::generateProxyForMedia(const QString& mediaId) {
    if (!m_project || m_ffmpegPath.isEmpty()) return;
    const QVariantMap item = m_project->findMediaItem(mediaId);
    if (item.isEmpty() || item.value(QStringLiteral("mediaType")).toString() != QStringLiteral("video")) return;
    const QString src = item.value(QStringLiteral("filePath")).toString();
    const QString hashKey = item.value(QStringLiteral("hashKey")).toString();
    const QString outPath = cacheBaseDir() + QStringLiteral("/proxies/%1_proxy.mp4").arg(hashKey);
    const QString ffmpeg = m_ffmpegPath;
    QPointer<MediaManager> self(this);

    beginJob(QStringLiteral("Generating proxy media..."));
    (void)QtConcurrent::run([self, mediaId, src, outPath, ffmpeg]() {
        QProcess proc;
        proc.start(ffmpeg, {
            QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
            QStringLiteral("-i"), src,
            QStringLiteral("-vf"), QStringLiteral("scale=-2:540"),
            QStringLiteral("-c:v"), QStringLiteral("libx264"),
            QStringLiteral("-preset"), QStringLiteral("ultrafast"),
            QStringLiteral("-crf"), QStringLiteral("26"),
            QStringLiteral("-c:a"), QStringLiteral("aac"),
            QStringLiteral("-b:a"), QStringLiteral("128k"),
            outPath
        });
        const bool ok = proc.waitForFinished(180000) && proc.exitCode() == 0 && QFileInfo::exists(outPath);
        if (!self || self->m_shuttingDown.loadAcquire()) return;
        QMetaObject::invokeMethod(self.data(), [self, mediaId, src, outPath, ok]() {
            if (!self || self->m_shuttingDown.loadAcquire()) return;
            if (ok && self->m_project) {
                self->m_project->updateMediaItem(mediaId, {{QStringLiteral("proxyPath"), outPath}});
                if (self->m_db) self->m_db->updateMediaCacheAsset(src, QStringLiteral("proxy_path"), outPath);
                emit self->assetReady(mediaId, QStringLiteral("proxy"));
                Logger::info(QStringLiteral("media"), QStringLiteral("Proxy created: %1").arg(outPath));
            }
            self->endJob(ok ? QStringLiteral("Proxy ready") : QStringLiteral("Proxy failed"));
        }, Qt::QueuedConnection);
    });
}

bool MediaManager::extractAudioFromSelectedClip() {
    if (!m_timeline || !m_project || m_ffmpegPath.isEmpty()) return false;
    const QVariantMap sel = m_timeline->selectedClipVariant();
    if (sel.isEmpty() || sel.value(QStringLiteral("kind")).toString() != QStringLiteral("video")) {
        return false;
    }
    const QString srcPath = sel.value(QStringLiteral("sourcePath")).toString();
    if (srcPath.isEmpty() || !QFileInfo::exists(srcPath)) return false;

    const double startInSec = static_cast<double>(sel.value(QStringLiteral("sourceInTicks")).toLongLong()) / RationalTime::kTicksPerSecond;
    const double durSec = static_cast<double>(sel.value(QStringLiteral("durationTicks")).toLongLong()) / RationalTime::kTicksPerSecond;
    const QString baseName = QFileInfo(srcPath).completeBaseName() + QStringLiteral("_audio_%1.wav")
                                                                        .arg(QUuid::createUuid().toString(QUuid::Id128).left(6));
    const QString outPath = cacheBaseDir() + QStringLiteral("/extracted/") + baseName;

    QProcess proc;
    proc.start(m_ffmpegPath, {
        QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-ss"), QString::number(startInSec, 'f', 3),
        QStringLiteral("-t"), QString::number(durSec, 'f', 3),
        QStringLiteral("-i"), srcPath,
        QStringLiteral("-vn"),
        QStringLiteral("-acodec"), QStringLiteral("pcm_s16le"),
        QStringLiteral("-ar"), QStringLiteral("48000"),
        QStringLiteral("-ac"), QStringLiteral("2"),
        outPath
    });
    if (!proc.waitForFinished(30000) || proc.exitCode() != 0 || !QFileInfo::exists(outPath)) {
        Logger::error(QStringLiteral("media"), QStringLiteral("Extract audio failed: %1").arg(QString::fromUtf8(proc.readAllStandardError())));
        return false;
    }

    importFiles({outPath}, QStringLiteral("Audio"));
    const QVariantMap mediaItem = m_project->findMediaByPath(outPath);
    const QString videoClipId = sel.value(QStringLiteral("id")).toString();
    const QString audioTrackId = m_timeline->firstTrackIdByKind(QStringLiteral("audio"));
    const QString newClipId = m_timeline->addClip(audioTrackId, {
        {QStringLiteral("mediaId"), mediaItem.value(QStringLiteral("id"))},
        {QStringLiteral("name"), QFileInfo(outPath).fileName()},
        {QStringLiteral("kind"), QStringLiteral("audio")},
        {QStringLiteral("sourcePath"), outPath},
        {QStringLiteral("startTicks"), sel.value(QStringLiteral("startTicks"))},
        {QStringLiteral("durationTicks"), sel.value(QStringLiteral("durationTicks"))}
    });
    if (!videoClipId.isEmpty() && !newClipId.isEmpty()) {
        m_timeline->linkClips(videoClipId, newClipId);
    }
    emit audioExtracted(outPath, newClipId);
    Logger::info(QStringLiteral("media"), QStringLiteral("Extracted audio to timeline: %1").arg(outPath));
    return !newClipId.isEmpty();
}

void MediaManager::waitForIdle(int timeoutMs) {
    QElapsedTimer timer;
    timer.start();
    while (m_pendingJobs > 0 && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        QThread::msleep(20);
    }
}

} // namespace orstudio
