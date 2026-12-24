#include "agent/AgentTerminalManager.h"
#include "agent/AppControlApi.h"
#include "core/Logger.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QUuid>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace orstudio {

AgentTerminalManager::AgentTerminalManager(QObject* parent)
    : QObject(parent)
    , m_workingDir(QDir::fromNativeSeparators(QDir::currentPath())) {
    m_bridgeToken = QUuid::createUuid().toString(QUuid::Id128);
    probeRuntimes();
}

AgentTerminalManager::~AgentTerminalManager() {
    stopBridge();
    for (auto& t : m_tabs) {
        if (t.process) {
            t.process->disconnect(this);
            if (t.process->state() != QProcess::NotRunning) {
                t.process->kill();
                t.process->waitForFinished(1000);
            }
            delete t.process;
            t.process = nullptr;
        }
    }
}

void AgentTerminalManager::attachControlApi(AppControlApi* api) {
    m_api = api;
    startBridge();
}

bool AgentTerminalManager::startBridge() {
    if (m_bridgeServer && m_bridgeServer->isListening()) return true;
    if (!m_bridgeServer) {
        m_bridgeServer = new QTcpServer(this);
        connect(m_bridgeServer, &QTcpServer::newConnection, this, &AgentTerminalManager::handleBridgeConnection);
    }
    if (!m_bridgeServer->listen(QHostAddress::LocalHost, 0)) {
        Logger::warn(QStringLiteral("agent.bridge"),
                     QStringLiteral("Failed to bind loopback API bridge: %1").arg(m_bridgeServer->errorString()));
        return false;
    }
    m_bridgeUrl = QStringLiteral("http://127.0.0.1:%1").arg(m_bridgeServer->serverPort());
    Logger::info(QStringLiteral("agent.bridge"),
                 QStringLiteral("Loopback Control API bridge listening at %1 (token-authenticated)").arg(m_bridgeUrl));
    emit bridgeChanged();
    return true;
}

void AgentTerminalManager::stopBridge() {
    if (m_bridgeServer) {
        m_bridgeServer->close();
        m_bridgeServer->deleteLater();
        m_bridgeServer = nullptr;
    }
    m_bridgeUrl.clear();
    emit bridgeChanged();
}

void AgentTerminalManager::setBridgeAllowDestructive(bool allow) {
    if (m_bridgeAllowDestructive == allow) return;
    m_bridgeAllowDestructive = allow;
    emit bridgeChanged();
}

void AgentTerminalManager::handleBridgeConnection() {
    while (m_bridgeServer && m_bridgeServer->hasPendingConnections()) {
        QTcpSocket* sock = m_bridgeServer->nextPendingConnection();
        connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        auto buf = std::make_shared<QByteArray>();
        connect(sock, &QTcpSocket::readyRead, this, [this, sock, buf]() {
            buf->append(sock->readAll());
            const int headerEnd = buf->indexOf("\r\n\r\n");
            if (headerEnd < 0) return;

            const QString headerStr = QString::fromUtf8(buf->left(headerEnd));
            const QStringList lines = headerStr.split(QStringLiteral("\r\n"), Qt::SkipEmptyParts);
            if (lines.isEmpty()) return;

            int contentLength = 0;
            QString authHeader;
            for (const QString& ln : lines) {
                if (ln.startsWith(QStringLiteral("Authorization:"), Qt::CaseInsensitive)) {
                    authHeader = ln.mid(14).trimmed();
                } else if (ln.startsWith(QStringLiteral("Content-Length:"), Qt::CaseInsensitive)) {
                    contentLength = ln.mid(15).trimmed().toInt();
                }
            }
            const int bodyStart = headerEnd + 4;
            if (buf->size() < bodyStart + contentLength) return;
            const QByteArray body = buf->mid(bodyStart, contentLength);
            buf->clear();

            const QStringList reqLine = lines.first().split(QLatin1Char(' '));
            if (reqLine.size() < 2) return;
            const QString method = reqLine[0];
            const QString path = reqLine[1];

            auto sendResp = [sock](int code, const char* status, const QByteArray& jsonBody) {
                const QByteArray resp = QStringLiteral("HTTP/1.1 %1 %2\r\nContent-Type: application/json\r\nContent-Length: %3\r\nConnection: close\r\n\r\n")
                                            .arg(code).arg(QLatin1String(status)).arg(jsonBody.size()).toUtf8() + jsonBody;
                sock->write(resp);
                sock->flush();
                sock->disconnectFromHost();
            };

            const QString expected = QStringLiteral("Bearer %1").arg(m_bridgeToken);
            if (authHeader != expected) {
                sendResp(401, "Unauthorized", R"({"ok":false,"error":"Missing or invalid ORSTUDIO_API_TOKEN"})");
                return;
            }
            if (!m_api) {
                sendResp(503, "Service Unavailable", R"({"ok":false,"error":"Control API not attached"})");
                return;
            }

            if (method == QStringLiteral("GET") && path == QStringLiteral("/state")) {
                const QString res = m_api->executeJson(QStringLiteral("{\"action\":\"get_state\"}"), false);
                sendResp(200, "OK", res.toUtf8());
            } else if (method == QStringLiteral("GET") && path == QStringLiteral("/actions")) {
                QJsonObject obj;
                obj.insert(QStringLiteral("ok"), true);
                obj.insert(QStringLiteral("actions"), QJsonDocument::fromVariant(m_api->supportedActions()).array());
                sendResp(200, "OK", QJsonDocument(obj).toJson(QJsonDocument::Compact));
            } else if (method == QStringLiteral("POST") && path == QStringLiteral("/execute")) {
                const QString res = m_api->executeJson(QString::fromUtf8(body), m_bridgeAllowDestructive);
                sendResp(200, "OK", res.toUtf8());
            } else {
                sendResp(404, "Not Found", R"({"ok":false,"error":"Unknown endpoint. Use GET /state, GET /actions, or POST /execute"})");
            }
        });
    }
}

void AgentTerminalManager::setWorkingDirectory(const QString& dir) {
    const QString norm = QDir::fromNativeSeparators(dir.trimmed());
    if (norm.isEmpty() || !QFileInfo(norm).isDir() || m_workingDir == norm) return;
    m_workingDir = norm;
    emit contextChanged();
}

QString AgentTerminalManager::resolvePreferredExecutable(const QString& runtimeId) const {
    if (runtimeId == QStringLiteral("powershell")) {
        const QString ps = QStandardPaths::findExecutable(QStringLiteral("powershell.exe"));
        return ps.isEmpty() ? QStandardPaths::findExecutable(QStringLiteral("powershell")) : ps;
    }
    // Prefer native .exe or .cmd wrapper over .ps1 so Windows ExecutionPolicy is respected cleanly
    if (const QString cmdExe = QStandardPaths::findExecutable(runtimeId + QStringLiteral(".cmd")); !cmdExe.isEmpty()) {
        return QDir::fromNativeSeparators(cmdExe);
    }
    if (const QString nativeExe = QStandardPaths::findExecutable(runtimeId + QStringLiteral(".exe")); !nativeExe.isEmpty()) {
        return QDir::fromNativeSeparators(nativeExe);
    }
    QString found = QStandardPaths::findExecutable(runtimeId);
    if (found.endsWith(QStringLiteral(".ps1"), Qt::CaseInsensitive)) {
        const QString siblingCmd = found.left(found.size() - 4) + QStringLiteral(".cmd");
        if (QFileInfo::exists(siblingCmd)) {
            return QDir::fromNativeSeparators(siblingCmd);
        }
    }
    return QDir::fromNativeSeparators(found);
}

QString AgentTerminalManager::probeVersionString(const QString& exePath) const {
    if (exePath.isEmpty() || exePath.endsWith(QStringLiteral("powershell.exe"), Qt::CaseInsensitive)) {
        return {};
    }
    QProcess p;
    if (exePath.endsWith(QStringLiteral(".cmd"), Qt::CaseInsensitive) || exePath.endsWith(QStringLiteral(".bat"), Qt::CaseInsensitive)) {
        p.start(QStringLiteral("cmd.exe"), {QStringLiteral("/c"), exePath, QStringLiteral("--version")});
    } else if (exePath.endsWith(QStringLiteral(".ps1"), Qt::CaseInsensitive)) {
        return QStringLiteral("ps1 shim (check ExecutionPolicy)");
    } else {
        p.start(exePath, {QStringLiteral("--version")});
    }
    if (!p.waitForFinished(3000)) {
        p.kill();
        return {};
    }
    const QString out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    return out.section(QLatin1Char('\n'), 0, 0).left(48);
}

void AgentTerminalManager::probeRuntimes() {
    m_runtimes.clear();
    const QList<QPair<QString, QString>> candidates = {
        {QStringLiteral("powershell"), QStringLiteral("PowerShell")},
        {QStringLiteral("opencode"), QStringLiteral("OpenCode CLI")},
        {QStringLiteral("claude"), QStringLiteral("Claude Code")},
        {QStringLiteral("codex"), QStringLiteral("Codex CLI")},
        {QStringLiteral("gemini"), QStringLiteral("Gemini CLI")},
        {QStringLiteral("agy"), QStringLiteral("Antigravity CLI")}
    };
    for (const auto& [id, label] : candidates) {
        const QString exe = resolvePreferredExecutable(id);
        const QString ver = exe.isEmpty() ? QString() : probeVersionString(exe);
        m_runtimes.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("label"), label},
            {QStringLiteral("path"), exe},
            {QStringLiteral("version"), ver},
            {QStringLiteral("available"), !exe.isEmpty()}
        });
    }
}

void AgentTerminalManager::refreshRuntimes() {
    probeRuntimes();
    emit tabsChanged();
}

QVariantList AgentTerminalManager::tabsVariant() const {
    QVariantList out;
    for (const auto& t : m_tabs) {
        out.append(QVariantMap{
            {QStringLiteral("id"), t.id},
            {QStringLiteral("title"), t.title},
            {QStringLiteral("runtimeId"), t.runtimeId},
            {QStringLiteral("executable"), t.executable},
            {QStringLiteral("version"), t.version},
            {QStringLiteral("output"), t.output},
            {QStringLiteral("running"), t.running}
        });
    }
    return out;
}

void AgentTerminalManager::setActiveTabIndex(int idx) {
    if (m_tabs.isEmpty()) {
        m_activeIndex = -1;
    } else {
        m_activeIndex = std::clamp(idx, 0, static_cast<int>(m_tabs.size()) - 1);
    }
    emit tabsChanged();
}

void AgentTerminalManager::appendOutput(const QString& tabId, const QString& chunk) {
    for (auto& t : m_tabs) {
        if (t.id == tabId) {
            t.output += chunk;
            if (t.output.size() > 64000) t.output = t.output.right(48000);
            emit tabsChanged();
            return;
        }
    }
}

QString AgentTerminalManager::createTab(const QString& runtimeId) {
    QString exe;
    QString label = runtimeId;
    QString ver;
    for (const auto& v : m_runtimes) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == runtimeId) {
            exe = m.value(QStringLiteral("path")).toString();
            label = m.value(QStringLiteral("label")).toString();
            ver = m.value(QStringLiteral("version")).toString();
            break;
        }
    }
    if (exe.isEmpty()) exe = resolvePreferredExecutable(runtimeId);

    const QString id = QStringLiteral("term_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(6));
    TabSession tab;
    tab.id = id;
    tab.title = label;
    tab.runtimeId = runtimeId;
    tab.executable = exe;
    tab.version = ver;
    if (exe.isEmpty()) {
        tab.output = QStringLiteral("[OR Studio Pro] '%1' is not installed on PATH.\nInstall it and sign in with your own credentials.\n").arg(label);
    } else {
        tab.output = QStringLiteral("[OR Studio Pro] Session ready: %1 %2\nExecutable: %3\nWorking Dir: %4\n")
                         .arg(label, ver.isEmpty() ? QString() : QStringLiteral("(%1)").arg(ver), exe, m_workingDir);
        if (!m_bridgeUrl.isEmpty()) {
            tab.output += QStringLiteral("Control API Bridge: %1 (env: ORSTUDIO_API_URL, ORSTUDIO_API_TOKEN)\n").arg(m_bridgeUrl);
        }
        if (runtimeId != QStringLiteral("powershell")) {
            tab.output += QStringLiteral("Tip: Type a prompt below for non-interactive output, or click 'Launch Interactive Window' for the full TUI session.\n\n");
        } else {
            tab.output += QStringLiteral("\n");
        }
    }

    if (!exe.isEmpty() && runtimeId == QStringLiteral("powershell")) {
        auto* proc = new QProcess(this);
        proc->setProcessChannelMode(QProcess::MergedChannels);
        proc->setWorkingDirectory(m_workingDir);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        if (!m_bridgeUrl.isEmpty()) {
            env.insert(QStringLiteral("ORSTUDIO_API_URL"), m_bridgeUrl);
            env.insert(QStringLiteral("ORSTUDIO_API_TOKEN"), m_bridgeToken);
        }
        proc->setProcessEnvironment(env);
        connect(proc, &QProcess::readyReadStandardOutput, this, [this, id, proc]() {
            appendOutput(id, QString::fromLocal8Bit(proc->readAllStandardOutput()));
        });
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, id](int code, QProcess::ExitStatus) {
            for (auto& t : m_tabs) {
                if (t.id == id) { t.running = false; break; }
            }
            appendOutput(id, QStringLiteral("\n[PowerShell exited with code %1]\n").arg(code));
        });
        proc->start(exe, {QStringLiteral("-NoLogo"), QStringLiteral("-NoProfile"), QStringLiteral("-Command"), QStringLiteral("-")});
        tab.running = proc->waitForStarted(2500);
        tab.process = proc;
    }

    m_tabs.append(tab);
    m_activeIndex = static_cast<int>(m_tabs.size()) - 1;
    emit tabsChanged();
    Logger::info(QStringLiteral("agent.term"), QStringLiteral("Created tab %1 (%2 -> %3)").arg(id, runtimeId, exe));
    return id;
}

bool AgentTerminalManager::launchInteractiveConsole(const QString& runtimeId) {
    const QString exe = resolvePreferredExecutable(runtimeId);
    if (exe.isEmpty()) return false;

    QString nativeDir = QDir::toNativeSeparators(m_workingDir);
    const QString nativeExe = QDir::toNativeSeparators(exe);

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!m_bridgeUrl.isEmpty()) {
        env.insert(QStringLiteral("ORSTUDIO_API_URL"), m_bridgeUrl);
        env.insert(QStringLiteral("ORSTUDIO_API_TOKEN"), m_bridgeToken);
    }

#ifdef Q_OS_WIN
    QString cmdLine;
    if (exe.endsWith(QStringLiteral(".cmd"), Qt::CaseInsensitive) || exe.endsWith(QStringLiteral(".bat"), Qt::CaseInsensitive)) {
        cmdLine = QStringLiteral("cmd.exe /k \"\"%1\"%2\"")
                      .arg(nativeExe,
                           runtimeId == QStringLiteral("opencode")
                               ? QStringLiteral(" \"%1\"").arg(nativeDir)
                               : QString());
    } else if (runtimeId == QStringLiteral("powershell")) {
        cmdLine = QStringLiteral("\"%1\" -NoLogo").arg(nativeExe);
    } else {
        cmdLine = QStringLiteral("cmd.exe /k \"%1\"").arg(nativeExe);
    }

    QString envBlock;
    const QStringList envList = env.toStringList();
    for (const QString& kv : envList) {
        envBlock.append(kv);
        envBlock.append(QChar::Null);
    }
    envBlock.append(QChar::Null);

    std::wstring cmdW = cmdLine.toStdWString();
    std::wstring dirW = nativeDir.toStdWString();
    std::wstring envW = envBlock.toStdWString();
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    const QString title = QStringLiteral("OR Studio Pro - %1").arg(runtimeId.toUpper());
    std::wstring titleW = title.toStdWString();
    si.lpTitle = titleW.data();
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(
        nullptr,
        cmdW.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NEW_CONSOLE | CREATE_UNICODE_ENVIRONMENT,
        envW.data(),
        dirW.empty() ? nullptr : dirW.c_str(),
        &si,
        &pi);
    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    Logger::info(QStringLiteral("agent.term"),
                 QStringLiteral("Launched interactive console for %1 (ok=%2, dir=%3)").arg(runtimeId).arg(ok != FALSE).arg(nativeDir));
    return ok != FALSE;
#else
    return false;
#endif
}

void AgentTerminalManager::closeTab(const QString& tabId) {
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (m_tabs[i].id != tabId) continue;
        if (m_tabs[i].process) {
            m_tabs[i].process->disconnect(this);
            if (m_tabs[i].process->state() != QProcess::NotRunning) {
                m_tabs[i].process->kill();
                m_tabs[i].process->waitForFinished(500);
            }
            delete m_tabs[i].process;
        }
        m_tabs.removeAt(i);
        m_activeIndex = m_tabs.isEmpty() ? -1 : std::min(m_activeIndex, static_cast<int>(m_tabs.size()) - 1);
        emit tabsChanged();
        return;
    }
}

bool AgentTerminalManager::sendInput(const QString& tabId, const QString& line) {
    const QString trimmed = line.trimmed();
    if (trimmed.isEmpty()) return false;
    m_history.prepend(trimmed);
    while (m_history.size() > 50) m_history.removeLast();
    emit historyChanged();

    for (auto& t : m_tabs) {
        if (t.id != tabId) continue;
        appendOutput(tabId, QStringLiteral("> %1\n").arg(trimmed));
        if (t.executable.isEmpty()) {
            appendOutput(tabId, QStringLiteral("[Error] Executable not found on PATH.\n"));
            return false;
        }

        // Interactive PowerShell writes straight to stdin
        if (t.runtimeId == QStringLiteral("powershell") && t.process && t.process->state() == QProcess::Running) {
            t.process->write((trimmed + QStringLiteral("\r\n")).toUtf8());
            return true;
        }

        if (t.process) {
            t.process->disconnect(this);
            t.process->kill();
            t.process->deleteLater();
            t.process = nullptr;
        }
        auto* proc = new QProcess(this);
        proc->setProcessChannelMode(QProcess::MergedChannels);
        proc->setWorkingDirectory(m_workingDir);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        if (!m_bridgeUrl.isEmpty()) {
            env.insert(QStringLiteral("ORSTUDIO_API_URL"), m_bridgeUrl);
            env.insert(QStringLiteral("ORSTUDIO_API_TOKEN"), m_bridgeToken);
        }
        proc->setProcessEnvironment(env);

        connect(proc, &QProcess::readyReadStandardOutput, this, [this, tabId, proc]() {
            appendOutput(tabId, QString::fromUtf8(proc->readAllStandardOutput()));
        });
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, tabId](int code, QProcess::ExitStatus) {
            for (auto& item : m_tabs) {
                if (item.id == tabId) { item.running = false; break; }
            }
            appendOutput(tabId, QStringLiteral("\n[Finished code=%1]\n").arg(code));
        });

        QString program = t.executable;
        QStringList args;
        if (t.runtimeId == QStringLiteral("claude")) {
            args << QStringLiteral("-p") << trimmed;
        } else if (t.runtimeId == QStringLiteral("codex")) {
            args << QStringLiteral("exec") << trimmed;
        } else if (t.runtimeId == QStringLiteral("opencode")) {
            args << QStringLiteral("run") << trimmed;
        } else if (t.runtimeId == QStringLiteral("gemini")) {
            args << QStringLiteral("-p") << trimmed;
        } else {
            args << trimmed;
        }

        if (program.endsWith(QStringLiteral(".cmd"), Qt::CaseInsensitive) || program.endsWith(QStringLiteral(".bat"), Qt::CaseInsensitive)) {
            QStringList cmdArgs;
            cmdArgs << QStringLiteral("/c") << QDir::toNativeSeparators(program);
            cmdArgs.append(args);
            program = QStringLiteral("cmd.exe");
            args = cmdArgs;
        }

        proc->start(program, args);
        t.process = proc;
        t.running = true;
        emit tabsChanged();
        return true;
    }
    return false;
}

void AgentTerminalManager::cancelTab(const QString& tabId) {
    for (auto& t : m_tabs) {
        if (t.id == tabId && t.process && t.process->state() != QProcess::NotRunning) {
            t.process->kill();
            t.running = false;
            appendOutput(tabId, QStringLiteral("\n[Cancelled by user]\n"));
            return;
        }
    }
}

void AgentTerminalManager::clearTabOutput(const QString& tabId) {
    for (auto& t : m_tabs) {
        if (t.id == tabId) {
            t.output.clear();
            emit tabsChanged();
            return;
        }
    }
}

} // namespace orstudio
