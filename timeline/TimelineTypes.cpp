#include "timeline/TimelineTypes.h"

namespace orstudio {

QJsonObject ClipItem::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("trackId"), trackId);
    o.insert(QStringLiteral("mediaId"), mediaId);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("kind"), kind);
    o.insert(QStringLiteral("sourcePath"), sourcePath);
    o.insert(QStringLiteral("thumbnailPath"), thumbnailPath);
    QJsonArray fsArr;
    for (const auto& f : filmstripFrames) fsArr.append(f);
    o.insert(QStringLiteral("filmstripFrames"), fsArr);
    o.insert(QStringLiteral("startTicks"), static_cast<double>(startTicks));
    o.insert(QStringLiteral("durationTicks"), static_cast<double>(durationTicks));
    o.insert(QStringLiteral("sourceInTicks"), static_cast<double>(sourceInTicks));
    o.insert(QStringLiteral("speed"), speed);
    o.insert(QStringLiteral("reversed"), reversed);
    o.insert(QStringLiteral("freezeFrameSec"), freezeFrameSec);
    o.insert(QStringLiteral("opacity"), opacity);
    o.insert(QStringLiteral("scale"), scale);
    o.insert(QStringLiteral("rotation"), rotation);
    o.insert(QStringLiteral("posX"), posX);
    o.insert(QStringLiteral("posY"), posY);
    o.insert(QStringLiteral("volume"), volume);
    o.insert(QStringLiteral("fadeInSec"), fadeInSec);
    o.insert(QStringLiteral("fadeOutSec"), fadeOutSec);
    o.insert(QStringLiteral("textContent"), textContent);
    o.insert(QStringLiteral("linkedClipId"), linkedClipId);
    o.insert(QStringLiteral("groupId"), groupId);
    o.insert(QStringLiteral("disabled"), disabled);
    o.insert(QStringLiteral("exposure"), exposure);
    o.insert(QStringLiteral("contrast"), contrast);
    o.insert(QStringLiteral("highlights"), highlights);
    o.insert(QStringLiteral("shadows"), shadows);
    o.insert(QStringLiteral("saturation"), saturation);
    o.insert(QStringLiteral("temperature"), temperature);
    return o;
}

ClipItem ClipItem::fromJson(const QJsonObject& obj) {
    ClipItem c;
    c.id = obj.value(QStringLiteral("id")).toString();
    c.trackId = obj.value(QStringLiteral("trackId")).toString();
    c.mediaId = obj.value(QStringLiteral("mediaId")).toString();
    c.name = obj.value(QStringLiteral("name")).toString();
    c.kind = obj.value(QStringLiteral("kind")).toString(QStringLiteral("video"));
    c.sourcePath = obj.value(QStringLiteral("sourcePath")).toString();
    c.thumbnailPath = obj.value(QStringLiteral("thumbnailPath")).toString();
    const QJsonArray fsArr = obj.value(QStringLiteral("filmstripFrames")).toArray();
    for (const auto& v : fsArr) {
        const QString p = v.toString();
        if (!p.isEmpty()) c.filmstripFrames.append(p);
    }
    c.startTicks = static_cast<int64_t>(obj.value(QStringLiteral("startTicks")).toDouble());
    c.durationTicks = static_cast<int64_t>(obj.value(QStringLiteral("durationTicks")).toDouble());
    c.sourceInTicks = static_cast<int64_t>(obj.value(QStringLiteral("sourceInTicks")).toDouble());
    c.speed = obj.value(QStringLiteral("speed")).toDouble(1.0);
    c.reversed = obj.value(QStringLiteral("reversed")).toBool(false);
    c.freezeFrameSec = obj.value(QStringLiteral("freezeFrameSec")).toDouble(-1.0);
    c.opacity = obj.value(QStringLiteral("opacity")).toDouble(1.0);
    c.scale = obj.value(QStringLiteral("scale")).toDouble(1.0);
    c.rotation = obj.value(QStringLiteral("rotation")).toDouble(0.0);
    c.posX = obj.value(QStringLiteral("posX")).toDouble(0.0);
    c.posY = obj.value(QStringLiteral("posY")).toDouble(0.0);
    c.volume = obj.value(QStringLiteral("volume")).toDouble(1.0);
    c.fadeInSec = obj.value(QStringLiteral("fadeInSec")).toDouble(0.0);
    c.fadeOutSec = obj.value(QStringLiteral("fadeOutSec")).toDouble(0.0);
    c.textContent = obj.value(QStringLiteral("textContent")).toString();
    c.linkedClipId = obj.value(QStringLiteral("linkedClipId")).toString();
    c.groupId = obj.value(QStringLiteral("groupId")).toString();
    c.disabled = obj.value(QStringLiteral("disabled")).toBool(false);
    c.exposure = obj.value(QStringLiteral("exposure")).toDouble(0.0);
    c.contrast = obj.value(QStringLiteral("contrast")).toDouble(1.0);
    c.highlights = obj.value(QStringLiteral("highlights")).toDouble(0.0);
    c.shadows = obj.value(QStringLiteral("shadows")).toDouble(0.0);
    c.saturation = obj.value(QStringLiteral("saturation")).toDouble(1.0);
    c.temperature = obj.value(QStringLiteral("temperature")).toDouble(0.0);
    return c;
}

QVariantMap ClipItem::toVariantMap() const {
    QVariantMap m;
    m.insert(QStringLiteral("id"), id);
    m.insert(QStringLiteral("trackId"), trackId);
    m.insert(QStringLiteral("mediaId"), mediaId);
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("kind"), kind);
    m.insert(QStringLiteral("sourcePath"), sourcePath);
    m.insert(QStringLiteral("thumbnailPath"), thumbnailPath);
    m.insert(QStringLiteral("filmstripFrames"), filmstripFrames);
    m.insert(QStringLiteral("waveformPeaks"), waveformPeaks);
    m.insert(QStringLiteral("startTicks"), static_cast<qlonglong>(startTicks));
    m.insert(QStringLiteral("durationTicks"), static_cast<qlonglong>(durationTicks));
    m.insert(QStringLiteral("sourceInTicks"), static_cast<qlonglong>(sourceInTicks));
    m.insert(QStringLiteral("speed"), speed);
    m.insert(QStringLiteral("reversed"), reversed);
    m.insert(QStringLiteral("freezeFrameSec"), freezeFrameSec);
    m.insert(QStringLiteral("opacity"), opacity);
    m.insert(QStringLiteral("scale"), scale);
    m.insert(QStringLiteral("rotation"), rotation);
    m.insert(QStringLiteral("posX"), posX);
    m.insert(QStringLiteral("posY"), posY);
    m.insert(QStringLiteral("volume"), volume);
    m.insert(QStringLiteral("fadeInSec"), fadeInSec);
    m.insert(QStringLiteral("fadeOutSec"), fadeOutSec);
    m.insert(QStringLiteral("textContent"), textContent);
    m.insert(QStringLiteral("linkedClipId"), linkedClipId);
    m.insert(QStringLiteral("groupId"), groupId);
    m.insert(QStringLiteral("disabled"), disabled);
    m.insert(QStringLiteral("exposure"), exposure);
    m.insert(QStringLiteral("contrast"), contrast);
    m.insert(QStringLiteral("highlights"), highlights);
    m.insert(QStringLiteral("shadows"), shadows);
    m.insert(QStringLiteral("saturation"), saturation);
    m.insert(QStringLiteral("temperature"), temperature);
    return m;
}

QJsonObject TransitionItem::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("trackId"), trackId);
    o.insert(QStringLiteral("type"), type);
    o.insert(QStringLiteral("label"), label);
    o.insert(QStringLiteral("startTicks"), static_cast<double>(startTicks));
    o.insert(QStringLiteral("durationTicks"), static_cast<double>(durationTicks));
    return o;
}

TransitionItem TransitionItem::fromJson(const QJsonObject& obj) {
    TransitionItem t;
    t.id = obj.value(QStringLiteral("id")).toString();
    t.trackId = obj.value(QStringLiteral("trackId")).toString();
    t.type = obj.value(QStringLiteral("type")).toString(QStringLiteral("dissolve"));
    t.label = obj.value(QStringLiteral("label")).toString(QStringLiteral("Cross Dissolve"));
    t.startTicks = static_cast<int64_t>(obj.value(QStringLiteral("startTicks")).toDouble());
    t.durationTicks = static_cast<int64_t>(obj.value(QStringLiteral("durationTicks")).toDouble());
    return t;
}

QVariantMap TransitionItem::toVariantMap() const {
    QVariantMap m;
    m.insert(QStringLiteral("id"), id);
    m.insert(QStringLiteral("trackId"), trackId);
    m.insert(QStringLiteral("type"), type);
    m.insert(QStringLiteral("label"), label);
    m.insert(QStringLiteral("startTicks"), static_cast<qlonglong>(startTicks));
    m.insert(QStringLiteral("durationTicks"), static_cast<qlonglong>(durationTicks));
    return m;
}

QJsonObject TrackItem::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("kind"), trackKindToString(kind));
    o.insert(QStringLiteral("locked"), locked);
    o.insert(QStringLiteral("visible"), visible);
    o.insert(QStringLiteral("muted"), muted);
    o.insert(QStringLiteral("solo"), solo);
    o.insert(QStringLiteral("syncLocked"), syncLocked);
    o.insert(QStringLiteral("volume"), volume);
    o.insert(QStringLiteral("pan"), pan);
    o.insert(QStringLiteral("heightPx"), heightPx);
    o.insert(QStringLiteral("isMainTrack"), isMainTrack);
    QJsonArray clipArr;
    for (const auto& c : clips) clipArr.append(c.toJson());
    o.insert(QStringLiteral("clips"), clipArr);
    QJsonArray trArr;
    for (const auto& t : transitions) trArr.append(t.toJson());
    o.insert(QStringLiteral("transitions"), trArr);
    return o;
}

TrackItem TrackItem::fromJson(const QJsonObject& obj) {
    TrackItem t;
    t.id = obj.value(QStringLiteral("id")).toString();
    t.name = obj.value(QStringLiteral("name")).toString();
    t.kind = trackKindFromString(obj.value(QStringLiteral("kind")).toString());
    t.locked = obj.value(QStringLiteral("locked")).toBool(false);
    t.visible = obj.value(QStringLiteral("visible")).toBool(true);
    t.muted = obj.value(QStringLiteral("muted")).toBool(false);
    t.solo = obj.value(QStringLiteral("solo")).toBool(false);
    t.syncLocked = obj.value(QStringLiteral("syncLocked")).toBool(true);
    t.volume = obj.value(QStringLiteral("volume")).toDouble(1.0);
    t.pan = obj.value(QStringLiteral("pan")).toDouble(0.0);
    t.heightPx = obj.value(QStringLiteral("heightPx")).toInt(56);
    t.isMainTrack = obj.value(QStringLiteral("isMainTrack")).toBool(false);
    const QJsonArray clipArr = obj.value(QStringLiteral("clips")).toArray();
    for (const auto& v : clipArr) t.clips.append(ClipItem::fromJson(v.toObject()));
    const QJsonArray trArr = obj.value(QStringLiteral("transitions")).toArray();
    for (const auto& v : trArr) t.transitions.append(TransitionItem::fromJson(v.toObject()));
    return t;
}

QVariantMap TrackItem::toVariantMap() const {
    QVariantMap m;
    m.insert(QStringLiteral("id"), id);
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("kind"), trackKindToString(kind));
    m.insert(QStringLiteral("locked"), locked);
    m.insert(QStringLiteral("visible"), visible);
    m.insert(QStringLiteral("muted"), muted);
    m.insert(QStringLiteral("solo"), solo);
    m.insert(QStringLiteral("syncLocked"), syncLocked);
    m.insert(QStringLiteral("volume"), volume);
    m.insert(QStringLiteral("pan"), pan);
    m.insert(QStringLiteral("heightPx"), heightPx);
    m.insert(QStringLiteral("isMainTrack"), isMainTrack);
    QVariantList clipList;
    for (const auto& c : clips) clipList.append(c.toVariantMap());
    m.insert(QStringLiteral("clips"), clipList);
    QVariantList trList;
    for (const auto& t : transitions) trList.append(t.toVariantMap());
    m.insert(QStringLiteral("transitions"), trList);
    return m;
}

QJsonObject MarkerItem::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("label"), label);
    o.insert(QStringLiteral("color"), color);
    o.insert(QStringLiteral("positionTicks"), static_cast<double>(positionTicks));
    return o;
}

MarkerItem MarkerItem::fromJson(const QJsonObject& obj) {
    MarkerItem mk;
    mk.id = obj.value(QStringLiteral("id")).toString();
    mk.label = obj.value(QStringLiteral("label")).toString();
    mk.color = obj.value(QStringLiteral("color")).toString(QStringLiteral("#38BDF8"));
    mk.positionTicks = static_cast<int64_t>(obj.value(QStringLiteral("positionTicks")).toDouble());
    return mk;
}

QVariantMap MarkerItem::toVariantMap() const {
    QVariantMap m;
    m.insert(QStringLiteral("id"), id);
    m.insert(QStringLiteral("label"), label);
    m.insert(QStringLiteral("color"), color);
    m.insert(QStringLiteral("positionTicks"), static_cast<qlonglong>(positionTicks));
    return m;
}

} // namespace orstudio
