#include "agent/AgentTerminalManager.h"
#include "core/Logger.h"

#include <QDir>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace orstudio {

AgentTerminalManager::AgentTerminalManager(QObject* parent) : QObject(parent) {
    probeRuntimes();
}

AgentTerminalManager::~AgentTerminalManager() {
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

void AgentTerminalManager::probeRuntimes() {
    const QList<QPair<QString, QString>> candidates = {
        {QStringLiteral("opencode"), QStringLiteral("OpenCode CLI")},
        {QStringLiteral("claude"), QStringLiteral("Claude Code")},
        {QStringLiteral("gemini"), QStringLiteral("Gemini CLI")},
        {QStringLiteral("codex"), QStringLiteral("Codex CLI")},
        {QStringLiteral("agy"), QStringLiteral("Antigravity CLI")},
        {QStringLiteral("powershell"), QStringLiteral("PowerShell")}
    };
    for (const auto& [id, label] : candidates) {
        const QString exe = QStandardPaths::findExecutable(id);
        m_runtimes.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("label"), label},
            {QStringLiteral("path"), exe},
            {QStringLiteral("available"), !exe.isEmpty()}
        });
    }
}

QVariantList AgentTerminalManager::tabsVariant() const {
    QVariantList out;
    for (const auto& t : m_tabs) {
        out.append(QVariantMap{
            {QStringLiteral("id"), t.id},
            {QStringLiteral("title"), t.title},
            {QStringLiteral("runtimeId"), t.runtimeId},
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
    for (const auto& v : m_runtimes) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == runtimeId) {
            exe = m.value(QStringLiteral("path")).toString();
            label = m.value(QStringLiteral("label")).toString();
            break;
        }
    }
    if (exe.isEmpty()) exe = QStandardPaths::findExecutable(runtimeId);

    const QString id = QStringLiteral("term_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(6));
    TabSession tab;
    tab.id = id;
    tab.title = label;
    tab.runtimeId = runtimeId;
    tab.executable = exe;
    tab.output = exe.isEmpty()
                     ? QStringLiteral("[OR Studio Pro] '%1' is not installed on PATH. Install it and use your own login/auth.\n").arg(label)
                     : QStringLiteral("[OR Studio Pro] Session ready: %1 (%2)\n").arg(label, exe);

    if (!exe.isEmpty() && runtimeId == QStringLiteral("powershell")) {
        auto* proc = new QProcess(this);
        proc->setProcessChannelMode(QProcess::MergedChannels);
        proc->setWorkingDirectory(QDir::currentPath());
        connect(proc, &QProcess::readyReadStandardOutput, this, [this, id, proc]() {
            appendOutput(id, QString::fromLocal8Bit(proc->readAllStandardOutput()));
        });
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, id](int code, QProcess::ExitStatus) {
            for (auto& t : m_tabs) {
                if (t.id == id) { t.running = false; break; }
            }
            appendOutput(id, QStringLiteral("\n[Process exited with code %1]\n").arg(code));
        });
        proc->start(exe, {QStringLiteral("-NoLogo"), QStringLiteral("-NoProfile")});
        tab.running = proc->waitForStarted(2000);
        tab.process = proc;
    }

    m_tabs.append(tab);
    m_activeIndex = static_cast<int>(m_tabs.size()) - 1;
    emit tabsChanged();
    Logger::info(QStringLiteral("agent.term"), QStringLiteral("Created tab %1 (%2)").arg(id, runtimeId));
    return id;
}

void AgentTerminalManager::closeTab(const QString& tabId) {
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (m_tabs[i].id != tabId) continue;
        if (m_tabs[i].process) {
            m_tabs[i].process->kill();
            m_tabs[i].process->waitForFinished(500);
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

        // Interactive PowerShell writes straight to stdin; AI CLIs run one-shot non-blocking prompt calls.
        if (t.runtimeId == QStringLiteral("powershell") && t.process && t.process->state() == QProcess::Running) {
            t.process->write((trimmed + QStringLiteral("\n")).toUtf8());
            return true;
        }

        if (t.process) {
            t.process->kill();
            t.process->deleteLater();
            t.process = nullptr;
        }
        auto* proc = new QProcess(this);
        proc->setProcessChannelMode(QProcess::MergedChannels);
        proc->setWorkingDirectory(QDir::currentPath());
        connect(proc, &QProcess::readyReadStandardOutput, this, [this, tabId, proc]() {
            appendOutput(tabId, QString::fromUtf8(proc->readAllStandardOutput()));
        });
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, tabId](int code, QProcess::ExitStatus) {
            for (auto& item : m_tabs) {
                if (item.id == tabId) { item.running = false; break; }
            }
            appendOutput(tabId, QStringLiteral("\n[Finished code=%1]\n").arg(code));
        });

        QStringList args;
        if (t.runtimeId == QStringLiteral("claude")) args << QStringLiteral("-p") << trimmed;
        else if (t.runtimeId == QStringLiteral("gemini")) args << QStringLiteral("-p") << trimmed;
        else args << trimmed;

        proc->start(t.executable, args);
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
