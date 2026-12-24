#include "core/Settings.h"

#include <QDir>
#include <QStandardPaths>

namespace orstudio {

Settings::Settings(QObject* parent)
    : QObject(parent)
    , m_store(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                  + QStringLiteral("/ORStudioPro/settings.ini"),
              QSettings::IniFormat) {}

QString Settings::theme() const {
    return m_store.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString();
}

void Settings::setTheme(const QString& value) {
    if (theme() == value) return;
    m_store.setValue(QStringLiteral("ui/theme"), value);
    emit themeChanged();
}

QString Settings::activeWorkspace() const {
    return m_store.value(QStringLiteral("ui/workspace"), QStringLiteral("Professional Editing")).toString();
}

void Settings::setActiveWorkspace(const QString& value) {
    if (activeWorkspace() == value) return;
    m_store.setValue(QStringLiteral("ui/workspace"), value);
    emit activeWorkspaceChanged();
}

QString Settings::lastMediaDir() const {
    const QString fallback = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return m_store.value(QStringLiteral("paths/lastMediaDir"), fallback).toString();
}

void Settings::setLastMediaDir(const QString& value) {
    if (lastMediaDir() == value) return;
    m_store.setValue(QStringLiteral("paths/lastMediaDir"), QDir::fromNativeSeparators(value));
    emit lastMediaDirChanged();
}

QString Settings::lastProjectDir() const {
    const QString fallback = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                             + QStringLiteral("/OR Studio Pro Projects");
    return m_store.value(QStringLiteral("paths/lastProjectDir"), fallback).toString();
}

void Settings::setLastProjectDir(const QString& value) {
    if (lastProjectDir() == value) return;
    m_store.setValue(QStringLiteral("paths/lastProjectDir"), QDir::fromNativeSeparators(value));
    emit lastProjectDirChanged();
}

QString Settings::lastProjectPath() const {
    return m_store.value(QStringLiteral("project/lastProjectPath"), QString()).toString();
}

void Settings::setLastProjectPath(const QString& value) {
    const QString norm = value.trimmed().isEmpty() ? QString() : QDir::fromNativeSeparators(value.trimmed());
    if (lastProjectPath() == norm) return;
    m_store.setValue(QStringLiteral("project/lastProjectPath"), norm);
    emit lastProjectPathChanged();
}

bool Settings::restoreLastProject() const {
    return m_store.value(QStringLiteral("project/restoreLastProject"), true).toBool();
}

void Settings::setRestoreLastProject(bool enabled) {
    if (restoreLastProject() == enabled) return;
    m_store.setValue(QStringLiteral("project/restoreLastProject"), enabled);
    emit restoreLastProjectChanged();
}

QString Settings::previewQuality() const {
    return m_store.value(QStringLiteral("playback/previewQuality"), QStringLiteral("full")).toString();
}

void Settings::setPreviewQuality(const QString& value) {
    if (previewQuality() == value) return;
    m_store.setValue(QStringLiteral("playback/previewQuality"), value);
    emit previewQualityChanged();
}

int Settings::autosaveIntervalSec() const {
    return m_store.value(QStringLiteral("project/autosaveIntervalSec"), 60).toInt();
}

void Settings::setAutosaveIntervalSec(int seconds) {
    const int clamped = std::max(15, seconds);
    if (autosaveIntervalSec() == clamped) return;
    m_store.setValue(QStringLiteral("project/autosaveIntervalSec"), clamped);
    emit autosaveIntervalSecChanged();
}

bool Settings::hardwareAcceleration() const {
    return m_store.value(QStringLiteral("render/hardwareAcceleration"), true).toBool();
}

void Settings::setHardwareAcceleration(bool enabled) {
    if (hardwareAcceleration() == enabled) return;
    m_store.setValue(QStringLiteral("render/hardwareAcceleration"), enabled);
    emit hardwareAccelerationChanged();
}

int Settings::preferredGpuIndex() const {
    return m_store.value(QStringLiteral("render/preferredGpuIndex"), -1).toInt();
}

void Settings::setPreferredGpuIndex(int index) {
    if (preferredGpuIndex() == index) return;
    m_store.setValue(QStringLiteral("render/preferredGpuIndex"), index);
    emit preferredGpuIndexChanged();
}

bool Settings::snappingEnabled() const {
    return m_store.value(QStringLiteral("timeline/snapping"), true).toBool();
}

void Settings::setSnappingEnabled(bool enabled) {
    if (snappingEnabled() == enabled) return;
    m_store.setValue(QStringLiteral("timeline/snapping"), enabled);
    emit snappingEnabledChanged();
}

void Settings::sync() {
    m_store.sync();
}

} // namespace orstudio
