#include "project/ProjectModel.h"
#include "core/AppInfo.h"
#include "core/Logger.h"
#include "core/RationalTime.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <cmath>

namespace orstudio {

ProjectModel::ProjectModel(CommandStack* commandStack, TimelineModel* timeline,
                           StorageDb* storageDb, QObject* parent)
    : QObject(parent)
    , m_stack(commandStack)
    , m_timeline(timeline)
    , m_db(storageDb) {
    loadRecentList();
    m_autosaveTimer.setInterval(60 * 1000);
    connect(&m_autosaveTimer, &QTimer::timeout, this, [this]() {
        if (m_hasProject && m_stack && m_stack->isDirty()) {
            saveAutosave();
        }
    });
    m_autosaveTimer.start();
}

void ProjectModel::setAutosaveIntervalSec(int seconds) {
    m_autosaveTimer.setInterval(std::max(15, seconds) * 1000);
}

QString ProjectModel::normalizeLocalPath(const QString& input) {
    QString trimmed = input.trimmed();
    if (trimmed.isEmpty()) return {};
    if (trimmed.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
        const QUrl url(trimmed);
        if (url.isLocalFile()) {
            return QDir::fromNativeSeparators(QDir::cleanPath(url.toLocalFile()));
        }
        trimmed = url.path();
    }
    return QDir::fromNativeSeparators(QDir::cleanPath(trimmed));
}

QString ProjectModel::defaultProjectsDir() const {
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString dir = docs + QStringLiteral("/OR Studio Pro Projects");
    QDir().mkpath(dir);
    return QDir::fromNativeSeparators(dir);
}

QString ProjectModel::recentStorePath() const {
    const QString overrideDir = qEnvironmentVariable("ORSTUDIO_TEST_DATA_DIR");
    const QString base = overrideDir.isEmpty()
                             ? (QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/ORStudioPro"))
                             : overrideDir;
    QDir().mkpath(base);
    return base + QStringLiteral("/recent_projects.json");
}

QString ProjectModel::autosavePathForProject() const {
    const QString overrideDir = qEnvironmentVariable("ORSTUDIO_TEST_DATA_DIR");
    const QString base = overrideDir.isEmpty()
                             ? (QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/ORStudioPro/autosave"))
                             : (overrideDir + QStringLiteral("/autosave"));
    QDir().mkpath(base);
    return base + QStringLiteral("/%1.orsp").arg(m_projectId);
}

void ProjectModel::setError(const QString& msg) {
    m_lastError = msg;
    if (!msg.isEmpty()) {
        Logger::error(QStringLiteral("project"), msg);
    }
    emit errorChanged();
}

void ProjectModel::setProjectName(const QString& name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed == m_projectName) return;
    m_projectName = trimmed;
    emit projectChanged();
}

void ProjectModel::setAspectRatio(const QString& aspect) {
    if (aspect == m_aspectRatio) return;
    m_aspectRatio = aspect;
    if (aspect == QStringLiteral("9:16") && m_width > m_height) {
        std::swap(m_width, m_height);
    } else if (aspect == QStringLiteral("16:9") && m_height > m_width) {
        std::swap(m_width, m_height);
    }
    emit projectChanged();
}

bool ProjectModel::createProject(const QVariantMap& options) {
    setError(QString());
    const QString name = options.value(QStringLiteral("name"), QStringLiteral("Untitled Project")).toString().trimmed();
    const QString rawLocation = normalizeLocalPath(options.value(QStringLiteral("location")).toString());
    const QString rawFilePath = normalizeLocalPath(options.value(QStringLiteral("filePath")).toString());
    const bool allowOverwrite = options.value(QStringLiteral("overwriteExisting"), false).toBool();
    const int width = std::max(320, options.value(QStringLiteral("width"), 1920).toInt());
    const int height = std::max(240, options.value(QStringLiteral("height"), 1080).toInt());
    const int fpsNum = std::max(1, options.value(QStringLiteral("fpsNum"), 30).toInt());
    const int fpsDen = std::max(1, options.value(QStringLiteral("fpsDen"), 1).toInt());
    const QString colorSpace = options.value(QStringLiteral("colorSpace"), QStringLiteral("Rec.709")).toString();
    const int sampleRate = options.value(QStringLiteral("sampleRate"), 48000).toInt();

    m_projectId = QUuid::createUuid().toString(QUuid::Id128).left(12);
    m_projectName = name.isEmpty() ? QStringLiteral("Untitled Project") : name;
    m_createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    m_width = width;
    m_height = height;
    m_fpsNum = fpsNum;
    m_fpsDen = fpsDen;
    m_aspectRatio = (height > width) ? QStringLiteral("9:16") : QStringLiteral("16:9");
    m_colorSpace = colorSpace;
    m_sampleRate = sampleRate;
    m_mediaItems.clear();
    m_bins = {QStringLiteral("Imported"), QStringLiteral("Footage"), QStringLiteral("Audio"),
              QStringLiteral("Graphics"), QStringLiteral("Captions")};

    if (m_timeline) {
        m_timeline->resetToDefaultLayout();
        m_timeline->setFpsNum(m_fpsNum);
        m_timeline->setFpsDen(m_fpsDen);
    }
    if (m_stack) {
        m_stack->clear();
        m_stack->markClean();
    }

    m_hasProject = true;
    m_projectPath.clear();
    QString targetPath;
    if (!rawFilePath.isEmpty()) {
        targetPath = rawFilePath;
        if (!targetPath.endsWith(QStringLiteral(".%1").arg(QLatin1String(AppInfo::kProjectExtension)), Qt::CaseInsensitive)) {
            targetPath += QStringLiteral(".%1").arg(QLatin1String(AppInfo::kProjectExtension));
        }
    } else if (!rawLocation.isEmpty()) {
        QDir().mkpath(rawLocation);
        QString safeName = m_projectName;
        for (const QChar ch : QStringLiteral("<>:\"/\\|?*")) safeName.replace(ch, QLatin1Char('_'));
        targetPath = QDir(rawLocation).filePath(QStringLiteral("%1.%2").arg(safeName, QLatin1String(AppInfo::kProjectExtension)));
    }
    if (!targetPath.isEmpty()) {
        const QFileInfo targetInfo(targetPath);
        QDir().mkpath(targetInfo.absolutePath());
        if (targetInfo.exists() && !allowOverwrite) {
            m_hasProject = false;
            setError(QStringLiteral("A project already exists at '%1'. Choose a different name or folder.").arg(targetPath));
            return false;
        }
        m_projectPath = targetPath;
        if (!saveProject()) {
            m_hasProject = false;
            return false;
        }
    } else {
        m_lastSavedText = QStringLiteral("unsaved");
        emit savedChanged();
    }

    emit projectChanged();
    emit mediaChanged();
    Logger::info(QStringLiteral("project"), QStringLiteral("Created project '%1' (%2x%3 @ %4/%5 fps)")
                                                .arg(m_projectName).arg(m_width).arg(m_height).arg(m_fpsNum).arg(m_fpsDen));
    return true;
}

QJsonObject ProjectModel::serializeProjectJson() const {
    QJsonObject root;
    root.insert(QStringLiteral("app"), QLatin1String(AppInfo::kName));
    root.insert(QStringLiteral("packageId"), QLatin1String(AppInfo::kPackageId));
    root.insert(QStringLiteral("schemaVersion"), AppInfo::kProjectSchemaVersion);
    root.insert(QStringLiteral("id"), m_projectId);
    root.insert(QStringLiteral("name"), m_projectName);
    root.insert(QStringLiteral("createdAt"), m_createdAt);
    root.insert(QStringLiteral("updatedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));

    QJsonObject settingsObj;
    settingsObj.insert(QStringLiteral("width"), m_width);
    settingsObj.insert(QStringLiteral("height"), m_height);
    settingsObj.insert(QStringLiteral("fpsNum"), m_fpsNum);
    settingsObj.insert(QStringLiteral("fpsDen"), m_fpsDen);
    settingsObj.insert(QStringLiteral("aspectRatio"), m_aspectRatio);
    settingsObj.insert(QStringLiteral("colorSpace"), m_colorSpace);
    settingsObj.insert(QStringLiteral("sampleRate"), m_sampleRate);
    root.insert(QStringLiteral("settings"), settingsObj);

    QJsonArray binsArr;
    for (const auto& b : m_bins) binsArr.append(b.toString());
    root.insert(QStringLiteral("bins"), binsArr);

    QJsonArray mediaArr;
    for (const auto& m : m_mediaItems) mediaArr.append(QJsonObject::fromVariantMap(m.toMap()));
    root.insert(QStringLiteral("mediaItems"), mediaArr);

    if (m_timeline) {
        root.insert(QStringLiteral("timeline"), m_timeline->toJson());
    }
    return root;
}

bool ProjectModel::loadProjectJson(const QJsonObject& root, const QString& filePath) {
    const int schema = root.value(QStringLiteral("schemaVersion")).toInt(0);
    if (schema <= 0 || schema > AppInfo::kProjectSchemaVersion) {
        setError(QStringLiteral("Unsupported project schema version: %1").arg(schema));
        return false;
    }
    const QString appTag = root.value(QStringLiteral("app")).toString();
    if (!appTag.isEmpty() && appTag != QLatin1String(AppInfo::kName)) {
        setError(QStringLiteral("Unrecognized project format: %1").arg(appTag));
        return false;
    }

    m_projectId = root.value(QStringLiteral("id")).toString(QUuid::createUuid().toString(QUuid::Id128).left(12));
    m_projectName = root.value(QStringLiteral("name")).toString(QFileInfo(filePath).completeBaseName());
    m_createdAt = root.value(QStringLiteral("createdAt")).toString();
    m_projectPath = QDir::fromNativeSeparators(filePath);

    const QJsonObject s = root.value(QStringLiteral("settings")).toObject();
    m_width = std::max(320, s.value(QStringLiteral("width")).toInt(1920));
    m_height = std::max(240, s.value(QStringLiteral("height")).toInt(1080));
    m_fpsNum = std::max(1, s.value(QStringLiteral("fpsNum")).toInt(30));
    m_fpsDen = std::max(1, s.value(QStringLiteral("fpsDen")).toInt(1));
    m_aspectRatio = s.value(QStringLiteral("aspectRatio")).toString(m_height > m_width ? QStringLiteral("9:16") : QStringLiteral("16:9"));
    m_colorSpace = s.value(QStringLiteral("colorSpace")).toString(QStringLiteral("Rec.709"));
    m_sampleRate = s.value(QStringLiteral("sampleRate")).toInt(48000);

    m_bins.clear();
    for (const auto& b : root.value(QStringLiteral("bins")).toArray()) m_bins.append(b.toString());
    if (m_bins.isEmpty()) {
        m_bins = {QStringLiteral("Imported"), QStringLiteral("Footage"), QStringLiteral("Audio"),
                  QStringLiteral("Graphics"), QStringLiteral("Captions")};
    }

    m_mediaItems.clear();
    for (const auto& m : root.value(QStringLiteral("mediaItems")).toArray()) {
        m_mediaItems.append(m.toObject().toVariantMap());
    }

    if (m_timeline) {
        m_timeline->loadFromJson(root.value(QStringLiteral("timeline")).toObject());
        m_timeline->setFpsNum(m_fpsNum);
        m_timeline->setFpsDen(m_fpsDen);
    }
    if (m_stack) {
        m_stack->clear();
        m_stack->markClean();
    }

    m_hasProject = true;
    m_lastSavedText = QStringLiteral("saved %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm AP")));
    emit projectChanged();
    emit mediaChanged();
    emit savedChanged();
    return true;
}

bool ProjectModel::writeAtomicWithBackup(const QString& filePath, const QByteArray& bytes, bool createBackup) {
    QFileInfo info(filePath);
    QDir().mkpath(info.absolutePath());

    if (createBackup && QFile::exists(filePath)) {
        const QString bak = filePath + QStringLiteral(".bak");
        if (QFile::exists(bak)) QFile::remove(bak);
        QFile::copy(filePath, bak);
    }

    QSaveFile saver(filePath);
    saver.setDirectWriteFallback(false);
    if (!saver.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(QStringLiteral("Cannot open project for writing: %1").arg(saver.errorString()));
        return false;
    }
    if (saver.write(bytes) != bytes.size()) {
        saver.cancelWriting();
        setError(QStringLiteral("Failed writing project bytes: %1").arg(saver.errorString()));
        return false;
    }
    if (!saver.commit()) {
        setError(QStringLiteral("Failed committing atomic project save: %1").arg(saver.errorString()));
        return false;
    }
    return true;
}

bool ProjectModel::saveProject() {
    if (!m_hasProject) return false;
    if (m_projectPath.isEmpty()) {
        const QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                                   + QStringLiteral("/OR Studio Pro Projects");
        QDir().mkpath(defaultDir);
        QString safeName = m_projectName;
        for (const QChar ch : QStringLiteral("<>:\"/\\|?*")) safeName.replace(ch, QLatin1Char('_'));
        m_projectPath = QDir(defaultDir).filePath(QStringLiteral("%1.%2").arg(safeName, QLatin1String(AppInfo::kProjectExtension)));
    }
    return saveProjectAs(m_projectPath);
}

bool ProjectModel::saveProjectAs(const QString& filePath) {
    if (!m_hasProject || filePath.trimmed().isEmpty()) return false;
    setError(QString());
    QString normalized = normalizeLocalPath(filePath);
    if (!normalized.endsWith(QStringLiteral(".%1").arg(QLatin1String(AppInfo::kProjectExtension)), Qt::CaseInsensitive)) {
        normalized += QStringLiteral(".%1").arg(QLatin1String(AppInfo::kProjectExtension));
    }
    const QByteArray json = QJsonDocument(serializeProjectJson()).toJson(QJsonDocument::Indented);
    if (!writeAtomicWithBackup(normalized, json, true)) {
        return false;
    }
    m_projectPath = normalized;
    if (m_stack) m_stack->markClean();
    const QString autoPath = autosavePathForProject();
    if (QFile::exists(autoPath)) QFile::remove(autoPath);
    if (m_db) m_db->removeRecoveryEntry(m_projectId);

    m_lastSavedText = QStringLiteral("saved %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm AP")));
    upsertRecent(m_projectName, m_projectPath);
    emit projectChanged();
    emit savedChanged();
    emit recoveryChanged();
    Logger::info(QStringLiteral("project"), QStringLiteral("Saved project: %1").arg(m_projectPath));
    return true;
}

bool ProjectModel::openProject(const QString& filePath) {
    return openProjectInternal(filePath, true);
}

bool ProjectModel::openProjectInternal(const QString& filePath, bool recordRecent) {
    setError(QString());
    const QString normalized = normalizeLocalPath(filePath);
    if (normalized.isEmpty()) {
        setError(QStringLiteral("Project path is empty."));
        return false;
    }
    QFile f(normalized);
    if (!f.exists()) {
        refreshRecentProjects();
        setError(QStringLiteral("Project file not found: %1").arg(normalized));
        return false;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("Cannot open project file '%1': %2").arg(normalized, f.errorString()));
        return false;
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        setError(QStringLiteral("Invalid project JSON in '%1': %2").arg(normalized, err.errorString()));
        return false;
    }
    if (!loadProjectJson(doc.object(), normalized)) {
        return false;
    }
    if (recordRecent) {
        upsertRecent(m_projectName, normalized);
    }
    Logger::info(QStringLiteral("project"), QStringLiteral("Opened project: %1").arg(normalized));
    return true;
}

void ProjectModel::closeProject() {
    m_hasProject = false;
    m_projectPath.clear();
    m_projectName.clear();
    m_mediaItems.clear();
    if (m_timeline) m_timeline->resetToDefaultLayout();
    if (m_stack) m_stack->clear();
    emit projectChanged();
    emit mediaChanged();
}

bool ProjectModel::saveAutosave() {
    if (!m_hasProject) return false;
    const QString autoPath = autosavePathForProject();
    const QByteArray json = QJsonDocument(serializeProjectJson()).toJson(QJsonDocument::Compact);
    if (!writeAtomicWithBackup(autoPath, json, false)) {
        return false;
    }
    if (m_db) {
        m_db->recordRecoveryEntry(m_projectId, m_projectName, m_projectPath, autoPath);
        emit recoveryChanged();
    }
    Logger::debug(QStringLiteral("project"), QStringLiteral("Autosaved %1").arg(autoPath));
    return true;
}

void ProjectModel::preserveRecoveryOnExit() {
    if (!m_hasProject) return;
    if (m_stack && m_stack->isDirty()) {
        saveAutosave();
        Logger::info(QStringLiteral("project"),
                     QStringLiteral("Preserved recovery autosave on exit for '%1'").arg(m_projectName));
    }
}

QVariantList ProjectModel::recoveryEntriesVariant() const {
    if (!m_db) return {};
    QVariantList valid;
    for (const auto& entry : m_db->listRecoveryEntries()) {
        const QVariantMap m = entry.toMap();
        if (QFile::exists(m.value(QStringLiteral("autosavePath")).toString())) {
            valid.append(m);
        }
    }
    return valid;
}

bool ProjectModel::recoverProject(const QString& projectId) {
    if (!m_db) return false;
    for (const auto& entry : m_db->listRecoveryEntries()) {
        const QVariantMap m = entry.toMap();
        if (m.value(QStringLiteral("projectId")).toString() == projectId) {
            const QString autoPath = m.value(QStringLiteral("autosavePath")).toString();
            const QString origPath = m.value(QStringLiteral("projectPath")).toString();
            if (openProjectInternal(autoPath, false)) {
                m_projectPath = origPath;
                m_lastSavedText = QStringLiteral("recovered (unsaved)");
                if (m_stack) m_stack->markDirty();
                emit projectChanged();
                emit savedChanged();
                return true;
            }
        }
    }
    return false;
}

void ProjectModel::discardRecovery(const QString& projectId) {
    if (!m_db) return;
    for (const auto& entry : m_db->listRecoveryEntries()) {
        const QVariantMap m = entry.toMap();
        if (m.value(QStringLiteral("projectId")).toString() == projectId) {
            QFile::remove(m.value(QStringLiteral("autosavePath")).toString());
            m_db->removeRecoveryEntry(projectId);
            emit recoveryChanged();
            return;
        }
    }
}

void ProjectModel::refreshRecentProjects() {
    loadRecentList();
    emit recentChanged();
}

void ProjectModel::loadRecentList() {
    m_recentProjects.clear();
    QFile f(recentStorePath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return;
    for (const auto& v : doc.array()) {
        QVariantMap item = v.toObject().toVariantMap();
        const QString norm = normalizeLocalPath(item.value(QStringLiteral("path")).toString());
        if (norm.isEmpty()) continue;
        item.insert(QStringLiteral("path"), norm);
        item.insert(QStringLiteral("exists"), QFile::exists(norm));
        m_recentProjects.append(item);
    }
}

void ProjectModel::saveRecentList() const {
    QJsonArray arr;
    for (const auto& v : m_recentProjects) {
        arr.append(QJsonObject::fromVariantMap(v.toMap()));
    }
    QSaveFile saver(recentStorePath());
    if (saver.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        saver.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
        saver.commit();
    }
}

void ProjectModel::upsertRecent(const QString& name, const QString& path) {
    const QString norm = QDir::fromNativeSeparators(path);
    for (int i = m_recentProjects.size() - 1; i >= 0; --i) {
        if (m_recentProjects[i].toMap().value(QStringLiteral("path")).toString().compare(norm, Qt::CaseInsensitive) == 0) {
            m_recentProjects.removeAt(i);
        }
    }
    QVariantMap entry;
    entry.insert(QStringLiteral("name"), name);
    entry.insert(QStringLiteral("path"), norm);
    entry.insert(QStringLiteral("lastOpened"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    entry.insert(QStringLiteral("exists"), QFile::exists(norm));
    m_recentProjects.prepend(entry);
    while (m_recentProjects.size() > 20) {
        m_recentProjects.removeLast();
    }
    saveRecentList();
    emit recentChanged();
}

QVariantList ProjectModel::searchRecentProjects(const QString& query) const {
    const QString q = query.trimmed();
    if (q.isEmpty()) return m_recentProjects;
    QVariantList out;
    for (const auto& v : m_recentProjects) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("name")).toString().contains(q, Qt::CaseInsensitive) ||
            m.value(QStringLiteral("path")).toString().contains(q, Qt::CaseInsensitive)) {
            out.append(m);
        }
    }
    return out;
}

void ProjectModel::removeRecentProject(const QString& filePath) {
    const QString norm = QDir::fromNativeSeparators(filePath);
    for (int i = m_recentProjects.size() - 1; i >= 0; --i) {
        if (m_recentProjects[i].toMap().value(QStringLiteral("path")).toString().compare(norm, Qt::CaseInsensitive) == 0) {
            m_recentProjects.removeAt(i);
        }
    }
    saveRecentList();
    emit recentChanged();
}

void ProjectModel::addMediaItem(const QVariantMap& item) {
    m_mediaItems.append(item);
    emit mediaChanged();
}

void ProjectModel::removeMediaItem(const QString& mediaId) {
    for (int i = m_mediaItems.size() - 1; i >= 0; --i) {
        if (m_mediaItems[i].toMap().value(QStringLiteral("id")).toString() == mediaId) {
            m_mediaItems.removeAt(i);
            emit mediaChanged();
            return;
        }
    }
}

void ProjectModel::updateMediaItem(const QString& mediaId, const QVariantMap& patch) {
    for (int i = 0; i < m_mediaItems.size(); ++i) {
        QVariantMap m = m_mediaItems[i].toMap();
        if (m.value(QStringLiteral("id")).toString() == mediaId) {
            for (auto it = patch.begin(); it != patch.end(); ++it) {
                m.insert(it.key(), it.value());
            }
            m_mediaItems[i] = m;
            emit mediaChanged();
            return;
        }
    }
}

void ProjectModel::addBin(const QString& name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || m_bins.contains(trimmed)) return;
    m_bins.append(trimmed);
    emit mediaChanged();
}

QVariantMap ProjectModel::findMediaItem(const QString& mediaId) const {
    for (const auto& v : m_mediaItems) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == mediaId) return m;
    }
    return {};
}

QVariantMap ProjectModel::findMediaByPath(const QString& filePath) const {
    const QString norm = QDir::fromNativeSeparators(filePath);
    for (const auto& v : m_mediaItems) {
        const QVariantMap m = v.toMap();
        if (QDir::fromNativeSeparators(m.value(QStringLiteral("filePath")).toString()).compare(norm, Qt::CaseInsensitive) == 0) {
            return m;
        }
    }
    return {};
}

bool ProjectModel::loadSamplePreviewLayout(const QString& sampleMediaDir) {
    QDir dir(sampleMediaDir);
    if (!dir.exists()) return false;

    createProject({
        {QStringLiteral("name"), QStringLiteral("OR_SAMPLE_WORKSPACE")},
        {QStringLiteral("width"), 1920},
        {QStringLiteral("height"), 1080},
        {QStringLiteral("fpsNum"), 30},
        {QStringLiteral("fpsDen"), 1}
    });

    auto addSample = [&](const QString& id, const QString& fileName, const QString& type,
                         const QString& bin, const QString& resLabel, double durSec) {
        const QString fullPath = dir.filePath(fileName);
        if (!QFile::exists(fullPath)) return QVariantMap{};
        QVariantMap m;
        m.insert(QStringLiteral("id"), id);
        m.insert(QStringLiteral("name"), fileName);
        m.insert(QStringLiteral("filePath"), fullPath);
        m.insert(QStringLiteral("mediaType"), type);
        m.insert(QStringLiteral("bin"), bin);
        m.insert(QStringLiteral("resolutionLabel"), resLabel);
        m.insert(QStringLiteral("durationSec"), durSec);
        m.insert(QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(durSec).ticks));
        m.insert(QStringLiteral("missing"), false);
        addMediaItem(m);
        return m;
    };

    const auto v1 = addSample(QStringLiteral("m_v1"), QStringLiteral("video-1.mp4"), QStringLiteral("video"), QStringLiteral("Footage"), QStringLiteral("1920 x 1080 · 30 fps"), 29.77);
    const auto v2 = addSample(QStringLiteral("m_v2"), QStringLiteral("video-2.mp4"), QStringLiteral("video"), QStringLiteral("Footage"), QStringLiteral("1920 x 1080 · 59.94 fps"), 101.31);
    const auto img1 = addSample(QStringLiteral("m_i1"), QStringLiteral("images-1.jpg"), QStringLiteral("image"), QStringLiteral("Graphics"), QStringLiteral("678 x 452 · JPG"), 8.0);
    const auto a1 = addSample(QStringLiteral("m_a1"), QStringLiteral("zzzz9999333.mp3"), QStringLiteral("audio"), QStringLiteral("Audio"), QStringLiteral("48 kHz · Stereo"), 7.93);
    addSample(QStringLiteral("m_c1"), QStringLiteral("sample-captions.srt"), QStringLiteral("caption"), QStringLiteral("Captions"), QStringLiteral("SRT · 8 cues"), 20.0);

    if (m_timeline) {
        auto& tracks = m_timeline->rawTracks();
        if (tracks.size() >= 5) {
            m_timeline->addClip(tracks[0].id, {
                {QStringLiteral("name"), QStringLiteral("Opening Title Sequence")},
                {QStringLiteral("kind"), QStringLiteral("text")},
                {QStringLiteral("textContent"), QStringLiteral("Opening Title Sequence")},
                {QStringLiteral("startTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(0.0).ticks)},
                {QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(3.4).ticks)}
            });
            m_timeline->addClip(tracks[0].id, {
                {QStringLiteral("name"), QStringLiteral("Lower Third — Scene 01")},
                {QStringLiteral("kind"), QStringLiteral("text")},
                {QStringLiteral("textContent"), QStringLiteral("Lower Third — Scene 01")},
                {QStringLiteral("startTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(3.8).ticks)},
                {QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(4.2).ticks)}
            });
            if (!img1.isEmpty()) {
                m_timeline->addClip(tracks[1].id, {
                    {QStringLiteral("mediaId"), QStringLiteral("m_i1")},
                    {QStringLiteral("name"), QStringLiteral("images-1.jpg")},
                    {QStringLiteral("kind"), QStringLiteral("image")},
                    {QStringLiteral("sourcePath"), img1.value(QStringLiteral("filePath"))},
                    {QStringLiteral("thumbnailPath"), img1.value(QStringLiteral("filePath"))},
                    {QStringLiteral("startTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(0.0).ticks)},
                    {QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(10.0).ticks)}
                });
            }
            if (!v1.isEmpty()) {
                m_timeline->addClip(tracks[3].id, {
                    {QStringLiteral("mediaId"), QStringLiteral("m_v1")},
                    {QStringLiteral("name"), QStringLiteral("video-1.mp4")},
                    {QStringLiteral("kind"), QStringLiteral("video")},
                    {QStringLiteral("sourcePath"), v1.value(QStringLiteral("filePath"))},
                    {QStringLiteral("startTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(0.0).ticks)},
                    {QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(6.8).ticks)}
                });
            }
            if (!v2.isEmpty()) {
                m_timeline->addClip(tracks[3].id, {
                    {QStringLiteral("mediaId"), QStringLiteral("m_v2")},
                    {QStringLiteral("name"), QStringLiteral("video-2.mp4")},
                    {QStringLiteral("kind"), QStringLiteral("video")},
                    {QStringLiteral("sourcePath"), v2.value(QStringLiteral("filePath"))},
                    {QStringLiteral("startTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(6.8).ticks)},
                    {QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(5.2).ticks)}
                });
            }
            // Add dissolve transition spanning the cut between video-1 and video-2
            if (!tracks[3].clips.isEmpty()) {
                m_timeline->setSelectedClipId(tracks[3].clips.first().id);
                m_timeline->addDissolveAtSelectedCut();
            }
            if (!a1.isEmpty()) {
                QVariantList peaks;
                for (int i = 0; i < 120; ++i) {
                    const double v = 0.2 + 0.65 * std::abs(std::sin(i * 0.27) * std::cos(i * 0.11));
                    peaks.append(v);
                }
                m_timeline->addClip(tracks[4].id, {
                    {QStringLiteral("mediaId"), QStringLiteral("m_a1")},
                    {QStringLiteral("name"), QStringLiteral("zzzz9999333.mp3")},
                    {QStringLiteral("kind"), QStringLiteral("audio")},
                    {QStringLiteral("sourcePath"), a1.value(QStringLiteral("filePath"))},
                    {QStringLiteral("waveformPeaks"), peaks},
                    {QStringLiteral("fadeInSec"), 0.8},
                    {QStringLiteral("fadeOutSec"), 0.5},
                    {QStringLiteral("startTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(0.0).ticks)},
                    {QStringLiteral("durationTicks"), static_cast<qlonglong>(RationalTime::fromSeconds(7.93).ticks)}
                });
            }
            m_timeline->setPlayheadTicks(static_cast<qlonglong>(RationalTime::fromSeconds(2.0).ticks));
            if (m_stack) m_stack->markClean();
        }
    }
    return true;
}

} // namespace orstudio
