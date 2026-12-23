import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Rectangle {
    id: inspector
    color: Theme.bgPanel
    clip: true

    property string activeTab: "Basics"
    property string activeScope: "Histogram"
    property string keyPropFilter: "All"
    property string newKeyProp: "opacity"
    property string newKeyEasing: "ease_in_out"
    property string selectedNewFxId: "gaussian_blur"
    readonly property var selectedClip: timelineModel.selectedClip
    readonly property bool hasClip: timelineModel.selectedClipId !== "" && selectedClip.id !== undefined

    onActiveTabChanged: playbackController.scopesEnabled = (activeTab === "Color")

    FileDialog {
        id: loadLutDlg
        title: "Load 3D LUT (.cube)"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Cube 3D LUT (*.cube)", "All Files (*)"]
        onAccepted: {
            var p = selectedFile.toString().replace(/^file:\/\/\//, "");
            if (p !== "" && colorEngine.validateCubeFile(p) && inspector.hasClip) {
                timelineModel.updateClipProperty(inspector.selectedClip.id, "lutPath", p);
            }
        }
    }

    component ColorWheelPad: ColumnLayout {
        property string wheelLabel: "LIFT"
        property real valR: 0
        property real valG: 0
        property real valB: 0
        signal wheelChanged(real r, real g, real b)
        spacing: 2
        Layout.fillWidth: true
        Label { text: wheelLabel; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold; Layout.alignment: Qt.AlignHCenter }
        Item {
            Layout.alignment: Qt.AlignHCenter
            width: 68; height: 68
            Canvas {
                id: wCanvas
                anchors.fill: parent
                readonly property real depR: valR
                readonly property real depB: valB
                onDepRChanged: requestPaint()
                onDepBChanged: requestPaint()
                Component.onCompleted: requestPaint()
                onPaint: {
                    var ctx = getContext("2d");
                    ctx.reset();
                    var cx = width / 2, cy = height / 2, rad = Math.min(cx, cy) - 2;
                    var grad = ctx.createRadialGradient(cx, cy, 2, cx, cy, rad);
                    grad.addColorStop(0, "#1C2433");
                    grad.addColorStop(1, "#0B101A");
                    ctx.fillStyle = grad;
                    ctx.beginPath(); ctx.arc(cx, cy, rad, 0, Math.PI * 2); ctx.fill();
                    ctx.strokeStyle = "#31415A"; ctx.lineWidth = 1; ctx.stroke();
                    // Color quadrant hint dots
                    ctx.fillStyle = "#EF4444"; ctx.fillRect(cx + rad - 8, cy - 2, 4, 4);
                    ctx.fillStyle = "#22C55E"; ctx.fillRect(cx - 2, cy - rad + 4, 4, 4);
                    ctx.fillStyle = "#38BDF8"; ctx.fillRect(cx - rad + 4, cy - 2, 4, 4);
                    // Crosshair
                    ctx.strokeStyle = "#243045"; ctx.beginPath();
                    ctx.moveTo(cx - rad + 6, cy); ctx.lineTo(cx + rad - 6, cy);
                    ctx.moveTo(cx, cy - rad + 6); ctx.lineTo(cx, cy + rad - 6); ctx.stroke();
                    // Puck position
                    var px = cx + (valR - valB) * rad * 0.45;
                    var py = cy - valG * rad * 0.45;
                    ctx.fillStyle = "#38BDF8"; ctx.beginPath(); ctx.arc(px, py, 4.5, 0, Math.PI * 2); ctx.fill();
                    ctx.strokeStyle = "#FFFFFF"; ctx.lineWidth = 1.2; ctx.stroke();
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.CrossCursor
                function push(mx, my) {
                    var nx = Math.max(-1, Math.min(1, (mx - width / 2) / (width * 0.42)));
                    var ny = Math.max(-1, Math.min(1, (height / 2 - my) / (height * 0.42)));
                    wheelChanged(nx * 0.6, ny * 0.6, -nx * 0.6);
                }
                onPressed: function(mouse) { push(mouse.x, mouse.y); }
                onPositionChanged: function(mouse) { if (pressed) push(mouse.x, mouse.y); }
                onDoubleClicked: wheelChanged(0, 0, 0)
            }
        }
    }

    signal closeRequested()
    signal openMixerRequested()

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.border
    }

    function hasKeyframeForProp(prop) {
        var kfs = selectedClip.keyframes || [];
        for (var i = 0; i < kfs.length; ++i) {
            if (kfs[i].property === prop) return true;
        }
        return false;
    }

    function filteredKeyframes() {
        var kfs = selectedClip.keyframes || [];
        if (keyPropFilter === "All") return kfs;
        var out = [];
        for (var i = 0; i < kfs.length; ++i) {
            if (kfs[i].property === keyPropFilter) out.push(kfs[i]);
        }
        return out;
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
            spacing: 6
            Label { text: label; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.DemiBold; font.letterSpacing: 0.4; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: unit; color: Theme.textMuted; font.pixelSize: 9; visible: unit !== ""; Layout.leftMargin: 4 }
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
        property string propKey: ""
        property real fromVal: 0
        property real toVal: 1
        property real val: 0
        property string suffix: ""
        signal adjusted(real nextVal)
        spacing: 2
        Layout.fillWidth: true
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Label { text: label; color: Theme.textSecondary; font.pixelSize: 11; Layout.fillWidth: true }
            Label { text: val.toFixed(2) + suffix; color: Theme.accentHover; font.pixelSize: 10; font.family: Theme.fontMono }
            ToolButton {
                visible: propKey !== ""
                implicitWidth: 18; implicitHeight: 18; padding: 0
                ToolTip.visible: hovered; ToolTip.text: "Add/update keyframe at playhead"
                onClicked: {
                    var rel = Math.max(0, timelineModel.playheadTicks - (inspector.selectedClip.startTicks || 0));
                    timelineModel.addOrUpdateKeyframe(inspector.selectedClip.id, propKey, rel, val, inspector.newKeyEasing);
                }
                background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: Rectangle {
                    width: 7; height: 7; rotation: 45; anchors.centerIn: parent
                    color: (propKey !== "" && inspector.hasKeyframeForProp(propKey)) ? Theme.accentHover : "transparent"
                    border.color: (propKey !== "" && inspector.hasKeyframeForProp(propKey)) ? Theme.accentHover : Theme.textMuted
                    border.width: 1.2
                }
            }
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
                Label {
                    text: timelineModel.selectedClipIds.length > 1
                          ? (timelineModel.selectedClipIds.length + " clips selected")
                          : (inspector.hasClip ? "Clip properties" : "No clip selected")
                    color: Theme.textMuted; font.pixelSize: 10
                }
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
                    Label { id: typeBadge; anchors.centerIn: parent; text: inspector.selectedClip.isCompound ? "COMPOUND" : (inspector.selectedClip.kind || "CLIP").toUpperCase(); color: Theme.accentHover; font.pixelSize: 8; font.weight: Font.Bold }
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

                    // Reverse & Mute/Disable toggles (styled dark checkboxes)
                    RowLayout {
                        Layout.fillWidth: true; spacing: 12
                        CheckBox {
                            id: revChk
                            text: "Reverse"
                            checked: inspector.selectedClip.reversed === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "reversed", checked)
                            indicator: Rectangle {
                                implicitWidth: 14; implicitHeight: 14; radius: 3
                                y: (parent.height - height) / 2
                                color: revChk.checked ? Theme.accent : Theme.bgInput
                                border.color: revChk.checked ? Theme.accentHover : Theme.borderStrong
                                border.width: 1
                                Rectangle { visible: revChk.checked; width: 6; height: 6; radius: 1.5; anchors.centerIn: parent; color: "#071117" }
                            }
                            contentItem: Label { leftPadding: 20; text: revChk.text; color: Theme.textSecondary; font.pixelSize: 11; verticalAlignment: Text.AlignVCenter }
                        }
                        CheckBox {
                            id: disChk
                            text: "Disabled"
                            checked: inspector.selectedClip.disabled === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "disabled", checked)
                            indicator: Rectangle {
                                implicitWidth: 14; implicitHeight: 14; radius: 3
                                y: (parent.height - height) / 2
                                color: disChk.checked ? Theme.warning : Theme.bgInput
                                border.color: disChk.checked ? Theme.warning : Theme.borderStrong
                                border.width: 1
                                Rectangle { visible: disChk.checked; width: 6; height: 6; radius: 1.5; anchors.centerIn: parent; color: "#071117" }
                            }
                            contentItem: Label { leftPadding: 20; text: disChk.text; color: Theme.textSecondary; font.pixelSize: 11; verticalAlignment: Text.AlignVCenter }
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

                    // Freeze frame control (cleanly spaced label & unit)
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        PropField {
                            Layout.fillWidth: true; Layout.minimumWidth: 108
                            label: "FREEZE"; unit: "sec"
                            value: (inspector.selectedClip.freezeFrameSec !== undefined && inspector.selectedClip.freezeFrameSec >= 0)
                                   ? Number(inspector.selectedClip.freezeFrameSec).toFixed(2) : "off"
                            onSubmitted: function(v) {
                                if (v.toLowerCase() === "off") timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", -1.0);
                                else { var n = parseFloat(v); if (!isNaN(n) && n >= 0) timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", n); }
                            }
                        }
                        Button {
                            implicitHeight: 30; Layout.alignment: Qt.AlignBottom; leftPadding: 8; rightPadding: 8
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", Math.max(0, (timelineModel.playheadTicks - inspector.selectedClip.startTicks) / 60000.0))
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                            contentItem: Label { text: "Hold"; color: Theme.textPrimary; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            implicitHeight: 30; Layout.alignment: Qt.AlignBottom; leftPadding: 7; rightPadding: 7
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", -1.0)
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Clear"; color: Theme.textSecondary; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    // Link / Group / Compound quick actions
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border; Layout.topMargin: 2 }
                    Label { text: "ORGANIZATION"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.6 }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Button {
                            Layout.fillWidth: true; implicitHeight: 26
                            onClicked: timelineModel.duplicateSelectedClips()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Duplicate"; color: Theme.textPrimary; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            visible: (inspector.selectedClip.linkedClipId || "") !== ""
                            Layout.fillWidth: true; implicitHeight: 26
                            onClicked: timelineModel.unlinkClip(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Unlink A/V"; color: Theme.accentHover; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            visible: inspector.selectedClip.isCompound === true
                            Layout.fillWidth: true; implicitHeight: 26
                            onClicked: timelineModel.expandCompoundClip(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "Expand"; color: Theme.accentHover; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            visible: timelineModel.selectedClipIds.length >= 2
                            Layout.fillWidth: true; implicitHeight: 26
                            onClicked: timelineModel.groupSelectedClips()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "Group"; color: Theme.accentHover; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                }

                // VIDEO TAB
                ColumnLayout {
                    visible: inspector.activeTab === "Video"
                    Layout.fillWidth: true; spacing: 10
                    Label { text: "TRANSFORM & COMPOSITE"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold }
                    SliderRow { label: "Opacity"; propKey: "opacity"; fromVal: 0; toVal: 1; val: inspector.selectedClip.opacity !== undefined ? inspector.selectedClip.opacity : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "opacity", v); } }
                    SliderRow { label: "Scale"; propKey: "scale"; fromVal: 0.1; toVal: 3.0; val: inspector.selectedClip.scale !== undefined ? inspector.selectedClip.scale : 1; suffix: "x"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "scale", v); } }
                    SliderRow { label: "Rotation"; propKey: "rotation"; fromVal: -180; toVal: 180; val: inspector.selectedClip.rotation || 0; suffix: "°"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "rotation", v); } }
                    SliderRow { label: "Position X"; propKey: "posX"; fromVal: -1920; toVal: 1920; val: inspector.selectedClip.posX || 0; suffix: "px"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "posX", v); } }
                    SliderRow { label: "Position Y"; propKey: "posY"; fromVal: -1080; toVal: 1080; val: inspector.selectedClip.posY || 0; suffix: "px"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "posY", v); } }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Label { text: "Blend Mode"; color: Theme.textSecondary; font.pixelSize: 11; Layout.fillWidth: true }
                        ComboBox {
                            implicitWidth: 118; implicitHeight: 26; font.pixelSize: 10
                            model: ["normal", "multiply", "screen", "overlay", "darken", "lighten"]
                            currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.blendMode || "normal"))
                            onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "blendMode", currentText)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                            indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                        }
                    }

                    // Typography & styling when text/subtitle clip selected
                    ColumnLayout {
                        visible: inspector.selectedClip.kind === "text" || inspector.selectedClip.kind === "subtitle"
                        Layout.fillWidth: true; spacing: 8
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                        Label { text: "TEXT STYLE"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold }
                        SliderRow { label: "Font Size"; fromVal: 16; toVal: 120; val: inspector.selectedClip.textFontSize || 48; suffix: "px"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textFontSize", Math.round(v)); } }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 5
                            Label { text: "Color"; color: Theme.textSecondary; font.pixelSize: 10; Layout.fillWidth: true }
                            Repeater {
                                model: ["#FFFFFF", "#38BDF8", "#FBBF24", "#EF4444", "#22C55E"]
                                Rectangle {
                                    required property string modelData
                                    width: 18; height: 18; radius: 9; color: modelData
                                    border.color: (inspector.selectedClip.textColor || "#FFFFFF") === modelData ? Theme.accentHover : Theme.borderStrong
                                    border.width: (inspector.selectedClip.textColor || "#FFFFFF") === modelData ? 2 : 1
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "textColor", modelData) }
                                }
                            }
                        }
                        CheckBox {
                            id: vertChk
                            text: "Vertical Text Stack"
                            checked: inspector.selectedClip.textVertical === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "textVertical", checked)
                            indicator: Rectangle {
                                implicitWidth: 14; implicitHeight: 14; radius: 3; y: (parent.height - height) / 2
                                color: vertChk.checked ? Theme.accent : Theme.bgInput
                                border.color: vertChk.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1
                            }
                            contentItem: Label { leftPadding: 20; text: vertChk.text; color: Theme.textSecondary; font.pixelSize: 11; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                }

                // COLOR TAB (EXTENDED GRADING, WHEELS, 3D LUT, LIVE SCOPES)
                ColumnLayout {
                    visible: inspector.activeTab === "Color"
                    Layout.fillWidth: true; spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "COLOR GRADING"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold; Layout.fillWidth: true }
                        Button {
                            implicitHeight: 22; leftPadding: 7; rightPadding: 7
                            onClicked: timelineModel.resetClipColor(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Reset"; color: Theme.textSecondary; font.pixelSize: 9 }
                        }
                    }

                    // Live Video Scope Viewer
                    Rectangle {
                        Layout.fillWidth: true; height: 96; radius: Theme.radiusMd
                        color: "#090D14"; border.color: Theme.border; border.width: 1
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 4; spacing: 2
                            RowLayout {
                                Layout.fillWidth: true; spacing: 2
                                Repeater {
                                    model: ["Histogram", "Waveform", "Parade", "Vector"]
                                    Button {
                                        required property string modelData
                                        readonly property bool act: inspector.activeScope === modelData
                                        Layout.fillWidth: true; implicitHeight: 17; padding: 0
                                        onClicked: inspector.activeScope = modelData
                                        background: Rectangle { radius: 2; color: parent.act ? Theme.accentSubtle : "transparent" }
                                        contentItem: Label { text: modelData; font.pixelSize: 8; color: parent.act ? Theme.accentHover : Theme.textMuted; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                            Canvas {
                                id: scopeCanvas
                                Layout.fillWidth: true; Layout.fillHeight: true
                                readonly property var scopeData: playbackController.liveScopes
                                readonly property string modeDep: inspector.activeScope
                                onScopeDataChanged: requestPaint()
                                onModeDepChanged: requestPaint()
                                Component.onCompleted: requestPaint()
                                onPaint: {
                                    var ctx = getContext("2d");
                                    ctx.reset();
                                    var w = width, h = height;
                                    var sd = playbackController.liveScopes || {};
                                    ctx.strokeStyle = "#1B2434"; ctx.lineWidth = 1;
                                    ctx.beginPath(); ctx.moveTo(0, h / 2); ctx.lineTo(w, h / 2); ctx.stroke();

                                    if (inspector.activeScope === "Histogram" && sd.histL) {
                                        var drawHist = function(arr, col) {
                                            ctx.strokeStyle = col; ctx.lineWidth = 1.2; ctx.beginPath();
                                            for (var i = 0; i < arr.length; ++i) {
                                                var x = (i / (arr.length - 1)) * w;
                                                var y = h - arr[i] * (h - 4) - 2;
                                                if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
                                            }
                                            ctx.stroke();
                                        };
                                        drawHist(sd.histR, "#CCEF4444");
                                        drawHist(sd.histG, "#CC22C55E");
                                        drawHist(sd.histB, "#CC38BDF8");
                                    } else if (inspector.activeScope === "Waveform" && sd.waveform) {
                                        var cols = sd.wfCols || 64, rows = sd.wfRows || 24;
                                        var cw = w / cols, ch = h / rows;
                                        for (var r = 0; r < rows; ++r) {
                                            for (var c = 0; c < cols; ++c) {
                                                var v = sd.waveform[r * cols + c];
                                                if (v > 0.08) {
                                                    ctx.fillStyle = "rgba(56,189,248," + (v * 0.9) + ")";
                                                    ctx.fillRect(c * cw, h - (r + 1) * ch, Math.max(1.5, cw), Math.max(1.5, ch));
                                                }
                                            }
                                        }
                                    } else if (inspector.activeScope === "Parade" && sd.paradeR) {
                                        var pc = sd.wfCols || 64, pr = sd.wfRows || 24;
                                        var pw = (w / 3) / pc, ph = h / pr;
                                        var drawCh = function(arr, ox, rgb) {
                                            for (var r = 0; r < pr; ++r) {
                                                for (var c = 0; c < pc; c += 2) {
                                                    var val = arr[r * pc + c];
                                                    if (val > 0.1) {
                                                        ctx.fillStyle = "rgba(" + rgb + "," + (val * 0.85) + ")";
                                                        ctx.fillRect(ox + c * pw, h - (r + 1) * ph, Math.max(1.5, pw * 2), Math.max(1.5, ph));
                                                    }
                                                }
                                            }
                                        };
                                        drawCh(sd.paradeR, 0, "239,68,68");
                                        drawCh(sd.paradeG, w / 3, "34,197,94");
                                        drawCh(sd.paradeB, (w * 2) / 3, "56,189,248");
                                    } else if (inspector.activeScope === "Vector" && sd.vectorscope) {
                                        var vcx = w / 2, vcy = h / 2, vrad = Math.min(vcx, vcy) - 4;
                                        ctx.strokeStyle = "#26334A"; ctx.beginPath(); ctx.arc(vcx, vcy, vrad, 0, Math.PI * 2); ctx.stroke();
                                        ctx.fillStyle = "rgba(34,184,230,0.65)";
                                        var pts = sd.vectorscope;
                                        for (var k = 0; k < pts.length; ++k) {
                                            ctx.fillRect(vcx + pts[k][0] * vrad, vcy - pts[k][1] * vrad, 1.5, 1.5);
                                        }
                                    }
                                }
                            }
                        }
                    }

                    SliderRow { label: "Exposure"; propKey: "exposure"; fromVal: -2.0; toVal: 2.0; val: inspector.selectedClip.exposure || 0; suffix: " EV"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "exposure", v); } }
                    SliderRow { label: "Contrast"; propKey: "contrast"; fromVal: 0.0; toVal: 2.5; val: inspector.selectedClip.contrast !== undefined ? inspector.selectedClip.contrast : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "contrast", v); } }
                    SliderRow { label: "Highlights"; propKey: "highlights"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.highlights || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "highlights", v); } }
                    SliderRow { label: "Shadows"; propKey: "shadows"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.shadows || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "shadows", v); } }
                    SliderRow { label: "Whites"; propKey: "whites"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.whites || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "whites", v); } }
                    SliderRow { label: "Blacks"; propKey: "blacks"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.blacks || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "blacks", v); } }
                    SliderRow { label: "Saturation"; propKey: "saturation"; fromVal: 0.0; toVal: 2.5; val: inspector.selectedClip.saturation !== undefined ? inspector.selectedClip.saturation : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "saturation", v); } }
                    SliderRow { label: "Vibrance"; propKey: "vibrance"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.vibrance || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "vibrance", v); } }
                    SliderRow { label: "Temperature"; propKey: "temperature"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.temperature || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "temperature", v); } }
                    SliderRow { label: "Tint"; propKey: "tint"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.tint || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "tint", v); } }

                    // Lift / Gamma / Gain wheels
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "COLOR WHEELS (DOUBLE-CLICK TO RESET)"; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 4
                        ColorWheelPad {
                            wheelLabel: "LIFT"
                            valR: inspector.selectedClip.liftR || 0; valG: inspector.selectedClip.liftG || 0; valB: inspector.selectedClip.liftB || 0
                            onWheelChanged: function(r, g, b) {
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "liftR", r);
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "liftG", g);
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "liftB", b);
                            }
                        }
                        ColorWheelPad {
                            wheelLabel: "GAMMA"
                            valR: inspector.selectedClip.gammaR || 0; valG: inspector.selectedClip.gammaG || 0; valB: inspector.selectedClip.gammaB || 0
                            onWheelChanged: function(r, g, b) {
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "gammaR", r);
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "gammaG", g);
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "gammaB", b);
                            }
                        }
                        ColorWheelPad {
                            wheelLabel: "GAIN"
                            valR: inspector.selectedClip.gainR || 0; valG: inspector.selectedClip.gainG || 0; valB: inspector.selectedClip.gainB || 0
                            onWheelChanged: function(r, g, b) {
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "gainR", r);
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "gainG", g);
                                timelineModel.updateClipProperty(inspector.selectedClip.id, "gainB", b);
                            }
                        }
                    }

                    // 3D LUT (.cube)
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "3D LUT (.CUBE)"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 5
                        Button {
                            Layout.fillWidth: true; implicitHeight: 24
                            onClicked: loadLutDlg.open()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                            contentItem: Label { text: "Load .cube"; color: Theme.textPrimary; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            implicitHeight: 24; leftPadding: 8; rightPadding: 8
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "lutPath", "")
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Clear"; color: Theme.textMuted; font.pixelSize: 9 }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true; columns: 2; columnSpacing: 4; rowSpacing: 4
                        Repeater {
                            model: colorEngine.presetLuts
                            Button {
                                required property var modelData
                                Layout.fillWidth: true; implicitHeight: 22
                                onClicked: {
                                    var lutP = colorEngine.exportPresetLut(modelData.id, "");
                                    if (lutP !== "") timelineModel.updateClipProperty(inspector.selectedClip.id, "lutPath", lutP);
                                }
                                background: Rectangle { radius: Theme.radiusSm; color: (inspector.selectedClip.lutPath || "").indexOf(modelData.id) >= 0 ? Theme.accentSubtle : Theme.bgSurface; border.color: (inspector.selectedClip.lutPath || "").indexOf(modelData.id) >= 0 ? Theme.accent : Theme.border; border.width: 1 }
                                contentItem: Label { text: modelData.name; color: Theme.textSecondary; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                    }
                }

                // AUDIO TAB (MIX, 3-BAND EQ, DYNAMICS, RESTORATION, MIXER LAUNCHER)
                ColumnLayout {
                    visible: inspector.activeTab === "Audio"
                    Layout.fillWidth: true; spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "AUDIO MIX & FX"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold; Layout.fillWidth: true }
                        Button {
                            implicitHeight: 22; leftPadding: 8; rightPadding: 8
                            onClicked: inspector.openMixerRequested()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "Mixer"; color: Theme.accentHover; font.pixelSize: 9; font.weight: Font.DemiBold }
                        }
                    }
                    SliderRow { label: "Volume"; propKey: "volume"; fromVal: 0.0; toVal: 2.0; val: inspector.selectedClip.volume !== undefined ? inspector.selectedClip.volume : 1; suffix: "x"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "volume", v); } }
                    SliderRow { label: "Pan"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.pan || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "pan", v); } }
                    SliderRow { label: "Fade In"; fromVal: 0.0; toVal: 5.0; val: inspector.selectedClip.fadeInSec || 0; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "fadeInSec", v); } }
                    SliderRow { label: "Fade Out"; fromVal: 0.0; toVal: 5.0; val: inspector.selectedClip.fadeOutSec || 0; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "fadeOutSec", v); } }
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "3-BAND EQ"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold }
                    SliderRow { label: "Low (120 Hz)"; fromVal: -12.0; toVal: 12.0; val: inspector.selectedClip.eqLow || 0; suffix: " dB"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "eqLow", v); } }
                    SliderRow { label: "Mid (1 kHz)"; fromVal: -12.0; toVal: 12.0; val: inspector.selectedClip.eqMid || 0; suffix: " dB"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "eqMid", v); } }
                    SliderRow { label: "High (8 kHz)"; fromVal: -12.0; toVal: 12.0; val: inspector.selectedClip.eqHigh || 0; suffix: " dB"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "eqHigh", v); } }
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "DYNAMICS & CLEANUP"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold }
                    SliderRow { label: "Compressor"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.compAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "compAmount", v); } }
                    SliderRow { label: "Noise Gate"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.gateAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "gateAmount", v); } }
                    SliderRow { label: "Denoise"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.denoiseAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "denoiseAmount", v); } }
                    SliderRow { label: "Reverb / Echo"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.reverbAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "reverbAmount", v); } }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 10
                        CheckBox {
                            id: limChk; text: "Limiter"; checked: inspector.selectedClip.limiterEnabled === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "limiterEnabled", checked)
                            indicator: Rectangle { implicitWidth: 14; implicitHeight: 14; radius: 3; y: (parent.height - height) / 2; color: limChk.checked ? Theme.accent : Theme.bgInput; border.color: limChk.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1 }
                            contentItem: Label { leftPadding: 20; text: limChk.text; color: Theme.textSecondary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                        }
                        CheckBox {
                            id: normChk; text: "Normalize"; checked: inspector.selectedClip.normalizeEnabled === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "normalizeEnabled", checked)
                            indicator: Rectangle { implicitWidth: 14; implicitHeight: 14; radius: 3; y: (parent.height - height) / 2; color: normChk.checked ? Theme.accent : Theme.bgInput; border.color: normChk.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1 }
                            contentItem: Label { leftPadding: 20; text: normChk.text; color: Theme.textSecondary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                    // Compact live stereo peak bar
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Label { text: "OUT"; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 2
                            Rectangle {
                                Layout.fillWidth: true; height: 4; radius: 2; color: Theme.bgInput
                                Rectangle { width: parent.width * audioEngine.meterLeft; height: 4; radius: 2; color: audioEngine.meterLeft > 0.9 ? Theme.danger : Theme.success }
                            }
                            Rectangle {
                                Layout.fillWidth: true; height: 4; radius: 2; color: Theme.bgInput
                                Rectangle { width: parent.width * audioEngine.meterRight; height: 4; radius: 2; color: audioEngine.meterRight > 0.9 ? Theme.danger : Theme.success }
                            }
                        }
                        Label { text: audioEngine.meterPeakDb.toFixed(0) + " dB"; color: Theme.textSecondary; font.pixelSize: 9; font.family: Theme.fontMono }
                    }
                }

                // KEYS TAB (LIVE KEYFRAME & INTERPOLATION CURVE ENGINE)
                ColumnLayout {
                    visible: inspector.activeTab === "Keys"
                    Layout.fillWidth: true; spacing: 9

                    Label { text: "KEYFRAMES & CURVES"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold }

                    // Easing Curve Preview Canvas
                    Rectangle {
                        Layout.fillWidth: true; height: 84; radius: Theme.radiusMd
                        color: Theme.bgInput; border.color: Theme.border; border.width: 1
                        Canvas {
                            id: curveCanvas
                            anchors.fill: parent; anchors.margins: 10
                            readonly property string easingDep: inspector.newKeyEasing
                            onEasingDepChanged: requestPaint()
                            Component.onCompleted: requestPaint()
                            onPaint: {
                                var ctx = getContext("2d");
                                ctx.reset();
                                var w = width, h = height;
                                ctx.strokeStyle = "#242E42"; ctx.lineWidth = 1;
                                ctx.strokeRect(0, 0, w, h);
                                ctx.beginPath(); ctx.moveTo(0, h / 2); ctx.lineTo(w, h / 2); ctx.moveTo(w / 2, 0); ctx.lineTo(w / 2, h); ctx.stroke();

                                ctx.strokeStyle = "#22B8E6"; ctx.lineWidth = 2;
                                ctx.beginPath();
                                var steps = 40;
                                for (var i = 0; i <= steps; ++i) {
                                    var t = i / steps;
                                    var y = t;
                                    var em = inspector.newKeyEasing;
                                    if (em === "hold") y = (t >= 1.0) ? 1.0 : 0.0;
                                    else if (em === "ease_in") y = t * t;
                                    else if (em === "ease_out") y = 1.0 - (1.0 - t) * (1.0 - t);
                                    else if (em === "ease_in_out" || em === "bezier") y = t < 0.5 ? 2 * t * t : 1 - Math.pow(-2 * t + 2, 2) / 2;
                                    var px = t * w;
                                    var py = h - y * h;
                                    if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
                                }
                                ctx.stroke();
                                ctx.fillStyle = "#38BDF8";
                                ctx.beginPath(); ctx.arc(0, h, 3, 0, Math.PI * 2); ctx.arc(w, 0, 3, 0, Math.PI * 2); ctx.fill();
                            }
                        }
                        Label {
                            anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 6
                            text: inspector.newKeyEasing.replace(/_/g, " ").toUpperCase()
                            color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold
                        }
                    }

                    // Add keyframe controls
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        ComboBox {
                            Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                            model: ["opacity", "scale", "rotation", "posX", "posY", "volume", "exposure", "contrast", "saturation"]
                            onCurrentTextChanged: inspector.newKeyProp = currentText
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                            indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                        }
                        ComboBox {
                            implicitWidth: 96; implicitHeight: 26; font.pixelSize: 10
                            model: ["linear", "ease_in", "ease_out", "ease_in_out", "hold", "bezier"]
                            currentIndex: 3
                            onCurrentTextChanged: inspector.newKeyEasing = currentText
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                            indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Button {
                            Layout.fillWidth: true; implicitHeight: 26
                            onClicked: {
                                var rel = Math.max(0, timelineModel.playheadTicks - (inspector.selectedClip.startTicks || 0));
                                var curVal = inspector.selectedClip[inspector.newKeyProp];
                                if (curVal === undefined) curVal = 1.0;
                                timelineModel.addOrUpdateKeyframe(inspector.selectedClip.id, inspector.newKeyProp, rel, Number(curVal), inspector.newKeyEasing);
                            }
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "+ Add Key at Playhead"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.Medium; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Button {
                            Layout.fillWidth: true; implicitHeight: 24
                            onClicked: timelineModel.copySelectedClipKeyframes(inspector.keyPropFilter)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Copy Keys"; color: Theme.textSecondary; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            enabled: timelineModel.hasCopiedKeyframes
                            Layout.fillWidth: true; implicitHeight: 24
                            onClicked: timelineModel.pasteKeyframesToSelectedClip("")
                            background: Rectangle { radius: Theme.radiusSm; color: enabled ? Theme.bgRaised : "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Paste Keys"; color: enabled ? Theme.textPrimary : Theme.textMuted; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    // Keyframes list
                    Label {
                        visible: inspector.filteredKeyframes().length === 0
                        text: "No keyframes yet. Click ◆ next to any Video, Color, or Audio slider or use '+ Add Key at Playhead'."
                        color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }

                    Repeater {
                        model: inspector.filteredKeyframes()
                        Rectangle {
                            required property var modelData
                            Layout.fillWidth: true; implicitHeight: 32; radius: Theme.radiusSm
                            color: Theme.bgSurface; border.color: Theme.border; border.width: 1
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 7; anchors.rightMargin: 5; spacing: 5
                                Rectangle { width: 6; height: 6; rotation: 45; color: Theme.accentHover }
                                Label { text: modelData.property; color: Theme.textPrimary; font.pixelSize: 10; Layout.preferredWidth: 52; elide: Text.ElideRight }
                                Label {
                                    text: timelineModel.formatTicksShort(modelData.timeTicks)
                                    color: Theme.textMuted; font.pixelSize: 9; font.family: Theme.fontMono
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: timelineModel.playheadTicks = (inspector.selectedClip.startTicks || 0) + modelData.timeTicks
                                    }
                                }
                                Label { text: Number(modelData.value).toFixed(2); color: Theme.accentHover; font.pixelSize: 9; font.family: Theme.fontMono; Layout.fillWidth: true; horizontalAlignment: Text.AlignRight }
                                Label { text: modelData.easing; color: Theme.textMuted; font.pixelSize: 8 }
                                ToolButton {
                                    implicitWidth: 18; implicitHeight: 18; padding: 0
                                    onClicked: timelineModel.removeKeyframe(inspector.selectedClip.id, modelData.id)
                                    background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                    contentItem: OrIcon { name: "close"; color: Theme.textMuted; width: 9; height: 9; anchors.centerIn: parent }
                                }
                            }
                        }
                    }
                }

                // FX TAB (INTERACTIVE EFFECT STACK)
                ColumnLayout {
                    visible: inspector.activeTab === "FX"
                    Layout.fillWidth: true; spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "CLIP EFFECT STACK"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold; Layout.fillWidth: true }
                        Button {
                            implicitHeight: 22; leftPadding: 7; rightPadding: 7
                            onClicked: timelineModel.resetClipEffects(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Reset"; color: Theme.textSecondary; font.pixelSize: 9 }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 5
                        ComboBox {
                            Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                            model: effectRegistry.effects
                            textRole: "name"
                            valueRole: "id"
                            onActivated: inspector.selectedNewFxId = currentValue
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                            indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                        }
                        Button {
                            implicitHeight: 26; leftPadding: 10; rightPadding: 10
                            onClicked: {
                                var inst = effectRegistry.defaultEffectInstanceVariant(inspector.selectedNewFxId);
                                timelineModel.addEffectToClip(inspector.selectedClip.id, inst);
                            }
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "+ Add"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.DemiBold }
                        }
                    }

                    Label {
                        visible: !(inspector.selectedClip.effects && inspector.selectedClip.effects.length > 0)
                        text: "No effects applied. Add one above or from the Effects tab on the left rail."
                        color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }

                    Repeater {
                        model: inspector.selectedClip.effects || []
                        Rectangle {
                            id: fxCard
                            required property var modelData
                            required property int index
                            readonly property var spec: effectRegistry.effectSpecById(modelData.id)
                            Layout.fillWidth: true
                            implicitHeight: fxCol.implicitHeight + 12
                            radius: Theme.radiusSm
                            color: Theme.bgSurface
                            border.color: modelData.enabled !== false ? Theme.accent : Theme.border
                            border.width: 1
                            ColumnLayout {
                                id: fxCol
                                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 6
                                spacing: 5
                                RowLayout {
                                    Layout.fillWidth: true; spacing: 4
                                    CheckBox {
                                        checked: fxCard.modelData.enabled !== false
                                        onToggled: timelineModel.toggleEffectEnabled(inspector.selectedClip.id, fxCard.modelData.instanceId)
                                        implicitWidth: 16; implicitHeight: 16
                                        indicator: Rectangle {
                                            width: 13; height: 13; radius: 3; anchors.centerIn: parent
                                            color: parent.checked ? Theme.accent : Theme.bgInput
                                            border.color: parent.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1
                                        }
                                    }
                                    Label { text: fxCard.modelData.name || fxCard.modelData.id; color: Theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; Layout.fillWidth: true }
                                    ToolButton {
                                        implicitWidth: 18; implicitHeight: 18; padding: 0
                                        onClicked: timelineModel.moveEffectInStack(inspector.selectedClip.id, fxCard.modelData.instanceId, -1)
                                        contentItem: Label { text: "▲"; color: Theme.textMuted; font.pixelSize: 8; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                    ToolButton {
                                        implicitWidth: 18; implicitHeight: 18; padding: 0
                                        onClicked: timelineModel.moveEffectInStack(inspector.selectedClip.id, fxCard.modelData.instanceId, 1)
                                        contentItem: Label { text: "▼"; color: Theme.textMuted; font.pixelSize: 8; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                    ToolButton {
                                        implicitWidth: 18; implicitHeight: 18; padding: 0
                                        onClicked: timelineModel.removeEffectFromClip(inspector.selectedClip.id, fxCard.modelData.instanceId)
                                        contentItem: OrIcon { name: "close"; color: Theme.danger; width: 9; height: 9; anchors.centerIn: parent }
                                    }
                                }
                                Repeater {
                                    model: fxCard.spec.params || []
                                    SliderRow {
                                        required property var modelData
                                        label: modelData.label
                                        fromVal: modelData.minVal; toVal: modelData.maxVal
                                        val: (fxCard.modelData.params && fxCard.modelData.params[modelData.key] !== undefined)
                                             ? fxCard.modelData.params[modelData.key] : modelData.defaultVal
                                        suffix: modelData.unit || ""
                                        onAdjusted: function(v) {
                                            timelineModel.updateEffectParam(inspector.selectedClip.id, fxCard.modelData.instanceId, modelData.key, v);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
