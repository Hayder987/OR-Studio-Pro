#pragma once

#include <QString>

namespace orstudio {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error
};

class Logger {
public:
    static void initialize(const QString& customLogDir = QString());
    static void shutdown();
    static QString logFilePath();
    static QString logDirectory();
    static void write(LogLevel level, const QString& category, const QString& message);

    static void debug(const QString& category, const QString& message) { write(LogLevel::Debug, category, message); }
    static void info(const QString& category, const QString& message) { write(LogLevel::Info, category, message); }
    static void warn(const QString& category, const QString& message) { write(LogLevel::Warn, category, message); }
    static void error(const QString& category, const QString& message) { write(LogLevel::Error, category, message); }
};

} // namespace orstudio
