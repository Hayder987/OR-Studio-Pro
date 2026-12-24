#pragma once

#include <QObject>
#include <QSettings>
#include <QString>

namespace orstudio {

class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString activeWorkspace READ activeWorkspace WRITE setActiveWorkspace NOTIFY activeWorkspaceChanged)
    Q_PROPERTY(QString lastMediaDir READ lastMediaDir WRITE setLastMediaDir NOTIFY lastMediaDirChanged)
    Q_PROPERTY(QString lastProjectDir READ lastProjectDir WRITE setLastProjectDir NOTIFY lastProjectDirChanged)
    Q_PROPERTY(QString lastProjectPath READ lastProjectPath WRITE setLastProjectPath NOTIFY lastProjectPathChanged)
    Q_PROPERTY(bool restoreLastProject READ restoreLastProject WRITE setRestoreLastProject NOTIFY restoreLastProjectChanged)
    Q_PROPERTY(QString previewQuality READ previewQuality WRITE setPreviewQuality NOTIFY previewQualityChanged)
    Q_PROPERTY(int autosaveIntervalSec READ autosaveIntervalSec WRITE setAutosaveIntervalSec NOTIFY autosaveIntervalSecChanged)
    Q_PROPERTY(bool hardwareAcceleration READ hardwareAcceleration WRITE setHardwareAcceleration NOTIFY hardwareAccelerationChanged)
    Q_PROPERTY(int preferredGpuIndex READ preferredGpuIndex WRITE setPreferredGpuIndex NOTIFY preferredGpuIndexChanged)
    Q_PROPERTY(bool snappingEnabled READ snappingEnabled WRITE setSnappingEnabled NOTIFY snappingEnabledChanged)

public:
    explicit Settings(QObject* parent = nullptr);

    QString theme() const;
    void setTheme(const QString& value);

    QString activeWorkspace() const;
    void setActiveWorkspace(const QString& value);

    QString lastMediaDir() const;
    void setLastMediaDir(const QString& value);

    QString lastProjectDir() const;
    void setLastProjectDir(const QString& value);

    QString lastProjectPath() const;
    void setLastProjectPath(const QString& value);

    bool restoreLastProject() const;
    void setRestoreLastProject(bool enabled);

    QString previewQuality() const;
    void setPreviewQuality(const QString& value);

    int autosaveIntervalSec() const;
    void setAutosaveIntervalSec(int seconds);

    bool hardwareAcceleration() const;
    void setHardwareAcceleration(bool enabled);

    int preferredGpuIndex() const;
    void setPreferredGpuIndex(int index);

    bool snappingEnabled() const;
    void setSnappingEnabled(bool enabled);

    Q_INVOKABLE void sync();

signals:
    void themeChanged();
    void activeWorkspaceChanged();
    void lastMediaDirChanged();
    void lastProjectDirChanged();
    void lastProjectPathChanged();
    void restoreLastProjectChanged();
    void previewQualityChanged();
    void autosaveIntervalSecChanged();
    void hardwareAccelerationChanged();
    void preferredGpuIndexChanged();
    void snappingEnabledChanged();

private:
    QSettings m_store;
};

} // namespace orstudio
