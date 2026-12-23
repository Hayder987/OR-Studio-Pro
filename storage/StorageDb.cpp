#include "storage/StorageDb.h"
#include "core/Logger.h"

#include <QDateTime>
#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

namespace orstudio {

StorageDb::StorageDb(QObject* parent)
    : QObject(parent)
    , m_connectionName(QStringLiteral("orstudio_%1").arg(QUuid::createUuid().toString(QUuid::Id128))) {}

StorageDb::~StorageDb() {
    close();
}

bool StorageDb::open(const QString& customDbPath) {
    close();
    if (!customDbPath.isEmpty()) {
        m_dbPath = customDbPath;
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                             + QStringLiteral("/ORStudioPro/cache");
        QDir().mkpath(base);
        m_dbPath = base + QStringLiteral("/orstudio.db");
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_dbPath);
    if (!db.open()) {
        Logger::error(QStringLiteral("storage"),
                      QStringLiteral("Failed to open SQLite DB %1: %2").arg(m_dbPath, db.lastError().text()));
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    m_open = initSchema();
    if (!m_open) {
        close();
        return false;
    }
    Logger::info(QStringLiteral("storage"), QStringLiteral("SQLite cache opened: %1").arg(m_dbPath));
    return true;
}

void StorageDb::close() {
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    m_open = false;
}

bool StorageDb::initSchema() {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);

    const QStringList ddl = {
        QStringLiteral("PRAGMA journal_mode=WAL;"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS media_cache ("
            "  file_path TEXT PRIMARY KEY,"
            "  file_size INTEGER NOT NULL DEFAULT 0,"
            "  mtime_ms INTEGER NOT NULL DEFAULT 0,"
            "  media_type TEXT NOT NULL DEFAULT '',"
            "  duration_ticks INTEGER NOT NULL DEFAULT 0,"
            "  width INTEGER NOT NULL DEFAULT 0,"
            "  height INTEGER NOT NULL DEFAULT 0,"
            "  fps_num INTEGER NOT NULL DEFAULT 0,"
            "  fps_den INTEGER NOT NULL DEFAULT 1,"
            "  video_codec TEXT NOT NULL DEFAULT '',"
            "  audio_codec TEXT NOT NULL DEFAULT '',"
            "  sample_rate INTEGER NOT NULL DEFAULT 0,"
            "  channels INTEGER NOT NULL DEFAULT 0,"
            "  thumbnail_path TEXT NOT NULL DEFAULT '',"
            "  filmstrip_path TEXT NOT NULL DEFAULT '',"
            "  waveform_path TEXT NOT NULL DEFAULT '',"
            "  proxy_path TEXT NOT NULL DEFAULT '',"
            "  metadata_json TEXT NOT NULL DEFAULT '{}',"
            "  updated_at INTEGER NOT NULL DEFAULT 0"
            ");"
        ),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS recovery_entries ("
            "  project_id TEXT PRIMARY KEY,"
            "  project_name TEXT NOT NULL DEFAULT '',"
            "  project_path TEXT NOT NULL DEFAULT '',"
            "  autosave_path TEXT NOT NULL DEFAULT '',"
            "  timestamp_ms INTEGER NOT NULL DEFAULT 0"
            ");"
        )
    };

    for (const QString& sql : ddl) {
        if (!q.exec(sql)) {
            Logger::error(QStringLiteral("storage"),
                          QStringLiteral("Schema init failed: %1").arg(q.lastError().text()));
            return false;
        }
    }
    return true;
}

bool StorageDb::upsertMediaCache(const QVariantMap& entry) {
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO media_cache ("
        "  file_path, file_size, mtime_ms, media_type, duration_ticks, width, height,"
        "  fps_num, fps_den, video_codec, audio_codec, sample_rate, channels,"
        "  thumbnail_path, filmstrip_path, waveform_path, proxy_path, metadata_json, updated_at"
        ") VALUES ("
        "  :file_path, :file_size, :mtime_ms, :media_type, :duration_ticks, :width, :height,"
        "  :fps_num, :fps_den, :video_codec, :audio_codec, :sample_rate, :channels,"
        "  :thumbnail_path, :filmstrip_path, :waveform_path, :proxy_path, :metadata_json, :updated_at"
        ") ON CONFLICT(file_path) DO UPDATE SET "
        "  file_size=excluded.file_size, mtime_ms=excluded.mtime_ms, media_type=excluded.media_type,"
        "  duration_ticks=excluded.duration_ticks, width=excluded.width, height=excluded.height,"
        "  fps_num=excluded.fps_num, fps_den=excluded.fps_den, video_codec=excluded.video_codec,"
        "  audio_codec=excluded.audio_codec, sample_rate=excluded.sample_rate, channels=excluded.channels,"
        "  thumbnail_path=excluded.thumbnail_path, filmstrip_path=excluded.filmstrip_path,"
        "  waveform_path=excluded.waveform_path, proxy_path=excluded.proxy_path,"
        "  metadata_json=excluded.metadata_json, updated_at=excluded.updated_at;"
    ));
    auto nnStr = [&entry](const char* key) {
        const QString s = entry.value(QLatin1String(key)).toString();
        return s.isNull() ? QStringLiteral("") : s;
    };
    q.bindValue(QStringLiteral(":file_path"), nnStr("filePath"));
    q.bindValue(QStringLiteral(":file_size"), entry.value(QStringLiteral("fileSize")).toLongLong());
    q.bindValue(QStringLiteral(":mtime_ms"), entry.value(QStringLiteral("mtimeMs")).toLongLong());
    q.bindValue(QStringLiteral(":media_type"), nnStr("mediaType"));
    q.bindValue(QStringLiteral(":duration_ticks"), entry.value(QStringLiteral("durationTicks")).toLongLong());
    q.bindValue(QStringLiteral(":width"), entry.value(QStringLiteral("width")).toInt());
    q.bindValue(QStringLiteral(":height"), entry.value(QStringLiteral("height")).toInt());
    q.bindValue(QStringLiteral(":fps_num"), entry.value(QStringLiteral("fpsNum")).toInt());
    q.bindValue(QStringLiteral(":fps_den"), std::max(1, entry.value(QStringLiteral("fpsDen"), 1).toInt()));
    q.bindValue(QStringLiteral(":video_codec"), nnStr("videoCodec"));
    q.bindValue(QStringLiteral(":audio_codec"), nnStr("audioCodec"));
    q.bindValue(QStringLiteral(":sample_rate"), entry.value(QStringLiteral("sampleRate")).toInt());
    q.bindValue(QStringLiteral(":channels"), entry.value(QStringLiteral("channels")).toInt());
    q.bindValue(QStringLiteral(":thumbnail_path"), nnStr("thumbnailPath"));
    q.bindValue(QStringLiteral(":filmstrip_path"), nnStr("filmstripPath"));
    q.bindValue(QStringLiteral(":waveform_path"), nnStr("waveformPath"));
    q.bindValue(QStringLiteral(":proxy_path"), nnStr("proxyPath"));
    const QString meta = entry.value(QStringLiteral("metadataJson"), QStringLiteral("{}")).toString();
    q.bindValue(QStringLiteral(":metadata_json"), meta.isNull() ? QStringLiteral("{}") : meta);
    q.bindValue(QStringLiteral(":updated_at"), QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) {
        Logger::warn(QStringLiteral("storage"), QStringLiteral("upsertMediaCache failed: %1").arg(q.lastError().text()));
        return false;
    }
    return true;
}

QVariantMap StorageDb::findMediaCache(const QString& filePath, qint64 fileSize, qint64 mtimeMs) const {
    if (!m_open) return {};
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT file_path, file_size, mtime_ms, media_type, duration_ticks, width, height,"
        "  fps_num, fps_den, video_codec, audio_codec, sample_rate, channels,"
        "  thumbnail_path, filmstrip_path, waveform_path, proxy_path, metadata_json "
        "FROM media_cache WHERE file_path = :p AND file_size = :s AND mtime_ms = :m LIMIT 1;"
    ));
    q.bindValue(QStringLiteral(":p"), filePath);
    q.bindValue(QStringLiteral(":s"), fileSize);
    q.bindValue(QStringLiteral(":m"), mtimeMs);
    if (!q.exec() || !q.next()) {
        return {};
    }
    QVariantMap out;
    out.insert(QStringLiteral("filePath"), q.value(0).toString());
    out.insert(QStringLiteral("fileSize"), q.value(1).toLongLong());
    out.insert(QStringLiteral("mtimeMs"), q.value(2).toLongLong());
    out.insert(QStringLiteral("mediaType"), q.value(3).toString());
    out.insert(QStringLiteral("durationTicks"), q.value(4).toLongLong());
    out.insert(QStringLiteral("width"), q.value(5).toInt());
    out.insert(QStringLiteral("height"), q.value(6).toInt());
    out.insert(QStringLiteral("fpsNum"), q.value(7).toInt());
    out.insert(QStringLiteral("fpsDen"), q.value(8).toInt());
    out.insert(QStringLiteral("videoCodec"), q.value(9).toString());
    out.insert(QStringLiteral("audioCodec"), q.value(10).toString());
    out.insert(QStringLiteral("sampleRate"), q.value(11).toInt());
    out.insert(QStringLiteral("channels"), q.value(12).toInt());
    out.insert(QStringLiteral("thumbnailPath"), q.value(13).toString());
    out.insert(QStringLiteral("filmstripPath"), q.value(14).toString());
    out.insert(QStringLiteral("waveformPath"), q.value(15).toString());
    out.insert(QStringLiteral("proxyPath"), q.value(16).toString());
    out.insert(QStringLiteral("metadataJson"), q.value(17).toString());
    return out;
}

bool StorageDb::updateMediaCacheAsset(const QString& filePath, const QString& columnName, const QString& value) {
    if (!m_open) return false;
    static const QStringList allowed = {
        QStringLiteral("thumbnail_path"),
        QStringLiteral("filmstrip_path"),
        QStringLiteral("waveform_path"),
        QStringLiteral("proxy_path")
    };
    if (!allowed.contains(columnName)) {
        return false;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE media_cache SET %1 = :v, updated_at = :t WHERE file_path = :p;").arg(columnName));
    q.bindValue(QStringLiteral(":v"), value);
    q.bindValue(QStringLiteral(":t"), QDateTime::currentMSecsSinceEpoch());
    q.bindValue(QStringLiteral(":p"), filePath);
    return q.exec();
}

bool StorageDb::recordRecoveryEntry(const QString& projectId, const QString& projectName,
                                    const QString& projectPath, const QString& autosavePath) {
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO recovery_entries (project_id, project_name, project_path, autosave_path, timestamp_ms) "
        "VALUES (:id, :name, :pp, :ap, :ts) "
        "ON CONFLICT(project_id) DO UPDATE SET "
        "  project_name=excluded.project_name, project_path=excluded.project_path,"
        "  autosave_path=excluded.autosave_path, timestamp_ms=excluded.timestamp_ms;"
    ));
    q.bindValue(QStringLiteral(":id"), projectId);
    q.bindValue(QStringLiteral(":name"), projectName);
    q.bindValue(QStringLiteral(":pp"), projectPath);
    q.bindValue(QStringLiteral(":ap"), autosavePath);
    q.bindValue(QStringLiteral(":ts"), QDateTime::currentMSecsSinceEpoch());
    return q.exec();
}

bool StorageDb::removeRecoveryEntry(const QString& projectId) {
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM recovery_entries WHERE project_id = :id;"));
    q.bindValue(QStringLiteral(":id"), projectId);
    return q.exec();
}

QVariantList StorageDb::listRecoveryEntries() const {
    QVariantList out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral(
            "SELECT project_id, project_name, project_path, autosave_path, timestamp_ms "
            "FROM recovery_entries ORDER BY timestamp_ms DESC;"))) {
        return out;
    }
    while (q.next()) {
        QVariantMap m;
        m.insert(QStringLiteral("projectId"), q.value(0).toString());
        m.insert(QStringLiteral("projectName"), q.value(1).toString());
        m.insert(QStringLiteral("projectPath"), q.value(2).toString());
        m.insert(QStringLiteral("autosavePath"), q.value(3).toString());
        m.insert(QStringLiteral("timestampMs"), q.value(4).toLongLong());
        out.append(m);
    }
    return out;
}

} // namespace orstudio
