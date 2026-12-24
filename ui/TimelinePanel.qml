import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// MANDATORY REFERENCE: ref-ui-sample/lower-ui-timeline-design.png
// Preserves full-width toolbar, ruler + ticks, full-height white playhead + rounded cap,
// pinned track headers (TI/Video/Audio + Cover slot on main track), terracotta text clips,
// teal video/image clips with header + filmstrip strip, frosted hatched transition blocks,
// deep navy audio clips with blue waveform bars + orange peaks + fade envelope.
Rectangle {
    id: tl
    color: Theme.tlBg
    clip: true

    readonly property int headerWidth: 148
    readonly property int coverWidth: 48
    readonly property int gutterWidth: headerWidth + coverWidth
    readonly property int toolbarHeight: 42
    readonly property int rulerHeight: 28
    readonly property real ticksPerSec: 60000.0
    readonly property real pps: timelineModel.pixelsPerSecond
    readonly property real contentWidthPx: Math.max(lanesFlick.width + 260, (timelineModel.durationTicks / ticksPerSec + 10) * pps)

    property string renamingTrackId: ""
    property string renamingTrackText: ""
    property real snapGuideTicks: -1

    function computeSnapGuide(candidateTicks, ignoreClipId) {
        if (!timelineModel.snappingEnabled) return -1;
        var threshold = (10.0 / Math.max(1.0, pps)) * ticksPerSec;
        var best = -1;
        var bestDist = threshold + 1;
        function check(t) {
            var d = Math.abs(t - candidateTicks);
            if (d <= threshold && d < bestDist) {
                bestDist = d;
                best = t;
            }
        }
        check(0);
        check(timelineModel.playheadTicks);
        if (timelineModel.inPointTicks >= 0) check(timelineModel.inPointTicks);
        if (timelineModel.outPointTicks >= 0) check(timelineModel.outPointTicks);
        var trks = timelineModel.tracks;
        for (var ti = 0; ti < trks.length; ++ti) {
            var cs = trks[ti].clips || [];
            for (var ci = 0; ci < cs.length; ++ci) {
                if (cs[ci].id === ignoreClipId) continue;
                check(cs[ci].startTicks);
                check(cs[ci].startTicks + cs[ci].durationTicks);
            }
        }
        var mks = timelineModel.markers || [];
        for (var mi = 0; mi < mks.length; ++mi) check(mks[mi].positionTicks);
        return best;
    }

    function ticksToX(ticks) { return (ticks / ticksPerSec) * pps; }
    function xToTicks(px) { return Math.max(0, Math.round((px / pps) * ticksPerSec)); }
    function formatClipHeaderDur(ticks) { return timelineModel.formatTicksTimecode(ticks); }

    function trackIndexAtY(contentY) {
        var acc = 0;
        var list = timelineModel.tracks;
        for (var i = 0; i < list.length; ++i) {
            var h = (list[i].heightPx || 58) + 2;
            if (contentY >= acc && contentY < acc + h) return i;
            acc += h;
        }
        return -1;
    }

    // Unified drop handler: always inserts at the current playhead position!
    function handleAssetDrop(item) {
        if (!item) return;
        var ph = timelineModel.playheadTicks;
        if (item.kind === "media") {
            mediaManager.addMediaToTimeline(item.id, ph, "");
        } else if (item.kind === "text") {
            timelineModel.addStyledTextAtPlayhead(item.label || "Title", item.payload || {});
        } else if (item.kind === "sticker") {
            if (item.svgPath && item.svgPath !== "") {
                var trkId = timelineModel.findOrCreateCompatibleTrack("sticker", ph, 240000);
                timelineModel.addClip(trkId, {
                    name: item.label || "Sticker",
                    kind: "image",
                    stickerId: item.id || "",
                    stickerAnim: item.anim || "pulse",
                    sourcePath: item.svgPath,
                    startTicks: ph,
                    durationTicks: 240000
                });
            }
        } else if (item.kind === "effect") {
            var targetId = timelineModel.selectedClipId;
            if (targetId === "") {
                // Find first visible video/image clip under playhead
                var trks = timelineModel.tracks;
                for (var ti = 0; ti < trks.length && targetId === ""; ++ti) {
                    var cs = trks[ti].clips || [];
                    for (var ci = 0; ci < cs.length; ++ci) {
                        if (cs[ci].kind !== "audio" && ph >= cs[ci].startTicks && ph <= cs[ci].startTicks + cs[ci].durationTicks) {
                            targetId = cs[ci].id;
                            break;
                        }
                    }
                }
            }
            if (targetId !== "") {
                var inst = effectRegistry.defaultEffectInstanceVariant(item.id);
                timelineModel.addEffectToClip(targetId, inst);
                timelineModel.selectedClipId = targetId;
            }
        } else if (item.kind === "transition") {
            var dur = (item.payload && item.payload.defaultDurationSec) ? item.payload.defaultDurationSec : 1.0;
            timelineModel.addTransitionAtSelectedCut(item.id, item.label || "Cross Dissolve", dur);
        }
    }

    Dialog {
        id: renameDlg
        title: "Rename Track"
        modal: true
        anchors.centerIn: parent
        width: 340
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }
        onAccepted: {
            if (tl.renamingTrackId !== "" && renameField.text.trim() !== "") {
                timelineModel.renameTrack(tl.renamingTrackId, renameField.text.trim());
            }
            tl.renamingTrackId = "";
        }
        TextField {
            id: renameField
            width: parent.width
            implicitHeight: 36
            text: tl.renamingTrackText
            color: Theme.textPrimary
            font.pixelSize: Theme.fontMd
            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.accent; border.width: 1 }
        }
    }

    Rectangle {
        anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
        height: 1; color: Theme.border
    }

    // ─── TIMELINE TOOLBAR (matches lower-ui-timeline-design.png) ──────────────
    Rectangle {
        id: toolbar
        anchors.top: parent.top; anchors.topMargin: 1
        anchors.left: parent.left; anchors.right: parent.right
        height: tl.toolbarHeight
        color: Theme.tlHeaderBg

        Rectangle { anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; height: 1; color: Theme.border }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10; anchors.rightMargin: 10
            spacing: 5

            // Add track button (+) — Video, Text, Image, Audio, Caption (max 20)
            ToolButton {
                implicitWidth: 32; implicitHeight: 30
                enabled: timelineModel.trackCount < timelineModel.maxTracks
                onClicked: addTrackMenu.open()
                ToolTip.visible: hovered
                ToolTip.text: enabled
                              ? ("Add Track (" + timelineModel.trackCount + "/" + timelineModel.maxTracks + ")")
                              : ("Maximum " + timelineModel.maxTracks + " tracks reached")
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "plus"; color: parent.enabled ? Theme.textPrimary : Theme.textMuted; width: 16; height: 16; anchors.centerIn: parent }
                Menu {
                    id: addTrackMenu
                    MenuItem { text: "Add Video Track"; onTriggered: timelineModel.addTrack("video") }
                    MenuItem { text: "Add Text Track"; onTriggered: timelineModel.addTrack("text") }
                    MenuItem { text: "Add Image Track"; onTriggered: timelineModel.addTrack("image") }
                    MenuItem { text: "Add Audio Track"; onTriggered: timelineModel.addTrack("audio") }
                    MenuItem { text: "Add Caption Track"; onTriggered: timelineModel.addTrack("subtitle") }
                }
            }

            // Tool selector dropdown
            ToolButton {
                implicitWidth: 42; implicitHeight: 30
                onClicked: toolMenu.open()
                ToolTip.visible: hovered; ToolTip.text: "Active Tool: " + timelineModel.activeTool.toUpperCase() + " (V/C/H)"
                background: Rectangle { radius: 4; color: Theme.accentSubtle; border.color: Theme.selectionBorder; border.width: 1 }
                contentItem: Row {
                    anchors.centerIn: parent; spacing: 3
                    OrIcon {
                        name: timelineModel.activeTool === "razor" ? "split"
                              : (timelineModel.activeTool === "hand" ? "panelLeft"
                              : (timelineModel.activeTool === "rate" ? "trimRight" : "cursor"))
                        color: Theme.selectionBorder; width: 14; height: 14
                    }
                    OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; anchors.verticalCenter: parent.verticalCenter }
                }
                Menu {
                    id: toolMenu
                    MenuItem { text: "Selection Tool (V)"; onTriggered: timelineModel.activeTool = "select" }
                    MenuItem { text: "Razor Split Tool (C)"; onTriggered: timelineModel.activeTool = "razor" }
                    MenuItem { text: "Slip Tool"; onTriggered: timelineModel.activeTool = "slip" }
                    MenuItem { text: "Rate Stretch Tool"; onTriggered: timelineModel.activeTool = "rate" }
                    MenuItem { text: "Hand Pan Tool (H)"; onTriggered: timelineModel.activeTool = "hand" }
                }
            }

            Rectangle { width: 1; height: 18; color: Theme.border; Layout.leftMargin: 4; Layout.rightMargin: 4 }

            ToolButton {
                enabled: commandStack.canUndo; implicitWidth: 30; implicitHeight: 30
                onClicked: commandStack.undo()
                ToolTip.visible: hovered; ToolTip.text: "Undo (Ctrl+Z)"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "undo"; color: enabled ? Theme.textPrimary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                enabled: commandStack.canRedo; implicitWidth: 30; implicitHeight: 30
                onClicked: commandStack.redo()
                ToolTip.visible: hovered; ToolTip.text: "Redo (Ctrl+Y)"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "redo"; color: enabled ? Theme.textPrimary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                onClicked: timelineModel.splitClipAtPlayhead("")
                ToolTip.visible: hovered; ToolTip.text: "Split at Playhead (Ctrl+B)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "split"; color: Theme.textPrimary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                enabled: timelineModel.selectedClipId !== ""
                onClicked: timelineModel.trimClipLeft(timelineModel.selectedClipId, timelineModel.playheadTicks)
                ToolTip.visible: hovered; ToolTip.text: "Trim Start to Playhead"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "trimLeft"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                enabled: timelineModel.selectedClipId !== ""
                onClicked: {
                    var c = timelineModel.selectedClip;
                    if (c.id) timelineModel.trimClipRight(c.id, timelineModel.playheadTicks - c.startTicks);
                }
                ToolTip.visible: hovered; ToolTip.text: "Trim End to Playhead"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "trimRight"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                enabled: timelineModel.selectedClipId !== "" || timelineModel.selectedTransitionId !== ""
                onClicked: {
                    if (timelineModel.selectedTransitionId !== "") timelineModel.removeTransition(timelineModel.selectedTransitionId);
                    else timelineModel.deleteSelectedClip(timelineModel.rippleEnabled);
                }
                ToolTip.visible: hovered; ToolTip.text: "Delete Selected Object (Del)"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "trash"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                onClicked: timelineModel.addMarkerAtPlayhead("")
                ToolTip.visible: hovered; ToolTip.text: "Add Marker at Playhead (M)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "marker"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                enabled: timelineModel.selectedClipId !== ""
                onClicked: timelineModel.addDissolveAtSelectedCut()
                ToolTip.visible: hovered; ToolTip.text: "Add Cross Dissolve at Clip Cut"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "transitions"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                enabled: timelineModel.selectedClipId !== "" && timelineModel.selectedClip.kind === "video"
                onClicked: mediaManager.extractAudioFromSelectedClip()
                ToolTip.visible: hovered; ToolTip.text: "Extract / Detach Audio"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "extractAudio"; color: enabled ? Theme.accentHover : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                enabled: timelineModel.selectedClipId !== "" || !aiAnalyzer.busy
                onClicked: aiMenu.open()
                ToolTip.visible: hovered; ToolTip.text: aiAnalyzer.busy ? aiAnalyzer.statusText : "AI Tools"
                background: Rectangle { radius: 4; color: aiAnalyzer.busy ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "wand"; color: aiAnalyzer.busy ? Theme.accentHover : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
                Menu {
                    id: aiMenu
                    MenuItem { text: "Detect Scene Cuts → Markers"; enabled: timelineModel.selectedClipId !== ""; onTriggered: aiAnalyzer.detectScenesIntoMarkers(timelineModel.selectedClipId, 0.30) }
                    MenuItem { text: "Detect Silence → Markers"; enabled: timelineModel.selectedClipId !== ""; onTriggered: aiAnalyzer.detectSilenceIntoMarkers(timelineModel.selectedClipId, -35.0, 0.5) }
                    MenuItem { text: "Apply Voice Cleanup Preset"; enabled: timelineModel.selectedClipId !== ""; onTriggered: aiAnalyzer.applyVoiceCleanupPreset(timelineModel.selectedClipId) }
                }
            }

            Label {
                text: timelineModel.trackCount + "/" + timelineModel.maxTracks + " tracks"
                color: Theme.textMuted
                font.pixelSize: Theme.fontXs
                font.family: Theme.fontMono
                Layout.leftMargin: 8
            }

            Item { Layout.fillWidth: true }

            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                onClicked: audioEngine.toggleVoiceoverRecording()
                ToolTip.visible: hovered
                ToolTip.text: audioEngine.recording ? ("Stop Voiceover (" + audioEngine.recordingDurationSec.toFixed(1) + "s)") : "Record Voiceover"
                background: Rectangle { radius: 4; color: audioEngine.recording ? "#55EF4444" : (parent.hovered ? Theme.bgHover : "transparent"); border.color: audioEngine.recording ? Theme.danger : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "mic"; color: audioEngine.recording ? Theme.danger : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                onClicked: timelineModel.snappingEnabled = !timelineModel.snappingEnabled
                ToolTip.visible: hovered; ToolTip.text: "Magnetic Snapping"
                background: Rectangle { radius: 4; color: timelineModel.snappingEnabled ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent"); border.color: timelineModel.snappingEnabled ? Theme.selectionBorder : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "magnet"; color: timelineModel.snappingEnabled ? Theme.selectionBorder : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                onClicked: timelineModel.rippleEnabled = !timelineModel.rippleEnabled
                ToolTip.visible: hovered; ToolTip.text: "Auto-Ripple Delete"
                background: Rectangle { radius: 4; color: timelineModel.rippleEnabled ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent"); border.color: timelineModel.rippleEnabled ? Theme.selectionBorder : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "ripple"; color: timelineModel.rippleEnabled ? Theme.selectionBorder : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                onClicked: timelineModel.linkEnabled = !timelineModel.linkEnabled
                ToolTip.visible: hovered; ToolTip.text: "Link Audio/Video"
                background: Rectangle { radius: 4; color: timelineModel.linkEnabled ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent"); border.color: timelineModel.linkEnabled ? Theme.selectionBorder : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "link"; color: timelineModel.linkEnabled ? Theme.selectionBorder : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
            }

            Rectangle { width: 1; height: 18; color: Theme.border; Layout.leftMargin: 4; Layout.rightMargin: 4 }

            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: timelineModel.pixelsPerSecond = Math.max(20, timelineModel.pixelsPerSecond - 20)
                ToolTip.visible: hovered; ToolTip.text: "Zoom Out"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "zoomOut"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            Slider {
                id: zoomSlider
                implicitWidth: 110; implicitHeight: 22
                from: 20; to: 360
                value: timelineModel.pixelsPerSecond
                onMoved: timelineModel.pixelsPerSecond = value
                background: Rectangle {
                    x: parent.leftPadding; y: parent.topPadding + parent.availableHeight / 2 - 2
                    width: parent.availableWidth; height: 4; radius: 2; color: Theme.borderStrong
                    Rectangle { width: parent.parent.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
                }
                handle: Rectangle {
                    x: parent.leftPadding + parent.visualPosition * (parent.availableWidth - 13)
                    y: parent.topPadding + parent.availableHeight / 2 - 6.5
                    width: 13; height: 13; radius: 6.5; color: Theme.textPrimary; border.color: Theme.selectionBorder; border.width: 1.5
                }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: timelineModel.pixelsPerSecond = Math.min(360, timelineModel.pixelsPerSecond + 20)
                ToolTip.visible: hovered; ToolTip.text: "Zoom In"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "zoomIn"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
        }
    }

    // ─── MAIN TIMELINE BODY (Ruler + Pinned Track Headers + Scrollable Lanes) ─
    Item {
        anchors.top: toolbar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right

        // Top-left corner block above track headers
        Rectangle {
            id: cornerHeader
            x: 0; y: 0; width: tl.gutterWidth; height: tl.rulerHeight
            color: Theme.tlRulerBg
            Label {
                anchors.left: parent.left; anchors.leftMargin: 10; anchors.verticalCenter: parent.verticalCenter
                text: "LAYERS"
                color: Theme.textMuted; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 0.6
            }
            Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 1; color: Theme.border }
            Rectangle { anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; height: 1; color: Theme.border }
        }

        // Scrollable time ruler
        Item {
            id: rulerClip
            x: tl.gutterWidth; y: 0
            width: parent.width - tl.gutterWidth
            height: tl.rulerHeight
            clip: true

            Rectangle { anchors.fill: parent; color: Theme.tlRulerBg }

            Canvas {
                id: rulerCanvas
                x: -lanesFlick.contentX
                width: tl.contentWidthPx
                height: tl.rulerHeight
                readonly property real ppsDep: tl.pps
                onPpsDepChanged: requestPaint()
                onWidthChanged: requestPaint()
                Component.onCompleted: requestPaint()
                onPaint: {
                    var ctx = getContext("2d");
                    ctx.reset();
                    ctx.fillStyle = "#11151C";
                    ctx.fillRect(0, 0, width, height);
                    var secStep = (tl.pps >= 75) ? 1 : (tl.pps >= 38 ? 2 : 5);
                    var subTicks = (tl.pps >= 75) ? 10 : 5;
                    var totalSec = Math.ceil(width / tl.pps);
                    ctx.strokeStyle = "#334155";
                    ctx.lineWidth = 1;
                    ctx.fillStyle = "#CBD5E1";
                    ctx.font = "12px Consolas, monospace";
                    for (var s = 0; s <= totalSec; s += secStep) {
                        var sx = Math.round(s * tl.pps) + 0.5;
                        ctx.beginPath(); ctx.moveTo(sx, 8); ctx.lineTo(sx, height); ctx.stroke();
                        var mins = Math.floor(s / 60);
                        var secs = s % 60;
                        var lbl = (mins < 10 ? "0" : "") + mins + ":" + (secs < 10 ? "0" : "") + secs;
                        ctx.fillText(lbl, sx + 5, 17);
                        for (var k = 1; k < subTicks; ++k) {
                            var tx = Math.round((s + (secStep * k) / subTicks) * tl.pps) + 0.5;
                            ctx.beginPath(); ctx.moveTo(tx, height - (k === subTicks / 2 ? 8 : 5)); ctx.lineTo(tx, height); ctx.stroke();
                        }
                    }
                    ctx.fillStyle = "#263042";
                    ctx.fillRect(0, height - 1, width, 1);
                }
            }

            Rectangle {
                visible: timelineModel.inPointTicks >= 0 && timelineModel.outPointTicks > timelineModel.inPointTicks
                x: tl.ticksToX(timelineModel.inPointTicks) - lanesFlick.contentX
                y: 0; height: 4
                width: Math.max(4, tl.ticksToX(timelineModel.outPointTicks - timelineModel.inPointTicks))
                color: Theme.selectionBorder
            }

            Repeater {
                model: timelineModel.markers
                Rectangle {
                    required property var modelData
                    x: tl.ticksToX(modelData.positionTicks) - lanesFlick.contentX - 5
                    y: 2; width: 10; height: 12; radius: 2
                    color: modelData.color || Theme.selectionBorder
                    ToolTip.visible: mma.containsMouse; ToolTip.text: modelData.label
                    MouseArea { id: mma; anchors.fill: parent; hoverEnabled: true; onClicked: timelineModel.playheadTicks = modelData.positionTicks }
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onPressed: function(mouse) { timelineModel.playheadTicks = tl.xToTicks(mouse.x + lanesFlick.contentX); }
                onPositionChanged: function(mouse) { if (pressed) timelineModel.playheadTicks = tl.xToTicks(mouse.x + lanesFlick.contentX); }
            }
        }

        // Vertically synchronized left pinned track headers
        Item {
            id: headersClip
            x: 0; y: tl.rulerHeight
            width: tl.gutterWidth
            height: parent.height - tl.rulerHeight - 16
            clip: true

            Rectangle { anchors.fill: parent; color: Theme.tlHeaderBg }

            Column {
                y: -lanesFlick.contentY
                width: parent.width
                spacing: 2

                Repeater {
                    model: timelineModel.tracks
                    Rectangle {
                        id: hdrRow
                        required property var modelData
                        width: tl.gutterWidth
                        height: modelData.heightPx || 58
                        color: timelineModel.selectedTrackId === modelData.id ? "#1A2538" : Theme.tlHeaderBg
                        border.color: timelineModel.selectedTrackId === modelData.id ? Theme.selectionBorder : "transparent"
                        border.width: timelineModel.selectedTrackId === modelData.id ? 1 : 0

                        Rectangle { anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; height: 1; color: "#1E2532" }
                        Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 1; color: Theme.border }

                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            onClicked: function(mouse) {
                                timelineModel.selectedTrackId = modelData.id;
                                if (mouse.button === Qt.RightButton) trkMenu.open();
                            }
                        }

                        ColumnLayout {
                            x: 8; width: modelData.isMainTrack ? (tl.headerWidth - 12) : (tl.gutterWidth - 14)
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2

                            RowLayout {
                                Layout.fillWidth: true; spacing: 4
                                Label {
                                    visible: modelData.kind === "text" || modelData.kind === "subtitle"
                                    text: modelData.kind === "subtitle" ? "CC" : "TI"
                                    color: modelData.kind === "subtitle" ? "#C084FC" : "#F59E7A"
                                    font.pixelSize: 11; font.weight: Font.Bold
                                }
                                OrIcon {
                                    visible: modelData.kind !== "text" && modelData.kind !== "subtitle"
                                    name: modelData.kind === "audio" ? "audio" : "video"
                                    color: modelData.kind === "audio" ? Theme.waveBar : Theme.accentHover
                                    width: 13; height: 13
                                }
                                Label {
                                    text: modelData.name
                                    color: Theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium
                                    elide: Text.ElideRight; Layout.fillWidth: true
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true; spacing: 3
                                ToolButton {
                                    implicitWidth: 20; implicitHeight: 18; padding: 0
                                    onClicked: timelineModel.toggleTrackLocked(modelData.id)
                                    ToolTip.visible: hovered; ToolTip.text: modelData.locked ? "Unlock" : "Lock"
                                    background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                    contentItem: OrIcon { name: modelData.locked ? "lock" : "unlock"; color: modelData.locked ? Theme.warning : Theme.textSecondary; width: 12; height: 12; anchors.centerIn: parent }
                                }
                                ToolButton {
                                    visible: modelData.kind !== "audio"
                                    implicitWidth: 20; implicitHeight: 18; padding: 0
                                    onClicked: timelineModel.toggleTrackVisible(modelData.id)
                                    ToolTip.visible: hovered; ToolTip.text: modelData.visible ? "Hide" : "Show"
                                    background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                    contentItem: OrIcon { name: modelData.visible ? "eye" : "eyeOff"; color: modelData.visible ? Theme.textSecondary : Theme.warning; width: 12; height: 12; anchors.centerIn: parent }
                                }
                                ToolButton {
                                    visible: modelData.kind !== "text" && modelData.kind !== "subtitle"
                                    implicitWidth: 20; implicitHeight: 18; padding: 0
                                    onClicked: timelineModel.toggleTrackMuted(modelData.id)
                                    ToolTip.visible: hovered; ToolTip.text: modelData.muted ? "Unmute" : "Mute"
                                    background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                    contentItem: OrIcon { name: modelData.muted ? "mute" : "volume"; color: modelData.muted ? Theme.accentHover : Theme.textSecondary; width: 12; height: 12; anchors.centerIn: parent }
                                }
                                Item { Layout.fillWidth: true }
                                ToolButton {
                                    implicitWidth: 20; implicitHeight: 18; padding: 0
                                    onClicked: trkMenu.open()
                                    ToolTip.visible: hovered; ToolTip.text: "Track options"
                                    background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                    contentItem: OrIcon { name: "dots"; color: Theme.textSecondary; width: 12; height: 12; anchors.centerIn: parent }
                                }
                            }
                        }

                        Menu {
                            id: trkMenu
                            MenuItem {
                                text: "Add Layer Above (Video)"
                                enabled: timelineModel.trackCount < timelineModel.maxTracks
                                onTriggered: timelineModel.addTrackRelative(modelData.id, "video", true)
                            }
                            MenuItem {
                                text: "Add Layer Above (Text)"
                                enabled: timelineModel.trackCount < timelineModel.maxTracks
                                onTriggered: timelineModel.addTrackRelative(modelData.id, "text", true)
                            }
                            MenuItem {
                                text: "Add Layer Above (Image)"
                                enabled: timelineModel.trackCount < timelineModel.maxTracks
                                onTriggered: timelineModel.addTrackRelative(modelData.id, "image", true)
                            }
                            MenuItem {
                                text: "Add Layer Below (Video)"
                                enabled: timelineModel.trackCount < timelineModel.maxTracks
                                onTriggered: timelineModel.addTrackRelative(modelData.id, "video", false)
                            }
                            MenuItem {
                                text: "Add Layer Below (Audio)"
                                enabled: timelineModel.trackCount < timelineModel.maxTracks
                                onTriggered: timelineModel.addTrackRelative(modelData.id, "audio", false)
                            }
                            MenuItem {
                                text: "Add Layer Below (Caption)"
                                enabled: timelineModel.trackCount < timelineModel.maxTracks
                                onTriggered: timelineModel.addTrackRelative(modelData.id, "subtitle", false)
                            }
                            MenuSeparator {}
                            MenuItem {
                                text: "Rename Track..."
                                onTriggered: {
                                    tl.renamingTrackId = modelData.id;
                                    tl.renamingTrackText = modelData.name;
                                    renameDlg.open();
                                }
                            }
                            MenuItem { text: modelData.muted ? "Unmute" : "Mute"; onTriggered: timelineModel.toggleTrackMuted(modelData.id) }
                            MenuItem { text: modelData.visible ? "Hide Track" : "Show Track"; visible: modelData.kind !== "audio"; height: visible ? implicitHeight : 0; onTriggered: timelineModel.toggleTrackVisible(modelData.id) }
                            MenuItem { text: modelData.locked ? "Unlock Track" : "Lock Track"; onTriggered: timelineModel.toggleTrackLocked(modelData.id) }
                            MenuItem { text: modelData.solo ? "Disable Solo" : "Solo Track"; onTriggered: timelineModel.toggleTrackSolo(modelData.id) }
                            MenuItem { text: modelData.syncLocked ? "Disable Sync Lock" : "Enable Sync Lock"; onTriggered: timelineModel.toggleTrackSyncLocked(modelData.id) }
                            MenuSeparator {}
                            MenuItem { text: "Delete Track"; enabled: !modelData.isMainTrack && timelineModel.trackCount > 1; onTriggered: timelineModel.removeTrack(modelData.id) }
                        }

                        // Dedicated Cover slot on Main Video track
                        Rectangle {
                            visible: modelData.isMainTrack === true
                            x: tl.headerWidth + 2
                            anchors.verticalCenter: parent.verticalCenter
                            width: tl.coverWidth - 6
                            height: parent.height - 8
                            radius: 4
                            color: Theme.bgRaised
                            border.color: Theme.borderStrong
                            border.width: 1
                            Column {
                                anchors.centerIn: parent; spacing: 2
                                OrIcon { name: "cover"; color: Theme.textSecondary; width: 13; height: 13; anchors.horizontalCenter: parent.horizontalCenter }
                                Label { text: "Cover"; color: Theme.textSecondary; font.pixelSize: 10; anchors.horizontalCenter: parent.horizontalCenter }
                            }
                        }
                    }
                }
            }
        }

        // Scrollable horizontal + vertical track lanes with ALWAYS-VISIBLE taller scrollbars
        Flickable {
            id: lanesFlick
            x: tl.gutterWidth; y: tl.rulerHeight
            width: parent.width - tl.gutterWidth
            height: parent.height - tl.rulerHeight
            contentWidth: tl.contentWidthPx
            contentHeight: tracksCol.implicitHeight + 36
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            ScrollBar.horizontal: ScrollBar {
                id: hScroll
                policy: ScrollBar.AlwaysOn
                height: 14
                background: Rectangle { color: "#0D1118"; border.color: "#1E293B"; border.width: 1 }
                contentItem: Rectangle { radius: 5; color: hScroll.pressed ? Theme.selectionBorder : (hScroll.hovered ? "#4B607D" : "#334155") }
            }
            ScrollBar.vertical: ScrollBar {
                id: vScroll
                policy: ScrollBar.AlwaysOn
                width: 12
                background: Rectangle { color: "#0D1118"; border.color: "#1E293B"; border.width: 1 }
                contentItem: Rectangle { radius: 4; color: vScroll.pressed ? Theme.selectionBorder : (vScroll.hovered ? "#4B607D" : "#334155") }
            }

            // Ctrl + mouse wheel smooth zoom
            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: function(event) {
                    var delta = event.angleDelta.y > 0 ? 22 : -22;
                    timelineModel.pixelsPerSecond = Math.max(20, Math.min(360, timelineModel.pixelsPerSecond + delta));
                }
            }

            MouseArea {
                width: lanesFlick.contentWidth
                height: Math.max(lanesFlick.height, tracksCol.implicitHeight)
                onClicked: function(mouse) {
                    timelineModel.clearSelection();
                    timelineModel.selectedTransitionId = "";
                    timelineModel.selectedEffectInstanceId = "";
                    timelineModel.playheadTicks = tl.xToTicks(mouse.x);
                }
            }

            Column {
                id: tracksCol
                width: tl.contentWidthPx
                spacing: 2

                Repeater {
                    model: timelineModel.tracks
                    Item {
                        id: trackLane
                        required property var modelData
                        required property int index
                        width: tl.contentWidthPx
                        height: modelData.heightPx || 58

                        Rectangle {
                            anchors.fill: parent
                            color: (trackLane.index % 2 === 1) ? Theme.tlLaneAlt : Theme.tlBg
                            opacity: modelData.visible ? 1.0 : 0.45
                            Rectangle { anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; height: 1; color: "#1C2330" }
                        }

                        // Clips inside this track
                        Repeater {
                            model: modelData.clips
                            Item {
                                id: clipItem
                                required property var modelData
                                readonly property bool isSelected: timelineModel.selectedClipIds.indexOf(modelData.id) >= 0 || timelineModel.selectedClipId === modelData.id
                                readonly property bool isText: modelData.kind === "text" || modelData.kind === "subtitle"
                                readonly property bool isCaption: modelData.kind === "subtitle"
                                readonly property bool isAudio: modelData.kind === "audio"
                                readonly property string clipThumbPath: modelData.thumbnailPath || ""
                                readonly property var clipFrames: modelData.filmstripFrames || []
                                property real liveDragDx: 0
                                property real liveDragDy: 0
                                property real liveTrimLeftDx: 0
                                property real liveTrimRightDx: 0
                                x: Math.max(0, tl.ticksToX(modelData.startTicks) + liveDragDx + liveTrimLeftDx)
                                y: 2 + liveDragDy
                                width: Math.max(24, tl.ticksToX(modelData.durationTicks) - liveTrimLeftDx + liveTrimRightDx)
                                height: trackLane.height - 4
                                z: (isSelected || liveDragDx !== 0 || liveDragDy !== 0) ? 10 : 2

                                Rectangle {
                                    anchors.fill: parent
                                    radius: 5
                                    clip: true
                                    color: clipItem.isCaption ? Theme.clipCaptionBg
                                           : (clipItem.isText ? Theme.clipTextBg
                                           : (clipItem.isAudio ? Theme.clipAudioBody : Theme.clipVideoBody))
                                    border.color: clipItem.isSelected ? Theme.selectionBorder
                                                  : (clipItem.isCaption ? Theme.clipCaptionBorder
                                                  : (clipItem.isText ? Theme.clipTextBorder
                                                  : (clipItem.isAudio ? "#2B5E94" : "#157C8F")))
                                    border.width: clipItem.isSelected ? 2.5 : 1

                                    // TEXT / CAPTION CLIP layout
                                    RowLayout {
                                        visible: clipItem.isText
                                        anchors.fill: parent; anchors.leftMargin: 7; anchors.rightMargin: 7; spacing: 5
                                        OrIcon { name: clipItem.isCaption ? "captions" : "list"; color: "#F7D9CD"; width: 12; height: 12 }
                                        Label {
                                            text: modelData.textContent || modelData.name
                                            color: "#FFF7F4"; font.pixelSize: 12; font.weight: Font.Medium
                                            elide: Text.ElideRight; Layout.fillWidth: true
                                        }
                                    }

                                    // VIDEO / IMAGE CLIP layout (teal header + filmstrip tiles!)
                                    Column {
                                        visible: !clipItem.isText && !clipItem.isAudio
                                        anchors.fill: parent
                                        Rectangle {
                                            width: parent.width; height: 18
                                            color: Theme.clipVideoHeader
                                            Label {
                                                anchors.verticalCenter: parent.verticalCenter
                                                anchors.left: parent.left; anchors.leftMargin: 6
                                                anchors.right: parent.right; anchors.rightMargin: 6
                                                text: modelData.name + "  " + tl.formatClipHeaderDur(modelData.durationTicks)
                                                color: "#E2F5F8"; font.pixelSize: 11; font.weight: Font.Medium
                                                elide: Text.ElideRight
                                            }
                                        }
                                        Item {
                                            width: parent.width; height: parent.height - 18
                                            clip: true
                                            Row {
                                                anchors.fill: parent; spacing: 0
                                                readonly property int tileW: 54
                                                readonly property int tileCount: Math.max(1, Math.min(64, Math.ceil(clipItem.width / tileW)))
                                                Repeater {
                                                    model: parent.tileCount
                                                    Rectangle {
                                                        width: 54; height: parent.height
                                                        color: (index % 2 === 0) ? "#0B2C34" : "#0E3640"
                                                        readonly property string frameSrc: {
                                                            var fs = clipItem.clipFrames;
                                                            if (fs && fs.length > 0) {
                                                                var fi = Math.min(fs.length - 1, Math.floor((index / Math.max(1, parent.tileCount)) * fs.length));
                                                                return "file:///" + fs[fi].replace(/\\/g, "/");
                                                            }
                                                            if (clipItem.clipThumbPath !== "") {
                                                                return "file:///" + clipItem.clipThumbPath.replace(/\\/g, "/");
                                                            }
                                                            return "";
                                                        }
                                                        Image {
                                                            anchors.fill: parent
                                                            visible: parent.frameSrc !== ""
                                                            source: parent.frameSrc
                                                            fillMode: Image.PreserveAspectCrop
                                                            asynchronous: true
                                                            cache: true
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    // AUDIO CLIP layout (navy header + blue waveform bars + orange peak caps + fade envelope!)
                                    Column {
                                        visible: clipItem.isAudio
                                        anchors.fill: parent
                                        Rectangle {
                                            width: parent.width; height: 18
                                            color: Theme.clipAudioHeader
                                            Label {
                                                anchors.verticalCenter: parent.verticalCenter
                                                anchors.left: parent.left; anchors.leftMargin: 6
                                                text: modelData.name
                                                color: "#DCEBFF"; font.pixelSize: 11; font.weight: Font.Medium
                                            }
                                        }
                                        Canvas {
                                            width: parent.width; height: parent.height - 18
                                            property var peaks: modelData.waveformPeaks || []
                                            property real fadeIn: modelData.fadeInSec || 0
                                            property real fadeOut: modelData.fadeOutSec || 0
                                            property real durSec: Math.max(0.1, (modelData.durationTicks || 60000) / tl.ticksPerSec)
                                            onPeaksChanged: requestPaint()
                                            onWidthChanged: requestPaint()
                                            Component.onCompleted: requestPaint()
                                            onPaint: {
                                                var ctx = getContext("2d");
                                                ctx.reset();
                                                var w = width, h = height;
                                                var barStep = 4;
                                                var bars = Math.max(1, Math.floor(w / barStep));
                                                for (var i = 0; i < bars; ++i) {
                                                    var v = 0.25;
                                                    if (peaks.length > 0) {
                                                        var idx = Math.floor((i / bars) * peaks.length);
                                                        v = Math.max(0.06, Math.min(1.0, Number(peaks[idx])));
                                                    }
                                                    var bh = Math.round(v * (h - 4));
                                                    var bx = i * barStep + 1;
                                                    ctx.fillStyle = "#3B8ED0";
                                                    ctx.fillRect(bx, h - bh, 2.5, bh);
                                                    if (v > 0.62) {
                                                        ctx.fillStyle = "#E07A48";
                                                        ctx.fillRect(bx, h - bh, 2.5, 2.5);
                                                    }
                                                }
                                                ctx.strokeStyle = "#CBD5E1"; ctx.lineWidth = 1.3;
                                                if (fadeIn > 0) {
                                                    var fx = Math.min(w * 0.45, (fadeIn / durSec) * w);
                                                    ctx.beginPath(); ctx.moveTo(0, h); ctx.lineTo(fx, 1); ctx.stroke();
                                                }
                                                if (fadeOut > 0) {
                                                    var fx2 = Math.min(w * 0.45, (fadeOut / durSec) * w);
                                                    ctx.beginPath(); ctx.moveTo(w - fx2, 1); ctx.lineTo(w, h); ctx.stroke();
                                                }
                                            }
                                        }
                                    }

                                    // Individually selectable applied effect pills on the clip!
                                    Row {
                                        visible: modelData.effects && modelData.effects.length > 0
                                        anchors.left: parent.left; anchors.leftMargin: 5
                                        anchors.bottom: parent.bottom; anchors.bottomMargin: 3
                                        spacing: 3
                                        z: 12
                                        Repeater {
                                            model: modelData.effects || []
                                            Rectangle {
                                                id: fxPill
                                                required property var modelData
                                                readonly property bool fxSel: timelineModel.selectedEffectInstanceId === modelData.instanceId
                                                height: 16
                                                width: fxPillLbl.implicitWidth + 10
                                                radius: 3
                                                color: modelData.enabled === false ? "#99334155" : (fxSel ? "#E61D4ED8" : "#CC4F46E5")
                                                border.color: fxSel ? Theme.selectionBorder : "#88C7D2FE"
                                                border.width: fxSel ? 1.5 : 1
                                                Label {
                                                    id: fxPillLbl
                                                    anchors.centerIn: parent
                                                    text: modelData.name || "FX"
                                                    color: "#FFFFFF"; font.pixelSize: 10; font.weight: Font.DemiBold
                                                }
                                                MouseArea {
                                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                                    onClicked: function(mouse) {
                                                        mouse.accepted = true;
                                                        timelineModel.selectEffectOnClip(clipItem.modelData.id, fxPill.modelData.instanceId);
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    // Keyframe diamond markers
                                    Repeater {
                                        model: modelData.keyframes || []
                                        Rectangle {
                                            required property var modelData
                                            width: 7; height: 7; rotation: 45
                                            x: Math.max(2, Math.min(clipItem.width - 9, tl.ticksToX(modelData.timeTicks) - 3))
                                            y: clipItem.height - 10
                                            color: "#FBBF24"; border.color: "#0B0E14"; border.width: 1
                                            z: 8
                                        }
                                    }
                                }

                                // Drag clip body horizontally + cross-track with live visual feedback
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.leftMargin: 7; anchors.rightMargin: 7
                                    preventStealing: true
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    cursorShape: timelineModel.activeTool === "razor" ? Qt.SplitHCursor
                                                 : (timelineModel.activeTool === "hand" ? Qt.OpenHandCursor : Qt.PointingHandCursor)
                                    property real pressX: 0
                                    property real pressY: 0
                                    property real origStart: 0
                                    onPressed: function(mouse) {
                                        if (mouse.button === Qt.RightButton) {
                                            timelineModel.selectClip(modelData.id, false);
                                            clipCtxMenu.open();
                                            return;
                                        }
                                        if (timelineModel.activeTool === "razor") {
                                            var clickTicks = modelData.startTicks + Math.round((mouse.x / tl.pps) * tl.ticksPerSec);
                                            timelineModel.splitClipAtTicks(modelData.id, clickTicks);
                                            return;
                                        }
                                        timelineModel.selectClip(modelData.id, (mouse.modifiers & Qt.ShiftModifier) !== 0);
                                        timelineModel.selectedTransitionId = "";
                                        timelineModel.selectedEffectInstanceId = "";
                                        pressX = mapToItem(tracksCol, mouse.x, mouse.y).x;
                                        pressY = mapToItem(tracksCol, mouse.x, mouse.y).y;
                                        origStart = modelData.startTicks;
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (!pressed || trackLane.modelData.locked || timelineModel.activeTool === "razor") return;
                                        var pt = mapToItem(tracksCol, mouse.x, mouse.y);
                                        clipItem.liveDragDx = pt.x - pressX;
                                        clipItem.liveDragDy = pt.y - pressY;
                                        var cand = Math.max(0, origStart + Math.round((clipItem.liveDragDx / tl.pps) * tl.ticksPerSec));
                                        var snapStart = tl.computeSnapGuide(cand, modelData.id);
                                        tl.snapGuideTicks = snapStart >= 0 ? snapStart : tl.computeSnapGuide(cand + modelData.durationTicks, modelData.id);
                                    }
                                    onReleased: function(mouse) {
                                        tl.snapGuideTicks = -1;
                                        if (trackLane.modelData.locked || timelineModel.activeTool === "razor") {
                                            clipItem.liveDragDx = 0; clipItem.liveDragDy = 0; return;
                                        }
                                        var pt = mapToItem(tracksCol, mouse.x, mouse.y);
                                        var dx = pt.x - pressX;
                                        var dy = pt.y - pressY;
                                        clipItem.liveDragDx = 0; clipItem.liveDragDy = 0;
                                        if (Math.abs(dx) > 3 || Math.abs(dy) > 10) {
                                            var nextStart = Math.max(0, origStart + Math.round((dx / tl.pps) * tl.ticksPerSec));
                                            if (timelineModel.activeTool === "slip") {
                                                timelineModel.slipClip(modelData.id, Math.round((dx / tl.pps) * tl.ticksPerSec));
                                            } else {
                                                var targetIdx = tl.trackIndexAtY(pt.y);
                                                if (targetIdx >= 0 && targetIdx < timelineModel.tracks.length) {
                                                    timelineModel.moveClipToTrack(modelData.id, timelineModel.tracks[targetIdx].id, nextStart, true);
                                                } else {
                                                    timelineModel.moveClip(modelData.id, nextStart, true);
                                                }
                                            }
                                        }
                                    }
                                    onCanceled: { clipItem.liveDragDx = 0; clipItem.liveDragDy = 0; tl.snapGuideTicks = -1; }
                                }

                                Menu {
                                    id: clipCtxMenu
                                    MenuItem { text: "Split at Playhead (Ctrl+B)"; onTriggered: timelineModel.splitClipAtPlayhead(modelData.id) }
                                    MenuItem { text: "Duplicate (Ctrl+D)"; onTriggered: timelineModel.duplicateSelectedClips() }
                                    MenuItem { text: "Add Cross Dissolve"; onTriggered: timelineModel.addDissolveAtSelectedCut() }
                                    MenuItem { text: "Copy Effects"; enabled: modelData.effects && modelData.effects.length > 0; onTriggered: timelineModel.copySelectedClipEffects() }
                                    MenuItem { text: "Paste Effects"; enabled: timelineModel.hasCopiedEffects; onTriggered: timelineModel.pasteEffectsToSelectedClip() }
                                    MenuSeparator {}
                                    MenuItem { visible: timelineModel.selectedClipIds.length >= 2; height: visible ? implicitHeight : 0; text: "Group Selected (Ctrl+G)"; onTriggered: timelineModel.groupSelectedClips() }
                                    MenuItem { visible: (modelData.groupId || "") !== ""; height: visible ? implicitHeight : 0; text: "Ungroup (Ctrl+Shift+G)"; onTriggered: timelineModel.ungroupSelectedClips() }
                                    MenuItem { visible: (modelData.linkedClipId || "") !== ""; height: visible ? implicitHeight : 0; text: "Unlink Audio/Video"; onTriggered: timelineModel.unlinkClip(modelData.id) }
                                    MenuItem { visible: modelData.isCompound !== true; height: visible ? implicitHeight : 0; text: "Create Compound Clip"; onTriggered: timelineModel.createCompoundClipFromSelection("Compound Clip") }
                                    MenuItem { visible: modelData.isCompound === true; height: visible ? implicitHeight : 0; text: "Expand Compound Clip"; onTriggered: timelineModel.expandCompoundClip(modelData.id) }
                                    MenuSeparator {}
                                    MenuItem { text: "Delete Clip (Del)"; onTriggered: timelineModel.deleteSelectedClip(false) }
                                    MenuItem { text: "Ripple Delete"; onTriggered: timelineModel.deleteSelectedClip(true) }
                                }

                                // Left trim handle with immediate live feedback
                                MouseArea {
                                    width: 7; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                                    preventStealing: true
                                    cursorShape: Qt.SizeHorCursor
                                    property real pressX: 0
                                    property real origStart: 0
                                    onPressed: function(mouse) {
                                        timelineModel.selectedClipId = modelData.id;
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origStart = modelData.startTicks;
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (pressed && !trackLane.modelData.locked) {
                                            clipItem.liveTrimLeftDx = Math.min(clipItem.width - 24, mapToItem(tracksCol, mouse.x, 0).x - pressX);
                                            tl.snapGuideTicks = tl.computeSnapGuide(Math.max(0, origStart + Math.round((clipItem.liveTrimLeftDx / tl.pps) * tl.ticksPerSec)), modelData.id);
                                        }
                                    }
                                    onReleased: function(mouse) {
                                        tl.snapGuideTicks = -1;
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        clipItem.liveTrimLeftDx = 0;
                                        if (!trackLane.modelData.locked && Math.abs(dx) > 2) {
                                            timelineModel.trimClipLeft(modelData.id, origStart + Math.round((dx / tl.pps) * tl.ticksPerSec));
                                        }
                                    }
                                    onCanceled: { clipItem.liveTrimLeftDx = 0; tl.snapGuideTicks = -1; }
                                }
                                // Right trim handle with immediate live feedback
                                MouseArea {
                                    width: 7; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                                    preventStealing: true
                                    cursorShape: Qt.SizeHorCursor
                                    property real pressX: 0
                                    property real origDur: 0
                                    onPressed: function(mouse) {
                                        timelineModel.selectedClipId = modelData.id;
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origDur = modelData.durationTicks;
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (pressed && !trackLane.modelData.locked) {
                                            clipItem.liveTrimRightDx = Math.max(-(clipItem.width - 24), mapToItem(tracksCol, mouse.x, 0).x - pressX);
                                            tl.snapGuideTicks = tl.computeSnapGuide(Math.max(0, modelData.startTicks + origDur + Math.round((clipItem.liveTrimRightDx / tl.pps) * tl.ticksPerSec)), modelData.id);
                                        }
                                    }
                                    onReleased: function(mouse) {
                                        tl.snapGuideTicks = -1;
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        clipItem.liveTrimRightDx = 0;
                                        if (!trackLane.modelData.locked && Math.abs(dx) > 2) {
                                            var nextDur = origDur + Math.round((dx / tl.pps) * tl.ticksPerSec);
                                            if (timelineModel.activeTool === "rate") timelineModel.rateStretchClip(modelData.id, nextDur);
                                            else timelineModel.trimClipRight(modelData.id, nextDur);
                                        }
                                    }
                                    onCanceled: { clipItem.liveTrimRightDx = 0; tl.snapGuideTicks = -1; }
                                }
                            }
                        }

                        // Selectable, movable, resizable, removable, replaceable frosted hatched transition blocks
                        Repeater {
                            model: modelData.transitions
                            Rectangle {
                                id: trBlock
                                required property var modelData
                                readonly property bool isSel: timelineModel.selectedTransitionId === modelData.id
                                property real liveDx: 0
                                property real liveLeftDx: 0
                                property real liveRightDx: 0
                                x: Math.max(0, tl.ticksToX(modelData.startTicks) + liveDx + liveLeftDx)
                                y: 2
                                width: Math.max(30, tl.ticksToX(modelData.durationTicks) - liveLeftDx + liveRightDx)
                                height: trackLane.height - 4
                                z: isSel ? 16 : 14
                                radius: 4
                                opacity: modelData.enabled === false ? 0.45 : 1.0
                                color: isSel ? "#6638BDF8" : "#44CBD5E1"
                                border.color: isSel ? Theme.selectionBorder : "#AAF1F5F9"
                                border.width: isSel ? 2.5 : 1
                                clip: true

                                Canvas {
                                    anchors.fill: parent
                                    onPaint: {
                                        var ctx = getContext("2d"); ctx.reset();
                                        ctx.strokeStyle = "rgba(255,255,255,0.24)"; ctx.lineWidth = 1;
                                        for (var i = -height; i < width + height; i += 6) {
                                            ctx.beginPath(); ctx.moveTo(i, 0); ctx.lineTo(i - height, height); ctx.stroke();
                                        }
                                    }
                                }
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: Math.min(parent.width - 8, 28); height: 22; radius: 4
                                    color: trBlock.isSel ? "#EE0369A1" : "#CC111827"
                                    border.color: trBlock.isSel ? Theme.selectionBorder : "#88FFFFFF"; border.width: 1
                                    OrIcon { name: "transitions"; color: "#FFFFFF"; width: 13; height: 13; anchors.centerIn: parent }
                                }

                                ToolTip.visible: trBodyMouse.containsMouse
                                ToolTip.text: modelData.label + " (" + (modelData.durationTicks / tl.ticksPerSec).toFixed(2) + "s) — click to edit, drag to move"

                                MouseArea {
                                    id: trBodyMouse
                                    anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6
                                    hoverEnabled: true; preventStealing: true
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    cursorShape: Qt.SizeHorCursor
                                    property real pressX: 0
                                    property real origStart: 0
                                    onPressed: function(mouse) {
                                        timelineModel.selectedTransitionId = modelData.id;
                                        if (mouse.button === Qt.RightButton) { trCtxMenu.open(); return; }
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origStart = modelData.startTicks;
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (pressed && !trackLane.modelData.locked) {
                                            trBlock.liveDx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        }
                                    }
                                    onReleased: function(mouse) {
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        trBlock.liveDx = 0;
                                        if (!trackLane.modelData.locked && Math.abs(dx) > 2) {
                                            timelineModel.moveTransition(modelData.id, origStart + Math.round((dx / tl.pps) * tl.ticksPerSec));
                                        }
                                    }
                                    onCanceled: { trBlock.liveDx = 0; }
                                }
                                // Left resize
                                MouseArea {
                                    width: 6; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                                    preventStealing: true
                                    cursorShape: Qt.SizeHorCursor
                                    property real pressX: 0; property real origStart: 0; property real origDur: 0
                                    onPressed: function(mouse) {
                                        timelineModel.selectedTransitionId = modelData.id;
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origStart = modelData.startTicks; origDur = modelData.durationTicks;
                                    }
                                    onPositionChanged: function(mouse) { if (pressed) trBlock.liveLeftDx = mapToItem(tracksCol, mouse.x, 0).x - pressX; }
                                    onReleased: function(mouse) {
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        trBlock.liveLeftDx = 0;
                                        var dt = Math.round((dx / tl.pps) * tl.ticksPerSec);
                                        if (Math.abs(dx) > 2) timelineModel.resizeTransition(modelData.id, Math.max(0, origStart + dt), origDur - dt);
                                    }
                                    onCanceled: { trBlock.liveLeftDx = 0; }
                                }
                                // Right resize
                                MouseArea {
                                    width: 6; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                                    preventStealing: true
                                    cursorShape: Qt.SizeHorCursor
                                    property real pressX: 0; property real origStart: 0; property real origDur: 0
                                    onPressed: function(mouse) {
                                        timelineModel.selectedTransitionId = modelData.id;
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origStart = modelData.startTicks; origDur = modelData.durationTicks;
                                    }
                                    onPositionChanged: function(mouse) { if (pressed) trBlock.liveRightDx = mapToItem(tracksCol, mouse.x, 0).x - pressX; }
                                    onReleased: function(mouse) {
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        trBlock.liveRightDx = 0;
                                        var dt = Math.round((dx / tl.pps) * tl.ticksPerSec);
                                        if (Math.abs(dx) > 2) timelineModel.resizeTransition(modelData.id, origStart, origDur + dt);
                                    }
                                    onCanceled: { trBlock.liveRightDx = 0; }
                                }
                                Menu {
                                    id: trCtxMenu
                                    MenuItem { text: modelData.enabled === false ? "Enable Transition" : "Disable Transition"; onTriggered: timelineModel.toggleTransitionEnabled(modelData.id) }
                                    MenuItem { text: "Replace: Cross Dissolve"; onTriggered: timelineModel.replaceTransition(modelData.id, "cross_dissolve", "Cross Dissolve") }
                                    MenuItem { text: "Replace: Dip to Black"; onTriggered: timelineModel.replaceTransition(modelData.id, "dip_black", "Dip to Black") }
                                    MenuItem { text: "Replace: Zoom In"; onTriggered: timelineModel.replaceTransition(modelData.id, "zoom_in", "Zoom In") }
                                    MenuItem { text: "Replace: Glitch Transition"; onTriggered: timelineModel.replaceTransition(modelData.id, "glitch_transition", "Glitch Transition") }
                                    MenuSeparator {}
                                    MenuItem { text: "Remove Transition"; onTriggered: timelineModel.removeTransition(modelData.id) }
                                }
                            }
                        }
                    }
                }
            }

            // Accept OS file drops onto timeline (inserted at playhead)
            DropArea {
                anchors.fill: parent
                keys: ["text/uri-list"]
                onDropped: function(drop) {
                    if (drop.hasUrls) {
                        var count = mediaManager.importUrls(drop.urls);
                        if (count > 0 && projectModel.mediaItems.length > 0) {
                            var last = projectModel.mediaItems[projectModel.mediaItems.length - 1];
                            mediaManager.addMediaToTimeline(last.id, timelineModel.playheadTicks, "");
                        }
                        drop.acceptProposedAction();
                    }
                }
            }
        }

        // Magnetic snapping indicator line (shown during clip drag/trim near snap targets)
        Rectangle {
            id: snapGuideLine
            readonly property real pxX: tl.ticksToX(tl.snapGuideTicks) - lanesFlick.contentX
            visible: tl.snapGuideTicks >= 0 && pxX >= 0 && pxX <= (tl.width - tl.gutterWidth)
            x: tl.gutterWidth + pxX - 0.75
            y: 0
            width: 1.5
            height: parent.height - 14
            color: Theme.selectionBorder
            z: 24
            Rectangle {
                x: -3; y: 1
                width: 7.5; height: 7.5; radius: 4
                color: Theme.selectionBorder
            }
        }

        // Full-height crisp white Playhead with rounded top pill cap (matches lower-ui-timeline-design.png)
        Item {
            id: playhead
            readonly property real pxX: tl.ticksToX(timelineModel.playheadTicks) - lanesFlick.contentX
            visible: pxX >= -8 && pxX <= (tl.width - tl.gutterWidth + 8)
            x: tl.gutterWidth + pxX
            y: 0
            height: parent.height - 14
            z: 25

            Rectangle {
                x: -5; y: 1
                width: 11; height: 15; radius: 3
                color: "#FFFFFF"
                border.color: "#0A0D12"; border.width: 1
            }
            Rectangle {
                x: -1; y: 15
                width: 2; height: parent.height - 15
                color: "#FFFFFF"
            }
        }
    }
}
