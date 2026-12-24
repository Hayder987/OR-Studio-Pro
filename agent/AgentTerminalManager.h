#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTcpServer>
#include <QVariantList>

namespace orstudio {

class AppControlApi;

class AgentTerminalManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList detectedRuntimes READ detectedRuntimes CONSTANT)
    Q_PROPERTY(QVariantList tabs READ tabsVariant NOTIFY tabsChanged)
    Q_PROPERTY(int activeTabIndex READ activeTabIndex WRITE setActiveTabIndex NOTIFY tabsChanged)
    Q_PROPERTY(QStringList commandHistory READ commandHistory NOTIFY historyChanged)
    Q_PROPERTY(QString workingDirectory READ workingDirectory WRITE setWorkingDirectory NOTIFY contextChanged)
    Q_PROPERTY(QString bridgeUrl READ bridgeUrl NOTIFY bridgeChanged)
    Q_PROPERTY(bool bridgeRunning READ bridgeRunning NOTIFY bridgeChanged)
    Q_PROPERTY(bool bridgeAllowDestructive READ bridgeAllowDestructive WRITE setBridgeAllowDestructive NOTIFY bridgeChanged)

public:
    explicit AgentTerminalManager(QObject* parent = nullptr);
    ~AgentTerminalManager() override;

    void attachControlApi(AppControlApi* api);
    bool startBridge();
    void stopBridge();

    QVariantList detectedRuntimes() const { return m_runtimes; }
    QVariantList tabsVariant() const;
    int activeTabIndex() const { return m_activeIndex; }
    void setActiveTabIndex(int idx);
    QStringList commandHistory() const { return m_history; }
    QString workingDirectory() const { return m_workingDir; }
    void setWorkingDirectory(const QString& dir);
    QString bridgeUrl() const { return m_bridgeUrl; }
    bool bridgeRunning() const { return m_bridgeServer != nullptr && m_bridgeServer->isListening(); }
    bool bridgeAllowDestructive() const { return m_bridgeAllowDestructive; }
    void setBridgeAllowDestructive(bool allow);
    QString bridgeToken() const { return m_bridgeToken; }

    Q_INVOKABLE QString createTab(const QString& runtimeId = QStringLiteral("powershell"));
    Q_INVOKABLE bool launchInteractiveConsole(const QString& runtimeId);
    Q_INVOKABLE void closeTab(const QString& tabId);
    Q_INVOKABLE bool sendInput(const QString& tabId, const QString& line);
    Q_INVOKABLE void cancelTab(const QString& tabId);
    Q_INVOKABLE void clearTabOutput(const QString& tabId);
    Q_INVOKABLE void refreshRuntimes();

signals:
    void tabsChanged();
    void historyChanged();
    void contextChanged();
    void bridgeChanged();

private:
    struct TabSession {
        QString id;
        QString title;
        QString runtimeId;
        QString executable;
        QString version;
        QString output;
        bool running = false;
        QProcess* process = nullptr;
    };

    void probeRuntimes();
    QString resolvePreferredExecutable(const QString& runtimeId) const;
    QString probeVersionString(const QString& exePath) const;
    void appendOutput(const QString& tabId, const QString& chunk);
    void handleBridgeConnection();

    AppControlApi* m_api = nullptr;
    QTcpServer* m_bridgeServer = nullptr;
    QString m_bridgeUrl;
    QString m_bridgeToken;
    bool m_bridgeAllowDestructive = false;

    QVariantList m_runtimes;
    QList<TabSession> m_tabs;
    int m_activeIndex = -1;
    QStringList m_history;
    QString m_workingDir;
};

} // namespace orstudio
