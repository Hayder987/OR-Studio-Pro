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
    property string newPresetName: ""
    property string statusNote: ""

    readonly property var selectedClip: timelineModel.selectedClip
    readonly property bool hasClip: timelineModel.selectedClipId !== "" && selectedClip.id !== undefined
    readonly property var selectedTransition: timelineModel.selectedTransition
    readonly property bool hasTransition: timelineModel.selectedTransitionId !== "" && selectedTransition.id !== undefined
    readonly property bool isTextClip: hasClip && (selectedClip.kind === "text" || selectedClip.kind === "subtitle")
    readonly property bool isStickerClip: hasClip && ((selectedClip.stickerId || "") !== "")
    readonly property bool isVisualClip: hasClip && selectedClip.kind !== "audio"

    onActiveTabChanged: playbackController.scopesEnabled = (activeTab === "Color")

    Connections {
        target: timelineModel
        function onSelectionChanged() {
            if (timelineModel.selectedEffectInstanceId !== "" && inspector.hasClip && !inspector.hasTransition) {
                inspector.activeTab = "FX";
            }
        }
    }

    function decodeFileUrl(raw) {
        var s = raw.toString();
        if (s.indexOf("file:///") === 0) s = s.substring(8);
        else if (s.indexOf("file://") === 0) s = s.substring(7);
        try { s = decodeURIComponent(s); } catch (e) {}
        return s;
    }

    function findIndexByValue(list, field, val) {
        if (!list) return 0;
        for (var i = 0; i < list.length; ++i) {
            if (list[i][field] === val) return i;
        }
        return 0;
    }

    function applyUserTextPreset(preset) {
        if (!hasClip || !preset) return;
        var s = preset.style ? preset.style : preset;
        var keys = Object.keys(s);
        for (var i = 0; i < keys.length; ++i) {
            var k = keys[i];
            if (k === "id" || k === "name") continue;
            timelineModel.updateClipProperty(selectedClip.id, k, s[k]);
        }
        statusNote = "Applied preset: " + (preset.name || "Custom");
    }

    function currentTextStyleObject() {
        return {
            fontFamily: selectedClip.fontFamily || "Segoe UI",
            textFontSize: selectedClip.textFontSize || 48,
            textFontWeight: selectedClip.textFontWeight || 700,
            textAlign: selectedClip.textAlign || "center",
            textColor: selectedClip.textColor || "#FFFFFF",
            textStrokeColor: selectedClip.textStrokeColor || "#000000",
            textStrokeWidth: selectedClip.textStrokeWidth !== undefined ? selectedClip.textStrokeWidth : 2.0,
            textGradientEnabled: selectedClip.textGradientEnabled === true,
            textGradientStart: selectedClip.textGradientStart || "#FFFFFF",
            textGradientEnd: selectedClip.textGradientEnd || "#38BDF8",
            textShadowColor: selectedClip.textShadowColor || "#000000",
            textShadowBlur: selectedClip.textShadowBlur !== undefined ? selectedClip.textShadowBlur : 6.0,
            textBgColor: selectedClip.textBgColor || "#000000",
            textBgOpacity: selectedClip.textBgOpacity || 0.0,
            textLetterSpacing: selectedClip.textLetterSpacing || 0.0,
            textLineHeight: selectedClip.textLineHeight !== undefined ? selectedClip.textLineHeight : 1.15,
            textAnchor: selectedClip.textAnchor || "bottom",
            textAnimationIn: selectedClip.textAnimationIn || "none",
            textAnimationOut: selectedClip.textAnimationOut || "none",
            textAnimDurationSec: selectedClip.textAnimDurationSec !== undefined ? selectedClip.textAnimDurationSec : 0.6,
            textAnimEasing: selectedClip.textAnimEasing || "ease_out",
            textVertical: selectedClip.textVertical === true
        };
    }

    FileDialog {
        id: loadLutDlg
        title: "Load 3D LUT (.cube)"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Cube 3D LUT (*.cube)", "All Files (*)"]
        onAccepted: {
            var p = inspector.decodeFileUrl(selectedFile);
            if (p !== "" && colorEngine.validateCubeFile(p) && inspector.hasClip) {
                timelineModel.updateClipProperty(inspector.selectedClip.id, "lutPath", p);
            } else if (p !== "") {
                inspector.statusNote = "Invalid .cube LUT file.";
            }
        }
    }

    component ColorWheelPad: ColumnLayout {
        property string wheelLabel: "LIFT"
        property real valR: 0
        property real valG: 0
        property real valB: 0
        signal wheelChanged(real r, real g, real b)
        spacing: 3
        Layout.fillWidth: true
        Label { text: wheelLabel; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold; Layout.alignment: Qt.AlignHCenter }
        Item {
            Layout.alignment: Qt.AlignHCenter
            width: 72; height: 72
            Canvas {
                id: wCanvas
                anchors.fill: parent
                readonly property real depR: valR
                readonly property real depG: valG
                readonly property real depB: valB
                onDepRChanged: requestPaint()
                onDepGChanged: requestPaint()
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
                    ctx.fillStyle = "#EF4444"; ctx.fillRect(cx + rad - 8, cy - 2, 4, 4);
                    ctx.fillStyle = "#22C55E"; ctx.fillRect(cx - 2, cy - rad + 4, 4, 4);
                    ctx.fillStyle = "#38BDF8"; ctx.fillRect(cx - rad + 4, cy - 2, 4, 4);
                    ctx.strokeStyle = "#243045"; ctx.beginPath();
                    ctx.moveTo(cx - rad + 6, cy); ctx.lineTo(cx + rad - 6, cy);
                    ctx.moveTo(cx, cy - rad + 6); ctx.lineTo(cx, cy + rad - 6); ctx.stroke();
                    var px = cx + (valR - valB) * rad * 0.45;
                    var py = cy - valG * rad * 0.45;
                    ctx.fillStyle = "#38BDF8"; ctx.beginPath(); ctx.arc(px, py, 5, 0, Math.PI * 2); ctx.fill();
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

    component DarkCombo: ComboBox {
        implicitHeight: 32
        font.pixelSize: Theme.fontSm
        background: Rectangle {
            radius: Theme.radiusSm
            color: Theme.bgInput
            border.color: parent.activeFocus ? Theme.accent : Theme.border
            border.width: 1
        }
        contentItem: Label {
            leftPadding: 9; rightPadding: 22
            text: parent.displayText
            color: Theme.textPrimary
            font.pixelSize: Theme.fontSm
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: OrIcon {
            name: "chevronDown"
            color: Theme.textSecondary
            width: 11; height: 11
            x: parent.width - 18
            y: (parent.height - 11) / 2
        }
    }

    component DarkCheck: CheckBox {
        id: dchk
        property color checkColor: Theme.accent
        indicator: Rectangle {
            implicitWidth: 16; implicitHeight: 16; radius: 3
            y: (parent.height - height) / 2
            color: dchk.checked ? dchk.checkColor : Theme.bgInput
            border.color: dchk.checked ? dchk.checkColor : Theme.borderStrong
            border.width: 1
            Rectangle { visible: dchk.checked; width: 7; height: 7; radius: 1.5; anchors.centerIn: parent; color: "#071117" }
        }
        contentItem: Label {
            leftPadding: 22
            text: dchk.text
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSm
            verticalAlignment: Text.AlignVCenter
        }
    }

    component ColorRow: ColumnLayout {
        property string rowLabel: ""
        property string currentColor: "#FFFFFF"
        property var swatches: ["#FFFFFF", "#38BDF8", "#FBBF24", "#EF4444", "#22C55E", "#A855F7", "#000000"]
        signal colorPicked(string hex)
        Layout.fillWidth: true
        spacing: 4
        Label { text: rowLabel; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; Layout.fillWidth: true; elide: Text.ElideRight }
        Flow {
            Layout.fillWidth: true
            spacing: 5
            Repeater {
                model: swatches
                Rectangle {
                    required property string modelData
                    width: 20; height: 20; radius: 10; color: modelData
                    border.color: (currentColor || "").toUpperCase() === modelData.toUpperCase() ? Theme.selectionBorder : Theme.borderStrong
                    border.width: (currentColor || "").toUpperCase() === modelData.toUpperCase() ? 2.5 : 1
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: colorPicked(modelData) }
                }
            }
        }
    }

    signal closeRequested()
    signal openMixerRequested()

    Rectangle {
        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
        width: 1; color: Theme.border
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
            Layout.fillWidth: true; spacing: 6
            Label { text: label; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: unit; color: Theme.textMuted; font.pixelSize: Theme.fontXs; visible: unit !== "" }
        }
        TextField {
            Layout.fillWidth: true
            implicitHeight: 34
            text: parent.value
            color: Theme.textPrimary
            font.pixelSize: Theme.fontSm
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
        property int decimals: 2
        signal adjusted(real nextVal)
        spacing: 2
        Layout.fillWidth: true
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            Label { text: label; color: Theme.textSecondary; font.pixelSize: Theme.fontSm; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: Number(val).toFixed(decimals) + suffix; color: Theme.accentHover; font.pixelSize: Theme.fontXs; font.family: Theme.fontMono }
            ToolButton {
                visible: propKey !== ""
                implicitWidth: 22; implicitHeight: 22; padding: 0
                ToolTip.visible: hovered; ToolTip.text: "Add/update keyframe at playhead"
                onClicked: {
                    var rel = Math.max(0, timelineModel.playheadTicks - (inspector.selectedClip.startTicks || 0));
                    timelineModel.addOrUpdateKeyframe(inspector.selectedClip.id, propKey, rel, val, inspector.newKeyEasing);
                }
                background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: Rectangle {
                    width: 8; height: 8; rotation: 45; anchors.centerIn: parent
                    color: (propKey !== "" && inspector.hasKeyframeForProp(propKey)) ? Theme.accentHover : "transparent"
                    border.color: (propKey !== "" && inspector.hasKeyframeForProp(propKey)) ? Theme.accentHover : Theme.textMuted
                    border.width: 1.3
                }
            }
        }
        Slider {
            Layout.fillWidth: true
            implicitHeight: 20
            from: fromVal; to: toVal; value: val
            onMoved: adjusted(value)
            background: Rectangle {
                x: parent.leftPadding; y: parent.topPadding + parent.availableHeight / 2 - 2
                width: parent.availableWidth; height: 4; radius: 2; color: Theme.bgInput
                Rectangle { width: parent.parent.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
            }
            handle: Rectangle {
                x: parent.leftPadding + parent.visualPosition * (parent.availableWidth - 14)
                y: parent.topPadding + parent.availableHeight / 2 - 7
                width: 14; height: 14; radius: 7; color: Theme.accentHover; border.color: Theme.bgPanel; border.width: 1.5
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
            OrIcon { name: inspector.hasTransition ? "transitions" : "effects"; color: Theme.textSecondary; width: 16; height: 16 }
            ColumnLayout {
                spacing: 0
                Label {
                    text: inspector.hasTransition ? "Transition Inspector" : "Inspector"
                    color: Theme.textPrimary; font.pixelSize: Theme.fontLg; font.weight: Font.DemiBold
                }
                Label {
                    text: inspector.hasTransition
                          ? (inspector.selectedTransition.label || inspector.selectedTransition.type)
                          : (timelineModel.selectedClipIds.length > 1
                             ? (timelineModel.selectedClipIds.length + " clips selected")
                             : (inspector.hasClip ? "Clip properties" : "No object selected"))
                    color: Theme.textMuted; font.pixelSize: Theme.fontXs
                }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: inspector.closeRequested()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
        }

        // Status note bar
        Rectangle {
            visible: inspector.statusNote !== ""
            Layout.fillWidth: true; implicitHeight: 28; radius: Theme.radiusSm
            color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 4
                Label { text: inspector.statusNote; color: Theme.accentHover; font.pixelSize: Theme.fontXs; elide: Text.ElideRight; Layout.fillWidth: true }
                ToolButton {
                    implicitWidth: 20; implicitHeight: 20; padding: 0
                    onClicked: inspector.statusNote = ""
                    contentItem: OrIcon { name: "close"; color: Theme.accentHover; width: 9; height: 9; anchors.centerIn: parent }
                }
            }
        }

        // TRANSITION INSPECTOR (when a timeline transition block is selected)
        ScrollView {
            id: transScroll
            visible: inspector.hasTransition
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: Math.max(0, transScroll.availableWidth - 10)
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true; implicitHeight: 58; radius: Theme.radiusMd
                    color: Theme.bgSurface; border.color: Theme.selectionBorder; border.width: 2
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 10
                        Rectangle {
                            width: 36; height: 36; radius: 7; color: Theme.accentSubtle
                            OrIcon { name: "transitions"; color: Theme.accentHover; width: 18; height: 18; anchors.centerIn: parent }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 1
                            Label { text: inspector.selectedTransition.label || inspector.selectedTransition.type || "Transition"; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                            Label { text: ((inspector.selectedTransition.durationTicks || 0) / 60000.0).toFixed(2) + "s · " + (inspector.selectedTransition.enabled === false ? "Disabled" : "Enabled"); color: Theme.textMuted; font.pixelSize: Theme.fontXs }
                        }
                    }
                }

                DarkCheck {
                    text: "Transition Enabled"
                    checked: inspector.selectedTransition.enabled !== false
                    onToggled: timelineModel.toggleTransitionEnabled(inspector.selectedTransition.id)
                }

                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "TRANSITION TYPE (REPLACE)"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                    DarkCombo {
                        Layout.fillWidth: true
                        model: effectRegistry.transitions
                        textRole: "name"; valueRole: "id"
                        currentIndex: inspector.findIndexByValue(effectRegistry.transitions, "id", inspector.selectedTransition.type)
                        onActivated: {
                            var spec = effectRegistry.transitionSpecById(currentValue);
                            timelineModel.replaceTransition(inspector.selectedTransition.id, currentValue, spec.name || currentValue);
                        }
                    }
                }

                SliderRow {
                    label: "Duration"
                    fromVal: 0.1; toVal: 6.0; suffix: "s"
                    val: (inspector.selectedTransition.durationTicks || 60000) / 60000.0
                    onAdjusted: function(v) {
                        timelineModel.resizeTransition(inspector.selectedTransition.id,
                                                       inspector.selectedTransition.startTicks || 0,
                                                       Math.round(v * 60000));
                    }
                }

                PropField {
                    label: "START POSITION"; unit: "sec"
                    value: ((inspector.selectedTransition.startTicks || 0) / 60000.0).toFixed(2)
                    onSubmitted: function(v) {
                        var n = parseFloat(v);
                        if (!isNaN(n) && n >= 0) timelineModel.moveTransition(inspector.selectedTransition.id, Math.round(n * 60000));
                    }
                }

                SliderRow {
                    label: "Softness / Feather"
                    fromVal: 0.0; toVal: 1.0
                    val: inspector.selectedTransition.softness !== undefined ? inspector.selectedTransition.softness : 0.15
                    onAdjusted: function(v) { timelineModel.updateTransitionProperty(inspector.selectedTransition.id, "softness", v); }
                }

                ColorRow {
                    rowLabel: "Dip / Fade Color"
                    currentColor: inspector.selectedTransition.color || "#000000"
                    swatches: ["#000000", "#FFFFFF", "#0F172A", "#2563EB", "#EF4444", "#F59E0B"]
                    onColorPicked: function(hex) { timelineModel.updateTransitionProperty(inspector.selectedTransition.id, "color", hex); }
                }

                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    Button {
                        Layout.fillWidth: true; implicitHeight: 34
                        onClicked: {
                            timelineModel.removeTransition(inspector.selectedTransition.id);
                        }
                        background: Rectangle { radius: Theme.radiusSm; color: "#3B1820"; border.color: Theme.danger; border.width: 1 }
                        contentItem: Label { text: "Remove Transition"; color: Theme.danger; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }
        }

        // Selected clip summary card
        Rectangle {
            visible: inspector.hasClip && !inspector.hasTransition
            Layout.fillWidth: true
            implicitHeight: 60
            radius: Theme.radiusMd
            color: Theme.bgSurface
            border.color: Theme.border
            border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.margins: 9; spacing: 10
                Rectangle {
                    width: 38; height: 38; radius: 7
                    color: inspector.selectedClip.kind === "audio" ? Theme.clipAudioHeader
                           : (inspector.isTextClip ? Theme.clipTextBg : Theme.clipVideoHeader)
                    OrIcon {
                        name: inspector.selectedClip.kind === "audio" ? "audio"
                              : (inspector.isStickerClip ? "stickers"
                              : (inspector.isTextClip ? "text" : "video"))
                        color: Theme.textPrimary; width: 18; height: 18; anchors.centerIn: parent
                    }
                }
                ColumnLayout {
                    spacing: 1; Layout.fillWidth: true
                    Label { text: inspector.selectedClip.name || ""; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; font.weight: Font.DemiBold; elide: Text.ElideMiddle; Layout.fillWidth: true }
                    Label { text: (inspector.selectedClip.kind || "clip").toUpperCase() + " · " + timelineModel.selectedClipTrackName; color: Theme.textMuted; font.pixelSize: Theme.fontXs; elide: Text.ElideRight; Layout.fillWidth: true }
                }
                Rectangle {
                    radius: 10; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1
                    implicitWidth: typeBadge.implicitWidth + 14; implicitHeight: 22
                    Label {
                        id: typeBadge; anchors.centerIn: parent
                        text: inspector.selectedClip.isCompound ? "COMPOUND"
                              : (inspector.isStickerClip ? "STICKER" : (inspector.selectedClip.kind || "CLIP").toUpperCase())
                        color: Theme.accentHover; font.pixelSize: Theme.fontXs; font.weight: Font.Bold
                    }
                }
            }
        }

        // Underline tab bar: Basics | Video | Color | Audio | Keys | FX
        RowLayout {
            visible: inspector.hasClip && !inspector.hasTransition
            Layout.fillWidth: true
            spacing: 2
            Repeater {
                model: ["Basics", "Video", "Color", "Audio", "Keys", "FX"]
                Item {
                    required property string modelData
                    readonly property bool active: inspector.activeTab === modelData
                    Layout.fillWidth: true
                    implicitHeight: 34
                    Label {
                        anchors.centerIn: parent
                        text: modelData
                        font.pixelSize: Theme.fontSm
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
            visible: !inspector.hasClip && !inspector.hasTransition
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 10
            Item { Layout.fillHeight: true }
            OrIcon { name: "cursor"; color: Theme.textMuted; width: 32; height: 32; Layout.alignment: Qt.AlignHCenter }
            Label {
                text: "Select a clip, transition, or effect badge on the timeline to inspect and edit its properties."
                color: Theme.textMuted; font.pixelSize: Theme.fontMd; horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
            Item { Layout.fillHeight: true }
        }

        // Clip Tab content
        ScrollView {
            id: clipScroll
            visible: inspector.hasClip && !inspector.hasTransition
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: Math.max(0, clipScroll.availableWidth - 10)
                spacing: 12

                // ===== BASICS TAB =====
                ColumnLayout {
                    visible: inspector.activeTab === "Basics"
                    Layout.fillWidth: true; spacing: 10
                    Label { text: "BASICS"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }

                    PropField {
                        label: "NAME"
                        value: inspector.selectedClip.name || ""
                        onSubmitted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "name", v); }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        PropField {
                            label: "DURATION"; unit: "sec"
                            value: ((inspector.selectedClip.durationTicks || 0) / 60000.0).toFixed(2)
                            onSubmitted: function(v) { var n = parseFloat(v); if (!isNaN(n) && n > 0.05) timelineModel.updateClipProperty(inspector.selectedClip.id, "durationTicks", Math.round(n * 60000)); }
                        }
                        PropField {
                            label: "START"; unit: "sec"
                            value: ((inspector.selectedClip.startTicks || 0) / 60000.0).toFixed(2)
                            onSubmitted: function(v) { var n = parseFloat(v); if (!isNaN(n) && n >= 0) timelineModel.updateClipProperty(inspector.selectedClip.id, "startTicks", Math.round(n * 60000)); }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        PropField {
                            label: "SPEED"; unit: "x"
                            value: Number(inspector.selectedClip.speed || 1.0).toFixed(2)
                            onSubmitted: function(v) { var n = parseFloat(v); if (!isNaN(n) && n >= 0.1) timelineModel.updateClipProperty(inspector.selectedClip.id, "speed", n); }
                        }
                        PropField {
                            label: "FREEZE"; unit: "sec"
                            value: (inspector.selectedClip.freezeFrameSec !== undefined && inspector.selectedClip.freezeFrameSec >= 0)
                                   ? Number(inspector.selectedClip.freezeFrameSec).toFixed(2) : "off"
                            onSubmitted: function(v) {
                                if (v.toLowerCase() === "off") timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", -1.0);
                                else { var n = parseFloat(v); if (!isNaN(n) && n >= 0) timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", n); }
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Button {
                            Layout.fillWidth: true; implicitHeight: 30
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", Math.max(0, (timelineModel.playheadTicks - inspector.selectedClip.startTicks) / 60000.0))
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                            contentItem: Label { text: "Hold Frame"; color: Theme.textPrimary; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            Layout.fillWidth: true; implicitHeight: 30
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "freezeFrameSec", -1.0)
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Clear Freeze"; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 14
                        DarkCheck {
                            text: "Reverse"
                            checked: inspector.selectedClip.reversed === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "reversed", checked)
                        }
                        DarkCheck {
                            text: "Disabled"
                            checkColor: Theme.warning
                            checked: inspector.selectedClip.disabled === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "disabled", checked)
                        }
                    }

                    // Text content quick editor
                    ColumnLayout {
                        visible: inspector.isTextClip
                        Layout.fillWidth: true; spacing: 4
                        Label { text: "TEXT CONTENT"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        TextField {
                            Layout.fillWidth: true; implicitHeight: 38
                            text: inspector.selectedClip.textContent || ""
                            color: Theme.textPrimary; font.pixelSize: Theme.fontMd
                            onEditingFinished: timelineModel.updateClipProperty(inspector.selectedClip.id, "textContent", text)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: parent.activeFocus ? Theme.accent : Theme.border; border.width: 1 }
                        }
                    }

                    // Sticker animation quick control
                    ColumnLayout {
                        visible: inspector.isStickerClip
                        Layout.fillWidth: true; spacing: 4
                        Label { text: "STICKER ANIMATION"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        DarkCombo {
                            Layout.fillWidth: true
                            model: ["none", "bounce", "pulse", "spin", "float", "wiggle", "pop"]
                            currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.stickerAnim || "none"))
                            onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "stickerAnim", currentText)
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "ORGANIZATION"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Button {
                            Layout.fillWidth: true; implicitHeight: 32
                            onClicked: timelineModel.duplicateSelectedClips()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Duplicate"; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            visible: (inspector.selectedClip.linkedClipId || "") !== ""
                            Layout.fillWidth: true; implicitHeight: 32
                            onClicked: timelineModel.unlinkClip(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Unlink A/V"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            visible: inspector.selectedClip.isCompound === true
                            Layout.fillWidth: true; implicitHeight: 32
                            onClicked: timelineModel.expandCompoundClip(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "Expand"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            visible: timelineModel.selectedClipIds.length >= 2
                            Layout.fillWidth: true; implicitHeight: 32
                            onClicked: timelineModel.groupSelectedClips()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "Group"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                }

                // ===== VIDEO / OVERLAY / TEXT / MASK TAB =====
                ColumnLayout {
                    visible: inspector.activeTab === "Video"
                    Layout.fillWidth: true; spacing: 10
                    Label { text: "TRANSFORM & COMPOSITE"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                    SliderRow { label: "Opacity"; propKey: "opacity"; fromVal: 0; toVal: 1; val: inspector.selectedClip.opacity !== undefined ? inspector.selectedClip.opacity : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "opacity", v); } }
                    SliderRow { label: "Scale"; propKey: "scale"; fromVal: 0.1; toVal: 3.0; val: inspector.selectedClip.scale !== undefined ? inspector.selectedClip.scale : 1; suffix: "x"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "scale", v); } }
                    SliderRow { label: "Rotation"; propKey: "rotation"; fromVal: -180; toVal: 180; val: inspector.selectedClip.rotation || 0; suffix: "°"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "rotation", v); } }
                    SliderRow { label: "Position X"; propKey: "posX"; fromVal: -1920; toVal: 1920; val: inspector.selectedClip.posX || 0; suffix: "px"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "posX", v); } }
                    SliderRow { label: "Position Y"; propKey: "posY"; fromVal: -1080; toVal: 1080; val: inspector.selectedClip.posY || 0; suffix: "px"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "posY", v); } }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Label { text: "Blend Mode"; color: Theme.textSecondary; font.pixelSize: Theme.fontSm; Layout.fillWidth: true }
                        DarkCombo {
                            implicitWidth: 132
                            model: ["normal", "multiply", "screen", "overlay", "darken", "lighten"]
                            currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.blendMode || "normal"))
                            onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "blendMode", currentText)
                        }
                    }

                    // Fit, Crop, Border & Shadow for visual clips
                    ColumnLayout {
                        visible: inspector.isVisualClip && !inspector.isTextClip
                        Layout.fillWidth: true; spacing: 8
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                        Label { text: "FRAME, CROP & BORDER"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Label { text: "Fit Mode"; color: Theme.textSecondary; font.pixelSize: Theme.fontSm; Layout.fillWidth: true }
                            DarkCombo {
                                implicitWidth: 120
                                model: ["fit", "fill", "stretch"]
                                currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.fitMode || "fit"))
                                onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "fitMode", currentText)
                            }
                        }
                        SliderRow { label: "Crop Left"; fromVal: 0; toVal: 0.45; val: inspector.selectedClip.cropLeft || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "cropLeft", v); } }
                        SliderRow { label: "Crop Right"; fromVal: 0; toVal: 0.45; val: inspector.selectedClip.cropRight || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "cropRight", v); } }
                        SliderRow { label: "Crop Top"; fromVal: 0; toVal: 0.45; val: inspector.selectedClip.cropTop || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "cropTop", v); } }
                        SliderRow { label: "Crop Bottom"; fromVal: 0; toVal: 0.45; val: inspector.selectedClip.cropBottom || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "cropBottom", v); } }
                        SliderRow { label: "Border Width"; fromVal: 0; toVal: 32; val: inspector.selectedClip.borderWidth || 0; suffix: "px"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "borderWidth", v); } }
                        ColorRow {
                            visible: (inspector.selectedClip.borderWidth || 0) > 0
                            rowLabel: "Border"
                            currentColor: inspector.selectedClip.borderColor || "#FFFFFF"
                            onColorPicked: function(hex) { timelineModel.updateClipProperty(inspector.selectedClip.id, "borderColor", hex); }
                        }
                        SliderRow { label: "Drop Shadow"; fromVal: 0; toVal: 40; val: inspector.selectedClip.shadowBlur || 0; suffix: "px"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "shadowBlur", v); } }
                    }

                    // 10 Shape Masks + Custom Polygon
                    ColumnLayout {
                        visible: inspector.isVisualClip && !inspector.isTextClip
                        Layout.fillWidth: true; spacing: 8
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                        Label { text: "SHAPE MASK"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        DarkCombo {
                            Layout.fillWidth: true
                            model: ["none", "rect", "rounded_rect", "circle", "ellipse", "triangle", "diamond", "hexagon", "star", "heart", "custom"]
                            currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.maskShape || "none"))
                            onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "maskShape", currentText)
                        }
                        ColumnLayout {
                            visible: (inspector.selectedClip.maskShape || "none") !== "none"
                            Layout.fillWidth: true; spacing: 6
                            SliderRow { label: "Mask Width"; propKey: "maskWidth"; fromVal: 0.1; toVal: 1.5; val: inspector.selectedClip.maskWidth !== undefined ? inspector.selectedClip.maskWidth : 0.72; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskWidth", v); } }
                            SliderRow { label: "Mask Height"; propKey: "maskHeight"; fromVal: 0.1; toVal: 1.5; val: inspector.selectedClip.maskHeight !== undefined ? inspector.selectedClip.maskHeight : 0.72; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskHeight", v); } }
                            SliderRow { label: "Mask X"; propKey: "maskX"; fromVal: -0.5; toVal: 0.5; val: inspector.selectedClip.maskX || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskX", v); } }
                            SliderRow { label: "Mask Y"; propKey: "maskY"; fromVal: -0.5; toVal: 0.5; val: inspector.selectedClip.maskY || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskY", v); } }
                            SliderRow { label: "Mask Rotation"; fromVal: -180; toVal: 180; val: inspector.selectedClip.maskRotation || 0; suffix: "°"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskRotation", v); } }
                            SliderRow { label: "Feather"; fromVal: 0; toVal: 0.4; val: inspector.selectedClip.maskFeather || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskFeather", v); } }
                            SliderRow { visible: inspector.selectedClip.maskShape === "rounded_rect"; label: "Corner Radius"; fromVal: 0; toVal: 0.5; val: inspector.selectedClip.maskCornerRadius !== undefined ? inspector.selectedClip.maskCornerRadius : 0.12; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskCornerRadius", v); } }
                            SliderRow { label: "Mask Opacity"; propKey: "maskOpacity"; fromVal: 0; toVal: 1; val: inspector.selectedClip.maskOpacity !== undefined ? inspector.selectedClip.maskOpacity : 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskOpacity", v); } }
                            DarkCheck {
                                text: "Invert Mask"
                                checked: inspector.selectedClip.maskInverted === true
                                onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "maskInverted", checked)
                            }
                            PropField {
                                visible: inspector.selectedClip.maskShape === "custom"
                                label: "CUSTOM POLYGON (x,y;x,y;...)"
                                value: inspector.selectedClip.maskCustomPoints || "0.5,0.05;0.95,0.5;0.5,0.95;0.05,0.5"
                                onSubmitted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "maskCustomPoints", v); }
                            }
                        }
                    }

                    // Rich Text / Title Template Style & Animation
                    ColumnLayout {
                        visible: inspector.isTextClip
                        Layout.fillWidth: true; spacing: 8
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                        Label { text: "TITLE STYLE & ANIMATION"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            DarkCombo {
                                Layout.fillWidth: true
                                model: ["Segoe UI", "Arial", "Impact", "Georgia", "Consolas", "Trebuchet MS", "Verdana"]
                                currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.fontFamily || "Segoe UI"))
                                onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "fontFamily", currentText)
                            }
                            DarkCombo {
                                implicitWidth: 96
                                model: ["400", "600", "700", "800", "900"]
                                currentIndex: Math.max(0, model.indexOf(String(inspector.selectedClip.textFontWeight || 700)))
                                onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "textFontWeight", parseInt(currentText))
                            }
                        }
                        SliderRow { label: "Font Size"; fromVal: 16; toVal: 160; val: inspector.selectedClip.textFontSize || 48; suffix: "px"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textFontSize", Math.round(v)); } }
                        SliderRow { label: "Letter Spacing"; fromVal: -4; toVal: 20; val: inspector.selectedClip.textLetterSpacing || 0; suffix: "px"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textLetterSpacing", v); } }
                        SliderRow { label: "Line Height"; fromVal: 0.8; toVal: 2.2; val: inspector.selectedClip.textLineHeight !== undefined ? inspector.selectedClip.textLineHeight : 1.15; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textLineHeight", v); } }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Label { text: "Align / Anchor"; color: Theme.textSecondary; font.pixelSize: Theme.fontSm; Layout.fillWidth: true }
                            DarkCombo {
                                implicitWidth: 92
                                model: ["left", "center", "right"]
                                currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.textAlign || "center"))
                                onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "textAlign", currentText)
                            }
                            DarkCombo {
                                implicitWidth: 92
                                model: ["top", "center", "bottom"]
                                currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.textAnchor || "bottom"))
                                onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "textAnchor", currentText)
                            }
                        }
                        ColorRow {
                            rowLabel: "Fill"
                            currentColor: inspector.selectedClip.textColor || "#FFFFFF"
                            onColorPicked: function(hex) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textColor", hex); }
                        }
                        DarkCheck {
                            text: "Gradient Text Fill"
                            checked: inspector.selectedClip.textGradientEnabled === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "textGradientEnabled", checked)
                        }
                        ColorRow {
                            visible: inspector.selectedClip.textGradientEnabled === true
                            rowLabel: "Grad A"
                            currentColor: inspector.selectedClip.textGradientStart || "#FFFFFF"
                            onColorPicked: function(hex) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textGradientStart", hex); }
                        }
                        ColorRow {
                            visible: inspector.selectedClip.textGradientEnabled === true
                            rowLabel: "Grad B"
                            currentColor: inspector.selectedClip.textGradientEnd || "#38BDF8"
                            onColorPicked: function(hex) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textGradientEnd", hex); }
                        }
                        SliderRow { label: "Outline Width"; fromVal: 0; toVal: 12; val: inspector.selectedClip.textStrokeWidth !== undefined ? inspector.selectedClip.textStrokeWidth : 2; suffix: "px"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textStrokeWidth", v); } }
                        ColorRow {
                            rowLabel: "Outline"
                            currentColor: inspector.selectedClip.textStrokeColor || "#000000"
                            onColorPicked: function(hex) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textStrokeColor", hex); }
                        }
                        SliderRow { label: "Shadow Blur"; fromVal: 0; toVal: 24; val: inspector.selectedClip.textShadowBlur !== undefined ? inspector.selectedClip.textShadowBlur : 6; suffix: "px"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textShadowBlur", v); } }
                        SliderRow { label: "Box Opacity"; fromVal: 0; toVal: 1; val: inspector.selectedClip.textBgOpacity || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textBgOpacity", v); } }
                        ColorRow {
                            visible: (inspector.selectedClip.textBgOpacity || 0) > 0
                            rowLabel: "Box Color"
                            currentColor: inspector.selectedClip.textBgColor || "#000000"
                            onColorPicked: function(hex) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textBgColor", hex); }
                        }
                        DarkCheck {
                            text: "Vertical Text Stack"
                            checked: inspector.selectedClip.textVertical === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "textVertical", checked)
                        }
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                        Label { text: "TEXT ANIMATION"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                Label { text: "In"; color: Theme.textMuted; font.pixelSize: Theme.fontXs }
                                DarkCombo {
                                    Layout.fillWidth: true
                                    model: ["none", "fade", "slide_up", "slide_left", "pop", "bounce", "typewriter", "reveal", "zoom"]
                                    currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.textAnimationIn || "none"))
                                    onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "textAnimationIn", currentText)
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                Label { text: "Out"; color: Theme.textMuted; font.pixelSize: Theme.fontXs }
                                DarkCombo {
                                    Layout.fillWidth: true
                                    model: ["none", "fade", "slide_up", "slide_left", "pop", "zoom"]
                                    currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.textAnimationOut || "none"))
                                    onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "textAnimationOut", currentText)
                                }
                            }
                        }
                        SliderRow { label: "Anim Duration"; fromVal: 0.1; toVal: 2.5; val: inspector.selectedClip.textAnimDurationSec !== undefined ? inspector.selectedClip.textAnimDurationSec : 0.6; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "textAnimDurationSec", v); } }
                        DarkCombo {
                            Layout.fillWidth: true
                            model: ["linear", "ease_in", "ease_out", "ease_in_out", "hold", "bezier"]
                            currentIndex: Math.max(0, model.indexOf(inspector.selectedClip.textAnimEasing || "ease_out"))
                            onActivated: timelineModel.updateClipProperty(inspector.selectedClip.id, "textAnimEasing", currentText)
                        }
                        // Reusable user text presets
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                        Label { text: "USER TEXT PRESETS"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            TextField {
                                Layout.fillWidth: true; implicitHeight: 32
                                placeholderText: "Preset name..."
                                placeholderTextColor: Theme.textMuted
                                text: inspector.newPresetName
                                onTextChanged: inspector.newPresetName = text
                                color: Theme.textPrimary; font.pixelSize: Theme.fontSm
                                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                            }
                            Button {
                                implicitHeight: 32; leftPadding: 10; rightPadding: 10
                                enabled: inspector.newPresetName.trim() !== ""
                                onClicked: {
                                    if (subtitleCodec.saveUserTextPreset(inspector.newPresetName.trim(), inspector.currentTextStyleObject())) {
                                        inspector.statusNote = "Saved preset: " + inspector.newPresetName.trim();
                                        inspector.newPresetName = "";
                                    }
                                }
                                background: Rectangle { radius: Theme.radiusSm; color: parent.enabled ? Theme.accentSubtle : Theme.bgSurface; border.color: Theme.accent; border.width: 1 }
                                contentItem: Label { text: "Save"; color: Theme.accentHover; font.pixelSize: Theme.fontXs; font.weight: Font.DemiBold }
                            }
                        }
                        Repeater {
                            model: subtitleCodec.userTextPresets
                            RowLayout {
                                required property var modelData
                                Layout.fillWidth: true; spacing: 4
                                Button {
                                    Layout.fillWidth: true; implicitHeight: 28
                                    onClicked: inspector.applyUserTextPreset(modelData)
                                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                                    contentItem: Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: Theme.fontXs; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter; leftPadding: 6 }
                                }
                                ToolButton {
                                    implicitWidth: 26; implicitHeight: 28; padding: 0
                                    onClicked: subtitleCodec.removeUserTextPreset(modelData.name)
                                    contentItem: OrIcon { name: "close"; color: Theme.danger; width: 10; height: 10; anchors.centerIn: parent }
                                }
                            }
                        }
                    }
                }

                // ===== COLOR TAB =====
                ColumnLayout {
                    visible: inspector.activeTab === "Color"
                    Layout.fillWidth: true; spacing: 9
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "COLOR GRADING"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold; Layout.fillWidth: true }
                        Button {
                            implicitHeight: 26; leftPadding: 9; rightPadding: 9
                            onClicked: timelineModel.resetClipColor(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Reset"; color: Theme.textSecondary; font.pixelSize: Theme.fontXs }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true; height: 110; radius: Theme.radiusMd
                        color: "#090D14"; border.color: Theme.border; border.width: 1
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 5; spacing: 3
                            RowLayout {
                                Layout.fillWidth: true; spacing: 2
                                Repeater {
                                    model: ["Histogram", "Waveform", "Parade", "Vector"]
                                    Button {
                                        required property string modelData
                                        readonly property bool act: inspector.activeScope === modelData
                                        Layout.fillWidth: true; implicitHeight: 22; padding: 0
                                        onClicked: inspector.activeScope = modelData
                                        background: Rectangle { radius: 3; color: parent.act ? Theme.accentSubtle : "transparent" }
                                        contentItem: Label { text: modelData; font.pixelSize: Theme.fontXs; color: parent.act ? Theme.accentHover : Theme.textMuted; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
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
                                            ctx.strokeStyle = col; ctx.lineWidth = 1.4; ctx.beginPath();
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

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "COLOR WHEELS (DOUBLE-CLICK TO RESET)"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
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

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "3D LUT (.CUBE)"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Button {
                            Layout.fillWidth: true; implicitHeight: 30
                            onClicked: loadLutDlg.open()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                            contentItem: Label { text: "Load .cube"; color: Theme.textPrimary; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            implicitHeight: 30; leftPadding: 10; rightPadding: 10
                            onClicked: timelineModel.updateClipProperty(inspector.selectedClip.id, "lutPath", "")
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Clear"; color: Theme.textMuted; font.pixelSize: Theme.fontXs }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true; columns: 2; columnSpacing: 5; rowSpacing: 5
                        Repeater {
                            model: colorEngine.presetLuts
                            Button {
                                required property var modelData
                                Layout.fillWidth: true; implicitHeight: 28
                                onClicked: {
                                    var lutP = colorEngine.exportPresetLut(modelData.id, "");
                                    if (lutP !== "") timelineModel.updateClipProperty(inspector.selectedClip.id, "lutPath", lutP);
                                }
                                background: Rectangle {
                                    radius: Theme.radiusSm
                                    color: (inspector.selectedClip.lutPath || "").indexOf(modelData.id) >= 0 ? Theme.accentSubtle : Theme.bgSurface
                                    border.color: (inspector.selectedClip.lutPath || "").indexOf(modelData.id) >= 0 ? Theme.accent : Theme.border
                                    border.width: 1
                                }
                                contentItem: Label { text: modelData.name; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                            }
                        }
                    }
                }

                // ===== AUDIO TAB (STUDIO EQ, FILTERS, VOICE, DUCKING, PITCH, LIMITER) =====
                ColumnLayout {
                    visible: inspector.activeTab === "Audio"
                    Layout.fillWidth: true; spacing: 8
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Label { text: "AUDIO STUDIO"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold; Layout.fillWidth: true }
                        Rectangle {
                            visible: audioEngine.clippingDetected
                            radius: 4; color: "#450A0A"; border.color: Theme.danger; border.width: 1
                            implicitWidth: clipWarn.implicitWidth + 10; implicitHeight: 22
                            Label { id: clipWarn; anchors.centerIn: parent; text: "CLIP"; color: Theme.danger; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        }
                        Button {
                            implicitHeight: 28; leftPadding: 10; rightPadding: 10
                            onClicked: inspector.openMixerRequested()
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "Mixer"; color: Theme.accentHover; font.pixelSize: Theme.fontXs; font.weight: Font.DemiBold }
                        }
                    }
                    SliderRow { label: "Volume"; propKey: "volume"; fromVal: 0.0; toVal: 2.0; val: inspector.selectedClip.volume !== undefined ? inspector.selectedClip.volume : 1; suffix: "x"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "volume", v); } }
                    SliderRow { label: "Pan"; fromVal: -1.0; toVal: 1.0; val: inspector.selectedClip.pan || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "pan", v); } }
                    SliderRow { label: "Fade In"; fromVal: 0.0; toVal: 5.0; val: inspector.selectedClip.fadeInSec || 0; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "fadeInSec", v); } }
                    SliderRow { label: "Fade Out"; fromVal: 0.0; toVal: 5.0; val: inspector.selectedClip.fadeOutSec || 0; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "fadeOutSec", v); } }
                    SliderRow { label: "Crossfade"; fromVal: 0.0; toVal: 3.0; val: inspector.selectedClip.crossfadeSec || 0; suffix: "s"; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "crossfadeSec", v); } }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "PARAMETRIC EQ & FILTERS"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                    SliderRow { label: "Low (120 Hz)"; fromVal: -12.0; toVal: 12.0; val: inspector.selectedClip.eqLow || 0; suffix: " dB"; decimals: 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "eqLow", v); } }
                    SliderRow { label: "Mid Gain"; fromVal: -12.0; toVal: 12.0; val: inspector.selectedClip.eqMid || 0; suffix: " dB"; decimals: 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "eqMid", v); } }
                    SliderRow { label: "Mid Freq"; fromVal: 200.0; toVal: 5000.0; val: inspector.selectedClip.eqMidFreq !== undefined ? inspector.selectedClip.eqMidFreq : 1000; suffix: " Hz"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "eqMidFreq", v); } }
                    SliderRow { label: "High (8 kHz)"; fromVal: -12.0; toVal: 12.0; val: inspector.selectedClip.eqHigh || 0; suffix: " dB"; decimals: 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "eqHigh", v); } }
                    SliderRow { label: "High-Pass"; fromVal: 0.0; toVal: 400.0; val: inspector.selectedClip.highPassHz || 0; suffix: " Hz"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "highPassHz", v); } }
                    SliderRow { label: "Low-Pass"; fromVal: 0.0; toVal: 20000.0; val: inspector.selectedClip.lowPassHz || 0; suffix: " Hz"; decimals: 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "lowPassHz", v); } }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Label { text: "VOICE, DYNAMICS & PITCH"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                    SliderRow { label: "Voice Enhance"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.voiceEnhance || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "voiceEnhance", v); } }
                    SliderRow { label: "Ducking"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.duckingAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "duckingAmount", v); } }
                    SliderRow { label: "Pitch Shift"; fromVal: -12.0; toVal: 12.0; val: inspector.selectedClip.pitchSemitones || 0; suffix: " st"; decimals: 1; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "pitchSemitones", v); } }
                    SliderRow { label: "Compressor"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.compAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "compAmount", v); } }
                    SliderRow { label: "Noise Gate"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.gateAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "gateAmount", v); } }
                    SliderRow { label: "Denoise"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.denoiseAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "denoiseAmount", v); } }
                    SliderRow { label: "Reverb / Echo"; fromVal: 0.0; toVal: 1.0; val: inspector.selectedClip.reverbAmount || 0; onAdjusted: function(v) { timelineModel.updateClipProperty(inspector.selectedClip.id, "reverbAmount", v); } }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 10
                        DarkCheck {
                            text: "Limiter"
                            checked: inspector.selectedClip.limiterEnabled !== false
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "limiterEnabled", checked)
                        }
                        DarkCheck {
                            text: "Normalize"
                            checked: inspector.selectedClip.normalizeEnabled === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "normalizeEnabled", checked)
                        }
                        DarkCheck {
                            text: "Mono"
                            checked: inspector.selectedClip.monoDownmix === true
                            onToggled: timelineModel.updateClipProperty(inspector.selectedClip.id, "monoDownmix", checked)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Label { text: "OUT"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 3
                            Rectangle {
                                Layout.fillWidth: true; height: 6; radius: 3; color: Theme.bgInput
                                Rectangle { width: parent.width * Math.min(1, audioEngine.meterLeft); height: 6; radius: 3; color: audioEngine.meterLeft > 0.9 ? Theme.danger : (audioEngine.meterLeft > 0.72 ? Theme.warning : Theme.success) }
                            }
                            Rectangle {
                                Layout.fillWidth: true; height: 6; radius: 3; color: Theme.bgInput
                                Rectangle { width: parent.width * Math.min(1, audioEngine.meterRight); height: 6; radius: 3; color: audioEngine.meterRight > 0.9 ? Theme.danger : (audioEngine.meterRight > 0.72 ? Theme.warning : Theme.success) }
                            }
                        }
                        Label {
                            text: audioEngine.meterPeakDb.toFixed(1) + " dB"
                            color: audioEngine.clippingDetected ? Theme.danger : Theme.textSecondary
                            font.pixelSize: Theme.fontXs; font.family: Theme.fontMono
                        }
                    }
                }

                // ===== KEYS TAB =====
                ColumnLayout {
                    visible: inspector.activeTab === "Keys"
                    Layout.fillWidth: true; spacing: 10
                    Label { text: "KEYFRAMES & CURVES"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }

                    Rectangle {
                        Layout.fillWidth: true; height: 88; radius: Theme.radiusMd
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
                                ctx.strokeStyle = "#22B8E6"; ctx.lineWidth = 2.2;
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
                                ctx.beginPath(); ctx.arc(0, h, 3.5, 0, Math.PI * 2); ctx.arc(w, 0, 3.5, 0, Math.PI * 2); ctx.fill();
                            }
                        }
                        Label {
                            anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 6
                            text: inspector.newKeyEasing.replace(/_/g, " ").toUpperCase()
                            color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        DarkCombo {
                            Layout.fillWidth: true
                            model: ["opacity", "scale", "rotation", "posX", "posY", "volume", "exposure", "contrast", "saturation", "maskWidth", "maskHeight", "maskX", "maskY", "maskOpacity"]
                            onCurrentTextChanged: inspector.newKeyProp = currentText
                        }
                        DarkCombo {
                            implicitWidth: 112
                            model: ["linear", "ease_in", "ease_out", "ease_in_out", "hold", "bezier"]
                            currentIndex: 3
                            onCurrentTextChanged: inspector.newKeyEasing = currentText
                        }
                    }

                    Button {
                        Layout.fillWidth: true; implicitHeight: 34
                        onClicked: {
                            var rel = Math.max(0, timelineModel.playheadTicks - (inspector.selectedClip.startTicks || 0));
                            var curVal = inspector.selectedClip[inspector.newKeyProp];
                            if (curVal === undefined) curVal = 1.0;
                            timelineModel.addOrUpdateKeyframe(inspector.selectedClip.id, inspector.newKeyProp, rel, Number(curVal), inspector.newKeyEasing);
                        }
                        background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                        contentItem: Label { text: "+ Add Key at Playhead"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Button {
                            Layout.fillWidth: true; implicitHeight: 30
                            onClicked: timelineModel.copySelectedClipKeyframes(inspector.keyPropFilter === "All" ? "" : inspector.keyPropFilter)
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Copy Keys"; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            enabled: timelineModel.hasCopiedKeyframes
                            Layout.fillWidth: true; implicitHeight: 30
                            onClicked: timelineModel.pasteKeyframesToSelectedClip("")
                            background: Rectangle { radius: Theme.radiusSm; color: enabled ? Theme.bgRaised : "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Paste Keys"; color: enabled ? Theme.textPrimary : Theme.textMuted; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    Label {
                        visible: inspector.filteredKeyframes().length === 0
                        text: "No keyframes yet. Click ◆ next to any slider or use '+ Add Key at Playhead'."
                        color: Theme.textMuted; font.pixelSize: Theme.fontSm; wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }

                    Repeater {
                        model: inspector.filteredKeyframes()
                        Rectangle {
                            required property var modelData
                            Layout.fillWidth: true; implicitHeight: 36; radius: Theme.radiusSm
                            color: Theme.bgSurface; border.color: Theme.border; border.width: 1
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 5; spacing: 5
                                Rectangle { width: 7; height: 7; rotation: 45; color: Theme.accentHover }
                                Label { text: modelData.property; color: Theme.textPrimary; font.pixelSize: Theme.fontXs; Layout.preferredWidth: 74; elide: Text.ElideRight }
                                Label {
                                    text: timelineModel.formatTicksShort(modelData.timeTicks)
                                    color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.family: Theme.fontMono
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: timelineModel.playheadTicks = (inspector.selectedClip.startTicks || 0) + modelData.timeTicks
                                    }
                                }
                                Label { text: Number(modelData.value).toFixed(2); color: Theme.accentHover; font.pixelSize: Theme.fontXs; font.family: Theme.fontMono; Layout.fillWidth: true; horizontalAlignment: Text.AlignRight }
                                ToolButton {
                                    implicitWidth: 22; implicitHeight: 22; padding: 0
                                    onClicked: timelineModel.removeKeyframe(inspector.selectedClip.id, modelData.id)
                                    background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                    contentItem: OrIcon { name: "close"; color: Theme.textMuted; width: 10; height: 10; anchors.centerIn: parent }
                                }
                            }
                        }
                    }
                }

                // ===== FX TAB (30 EFFECTS + SELECT + COPY/PASTE + KEYFRAME PARAMS) =====
                ColumnLayout {
                    visible: inspector.activeTab === "FX"
                    Layout.fillWidth: true; spacing: 9
                    RowLayout {
                        Layout.fillWidth: true; spacing: 5
                        Label { text: "EFFECT STACK"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold; Layout.fillWidth: true }
                        Button {
                            implicitHeight: 26; leftPadding: 8; rightPadding: 8
                            onClicked: timelineModel.resetClipEffects(inspector.selectedClip.id)
                            background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Reset"; color: Theme.textSecondary; font.pixelSize: Theme.fontXs }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 5
                        Button {
                            Layout.fillWidth: true; implicitHeight: 28
                            enabled: Boolean(inspector.selectedClip.effects && inspector.selectedClip.effects.length > 0)
                            onClicked: {
                                var n = timelineModel.copySelectedClipEffects();
                                inspector.statusNote = "Copied " + n + " effect(s).";
                            }
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                            contentItem: Label { text: "Copy FX"; color: parent.enabled ? Theme.textPrimary : Theme.textMuted; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            Layout.fillWidth: true; implicitHeight: 28
                            enabled: timelineModel.hasCopiedEffects
                            onClicked: {
                                var n = timelineModel.pasteEffectsToSelectedClip();
                                inspector.statusNote = "Pasted " + n + " effect(s).";
                            }
                            background: Rectangle { radius: Theme.radiusSm; color: parent.enabled ? Theme.accentSubtle : "transparent"; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "Paste FX"; color: parent.enabled ? Theme.accentHover : Theme.textMuted; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        DarkCombo {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            model: effectRegistry.effects
                            textRole: "name"; valueRole: "id"
                            onActivated: inspector.selectedNewFxId = currentValue
                        }
                        Button {
                            implicitHeight: 32; leftPadding: 11; rightPadding: 11
                            onClicked: {
                                var inst = effectRegistry.defaultEffectInstanceVariant(inspector.selectedNewFxId);
                                timelineModel.addEffectToClip(inspector.selectedClip.id, inst);
                            }
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                            contentItem: Label { text: "+ Add"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold }
                        }
                    }

                    Label {
                        visible: !(inspector.selectedClip.effects && inspector.selectedClip.effects.length > 0)
                        text: "No effects applied. Add one above or drag/click + from the Effects browser."
                        color: Theme.textMuted; font.pixelSize: Theme.fontSm; wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }

                    Repeater {
                        model: inspector.selectedClip.effects || []
                        Rectangle {
                            id: fxCard
                            required property var modelData
                            required property int index
                            readonly property var spec: effectRegistry.effectSpecById(modelData.id)
                            readonly property bool isFxSelected: timelineModel.selectedEffectInstanceId === modelData.instanceId
                            Layout.fillWidth: true
                            implicitHeight: fxCol.implicitHeight + 14
                            radius: Theme.radiusSm
                            color: isFxSelected ? Theme.bgRaised : Theme.bgSurface
                            border.color: isFxSelected ? Theme.selectionBorder : (modelData.enabled !== false ? Theme.accent : Theme.border)
                            border.width: isFxSelected ? 2 : 1
                            MouseArea {
                                anchors.fill: parent
                                z: 0
                                onClicked: timelineModel.selectEffectOnClip(inspector.selectedClip.id, fxCard.modelData.instanceId)
                            }
                            ColumnLayout {
                                id: fxCol
                                z: 1
                                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 7
                                spacing: 5
                                RowLayout {
                                    Layout.fillWidth: true; spacing: 5
                                    CheckBox {
                                        checked: fxCard.modelData.enabled !== false
                                        onToggled: timelineModel.toggleEffectEnabled(inspector.selectedClip.id, fxCard.modelData.instanceId)
                                        implicitWidth: 18; implicitHeight: 18
                                        indicator: Rectangle {
                                            width: 15; height: 15; radius: 3; anchors.centerIn: parent
                                            color: parent.checked ? Theme.accent : Theme.bgInput
                                            border.color: parent.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1
                                        }
                                    }
                                    Label {
                                        text: fxCard.modelData.name || fxCard.modelData.id
                                        color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold
                                        Layout.fillWidth: true; elide: Text.ElideRight
                                        MouseArea { anchors.fill: parent; onClicked: timelineModel.selectEffectOnClip(inspector.selectedClip.id, fxCard.modelData.instanceId) }
                                    }
                                    ToolButton {
                                        implicitWidth: 22; implicitHeight: 22; padding: 0
                                        onClicked: timelineModel.moveEffectInStack(inspector.selectedClip.id, fxCard.modelData.instanceId, -1)
                                        contentItem: Label { text: "▲"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                    ToolButton {
                                        implicitWidth: 22; implicitHeight: 22; padding: 0
                                        onClicked: timelineModel.moveEffectInStack(inspector.selectedClip.id, fxCard.modelData.instanceId, 1)
                                        contentItem: Label { text: "▼"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                    ToolButton {
                                        implicitWidth: 22; implicitHeight: 22; padding: 0
                                        onClicked: timelineModel.removeEffectFromClip(inspector.selectedClip.id, fxCard.modelData.instanceId)
                                        contentItem: OrIcon { name: "close"; color: Theme.danger; width: 10; height: 10; anchors.centerIn: parent }
                                    }
                                }
                                Repeater {
                                    model: fxCard.spec.params || []
                                    SliderRow {
                                        required property var modelData
                                        label: modelData.label
                                        propKey: "fx:" + fxCard.modelData.instanceId + ":" + modelData.key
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
