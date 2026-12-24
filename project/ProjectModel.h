#pragma once

#include "core/CommandStack.h"
#include "storage/StorageDb.h"
#include "timeline/TimelineModel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

class ProjectModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasProject READ hasProject NOTIFY projectChanged)
    Q_PROPERTY(QString projectId READ projectId NOTIFY projectChanged)
    Q_PROPERTY(QString projectName READ projectName WRITE setProjectName NOTIFY projectChanged)
    Q_PROPERTY(QString projectPath READ projectPath NOTIFY projectChanged)
    Q_PROPERTY(int width READ width NOTIFY projectChanged)
    Q_PROPERTY(int height READ height NOTIFY projectChanged)
    Q_PROPERTY(int fpsNum READ fpsNum NOTIFY projectChanged)
    Q_PROPERTY(int fpsDen READ fpsDen NOTIFY projectChanged)
    Q_PROPERTY(QString aspectRatio READ aspectRatio WRITE setAspectRatio NOTIFY projectChanged)
    Q_PROPERTY(QString colorSpace READ colorSpace NOTIFY projectChanged)
    Q_PROPERTY(int sampleRate READ sampleRate NOTIFY projectChanged)
    Q_PROPERTY(QString lastSavedText READ lastSavedText NOTIFY savedChanged)
    Q_PROPERTY(QVariantList mediaItems READ mediaItemsVariant NOTIFY mediaChanged)
    Q_PROPERTY(QVariantList bins READ binsVariant NOTIFY mediaChanged)
    Q_PROPERTY(QVariantList recentProjects READ recentProjectsVariant NOTIFY recentChanged)
    Q_PROPERTY(QVariantList recoveryEntries READ recoveryEntriesVariant NOTIFY recoveryChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)

public:
    explicit ProjectModel(CommandStack* commandStack, TimelineModel* timeline,
                          StorageDb* storageDb, QObject* parent = nullptr);

    bool hasProject() const { return m_hasProject; }
    QString projectId() const { return m_projectId; }
    QString projectName() const { return m_projectName; }
    void setProjectName(const QString& name);
    QString projectPath() const { return m_projectPath; }
    int width() const { return m_width; }
    int height() const { return m_height; }
    int fpsNum() const { return m_fpsNum; }
    int fpsDen() const { return m_fpsDen; }
    QString aspectRatio() const { return m_aspectRatio; }
    void setAspectRatio(const QString& aspect);
    QString colorSpace() const { return m_colorSpace; }
    int sampleRate() const { return m_sampleRate; }
    QString lastSavedText() const { return m_lastSavedText; }
    QVariantList mediaItemsVariant() const { return m_mediaItems; }
    QVariantList binsVariant() const { return m_bins; }
    QVariantList recentProjectsVariant() const { return m_recentProjects; }
    QVariantList recoveryEntriesVariant() const;
    QString lastError() const { return m_lastError; }

    void setAutosaveIntervalSec(int seconds);

    Q_INVOKABLE bool createProject(const QVariantMap& options);
    Q_INVOKABLE bool openProject(const QString& filePath);
    Q_INVOKABLE bool saveProject();
    Q_INVOKABLE bool saveProjectAs(const QString& filePath);
    Q_INVOKABLE void closeProject();
    Q_INVOKABLE bool saveAutosave();
    Q_INVOKABLE void preserveRecoveryOnExit();
    Q_INVOKABLE bool recoverProject(const QString& projectId);
    Q_INVOKABLE void discardRecovery(const QString& projectId);
    Q_INVOKABLE void refreshRecentProjects();
    Q_INVOKABLE static QString normalizeLocalPath(const QString& input);
    Q_INVOKABLE QString defaultProjectsDir() const;

    Q_INVOKABLE QVariantList searchRecentProjects(const QString& query) const;
    Q_INVOKABLE void removeRecentProject(const QString& filePath);

    Q_INVOKABLE void addMediaItem(const QVariantMap& item);
    Q_INVOKABLE void removeMediaItem(const QString& mediaId);
    Q_INVOKABLE void updateMediaItem(const QString& mediaId, const QVariantMap& patch);
    Q_INVOKABLE void addBin(const QString& name);
    Q_INVOKABLE QVariantMap findMediaItem(const QString& mediaId) const;
    Q_INVOKABLE QVariantMap findMediaByPath(const QString& filePath) const;

    // Populates a real project referencing actual files in sample-media/ for preview/QA only when requested.
    bool loadSamplePreviewLayout(const QString& sampleMediaDir);

    QJsonObject serializeProjectJson() const;
    bool loadProjectJson(const QJsonObject& root, const QString& filePath);

signals:
    void projectChanged();
    void savedChanged();
    void mediaChanged();
    void recentChanged();
    void recoveryChanged();
    void errorChanged();

private:
    bool openProjectInternal(const QString& filePath, bool recordRecent);
    bool writeAtomicWithBackup(const QString& filePath, const QByteArray& bytes, bool createBackup);
    void loadRecentList();
    void saveRecentList() const;
    void upsertRecent(const QString& name, const QString& path);
    void setError(const QString& msg);
    QString recentStorePath() const;
    QString autosavePathForProject() const;

    CommandStack* m_stack = nullptr;
    TimelineModel* m_timeline = nullptr;
    StorageDb* m_db = nullptr;
    QTimer m_autosaveTimer;

    bool m_hasProject = false;
    QString m_projectId;
    QString m_projectName;
    QString m_projectPath;
    QString m_createdAt;
    int m_width = 1920;
    int m_height = 1080;
    int m_fpsNum = 30;
    int m_fpsDen = 1;
    QString m_aspectRatio = QStringLiteral("16:9");
    QString m_colorSpace = QStringLiteral("Rec.709");
    int m_sampleRate = 48000;
    QString m_lastSavedText;
    QString m_lastError;

    QVariantList m_mediaItems;
    QVariantList m_bins;
    QVariantList m_recentProjects;
};

} // namespace orstudio
