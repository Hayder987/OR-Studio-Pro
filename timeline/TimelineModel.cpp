#include "timeline/TimelineModel.h"
#include "core/RationalTime.h"

#include <QSet>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace orstudio {
namespace {

class TimelineSnapshotCommand final : public IUndoCommand {
public:
    TimelineSnapshotCommand(TimelineModel* model, QString label,
                            QList<TrackItem> beforeTracks, QList<MarkerItem> beforeMarkers, QString beforeSel,
                            QList<TrackItem> afterTracks, QList<MarkerItem> afterMarkers, QString afterSel)
        : m_model(model)
        , m_label(std::move(label))
        , m_beforeTracks(std::move(beforeTracks))
        , m_beforeMarkers(std::move(beforeMarkers))
        , m_beforeSel(std::move(beforeSel))
        , m_afterTracks(std::move(afterTracks))
        , m_afterMarkers(std::move(afterMarkers))
        , m_afterSel(std::move(afterSel)) {}

    QString label() const override { return m_label; }
    void redo() override { m_model->replaceState(m_afterTracks, m_afterMarkers, m_afterSel); }
    void undo() override { m_model->replaceState(m_beforeTracks, m_beforeMarkers, m_beforeSel); }

private:
    TimelineModel* m_model = nullptr;
    QString m_label;
    QList<TrackItem> m_beforeTracks;
    QList<MarkerItem> m_beforeMarkers;
    QString m_beforeSel;
    QList<TrackItem> m_afterTracks;
    QList<MarkerItem> m_afterMarkers;
    QString m_afterSel;
};

QString newId(const char* prefix) {
    return QStringLiteral("%1_%2").arg(QLatin1String(prefix), QUuid::createUuid().toString(QUuid::Id128).left(8));
}

double solveCubicBezier(double t, double x1, double y1, double x2, double y2) {
    const double u = std::clamp(t, 0.0, 1.0);
    double s = u;
    for (int i = 0; i < 8; ++i) {
        const double inv = 1.0 - s;
        const double bx = 3.0 * inv * inv * s * x1 + 3.0 * inv * s * s * x2 + s * s * s;
        const double dbx = 3.0 * inv * inv * x1 + 6.0 * inv * s * (x2 - x1) + 3.0 * s * s * (1.0 - x2);
        if (std::abs(dbx) < 1e-6) break;
        s = std::clamp(s - (bx - u) / dbx, 0.0, 1.0);
    }
    const double inv = 1.0 - s;
    return 3.0 * inv * inv * s * y1 + 3.0 * inv * s * s * y2 + s * s * s;
}

bool trackAcceptsClipKind(TrackKind tk, const QString& kind) {
    if (kind == QStringLiteral("audio")) return tk == TrackKind::Audio;
    if (kind == QStringLiteral("text") || kind == QStringLiteral("subtitle")) {
        return tk == TrackKind::Text || tk == TrackKind::Subtitle;
    }
    return tk == TrackKind::Video || tk == TrackKind::Image || tk == TrackKind::Adjustment || tk == TrackKind::Effects;
}

} // namespace

TimelineModel::TimelineModel(CommandStack* commandStack, QObject* parent)
    : QObject(parent)
    , m_stack(commandStack) {
    resetToDefaultLayout();
}

void TimelineModel::resetToDefaultLayout() {
    m_tracks.clear();
    m_markers.clear();
    m_playheadTicks = 0;
    m_inPointTicks = -1;
    m_outPointTicks = -1;
    m_selectedClipId.clear();
    m_selectedClipIds.clear();
    m_selectedTrackId.clear();
    m_selectedTransitionId.clear();
    m_selectedEffectInstanceId.clear();
    m_coverPath.clear();

    auto makeTrack = [](const QString& name, TrackKind kind, int heightPx, bool isMain = false) {
        TrackItem t;
        t.id = newId("trk");
        t.name = name;
        t.kind = kind;
        t.heightPx = heightPx;
        t.isMainTrack = isMain;
        return t;
    };

    m_tracks.append(makeTrack(QStringLiteral("Text 1"), TrackKind::Text, 30));
    m_tracks.append(makeTrack(QStringLiteral("Overlay"), TrackKind::Image, 54));
    m_tracks.append(makeTrack(QStringLiteral("Video 2"), TrackKind::Video, 56));
    m_tracks.append(makeTrack(QStringLiteral("Main Video"), TrackKind::Video, 58, true));
    m_tracks.append(makeTrack(QStringLiteral("Audio 1"), TrackKind::Audio, 54));

    m_selectedTrackId = m_tracks[3].id;
    emit timelineChanged();
    emit playheadChanged();
    emit selectionChanged();
}

QJsonObject TimelineModel::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("playheadTicks"), static_cast<double>(m_playheadTicks));
    o.insert(QStringLiteral("inPointTicks"), static_cast<double>(m_inPointTicks));
    o.insert(QStringLiteral("outPointTicks"), static_cast<double>(m_outPointTicks));
    o.insert(QStringLiteral("pixelsPerSecond"), m_pixelsPerSecond);
    o.insert(QStringLiteral("snappingEnabled"), m_snappingEnabled);
    o.insert(QStringLiteral("rippleEnabled"), m_rippleEnabled);
    o.insert(QStringLiteral("linkEnabled"), m_linkEnabled);
    o.insert(QStringLiteral("coverPath"), m_coverPath);
    o.insert(QStringLiteral("fpsNum"), m_fpsNum);
    o.insert(QStringLiteral("fpsDen"), m_fpsDen);
    QJsonArray trArr;
    for (const auto& t : m_tracks) trArr.append(t.toJson());
    o.insert(QStringLiteral("tracks"), trArr);
    QJsonArray mkArr;
    for (const auto& mk : m_markers) mkArr.append(mk.toJson());
    o.insert(QStringLiteral("markers"), mkArr);
    return o;
}

void TimelineModel::loadFromJson(const QJsonObject& obj) {
    m_tracks.clear();
    m_markers.clear();
    m_playheadTicks = static_cast<int64_t>(obj.value(QStringLiteral("playheadTicks")).toDouble(0));
    m_inPointTicks = static_cast<int64_t>(obj.value(QStringLiteral("inPointTicks")).toDouble(-1));
    m_outPointTicks = static_cast<int64_t>(obj.value(QStringLiteral("outPointTicks")).toDouble(-1));
    m_pixelsPerSecond = std::clamp(obj.value(QStringLiteral("pixelsPerSecond")).toDouble(110.0), 20.0, 400.0);
    m_snappingEnabled = obj.value(QStringLiteral("snappingEnabled")).toBool(true);
    m_rippleEnabled = obj.value(QStringLiteral("rippleEnabled")).toBool(false);
    m_linkEnabled = obj.value(QStringLiteral("linkEnabled")).toBool(true);
    m_coverPath = obj.value(QStringLiteral("coverPath")).toString();
    m_fpsNum = std::max(1, obj.value(QStringLiteral("fpsNum")).toInt(30));
    m_fpsDen = std::max(1, obj.value(QStringLiteral("fpsDen")).toInt(1));

    const QJsonArray trArr = obj.value(QStringLiteral("tracks")).toArray();
    for (const auto& v : trArr) {
        m_tracks.append(TrackItem::fromJson(v.toObject()));
    }
    const QJsonArray mkArr = obj.value(QStringLiteral("markers")).toArray();
    for (const auto& v : mkArr) {
        m_markers.append(MarkerItem::fromJson(v.toObject()));
    }
    if (m_tracks.isEmpty()) {
        resetToDefaultLayout();
        return;
    }
    m_selectedClipId.clear();
    m_selectedClipIds.clear();
    m_selectedTrackId = m_tracks.first().id;
    emit timelineChanged();
    emit playheadChanged();
    emit selectionChanged();
    emit viewChanged();
}

void TimelineModel::replaceState(const QList<TrackItem>& tracks, const QList<MarkerItem>& markers,
                                 const QString& selectedClipId) {
    m_tracks = tracks;
    m_markers = markers;
    m_selectedClipId = selectedClipId;
    m_selectedClipIds.clear();
    if (!selectedClipId.isEmpty() && findClipConst(selectedClipId)) {
        m_selectedClipIds.append(selectedClipId);
    } else if (!selectedClipId.isEmpty()) {
        m_selectedClipId.clear();
    }
    emit timelineChanged();
    emit selectionChanged();
}

void TimelineModel::pushSnapshotCommand(const QString& label,
                                        const QList<TrackItem>& beforeTracks,
                                        const QList<MarkerItem>& beforeMarkers,
                                        const QString& beforeSel,
                                        const QList<TrackItem>& afterTracks,
                                        const QList<MarkerItem>& afterMarkers,
                                        const QString& afterSel) {
    if (m_stack) {
        m_stack->push(std::make_unique<TimelineSnapshotCommand>(
            this, label, beforeTracks, beforeMarkers, beforeSel, afterTracks, afterMarkers, afterSel));
    } else {
        replaceState(afterTracks, afterMarkers, afterSel);
    }
}

QStringList TimelineModel::expandLinkedAndGrouped(const QList<TrackItem>& tracks, const QStringList& seedIds) const {
    QSet<QString> result;
    QStringList queue = seedIds;
    while (!queue.isEmpty()) {
        const QString cid = queue.takeFirst();
        if (cid.isEmpty() || result.contains(cid)) continue;
        result.insert(cid);

        const ClipItem* match = nullptr;
        for (const auto& t : tracks) {
            for (const auto& c : t.clips) {
                if (c.id == cid) {
                    match = &c;
                    break;
                }
            }
            if (match) break;
        }
        if (!match) continue;

        if (m_linkEnabled && !match->linkedClipId.isEmpty() && !result.contains(match->linkedClipId)) {
            queue.append(match->linkedClipId);
        }
        if (!match->groupId.isEmpty()) {
            for (const auto& t : tracks) {
                for (const auto& c : t.clips) {
                    if (c.groupId == match->groupId && !result.contains(c.id)) {
                        queue.append(c.id);
                    }
                }
            }
        }
    }
    return result.values();
}

QVariantList TimelineModel::tracksVariant() const {
    QVariantList out;
    out.reserve(m_tracks.size());
    for (const auto& t : m_tracks) out.append(t.toVariantMap());
    return out;
}

QVariantList TimelineModel::markersVariant() const {
    QVariantList out;
    out.reserve(m_markers.size());
    for (const auto& mk : m_markers) out.append(mk.toVariantMap());
    return out;
}

void TimelineModel::setPlayheadTicks(qlonglong ticks) {
    const int64_t clamped = std::max<int64_t>(0, static_cast<int64_t>(ticks));
    if (m_playheadTicks == clamped) return;
    m_playheadTicks = clamped;
    emit playheadChanged();
}

void TimelineModel::setInPointTicks(qlonglong ticks) {
    const int64_t next = (ticks < 0) ? -1 : static_cast<int64_t>(ticks);
    if (m_inPointTicks == next) return;
    m_inPointTicks = next;
    emit timelineChanged();
}

void TimelineModel::setOutPointTicks(qlonglong ticks) {
    const int64_t next = (ticks < 0) ? -1 : static_cast<int64_t>(ticks);
    if (m_outPointTicks == next) return;
    m_outPointTicks = next;
    emit timelineChanged();
}

qlonglong TimelineModel::durationTicks() const {
    int64_t maxEnd = RationalTime::fromSeconds(10.0).ticks;
    for (const auto& t : m_tracks) {
        for (const auto& c : t.clips) {
            maxEnd = std::max(maxEnd, c.startTicks + c.durationTicks);
        }
    }
    return static_cast<qlonglong>(maxEnd);
}

void TimelineModel::setSelectedClipId(const QString& id) {
    selectClip(id, false);
}

void TimelineModel::selectClip(const QString& clipId, bool additive) {
    if (clipId.isEmpty()) {
        if (!additive) clearSelection();
        return;
    }
    if (additive) {
        if (m_selectedClipIds.contains(clipId)) {
            m_selectedClipIds.removeAll(clipId);
            m_selectedClipId = m_selectedClipIds.isEmpty() ? QString() : m_selectedClipIds.last();
        } else {
            m_selectedClipIds.append(clipId);
            m_selectedClipId = clipId;
        }
    } else {
        m_selectedClipIds = {clipId};
        m_selectedClipId = clipId;
    }
    const TrackItem* tr = nullptr;
    if (findClipConst(m_selectedClipId, &tr) && tr) {
        m_selectedTrackId = tr->id;
    }
    emit selectionChanged();
}

void TimelineModel::clearSelection() {
    if (m_selectedClipId.isEmpty() && m_selectedClipIds.isEmpty()) return;
    m_selectedClipId.clear();
    m_selectedClipIds.clear();
    emit selectionChanged();
}

bool TimelineModel::isClipSelected(const QString& clipId) const {
    return m_selectedClipIds.contains(clipId) || (!m_selectedClipId.isEmpty() && m_selectedClipId == clipId);
}

void TimelineModel::setSelectedTrackId(const QString& id) {
    if (m_selectedTrackId == id) return;
    m_selectedTrackId = id;
    emit selectionChanged();
}

ClipItem* TimelineModel::findClipMutable(const QString& clipId, TrackItem** outTrack) {
    for (auto& t : m_tracks) {
        for (auto& c : t.clips) {
            if (c.id == clipId) {
                if (outTrack) *outTrack = &t;
                return &c;
            }
        }
    }
    return nullptr;
}

const ClipItem* TimelineModel::findClipConst(const QString& clipId, const TrackItem** outTrack) const {
    for (const auto& t : m_tracks) {
        for (const auto& c : t.clips) {
            if (c.id == clipId) {
                if (outTrack) *outTrack = &t;
                return &c;
            }
        }
    }
    return nullptr;
}

QVariantMap TimelineModel::selectedClipVariant() const {
    const ClipItem* c = findClipConst(m_selectedClipId);
    return c ? c->toVariantMap() : QVariantMap{};
}

QString TimelineModel::selectedClipTrackName() const {
    const TrackItem* tr = nullptr;
    if (findClipConst(m_selectedClipId, &tr) && tr) {
        return tr->name;
    }
    return {};
}

void TimelineModel::setPixelsPerSecond(double pps) {
    const double clamped = std::clamp(pps, 20.0, 400.0);
    if (std::abs(m_pixelsPerSecond - clamped) < 0.01) return;
    m_pixelsPerSecond = clamped;
    emit viewChanged();
}

void TimelineModel::setSnappingEnabled(bool enabled) {
    if (m_snappingEnabled == enabled) return;
    m_snappingEnabled = enabled;
    emit viewChanged();
}

void TimelineModel::setRippleEnabled(bool enabled) {
    if (m_rippleEnabled == enabled) return;
    m_rippleEnabled = enabled;
    emit viewChanged();
}

void TimelineModel::setLinkEnabled(bool enabled) {
    if (m_linkEnabled == enabled) return;
    m_linkEnabled = enabled;
    emit viewChanged();
}

void TimelineModel::setActiveTool(const QString& tool) {
    if (m_activeTool == tool) return;
    m_activeTool = tool;
    emit viewChanged();
}

void TimelineModel::setCoverPath(const QString& path) {
    if (m_coverPath == path) return;
    m_coverPath = path;
    emit timelineChanged();
}

void TimelineModel::setFpsNum(int num) {
    const int n = std::max(1, num);
    if (m_fpsNum == n) return;
    m_fpsNum = n;
    emit timelineChanged();
    emit playheadChanged();
}

void TimelineModel::setFpsDen(int den) {
    const int d = std::max(1, den);
    if (m_fpsDen == d) return;
    m_fpsDen = d;
    emit timelineChanged();
    emit playheadChanged();
}

QString TimelineModel::playheadTimecode() const {
    return RationalTime::formatTimecode(m_playheadTicks, m_fpsNum, m_fpsDen);
}

QString TimelineModel::durationTimecode() const {
    return RationalTime::formatTimecode(durationTicks(), m_fpsNum, m_fpsDen);
}

QString TimelineModel::playheadShort() const {
    return RationalTime::formatShort(m_playheadTicks);
}

QString TimelineModel::durationShort() const {
    return RationalTime::formatShort(durationTicks());
}

QString TimelineModel::addTrack(const QString& kindStr, const QString& name) {
    if (m_tracks.size() >= kMaxTracks) return {};
    const auto beforeTracks = m_tracks;
    const auto beforeMarkers = m_markers;
    const auto beforeSel = m_selectedClipId;

    TrackItem t;
    t.id = newId("trk");
    t.kind = trackKindFromString(kindStr);
    t.heightPx = (t.kind == TrackKind::Text || t.kind == TrackKind::Subtitle) ? 36 : 60;
    const QString pretty = (kindStr == QStringLiteral("subtitle")) ? QStringLiteral("Caption")
                           : (kindStr.left(1).toUpper() + kindStr.mid(1));
    int countOfKind = 0;
    for (const auto& existing : m_tracks) {
        if (existing.kind == t.kind) ++countOfKind;
    }
    t.name = name.isEmpty() ? QStringLiteral("%1 %2").arg(pretty).arg(countOfKind + 1) : name;

    auto afterTracks = m_tracks;
    // Enforce track ordering: Text/Caption/Image/extra Video above Main Video; Audio below Main Video.
    int mainIdx = -1;
    for (int i = 0; i < afterTracks.size(); ++i) {
        if (afterTracks[i].isMainTrack) { mainIdx = i; break; }
    }
    if (t.kind == TrackKind::Audio) {
        afterTracks.append(t);
    } else if (t.kind == TrackKind::Text || t.kind == TrackKind::Subtitle) {
        afterTracks.prepend(t);
    } else if (t.kind == TrackKind::Image) {
        int insertPos = 0;
        for (int i = 0; i < afterTracks.size(); ++i) {
            if (afterTracks[i].kind == TrackKind::Text || afterTracks[i].kind == TrackKind::Subtitle) {
                insertPos = i + 1;
            } else {
                break;
            }
        }
        afterTracks.insert(insertPos, t);
    } else if (mainIdx >= 0) {
        afterTracks.insert(mainIdx, t);
    } else {
        int insertPos = 0;
        for (int i = 0; i < afterTracks.size(); ++i) {
            if (afterTracks[i].kind != TrackKind::Audio) insertPos = i + 1;
        }
        afterTracks.insert(insertPos, t);
    }
    pushSnapshotCommand(QStringLiteral("Add %1 track").arg(pretty), beforeTracks, beforeMarkers, beforeSel, afterTracks, beforeMarkers, beforeSel);
    return t.id;
}

QString TimelineModel::addTrackRelative(const QString& anchorTrackId, const QString& kindStr,
                                        bool above, const QString& name) {
    if (m_tracks.size() >= kMaxTracks) return {};
    int anchorIdx = -1;
    for (int i = 0; i < m_tracks.size(); ++i) {
        if (m_tracks[i].id == anchorTrackId) { anchorIdx = i; break; }
    }
    if (anchorIdx < 0) return addTrack(kindStr, name);

    const auto beforeTracks = m_tracks;
    const auto beforeMarkers = m_markers;
    const auto beforeSel = m_selectedClipId;

    TrackItem t;
    t.id = newId("trk");
    t.kind = trackKindFromString(kindStr);
    t.heightPx = (t.kind == TrackKind::Text || t.kind == TrackKind::Subtitle) ? 36 : 60;
    const QString pretty = (kindStr == QStringLiteral("subtitle")) ? QStringLiteral("Caption")
                           : (kindStr.left(1).toUpper() + kindStr.mid(1));
    int countOfKind = 0;
    for (const auto& existing : m_tracks) {
        if (existing.kind == t.kind) ++countOfKind;
    }
    t.name = name.isEmpty() ? QStringLiteral("%1 %2").arg(pretty).arg(countOfKind + 1) : name;

    auto afterTracks = m_tracks;
    const int insertPos = above ? anchorIdx : std::min(static_cast<int>(afterTracks.size()), anchorIdx + 1);
    afterTracks.insert(insertPos, t);
    pushSnapshotCommand(above ? QStringLiteral("Add layer above") : QStringLiteral("Add layer below"),
                        beforeTracks, beforeMarkers, beforeSel, afterTracks, beforeMarkers, beforeSel);
    return t.id;
}

bool TimelineModel::renameTrack(const QString& trackId, const QString& newName) {
    const QString trimmed = newName.trimmed();
    if (trimmed.isEmpty()) return false;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.id == trackId) {
            if (t.name == trimmed) return false;
            t.name = trimmed;
            pushSnapshotCommand(QStringLiteral("Rename track"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

QString TimelineModel::findOrCreateCompatibleTrack(const QString& clipKind, qlonglong startTicks,
                                                   qlonglong durationTicks,
                                                   const QString& preferredTrackId) {
    const int64_t s = std::max<int64_t>(0, startTicks);
    const int64_t e = s + std::max<int64_t>(1000, durationTicks);

    auto hasOverlap = [&](const TrackItem& t) {
        for (const auto& c : t.clips) {
            const int64_t cs = c.startTicks;
            const int64_t ce = c.startTicks + c.durationTicks;
            if (s < ce && e > cs) return true;
        }
        return false;
    };

    auto kindMatches = [&](const TrackItem& t) {
        if (clipKind == QStringLiteral("audio")) return t.kind == TrackKind::Audio;
        if (clipKind == QStringLiteral("subtitle")) return t.kind == TrackKind::Subtitle || t.kind == TrackKind::Text;
        if (clipKind == QStringLiteral("text")) return t.kind == TrackKind::Text;
        if (clipKind == QStringLiteral("sticker")) return t.kind == TrackKind::Image;
        if (clipKind == QStringLiteral("image")) {
            return t.kind == TrackKind::Image || t.kind == TrackKind::Video;
        }
        return t.kind == TrackKind::Video;
    };

    // 1. Try preferred track if compatible, unlocked, and overlap-free
    if (!preferredTrackId.isEmpty()) {
        for (const auto& t : m_tracks) {
            if (t.id == preferredTrackId && !t.locked && kindMatches(t) && !hasOverlap(t)) {
                return t.id;
            }
        }
    }
    // 2. Main video track first for video clips when space is free (or after last clip)
    if (clipKind == QStringLiteral("video")) {
        for (const auto& t : m_tracks) {
            if (t.isMainTrack && !t.locked && !hasOverlap(t)) return t.id;
        }
    }
    // 3. Exact kind match (e.g. image on Image track) before broader fallback
    for (const auto& t : m_tracks) {
        if (t.locked) continue;
        const bool exact = (clipKind == QStringLiteral("sticker") && t.kind == TrackKind::Image)
                           || (clipKind == trackKindToString(t.kind));
        if (exact && !hasOverlap(t)) return t.id;
    }
    // 4. Any compatible unlocked track without overlap
    for (const auto& t : m_tracks) {
        if (!t.locked && kindMatches(t) && !hasOverlap(t)) return t.id;
    }
    // 5. Create a new compatible track if under kMaxTracks
    if (m_tracks.size() < kMaxTracks) {
        const QString createKind = (clipKind == QStringLiteral("sticker")) ? QStringLiteral("image") : clipKind;
        return addTrack(createKind);
    }
    // 6. Hard cap reached — fall back to first compatible unlocked track
    for (const auto& t : m_tracks) {
        if (!t.locked && kindMatches(t)) return t.id;
    }
    return m_tracks.isEmpty() ? QString() : m_tracks.first().id;
}

bool TimelineModel::removeTrack(const QString& trackId) {
    if (m_tracks.size() <= 1) return false;
    auto afterTracks = m_tracks;
    bool found = false;
    for (int i = 0; i < afterTracks.size(); ++i) {
        if (afterTracks[i].id == trackId) {
            afterTracks.removeAt(i);
            found = true;
            break;
        }
    }
    if (!found) return false;
    pushSnapshotCommand(QStringLiteral("Remove track"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, QString());
    return true;
}

void TimelineModel::toggleTrackLocked(const QString& trackId) {
    for (auto& t : m_tracks) {
        if (t.id == trackId) {
            t.locked = !t.locked;
            emit timelineChanged();
            return;
        }
    }
}

void TimelineModel::toggleTrackVisible(const QString& trackId) {
    for (auto& t : m_tracks) {
        if (t.id == trackId) {
            t.visible = !t.visible;
            emit timelineChanged();
            return;
        }
    }
}

void TimelineModel::toggleTrackMuted(const QString& trackId) {
    for (auto& t : m_tracks) {
        if (t.id == trackId) {
            t.muted = !t.muted;
            emit timelineChanged();
            return;
        }
    }
}

void TimelineModel::toggleTrackSolo(const QString& trackId) {
    for (auto& t : m_tracks) {
        if (t.id == trackId) {
            t.solo = !t.solo;
            emit timelineChanged();
            return;
        }
    }
}

void TimelineModel::toggleTrackSyncLocked(const QString& trackId) {
    for (auto& t : m_tracks) {
        if (t.id == trackId) {
            t.syncLocked = !t.syncLocked;
            emit timelineChanged();
            return;
        }
    }
}

void TimelineModel::setTrackVolume(const QString& trackId, double volume) {
    for (auto& t : m_tracks) {
        if (t.id == trackId) {
            t.volume = std::clamp(volume, 0.0, 4.0);
            emit timelineChanged();
            return;
        }
    }
}

void TimelineModel::setTrackPan(const QString& trackId, double pan) {
    for (auto& t : m_tracks) {
        if (t.id == trackId) {
            t.pan = std::clamp(pan, -1.0, 1.0);
            emit timelineChanged();
            return;
        }
    }
}

QString TimelineModel::addClip(const QString& trackId, const QVariantMap& clipData) {
    auto afterTracks = m_tracks;
    TrackItem* target = nullptr;
    for (auto& t : afterTracks) {
        if (t.id == trackId) {
            target = &t;
            break;
        }
    }
    if (!target || target->locked) return {};

    ClipItem c;
    c.id = clipData.value(QStringLiteral("id")).toString();
    if (c.id.isEmpty()) c.id = newId("clp");
    c.trackId = trackId;
    c.mediaId = clipData.value(QStringLiteral("mediaId")).toString();
    c.name = clipData.value(QStringLiteral("name"), QStringLiteral("Clip")).toString();
    c.kind = clipData.value(QStringLiteral("kind"), trackKindToString(target->kind)).toString();
    c.sourcePath = clipData.value(QStringLiteral("sourcePath")).toString();
    c.thumbnailPath = clipData.value(QStringLiteral("thumbnailPath")).toString();
    c.filmstripFrames = clipData.value(QStringLiteral("filmstripFrames")).toStringList();
    c.waveformPeaks = clipData.value(QStringLiteral("waveformPeaks")).toList();
    c.startTicks = static_cast<int64_t>(clipData.value(QStringLiteral("startTicks"), static_cast<qlonglong>(m_playheadTicks)).toLongLong());
    c.durationTicks = std::max<int64_t>(
        RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks,
        static_cast<int64_t>(clipData.value(QStringLiteral("durationTicks"), RationalTime::fromSeconds(4.0).ticks).toLongLong())
    );
    c.sourceInTicks = static_cast<int64_t>(clipData.value(QStringLiteral("sourceInTicks"), 0).toLongLong());
    c.textContent = clipData.value(QStringLiteral("textContent")).toString();
    c.fadeInSec = clipData.value(QStringLiteral("fadeInSec"), 0.0).toDouble();
    c.fadeOutSec = clipData.value(QStringLiteral("fadeOutSec"), 0.0).toDouble();
    if (clipData.contains(QStringLiteral("stickerId"))) c.stickerId = clipData.value(QStringLiteral("stickerId")).toString();
    if (clipData.contains(QStringLiteral("stickerAnim"))) c.stickerAnim = clipData.value(QStringLiteral("stickerAnim")).toString();
    if (clipData.contains(QStringLiteral("textTemplateId"))) c.textTemplateId = clipData.value(QStringLiteral("textTemplateId")).toString();
    if (clipData.contains(QStringLiteral("fontFamily"))) c.fontFamily = clipData.value(QStringLiteral("fontFamily")).toString();
    if (clipData.contains(QStringLiteral("textFontSize"))) c.textFontSize = clipData.value(QStringLiteral("textFontSize"), 48).toInt();
    if (clipData.contains(QStringLiteral("textFontWeight"))) c.textFontWeight = clipData.value(QStringLiteral("textFontWeight"), 700).toInt();
    if (clipData.contains(QStringLiteral("textColor"))) c.textColor = clipData.value(QStringLiteral("textColor")).toString();
    if (clipData.contains(QStringLiteral("textStrokeColor"))) c.textStrokeColor = clipData.value(QStringLiteral("textStrokeColor")).toString();
    if (clipData.contains(QStringLiteral("textStrokeWidth"))) c.textStrokeWidth = clipData.value(QStringLiteral("textStrokeWidth"), 2.0).toDouble();
    if (clipData.contains(QStringLiteral("textGradientEnabled"))) c.textGradientEnabled = clipData.value(QStringLiteral("textGradientEnabled"), false).toBool();
    if (clipData.contains(QStringLiteral("textGradientStart"))) c.textGradientStart = clipData.value(QStringLiteral("textGradientStart")).toString();
    if (clipData.contains(QStringLiteral("textGradientEnd"))) c.textGradientEnd = clipData.value(QStringLiteral("textGradientEnd")).toString();
    if (clipData.contains(QStringLiteral("textBgColor"))) c.textBgColor = clipData.value(QStringLiteral("textBgColor")).toString();
    if (clipData.contains(QStringLiteral("textBgOpacity"))) c.textBgOpacity = clipData.value(QStringLiteral("textBgOpacity"), 0.0).toDouble();
    if (clipData.contains(QStringLiteral("textAnchor"))) c.textAnchor = clipData.value(QStringLiteral("textAnchor")).toString();
    if (clipData.contains(QStringLiteral("textAlign"))) c.textAlign = clipData.value(QStringLiteral("textAlign")).toString();
    if (clipData.contains(QStringLiteral("textAnimationIn"))) c.textAnimationIn = clipData.value(QStringLiteral("textAnimationIn")).toString();
    if (clipData.contains(QStringLiteral("textAnimationOut"))) c.textAnimationOut = clipData.value(QStringLiteral("textAnimationOut")).toString();
    if (clipData.contains(QStringLiteral("textAnimDurationSec"))) c.textAnimDurationSec = clipData.value(QStringLiteral("textAnimDurationSec"), 0.6).toDouble();
    if (clipData.contains(QStringLiteral("textAnimEasing"))) c.textAnimEasing = clipData.value(QStringLiteral("textAnimEasing")).toString();
    if (clipData.contains(QStringLiteral("textShadowColor"))) c.textShadowColor = clipData.value(QStringLiteral("textShadowColor")).toString();
    if (clipData.contains(QStringLiteral("textShadowBlur"))) c.textShadowBlur = clipData.value(QStringLiteral("textShadowBlur"), 6.0).toDouble();
    if (clipData.contains(QStringLiteral("textVertical"))) c.textVertical = clipData.value(QStringLiteral("textVertical"), false).toBool();
    if (clipData.contains(QStringLiteral("textLetterSpacing"))) c.textLetterSpacing = clipData.value(QStringLiteral("textLetterSpacing"), 0.0).toDouble();
    target->clips.append(c);

    pushSnapshotCommand(QStringLiteral("Add clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, c.id);
    return c.id;
}

qlonglong TimelineModel::snapTicks(qlonglong candidateTicks, const QString& ignoreClipId) const {
    if (!m_snappingEnabled) return std::max<qlonglong>(0, candidateTicks);
    const int64_t threshold = static_cast<int64_t>((10.0 / std::max(1.0, m_pixelsPerSecond)) * RationalTime::kTicksPerSecond);
    int64_t best = std::max<int64_t>(0, static_cast<int64_t>(candidateTicks));
    int64_t bestDist = threshold + 1;

    auto trySnap = [&](int64_t target) {
        const int64_t d = std::abs(target - static_cast<int64_t>(candidateTicks));
        if (d <= threshold && d < bestDist) {
            bestDist = d;
            best = target;
        }
    };

    trySnap(0);
    trySnap(m_playheadTicks);
    if (m_inPointTicks >= 0) trySnap(m_inPointTicks);
    if (m_outPointTicks >= 0) trySnap(m_outPointTicks);
    for (const auto& t : m_tracks) {
        for (const auto& c : t.clips) {
            if (c.id == ignoreClipId) continue;
            trySnap(c.startTicks);
            trySnap(c.startTicks + c.durationTicks);
        }
    }
    for (const auto& mk : m_markers) {
        trySnap(mk.positionTicks);
    }
    return static_cast<qlonglong>(std::max<int64_t>(0, best));
}

bool TimelineModel::moveClip(const QString& clipId, qlonglong newStartTicks, bool applySnap) {
    auto afterTracks = m_tracks;
    const TrackItem* tr = nullptr;
    const ClipItem* orig = findClipConst(clipId, &tr);
    if (!orig || !tr || tr->locked) return false;

    const int64_t target = applySnap ? static_cast<int64_t>(snapTicks(newStartTicks, clipId))
                                     : std::max<int64_t>(0, static_cast<int64_t>(newStartTicks));
    const int64_t delta = target - orig->startTicks;
    if (delta == 0) return false;

    const QStringList moveIds = expandLinkedAndGrouped(afterTracks, {clipId});
    const QSet<QString> moveSet(moveIds.begin(), moveIds.end());
    int64_t clampedDelta = delta;
    for (const auto& t : afterTracks) {
        if (t.locked) continue;
        for (const auto& c : t.clips) {
            if (moveSet.contains(c.id)) {
                clampedDelta = std::max(clampedDelta, -c.startTicks);
            }
        }
    }
    if (clampedDelta == 0) return false;

    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (moveSet.contains(c.id)) {
                c.startTicks = std::max<int64_t>(0, c.startTicks + clampedDelta);
            }
        }
    }
    pushSnapshotCommand(moveSet.size() > 1 ? QStringLiteral("Move linked/grouped clips") : QStringLiteral("Move clip"),
                        m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
    return true;
}

bool TimelineModel::moveClipToTrack(const QString& clipId, const QString& targetTrackId,
                                    qlonglong newStartTicks, bool applySnap) {
    auto afterTracks = m_tracks;
    int srcTrackIdx = -1, srcClipIdx = -1, dstTrackIdx = -1;
    for (int ti = 0; ti < afterTracks.size(); ++ti) {
        if (afterTracks[ti].id == targetTrackId) dstTrackIdx = ti;
        for (int ci = 0; ci < afterTracks[ti].clips.size(); ++ci) {
            if (afterTracks[ti].clips[ci].id == clipId) {
                srcTrackIdx = ti;
                srcClipIdx = ci;
            }
        }
    }
    if (srcTrackIdx < 0 || dstTrackIdx < 0) return false;
    if (afterTracks[srcTrackIdx].locked || afterTracks[dstTrackIdx].locked) return false;
    if (srcTrackIdx == dstTrackIdx) {
        return moveClip(clipId, newStartTicks, applySnap);
    }
    const ClipItem moving = afterTracks[srcTrackIdx].clips[srcClipIdx];
    if (!trackAcceptsClipKind(afterTracks[dstTrackIdx].kind, moving.kind)) {
        return moveClip(clipId, newStartTicks, applySnap);
    }
    const int64_t targetStart = applySnap ? static_cast<int64_t>(snapTicks(newStartTicks, clipId))
                                          : std::max<int64_t>(0, static_cast<int64_t>(newStartTicks));
    afterTracks[srcTrackIdx].clips.removeAt(srcClipIdx);
    ClipItem copy = moving;
    copy.trackId = targetTrackId;
    copy.startTicks = targetStart;
    afterTracks[dstTrackIdx].clips.append(copy);
    pushSnapshotCommand(QStringLiteral("Move clip to track"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
    return true;
}

bool TimelineModel::trimClipLeft(const QString& clipId, qlonglong newStartTicks) {
    const int64_t minDur = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == clipId) {
                const int64_t end = c.startTicks + c.durationTicks;
                const int64_t clamped = std::clamp<int64_t>(static_cast<int64_t>(newStartTicks), 0, end - minDur);
                const int64_t delta = clamped - c.startTicks;
                if (delta == 0) return false;
                c.startTicks = clamped;
                c.durationTicks -= delta;
                c.sourceInTicks = std::max<int64_t>(0, c.sourceInTicks + delta);
                pushSnapshotCommand(QStringLiteral("Trim clip start"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
                return true;
            }
        }
    }
    return false;
}

bool TimelineModel::trimClipRight(const QString& clipId, qlonglong newDurationTicks) {
    const int64_t minDur = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == clipId) {
                const int64_t clamped = std::max<int64_t>(minDur, static_cast<int64_t>(newDurationTicks));
                if (c.durationTicks == clamped) return false;
                c.durationTicks = clamped;
                pushSnapshotCommand(QStringLiteral("Trim clip end"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
                return true;
            }
        }
    }
    return false;
}

bool TimelineModel::rollEdit(const QString& leftClipId, const QString& rightClipId, qlonglong newCutTicks) {
    const int64_t minDur = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    auto afterTracks = m_tracks;
    ClipItem* left = nullptr;
    ClipItem* right = nullptr;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == leftClipId) left = &c;
            if (c.id == rightClipId) right = &c;
        }
    }
    if (!left || !right || left->trackId != right->trackId) return false;
    const int64_t minCut = left->startTicks + minDur;
    const int64_t maxCut = right->startTicks + right->durationTicks - minDur;
    if (minCut >= maxCut) return false;
    const int64_t cut = std::clamp<int64_t>(static_cast<int64_t>(newCutTicks), minCut, maxCut);
    const int64_t deltaRight = cut - right->startTicks;
    if (deltaRight == 0 && (cut - left->startTicks) == left->durationTicks) return false;
    left->durationTicks = cut - left->startTicks;
    right->startTicks = cut;
    right->durationTicks = std::max(minDur, right->durationTicks - deltaRight);
    right->sourceInTicks = std::max<int64_t>(0, right->sourceInTicks + deltaRight);
    pushSnapshotCommand(QStringLiteral("Roll edit"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, right->id);
    return true;
}

bool TimelineModel::slipClip(const QString& clipId, qlonglong deltaSourceTicks) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == clipId) {
                const int64_t next = std::max<int64_t>(0, c.sourceInTicks + static_cast<int64_t>(deltaSourceTicks));
                if (next == c.sourceInTicks) return false;
                c.sourceInTicks = next;
                pushSnapshotCommand(QStringLiteral("Slip clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
                return true;
            }
        }
    }
    return false;
}

bool TimelineModel::slideClip(const QString& clipId, qlonglong newStartTicks) {
    const int64_t minDur = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        std::sort(t.clips.begin(), t.clips.end(), [](const ClipItem& a, const ClipItem& b) {
            return a.startTicks < b.startTicks;
        });
        for (int i = 0; i < t.clips.size(); ++i) {
            if (t.clips[i].id != clipId) continue;
            auto& cur = t.clips[i];
            int64_t minStart = 0;
            int64_t maxStart = static_cast<int64_t>(newStartTicks);
            if (i > 0) minStart = t.clips[i - 1].startTicks + minDur;
            if (i + 1 < t.clips.size()) {
                maxStart = t.clips[i + 1].startTicks + t.clips[i + 1].durationTicks - minDur - cur.durationTicks;
            } else {
                maxStart = std::max<int64_t>(0, newStartTicks);
            }
            const int64_t nextStart = std::clamp<int64_t>(newStartTicks, minStart, std::max(minStart, maxStart));
            const int64_t delta = nextStart - cur.startTicks;
            if (delta == 0) return false;
            if (i > 0) {
                t.clips[i - 1].durationTicks = std::max(minDur, t.clips[i - 1].durationTicks + delta);
            }
            if (i + 1 < t.clips.size()) {
                auto& nxt = t.clips[i + 1];
                nxt.startTicks = nextStart + cur.durationTicks;
                nxt.durationTicks = std::max(minDur, nxt.durationTicks - delta);
                nxt.sourceInTicks = std::max<int64_t>(0, nxt.sourceInTicks + delta);
            }
            cur.startTicks = nextStart;
            pushSnapshotCommand(QStringLiteral("Slide clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
            return true;
        }
    }
    return false;
}

bool TimelineModel::rateStretchClip(const QString& clipId, qlonglong newDurationTicks) {
    const int64_t minDur = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == clipId) {
                const int64_t clamped = std::max<int64_t>(minDur, static_cast<int64_t>(newDurationTicks));
                if (clamped == c.durationTicks) return false;
                const double sourceSpan = static_cast<double>(c.durationTicks) * c.speed;
                c.durationTicks = clamped;
                c.speed = std::clamp(sourceSpan / static_cast<double>(clamped), 0.1, 16.0);
                pushSnapshotCommand(QStringLiteral("Rate stretch clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
                return true;
            }
        }
    }
    return false;
}

bool TimelineModel::splitClipAtPlayhead(const QString& clipId) {
    return splitClipAtTicks(clipId, static_cast<qlonglong>(m_playheadTicks));
}

bool TimelineModel::splitClipAtTicks(const QString& clipId, qlonglong splitTicks) {
    const QString targetId = clipId.isEmpty() ? m_selectedClipId : clipId;
    const int64_t minDur = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    const int64_t cut = static_cast<int64_t>(splitTicks);
    auto afterTracks = m_tracks;
    QString rightId;

    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (int i = 0; i < t.clips.size(); ++i) {
            auto& c = t.clips[i];
            const bool match = targetId.isEmpty()
                                   ? (cut > c.startTicks + minDur && cut < c.startTicks + c.durationTicks - minDur)
                                   : (c.id == targetId);
            if (!match) continue;
            if (cut <= c.startTicks + minDur || cut >= c.startTicks + c.durationTicks - minDur) {
                return false;
            }
            const int64_t leftDur = cut - c.startTicks;
            ClipItem right = c;
            right.id = newId("clp");
            right.startTicks = cut;
            right.durationTicks = c.durationTicks - leftDur;
            right.sourceInTicks = c.sourceInTicks + static_cast<int64_t>(std::llround(leftDur * c.speed));
            right.linkedClipId.clear();
            // Partition keyframes across split boundary
            QList<KeyframeItem> leftKfs, rightKfs;
            for (const auto& kf : c.keyframes) {
                if (kf.timeTicks < leftDur) {
                    leftKfs.append(kf);
                } else {
                    KeyframeItem rkf = kf;
                    rkf.id = newId("kf");
                    rkf.timeTicks -= leftDur;
                    rightKfs.append(rkf);
                }
            }
            c.keyframes = leftKfs;
            right.keyframes = rightKfs;
            c.durationTicks = leftDur;
            rightId = right.id;
            t.clips.insert(i + 1, right);
            pushSnapshotCommand(QStringLiteral("Split clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, rightId);
            return true;
        }
    }
    return false;
}

bool TimelineModel::deleteSelectedClip(bool ripple) {
    QStringList seeds = m_selectedClipIds;
    if (seeds.isEmpty() && !m_selectedClipId.isEmpty()) seeds.append(m_selectedClipId);
    if (seeds.isEmpty()) return false;

    auto afterTracks = m_tracks;
    const QStringList delIds = expandLinkedAndGrouped(afterTracks, seeds);
    const QSet<QString> delSet(delIds.begin(), delIds.end());
    bool removed = false;
    int64_t earliestStart = INT64_MAX;
    int64_t rippleSpan = 0;

    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (int i = t.clips.size() - 1; i >= 0; --i) {
            if (delSet.contains(t.clips[i].id)) {
                const int64_t delStart = t.clips[i].startTicks;
                const int64_t delDur = t.clips[i].durationTicks;
                earliestStart = std::min(earliestStart, delStart);
                rippleSpan = std::max(rippleSpan, delDur);
                t.clips.removeAt(i);
                removed = true;
            }
        }
    }
    if (!removed) return false;
    if ((ripple || m_rippleEnabled) && earliestStart < INT64_MAX && rippleSpan > 0) {
        for (auto& t : afterTracks) {
            if (t.locked || !t.syncLocked) continue;
            for (auto& c : t.clips) {
                if (c.startTicks > earliestStart) {
                    c.startTicks = std::max<int64_t>(earliestStart, c.startTicks - rippleSpan);
                }
            }
        }
    }
    pushSnapshotCommand(ripple ? QStringLiteral("Ripple delete") : QStringLiteral("Delete clip"),
                        m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, QString());
    return true;
}

QStringList TimelineModel::duplicateSelectedClips() {
    QStringList seeds = m_selectedClipIds;
    if (seeds.isEmpty() && !m_selectedClipId.isEmpty()) seeds.append(m_selectedClipId);
    if (seeds.isEmpty()) return {};
    auto afterTracks = m_tracks;
    QStringList created;
    const QSet<QString> seedSet(seeds.begin(), seeds.end());
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        const int origSize = t.clips.size();
        for (int i = 0; i < origSize; ++i) {
            if (!seedSet.contains(t.clips[i].id)) continue;
            ClipItem dup = t.clips[i];
            dup.id = newId("clp");
            dup.startTicks = t.clips[i].startTicks + t.clips[i].durationTicks;
            dup.linkedClipId.clear();
            for (auto& kf : dup.keyframes) kf.id = newId("kf");
            created.append(dup.id);
            t.clips.append(dup);
        }
    }
    if (created.isEmpty()) return {};
    pushSnapshotCommand(QStringLiteral("Duplicate clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, created.last());
    return created;
}

bool TimelineModel::replaceClipMedia(const QString& clipId, const QVariantMap& mediaItem) {
    if (clipId.isEmpty() || mediaItem.isEmpty()) return false;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            c.mediaId = mediaItem.value(QStringLiteral("id")).toString();
            c.name = mediaItem.value(QStringLiteral("name"), c.name).toString();
            c.sourcePath = mediaItem.value(QStringLiteral("filePath")).toString();
            c.thumbnailPath = mediaItem.value(QStringLiteral("thumbnailPath")).toString();
            c.filmstripFrames = mediaItem.value(QStringLiteral("filmstripFrames")).toStringList();
            c.waveformPeaks = mediaItem.value(QStringLiteral("waveformPeaks")).toList();
            c.sourceInTicks = 0;
            pushSnapshotCommand(QStringLiteral("Replace clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
            return true;
        }
    }
    return false;
}

QString TimelineModel::addStyledTextAtPlayhead(const QString& title, const QVariantMap& tmpl) {
    const qlonglong durTicks = static_cast<qlonglong>(
        std::max(0.5, tmpl.value(QStringLiteral("durationSec"), 4.0).toDouble()) * RationalTime::kTicksPerSecond);
    const QString kind = tmpl.value(QStringLiteral("kind"), QStringLiteral("text")).toString();
    const QString trkId = findOrCreateCompatibleTrack(kind, m_playheadTicks, durTicks);
    if (trkId.isEmpty()) return {};
    QVariantMap payload = tmpl;
    payload.insert(QStringLiteral("name"), title);
    payload.insert(QStringLiteral("kind"), kind);
    payload.insert(QStringLiteral("textContent"), tmpl.value(QStringLiteral("sampleText"), title).toString());
    payload.insert(QStringLiteral("startTicks"), static_cast<qlonglong>(m_playheadTicks));
    payload.insert(QStringLiteral("durationTicks"), durTicks);
    return addClip(trkId, payload);
}

bool TimelineModel::updateClipProperty(const QString& clipId, const QString& key, const QVariant& value) {
    auto afterTracks = m_tracks;
    ClipItem* found = nullptr;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == clipId) {
                found = &c;
                break;
            }
        }
    }
    if (!found) return false;

    if (key == QStringLiteral("name")) found->name = value.toString();
    else if (key == QStringLiteral("startTicks")) found->startTicks = std::max<int64_t>(0, value.toLongLong());
    else if (key == QStringLiteral("durationTicks")) found->durationTicks = std::max<int64_t>(1000, value.toLongLong());
    else if (key == QStringLiteral("speed")) found->speed = std::clamp(value.toDouble(), 0.1, 16.0);
    else if (key == QStringLiteral("reversed")) found->reversed = value.toBool();
    else if (key == QStringLiteral("freezeFrameSec")) found->freezeFrameSec = value.toDouble();
    else if (key == QStringLiteral("opacity")) found->opacity = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("scale")) found->scale = std::clamp(value.toDouble(), 0.05, 8.0);
    else if (key == QStringLiteral("rotation")) found->rotation = value.toDouble();
    else if (key == QStringLiteral("posX")) found->posX = value.toDouble();
    else if (key == QStringLiteral("posY")) found->posY = value.toDouble();
    else if (key == QStringLiteral("volume")) found->volume = std::clamp(value.toDouble(), 0.0, 4.0);
    else if (key == QStringLiteral("pan")) found->pan = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("fadeInSec")) found->fadeInSec = std::max(0.0, value.toDouble());
    else if (key == QStringLiteral("fadeOutSec")) found->fadeOutSec = std::max(0.0, value.toDouble());
    else if (key == QStringLiteral("eqLow")) found->eqLow = std::clamp(value.toDouble(), -18.0, 18.0);
    else if (key == QStringLiteral("eqMid")) found->eqMid = std::clamp(value.toDouble(), -18.0, 18.0);
    else if (key == QStringLiteral("eqHigh")) found->eqHigh = std::clamp(value.toDouble(), -18.0, 18.0);
    else if (key == QStringLiteral("eqMidFreq")) found->eqMidFreq = std::clamp(value.toDouble(), 200.0, 6000.0);
    else if (key == QStringLiteral("highPassHz")) found->highPassHz = std::clamp(value.toDouble(), 0.0, 500.0);
    else if (key == QStringLiteral("lowPassHz")) found->lowPassHz = std::clamp(value.toDouble(), 0.0, 20000.0);
    else if (key == QStringLiteral("voiceEnhance")) found->voiceEnhance = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("duckingAmount")) found->duckingAmount = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("pitchSemitones")) found->pitchSemitones = std::clamp(value.toDouble(), -12.0, 12.0);
    else if (key == QStringLiteral("crossfadeSec")) found->crossfadeSec = std::clamp(value.toDouble(), 0.0, 5.0);
    else if (key == QStringLiteral("monoDownmix")) found->monoDownmix = value.toBool();
    else if (key == QStringLiteral("compAmount")) found->compAmount = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("gateAmount")) found->gateAmount = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("denoiseAmount")) found->denoiseAmount = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("reverbAmount")) found->reverbAmount = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("limiterEnabled")) found->limiterEnabled = value.toBool();
    else if (key == QStringLiteral("normalizeEnabled")) found->normalizeEnabled = value.toBool();
    else if (key == QStringLiteral("textContent")) found->textContent = value.toString();
    else if (key == QStringLiteral("disabled")) found->disabled = value.toBool();
    else if (key == QStringLiteral("exposure")) found->exposure = std::clamp(value.toDouble(), -4.0, 4.0);
    else if (key == QStringLiteral("contrast")) found->contrast = std::clamp(value.toDouble(), 0.0, 3.0);
    else if (key == QStringLiteral("highlights")) found->highlights = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("shadows")) found->shadows = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("whites")) found->whites = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("blacks")) found->blacks = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("saturation")) found->saturation = std::clamp(value.toDouble(), 0.0, 3.0);
    else if (key == QStringLiteral("vibrance")) found->vibrance = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("temperature")) found->temperature = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("tint")) found->tint = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("liftR")) found->liftR = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("liftG")) found->liftG = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("liftB")) found->liftB = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("gammaR")) found->gammaR = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("gammaG")) found->gammaG = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("gammaB")) found->gammaB = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("gainR")) found->gainR = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("gainG")) found->gainG = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("gainB")) found->gainB = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("lutPath")) found->lutPath = value.toString();
    else if (key == QStringLiteral("blendMode")) found->blendMode = value.toString();
    else if (key == QStringLiteral("fitMode")) found->fitMode = value.toString();
    else if (key == QStringLiteral("cropLeft")) found->cropLeft = std::clamp(value.toDouble(), 0.0, 0.45);
    else if (key == QStringLiteral("cropRight")) found->cropRight = std::clamp(value.toDouble(), 0.0, 0.45);
    else if (key == QStringLiteral("cropTop")) found->cropTop = std::clamp(value.toDouble(), 0.0, 0.45);
    else if (key == QStringLiteral("cropBottom")) found->cropBottom = std::clamp(value.toDouble(), 0.0, 0.45);
    else if (key == QStringLiteral("borderWidth")) found->borderWidth = std::clamp(value.toDouble(), 0.0, 32.0);
    else if (key == QStringLiteral("borderColor")) found->borderColor = value.toString();
    else if (key == QStringLiteral("shadowBlur")) found->shadowBlur = std::clamp(value.toDouble(), 0.0, 48.0);
    else if (key == QStringLiteral("shadowColor")) found->shadowColor = value.toString();
    else if (key == QStringLiteral("anchorX")) found->anchorX = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("anchorY")) found->anchorY = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("maskShape")) found->maskShape = value.toString();
    else if (key == QStringLiteral("maskWidth")) found->maskWidth = std::clamp(value.toDouble(), 0.05, 1.0);
    else if (key == QStringLiteral("maskHeight")) found->maskHeight = std::clamp(value.toDouble(), 0.05, 1.0);
    else if (key == QStringLiteral("maskX")) found->maskX = std::clamp(value.toDouble(), -0.5, 0.5);
    else if (key == QStringLiteral("maskY")) found->maskY = std::clamp(value.toDouble(), -0.5, 0.5);
    else if (key == QStringLiteral("maskRotation")) found->maskRotation = value.toDouble();
    else if (key == QStringLiteral("maskFeather")) found->maskFeather = std::clamp(value.toDouble(), 0.0, 0.25);
    else if (key == QStringLiteral("maskCornerRadius")) found->maskCornerRadius = std::clamp(value.toDouble(), 0.0, 0.5);
    else if (key == QStringLiteral("maskOpacity")) found->maskOpacity = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("maskInverted")) found->maskInverted = value.toBool();
    else if (key == QStringLiteral("maskCustomPoints")) found->maskCustomPoints = value.toString();
    else if (key == QStringLiteral("stickerAnim")) found->stickerAnim = value.toString();
    else if (key == QStringLiteral("textTemplateId")) found->textTemplateId = value.toString();
    else if (key == QStringLiteral("fontFamily")) found->fontFamily = value.toString();
    else if (key == QStringLiteral("textFontWeight")) found->textFontWeight = std::clamp(value.toInt(), 300, 900);
    else if (key == QStringLiteral("textAlign")) found->textAlign = value.toString();
    else if (key == QStringLiteral("textLetterSpacing")) found->textLetterSpacing = std::clamp(value.toDouble(), -4.0, 24.0);
    else if (key == QStringLiteral("textLineHeight")) found->textLineHeight = std::clamp(value.toDouble(), 0.8, 2.5);
    else if (key == QStringLiteral("textGradientEnabled")) found->textGradientEnabled = value.toBool();
    else if (key == QStringLiteral("textGradientStart")) found->textGradientStart = value.toString();
    else if (key == QStringLiteral("textGradientEnd")) found->textGradientEnd = value.toString();
    else if (key == QStringLiteral("textShadowColor")) found->textShadowColor = value.toString();
    else if (key == QStringLiteral("textShadowBlur")) found->textShadowBlur = std::clamp(value.toDouble(), 0.0, 32.0);
    else if (key == QStringLiteral("textBgColor")) found->textBgColor = value.toString();
    else if (key == QStringLiteral("textBgOpacity")) found->textBgOpacity = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (key == QStringLiteral("textAnchor")) found->textAnchor = value.toString();
    else if (key == QStringLiteral("textAnimationIn")) found->textAnimationIn = value.toString();
    else if (key == QStringLiteral("textAnimationOut")) found->textAnimationOut = value.toString();
    else if (key == QStringLiteral("textAnimDurationSec")) found->textAnimDurationSec = std::clamp(value.toDouble(), 0.1, 3.0);
    else if (key == QStringLiteral("textAnimEasing")) found->textAnimEasing = value.toString();
    else if (key == QStringLiteral("textColor")) found->textColor = value.toString();
    else if (key == QStringLiteral("textStrokeColor")) found->textStrokeColor = value.toString();
    else if (key == QStringLiteral("textStrokeWidth")) found->textStrokeWidth = std::clamp(value.toDouble(), 0.0, 12.0);
    else if (key == QStringLiteral("textFontSize")) found->textFontSize = std::clamp(value.toInt(), 12, 160);
    else if (key == QStringLiteral("textVertical")) found->textVertical = value.toBool();
    else return false;

    pushSnapshotCommand(QStringLiteral("Edit %1").arg(key), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
    return true;
}

bool TimelineModel::addEffectToClip(const QString& clipId, const QVariantMap& effectInstance) {
    if (clipId.isEmpty() || effectInstance.isEmpty()) return false;
    auto afterTracks = m_tracks;
    ClipItem* found = nullptr;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == clipId) { found = &c; break; }
        }
    }
    if (!found) return false;
    QJsonObject obj = QJsonObject::fromVariantMap(effectInstance);
    QString instId = obj.value(QStringLiteral("instanceId")).toString();
    if (instId.isEmpty()) {
        instId = newId("fx");
        obj.insert(QStringLiteral("instanceId"), instId);
    }
    found->effects.append(obj);
    m_selectedEffectInstanceId = instId;
    m_selectedTransitionId.clear();
    pushSnapshotCommand(QStringLiteral("Add effect"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
    return true;
}

void TimelineModel::selectEffectOnClip(const QString& clipId, const QString& instanceId) {
    m_selectedClipId = clipId;
    m_selectedClipIds = clipId.isEmpty() ? QStringList{} : QStringList{clipId};
    m_selectedEffectInstanceId = instanceId;
    m_selectedTransitionId.clear();
    emit selectionChanged();
}

int TimelineModel::copySelectedClipEffects() {
    const ClipItem* c = findClipConst(m_selectedClipId);
    if (!c || c->effects.isEmpty()) return 0;
    m_copiedEffects = c->effects;
    emit selectionChanged();
    return m_copiedEffects.size();
}

int TimelineModel::pasteEffectsToSelectedClip() {
    if (m_copiedEffects.isEmpty() || m_selectedClipId.isEmpty()) return 0;
    auto afterTracks = m_tracks;
    int pasted = 0;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != m_selectedClipId) continue;
            for (const auto& v : m_copiedEffects) {
                QJsonObject fx = v.toObject();
                fx.insert(QStringLiteral("instanceId"), newId("fx"));
                c.effects.append(fx);
                ++pasted;
            }
        }
    }
    if (pasted > 0) {
        pushSnapshotCommand(QStringLiteral("Paste effects"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
    }
    return pasted;
}

void TimelineModel::setSelectedTransitionId(const QString& id) {
    if (m_selectedTransitionId == id) return;
    m_selectedTransitionId = id;
    if (!id.isEmpty()) {
        m_selectedEffectInstanceId.clear();
    }
    emit selectionChanged();
}

QVariantMap TimelineModel::selectedTransitionVariant() const {
    if (m_selectedTransitionId.isEmpty()) return {};
    for (const auto& t : m_tracks) {
        for (const auto& tr : t.transitions) {
            if (tr.id == m_selectedTransitionId) return tr.toVariantMap();
        }
    }
    return {};
}

void TimelineModel::setSelectedEffectInstanceId(const QString& id) {
    if (m_selectedEffectInstanceId == id) return;
    m_selectedEffectInstanceId = id;
    if (!id.isEmpty()) m_selectedTransitionId.clear();
    emit selectionChanged();
}

QVariantMap TimelineModel::selectedEffectInstanceVariant() const {
    if (m_selectedClipId.isEmpty() || m_selectedEffectInstanceId.isEmpty()) return {};
    const ClipItem* c = findClipConst(m_selectedClipId);
    if (!c) return {};
    for (const auto& v : c->effects) {
        const QJsonObject fx = v.toObject();
        if (fx.value(QStringLiteral("instanceId")).toString() == m_selectedEffectInstanceId) {
            return fx.toVariantMap();
        }
    }
    return {};
}

bool TimelineModel::removeEffectFromClip(const QString& clipId, const QString& instanceId) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            for (int i = 0; i < c.effects.size(); ++i) {
                if (c.effects[i].toObject().value(QStringLiteral("instanceId")).toString() == instanceId) {
                    c.effects.removeAt(i);
                    pushSnapshotCommand(QStringLiteral("Remove effect"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
                    return true;
                }
            }
        }
    }
    return false;
}

bool TimelineModel::toggleEffectEnabled(const QString& clipId, const QString& instanceId) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            for (int i = 0; i < c.effects.size(); ++i) {
                QJsonObject fx = c.effects[i].toObject();
                if (fx.value(QStringLiteral("instanceId")).toString() == instanceId) {
                    fx.insert(QStringLiteral("enabled"), !fx.value(QStringLiteral("enabled")).toBool(true));
                    c.effects[i] = fx;
                    pushSnapshotCommand(QStringLiteral("Toggle effect"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
                    return true;
                }
            }
        }
    }
    return false;
}

bool TimelineModel::moveEffectInStack(const QString& clipId, const QString& instanceId, int delta) {
    if (delta == 0) return false;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            for (int i = 0; i < c.effects.size(); ++i) {
                if (c.effects[i].toObject().value(QStringLiteral("instanceId")).toString() == instanceId) {
                    const int target = std::clamp(i + delta, 0, static_cast<int>(c.effects.size()) - 1);
                    if (target == i) return false;
                    const QJsonValue item = c.effects.takeAt(i);
                    c.effects.insert(target, item);
                    pushSnapshotCommand(QStringLiteral("Reorder effect"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
                    return true;
                }
            }
        }
    }
    return false;
}

bool TimelineModel::updateEffectParam(const QString& clipId, const QString& instanceId,
                                      const QString& paramKey, double value) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            for (int i = 0; i < c.effects.size(); ++i) {
                QJsonObject fx = c.effects[i].toObject();
                if (fx.value(QStringLiteral("instanceId")).toString() == instanceId) {
                    QJsonObject params = fx.value(QStringLiteral("params")).toObject();
                    params.insert(paramKey, value);
                    fx.insert(QStringLiteral("params"), params);
                    c.effects[i] = fx;
                    pushSnapshotCommand(QStringLiteral("Edit effect"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
                    return true;
                }
            }
        }
    }
    return false;
}

bool TimelineModel::resetClipEffects(const QString& clipId) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id == clipId && !c.effects.isEmpty()) {
                c.effects = QJsonArray{};
                pushSnapshotCommand(QStringLiteral("Reset effects"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
                return true;
            }
        }
    }
    return false;
}

bool TimelineModel::resetClipColor(const QString& clipId) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            c.exposure = 0.0; c.contrast = 1.0; c.highlights = 0.0; c.shadows = 0.0;
            c.whites = 0.0; c.blacks = 0.0; c.saturation = 1.0; c.vibrance = 0.0;
            c.temperature = 0.0; c.tint = 0.0;
            c.liftR = c.liftG = c.liftB = 0.0;
            c.gammaR = c.gammaG = c.gammaB = 0.0;
            c.gainR = c.gainG = c.gainB = 0.0;
            c.lutPath.clear();
            pushSnapshotCommand(QStringLiteral("Reset color"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

QString TimelineModel::groupSelectedClips() {
    if (m_selectedClipIds.size() < 2) return {};
    const QString gid = newId("grp");
    auto afterTracks = m_tracks;
    const QSet<QString> sel(m_selectedClipIds.begin(), m_selectedClipIds.end());
    int count = 0;
    for (auto& t : afterTracks) {
        for (auto& c : t.clips) {
            if (sel.contains(c.id)) {
                c.groupId = gid;
                ++count;
            }
        }
    }
    if (count < 2) return {};
    pushSnapshotCommand(QStringLiteral("Group clips"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
    return gid;
}

void TimelineModel::ungroupSelectedClips() {
    if (m_selectedClipIds.isEmpty()) return;
    auto afterTracks = m_tracks;
    QSet<QString> gids;
    const QSet<QString> sel(m_selectedClipIds.begin(), m_selectedClipIds.end());
    for (const auto& t : afterTracks) {
        for (const auto& c : t.clips) {
            if (sel.contains(c.id) && !c.groupId.isEmpty()) gids.insert(c.groupId);
        }
    }
    if (gids.isEmpty()) return;
    for (auto& t : afterTracks) {
        for (auto& c : t.clips) {
            if (gids.contains(c.groupId)) c.groupId.clear();
        }
    }
    pushSnapshotCommand(QStringLiteral("Ungroup clips"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
}

bool TimelineModel::linkClips(const QString& clipIdA, const QString& clipIdB) {
    if (clipIdA.isEmpty() || clipIdB.isEmpty() || clipIdA == clipIdB) return false;
    auto afterTracks = m_tracks;
    ClipItem* a = nullptr;
    ClipItem* b = nullptr;
    for (auto& t : afterTracks) {
        for (auto& c : t.clips) {
            if (c.id == clipIdA) a = &c;
            if (c.id == clipIdB) b = &c;
        }
    }
    if (!a || !b) return false;
    a->linkedClipId = b->id;
    b->linkedClipId = a->id;
    pushSnapshotCommand(QStringLiteral("Link clips"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
    return true;
}

void TimelineModel::unlinkClip(const QString& clipId) {
    auto afterTracks = m_tracks;
    QString peer;
    for (auto& t : afterTracks) {
        for (auto& c : t.clips) {
            if (c.id == clipId && !c.linkedClipId.isEmpty()) {
                peer = c.linkedClipId;
                c.linkedClipId.clear();
            }
        }
    }
    if (peer.isEmpty()) return;
    for (auto& t : afterTracks) {
        for (auto& c : t.clips) {
            if (c.id == peer || c.linkedClipId == clipId) c.linkedClipId.clear();
        }
    }
    pushSnapshotCommand(QStringLiteral("Unlink clips"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
}

QString TimelineModel::createCompoundClipFromSelection(const QString& name) {
    QStringList seeds = m_selectedClipIds;
    if (seeds.isEmpty() && !m_selectedClipId.isEmpty()) seeds.append(m_selectedClipId);
    if (seeds.isEmpty()) return {};
    auto afterTracks = m_tracks;
    const QSet<QString> sel(seeds.begin(), seeds.end());

    QJsonArray nested;
    int64_t minStart = INT64_MAX;
    int64_t maxEnd = 0;
    QString targetTrackId;
    QString thumb;

    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (int i = t.clips.size() - 1; i >= 0; --i) {
            if (sel.contains(t.clips[i].id)) {
                const ClipItem& c = t.clips[i];
                nested.append(c.toJson());
                minStart = std::min(minStart, c.startTicks);
                maxEnd = std::max(maxEnd, c.startTicks + c.durationTicks);
                if (targetTrackId.isEmpty()) targetTrackId = t.id;
                if (thumb.isEmpty()) thumb = c.thumbnailPath;
                t.clips.removeAt(i);
            }
        }
    }
    if (nested.isEmpty() || targetTrackId.isEmpty()) return {};

    ClipItem comp;
    comp.id = newId("cmp");
    comp.trackId = targetTrackId;
    comp.name = name.isEmpty() ? QStringLiteral("Compound Clip") : name;
    comp.kind = QStringLiteral("video");
    comp.thumbnailPath = thumb;
    comp.startTicks = minStart;
    comp.durationTicks = std::max<int64_t>(RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks, maxEnd - minStart);
    comp.isCompound = true;
    comp.nestedClips = nested;

    for (auto& t : afterTracks) {
        if (t.id == targetTrackId) {
            t.clips.append(comp);
            break;
        }
    }
    pushSnapshotCommand(QStringLiteral("Create compound clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, comp.id);
    return comp.id;
}

bool TimelineModel::expandCompoundClip(const QString& clipId) {
    auto afterTracks = m_tracks;
    QJsonArray nested;
    bool found = false;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (int i = 0; i < t.clips.size(); ++i) {
            if (t.clips[i].id == clipId && t.clips[i].isCompound) {
                nested = t.clips[i].nestedClips;
                t.clips.removeAt(i);
                found = true;
                break;
            }
        }
        if (found) break;
    }
    if (!found || nested.isEmpty()) return false;
    QString lastRestored;
    for (const auto& v : nested) {
        ClipItem c = ClipItem::fromJson(v.toObject());
        lastRestored = c.id;
        bool placed = false;
        for (auto& t : afterTracks) {
            if (t.id == c.trackId && !t.locked) {
                t.clips.append(c);
                placed = true;
                break;
            }
        }
        if (!placed && !afterTracks.isEmpty()) {
            afterTracks.first().clips.append(c);
        }
    }
    pushSnapshotCommand(QStringLiteral("Expand compound clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, lastRestored);
    return true;
}

QString TimelineModel::addMarkerAtPlayhead(const QString& label) {
    auto afterMarkers = m_markers;
    MarkerItem mk;
    mk.id = newId("mrk");
    mk.label = label.isEmpty() ? QStringLiteral("Marker %1").arg(afterMarkers.size() + 1) : label;
    mk.color = QStringLiteral("#38BDF8");
    mk.positionTicks = m_playheadTicks;
    afterMarkers.append(mk);
    pushSnapshotCommand(QStringLiteral("Add marker"), m_tracks, m_markers, m_selectedClipId, m_tracks, afterMarkers, m_selectedClipId);
    return mk.id;
}

bool TimelineModel::removeMarker(const QString& markerId) {
    auto afterMarkers = m_markers;
    for (int i = 0; i < afterMarkers.size(); ++i) {
        if (afterMarkers[i].id == markerId) {
            afterMarkers.removeAt(i);
            pushSnapshotCommand(QStringLiteral("Remove marker"), m_tracks, m_markers, m_selectedClipId, m_tracks, afterMarkers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

void TimelineModel::setInPointAtPlayhead() {
    m_inPointTicks = m_playheadTicks;
    if (m_outPointTicks >= 0 && m_outPointTicks <= m_inPointTicks) m_outPointTicks = -1;
    emit timelineChanged();
}

void TimelineModel::setOutPointAtPlayhead() {
    m_outPointTicks = m_playheadTicks;
    if (m_inPointTicks >= 0 && m_outPointTicks <= m_inPointTicks) m_inPointTicks = -1;
    emit timelineChanged();
}

void TimelineModel::clearInOutRange() {
    m_inPointTicks = -1;
    m_outPointTicks = -1;
    emit timelineChanged();
}

QString TimelineModel::addTransitionAtSelectedCut(const QString& type, const QString& label, double durationSec) {
    auto afterTracks = m_tracks;
    QString targetClipId = m_selectedClipId;
    if (targetClipId.isEmpty()) {
        // Fallback: pick video clip closest to playhead
        for (const auto& t : afterTracks) {
            if (t.locked || (t.kind != TrackKind::Video && t.kind != TrackKind::Image)) continue;
            for (const auto& c : t.clips) {
                if (m_playheadTicks >= c.startTicks && m_playheadTicks <= c.startTicks + c.durationTicks) {
                    targetClipId = c.id;
                    break;
                }
            }
            if (!targetClipId.isEmpty()) break;
        }
    }
    if (targetClipId.isEmpty()) return {};
    for (auto& t : afterTracks) {
        if (t.locked || (t.kind != TrackKind::Video && t.kind != TrackKind::Image)) continue;
        for (const auto& c : t.clips) {
            if (c.id == targetClipId) {
                const int64_t maxDur = std::max<int64_t>(12000LL, c.durationTicks);
                const int64_t dur = std::min(maxDur, RationalTime::fromSeconds(std::clamp(durationSec, 0.2, 5.0)).ticks);
                TransitionItem tr;
                tr.id = newId("trs");
                tr.trackId = t.id;
                tr.type = type;
                tr.label = label;
                tr.startTicks = std::max<int64_t>(0, c.startTicks + c.durationTicks - dur / 2);
                tr.durationTicks = dur;
                t.transitions.append(tr);
                m_selectedTransitionId = tr.id;
                m_selectedEffectInstanceId.clear();
                pushSnapshotCommand(QStringLiteral("Add %1").arg(label), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, targetClipId);
                return tr.id;
            }
        }
    }
    return {};
}

QString TimelineModel::addDissolveAtSelectedCut() {
    return addTransitionAtSelectedCut(QStringLiteral("cross_dissolve"), QStringLiteral("Cross Dissolve"), 1.0);
}

bool TimelineModel::moveTransition(const QString& transitionId, qlonglong newStartTicks) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& tr : t.transitions) {
            if (tr.id != transitionId) continue;
            const int64_t target = std::max<int64_t>(0, snapTicks(newStartTicks));
            if (target == tr.startTicks) return false;
            tr.startTicks = target;
            pushSnapshotCommand(QStringLiteral("Move transition"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

bool TimelineModel::resizeTransition(const QString& transitionId, qlonglong newStartTicks, qlonglong newDurationTicks) {
    const int64_t minDur = RationalTime::fromSeconds(0.15).ticks;
    const int64_t maxDur = RationalTime::fromSeconds(6.0).ticks;
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& tr : t.transitions) {
            if (tr.id != transitionId) continue;
            const int64_t s = std::max<int64_t>(0, newStartTicks);
            const int64_t d = std::clamp<int64_t>(newDurationTicks, minDur, maxDur);
            if (tr.startTicks == s && tr.durationTicks == d) return false;
            tr.startTicks = s;
            tr.durationTicks = d;
            pushSnapshotCommand(QStringLiteral("Resize transition"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

bool TimelineModel::replaceTransition(const QString& transitionId, const QString& newType, const QString& newLabel) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& tr : t.transitions) {
            if (tr.id != transitionId) continue;
            tr.type = newType;
            tr.label = newLabel;
            pushSnapshotCommand(QStringLiteral("Replace transition"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

bool TimelineModel::updateTransitionProperty(const QString& transitionId, const QString& key, const QVariant& value) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& tr : t.transitions) {
            if (tr.id != transitionId) continue;
            if (key == QStringLiteral("type")) tr.type = value.toString();
            else if (key == QStringLiteral("label")) tr.label = value.toString();
            else if (key == QStringLiteral("durationTicks")) tr.durationTicks = std::clamp<int64_t>(value.toLongLong(), 9000LL, 360000LL);
            else if (key == QStringLiteral("startTicks")) tr.startTicks = std::max<int64_t>(0, value.toLongLong());
            else if (key == QStringLiteral("softness")) tr.softness = std::clamp(value.toDouble(), 0.0, 1.0);
            else if (key == QStringLiteral("color")) tr.color = value.toString();
            else if (key == QStringLiteral("enabled")) tr.enabled = value.toBool();
            else return false;
            pushSnapshotCommand(QStringLiteral("Edit transition"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

bool TimelineModel::toggleTransitionEnabled(const QString& transitionId) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& tr : t.transitions) {
            if (tr.id != transitionId) continue;
            tr.enabled = !tr.enabled;
            pushSnapshotCommand(QStringLiteral("Toggle transition"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
            return true;
        }
    }
    return false;
}

bool TimelineModel::removeTransition(const QString& transitionId) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (int i = 0; i < t.transitions.size(); ++i) {
            if (t.transitions[i].id == transitionId) {
                t.transitions.removeAt(i);
                if (m_selectedTransitionId == transitionId) m_selectedTransitionId.clear();
                pushSnapshotCommand(QStringLiteral("Remove transition"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
                return true;
            }
        }
    }
    return false;
}

QString TimelineModel::addOrUpdateKeyframe(const QString& clipId, const QString& property,
                                           qlonglong relTimeTicks, double value,
                                           const QString& easing) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            const int64_t clampedTime = std::clamp<int64_t>(relTimeTicks, 0, c.durationTicks);
            QString kfId;
            for (auto& kf : c.keyframes) {
                if (kf.property == property && std::abs(kf.timeTicks - clampedTime) <= 500) {
                    kf.value = value;
                    kf.easing = easing;
                    kfId = kf.id;
                    break;
                }
            }
            if (kfId.isEmpty()) {
                KeyframeItem kf;
                kf.id = newId("kf");
                kf.property = property;
                kf.timeTicks = clampedTime;
                kf.value = value;
                kf.easing = easing;
                c.keyframes.append(kf);
                kfId = kf.id;
            }
            std::sort(c.keyframes.begin(), c.keyframes.end(), [](const KeyframeItem& a, const KeyframeItem& b) {
                return a.timeTicks < b.timeTicks;
            });
            pushSnapshotCommand(QStringLiteral("Set keyframe (%1)").arg(property), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
            return kfId;
        }
    }
    return {};
}

bool TimelineModel::removeKeyframe(const QString& clipId, const QString& keyframeId) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            for (int i = 0; i < c.keyframes.size(); ++i) {
                if (c.keyframes[i].id == keyframeId) {
                    c.keyframes.removeAt(i);
                    pushSnapshotCommand(QStringLiteral("Remove keyframe"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
                    return true;
                }
            }
        }
    }
    return false;
}

bool TimelineModel::setKeyframeEasing(const QString& clipId, const QString& keyframeId, const QString& easing) {
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != clipId) continue;
            for (auto& kf : c.keyframes) {
                if (kf.id == keyframeId) {
                    kf.easing = easing;
                    pushSnapshotCommand(QStringLiteral("Change keyframe easing"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
                    return true;
                }
            }
        }
    }
    return false;
}

int TimelineModel::copySelectedClipKeyframes(const QString& property) {
    const ClipItem* c = findClipConst(m_selectedClipId);
    if (!c) return 0;
    m_copiedKeyframes.clear();
    for (const auto& kf : c->keyframes) {
        if (property.isEmpty() || property == QStringLiteral("All") || kf.property == property) {
            m_copiedKeyframes.append(kf);
        }
    }
    emit selectionChanged();
    return m_copiedKeyframes.size();
}

int TimelineModel::pasteKeyframesToSelectedClip(const QString& propertyOverride) {
    if (m_copiedKeyframes.isEmpty() || m_selectedClipId.isEmpty()) return 0;
    auto afterTracks = m_tracks;
    int pasted = 0;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (auto& c : t.clips) {
            if (c.id != m_selectedClipId) continue;
            for (const auto& src : m_copiedKeyframes) {
                KeyframeItem copy = src;
                copy.id = newId("kf");
                if (!propertyOverride.isEmpty() && propertyOverride != QStringLiteral("All")) {
                    copy.property = propertyOverride;
                }
                copy.timeTicks = std::clamp<int64_t>(copy.timeTicks, 0, c.durationTicks);
                c.keyframes.append(copy);
                ++pasted;
            }
            std::sort(c.keyframes.begin(), c.keyframes.end(), [](const KeyframeItem& a, const KeyframeItem& b) {
                return a.timeTicks < b.timeTicks;
            });
        }
    }
    if (pasted > 0) {
        pushSnapshotCommand(QStringLiteral("Paste keyframes"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
    }
    return pasted;
}

double TimelineModel::applyEasing(const QString& easing, double t, double x1, double y1, double x2, double y2) {
    const double u = std::clamp(t, 0.0, 1.0);
    if (easing == QStringLiteral("hold")) return (u >= 1.0) ? 1.0 : 0.0;
    if (easing == QStringLiteral("ease_in")) return u * u;
    if (easing == QStringLiteral("ease_out")) return 1.0 - (1.0 - u) * (1.0 - u);
    if (easing == QStringLiteral("ease_in_out")) {
        return (u < 0.5) ? (2.0 * u * u) : (1.0 - std::pow(-2.0 * u + 2.0, 2.0) / 2.0);
    }
    if (easing == QStringLiteral("bezier")) return solveCubicBezier(u, x1, y1, x2, y2);
    return u;
}

double TimelineModel::evaluatePropertyAt(const QString& clipId, const QString& property, qlonglong timelineTicks) const {
    const ClipItem* c = findClipConst(clipId);
    if (!c) return 0.0;

    QList<KeyframeItem> kfs;
    for (const auto& kf : c->keyframes) {
        if (kf.property == property) kfs.append(kf);
    }
    if (kfs.isEmpty()) {
        return c->basePropertyValue(property);
    }
    std::sort(kfs.begin(), kfs.end(), [](const KeyframeItem& a, const KeyframeItem& b) {
        return a.timeTicks < b.timeTicks;
    });
    const int64_t rel = static_cast<int64_t>(timelineTicks) - c->startTicks;
    if (rel <= kfs.first().timeTicks) return kfs.first().value;
    if (rel >= kfs.last().timeTicks) return kfs.last().value;

    for (int i = 0; i + 1 < kfs.size(); ++i) {
        const auto& a = kfs[i];
        const auto& b = kfs[i + 1];
        if (rel >= a.timeTicks && rel <= b.timeTicks) {
            const double span = std::max(1.0, static_cast<double>(b.timeTicks - a.timeTicks));
            const double t = static_cast<double>(rel - a.timeTicks) / span;
            const double e = applyEasing(a.easing, t, a.bezierX1, a.bezierY1, a.bezierX2, a.bezierY2);
            return a.value + (b.value - a.value) * e;
        }
    }
    return kfs.last().value;
}

void TimelineModel::stepFrames(int deltaFrames) {
    const int64_t frameTicks = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    setPlayheadTicks(static_cast<qlonglong>(std::max<int64_t>(0, m_playheadTicks + frameTicks * deltaFrames)));
}

QString TimelineModel::formatTicksShort(qlonglong ticks) const {
    return RationalTime::formatShort(static_cast<int64_t>(ticks));
}

QString TimelineModel::formatTicksTimecode(qlonglong ticks) const {
    return RationalTime::formatTimecode(static_cast<int64_t>(ticks), m_fpsNum, m_fpsDen);
}

QVariantMap TimelineModel::findClip(const QString& clipId) const {
    const ClipItem* c = findClipConst(clipId);
    return c ? c->toVariantMap() : QVariantMap{};
}

QString TimelineModel::firstTrackIdByKind(const QString& kindStr) const {
    const TrackKind k = trackKindFromString(kindStr);
    for (const auto& t : m_tracks) {
        if (t.kind == k) return t.id;
    }
    return m_tracks.isEmpty() ? QString() : m_tracks.first().id;
}

} // namespace orstudio
