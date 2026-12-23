#pragma once

#include "core/CommandStack.h"
#include "timeline/TimelineTypes.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

class TimelineModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList tracks READ tracksVariant NOTIFY timelineChanged)
    Q_PROPERTY(QVariantList markers READ markersVariant NOTIFY timelineChanged)
    Q_PROPERTY(qlonglong playheadTicks READ playheadTicks WRITE setPlayheadTicks NOTIFY playheadChanged)
    Q_PROPERTY(qlonglong durationTicks READ durationTicks NOTIFY timelineChanged)
    Q_PROPERTY(QString selectedClipId READ selectedClipId WRITE setSelectedClipId NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTrackId READ selectedTrackId WRITE setSelectedTrackId NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedClip READ selectedClipVariant NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedClipTrackName READ selectedClipTrackName NOTIFY selectionChanged)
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

public:
    explicit TimelineModel(CommandStack* commandStack, QObject* parent = nullptr);

    void resetToDefaultLayout();
    QJsonObject toJson() const;
    void loadFromJson(const QJsonObject& obj);

    QVariantList tracksVariant() const;
    QVariantList markersVariant() const;
    QList<TrackItem>& rawTracks() { return m_tracks; }
    const QList<TrackItem>& rawTracks() const { return m_tracks; }

    qlonglong playheadTicks() const { return static_cast<qlonglong>(m_playheadTicks); }
    void setPlayheadTicks(qlonglong ticks);
    qlonglong durationTicks() const;
    int trackCount() const { return m_tracks.size(); }

    QString selectedClipId() const { return m_selectedClipId; }
    void setSelectedClipId(const QString& id);
    QString selectedTrackId() const { return m_selectedTrackId; }
    void setSelectedTrackId(const QString& id);
    QVariantMap selectedClipVariant() const;
    QString selectedClipTrackName() const;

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

    // QML-invokable editing operations (undoable via CommandStack)
    Q_INVOKABLE QString addTrack(const QString& kindStr, const QString& name = QString());
    Q_INVOKABLE bool removeTrack(const QString& trackId);
    Q_INVOKABLE void toggleTrackLocked(const QString& trackId);
    Q_INVOKABLE void toggleTrackVisible(const QString& trackId);
    Q_INVOKABLE void toggleTrackMuted(const QString& trackId);
    Q_INVOKABLE void toggleTrackSolo(const QString& trackId);

    Q_INVOKABLE QString addClip(const QString& trackId, const QVariantMap& clipData);
    Q_INVOKABLE bool moveClip(const QString& clipId, qlonglong newStartTicks, bool applySnap = true);
    Q_INVOKABLE bool trimClipLeft(const QString& clipId, qlonglong newStartTicks);
    Q_INVOKABLE bool trimClipRight(const QString& clipId, qlonglong newDurationTicks);
    Q_INVOKABLE bool splitClipAtPlayhead(const QString& clipId = QString());
    Q_INVOKABLE bool deleteSelectedClip(bool ripple = false);
    Q_INVOKABLE bool updateClipProperty(const QString& clipId, const QString& key, const QVariant& value);
    Q_INVOKABLE QString addMarkerAtPlayhead(const QString& label = QString());
    Q_INVOKABLE QString addDissolveAtSelectedCut();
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
    ClipItem* findClipMutable(const QString& clipId, TrackItem** outTrack = nullptr);
    const ClipItem* findClipConst(const QString& clipId, const TrackItem** outTrack = nullptr) const;

    CommandStack* m_stack = nullptr;
    QList<TrackItem> m_tracks;
    QList<MarkerItem> m_markers;
    int64_t m_playheadTicks = 0;
    QString m_selectedClipId;
    QString m_selectedTrackId;
    double m_pixelsPerSecond = 110.0;
    bool m_snappingEnabled = true;
    bool m_rippleEnabled = false;
    bool m_linkEnabled = true;
    QString m_activeTool = QStringLiteral("select");
    QString m_coverPath;
    int m_fpsNum = 30;
    int m_fpsDen = 1;
};

} // namespace orstudio
