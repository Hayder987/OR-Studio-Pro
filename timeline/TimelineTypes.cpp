#include "timeline/TimelineTypes.h"

namespace orstudio {

QJsonObject KeyframeItem::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("property"), property);
    o.insert(QStringLiteral("timeTicks"), static_cast<double>(timeTicks));
    o.insert(QStringLiteral("value"), value);
    o.insert(QStringLiteral("easing"), easing);
    o.insert(QStringLiteral("bezierX1"), bezierX1);
    o.insert(QStringLiteral("bezierY1"), bezierY1);
    o.insert(QStringLiteral("bezierX2"), bezierX2);
    o.insert(QStringLiteral("bezierY2"), bezierY2);
    return o;
}

KeyframeItem KeyframeItem::fromJson(const QJsonObject& obj) {
    KeyframeItem k;
    k.id = obj.value(QStringLiteral("id")).toString();
    k.property = obj.value(QStringLiteral("property")).toString();
    k.timeTicks = static_cast<int64_t>(obj.value(QStringLiteral("timeTicks")).toDouble());
    k.value = obj.value(QStringLiteral("value")).toDouble();
    k.easing = obj.value(QStringLiteral("easing")).toString(QStringLiteral("linear"));
    k.bezierX1 = obj.value(QStringLiteral("bezierX1")).toDouble(0.42);
    k.bezierY1 = obj.value(QStringLiteral("bezierY1")).toDouble(0.0);
    k.bezierX2 = obj.value(QStringLiteral("bezierX2")).toDouble(0.58);
    k.bezierY2 = obj.value(QStringLiteral("bezierY2")).toDouble(1.0);
    return k;
}

QVariantMap KeyframeItem::toVariantMap() const {
    QVariantMap m;
    m.insert(QStringLiteral("id"), id);
    m.insert(QStringLiteral("property"), property);
    m.insert(QStringLiteral("timeTicks"), static_cast<qlonglong>(timeTicks));
    m.insert(QStringLiteral("value"), value);
    m.insert(QStringLiteral("easing"), easing);
    m.insert(QStringLiteral("bezierX1"), bezierX1);
    m.insert(QStringLiteral("bezierY1"), bezierY1);
    m.insert(QStringLiteral("bezierX2"), bezierX2);
    m.insert(QStringLiteral("bezierY2"), bezierY2);
    return m;
}

double ClipItem::basePropertyValue(const QString& key) const {
    if (key == QStringLiteral("opacity")) return opacity;
    if (key == QStringLiteral("scale")) return scale;
    if (key == QStringLiteral("rotation")) return rotation;
    if (key == QStringLiteral("posX")) return posX;
    if (key == QStringLiteral("posY")) return posY;
    if (key == QStringLiteral("volume")) return volume;
    if (key == QStringLiteral("exposure")) return exposure;
    if (key == QStringLiteral("contrast")) return contrast;
    if (key == QStringLiteral("highlights")) return highlights;
    if (key == QStringLiteral("shadows")) return shadows;
    if (key == QStringLiteral("whites")) return whites;
    if (key == QStringLiteral("blacks")) return blacks;
    if (key == QStringLiteral("saturation")) return saturation;
    if (key == QStringLiteral("vibrance")) return vibrance;
    if (key == QStringLiteral("temperature")) return temperature;
    if (key == QStringLiteral("tint")) return tint;
    return 0.0;
}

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
    o.insert(QStringLiteral("pan"), pan);
    o.insert(QStringLiteral("fadeInSec"), fadeInSec);
    o.insert(QStringLiteral("fadeOutSec"), fadeOutSec);
    o.insert(QStringLiteral("eqLow"), eqLow);
    o.insert(QStringLiteral("eqMid"), eqMid);
    o.insert(QStringLiteral("eqHigh"), eqHigh);
    o.insert(QStringLiteral("compAmount"), compAmount);
    o.insert(QStringLiteral("gateAmount"), gateAmount);
    o.insert(QStringLiteral("denoiseAmount"), denoiseAmount);
    o.insert(QStringLiteral("reverbAmount"), reverbAmount);
    o.insert(QStringLiteral("limiterEnabled"), limiterEnabled);
    o.insert(QStringLiteral("normalizeEnabled"), normalizeEnabled);
    o.insert(QStringLiteral("textContent"), textContent);
    o.insert(QStringLiteral("linkedClipId"), linkedClipId);
    o.insert(QStringLiteral("groupId"), groupId);
    o.insert(QStringLiteral("disabled"), disabled);
    o.insert(QStringLiteral("isCompound"), isCompound);
    if (!nestedClips.isEmpty()) {
        o.insert(QStringLiteral("nestedClips"), nestedClips);
    }
    o.insert(QStringLiteral("exposure"), exposure);
    o.insert(QStringLiteral("contrast"), contrast);
    o.insert(QStringLiteral("highlights"), highlights);
    o.insert(QStringLiteral("shadows"), shadows);
    o.insert(QStringLiteral("whites"), whites);
    o.insert(QStringLiteral("blacks"), blacks);
    o.insert(QStringLiteral("saturation"), saturation);
    o.insert(QStringLiteral("vibrance"), vibrance);
    o.insert(QStringLiteral("temperature"), temperature);
    o.insert(QStringLiteral("tint"), tint);
    o.insert(QStringLiteral("liftR"), liftR);
    o.insert(QStringLiteral("liftG"), liftG);
    o.insert(QStringLiteral("liftB"), liftB);
    o.insert(QStringLiteral("gammaR"), gammaR);
    o.insert(QStringLiteral("gammaG"), gammaG);
    o.insert(QStringLiteral("gammaB"), gammaB);
    o.insert(QStringLiteral("gainR"), gainR);
    o.insert(QStringLiteral("gainG"), gainG);
    o.insert(QStringLiteral("gainB"), gainB);
    if (!lutPath.isEmpty()) o.insert(QStringLiteral("lutPath"), lutPath);
    o.insert(QStringLiteral("blendMode"), blendMode);
    o.insert(QStringLiteral("textColor"), textColor);
    o.insert(QStringLiteral("textStrokeColor"), textStrokeColor);
    o.insert(QStringLiteral("textStrokeWidth"), textStrokeWidth);
    o.insert(QStringLiteral("textFontSize"), textFontSize);
    o.insert(QStringLiteral("textVertical"), textVertical);
    if (!effects.isEmpty()) o.insert(QStringLiteral("effects"), effects);
    if (!keyframes.isEmpty()) {
        QJsonArray kfArr;
        for (const auto& k : keyframes) kfArr.append(k.toJson());
        o.insert(QStringLiteral("keyframes"), kfArr);
    }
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
    c.pan = obj.value(QStringLiteral("pan")).toDouble(0.0);
    c.fadeInSec = obj.value(QStringLiteral("fadeInSec")).toDouble(0.0);
    c.fadeOutSec = obj.value(QStringLiteral("fadeOutSec")).toDouble(0.0);
    c.eqLow = obj.value(QStringLiteral("eqLow")).toDouble(0.0);
    c.eqMid = obj.value(QStringLiteral("eqMid")).toDouble(0.0);
    c.eqHigh = obj.value(QStringLiteral("eqHigh")).toDouble(0.0);
    c.compAmount = obj.value(QStringLiteral("compAmount")).toDouble(0.0);
    c.gateAmount = obj.value(QStringLiteral("gateAmount")).toDouble(0.0);
    c.denoiseAmount = obj.value(QStringLiteral("denoiseAmount")).toDouble(0.0);
    c.reverbAmount = obj.value(QStringLiteral("reverbAmount")).toDouble(0.0);
    c.limiterEnabled = obj.value(QStringLiteral("limiterEnabled")).toBool(false);
    c.normalizeEnabled = obj.value(QStringLiteral("normalizeEnabled")).toBool(false);
    c.textContent = obj.value(QStringLiteral("textContent")).toString();
    c.linkedClipId = obj.value(QStringLiteral("linkedClipId")).toString();
    c.groupId = obj.value(QStringLiteral("groupId")).toString();
    c.disabled = obj.value(QStringLiteral("disabled")).toBool(false);
    c.isCompound = obj.value(QStringLiteral("isCompound")).toBool(false);
    c.nestedClips = obj.value(QStringLiteral("nestedClips")).toArray();
    c.exposure = obj.value(QStringLiteral("exposure")).toDouble(0.0);
    c.contrast = obj.value(QStringLiteral("contrast")).toDouble(1.0);
    c.highlights = obj.value(QStringLiteral("highlights")).toDouble(0.0);
    c.shadows = obj.value(QStringLiteral("shadows")).toDouble(0.0);
    c.whites = obj.value(QStringLiteral("whites")).toDouble(0.0);
    c.blacks = obj.value(QStringLiteral("blacks")).toDouble(0.0);
    c.saturation = obj.value(QStringLiteral("saturation")).toDouble(1.0);
    c.vibrance = obj.value(QStringLiteral("vibrance")).toDouble(0.0);
    c.temperature = obj.value(QStringLiteral("temperature")).toDouble(0.0);
    c.tint = obj.value(QStringLiteral("tint")).toDouble(0.0);
    c.liftR = obj.value(QStringLiteral("liftR")).toDouble(0.0);
    c.liftG = obj.value(QStringLiteral("liftG")).toDouble(0.0);
    c.liftB = obj.value(QStringLiteral("liftB")).toDouble(0.0);
    c.gammaR = obj.value(QStringLiteral("gammaR")).toDouble(0.0);
    c.gammaG = obj.value(QStringLiteral("gammaG")).toDouble(0.0);
    c.gammaB = obj.value(QStringLiteral("gammaB")).toDouble(0.0);
    c.gainR = obj.value(QStringLiteral("gainR")).toDouble(0.0);
    c.gainG = obj.value(QStringLiteral("gainG")).toDouble(0.0);
    c.gainB = obj.value(QStringLiteral("gainB")).toDouble(0.0);
    c.lutPath = obj.value(QStringLiteral("lutPath")).toString();
    c.blendMode = obj.value(QStringLiteral("blendMode")).toString(QStringLiteral("normal"));
    c.textColor = obj.value(QStringLiteral("textColor")).toString(QStringLiteral("#FFFFFF"));
    c.textStrokeColor = obj.value(QStringLiteral("textStrokeColor")).toString(QStringLiteral("#000000"));
    c.textStrokeWidth = obj.value(QStringLiteral("textStrokeWidth")).toDouble(2.0);
    c.textFontSize = obj.value(QStringLiteral("textFontSize")).toInt(48);
    c.textVertical = obj.value(QStringLiteral("textVertical")).toBool(false);
    c.effects = obj.value(QStringLiteral("effects")).toArray();
    const QJsonArray kfArr = obj.value(QStringLiteral("keyframes")).toArray();
    for (const auto& v : kfArr) {
        c.keyframes.append(KeyframeItem::fromJson(v.toObject()));
    }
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
    m.insert(QStringLiteral("pan"), pan);
    m.insert(QStringLiteral("fadeInSec"), fadeInSec);
    m.insert(QStringLiteral("fadeOutSec"), fadeOutSec);
    m.insert(QStringLiteral("eqLow"), eqLow);
    m.insert(QStringLiteral("eqMid"), eqMid);
    m.insert(QStringLiteral("eqHigh"), eqHigh);
    m.insert(QStringLiteral("compAmount"), compAmount);
    m.insert(QStringLiteral("gateAmount"), gateAmount);
    m.insert(QStringLiteral("denoiseAmount"), denoiseAmount);
    m.insert(QStringLiteral("reverbAmount"), reverbAmount);
    m.insert(QStringLiteral("limiterEnabled"), limiterEnabled);
    m.insert(QStringLiteral("normalizeEnabled"), normalizeEnabled);
    m.insert(QStringLiteral("textContent"), textContent);
    m.insert(QStringLiteral("linkedClipId"), linkedClipId);
    m.insert(QStringLiteral("groupId"), groupId);
    m.insert(QStringLiteral("disabled"), disabled);
    m.insert(QStringLiteral("isCompound"), isCompound);
    m.insert(QStringLiteral("nestedCount"), nestedClips.size());
    m.insert(QStringLiteral("exposure"), exposure);
    m.insert(QStringLiteral("contrast"), contrast);
    m.insert(QStringLiteral("highlights"), highlights);
    m.insert(QStringLiteral("shadows"), shadows);
    m.insert(QStringLiteral("whites"), whites);
    m.insert(QStringLiteral("blacks"), blacks);
    m.insert(QStringLiteral("saturation"), saturation);
    m.insert(QStringLiteral("vibrance"), vibrance);
    m.insert(QStringLiteral("temperature"), temperature);
    m.insert(QStringLiteral("tint"), tint);
    m.insert(QStringLiteral("liftR"), liftR);
    m.insert(QStringLiteral("liftG"), liftG);
    m.insert(QStringLiteral("liftB"), liftB);
    m.insert(QStringLiteral("gammaR"), gammaR);
    m.insert(QStringLiteral("gammaG"), gammaG);
    m.insert(QStringLiteral("gammaB"), gammaB);
    m.insert(QStringLiteral("gainR"), gainR);
    m.insert(QStringLiteral("gainG"), gainG);
    m.insert(QStringLiteral("gainB"), gainB);
    m.insert(QStringLiteral("lutPath"), lutPath);
    m.insert(QStringLiteral("blendMode"), blendMode);
    m.insert(QStringLiteral("textColor"), textColor);
    m.insert(QStringLiteral("textStrokeColor"), textStrokeColor);
    m.insert(QStringLiteral("textStrokeWidth"), textStrokeWidth);
    m.insert(QStringLiteral("textFontSize"), textFontSize);
    m.insert(QStringLiteral("textVertical"), textVertical);
    QVariantList fxList;
    for (const auto& v : effects) fxList.append(v.toObject().toVariantMap());
    m.insert(QStringLiteral("effects"), fxList);
    QVariantList kfList;
    for (const auto& k : keyframes) kfList.append(k.toVariantMap());
    m.insert(QStringLiteral("keyframes"), kfList);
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
