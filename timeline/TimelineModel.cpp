#include "timeline/TimelineModel.h"
#include "core/RationalTime.h"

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
    m_selectedClipId.clear();
    m_selectedTrackId.clear();
    m_coverPath.clear();

    // Default stack matching lower-ui-timeline-design.png hierarchy:
    // Text track -> Graphics/Image overlay -> Overlay Video -> Main Video -> Audio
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
    if (m_selectedClipId == id) return;
    m_selectedClipId = id;
    const TrackItem* tr = nullptr;
    if (findClipConst(id, &tr) && tr) {
        m_selectedTrackId = tr->id;
    }
    emit selectionChanged();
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
    const auto beforeTracks = m_tracks;
    const auto beforeMarkers = m_markers;
    const auto beforeSel = m_selectedClipId;

    TrackItem t;
    t.id = newId("trk");
    t.kind = trackKindFromString(kindStr);
    t.heightPx = (t.kind == TrackKind::Text || t.kind == TrackKind::Subtitle) ? 30 : 54;
    t.name = name.isEmpty() ? QStringLiteral("%1 %2").arg(kindStr.left(1).toUpper() + kindStr.mid(1)).arg(m_tracks.size() + 1) : name;

    auto afterTracks = m_tracks;
    if (t.kind == TrackKind::Text || t.kind == TrackKind::Subtitle) {
        afterTracks.prepend(t);
    } else if (t.kind == TrackKind::Audio) {
        afterTracks.append(t);
    } else {
        int insertPos = 0;
        for (int i = 0; i < afterTracks.size(); ++i) {
            if (afterTracks[i].kind == TrackKind::Text || afterTracks[i].kind == TrackKind::Subtitle) {
                insertPos = i + 1;
            }
        }
        afterTracks.insert(insertPos, t);
    }
    pushSnapshotCommand(QStringLiteral("Add track"), beforeTracks, beforeMarkers, beforeSel, afterTracks, beforeMarkers, beforeSel);
    return t.id;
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
    TrackItem* tr = nullptr;
    ClipItem* found = nullptr;
    for (auto& t : afterTracks) {
        for (auto& c : t.clips) {
            if (c.id == clipId) {
                found = &c;
                tr = &t;
                break;
            }
        }
    }
    if (!found || !tr || tr->locked) return false;
    const int64_t target = applySnap ? static_cast<int64_t>(snapTicks(newStartTicks, clipId))
                                     : std::max<int64_t>(0, static_cast<int64_t>(newStartTicks));
    if (found->startTicks == target) return false;
    found->startTicks = target;
    pushSnapshotCommand(QStringLiteral("Move clip"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, clipId);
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

bool TimelineModel::splitClipAtPlayhead(const QString& clipId) {
    const QString targetId = clipId.isEmpty() ? m_selectedClipId : clipId;
    const int64_t minDur = RationalTime::fromFrames(1, m_fpsNum, m_fpsDen).ticks;
    auto afterTracks = m_tracks;
    QString rightId;

    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (int i = 0; i < t.clips.size(); ++i) {
            auto& c = t.clips[i];
            const bool match = targetId.isEmpty()
                                   ? (m_playheadTicks > c.startTicks + minDur && m_playheadTicks < c.startTicks + c.durationTicks - minDur)
                                   : (c.id == targetId);
            if (!match) continue;
            if (m_playheadTicks <= c.startTicks + minDur || m_playheadTicks >= c.startTicks + c.durationTicks - minDur) {
                return false;
            }
            const int64_t leftDur = m_playheadTicks - c.startTicks;
            ClipItem right = c;
            right.id = newId("clp");
            right.startTicks = m_playheadTicks;
            right.durationTicks = c.durationTicks - leftDur;
            right.sourceInTicks = c.sourceInTicks + leftDur;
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
    if (m_selectedClipId.isEmpty()) return false;
    auto afterTracks = m_tracks;
    bool removed = false;
    for (auto& t : afterTracks) {
        if (t.locked) continue;
        for (int i = 0; i < t.clips.size(); ++i) {
            if (t.clips[i].id == m_selectedClipId) {
                const int64_t delStart = t.clips[i].startTicks;
                const int64_t delDur = t.clips[i].durationTicks;
                t.clips.removeAt(i);
                if (ripple || m_rippleEnabled) {
                    for (auto& c : t.clips) {
                        if (c.startTicks > delStart) {
                            c.startTicks = std::max<int64_t>(0, c.startTicks - delDur);
                        }
                    }
                }
                removed = true;
                break;
            }
        }
        if (removed) break;
    }
    if (!removed) return false;
    pushSnapshotCommand(ripple ? QStringLiteral("Ripple delete clip") : QStringLiteral("Delete clip"),
                        m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, QString());
    return true;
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
    else if (key == QStringLiteral("fadeInSec")) found->fadeInSec = std::max(0.0, value.toDouble());
    else if (key == QStringLiteral("fadeOutSec")) found->fadeOutSec = std::max(0.0, value.toDouble());
    else if (key == QStringLiteral("textContent")) found->textContent = value.toString();
    else if (key == QStringLiteral("disabled")) found->disabled = value.toBool();
    else if (key == QStringLiteral("exposure")) found->exposure = std::clamp(value.toDouble(), -4.0, 4.0);
    else if (key == QStringLiteral("contrast")) found->contrast = std::clamp(value.toDouble(), 0.0, 3.0);
    else if (key == QStringLiteral("highlights")) found->highlights = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("shadows")) found->shadows = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QStringLiteral("saturation")) found->saturation = std::clamp(value.toDouble(), 0.0, 3.0);
    else if (key == QStringLiteral("temperature")) found->temperature = std::clamp(value.toDouble(), -1.0, 1.0);
    else return false;

    pushSnapshotCommand(QStringLiteral("Edit %1").arg(key), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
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

QString TimelineModel::addDissolveAtSelectedCut() {
    if (m_selectedClipId.isEmpty()) return {};
    auto afterTracks = m_tracks;
    for (auto& t : afterTracks) {
        if (t.locked || t.kind != TrackKind::Video) continue;
        for (const auto& c : t.clips) {
            if (c.id == m_selectedClipId) {
                const int64_t dur = RationalTime::fromSeconds(1.0).ticks;
                TransitionItem tr;
                tr.id = newId("trs");
                tr.trackId = t.id;
                tr.type = QStringLiteral("dissolve");
                tr.label = QStringLiteral("Cross Dissolve");
                tr.startTicks = std::max<int64_t>(0, c.startTicks + c.durationTicks - dur / 2);
                tr.durationTicks = dur;
                t.transitions.append(tr);
                pushSnapshotCommand(QStringLiteral("Add dissolve"), m_tracks, m_markers, m_selectedClipId, afterTracks, m_markers, m_selectedClipId);
                return tr.id;
            }
        }
    }
    return {};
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
