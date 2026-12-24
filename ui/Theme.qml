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
    readonly property color border: "#263042"
    readonly property color borderStrong: "#384863"

    // Brand accents (restrained cyan / blue)
    readonly property color accent: "#22B8E6"
    readonly property color accentHover: "#38BDF8"
    readonly property color accentActive: "#0EA5E9"
    readonly property color accentSubtle: "#0D2B3E"
    readonly property color accentText: "#06131C"

    // Dedicated high-visibility Export button colors
    readonly property color exportBlue: "#2563EB"
    readonly property color exportBlueHover: "#3B82F6"
    readonly property color exportBlueActive: "#1D4ED8"
    readonly property color exportText: "#FFFFFF"

    // Crisp light-blue selection border for selected timeline objects
    readonly property color selectionBorder: "#7DD3FC"

    // Semantic colors
    readonly property color textPrimary: "#F8FAFC"
    readonly property color textSecondary: "#CBD5E1"
    readonly property color textMuted: "#8B9CB3"
    readonly property color success: "#34D399"
    readonly property color warning: "#FBBF24"
    readonly property color danger: "#F87171"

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
    readonly property color clipCaptionBg: "#6B4E71"
    readonly property color clipCaptionBorder: "#9A74A1"
    readonly property color waveBar: "#3B8ED0"
    readonly property color wavePeak: "#E07A48"
    readonly property color transitionBg: "#33FFFFFF"

    // Typography scale (+~4px over legacy small labels while keeping clear hierarchy)
    readonly property int fontXs: 12
    readonly property int fontSm: 13
    readonly property int fontMd: 14
    readonly property int fontBase: 15
    readonly property int fontLg: 17
    readonly property int fontXl: 20
    readonly property int fontTitle: 26

    // Metrics
    readonly property int topBarHeight: 54
    readonly property int railWidth: 72
    readonly property int radiusSm: 6
    readonly property int radiusMd: 8
    readonly property int radiusLg: 12
    readonly property string fontMono: "Consolas"
}
