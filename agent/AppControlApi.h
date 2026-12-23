#pragma once

#include "ai/AiAnalyzer.h"
#include "core/CommandStack.h"
#include "effects/EffectRegistry.h"
#include "media/MediaManager.h"
#include "playback/PlaybackController.h"
#include "project/ProjectModel.h"
#include "timeline/TimelineModel.h"

#include <QObject>
#include <QString>
#include <QVariantList>

namespace orstudio {

class AppControlApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList auditLog READ auditLog NOTIFY auditLogChanged)
    Q_PROPERTY(QVariantList supportedActions READ supportedActions CONSTANT)

public:
    AppControlApi(CommandStack* stack, ProjectModel* project, TimelineModel* timeline,
                  MediaManager* media, PlaybackController* playback,
                  EffectRegistry* effects, AiAnalyzer* ai, QObject* parent = nullptr);

    QVariantList auditLog() const { return m_auditLog; }
    QVariantList supportedActions() const;

    Q_INVOKABLE QString executeJson(const QString& jsonText, bool allowDestructive = false);
    Q_INVOKABLE void clearAuditLog();

signals:
    void auditLogChanged();

private:
    void recordAudit(const QString& action, bool ok, const QString& summary);

    CommandStack* m_stack = nullptr;
    ProjectModel* m_project = nullptr;
    TimelineModel* m_timeline = nullptr;
    MediaManager* m_media = nullptr;
    PlaybackController* m_playback = nullptr;
    EffectRegistry* m_effects = nullptr;
    AiAnalyzer* m_ai = nullptr;
    QVariantList m_auditLog;
};

} // namespace orstudio
