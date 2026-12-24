#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <cstdint>
#include <memory>
#include <vector>

namespace orstudio {

class IUndoCommand {
public:
    virtual ~IUndoCommand() = default;
    virtual QString label() const = 0;
    virtual void redo() = 0;
    virtual void undo() = 0;
};

class CommandStack : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY stateChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY stateChanged)
    Q_PROPERTY(bool dirty READ isDirty NOTIFY stateChanged)
    Q_PROPERTY(QString undoText READ undoText NOTIFY stateChanged)
    Q_PROPERTY(QString redoText READ redoText NOTIFY stateChanged)
    Q_PROPERTY(int count READ count NOTIFY stateChanged)
    Q_PROPERTY(int index READ index NOTIFY stateChanged)

public:
    explicit CommandStack(QObject* parent = nullptr, int maxDepth = 200);

    void push(std::unique_ptr<IUndoCommand> cmd);

    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE void clear();
    Q_INVOKABLE void markClean();
    Q_INVOKABLE void markDirty();
    Q_INVOKABLE QVariantList historyList() const;

    bool canUndo() const { return m_index > 0; }
    bool canRedo() const { return m_index < static_cast<int>(m_commands.size()); }
    bool isDirty() const { return m_index != m_cleanIndex; }
    int count() const { return static_cast<int>(m_commands.size()); }
    int index() const { return m_index; }
    QString undoText() const;
    QString redoText() const;

signals:
    void stateChanged();

private:
    std::vector<std::unique_ptr<IUndoCommand>> m_commands;
    int m_index = 0;
    int m_cleanIndex = 0;
    int m_maxDepth = 200;
};

} // namespace orstudio
