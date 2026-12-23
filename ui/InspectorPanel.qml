import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: inspector
    color: Theme.bgPanel
    clip: true

    property string activeTab: "Basics"
    readonly property var selectedClip: timelineModel.selectedClip
    readonly property bool hasClip: timelineModel.selectedClipId !== "" && selectedClip.id !== undefined

    signal closeRequested()

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.border
    }

    component PropField: ColumnLayout {
        property string label: ""
        property string unit: ""
        property string value: ""
        signal submitted(string val)
        spacing: 3
        Layout.fillWidth: true
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Label { text: label; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.DemiBold; font.letterSpacing: 0.4; Layout.fillWidth: true }
            Label { text: unit; color: Theme.textMuted; font.pixelSize: 9; visible: unit !== "" }
        }
        TextField {
            Layout.fillWidth: true
            implicitHeight: 30
            text: parent.value
            color: Theme.textPrimary
            font.pixelSize: 11
            font.family: Theme.fontMono
            onEditingFinished: parent.submitted(text)
            background: Rectangle {
                radius: Theme.radiusSm
                color: Theme.bgInput
                border.color: parent.activeFocus ? Theme.accent : Theme.border
                border.width: 1
            }
        }
    }

    component SliderRow: ColumnLayout {
        property string label: ""
        property real fromVal: 0
        property real toVal: 1
        property real val: 0
        property string suffix: ""
        signal adjusted(real nextVal)
        spacing: 2
        Layout.fillWidth: true
        RowLayout {
            Layout.fillWidth: true
            Label { text: label; color: Theme.textSecondary; font.pixelSize: 11; Layout.fillWidth: true }
            Label { text: val.toFixed(2) + suffix; color: Theme.accentHover; font.pixelSize: 10; font.family: Theme.fontMono }
        }
        Slider {
            Layout.fillWidth: true
            implicitHeight: 18
            from: fromVal; to: toVal; value: val
            onMoved: adjusted(value)
            background: Rectangle {
                x: parent.leftPadding; y: parent.topPadding + parent.availableHeight / 2 - 2
                width: parent.availableWidth; height: 4; radius: 2; color: Theme.bgInput
                Rectangle { width: parent.parent.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
            }
            handle: Rectangle {
                x: parent.leftPadding + parent.visualPosition * (parent.availableWidth - 12)
                y: parent.topPadding + parent.availableHeight / 2 - 6
                width: 12; height: 12; radius: 6; color: Theme.accentHover; border.color: Theme.bgPanel; border.width: 1.5
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        // Header
        RowLayout {
            Layout.fillWidth: true
            OrIcon { name: "effects"; color: Theme.textSecondary; width: 14; height: 14 }
            ColumnLayout {
                spacing: 0
                Label { text: "Inspector"; color: Theme.textPrimary; font.pixelSize: 14; font.weight: Font.DemiBold }
                Label { text: inspector.hasClip ? "Clip properties" : "No clip selected"; color: Theme.textMuted; font.pixelSize: 10 }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 24; implicitHeight: 24
                onClicked: inspector.closeRequested()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 12; height: 12; anchors.centerIn: parent }
            }
        }

        // Selected clip summary card (matches upper-ui.png)
        Rectangle {
            visible: inspector.hasClip
            Layout.fillWidth: true
            implicitHeight: 54
            radius: Theme.radiusMd
            color: Theme.bgSurface
            border.color: Theme.border
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 9
                Rectangle {
                    width: 34; height: 34; radius: 7
                    color: inspector.selectedClip.kind === "audio" ? Theme.clipAudioHeader
                           : (inspector.selectedClip.kind === "text" ? Theme.clipTextBg : Theme.clipVideoHeader)
                    OrIcon {
                        name: inspector.selectedClip.kind === "audio" ? "audio" : (inspector.selectedClip.kind === "text" ? "text" : "video")
                        color: Theme.textPrimary; width: 16; height: 16; anchors.centerIn: parent
                    }
                }
                ColumnLayout {
                    spacing: 1; Layout.fillWidth: true
                    Label { text: inspector.selectedClip.name || ""; color: Theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; elide: Text.ElideMiddle; Layout.fillWidth: true }
                    Label { text: (inspector.selectedClip.kind || "clip").toUpperCase() + " clip · " + timelineModel.selectedClipTrackName; color: Theme.textMuted; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                }
                Rectangle {
                    radius: 9; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1
                    implicitWidth: typeBadge.implicitWidth + 12; implicitHeight: 19
                    Label { id: typeBadge; anchors.centerIn: parent; text: (inspector.selectedClip.kind || "CLIP").toUpperCase(); color: Theme.accentHover; font.pixelSize: 8; font.weight: Font.Bold }
                }
            }
        }

        // Underline tab bar: Basics | Video | Color | Audio | Keys | FX
        RowLayout {
            visible: inspector.hasClip
            Layout.fillWidth: true
            spacing: 2
            Repeater {
                model: ["Basics", "Video", "Color", "Audio", "Keys", "FX"]
                Item {
                    required property string modelData
                    readonly property bool active: inspector.activeTab === modelData
                    Layout.fillWidth: true
                    implicitHeight: 28
                    Label {
                        anchors.centerIn: parent
                        text: modelData
                        font.pixelSize: 11
                        font.weight: parent.active ? Font.DemiBold : Font.Normal
                        color: parent.active ? Theme.accentHover : Theme.textSecondary
                    }
                    Rectangle {
                        anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right
                        height: parent.active ? 2 : 1
                        color: parent.active ? Theme.accent : Theme.border
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: inspector.activeTab = modelData }
                }
            }
        }

        // Empty state
        ColumnLayout {
            visible: !inspector.hasClip
            Layout.fillWidth: true
            Layout.fillHeight: true
            Item { Layout.fillHeight: true }
            OrIcon { name: "cursor"; color: Theme.textMuted; width: 28; height: 28; Layout.alignment: Qt.AlignHCenter }
            Label {
                text: "Select a clip on the timeline to inspect and edit its properties."
                color: Theme.textMuted; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
            Item { Layout.fillHeight: true }
        }

        // Tab content
        ScrollView {
            visible: inspector.hasClip
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: parent.width - 6
                spacing: 12

                // BASICS TAB
                ColumnLayout {
                    visible: inspector.activeTab === "Basics"
                    Layout.fillWidth: true
                    spacing: 10
                    Label { text: "BASICS"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.7 }

                    PropField {
                        label: "NAME"
                        value: inspector.selectedClip.name || ""
                        onSubmitted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "name", v); }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        PropField {
                            label: "TRACK"
                            value: timelineModel.selectedClipTrackName
                            onSubmitted: function(v) {}
                        }
                        PropField {
                            label: "DURATION"; unit: "sec"
                            value: ((inspector.selectedClip.durationTicks || 0) / 60000.0).toFixed(2)
                            onSubmitted: function(v) { var n = parseFloat(v); if (!isNaN(n) && n > 0.05) timelineModel.updateClipProperty(inspector.selectedClip.id, "durationTicks", Math.round(n * 60000)); }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        PropField {
                            label: "START"; unit: "sec"
                            value: ((inspector.selectedClip.startTicks || 0) / 60000.0).toFixed(2)
                            onSubmitted: function(v) { var n = parseFloat(v); if (!isNaN(n) && n >= 0) timelineModel.updateClipProperty(inspector.selectedClip.id, "startTicks", Math.round(n * 60000)); }
                        }
                        PropField {
                            label: "SPEED"; unit: "x"
                            value: Number(inspector.selectedClip.speed || 1.0).toFixed(2)
                            onSubmitted: function(v) { var n = parseFloat(v); if (!isNaN(n) && n >= 0.1) timelineModel.updateClipProperty(inspector.selectedClip.id, "speed", n); }
                        }
                    }

                    // Text content box for text clips
                    ColumnLayout {
                        visible: inspector.selectedClip.kind === "text" || inspector.selectedClip.kind === "subtitle"
                        Layout.fillWidth: true; spacing: 3
                        Label { text: "TEXT CONTENT"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.DemiBold }
                        TextField {
                            Layout.fillWidth: true; implicitHeight: 34
                            text: inspector.selectedClip.textContent || ""
                            color: Theme.textPrimary; font.pixelSize: 12
                            onEditingFinished: timelineModel.updateClipProperty(inspector.selectedClip.id, "textContent", text)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                        }
                    }

                    // Freeze frame control (matches upper-ui.png)
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        PropField {
                            label: "FREEZE"; unit: "sec"
                            value: (inspector.selectedClip.freezeFrameSec !== undefined && inspector.selectedClip.freezeFrameSec >= 0)
                                   ? Number(inspector.selectedClip.freezeFrameSec).toFixed(2) : "off"
                            onSubmitted: function(v) {
                                if (v.toLowerCase() === "off") timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", -1.0);
                                else { var n = parseFloat(v); if (!isNaN(n) && n >= 0) timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", n); }
                            }
                        }
                        Button {
                            text: "Hold"
                            implicitHeight: 30; Layout.alignment: Qt.AlignBottom
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", Math.max(0, (timelineModel.playheadTicks - inspector.selectedClip.startTicks) / 60000.0))
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                            contentItem: Label { text: "Hold"; color: Theme.textPrimary; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            text: "Clear"
                            implicitHeight: 30; Layout.alignment: Qt.AlignBottom
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", -1.0)
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Clear"; color: Theme.textSecondary; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                }

                // VIDEO TAB
                ColumnLayout {
                    visible: inspector.activeTab === "Video"
                    Layout.fillWidth: true; spacing: 10
                    Label { text: "TRANSFORM"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold }
                    SliderRow { label: "Opacity"; fromVal: 0; toVal: 1; val: inspector.selectedClip.opacity !== undefined ? inspector.selectedClip.opacity : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "opacity", v); } }
                    SliderRow { label: "Scale"; fromVal: 0.1; toVal: 3.0; val: inspector.selectedClip.scale !== undefined ? inspector.selectedClip.scale : 1; suffix: "x"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "scale", v); } }
                    SliderRow { label: "Rotation"; fromVal: -180; toVal: 180; val: inspector.selectedClip.rotation || 0; suffix: "°"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "rotation", v); } }
                    SliderRow { label: "Position X"; fromVal: -1920; toVal: 1920; val: inspector.selectedClip.posX || 0; suffix: "px"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "posX", v); } }
                    SliderRow { label: "Position Y"; fromVal: -1080; toVal: 1080; val: inspector.selectedClip.posY || 0; suffix: "px"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "posY", v); } }
                }

                // COLOR TAB
                ColumnLayout {
                    visible: inspector.activeTab === "Color"
                    Layout.fillWidth: true; spacing: 10
                    Label { text: "COLOR GRADING"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold }
                    SliderRow { label: "Exposure"; fromVal: -2.0; toVal: 2.0; val: inspector.selectedClip.exposure || 0; suffix: " EV"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "exposure", v); } }
                    SliderRow { label: "Contrast"; fromVal: 0.0; toVal: 2.5; val: inspector.selectedClip.contrast !== undefined ? inspector.selectedClip.contrast : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "contrast", v); } }
                    SliderRow { label: "Highlights"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.highlights || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "highlights", v); } }
                    SliderRow { label: "Shadows"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.shadows || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "shadows", v); } }
                    SliderRow { label: "Saturation"; fromVal: 0.0; toVal: 2.5; val: inspector.selectedClip.saturation !== undefined ? inspector.selectedClip.saturation : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "saturation", v); } }
                    SliderRow { label: "Temperature"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.temperature || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "temperature", v); } }
                    Label { text: "Color wheels, curves, LUTs & scopes connect in Phase 6."; color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                }

                // AUDIO TAB
                ColumnLayout {
                    visible: inspector.activeTab === "Audio"
                    Layout.fillWidth: true; spacing: 10
                    Label { text: "AUDIO MIX"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold }
                    SliderRow { label: "Volume"; fromVal: 0.0; toVal: 2.0; val: inspector.selectedClip.volume !== undefined ? inspector.selectedClip.volume : 1; suffix: "x"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "volume", v); } }
                    SliderRow { label: "Fade In"; fromVal: 0.0; toVal: 5.0; val: inspector.selectedClip.fadeInSec || 0; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "fadeInSec", v); } }
                    SliderRow { label: "Fade Out"; fromVal: 0.0; toVal: 5.0; val: inspector.selectedClip.fadeOutSec || 0; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "fadeOutSec", v); } }
                    Label { text: "EQ, compressor, limiter, denoise & ducking arrive in Phase 7."; color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                }

                // KEYS / FX TABS
                Label {
                    visible: inspector.activeTab === "Keys"
                    text: "Keyframe interpolation curves (Linear, Ease In/Out, Hold, Bezier) are scheduled for Phase 4."
                    color: Theme.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Label {
                    visible: inspector.activeTab === "FX"
                    text: "Clip effect stack & D3D11 HLSL shaders are scheduled for Phase 6."
                    color: Theme.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
            }
        }
    }
}
