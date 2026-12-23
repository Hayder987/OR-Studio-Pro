#include "agent/AppControlApi.h"
#include "core/Logger.h"
#include "core/RationalTime.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <cmath>

namespace orstudio {

AppControlApi::AppControlApi(CommandStack* stack, ProjectModel* project, TimelineModel* timeline,
                             MediaManager* media, PlaybackController* playback,
                             EffectRegistry* effects, AiAnalyzer* ai, QObject* parent)
    : QObject(parent)
    , m_stack(stack)
    , m_project(project)
    , m_timeline(timeline)
    , m_media(media)
    , m_playback(playback)
    , m_effects(effects)
    , m_ai(ai) {}

QVariantList AppControlApi::supportedActions() const {
    return {
        QStringLiteral("get_state"),
        QStringLiteral("seek"),
        QStringLiteral("play"),
        QStringLiteral("pause"),
        QStringLiteral("stop"),
        QStringLiteral("add_text_clip"),
        QStringLiteral("add_marker"),
        QStringLiteral("split_at_playhead"),
        QStringLiteral("set_clip_property"),
        QStringLiteral("add_effect"),
        QStringLiteral("add_transition"),
        QStringLiteral("extract_audio"),
        QStringLiteral("undo"),
        QStringLiteral("redo"),
        QStringLiteral("save_project"),
        QStringLiteral("detect_scenes"),
        QStringLiteral("detect_silence"),
        QStringLiteral("voice_cleanup"),
        QStringLiteral("delete_clip"),
        QStringLiteral("reset_effects")
    };
}

void AppControlApi::recordAudit(const QString& action, bool ok, const QString& summary) {
    m_auditLog.prepend(QVariantMap{
        {QStringLiteral("time"), QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))},
        {QStringLiteral("action"), action},
        {QStringLiteral("ok"), ok},
        {QStringLiteral("summary"), summary}
    });
    while (m_auditLog.size() > 60) m_auditLog.removeLast();
    emit auditLogChanged();
}

void AppControlApi::clearAuditLog() {
    m_auditLog.clear();
    emit auditLogChanged();
}

QString AppControlApi::executeJson(const QString& jsonText, bool allowDestructive) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        const QString msg = QStringLiteral("Invalid JSON command: %1").arg(err.errorString());
        recordAudit(QStringLiteral("parse"), false, msg);
        return QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}}).toJson(QJsonDocument::Compact));
    }

    const QJsonObject cmd = doc.object();
    const QString action = cmd.value(QStringLiteral("action")).toString().trimmed();
    const QJsonObject args = cmd.value(QStringLiteral("args")).toObject();
    if (action.isEmpty()) {
        const QString msg = QStringLiteral("Missing required field: 'action'");
        recordAudit(QStringLiteral("validate"), false, msg);
        return QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}}).toJson(QJsonDocument::Compact));
    }

    static const QSet<QString> kDestructive = {QStringLiteral("delete_clip"), QStringLiteral("reset_effects")};
    if (kDestructive.contains(action) && !allowDestructive) {
        const QString msg = QStringLiteral("Confirmation required before executing destructive action '%1'").arg(action);
        recordAudit(action, false, msg);
        return QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("ok"), false},
            {QStringLiteral("requiresConfirmation"), true},
            {QStringLiteral("action"), action},
            {QStringLiteral("error"), msg}
        }).toJson(QJsonDocument::Compact));
    }

    QJsonObject resp{{QStringLiteral("action"), action}};
    bool ok = false;
    QString msg;

    if (action == QStringLiteral("get_state")) {
        ok = true;
        QJsonObject st;
        if (m_project) {
            st.insert(QStringLiteral("projectName"), m_project->projectName());
            st.insert(QStringLiteral("width"), m_project->width());
            st.insert(QStringLiteral("height"), m_project->height());
            st.insert(QStringLiteral("mediaCount"), m_project->mediaItemsVariant().size());
        }
        if (m_timeline) {
            st.insert(QStringLiteral("playheadSec"), static_cast<double>(m_timeline->playheadTicks()) / RationalTime::kTicksPerSecond);
            st.insert(QStringLiteral("durationSec"), static_cast<double>(m_timeline->durationTicks()) / RationalTime::kTicksPerSecond);
            st.insert(QStringLiteral("trackCount"), m_timeline->trackCount());
            st.insert(QStringLiteral("selectedClipId"), m_timeline->selectedClipId());
        }
        resp.insert(QStringLiteral("state"), st);
        msg = QStringLiteral("State retrieved");
    } else if (action == QStringLiteral("seek") && m_playback) {
        const double sec = args.value(QStringLiteral("seconds")).toDouble(0.0);
        m_playback->seekTicks(static_cast<qlonglong>(std::llround(sec * RationalTime::kTicksPerSecond)));
        ok = true; msg = QStringLiteral("Seeked to %1s").arg(sec, 0, 'f', 2);
    } else if (action == QStringLiteral("play") && m_playback) {
        m_playback->play(); ok = true; msg = QStringLiteral("Playback started");
    } else if (action == QStringLiteral("pause") && m_playback) {
        m_playback->pause(); ok = true; msg = QStringLiteral("Playback paused");
    } else if (action == QStringLiteral("stop") && m_playback) {
        m_playback->stop(); ok = true; msg = QStringLiteral("Playback stopped");
    } else if (action == QStringLiteral("add_text_clip") && m_timeline) {
        const QString text = args.value(QStringLiteral("text")).toString(QStringLiteral("AI Title"));
        const double stSec = args.value(QStringLiteral("startSec")).toDouble(static_cast<double>(m_timeline->playheadTicks()) / RationalTime::kTicksPerSecond);
        const double dSec = args.value(QStringLiteral("durationSec")).toDouble(3.0);
        const QString trk = m_timeline->firstTrackIdByKind(QStringLiteral("text"));
        const QString id = m_timeline->addClip(trk, {
            {QStringLiteral("name"), text},
            {QStringLiteral("kind"), QStringLiteral("text")},
            {QStringLiteral("textContent"), text},
            {QStringLiteral("startTicks"), static_cast<qlonglong>(std::llround(stSec * RationalTime::kTicksPerSecond))},
            {QStringLiteral("durationTicks"), static_cast<qlonglong>(std::llround(dSec * RationalTime::kTicksPerSecond))}
        });
        ok = !id.isEmpty(); msg = ok ? QStringLiteral("Added text clip %1").arg(id) : QStringLiteral("Failed to add text clip");
        resp.insert(QStringLiteral("clipId"), id);
    } else if (action == QStringLiteral("add_marker") && m_timeline) {
        const QString label = args.value(QStringLiteral("label")).toString(QStringLiteral("AI Marker"));
        const qlonglong old = m_timeline->playheadTicks();
        if (args.contains(QStringLiteral("positionSec"))) {
            m_timeline->setPlayheadTicks(static_cast<qlonglong>(std::llround(args.value(QStringLiteral("positionSec")).toDouble() * RationalTime::kTicksPerSecond)));
        }
        const QString id = m_timeline->addMarkerAtPlayhead(label);
        if (args.contains(QStringLiteral("positionSec"))) m_timeline->setPlayheadTicks(old);
        ok = !id.isEmpty(); msg = ok ? QStringLiteral("Added marker '%1'").arg(label) : QStringLiteral("Marker failed");
    } else if (action == QStringLiteral("split_at_playhead") && m_timeline) {
        ok = m_timeline->splitClipAtPlayhead(args.value(QStringLiteral("clipId")).toString());
        msg = ok ? QStringLiteral("Split clip at playhead") : QStringLiteral("No clip under playhead to split");
    } else if (action == QStringLiteral("set_clip_property") && m_timeline) {
        const QString cid = args.value(QStringLiteral("clipId")).toString(m_timeline->selectedClipId());
        const QString key = args.value(QStringLiteral("key")).toString();
        ok = m_timeline->updateClipProperty(cid, key, args.value(QStringLiteral("value")).toVariant());
        msg = ok ? QStringLiteral("Updated %1 on %2").arg(key, cid) : QStringLiteral("Property update rejected");
    } else if (action == QStringLiteral("add_effect") && m_timeline && m_effects) {
        const QString cid = args.value(QStringLiteral("clipId")).toString(m_timeline->selectedClipId());
        const QString fxId = args.value(QStringLiteral("effectId")).toString();
        const QVariantMap inst = m_effects->defaultEffectInstanceVariant(fxId);
        ok = !inst.isEmpty() && m_timeline->addEffectToClip(cid, inst);
        msg = ok ? QStringLiteral("Added effect '%1'").arg(fxId) : QStringLiteral("Unknown effect or invalid clip");
    } else if (action == QStringLiteral("add_transition") && m_timeline) {
        const QString tType = args.value(QStringLiteral("type")).toString(QStringLiteral("dissolve"));
        const QString lbl = args.value(QStringLiteral("label")).toString(QStringLiteral("Cross Dissolve"));
        const double dur = args.value(QStringLiteral("durationSec")).toDouble(1.0);
        ok = !m_timeline->addTransitionAtSelectedCut(tType, lbl, dur).isEmpty();
        msg = ok ? QStringLiteral("Applied transition '%1'").arg(tType) : QStringLiteral("Select a clip before adding transition");
    } else if (action == QStringLiteral("extract_audio") && m_media) {
        ok = m_media->extractAudioFromSelectedClip();
        msg = ok ? QStringLiteral("Extracted audio started") : QStringLiteral("Select a video clip with audio first");
    } else if (action == QStringLiteral("undo") && m_stack) {
        m_stack->undo(); ok = true; msg = QStringLiteral("Undo executed");
    } else if (action == QStringLiteral("redo") && m_stack) {
        m_stack->redo(); ok = true; msg = QStringLiteral("Redo executed");
    } else if (action == QStringLiteral("save_project") && m_project) {
        ok = m_project->saveProject(); msg = ok ? QStringLiteral("Project saved") : QStringLiteral("Save requires project path");
    } else if (action == QStringLiteral("detect_scenes") && m_ai && m_timeline) {
        const QString cid = args.value(QStringLiteral("clipId")).toString(m_timeline->selectedClipId());
        ok = m_ai->detectScenesIntoMarkers(cid, args.value(QStringLiteral("threshold")).toDouble(0.30));
        msg = ok ? QStringLiteral("Scene detection started") : QStringLiteral("Select a video clip first");
    } else if (action == QStringLiteral("detect_silence") && m_ai && m_timeline) {
        const QString cid = args.value(QStringLiteral("clipId")).toString(m_timeline->selectedClipId());
        ok = m_ai->detectSilenceIntoMarkers(cid, args.value(QStringLiteral("noiseDb")).toDouble(-35.0));
        msg = ok ? QStringLiteral("Silence detection started") : QStringLiteral("Select an audio/video clip first");
    } else if (action == QStringLiteral("voice_cleanup") && m_ai && m_timeline) {
        const QString cid = args.value(QStringLiteral("clipId")).toString(m_timeline->selectedClipId());
        ok = m_ai->applyVoiceCleanupPreset(cid);
        msg = ok ? QStringLiteral("Voice cleanup preset applied") : QStringLiteral("Voice cleanup failed");
    } else if (action == QStringLiteral("delete_clip") && m_timeline) {
        ok = m_timeline->deleteSelectedClip(args.value(QStringLiteral("ripple")).toBool(false));
        msg = ok ? QStringLiteral("Deleted selected clip") : QStringLiteral("No clip selected to delete");
    } else if (action == QStringLiteral("reset_effects") && m_timeline) {
        const QString cid = args.value(QStringLiteral("clipId")).toString(m_timeline->selectedClipId());
        ok = m_timeline->resetClipEffects(cid);
        msg = ok ? QStringLiteral("Reset clip effect stack") : QStringLiteral("No effects to reset");
    } else {
        msg = QStringLiteral("Unsupported action: '%1'").arg(action);
    }

    resp.insert(QStringLiteral("ok"), ok);
    resp.insert(QStringLiteral("message"), msg);
    recordAudit(action, ok, msg);
    Logger::info(QStringLiteral("agent.api"), QStringLiteral("[%1] %2 -> %3").arg(action, ok ? QStringLiteral("OK") : QStringLiteral("FAIL"), msg));
    return QString::fromUtf8(QJsonDocument(resp).toJson(QJsonDocument::Compact));
}

} // namespace orstudio
