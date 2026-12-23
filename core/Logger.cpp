#include "core/Logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QTextStream>
#include <cstdio>

namespace orstudio {
namespace {

constexpr qint64 kMaxLogSizeBytes = 5 * 1024 * 1024;
constexpr int kMaxBackupLogs = 3;

struct LogState {
    QMutex mutex;
    QString dirPath;
    QString filePath;
    QFile file;
    bool initialized = false;
    QtMessageHandler prevHandler = nullptr;
};

LogState& state() {
    static LogState s;
    return s;
}

const char* levelTag(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO ";
        case LogLevel::Warn:  return "WARN ";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO ";
}

void rotateIfNeeded(LogState& s) {
    if (!s.file.isOpen() || s.file.size() < kMaxLogSizeBytes) {
        return;
    }
    s.file.close();
    for (int i = kMaxBackupLogs; i >= 1; --i) {
        const QString src = (i == 1) ? s.filePath : QStringLiteral("%1.%2").arg(s.filePath).arg(i - 1);
        const QString dst = QStringLiteral("%1.%2").arg(s.filePath).arg(i);
        if (QFile::exists(dst)) {
            QFile::remove(dst);
        }
        if (QFile::exists(src)) {
            QFile::rename(src, dst);
        }
    }
    s.file.setFileName(s.filePath);
    s.file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
}

void qtMessageBridge(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    LogLevel level = LogLevel::Info;
    switch (type) {
        case QtDebugMsg:    level = LogLevel::Debug; break;
        case QtInfoMsg:     level = LogLevel::Info; break;
        case QtWarningMsg:  level = LogLevel::Warn; break;
        case QtCriticalMsg:
        case QtFatalMsg:    level = LogLevel::Error; break;
    }
    const QString category = ctx.category ? QString::fromUtf8(ctx.category) : QStringLiteral("qt");
    Logger::write(level, category, msg);
}

} // namespace

void Logger::initialize(const QString& customLogDir) {
    auto& s = state();
    QMutexLocker lock(&s.mutex);
    if (s.initialized) {
        return;
    }

    if (!customLogDir.isEmpty()) {
        s.dirPath = customLogDir;
    } else {
        const QString localAppData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        s.dirPath = localAppData + QStringLiteral("/ORStudioPro/logs");
    }

    QDir().mkpath(s.dirPath);
    s.filePath = s.dirPath + QStringLiteral("/orstudiopro.log");
    s.file.setFileName(s.filePath);
    s.file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    rotateIfNeeded(s);

    s.prevHandler = qInstallMessageHandler(qtMessageBridge);
    s.initialized = true;
}

void Logger::shutdown() {
    auto& s = state();
    QMutexLocker lock(&s.mutex);
    if (!s.initialized) {
        return;
    }
    qInstallMessageHandler(s.prevHandler);
    s.prevHandler = nullptr;
    if (s.file.isOpen()) {
        s.file.flush();
        s.file.close();
    }
    s.initialized = false;
}

QString Logger::logFilePath() {
    QMutexLocker lock(&state().mutex);
    return state().filePath;
}

QString Logger::logDirectory() {
    QMutexLocker lock(&state().mutex);
    return state().dirPath;
}

void Logger::write(LogLevel level, const QString& category, const QString& message) {
    const QString timestamp = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ"));
    const QString line = QStringLiteral("[%1] [%2] [%3] %4\n")
                             .arg(timestamp, QLatin1String(levelTag(level)), category, message);

    auto& s = state();
    QMutexLocker lock(&s.mutex);
    if (s.file.isOpen()) {
        rotateIfNeeded(s);
        const QByteArray utf8 = line.toUtf8();
        s.file.write(utf8);
        s.file.flush();
    }
    if (level == LogLevel::Warn || level == LogLevel::Error) {
        const QByteArray utf8 = line.toUtf8();
        std::fwrite(utf8.constData(), 1, static_cast<size_t>(utf8.size()), stderr);
        std::fflush(stderr);
    }
}

} // namespace orstudio
