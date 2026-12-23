#pragma once

#include <QHash>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace orstudio {

class AgentTerminalManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList detectedRuntimes READ detectedRuntimes CONSTANT)
    Q_PROPERTY(QVariantList tabs READ tabsVariant NOTIFY tabsChanged)
    Q_PROPERTY(int activeTabIndex READ activeTabIndex WRITE setActiveTabIndex NOTIFY tabsChanged)
    Q_PROPERTY(QStringList commandHistory READ commandHistory NOTIFY historyChanged)

public:
    explicit AgentTerminalManager(QObject* parent = nullptr);
    ~AgentTerminalManager() override;

    QVariantList detectedRuntimes() const { return m_runtimes; }
    QVariantList tabsVariant() const;
    int activeTabIndex() const { return m_activeIndex; }
    void setActiveTabIndex(int idx);
    QStringList commandHistory() const { return m_history; }

    Q_INVOKABLE QString createTab(const QString& runtimeId = QStringLiteral("powershell"));
    Q_INVOKABLE void closeTab(const QString& tabId);
    Q_INVOKABLE bool sendInput(const QString& tabId, const QString& line);
    Q_INVOKABLE void cancelTab(const QString& tabId);
    Q_INVOKABLE void clearTabOutput(const QString& tabId);

signals:
    void tabsChanged();
    void historyChanged();

private:
    struct TabSession {
        QString id;
        QString title;
        QString runtimeId;
        QString executable;
        QString output;
        bool running = false;
        QProcess* process = nullptr;
    };

    void probeRuntimes();
    void appendOutput(const QString& tabId, const QString& chunk);

    QVariantList m_runtimes;
    QList<TabSession> m_tabs;
    int m_activeIndex = -1;
    QStringList m_history;
};

} // namespace orstudio
