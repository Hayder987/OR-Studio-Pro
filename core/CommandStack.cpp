#include "core/CommandStack.h"

#include <QVariantMap>

namespace orstudio {

CommandStack::CommandStack(QObject* parent, int maxDepth)
    : QObject(parent)
    , m_maxDepth(std::max(10, maxDepth)) {}

void CommandStack::push(std::unique_ptr<IUndoCommand> cmd) {
    if (!cmd) {
        return;
    }
    if (m_index < static_cast<int>(m_commands.size())) {
        m_commands.erase(m_commands.begin() + m_index, m_commands.end());
        if (m_cleanIndex > m_index) {
            m_cleanIndex = -1;
        }
    }

    cmd->redo();
    m_commands.push_back(std::move(cmd));
    m_index = static_cast<int>(m_commands.size());

    if (static_cast<int>(m_commands.size()) > m_maxDepth) {
        const int overflow = static_cast<int>(m_commands.size()) - m_maxDepth;
        m_commands.erase(m_commands.begin(), m_commands.begin() + overflow);
        m_index -= overflow;
        m_cleanIndex = (m_cleanIndex >= overflow) ? (m_cleanIndex - overflow) : -1;
    }

    emit stateChanged();
}

bool CommandStack::undo() {
    if (!canUndo()) {
        return false;
    }
    --m_index;
    m_commands[static_cast<size_t>(m_index)]->undo();
    emit stateChanged();
    return true;
}

bool CommandStack::redo() {
    if (!canRedo()) {
        return false;
    }
    m_commands[static_cast<size_t>(m_index)]->redo();
    ++m_index;
    emit stateChanged();
    return true;
}

void CommandStack::clear() {
    m_commands.clear();
    m_index = 0;
    m_cleanIndex = 0;
    emit stateChanged();
}

void CommandStack::markClean() {
    if (m_cleanIndex == m_index) {
        return;
    }
    m_cleanIndex = m_index;
    emit stateChanged();
}

void CommandStack::markDirty() {
    if (m_cleanIndex == -1) {
        return;
    }
    m_cleanIndex = -1;
    emit stateChanged();
}

QString CommandStack::undoText() const {
    if (!canUndo()) return {};
    return m_commands[static_cast<size_t>(m_index - 1)]->label();
}

QString CommandStack::redoText() const {
    if (!canRedo()) return {};
    return m_commands[static_cast<size_t>(m_index)]->label();
}

QVariantList CommandStack::historyList() const {
    QVariantList out;
    out.reserve(static_cast<int>(m_commands.size()));
    for (int i = 0; i < static_cast<int>(m_commands.size()); ++i) {
        QVariantMap item;
        item.insert(QStringLiteral("index"), i);
        item.insert(QStringLiteral("label"), m_commands[static_cast<size_t>(i)]->label());
        item.insert(QStringLiteral("applied"), i < m_index);
        out.append(item);
    }
    return out;
}

} // namespace orstudio
