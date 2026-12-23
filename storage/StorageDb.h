#pragma once

#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

class StorageDb : public QObject {
    Q_OBJECT

public:
    explicit StorageDb(QObject* parent = nullptr);
    ~StorageDb() override;

    bool open(const QString& customDbPath = QString());
    void close();
    bool isOpen() const { return m_open; }
    QString databasePath() const { return m_dbPath; }

    bool upsertMediaCache(const QVariantMap& entry);
    QVariantMap findMediaCache(const QString& filePath, qint64 fileSize, qint64 mtimeMs) const;
    bool updateMediaCacheAsset(const QString& filePath, const QString& columnName, const QString& value);

    bool recordRecoveryEntry(const QString& projectId, const QString& projectName,
                             const QString& projectPath, const QString& autosavePath);
    bool removeRecoveryEntry(const QString& projectId);
    QVariantList listRecoveryEntries() const;

private:
    bool initSchema();

    QString m_connectionName;
    QString m_dbPath;
    bool m_open = false;
};

} // namespace orstudio
