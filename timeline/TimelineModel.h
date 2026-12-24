#pragma once

#include "core/CommandStack.h"
#include "timeline/TimelineTypes.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

class TimelineModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList tracks READ tracksVariant NOTIFY timelineChanged)
    Q_PROPERTY(QVariantList markers READ markersVariant NOTIFY timelineChanged)
    Q_PROPERTY(qlonglong playheadTicks READ playheadTicks WRITE setPlayheadTicks NOTIFY playheadChanged)
    Q_PROPERTY(qlonglong durationTicks READ durationTicks NOTIFY timelineChanged)
    Q_PROPERTY(qlonglong inPointTicks READ inPointTicks WRITE setInPointTicks NOTIFY timelineChanged)
    Q_PROPERTY(qlonglong outPointTicks READ outPointTicks WRITE setOutPointTicks NOTIFY timelineChanged)
    Q_PROPERTY(QString selectedClipId READ selectedClipId WRITE setSelectedClipId NOTIFY selectionChanged)
    Q_PROPERTY(QStringList selectedClipIds READ selectedClipIds NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTrackId READ selectedTrackId WRITE setSelectedTrackId NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTransitionId READ selectedTransitionId WRITE setSelectedTransitionId NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedTransition READ selectedTransitionVariant NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedEffectInstanceId READ selectedEffectInstanceId WRITE setSelectedEffectInstanceId NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedEffectInstance READ selectedEffectInstanceVariant NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedClip READ selectedClipVariant NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedClipTrackName READ selectedClipTrackName NOTIFY selectionChanged)
    Q_PROPERTY(int maxTracks READ maxTracks CONSTANT)
    Q_PROPERTY(bool hasCopiedEffects READ hasCopiedEffects NOTIFY selectionChanged)
    Q_PROPERTY(double pixelsPerSecond READ pixelsPerSecond WRITE setPixelsPerSecond NOTIFY viewChanged)
    Q_PROPERTY(bool snappingEnabled READ snappingEnabled WRITE setSnappingEnabled NOTIFY viewChanged)
    Q_PROPERTY(bool rippleEnabled READ rippleEnabled WRITE setRippleEnabled NOTIFY viewChanged)
    Q_PROPERTY(bool linkEnabled READ linkEnabled WRITE setLinkEnabled NOTIFY viewChanged)
    Q_PROPERTY(QString activeTool READ activeTool WRITE setActiveTool NOTIFY viewChanged)
    Q_PROPERTY(QString coverPath READ coverPath WRITE setCoverPath NOTIFY timelineChanged)
    Q_PROPERTY(int fpsNum READ fpsNum WRITE setFpsNum NOTIFY timelineChanged)
    Q_PROPERTY(int fpsDen READ fpsDen WRITE setFpsDen NOTIFY timelineChanged)
    Q_PROPERTY(QString playheadTimecode READ playheadTimecode NOTIFY playheadChanged)
    Q_PROPERTY(QString durationTimecode READ durationTimecode NOTIFY timelineChanged)
    Q_PROPERTY(QString playheadShort READ playheadShort NOTIFY playheadChanged)
    Q_PROPERTY(QString durationShort READ durationShort NOTIFY timelineChanged)
    Q_PROPERTY(int trackCount READ trackCount NOTIFY timelineChanged)
    Q_PROPERTY(bool hasCopiedKeyframes READ hasCopiedKeyframes NOTIFY selectionChanged)

public:
    explicit TimelineModel(CommandStack* commandStack, QObject* parent = nullptr);

    void resetToDefaultLayout();
    QJsonObject toJson() const;
    void loadFromJson(const QJsonObject& obj);

    QVariantList tracksVariant() const;
    QVariantList markersVariant() const;
    QList<TrackItem>& rawTracks() { return m_tracks; }
    const QList<TrackItem>& rawTracks() const { return m_tracks; }
    const QList<MarkerItem>& rawMarkers() const { return m_markers; }

    qlonglong playheadTicks() const { return static_cast<qlonglong>(m_playheadTicks); }
    void setPlayheadTicks(qlonglong ticks);
    qlonglong durationTicks() const;
    qlonglong inPointTicks() const { return static_cast<qlonglong>(m_inPointTicks); }
    void setInPointTicks(qlonglong ticks);
    qlonglong outPointTicks() const { return static_cast<qlonglong>(m_outPointTicks); }
    void setOutPointTicks(qlonglong ticks);
    static constexpr int kMaxTracks = 20;
    int maxTracks() const { return kMaxTracks; }
    int trackCount() const { return m_tracks.size(); }

    QString selectedClipId() const { return m_selectedClipId; }
    void setSelectedClipId(const QString& id);
    QStringList selectedClipIds() const { return m_selectedClipIds; }
    QString selectedTrackId() const { return m_selectedTrackId; }
    void setSelectedTrackId(const QString& id);
    QString selectedTransitionId() const { return m_selectedTransitionId; }
    void setSelectedTransitionId(const QString& id);
    QVariantMap selectedTransitionVariant() const;
    QString selectedEffectInstanceId() const { return m_selectedEffectInstanceId; }
    void setSelectedEffectInstanceId(const QString& id);
    QVariantMap selectedEffectInstanceVariant() const;
    QVariantMap selectedClipVariant() const;
    QString selectedClipTrackName() const;
    bool hasCopiedKeyframes() const { return !m_copiedKeyframes.isEmpty(); }
    bool hasCopiedEffects() const { return !m_copiedEffects.isEmpty(); }

    double pixelsPerSecond() const { return m_pixelsPerSecond; }
    void setPixelsPerSecond(double pps);
    bool snappingEnabled() const { return m_snappingEnabled; }
    void setSnappingEnabled(bool enabled);
    bool rippleEnabled() const { return m_rippleEnabled; }
    void setRippleEnabled(bool enabled);
    bool linkEnabled() const { return m_linkEnabled; }
    void setLinkEnabled(bool enabled);
    QString activeTool() const { return m_activeTool; }
    void setActiveTool(const QString& tool);
    QString coverPath() const { return m_coverPath; }
    void setCoverPath(const QString& path);
    int fpsNum() const { return m_fpsNum; }
    void setFpsNum(int num);
    int fpsDen() const { return m_fpsDen; }
    void setFpsDen(int den);

    QString playheadTimecode() const;
    QString durationTimecode() const;
    QString playheadShort() const;
    QString durationShort() const;

    // Track operations (max 20 tracks)
    Q_INVOKABLE QString addTrack(const QString& kindStr, const QString& name = QString());
    Q_INVOKABLE QString addTrackRelative(const QString& anchorTrackId, const QString& kindStr,
                                         bool above, const QString& name = QString());
    Q_INVOKABLE bool renameTrack(const QString& trackId, const QString& newName);
    Q_INVOKABLE QString findOrCreateCompatibleTrack(const QString& clipKind, qlonglong startTicks,
                                                    qlonglong durationTicks,
                                                    const QString& preferredTrackId = QString());
    Q_INVOKABLE bool removeTrack(const QString& trackId);
    Q_INVOKABLE void toggleTrackLocked(const QString& trackId);
    Q_INVOKABLE void toggleTrackVisible(const QString& trackId);
    Q_INVOKABLE void toggleTrackMuted(const QString& trackId);
    Q_INVOKABLE void toggleTrackSolo(const QString& trackId);
    Q_INVOKABLE void toggleTrackSyncLocked(const QString& trackId);
    Q_INVOKABLE void setTrackVolume(const QString& trackId, double volume);
    Q_INVOKABLE void setTrackPan(const QString& trackId, double pan);

    // Selection
    Q_INVOKABLE void selectClip(const QString& clipId, bool additive = false);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE bool isClipSelected(const QString& clipId) const;

    // Clip editing (undoable via CommandStack)
    Q_INVOKABLE QString addClip(const QString& trackId, const QVariantMap& clipData);
    Q_INVOKABLE bool moveClip(const QString& clipId, qlonglong newStartTicks, bool applySnap = true);
    Q_INVOKABLE bool moveClipToTrack(const QString& clipId, const QString& targetTrackId,
                                     qlonglong newStartTicks, bool applySnap = true);
    Q_INVOKABLE bool trimClipLeft(const QString& clipId, qlonglong newStartTicks);
    Q_INVOKABLE bool trimClipRight(const QString& clipId, qlonglong newDurationTicks);
    Q_INVOKABLE bool rollEdit(const QString& leftClipId, const QString& rightClipId, qlonglong newCutTicks);
    Q_INVOKABLE bool slipClip(const QString& clipId, qlonglong deltaSourceTicks);
    Q_INVOKABLE bool slideClip(const QString& clipId, qlonglong newStartTicks);
    Q_INVOKABLE bool rateStretchClip(const QString& clipId, qlonglong newDurationTicks);
    Q_INVOKABLE bool splitClipAtPlayhead(const QString& clipId = QString());
    Q_INVOKABLE bool splitClipAtTicks(const QString& clipId, qlonglong splitTicks);
    Q_INVOKABLE bool deleteSelectedClip(bool ripple = false);
    Q_INVOKABLE QStringList duplicateSelectedClips();
    Q_INVOKABLE bool replaceClipMedia(const QString& clipId, const QVariantMap& mediaItem);
    Q_INVOKABLE QString addStyledTextAtPlayhead(const QString& title, const QVariantMap& tmpl = QVariantMap{});
    Q_INVOKABLE bool updateClipProperty(const QString& clipId, const QString& key, const QVariant& value);

    // Effects stack & color reset
    Q_INVOKABLE bool addEffectToClip(const QString& clipId, const QVariantMap& effectInstance);
    Q_INVOKABLE bool removeEffectFromClip(const QString& clipId, const QString& instanceId);
    Q_INVOKABLE bool toggleEffectEnabled(const QString& clipId, const QString& instanceId);
    Q_INVOKABLE bool moveEffectInStack(const QString& clipId, const QString& instanceId, int delta);
    Q_INVOKABLE bool updateEffectParam(const QString& clipId, const QString& instanceId,
                                       const QString& paramKey, double value);
    Q_INVOKABLE void selectEffectOnClip(const QString& clipId, const QString& instanceId);
    Q_INVOKABLE int copySelectedClipEffects();
    Q_INVOKABLE int pasteEffectsToSelectedClip();
    Q_INVOKABLE bool resetClipEffects(const QString& clipId);
    Q_INVOKABLE bool resetClipColor(const QString& clipId);

    // Group / Link / Compound
    Q_INVOKABLE QString groupSelectedClips();
    Q_INVOKABLE void ungroupSelectedClips();
    Q_INVOKABLE bool linkClips(const QString& clipIdA, const QString& clipIdB);
    Q_INVOKABLE void unlinkClip(const QString& clipId);
    Q_INVOKABLE QString createCompoundClipFromSelection(const QString& name = QString());
    Q_INVOKABLE bool expandCompoundClip(const QString& clipId);

    // Markers & Range
    Q_INVOKABLE QString addMarkerAtPlayhead(const QString& label = QString());
    Q_INVOKABLE bool removeMarker(const QString& markerId);
    Q_INVOKABLE void setInPointAtPlayhead();
    Q_INVOKABLE void setOutPointAtPlayhead();
    Q_INVOKABLE void clearInOutRange();

    // Transitions
    Q_INVOKABLE QString addTransitionAtSelectedCut(const QString& type = QStringLiteral("cross_dissolve"),
                                                   const QString& label = QStringLiteral("Cross Dissolve"),
                                                   double durationSec = 1.0);
    Q_INVOKABLE QString addDissolveAtSelectedCut();
    Q_INVOKABLE bool moveTransition(const QString& transitionId, qlonglong newStartTicks);
    Q_INVOKABLE bool resizeTransition(const QString& transitionId, qlonglong newStartTicks, qlonglong newDurationTicks);
    Q_INVOKABLE bool replaceTransition(const QString& transitionId, const QString& newType, const QString& newLabel);
    Q_INVOKABLE bool updateTransitionProperty(const QString& transitionId, const QString& key, const QVariant& value);
    Q_INVOKABLE bool toggleTransitionEnabled(const QString& transitionId);
    Q_INVOKABLE bool removeTransition(const QString& transitionId);

    // Keyframe engine
    Q_INVOKABLE QString addOrUpdateKeyframe(const QString& clipId, const QString& property,
                                            qlonglong relTimeTicks, double value,
                                            const QString& easing = QStringLiteral("linear"));
    Q_INVOKABLE bool removeKeyframe(const QString& clipId, const QString& keyframeId);
    Q_INVOKABLE bool setKeyframeEasing(const QString& clipId, const QString& keyframeId,
                                       const QString& easing);
    Q_INVOKABLE int copySelectedClipKeyframes(const QString& property = QString());
    Q_INVOKABLE int pasteKeyframesToSelectedClip(const QString& propertyOverride = QString());
    Q_INVOKABLE double evaluatePropertyAt(const QString& clipId, const QString& property,
                                          qlonglong timelineTicks) const;
    static double applyEasing(const QString& easing, double t,
                              double x1 = 0.42, double y1 = 0.0, double x2 = 0.58, double y2 = 1.0);

    // Transport helpers & formatting
    Q_INVOKABLE void stepFrames(int deltaFrames);
    Q_INVOKABLE QString formatTicksShort(qlonglong ticks) const;
    Q_INVOKABLE QString formatTicksTimecode(qlonglong ticks) const;
    Q_INVOKABLE qlonglong snapTicks(qlonglong candidateTicks, const QString& ignoreClipId = QString()) const;
    Q_INVOKABLE QVariantMap findClip(const QString& clipId) const;
    Q_INVOKABLE QString firstTrackIdByKind(const QString& kindStr) const;

    // Internal mutation helper used by undo commands
    void replaceState(const QList<TrackItem>& tracks, const QList<MarkerItem>& markers,
                      const QString& selectedClipId);

signals:
    void timelineChanged();
    void playheadChanged();
    void selectionChanged();
    void viewChanged();

private:
    void pushSnapshotCommand(const QString& label, const QList<TrackItem>& beforeTracks,
                             const QList<MarkerItem>& beforeMarkers, const QString& beforeSel,
                             const QList<TrackItem>& afterTracks,
                             const QList<MarkerItem>& afterMarkers, const QString& afterSel);
    QStringList expandLinkedAndGrouped(const QList<TrackItem>& tracks, const QStringList& seedIds) const;
    ClipItem* findClipMutable(const QString& clipId, TrackItem** outTrack = nullptr);
    const ClipItem* findClipConst(const QString& clipId, const TrackItem** outTrack = nullptr) const;

    CommandStack* m_stack = nullptr;
    QList<TrackItem> m_tracks;
    QList<MarkerItem> m_markers;
    int64_t m_playheadTicks = 0;
    int64_t m_inPointTicks = -1;
    int64_t m_outPointTicks = -1;
    QString m_selectedClipId;
    QStringList m_selectedClipIds;
    QString m_selectedTrackId;
    QString m_selectedTransitionId;
    QString m_selectedEffectInstanceId;
    double m_pixelsPerSecond = 110.0;
    bool m_snappingEnabled = true;
    bool m_rippleEnabled = false;
    bool m_linkEnabled = true;
    QString m_activeTool = QStringLiteral("select");
    QString m_coverPath;
    int m_fpsNum = 30;
    int m_fpsDen = 1;
    QList<KeyframeItem> m_copiedKeyframes;
    QJsonArray m_copiedEffects;
};

} // namespace orstudio
