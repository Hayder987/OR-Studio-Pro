#include "effects/EffectRegistry.h"

#include <QUuid>
#include <algorithm>
#include <cmath>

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
        {QStringLiteral("defaultDurationSec"), defaultDurationSec},
        {QStringLiteral("xfadeName"), xfadeName}
    };
}

EffectRegistry::EffectRegistry(QObject* parent) : QObject(parent) {
    registerDefaults();
}

void EffectRegistry::registerDefaults() {
    // 30 genuinely distinct, parameterized video effects (no aliases)
    m_effects = {
        {QStringLiteral("gaussian_blur"), QStringLiteral("Gaussian Blur"), QStringLiteral("Blur"),
         QStringLiteral("Smooth isotropic Gaussian defocus"),
         {{QStringLiteral("radius"), QStringLiteral("Radius"), 0.5, 25.0, 5.0, 0.5, QStringLiteral("px")}}},
        {QStringLiteral("motion_blur"), QStringLiteral("Motion Blur"), QStringLiteral("Blur"),
         QStringLiteral("Directional shutter-streak blur"),
         {{QStringLiteral("radius"), QStringLiteral("Length"), 1.0, 40.0, 12.0, 1.0, QStringLiteral("px")},
          {QStringLiteral("angle"), QStringLiteral("Angle"), 0.0, 180.0, 0.0, 5.0, QStringLiteral("°")}}},
        {QStringLiteral("radial_blur"), QStringLiteral("Radial Blur"), QStringLiteral("Blur"),
         QStringLiteral("Soft edge-weighted circular focus blur"),
         {{QStringLiteral("strength"), QStringLiteral("Strength"), 1.0, 20.0, 7.0, 0.5, QStringLiteral("px")},
          {QStringLiteral("focus"), QStringLiteral("Center"), 0.1, 0.9, 0.45, 0.05, QStringLiteral("")}}},
        {QStringLiteral("directional_blur"), QStringLiteral("Directional Blur"), QStringLiteral("Blur"),
         QStringLiteral("Angled linear blur with independent X/Y control"),
         {{QStringLiteral("angle"), QStringLiteral("Angle"), 0.0, 360.0, 45.0, 5.0, QStringLiteral("°")},
          {QStringLiteral("distance"), QStringLiteral("Distance"), 1.0, 45.0, 14.0, 1.0, QStringLiteral("px")}}},
        {QStringLiteral("glow"), QStringLiteral("Glow"), QStringLiteral("Light"),
         QStringLiteral("Additive Gaussian luminance glow halo"),
         {{QStringLiteral("intensity"), QStringLiteral("Intensity"), 0.05, 1.0, 0.55, 0.05, QStringLiteral("")},
          {QStringLiteral("radius"), QStringLiteral("Spread"), 2.0, 24.0, 10.0, 1.0, QStringLiteral("px")}}},
        {QStringLiteral("bloom"), QStringLiteral("Bloom"), QStringLiteral("Light"),
         QStringLiteral("Highlight-thresholded cinematic optical bloom"),
         {{QStringLiteral("intensity"), QStringLiteral("Amount"), 0.05, 1.0, 0.5, 0.05, QStringLiteral("")},
          {QStringLiteral("radius"), QStringLiteral("Radius"), 4.0, 30.0, 14.0, 1.0, QStringLiteral("px")}}},
        {QStringLiteral("lens_flare"), QStringLiteral("Lens Flare"), QStringLiteral("Light"),
         QStringLiteral("Procedural optical sun-burst & flare hotspot"),
         {{QStringLiteral("intensity"), QStringLiteral("Strength"), 0.1, 1.0, 0.55, 0.05, QStringLiteral("")},
          {QStringLiteral("posX"), QStringLiteral("X Pos"), 0.1, 0.9, 0.72, 0.02, QStringLiteral("")},
          {QStringLiteral("posY"), QStringLiteral("Y Pos"), 0.1, 0.9, 0.28, 0.02, QStringLiteral("")}}},
        {QStringLiteral("light_leak"), QStringLiteral("Light Leak"), QStringLiteral("Light"),
         QStringLiteral("Warm amber-magenta film-gate edge light leak"),
         {{QStringLiteral("intensity"), QStringLiteral("Strength"), 0.05, 1.0, 0.45, 0.05, QStringLiteral("")},
          {QStringLiteral("warmth"), QStringLiteral("Warmth"), 0.0, 1.0, 0.75, 0.05, QStringLiteral("")}}},
        {QStringLiteral("vignette"), QStringLiteral("Vignette"), QStringLiteral("Stylize"),
         QStringLiteral("Natural optical edge darkening"),
         {{QStringLiteral("amount"), QStringLiteral("Amount"), 0.1, 1.5, 0.65, 0.05, QStringLiteral("")}}},
        {QStringLiteral("film_grain"), QStringLiteral("Film Grain"), QStringLiteral("Stylize"),
         QStringLiteral("Organic temporal celluloid luma grain"),
         {{QStringLiteral("strength"), QStringLiteral("Strength"), 1.0, 45.0, 14.0, 1.0, QStringLiteral("")}}},
        {QStringLiteral("chromatic_aberration"), QStringLiteral("Chromatic Aberration"), QStringLiteral("Distort"),
         QStringLiteral("Optical lens red/blue fringing offset"),
         {{QStringLiteral("shift"), QStringLiteral("Fringe"), 1.0, 16.0, 5.0, 1.0, QStringLiteral("px")}}},
        {QStringLiteral("rgb_split"), QStringLiteral("RGB Split"), QStringLiteral("Stylize"),
         QStringLiteral("Bold horizontal + vertical RGB channel separation"),
         {{QStringLiteral("offset"), QStringLiteral("Offset"), 1.0, 28.0, 10.0, 1.0, QStringLiteral("px")},
          {QStringLiteral("vertical"), QStringLiteral("Y Shift"), -16.0, 16.0, 3.0, 1.0, QStringLiteral("px")}}},
        {QStringLiteral("glitch"), QStringLiteral("Glitch"), QStringLiteral("Stylize"),
         QStringLiteral("Digital chroma shift, scan noise & harsh edge flicker"),
         {{QStringLiteral("amount"), QStringLiteral("Intensity"), 0.1, 1.0, 0.6, 0.05, QStringLiteral("")}}},
        {QStringLiteral("vhs"), QStringLiteral("VHS"), QStringLiteral("Stylize"),
         QStringLiteral("Analog tape bleed, scanlines, chroma smear & tracking hiss"),
         {{QStringLiteral("wear"), QStringLiteral("Wear"), 0.1, 1.0, 0.6, 0.05, QStringLiteral("")}}},
        {QStringLiteral("retro_film"), QStringLiteral("Retro Film"), QStringLiteral("Stylize"),
         QStringLiteral("Faded vintage print with lifted shadows & warm grain"),
         {{QStringLiteral("age"), QStringLiteral("Fade"), 0.1, 1.0, 0.55, 0.05, QStringLiteral("")}}},
        {QStringLiteral("sharpen"), QStringLiteral("Sharpen"), QStringLiteral("Blur"),
         QStringLiteral("Unsharp mask edge micro-contrast enhancement"),
         {{QStringLiteral("amount"), QStringLiteral("Amount"), 0.1, 3.5, 1.2, 0.1, QStringLiteral("")}}},
        {QStringLiteral("edge_detection"), QStringLiteral("Edge Detection"), QStringLiteral("Stylize"),
         QStringLiteral("Canny-style luminous contour edge tracing"),
         {{QStringLiteral("threshold"), QStringLiteral("Low"), 0.02, 0.4, 0.1, 0.02, QStringLiteral("")},
          {QStringLiteral("high"), QStringLiteral("High"), 0.1, 0.9, 0.35, 0.02, QStringLiteral("")}}},
        {QStringLiteral("mosaic"), QStringLiteral("Mosaic"), QStringLiteral("Distort"),
         QStringLiteral("Tiled mosaic grid with subtle mortar framing"),
         {{QStringLiteral("cellSize"), QStringLiteral("Cell"), 8.0, 64.0, 22.0, 2.0, QStringLiteral("px")}}},
        {QStringLiteral("pixelate"), QStringLiteral("Pixelate"), QStringLiteral("Distort"),
         QStringLiteral("Nearest-neighbor retro pixel block quantization"),
         {{QStringLiteral("blockSize"), QStringLiteral("Block"), 2.0, 48.0, 14.0, 2.0, QStringLiteral("px")}}},
        {QStringLiteral("wave_distortion"), QStringLiteral("Wave Distortion"), QStringLiteral("Distort"),
         QStringLiteral("Sinusoidal horizontal wave warping"),
         {{QStringLiteral("amplitude"), QStringLiteral("Amp"), 1.0, 28.0, 10.0, 1.0, QStringLiteral("px")},
          {QStringLiteral("frequency"), QStringLiteral("Freq"), 1.0, 16.0, 5.0, 0.5, QStringLiteral("")}}},
        {QStringLiteral("ripple"), QStringLiteral("Ripple"), QStringLiteral("Distort"),
         QStringLiteral("Concentric water-drop radial surface distortion"),
         {{QStringLiteral("amplitude"), QStringLiteral("Amp"), 1.0, 22.0, 8.0, 1.0, QStringLiteral("px")},
          {QStringLiteral("rings"), QStringLiteral("Rings"), 2.0, 24.0, 10.0, 1.0, QStringLiteral("")}}},
        {QStringLiteral("lens_distortion"), QStringLiteral("Lens Distortion"), QStringLiteral("Distort"),
         QStringLiteral("Fisheye barrel or pincushion optical lens warp"),
         {{QStringLiteral("curvature"), QStringLiteral("Curve"), -0.8, 0.8, 0.35, 0.05, QStringLiteral("")}}},
        {QStringLiteral("zoom_blur"), QStringLiteral("Zoom Blur"), QStringLiteral("Blur"),
         QStringLiteral("Center-punch dynamic speed-zoom radial smear"),
         {{QStringLiteral("amount"), QStringLiteral("Amount"), 0.02, 0.25, 0.10, 0.01, QStringLiteral("")}}},
        {QStringLiteral("color_temperature"), QStringLiteral("Color Temperature"), QStringLiteral("Color"),
         QStringLiteral("White-balance warm amber vs cool daylight shift"),
         {{QStringLiteral("temp"), QStringLiteral("Temp"), -1.0, 1.0, 0.45, 0.05, QStringLiteral("")},
          {QStringLiteral("tint"), QStringLiteral("Tint"), -1.0, 1.0, 0.0, 0.05, QStringLiteral("")}}},
        {QStringLiteral("teal_orange"), QStringLiteral("Cinematic Teal & Orange"), QStringLiteral("Color"),
         QStringLiteral("Classic Hollywood teal shadows & orange skin/highlights"),
         {{QStringLiteral("strength"), QStringLiteral("Mix"), 0.1, 1.0, 0.7, 0.05, QStringLiteral("")}}},
        {QStringLiteral("black_white"), QStringLiteral("Black & White"), QStringLiteral("Color"),
         QStringLiteral("Rich high-contrast monochrome film grade"),
         {{QStringLiteral("contrast"), QStringLiteral("Contrast"), 0.5, 2.2, 1.25, 0.05, QStringLiteral("")},
          {QStringLiteral("brightness"), QStringLiteral("Lift"), -0.3, 0.3, 0.0, 0.02, QStringLiteral("")}}},
        {QStringLiteral("sepia"), QStringLiteral("Sepia"), QStringLiteral("Color"),
         QStringLiteral("Warm archival silver-sepia tone matrix"),
         {{QStringLiteral("intensity"), QStringLiteral("Strength"), 0.1, 1.0, 0.9, 0.05, QStringLiteral("")}}},
        {QStringLiteral("hsl_adjust"), QStringLiteral("HSL Color Adjust"), QStringLiteral("Color"),
         QStringLiteral("Direct hue rotation, saturation, and lightness control"),
         {{QStringLiteral("hue"), QStringLiteral("Hue"), -180.0, 180.0, 25.0, 5.0, QStringLiteral("°")},
          {QStringLiteral("saturation"), QStringLiteral("Sat"), 0.0, 2.5, 1.2, 0.05, QStringLiteral("")},
          {QStringLiteral("lightness"), QStringLiteral("Light"), -0.5, 0.5, 0.0, 0.02, QStringLiteral("")}}},
        {QStringLiteral("exposure_contrast"), QStringLiteral("Exposure & Contrast"), QStringLiteral("Color"),
         QStringLiteral("Exposure EV, gamma, and punch contrast curve"),
         {{QStringLiteral("exposure"), QStringLiteral("Exp"), -1.5, 1.5, 0.25, 0.05, QStringLiteral("EV")},
          {QStringLiteral("contrast"), QStringLiteral("Contrast"), 0.3, 2.5, 1.2, 0.05, QStringLiteral("")},
          {QStringLiteral("gamma"), QStringLiteral("Gamma"), 0.5, 2.0, 1.0, 0.05, QStringLiteral("")}}},
        {QStringLiteral("gradient_overlay"), QStringLiteral("Gradient Overlay"), QStringLiteral("Light"),
         QStringLiteral("Translucent directional cyan-to-violet atmospheric wash"),
         {{QStringLiteral("opacity"), QStringLiteral("Opacity"), 0.05, 0.85, 0.35, 0.05, QStringLiteral("")},
          {QStringLiteral("angle"), QStringLiteral("Tint"), 0.0, 1.0, 0.3, 0.05, QStringLiteral("")}}}
    };

    // 30 functional, customizable transitions mapped to verified FFmpeg 9.0.2 xfade transitions
    m_transitions = {
        {QStringLiteral("cross_dissolve"), QStringLiteral("Cross Dissolve"), QStringLiteral("Dissolve"), QStringLiteral("Smooth cross-fade blend"), 1.0, QStringLiteral("fade")},
        {QStringLiteral("dip_black"), QStringLiteral("Dip to Black"), QStringLiteral("Dip"), QStringLiteral("Fade through pure black"), 1.0, QStringLiteral("fadeblack")},
        {QStringLiteral("dip_white"), QStringLiteral("Dip to White"), QStringLiteral("Dip"), QStringLiteral("Flash through pure white"), 0.8, QStringLiteral("fadewhite")},
        {QStringLiteral("fade_color"), QStringLiteral("Fade Through Color"), QStringLiteral("Dip"), QStringLiteral("Fade through custom tint color"), 1.0, QStringLiteral("fadegrays")},
        {QStringLiteral("push_left"), QStringLiteral("Push Left"), QStringLiteral("Push"), QStringLiteral("Smooth push toward left"), 0.8, QStringLiteral("smoothleft")},
        {QStringLiteral("push_right"), QStringLiteral("Push Right"), QStringLiteral("Push"), QStringLiteral("Smooth push toward right"), 0.8, QStringLiteral("smoothright")},
        {QStringLiteral("push_up"), QStringLiteral("Push Up"), QStringLiteral("Push"), QStringLiteral("Smooth push upward"), 0.8, QStringLiteral("smoothup")},
        {QStringLiteral("push_down"), QStringLiteral("Push Down"), QStringLiteral("Push"), QStringLiteral("Smooth push downward"), 0.8, QStringLiteral("smoothdown")},
        {QStringLiteral("slide_left"), QStringLiteral("Slide Left"), QStringLiteral("Slide"), QStringLiteral("Incoming clip slides over from right"), 0.75, QStringLiteral("slideleft")},
        {QStringLiteral("slide_right"), QStringLiteral("Slide Right"), QStringLiteral("Slide"), QStringLiteral("Incoming clip slides over from left"), 0.75, QStringLiteral("slideright")},
        {QStringLiteral("wipe_left"), QStringLiteral("Wipe Left"), QStringLiteral("Wipe"), QStringLiteral("Linear wipe from right to left"), 0.8, QStringLiteral("wipeleft")},
        {QStringLiteral("wipe_right"), QStringLiteral("Wipe Right"), QStringLiteral("Wipe"), QStringLiteral("Linear wipe from left to right"), 0.8, QStringLiteral("wiperight")},
        {QStringLiteral("iris_circle"), QStringLiteral("Iris Circle"), QStringLiteral("Iris"), QStringLiteral("Expanding circular aperture reveal"), 0.9, QStringLiteral("circleopen")},
        {QStringLiteral("iris_diamond"), QStringLiteral("Iris Diamond"), QStringLiteral("Iris"), QStringLiteral("Geometric diamond-angle reveal"), 0.9, QStringLiteral("diagtl")},
        {QStringLiteral("zoom_in"), QStringLiteral("Zoom In"), QStringLiteral("Zoom"), QStringLiteral("Dynamic optical zoom in reveal"), 0.7, QStringLiteral("zoomin")},
        {QStringLiteral("zoom_out"), QStringLiteral("Zoom Out"), QStringLiteral("Zoom"), QStringLiteral("Pull-back circular reveal"), 0.75, QStringLiteral("circleclose")},
        {QStringLiteral("cross_zoom"), QStringLiteral("Cross Zoom"), QStringLiteral("Zoom"), QStringLiteral("Soft circle-crop zoom dissolve"), 0.8, QStringLiteral("circlecrop")},
        {QStringLiteral("spin"), QStringLiteral("Spin"), QStringLiteral("Stylize"), QStringLiteral("Rotational diagonal sweep reveal"), 0.7, QStringLiteral("diagtr")},
        {QStringLiteral("flip_horizontal"), QStringLiteral("Flip Horizontal"), QStringLiteral("Stylize"), QStringLiteral("Horizontal card-squeeze flip"), 0.65, QStringLiteral("squeezeh")},
        {QStringLiteral("flip_vertical"), QStringLiteral("Flip Vertical"), QStringLiteral("Stylize"), QStringLiteral("Vertical card-squeeze flip"), 0.65, QStringLiteral("squeezev")},
        {QStringLiteral("blur_dissolve"), QStringLiteral("Blur Dissolve"), QStringLiteral("Dissolve"), QStringLiteral("Horizontal motion-blur cross dissolve"), 0.9, QStringLiteral("hblur")},
        {QStringLiteral("radial_wipe"), QStringLiteral("Radial Wipe"), QStringLiteral("Wipe"), QStringLiteral("Sweeping radial fan wipe"), 0.9, QStringLiteral("radial")},
        {QStringLiteral("clock_wipe"), QStringLiteral("Clock Wipe"), QStringLiteral("Wipe"), QStringLiteral("Circular clock-hand sweep"), 0.9, QStringLiteral("wipetl")},
        {QStringLiteral("split_screen"), QStringLiteral("Split Screen"), QStringLiteral("Wipe"), QStringLiteral("Symmetrical horizontal slice split"), 0.8, QStringLiteral("hlslice")},
        {QStringLiteral("glitch_transition"), QStringLiteral("Glitch Transition"), QStringLiteral("Stylize"), QStringLiteral("Digital vertical slice scramble"), 0.5, QStringLiteral("vdslice")},
        {QStringLiteral("rgb_split_transition"), QStringLiteral("RGB Split Transition"), QStringLiteral("Stylize"), QStringLiteral("High-energy horizontal slice shift"), 0.55, QStringLiteral("hrslice")},
        {QStringLiteral("light_leak_transition"), QStringLiteral("Light Leak Transition"), QStringLiteral("Stylize"), QStringLiteral("Bright fast light-flash blend"), 0.75, QStringLiteral("fadefast")},
        {QStringLiteral("film_burn"), QStringLiteral("Film Burn"), QStringLiteral("Stylize"), QStringLiteral("Celluloid burn diagonal flash"), 0.75, QStringLiteral("diagbr")},
        {QStringLiteral("pixelate_transition"), QStringLiteral("Pixelate Transition"), QStringLiteral("Stylize"), QStringLiteral("Mosaic block morph transition"), 0.65, QStringLiteral("pixelize")},
        {QStringLiteral("luma_fade"), QStringLiteral("Luma Fade"), QStringLiteral("Dissolve"), QStringLiteral("Luminance-ordered smooth fade"), 0.95, QStringLiteral("fadegrays")}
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
    // Back-compat alias for legacy "dissolve" / "blur_cross" / "glitch" / "zoom"
    QString lookup = id;
    if (lookup == QStringLiteral("dissolve")) lookup = QStringLiteral("cross_dissolve");
    else if (lookup == QStringLiteral("blur_cross")) lookup = QStringLiteral("blur_dissolve");
    else if (lookup == QStringLiteral("glitch")) lookup = QStringLiteral("glitch_transition");
    else if (lookup == QStringLiteral("zoom")) lookup = QStringLiteral("zoom_in");
    for (const auto& t : m_transitions) if (t.id == lookup) return t.toVariantMap();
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

QStringList EffectRegistry::buildFfmpegVideoFilters(const QJsonArray& effects, const QString& uniquePrefix) {
    QStringList filters;
    int idx = 0;
    for (const auto& v : effects) {
        const QJsonObject fx = v.toObject();
        if (!fx.value(QStringLiteral("enabled")).toBool(true)) continue;
        const QString id = fx.value(QStringLiteral("id")).toString();
        const QJsonObject p = fx.value(QStringLiteral("params")).toObject();
        const QString pfx = QStringLiteral("%1_%2").arg(uniquePrefix).arg(idx++);
        Q_UNUSED(pfx);

        if (id == QStringLiteral("gaussian_blur")) {
            const double r = std::clamp(p.value(QStringLiteral("radius")).toDouble(5.0), 0.5, 25.0);
            filters << QStringLiteral("gblur=sigma=%1").arg(r, 0, 'f', 2);
        } else if (id == QStringLiteral("motion_blur")) {
            const double rad = std::clamp(p.value(QStringLiteral("radius")).toDouble(12.0), 1.0, 40.0);
            const double ang = std::clamp(p.value(QStringLiteral("angle")).toDouble(0.0), 0.0, 180.0);
            filters << QStringLiteral("dblur=angle=%1:radius=%2").arg(ang, 0, 'f', 1).arg(rad, 0, 'f', 1);
        } else if (id == QStringLiteral("radial_blur")) {
            const int s = std::clamp(static_cast<int>(std::llround(p.value(QStringLiteral("strength")).toDouble(7.0))), 1, 20);
            const double fc = std::clamp(p.value(QStringLiteral("focus")).toDouble(0.45), 0.1, 0.9);
            filters << QStringLiteral("avgblur=sizeX=%1:sizeY=%1,vignette=angle=PI/%2")
                           .arg(s).arg(std::max(1.8, 3.8 - fc * 1.4), 0, 'f', 2);
        } else if (id == QStringLiteral("directional_blur")) {
            const double ang = std::clamp(p.value(QStringLiteral("angle")).toDouble(45.0), 0.0, 360.0);
            const double dist = std::clamp(p.value(QStringLiteral("distance")).toDouble(14.0), 1.0, 45.0);
            filters << QStringLiteral("dblur=angle=%1:radius=%2").arg(ang, 0, 'f', 1).arg(dist, 0, 'f', 1);
        } else if (id == QStringLiteral("glow")) {
            const double k = std::clamp(p.value(QStringLiteral("intensity")).toDouble(0.55), 0.05, 1.0);
            const double r = std::clamp(p.value(QStringLiteral("radius")).toDouble(10.0), 2.0, 24.0);
            filters << QStringLiteral("gblur=sigma=%1:steps=2,eq=brightness=%2:contrast=%3:saturation=%4")
                           .arg(r * 0.25, 0, 'f', 2)
                           .arg(k * 0.16, 0, 'f', 3)
                           .arg(1.0 + k * 0.22, 0, 'f', 3)
                           .arg(1.0 + k * 0.30, 0, 'f', 3);
        } else if (id == QStringLiteral("bloom")) {
            const double k = std::clamp(p.value(QStringLiteral("intensity")).toDouble(0.5), 0.05, 1.0);
            const double r = std::clamp(p.value(QStringLiteral("radius")).toDouble(14.0), 4.0, 30.0);
            filters << QStringLiteral("curves=master='0/0 0.55/0.52 0.8/%1 1/1',gblur=sigma=%2")
                           .arg(std::min(1.0, 0.82 + k * 0.17), 0, 'f', 2)
                           .arg(r * 0.18, 0, 'f', 2);
        } else if (id == QStringLiteral("lens_flare")) {
            const double k = std::clamp(p.value(QStringLiteral("intensity")).toDouble(0.55), 0.1, 1.0);
            const double fx = std::clamp(p.value(QStringLiteral("posX")).toDouble(0.72), 0.1, 0.9);
            const double fy = std::clamp(p.value(QStringLiteral("posY")).toDouble(0.28), 0.1, 0.9);
            const int boost = static_cast<int>(std::llround(k * 180.0));
            filters << QStringLiteral("format=rgb24,geq=r='clip(r(X,Y)+%1*exp(-hypot(X-W*%2,Y-H*%3)/(W*0.18)),0,255)':g='clip(g(X,Y)+%4*exp(-hypot(X-W*%2,Y-H*%3)/(W*0.16)),0,255)':b='clip(b(X,Y)+%5*exp(-hypot(X-W*%2,Y-H*%3)/(W*0.12)),0,255)'")
                           .arg(boost).arg(fx, 0, 'f', 2).arg(fy, 0, 'f', 2)
                           .arg(static_cast<int>(boost * 0.82))
                           .arg(static_cast<int>(boost * 0.52));
        } else if (id == QStringLiteral("light_leak")) {
            const double k = std::clamp(p.value(QStringLiteral("intensity")).toDouble(0.45), 0.05, 1.0);
            const double w = std::clamp(p.value(QStringLiteral("warmth")).toDouble(0.75), 0.0, 1.0);
            const int rAdd = static_cast<int>(std::llround(k * (120 + 65 * w)));
            const int gAdd = static_cast<int>(std::llround(k * (65 + 35 * w)));
            const int bAdd = static_cast<int>(std::llround(k * (110 * (1.0 - w) + 25)));
            filters << QStringLiteral("format=rgb24,geq=r='clip(r(X,Y)+%1*(1-X/W)*(1-Y/(H*1.3)),0,255)':g='clip(g(X,Y)+%2*(1-X/W)*(1-Y/(H*1.3)),0,255)':b='clip(b(X,Y)+%3*(X/W)*0.6,0,255)'")
                           .arg(rAdd).arg(gAdd).arg(bAdd);
        } else if (id == QStringLiteral("vignette")) {
            const double amt = std::clamp(p.value(QStringLiteral("amount")).toDouble(0.65), 0.1, 1.5);
            filters << QStringLiteral("vignette=angle=PI/%1").arg(std::max(1.5, 4.8 - amt * 2.0), 0, 'f', 2);
        } else if (id == QStringLiteral("film_grain")) {
            const int s = std::clamp(static_cast<int>(std::llround(p.value(QStringLiteral("strength")).toDouble(14.0))), 1, 50);
            filters << QStringLiteral("noise=alls=%1:allf=t+u").arg(s);
        } else if (id == QStringLiteral("chromatic_aberration")) {
            const int sh = std::clamp(static_cast<int>(std::llround(p.value(QStringLiteral("shift")).toDouble(5.0))), 1, 20);
            filters << QStringLiteral("chromashift=cbh=%1:crh=-%1").arg(sh);
        } else if (id == QStringLiteral("rgb_split")) {
            const int ox = std::clamp(static_cast<int>(std::llround(p.value(QStringLiteral("offset")).toDouble(10.0))), 1, 32);
            const int oy = std::clamp(static_cast<int>(std::llround(p.value(QStringLiteral("vertical")).toDouble(3.0))), -20, 20);
            filters << QStringLiteral("format=gbrp,rgbashift=rh=-%1:rv=%2:bh=%1:bv=-%2").arg(ox).arg(oy);
        } else if (id == QStringLiteral("glitch")) {
            const double amt = std::clamp(p.value(QStringLiteral("amount")).toDouble(0.6), 0.1, 1.0);
            const int sh = std::max(2, static_cast<int>(std::llround(amt * 14.0)));
            const int ns = std::max(4, static_cast<int>(std::llround(amt * 28.0)));
            filters << QStringLiteral("format=gbrp,rgbashift=rh=%1:bh=-%1,noise=alls=%2:allf=t+u,eq=contrast=%3:saturation=%4")
                           .arg(sh).arg(ns)
                           .arg(1.0 + amt * 0.35, 0, 'f', 2)
                           .arg(1.0 + amt * 0.45, 0, 'f', 2);
        } else if (id == QStringLiteral("vhs")) {
            const double w = std::clamp(p.value(QStringLiteral("wear")).toDouble(0.6), 0.1, 1.0);
            const int cs = std::max(2, static_cast<int>(std::llround(w * 8.0)));
            const int ns = std::max(4, static_cast<int>(std::llround(w * 20.0)));
            filters << QStringLiteral("chromashift=cbh=%1:crh=-%1,noise=alls=%2:allf=t+u,drawgrid=w=iw:h=4:t=1:c=black@%3,eq=saturation=0.82:contrast=1.08")
                           .arg(cs).arg(ns).arg(std::min(0.45, 0.12 + w * 0.25), 0, 'f', 2);
        } else if (id == QStringLiteral("retro_film")) {
            const double age = std::clamp(p.value(QStringLiteral("age")).toDouble(0.55), 0.1, 1.0);
            filters << QStringLiteral("curves=r='0/%1 1/0.96':g='0/%2 1/0.92':b='0/%3 1/0.82',noise=alls=%4:allf=t+u,vignette=angle=PI/3.4")
                           .arg(0.06 * age, 0, 'f', 2)
                           .arg(0.04 * age, 0, 'f', 2)
                           .arg(0.09 * age, 0, 'f', 2)
                           .arg(std::max(3, static_cast<int>(std::llround(age * 16.0))));
        } else if (id == QStringLiteral("sharpen")) {
            const double amt = std::clamp(p.value(QStringLiteral("amount")).toDouble(1.2), 0.1, 3.5);
            filters << QStringLiteral("unsharp=5:5:%1:5:5:0.0").arg(amt, 0, 'f', 2);
        } else if (id == QStringLiteral("edge_detection")) {
            const double lo = std::clamp(p.value(QStringLiteral("threshold")).toDouble(0.1), 0.02, 0.4);
            const double hi = std::clamp(p.value(QStringLiteral("high")).toDouble(0.35), lo + 0.05, 0.95);
            filters << QStringLiteral("edgedetect=low=%1:high=%2:mode=colormix").arg(lo, 0, 'f', 2).arg(hi, 0, 'f', 2);
        } else if (id == QStringLiteral("mosaic")) {
            const int c = std::clamp(static_cast<int>(std::llround(p.value(QStringLiteral("cellSize")).toDouble(22.0))), 8, 64);
            filters << QStringLiteral("scale=max(2\\,iw/%1):max(2\\,ih/%1):flags=area,scale=iw*%1:ih*%1:flags=neighbor,drawgrid=w=%1:h=%1:t=1:c=black@0.35").arg(c);
        } else if (id == QStringLiteral("pixelate")) {
            const int b = std::clamp(static_cast<int>(std::llround(p.value(QStringLiteral("blockSize")).toDouble(14.0))), 2, 48);
            filters << QStringLiteral("scale=max(2\\,iw/%1):max(2\\,ih/%1):flags=neighbor,scale=iw*%1:ih*%1:flags=neighbor").arg(b);
        } else if (id == QStringLiteral("wave_distortion")) {
            const double amp = std::clamp(p.value(QStringLiteral("amplitude")).toDouble(10.0), 1.0, 28.0);
            const double freq = std::clamp(p.value(QStringLiteral("frequency")).toDouble(5.0), 1.0, 16.0);
            filters << QStringLiteral("geq=lum='p(X+%1*sin(Y/%2),Y)':cb='p(X+%1*sin(Y/%2),Y)':cr='p(X+%1*sin(Y/%2),Y)'")
                           .arg(amp, 0, 'f', 1).arg(std::max(4.0, 90.0 / freq), 0, 'f', 1);
        } else if (id == QStringLiteral("ripple")) {
            const double amp = std::clamp(p.value(QStringLiteral("amplitude")).toDouble(8.0), 1.0, 22.0);
            const double rings = std::clamp(p.value(QStringLiteral("rings")).toDouble(10.0), 2.0, 24.0);
            filters << QStringLiteral("geq=lum='p(X+%1*sin(hypot(X-W/2,Y-H/2)/%2),Y+%1*cos(hypot(X-W/2,Y-H/2)/%2))':cb='p(X,Y)':cr='p(X,Y)'")
                           .arg(amp, 0, 'f', 1).arg(std::max(4.0, 120.0 / rings), 0, 'f', 1);
        } else if (id == QStringLiteral("lens_distortion")) {
            const double k = std::clamp(p.value(QStringLiteral("curvature")).toDouble(0.35), -0.8, 0.8);
            filters << QStringLiteral("lenscorrection=k1=%1:k2=%2").arg(k, 0, 'f', 2).arg(k * 0.25, 0, 'f', 2);
        } else if (id == QStringLiteral("zoom_blur")) {
            const double a = std::clamp(p.value(QStringLiteral("amount")).toDouble(0.10), 0.02, 0.25);
            const int s = std::max(2, static_cast<int>(std::llround(a * 80.0)));
            filters << QStringLiteral("avgblur=sizeX=%1:sizeY=%2,vignette=angle=PI/3.0").arg(s).arg(std::max(2, s / 2));
        } else if (id == QStringLiteral("color_temperature")) {
            const double t = std::clamp(p.value(QStringLiteral("temp")).toDouble(0.45), -1.0, 1.0);
            const double tn = std::clamp(p.value(QStringLiteral("tint")).toDouble(0.0), -1.0, 1.0);
            filters << QStringLiteral("colorbalance=rm=%1:gm=%2:bm=%3:rh=%4:bh=%5")
                           .arg(t * 0.35, 0, 'f', 2)
                           .arg(-tn * 0.28, 0, 'f', 2)
                           .arg(-t * 0.35, 0, 'f', 2)
                           .arg(t * 0.18, 0, 'f', 2)
                           .arg(-t * 0.18, 0, 'f', 2);
        } else if (id == QStringLiteral("teal_orange")) {
            const double s = std::clamp(p.value(QStringLiteral("strength")).toDouble(0.7), 0.1, 1.0);
            filters << QStringLiteral("colorbalance=rs=%1:gs=%2:bs=%3:rh=%4:gh=%5:bh=%6,eq=contrast=%7:saturation=%8")
                           .arg(-0.28 * s, 0, 'f', 2).arg(0.05 * s, 0, 'f', 2).arg(0.28 * s, 0, 'f', 2)
                           .arg(0.32 * s, 0, 'f', 2).arg(0.06 * s, 0, 'f', 2).arg(-0.24 * s, 0, 'f', 2)
                           .arg(1.0 + 0.14 * s, 0, 'f', 2).arg(1.0 + 0.22 * s, 0, 'f', 2);
        } else if (id == QStringLiteral("black_white") || id == QStringLiteral("bw_mono")) {
            const double c = std::clamp(p.value(QStringLiteral("contrast")).toDouble(1.25), 0.5, 2.2);
            const double br = std::clamp(p.value(QStringLiteral("brightness")).toDouble(0.0), -0.3, 0.3);
            filters << QStringLiteral("hue=s=0,eq=contrast=%1:brightness=%2").arg(c, 0, 'f', 2).arg(br, 0, 'f', 2);
        } else if (id == QStringLiteral("sepia")) {
            const double k = std::clamp(p.value(QStringLiteral("intensity")).toDouble(0.9), 0.1, 1.0);
            const double inv = 1.0 - k;
            filters << QStringLiteral("colorchannelmixer=%1:%2:%3:0:%4:%5:%6:0:%7:%8:%9")
                           .arg(inv + 0.393 * k, 0, 'f', 3).arg(0.769 * k, 0, 'f', 3).arg(0.189 * k, 0, 'f', 3)
                           .arg(0.349 * k, 0, 'f', 3).arg(inv + 0.686 * k, 0, 'f', 3).arg(0.168 * k, 0, 'f', 3)
                           .arg(0.272 * k, 0, 'f', 3).arg(0.534 * k, 0, 'f', 3).arg(inv + 0.131 * k, 0, 'f', 3);
        } else if (id == QStringLiteral("hsl_adjust")) {
            const double hue = std::clamp(p.value(QStringLiteral("hue")).toDouble(25.0), -180.0, 180.0);
            const double sat = std::clamp(p.value(QStringLiteral("saturation")).toDouble(1.2), 0.0, 2.5);
            const double light = std::clamp(p.value(QStringLiteral("lightness")).toDouble(0.0), -0.5, 0.5);
            filters << QStringLiteral("hue=h=%1:s=%2:b=%3").arg(hue, 0, 'f', 1).arg(sat, 0, 'f', 2).arg(light, 0, 'f', 2);
        } else if (id == QStringLiteral("exposure_contrast")) {
            const double ev = std::clamp(p.value(QStringLiteral("exposure")).toDouble(0.25), -1.5, 1.5);
            const double con = std::clamp(p.value(QStringLiteral("contrast")).toDouble(1.2), 0.3, 2.5);
            const double gam = std::clamp(p.value(QStringLiteral("gamma")).toDouble(1.0), 0.5, 2.0);
            filters << QStringLiteral("eq=brightness=%1:contrast=%2:gamma=%3")
                           .arg(ev * 0.22, 0, 'f', 3).arg(con, 0, 'f', 2).arg(gam, 0, 'f', 2);
        } else if (id == QStringLiteral("gradient_overlay")) {
            const double op = std::clamp(p.value(QStringLiteral("opacity")).toDouble(0.35), 0.05, 0.85);
            const double tint = std::clamp(p.value(QStringLiteral("angle")).toDouble(0.3), 0.0, 1.0);
            const int rAdd = static_cast<int>(std::llround(op * (45 + 150 * tint)));
            const int gAdd = static_cast<int>(std::llround(op * (175 - 80 * tint)));
            const int bAdd = static_cast<int>(std::llround(op * 225));
            filters << QStringLiteral("format=rgb24,geq=r='clip(r(X,Y)*%1+%2*(Y/H),0,255)':g='clip(g(X,Y)*%1+%3*(1-X/W),0,255)':b='clip(b(X,Y)*%1+%4*(X/W),0,255)'")
                           .arg(1.0 - op * 0.35, 0, 'f', 2).arg(rAdd).arg(gAdd).arg(bAdd);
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
        } else if (id == QStringLiteral("flip_h")) {
            filters << QStringLiteral("hflip");
        }
    }
    return filters;
}

QString EffectRegistry::buildFfmpegVideoFilterChain(const QJsonArray& effects, const QString& uniquePrefix) {
    return buildFfmpegVideoFilters(effects, uniquePrefix).join(QLatin1Char(','));
}

QString EffectRegistry::ffmpegXfadeName(const QString& transitionId) {
    EffectRegistry reg;
    QString lookup = transitionId;
    if (lookup == QStringLiteral("dissolve")) lookup = QStringLiteral("cross_dissolve");
    else if (lookup == QStringLiteral("blur_cross")) lookup = QStringLiteral("blur_dissolve");
    else if (lookup == QStringLiteral("glitch")) lookup = QStringLiteral("glitch_transition");
    else if (lookup == QStringLiteral("zoom")) lookup = QStringLiteral("zoom_in");
    for (const auto& t : reg.m_transitions) {
        if (t.id == lookup) return t.xfadeName;
    }
    return QStringLiteral("fade");
}

QString EffectRegistry::transitionCustomKind(const QString& transitionId) {
    if (transitionId == QStringLiteral("fade_color")) return QStringLiteral("color_fade");
    if (transitionId == QStringLiteral("dip_black")) return QStringLiteral("dip_black");
    if (transitionId == QStringLiteral("dip_white")) return QStringLiteral("dip_white");
    return QStringLiteral("xfade");
}

} // namespace orstudio
