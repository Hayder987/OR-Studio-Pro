pragma Singleton
import QtQuick

QtObject {
    // Surfaces (dark charcoal-navy, original OR Studio Pro palette)
    readonly property color bgRoot: "#0A0D12"
    readonly property color bgPanel: "#10141C"
    readonly property color bgSurface: "#151B25"
    readonly property color bgRaised: "#1B2230"
    readonly property color bgInput: "#0D1118"
    readonly property color bgHover: "#20293A"
    readonly property color border: "#242D3D"
    readonly property color borderStrong: "#324056"

    // Brand accents (restrained cyan / blue)
    readonly property color accent: "#22B8E6"
    readonly property color accentHover: "#38BDF8"
    readonly property color accentActive: "#0EA5E9"
    readonly property color accentSubtle: "#0D2B3E"
    readonly property color accentText: "#06131C"

    // Semantic colors
    readonly property color textPrimary: "#F1F5F9"
    readonly property color textSecondary: "#94A3B8"
    readonly property color textMuted: "#64748B"
    readonly property color success: "#34D399"
    readonly property color warning: "#F59E0B"
    readonly property color danger: "#EF4444"

    // Timeline clip colors matching lower-ui-timeline-design.png hierarchy
    readonly property color tlBg: "#12151B"
    readonly property color tlHeaderBg: "#151921"
    readonly property color tlRulerBg: "#11151C"
    readonly property color tlLaneAlt: "#141820"
    readonly property color clipTextBg: "#9D4E35"
    readonly property color clipTextBorder: "#C56B4D"
    readonly property color clipVideoHeader: "#0E6272"
    readonly property color clipVideoBody: "#0A3A44"
    readonly property color clipAudioHeader: "#163B63"
    readonly property color clipAudioBody: "#0F2640"
    readonly property color waveBar: "#3B8ED0"
    readonly property color wavePeak: "#E07A48"
    readonly property color transitionBg: "#33FFFFFF"

    // Metrics
    readonly property int topBarHeight: 48
    readonly property int railWidth: 58
    readonly property int radiusSm: 5
    readonly property int radiusMd: 8
    readonly property int radiusLg: 12
    readonly property string fontMono: "Consolas"
}
