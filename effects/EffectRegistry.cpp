#include "effects/EffectRegistry.h"

#include <QUuid>
#include <algorithm>

namespace orstudio {

QVariantMap EffectParamSpec::toVariantMap() const {
    return {
        {QStringLiteral("key"), key},
        {QStringLiteral("label"), label},
        {QStringLiteral("minVal"), minVal},
        {QStringLiteral("maxVal"), maxVal},
        {QStringLiteral("defaultVal"), defaultVal},
        {QStringLiteral("step"), step},
        {QStringLiteral("unit"), unit}
    };
}

QVariantMap EffectSpec::toVariantMap() const {
    QVariantList ps;
    for (const auto& p : params) ps.append(p.toVariantMap());
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("category"), category},
        {QStringLiteral("description"), description},
        {QStringLiteral("params"), ps}
    };
}

QVariantMap TransitionSpec::toVariantMap() const {
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("category"), category},
        {QStringLiteral("description"), description},
        {QStringLiteral("defaultDurationSec"), defaultDurationSec}
    };
}

EffectRegistry::EffectRegistry(QObject* parent) : QObject(parent) {
    registerDefaults();
}

void EffectRegistry::registerDefaults() {
    m_effects = {
        {QStringLiteral("gaussian_blur"), QStringLiteral("Gaussian Blur"), QStringLiteral("Blur"),
         QStringLiteral("Smooth directional blur"),
         {{QStringLiteral("radius"), QStringLiteral("Radius"), 0.0, 20.0, 4.0, 0.5, QStringLiteral("px")}}},
        {QStringLiteral("sharpen"), QStringLiteral("Sharpen"), QStringLiteral("Blur"),
         QStringLiteral("Enhance edge micro-contrast"),
         {{QStringLiteral("amount"), QStringLiteral("Amount"), 0.0, 3.0, 0.8, 0.05, QStringLiteral("")}}},
        {QStringLiteral("glow"), QStringLiteral("Soft Glow"), QStringLiteral("Stylize"),
         QStringLiteral("Subtle bright-highlight bloom"),
         {{QStringLiteral("intensity"), QStringLiteral("Intensity"), 0.0, 1.0, 0.45, 0.05, QStringLiteral("")}}},
        {QStringLiteral("vignette"), QStringLiteral("Vignette"), QStringLiteral("Color"),
         QStringLiteral("Darken frame edges for focus"),
         {{QStringLiteral("amount"), QStringLiteral("Amount"), 0.1, 1.5, 0.5, 0.05, QStringLiteral("")}}},
        {QStringLiteral("film_grain"), QStringLiteral("Film Grain"), QStringLiteral("Stylize"),
         QStringLiteral("Organic temporal luma noise"),
         {{QStringLiteral("strength"), QStringLiteral("Strength"), 0.0, 40.0, 10.0, 1.0, QStringLiteral("")}}},
        {QStringLiteral("chroma_key"), QStringLiteral("Chroma Key"), QStringLiteral("Keying"),
         QStringLiteral("Green screen transparency key"),
         {{QStringLiteral("similarity"), QStringLiteral("Similarity"), 0.01, 0.5, 0.18, 0.01, QStringLiteral("")},
          {QStringLiteral("blend"), QStringLiteral("Blend"), 0.0, 0.3, 0.05, 0.01, QStringLiteral("")}}},
        {QStringLiteral("luma_key"), QStringLiteral("Luma Key"), QStringLiteral("Keying"),
         QStringLiteral("Key dark shadows by luminance"),
         {{QStringLiteral("threshold"), QStringLiteral("Threshold"), 0.0, 1.0, 0.15, 0.01, QStringLiteral("")},
          {QStringLiteral("softness"), QStringLiteral("Softness"), 0.0, 0.5, 0.1, 0.01, QStringLiteral("")}}},
        {QStringLiteral("denoise"), QStringLiteral("Video Denoise"), QStringLiteral("Blur"),
         QStringLiteral("High-quality spatial/temporal denoise"),
         {{QStringLiteral("strength"), QStringLiteral("Strength"), 0.5, 12.0, 3.0, 0.5, QStringLiteral("")}}},
        {QStringLiteral("bw_mono"), QStringLiteral("Monochrome"), QStringLiteral("Color"),
         QStringLiteral("Balanced black and white conversion"),
         {{QStringLiteral("contrast"), QStringLiteral("Contrast"), 0.5, 2.0, 1.15, 0.05, QStringLiteral("")}}},
        {QStringLiteral("pixelate"), QStringLiteral("Mosaic Blur"), QStringLiteral("Distort"),
         QStringLiteral("Blocky pixelation anonymizer"),
         {{QStringLiteral("blockSize"), QStringLiteral("Block"), 4.0, 48.0, 14.0, 2.0, QStringLiteral("px")}}},
        {QStringLiteral("flip_h"), QStringLiteral("Mirror Horizontal"), QStringLiteral("Distort"),
         QStringLiteral("Flip frame left to right"), {}},
        {QStringLiteral("sepia"), QStringLiteral("Warm Sepia"), QStringLiteral("Color"),
         QStringLiteral("Classic warm film sepia tint"), {}}
    };

    m_transitions = {
        {QStringLiteral("dissolve"), QStringLiteral("Cross Dissolve"), QStringLiteral("Dissolve"), QStringLiteral("Smooth alpha blend across cut"), 1.0},
        {QStringLiteral("dip_black"), QStringLiteral("Dip to Black"), QStringLiteral("Dip"), QStringLiteral("Fade through black between clips"), 1.0},
        {QStringLiteral("dip_white"), QStringLiteral("Dip to White"), QStringLiteral("Dip"), QStringLiteral("Flash through white between clips"), 0.8},
        {QStringLiteral("zoom"), QStringLiteral("Zoom In"), QStringLiteral("Zoom"), QStringLiteral("Smooth optical zoom transition"), 0.7},
        {QStringLiteral("slide_left"), QStringLiteral("Slide Left"), QStringLiteral("Slide"), QStringLiteral("Incoming clip slides over from right"), 0.8},
        {QStringLiteral("push_left"), QStringLiteral("Push Left"), QStringLiteral("Slide"), QStringLiteral("Incoming clip pushes outgoing left"), 0.8},
        {QStringLiteral("wipe_left"), QStringLiteral("Linear Wipe"), QStringLiteral("Wipe"), QStringLiteral("Hard-edge sweep across frame"), 0.8},
        {QStringLiteral("blur_cross"), QStringLiteral("Blur Dissolve"), QStringLiteral("Dissolve"), QStringLiteral("Soft radial fade transition"), 1.0},
        {QStringLiteral("glitch"), QStringLiteral("Glitch Cut"), QStringLiteral("Stylize"), QStringLiteral("Digital slice scramble cut"), 0.45},
        {QStringLiteral("film_burn"), QStringLiteral("Film Burn"), QStringLiteral("Stylize"), QStringLiteral("Warm light-leak overexposure fade"), 0.75}
    };
}

QVariantList EffectRegistry::listEffectsVariant() const {
    QVariantList out;
    for (const auto& e : m_effects) out.append(e.toVariantMap());
    return out;
}

QVariantList EffectRegistry::listTransitionsVariant() const {
    QVariantList out;
    for (const auto& t : m_transitions) out.append(t.toVariantMap());
    return out;
}

QVariantMap EffectRegistry::effectSpecById(const QString& id) const {
    for (const auto& e : m_effects) if (e.id == id) return e.toVariantMap();
    return {};
}

QVariantMap EffectRegistry::transitionSpecById(const QString& id) const {
    for (const auto& t : m_transitions) if (t.id == id) return t.toVariantMap();
    return {};
}

QJsonObject EffectRegistry::defaultEffectInstance(const QString& id) {
    EffectRegistry reg;
    for (const auto& e : reg.m_effects) {
        if (e.id == id) {
            QJsonObject params;
            for (const auto& p : e.params) params.insert(p.key, p.defaultVal);
            return QJsonObject{
                {QStringLiteral("instanceId"), QStringLiteral("fx_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(8))},
                {QStringLiteral("id"), e.id},
                {QStringLiteral("name"), e.name},
                {QStringLiteral("enabled"), true},
                {QStringLiteral("params"), params}
            };
        }
    }
    return {};
}

QVariantMap EffectRegistry::defaultEffectInstanceVariant(const QString& id) const {
    return defaultEffectInstance(id).toVariantMap();
}

QStringList EffectRegistry::buildFfmpegVideoFilters(const QJsonArray& effects) {
    QStringList filters;
    for (const auto& v : effects) {
        const QJsonObject fx = v.toObject();
        if (!fx.value(QStringLiteral("enabled")).toBool(true)) continue;
        const QString id = fx.value(QStringLiteral("id")).toString();
        const QJsonObject p = fx.value(QStringLiteral("params")).toObject();

        if (id == QStringLiteral("gaussian_blur")) {
            const double r = std::clamp(p.value(QStringLiteral("radius")).toDouble(4.0), 0.1, 25.0);
            filters << QStringLiteral("gblur=sigma=%1").arg(r, 0, 'f', 2);
        } else if (id == QStringLiteral("sharpen")) {
            const double amt = std::clamp(p.value(QStringLiteral("amount")).toDouble(0.8), 0.0, 3.0);
            filters << QStringLiteral("unsharp=5:5:%1:5:5:0.0").arg(amt, 0, 'f', 2);
        } else if (id == QStringLiteral("glow")) {
            const double k = std::clamp(p.value(QStringLiteral("intensity")).toDouble(0.45), 0.0, 1.0);
            filters << QStringLiteral("eq=brightness=%1:contrast=%2:saturation=%3")
                           .arg(k * 0.08, 0, 'f', 3).arg(1.0 + k * 0.12, 0, 'f', 3).arg(1.0 + k * 0.18, 0, 'f', 3);
        } else if (id == QStringLiteral("vignette")) {
            const double amt = std::clamp(p.value(QStringLiteral("amount")).toDouble(0.5), 0.1, 1.5);
            filters << QStringLiteral("vignette=angle=PI/%1").arg(std::max(1.8, 5.0 - amt * 2.0), 0, 'f', 2);
        } else if (id == QStringLiteral("film_grain")) {
            const int s = std::clamp(static_cast<int>(p.value(QStringLiteral("strength")).toDouble(10.0)), 0, 50);
            if (s > 0) filters << QStringLiteral("noise=alls=%1:allf=t+u").arg(s);
        } else if (id == QStringLiteral("chroma_key")) {
            const double sim = std::clamp(p.value(QStringLiteral("similarity")).toDouble(0.18), 0.01, 0.5);
            const double bl = std::clamp(p.value(QStringLiteral("blend")).toDouble(0.05), 0.0, 0.3);
            filters << QStringLiteral("colorkey=0x00FF00:%1:%2").arg(sim, 0, 'f', 2).arg(bl, 0, 'f', 2);
        } else if (id == QStringLiteral("luma_key")) {
            const double th = std::clamp(p.value(QStringLiteral("threshold")).toDouble(0.15), 0.0, 1.0);
            const double sf = std::clamp(p.value(QStringLiteral("softness")).toDouble(0.1), 0.0, 0.5);
            filters << QStringLiteral("lumakey=threshold=%1:tolerance=%2:softness=%2").arg(th, 0, 'f', 2).arg(sf, 0, 'f', 2);
        } else if (id == QStringLiteral("denoise")) {
            const double s = std::clamp(p.value(QStringLiteral("strength")).toDouble(3.0), 0.5, 12.0);
            filters << QStringLiteral("hqdn3d=%1:%1:%2:%2").arg(s, 0, 'f', 1).arg(s * 1.5, 0, 'f', 1);
        } else if (id == QStringLiteral("bw_mono")) {
            const double c = std::clamp(p.value(QStringLiteral("contrast")).toDouble(1.15), 0.5, 2.0);
            filters << QStringLiteral("hue=s=0,eq=contrast=%1").arg(c, 0, 'f', 2);
        } else if (id == QStringLiteral("pixelate")) {
            const int b = std::clamp(static_cast<int>(p.value(QStringLiteral("blockSize")).toDouble(14.0)), 2, 64);
            filters << QStringLiteral("scale=iw/%1:ih/%1:flags=neighbor,scale=iw*%1:ih*%1:flags=neighbor").arg(b);
        } else if (id == QStringLiteral("flip_h")) {
            filters << QStringLiteral("hflip");
        } else if (id == QStringLiteral("sepia")) {
            filters << QStringLiteral("colorchannelmixer=.393:.769:.189:0:.349:.686:.168:0:.272:.534:.131");
        }
    }
    return filters;
}

QString EffectRegistry::ffmpegXfadeName(const QString& transitionId) {
    if (transitionId == QStringLiteral("dip_black")) return QStringLiteral("fadeblack");
    if (transitionId == QStringLiteral("dip_white")) return QStringLiteral("fadewhite");
    if (transitionId == QStringLiteral("zoom")) return QStringLiteral("zoomin");
    if (transitionId == QStringLiteral("slide_left")) return QStringLiteral("slideleft");
    if (transitionId == QStringLiteral("push_left")) return QStringLiteral("smoothleft");
    if (transitionId == QStringLiteral("wipe_left")) return QStringLiteral("wipeleft");
    if (transitionId == QStringLiteral("blur_cross")) return QStringLiteral("hblur");
    if (transitionId == QStringLiteral("glitch")) return QStringLiteral("pixelize");
    if (transitionId == QStringLiteral("film_burn")) return QStringLiteral("fadefast");
    return QStringLiteral("fade");
}

} // namespace orstudio
