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

    readonly property int headerWidth: 104
    readonly property int coverWidth: 44
    readonly property int gutterWidth: headerWidth + coverWidth
    readonly property int toolbarHeight: 36
    readonly property int rulerHeight: 24
    readonly property real ticksPerSec: 60000.0
    readonly property real pps: timelineModel.pixelsPerSecond
    readonly property real contentWidthPx: Math.max(lanesFlick.width + 200, (timelineModel.durationTicks / ticksPerSec + 6) * pps)

    function ticksToX(ticks) { return (ticks / ticksPerSec) * pps; }
    function xToTicks(px) { return Math.max(0, Math.round((px / pps) * ticksPerSec)); }

    function formatClipHeaderDur(ticks) {
        return timelineModel.formatTicksTimecode(ticks);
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
            spacing: 4

            // Add track button (+)
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: addTrackMenu.open()
                ToolTip.visible: hovered; ToolTip.text: "Add Track"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "plus"; color: Theme.textPrimary; width: 14; height: 14; anchors.centerIn: parent }
                Menu {
                    id: addTrackMenu
                    MenuItem { text: "Add Text Track"; onTriggered: timelineModel.addTrack("text") }
                    MenuItem { text: "Add Overlay/Image Track"; onTriggered: timelineModel.addTrack("image") }
                    MenuItem { text: "Add Video Track"; onTriggered: timelineModel.addTrack("video") }
                    MenuItem { text: "Add Audio Track"; onTriggered: timelineModel.addTrack("audio") }
                }
            }

            // Tool selector dropdown (Select / Razor / Slip / Rate Stretch / Hand)
            ToolButton {
                implicitWidth: 38; implicitHeight: 26
                onClicked: toolMenu.open()
                ToolTip.visible: hovered; ToolTip.text: "Active Tool: " + timelineModel.activeTool.toUpperCase() + " (V/C/H)"
                background: Rectangle { radius: 4; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                contentItem: Row {
                    anchors.centerIn: parent; spacing: 2
                    OrIcon {
                        name: timelineModel.activeTool === "razor" ? "split"
                              : (timelineModel.activeTool === "hand" ? "panelLeft"
                              : (timelineModel.activeTool === "rate" ? "trimRight" : "cursor"))
                        color: Theme.accentHover; width: 13; height: 13
                    }
                    OrIcon { name: "chevronDown"; color: Theme.textMuted; width: 9; height: 9; anchors.verticalCenter: parent.verticalCenter }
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

            Rectangle { width: 1; height: 16; color: Theme.border; Layout.leftMargin: 4; Layout.rightMargin: 4 }

            ToolButton {
                enabled: commandStack.canUndo; implicitWidth: 26; implicitHeight: 26
                onClicked: commandStack.undo()
                ToolTip.visible: hovered; ToolTip.text: "Undo (Ctrl+Z)"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "undo"; color: enabled ? Theme.textPrimary : Theme.textMuted; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                enabled: commandStack.canRedo; implicitWidth: 26; implicitHeight: 26
                onClicked: commandStack.redo()
                ToolTip.visible: hovered; ToolTip.text: "Redo (Ctrl+Y)"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "redo"; color: enabled ? Theme.textPrimary : Theme.textMuted; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: timelineModel.splitClipAtPlayhead("")
                ToolTip.visible: hovered; ToolTip.text: "Split at Playhead (Ctrl+B)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "split"; color: Theme.textPrimary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                enabled: timelineModel.selectedClipId !== ""
                onClicked: timelineModel.trimClipLeft(timelineModel.selectedClipId, timelineModel.playheadTicks)
                ToolTip.visible: hovered; ToolTip.text: "Trim Start to Playhead"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "trimLeft"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                enabled: timelineModel.selectedClipId !== ""
                onClicked: {
                    var c = timelineModel.selectedClip;
                    if (c.id) timelineModel.trimClipRight(c.id, timelineModel.playheadTicks - c.startTicks);
                }
                ToolTip.visible: hovered; ToolTip.text: "Trim End to Playhead"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "trimRight"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                enabled: timelineModel.selectedClipId !== ""
                onClicked: timelineModel.deleteSelectedClip(timelineModel.rippleEnabled)
                ToolTip.visible: hovered; ToolTip.text: "Delete Selected Clip (Del)"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "trash"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: timelineModel.addMarkerAtPlayhead("")
                ToolTip.visible: hovered; ToolTip.text: "Add Marker at Playhead (M)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "marker"; color: Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                enabled: timelineModel.selectedClipId !== ""
                onClicked: timelineModel.addDissolveAtSelectedCut()
                ToolTip.visible: hovered; ToolTip.text: "Add Cross Dissolve at Clip Cut"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "transitions"; color: enabled ? Theme.textSecondary : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                enabled: timelineModel.selectedClipId !== "" && timelineModel.selectedClip.kind === "video"
                onClicked: mediaManager.extractAudioFromSelectedClip()
                ToolTip.visible: hovered; ToolTip.text: "Extract / Detach Audio to Audio Track"
                background: Rectangle { radius: 4; color: parent.hovered && parent.enabled ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "extractAudio"; color: enabled ? Theme.accentHover : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                enabled: timelineModel.selectedClipId !== "" || !aiAnalyzer.busy
                onClicked: aiMenu.open()
                ToolTip.visible: hovered; ToolTip.text: aiAnalyzer.busy ? aiAnalyzer.statusText : "AI Tools (Scene Detect, Silence Detect, Voice Cleanup)"
                background: Rectangle { radius: 4; color: aiAnalyzer.busy ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "wand"; color: aiAnalyzer.busy ? Theme.accentHover : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
                Menu {
                    id: aiMenu
                    MenuItem {
                        text: "Detect Scene Cuts → Markers"
                        enabled: timelineModel.selectedClipId !== ""
                        onTriggered: aiAnalyzer.detectScenesIntoMarkers(timelineModel.selectedClipId, 0.30)
                    }
                    MenuItem {
                        text: "Detect Silence → Markers"
                        enabled: timelineModel.selectedClipId !== ""
                        onTriggered: aiAnalyzer.detectSilenceIntoMarkers(timelineModel.selectedClipId, -35.0, 0.5)
                    }
                    MenuItem {
                        text: "Apply Voice Cleanup Preset"
                        enabled: timelineModel.selectedClipId !== ""
                        onTriggered: aiAnalyzer.applyVoiceCleanupPreset(timelineModel.selectedClipId)
                    }
                }
            }

            Item { Layout.fillWidth: true }

            // Right-side controls matching lower-ui-timeline-design.png
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: audioEngine.toggleVoiceoverRecording()
                ToolTip.visible: hovered
                ToolTip.text: audioEngine.recording
                              ? ("Stop Voiceover (" + audioEngine.recordingDurationSec.toFixed(1) + "s)")
                              : (audioEngine.recordingStatus !== "" ? ("Record Voiceover — " + audioEngine.recordingStatus) : "Record Voiceover to Audio Track")
                background: Rectangle { radius: 4; color: audioEngine.recording ? "#55EF4444" : (parent.hovered ? Theme.bgHover : "transparent"); border.color: audioEngine.recording ? Theme.danger : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "mic"; color: audioEngine.recording ? Theme.danger : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: timelineModel.snappingEnabled = !timelineModel.snappingEnabled
                ToolTip.visible: hovered; ToolTip.text: "Magnetic Snapping"
                background: Rectangle { radius: 4; color: timelineModel.snappingEnabled ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent"); border.color: timelineModel.snappingEnabled ? Theme.accent : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "magnet"; color: timelineModel.snappingEnabled ? Theme.accentHover : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: timelineModel.rippleEnabled = !timelineModel.rippleEnabled
                ToolTip.visible: hovered; ToolTip.text: "Auto-Ripple Delete"
                background: Rectangle { radius: 4; color: timelineModel.rippleEnabled ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent"); border.color: timelineModel.rippleEnabled ? Theme.accent : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "ripple"; color: timelineModel.rippleEnabled ? Theme.accentHover : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: timelineModel.linkEnabled = !timelineModel.linkEnabled
                ToolTip.visible: hovered; ToolTip.text: "Link Audio/Video"
                background: Rectangle { radius: 4; color: timelineModel.linkEnabled ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent"); border.color: timelineModel.linkEnabled ? Theme.accent : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "link"; color: timelineModel.linkEnabled ? Theme.accentHover : Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }

            Rectangle { width: 1; height: 16; color: Theme.border; Layout.leftMargin: 4; Layout.rightMargin: 4 }

            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: timelineModel.pixelsPerSecond = Math.max(20, timelineModel.pixelsPerSecond - 18)
                ToolTip.visible: hovered; ToolTip.text: "Zoom Out"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "zoomOut"; color: Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            Slider {
                id: zoomSlider
                implicitWidth: 96; implicitHeight: 20
                from: 20; to: 320
                value: timelineModel.pixelsPerSecond
                onMoved: timelineModel.pixelsPerSecond = value
                background: Rectangle {
                    x: parent.leftPadding; y: parent.topPadding + parent.availableHeight / 2 - 1.5
                    width: parent.availableWidth; height: 3; radius: 1.5; color: Theme.borderStrong
                    Rectangle { width: parent.parent.visualPosition * parent.width; height: 3; radius: 1.5; color: Theme.accent }
                }
                handle: Rectangle {
                    x: parent.leftPadding + parent.visualPosition * (parent.availableWidth - 11)
                    y: parent.topPadding + parent.availableHeight / 2 - 5.5
                    width: 11; height: 11; radius: 5.5; color: Theme.textPrimary; border.color: Theme.accent; border.width: 1
                }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: timelineModel.pixelsPerSecond = Math.min(320, timelineModel.pixelsPerSecond + 18)
                ToolTip.visible: hovered; ToolTip.text: "Zoom In"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "zoomIn"; color: Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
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
            Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 1; color: Theme.border }
            Rectangle { anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; height: 1; color: Theme.border }
        }

        // Scrollable time ruler synchronized horizontally with lanesFlick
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

                    ctx.strokeStyle = "#2E384B";
                    ctx.lineWidth = 1;
                    ctx.fillStyle = "#94A3B8";
                    ctx.font = "10px Consolas, monospace";

                    for (var s = 0; s <= totalSec; s += secStep) {
                        var sx = Math.round(s * tl.pps) + 0.5;
                        ctx.beginPath(); ctx.moveTo(sx, 8); ctx.lineTo(sx, height); ctx.stroke();

                        var mins = Math.floor(s / 60);
                        var secs = s % 60;
                        var lbl = (mins < 10 ? "0" : "") + mins + ":" + (secs < 10 ? "0" : "") + secs;
                        ctx.fillText(lbl, sx + 4, 15);

                        for (var k = 1; k < subTicks; ++k) {
                            var tx = Math.round((s + (secStep * k) / subTicks) * tl.pps) + 0.5;
                            ctx.beginPath(); ctx.moveTo(tx, height - (k === subTicks / 2 ? 7 : 4)); ctx.lineTo(tx, height); ctx.stroke();
                        }
                    }
                    ctx.fillStyle = "#242D3D";
                    ctx.fillRect(0, height - 1, width, 1);
                }
            }

            // In/Out range bar highlight drawn on ruler
            Rectangle {
                readonly property bool hasIn: timelineModel.inPointTicks >= 0
                readonly property bool hasOut: timelineModel.outPointTicks >= 0
                visible: hasIn && hasOut && timelineModel.outPointTicks > timelineModel.inPointTicks
                x: tl.ticksToX(timelineModel.inPointTicks) - lanesFlick.contentX
                y: 0
                height: 4
                width: Math.max(4, tl.ticksToX(timelineModel.outPointTicks - timelineModel.inPointTicks))
                color: Theme.accentHover
            }

            // Markers drawn on ruler
            Repeater {
                model: timelineModel.markers
                Rectangle {
                    required property var modelData
                    x: tl.ticksToX(modelData.positionTicks) - lanesFlick.contentX - 4
                    y: 2; width: 8; height: 10; radius: 2
                    color: modelData.color || Theme.accentHover
                    ToolTip.visible: mma.containsMouse; ToolTip.text: modelData.label
                    MouseArea { id: mma; anchors.fill: parent; hoverEnabled: true; onClicked: timelineModel.playheadTicks = modelData.positionTicks }
                }
            }

            // Scrub playhead by clicking/dragging anywhere on the ruler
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
            height: parent.height - tl.rulerHeight
            clip: true

            Rectangle { anchors.fill: parent; color: Theme.tlHeaderBg }

            Column {
                y: -lanesFlick.contentY
                width: parent.width
                spacing: 2

                Repeater {
                    model: timelineModel.tracks
                    Rectangle {
                        required property var modelData
                        width: tl.gutterWidth
                        height: modelData.heightPx || 54
                        color: timelineModel.selectedTrackId === modelData.id ? "#192130" : Theme.tlHeaderBg

                        Rectangle { anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; height: 1; color: "#1E2532" }
                        Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 1; color: Theme.border }

                        // Track controls matching lower-ui-timeline-design.png
                        RowLayout {
                            x: 8; width: tl.headerWidth - 12
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 4

                            // Type icon (TI for text, video frame for video/image, note for audio)
                            Item {
                                width: 18; height: 18
                                Label {
                                    visible: modelData.kind === "text" || modelData.kind === "subtitle"
                                    text: "TI"; color: Theme.textSecondary; font.pixelSize: 10; font.weight: Font.Bold
                                    anchors.centerIn: parent
                                }
                                OrIcon {
                                    visible: modelData.kind !== "text" && modelData.kind !== "subtitle"
                                    name: modelData.kind === "audio" ? "audio" : "video"
                                    color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent
                                }
                            }

                            ToolButton {
                                implicitWidth: 18; implicitHeight: 18; padding: 0
                                onClicked: timelineModel.toggleTrackLocked(modelData.id)
                                ToolTip.visible: hovered; ToolTip.text: modelData.locked ? "Unlock Track" : "Lock Track"
                                background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                contentItem: OrIcon { name: modelData.locked ? "lock" : "unlock"; color: modelData.locked ? Theme.warning : Theme.textSecondary; width: 11; height: 11; anchors.centerIn: parent }
                            }
                            ToolButton {
                                visible: modelData.kind !== "audio"
                                implicitWidth: 18; implicitHeight: 18; padding: 0
                                onClicked: timelineModel.toggleTrackVisible(modelData.id)
                                ToolTip.visible: hovered; ToolTip.text: modelData.visible ? "Hide Track" : "Show Track"
                                background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                contentItem: OrIcon { name: modelData.visible ? "eye" : "eyeOff"; color: modelData.visible ? Theme.textSecondary : Theme.warning; width: 11; height: 11; anchors.centerIn: parent }
                            }
                            ToolButton {
                                visible: modelData.kind !== "text" && modelData.kind !== "subtitle"
                                implicitWidth: 18; implicitHeight: 18; padding: 0
                                onClicked: timelineModel.toggleTrackMuted(modelData.id)
                                ToolTip.visible: hovered; ToolTip.text: modelData.muted ? "Unmute Track" : "Mute Track"
                                background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                contentItem: OrIcon { name: modelData.muted ? "mute" : "volume"; color: modelData.muted ? Theme.accentHover : Theme.textSecondary; width: 11; height: 11; anchors.centerIn: parent }
                            }
                            ToolButton {
                                visible: modelData.kind !== "text" && modelData.kind !== "subtitle"
                                implicitWidth: 16; implicitHeight: 18; padding: 0
                                onClicked: trkMenu.open()
                                background: Rectangle { radius: 3; color: parent.hovered ? Theme.bgHover : "transparent" }
                                contentItem: OrIcon { name: "dots"; color: Theme.textSecondary; width: 11; height: 11; anchors.centerIn: parent }
                                Menu {
                                    id: trkMenu
                                    MenuItem { text: modelData.solo ? "Disable Solo" : "Solo Track"; onTriggered: timelineModel.toggleTrackSolo(modelData.id) }
                                    MenuItem { text: modelData.syncLocked ? "Disable Sync Lock" : "Enable Sync Lock"; onTriggered: timelineModel.toggleTrackSyncLocked(modelData.id) }
                                    MenuItem { text: "Remove Track"; onTriggered: timelineModel.removeTrack(modelData.id) }
                                }
                            }
                        }

                        // Dedicated Cover slot on Main Video track (matches lower-ui-timeline-design.png)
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
                                OrIcon { name: "cover"; color: Theme.textSecondary; width: 12; height: 12; anchors.horizontalCenter: parent.horizontalCenter }
                                Label { text: "Cover"; color: Theme.textSecondary; font.pixelSize: 9; anchors.horizontalCenter: parent.horizontalCenter }
                            }
                        }
                    }
                }
            }

            // Accept drops from Media Browser ("orstudio-media") AND external OS files
            DropArea {
                anchors.fill: parent
                keys: ["orstudio-media", "text/uri-list"]
                onDropped: function(drop) {
                    var dropTicks = tl.xToTicks(drop.x);
                    if (drop.keys && drop.keys.indexOf("orstudio-media") >= 0 && drop.text !== "") {
                        mediaManager.addMediaToTimeline(drop.text, dropTicks, "");
                        drop.acceptProposedAction();
                    } else if (drop.hasUrls) {
                        var count = mediaManager.importUrls(drop.urls);
                        if (count > 0 && projectModel.mediaItems.length > 0) {
                            var last = projectModel.mediaItems[projectModel.mediaItems.length - 1];
                            mediaManager.addMediaToTimeline(last.id, dropTicks, "");
                        }
                        drop.acceptProposedAction();
                    }
                }
            }
        }

        // Scrollable horizontal + vertical track lanes
        Flickable {
            id: lanesFlick
            x: tl.gutterWidth; y: tl.rulerHeight
            width: parent.width - tl.gutterWidth
            height: parent.height - tl.rulerHeight
            contentWidth: tl.contentWidthPx
            contentHeight: tracksCol.implicitHeight + 24
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded; height: 8 }
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 8 }

            // Click empty lane area to scrub playhead
            MouseArea {
                width: lanesFlick.contentWidth
                height: Math.max(lanesFlick.height, tracksCol.implicitHeight)
                onClicked: function(mouse) {
                    timelineModel.selectedClipId = "";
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
                        height: modelData.heightPx || 54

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
                                readonly property bool isAudio: modelData.kind === "audio"
                                readonly property string clipThumbPath: modelData.thumbnailPath || ""
                                readonly property var clipFrames: modelData.filmstripFrames || []
                                x: tl.ticksToX(modelData.startTicks)
                                y: 2
                                width: Math.max(24, tl.ticksToX(modelData.durationTicks))
                                height: trackLane.height - 4
                                z: isSelected ? 4 : 2

                                // Clip visual body matching lower-ui-timeline-design.png
                                Rectangle {
                                    anchors.fill: parent
                                    radius: 4
                                    clip: true
                                    color: clipItem.isText ? Theme.clipTextBg
                                           : (clipItem.isAudio ? Theme.clipAudioBody : Theme.clipVideoBody)
                                    border.color: clipItem.isSelected ? Theme.accentHover
                                                  : (clipItem.isText ? Theme.clipTextBorder : (clipItem.isAudio ? "#265382" : "#157C8F"))
                                    border.width: clipItem.isSelected ? 2 : 1

                                    // TEXT CLIP layout
                                    RowLayout {
                                        visible: clipItem.isText
                                        anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6; spacing: 5
                                        OrIcon { name: "list"; color: "#F7D9CD"; width: 11; height: 11 }
                                        Label {
                                            text: modelData.textContent || modelData.name
                                            color: "#FFF7F4"; font.pixelSize: 10; font.weight: Font.Medium
                                            elide: Text.ElideRight; Layout.fillWidth: true
                                        }
                                    }

                                    // VIDEO / IMAGE CLIP layout (teal header + filmstrip tiles!)
                                    Column {
                                        visible: !clipItem.isText && !clipItem.isAudio
                                        anchors.fill: parent
                                        Rectangle {
                                            width: parent.width; height: 15
                                            color: Theme.clipVideoHeader
                                            readonly property real transLeftInset: {
                                                var trs = trackLane.modelData.transitions || [];
                                                var best = 0;
                                                for (var ti = 0; ti < trs.length; ++ti) {
                                                    var tr = trs[ti];
                                                    if (tr.startTicks <= modelData.startTicks && (tr.startTicks + tr.durationTicks) > modelData.startTicks) {
                                                        var px = tl.ticksToX((tr.startTicks + tr.durationTicks) - modelData.startTicks);
                                                        if (px > best) best = px;
                                                    }
                                                }
                                                return best > 0 ? (best + 6) : 5;
                                            }
                                            Label {
                                                anchors.verticalCenter: parent.verticalCenter
                                                anchors.left: parent.left; anchors.leftMargin: parent.transLeftInset
                                                anchors.right: parent.right; anchors.rightMargin: 4
                                                text: modelData.name + "  " + tl.formatClipHeaderDur(modelData.durationTicks)
                                                color: "#E2F5F8"; font.pixelSize: 9; font.weight: Font.Medium
                                                elide: Text.ElideRight
                                            }
                                        }
                                        Item {
                                            width: parent.width; height: parent.height - 15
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
                                                        Rectangle {
                                                            visible: parent.frameSrc === ""
                                                            anchors.fill: parent; anchors.margins: 3
                                                            color: "#12424E"; radius: 2
                                                            Label { anchors.centerIn: parent; text: "FRAME"; color: "#3A7B8A"; font.pixelSize: 7; font.letterSpacing: 0.6 }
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
                                            width: parent.width; height: 15
                                            color: Theme.clipAudioHeader
                                            Label {
                                                anchors.verticalCenter: parent.verticalCenter
                                                anchors.left: parent.left; anchors.leftMargin: 5
                                                text: modelData.name
                                                color: "#DCEBFF"; font.pixelSize: 9; font.weight: Font.Medium
                                            }
                                        }
                                        Canvas {
                                            width: parent.width; height: parent.height - 15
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
                                                // Fade-in / Fade-out diagonal lines
                                                ctx.strokeStyle = "#CBD5E1";
                                                ctx.lineWidth = 1.2;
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
                                        // Keyframe diamond markers along bottom edge of clip
                                        Repeater {
                                            model: modelData.keyframes || []
                                            Rectangle {
                                                required property var modelData
                                                width: 6; height: 6; rotation: 45
                                                x: Math.max(2, Math.min(clipItem.width - 8, tl.ticksToX(modelData.timeTicks) - 3))
                                                y: clipItem.height - 9
                                                color: "#FBBF24"; border.color: "#0B0E14"; border.width: 1
                                                z: 8
                                            }
                                        }
                                    }
                                }

                                // Drag clip body to move / slip / razor-split / multi-select + right-click context menu
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6; anchors.rightMargin: 6
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    cursorShape: timelineModel.activeTool === "razor" ? Qt.SplitHCursor
                                                 : (timelineModel.activeTool === "hand" ? Qt.OpenHandCursor
                                                 : (timelineModel.activeTool === "slip" ? Qt.SizeHorCursor : Qt.OpenHandCursor))
                                    property real pressX: 0
                                    property real origStart: 0
                                    property real origContentX: 0
                                    onPressed: function(mouse) {
                                        if (mouse.button === Qt.RightButton) {
                                            if (!timelineModel.isClipSelected(modelData.id)) {
                                                timelineModel.selectClip(modelData.id, false);
                                            }
                                            clipCtxMenu.open();
                                            return;
                                        }
                                        if (timelineModel.activeTool === "razor") {
                                            var splitTicks = tl.xToTicks(mapToItem(tracksCol, mouse.x, 0).x);
                                            timelineModel.splitClipAtTicks(modelData.id, splitTicks);
                                            return;
                                        }
                                        if (timelineModel.activeTool === "hand") {
                                            pressX = mouse.x;
                                            origContentX = lanesFlick.contentX;
                                            cursorShape = Qt.ClosedHandCursor;
                                            return;
                                        }
                                        var additive = (mouse.modifiers & Qt.ShiftModifier) || (mouse.modifiers & Qt.ControlModifier);
                                        timelineModel.selectClip(modelData.id, additive);
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origStart = modelData.startTicks;
                                        cursorShape = Qt.ClosedHandCursor;
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (pressed && timelineModel.activeTool === "hand") {
                                            lanesFlick.contentX = Math.max(0, Math.min(lanesFlick.contentWidth - lanesFlick.width, origContentX - (mouse.x - pressX)));
                                        }
                                    }
                                    onReleased: function(mouse) {
                                        if (mouse.button === Qt.RightButton || timelineModel.activeTool === "razor") return;
                                        cursorShape = Qt.OpenHandCursor;
                                        if (timelineModel.activeTool === "hand" || trackLane.modelData.locked) return;
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        if (Math.abs(dx) > 3) {
                                            var dt = Math.round((dx / tl.pps) * tl.ticksPerSec);
                                            if (timelineModel.activeTool === "slip") {
                                                timelineModel.slipClip(modelData.id, -dt);
                                            } else {
                                                timelineModel.moveClip(modelData.id, origStart + dt, true);
                                            }
                                        }
                                    }
                                }

                                Menu {
                                    id: clipCtxMenu
                                    MenuItem { text: "Split at Playhead (Ctrl+B)"; onTriggered: timelineModel.splitClipAtPlayhead(modelData.id) }
                                    MenuItem { text: "Duplicate Clip (Ctrl+D)"; onTriggered: timelineModel.duplicateSelectedClips() }
                                    MenuItem {
                                        visible: modelData.kind === "video"
                                        height: visible ? implicitHeight : 0
                                        text: "Extract / Detach Audio"
                                        onTriggered: {
                                            timelineModel.selectedClipId = modelData.id;
                                            mediaManager.extractAudioFromSelectedClip();
                                        }
                                    }
                                    MenuItem { text: "Add Cross Dissolve"; onTriggered: { timelineModel.selectedClipId = modelData.id; timelineModel.addDissolveAtSelectedCut(); } }
                                    MenuSeparator {}
                                    MenuItem {
                                        visible: timelineModel.selectedClipIds.length >= 2
                                        height: visible ? implicitHeight : 0
                                        text: "Group Selected (Ctrl+G)"
                                        onTriggered: timelineModel.groupSelectedClips()
                                    }
                                    MenuItem {
                                        visible: (modelData.groupId || "") !== ""
                                        height: visible ? implicitHeight : 0
                                        text: "Ungroup (Ctrl+Shift+G)"
                                        onTriggered: timelineModel.ungroupSelectedClips()
                                    }
                                    MenuItem {
                                        visible: (modelData.linkedClipId || "") !== ""
                                        height: visible ? implicitHeight : 0
                                        text: "Unlink Audio/Video"
                                        onTriggered: timelineModel.unlinkClip(modelData.id)
                                    }
                                    MenuItem {
                                        visible: modelData.isCompound !== true
                                        height: visible ? implicitHeight : 0
                                        text: "Create Compound Clip"
                                        onTriggered: timelineModel.createCompoundClipFromSelection("Compound Clip")
                                    }
                                    MenuItem {
                                        visible: modelData.isCompound === true
                                        height: visible ? implicitHeight : 0
                                        text: "Expand Compound Clip"
                                        onTriggered: timelineModel.expandCompoundClip(modelData.id)
                                    }
                                    MenuSeparator {}
                                    MenuItem { text: "Delete Clip (Del)"; onTriggered: timelineModel.deleteSelectedClip(false) }
                                    MenuItem { text: "Ripple Delete"; onTriggered: timelineModel.deleteSelectedClip(true) }
                                }

                                // Left trim edge handle
                                MouseArea {
                                    width: 6; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                                    cursorShape: Qt.SizeHorCursor
                                    property real pressX: 0
                                    property real origStart: 0
                                    onPressed: function(mouse) {
                                        timelineModel.selectedClipId = modelData.id;
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origStart = modelData.startTicks;
                                    }
                                    onReleased: function(mouse) {
                                        if (trackLane.modelData.locked) return;
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        if (Math.abs(dx) > 2) timelineModel.trimClipLeft(modelData.id, origStart + Math.round((dx / tl.pps) * tl.ticksPerSec));
                                    }
                                }
                                // Right trim edge handle
                                MouseArea {
                                    width: 6; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                                    cursorShape: Qt.SizeHorCursor
                                    property real pressX: 0
                                    property real origDur: 0
                                    onPressed: function(mouse) {
                                        timelineModel.selectedClipId = modelData.id;
                                        pressX = mapToItem(tracksCol, mouse.x, 0).x;
                                        origDur = modelData.durationTicks;
                                    }
                                    onReleased: function(mouse) {
                                        if (trackLane.modelData.locked) return;
                                        var dx = mapToItem(tracksCol, mouse.x, 0).x - pressX;
                                        if (Math.abs(dx) > 2) {
                                            var nextDur = origDur + Math.round((dx / tl.pps) * tl.ticksPerSec);
                                            if (timelineModel.activeTool === "rate") {
                                                timelineModel.rateStretchClip(modelData.id, nextDur);
                                            } else {
                                                timelineModel.trimClipRight(modelData.id, nextDur);
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Frosted hatched transition blocks straddling clip cuts (matches lower-ui-timeline-design.png)
                        Repeater {
                            model: modelData.transitions
                            Rectangle {
                                required property var modelData
                                x: tl.ticksToX(modelData.startTicks)
                                y: 2
                                width: Math.max(28, tl.ticksToX(modelData.durationTicks))
                                height: trackLane.height - 4
                                z: 6
                                radius: 3
                                color: "#44CBD5E1"
                                border.color: "#99F1F5F9"
                                border.width: 1
                                clip: true
                                Canvas {
                                    anchors.fill: parent
                                    onPaint: {
                                        var ctx = getContext("2d");
                                        ctx.reset();
                                        ctx.strokeStyle = "rgba(255,255,255,0.22)";
                                        ctx.lineWidth = 1;
                                        for (var i = -height; i < width + height; i += 6) {
                                            ctx.beginPath(); ctx.moveTo(i, 0); ctx.lineTo(i - height, height); ctx.stroke();
                                        }
                                    }
                                }
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 22; height: 18; radius: 4; color: "#CC111827"; border.color: "#88FFFFFF"; border.width: 1
                                    OrIcon { name: "transitions"; color: "#FFFFFF"; width: 12; height: 12; anchors.centerIn: parent }
                                }
                            }
                        }
                    }
                }
            }

            // Accept drops from Media Browser ("orstudio-media") AND external OS files
            DropArea {
                anchors.fill: parent
                keys: ["orstudio-media", "text/uri-list"]
                onDropped: function(drop) {
                    var dropTicks = tl.xToTicks(drop.x);
                    if (drop.keys && drop.keys.indexOf("orstudio-media") >= 0 && drop.text !== "") {
                        mediaManager.addMediaToTimeline(drop.text, dropTicks, "");
                        drop.acceptProposedAction();
                    } else if (drop.hasUrls) {
                        var count = mediaManager.importUrls(drop.urls);
                        if (count > 0 && projectModel.mediaItems.length > 0) {
                            var last = projectModel.mediaItems[projectModel.mediaItems.length - 1];
                            mediaManager.addMediaToTimeline(last.id, dropTicks, "");
                        }
                        drop.acceptProposedAction();
                    }
                }
            }
        }

        // Full-height crisp white Playhead with rounded top pill cap (matches lower-ui-timeline-design.png!)
        Item {
            id: playhead
            readonly property real pxX: tl.ticksToX(timelineModel.playheadTicks) - lanesFlick.contentX
            visible: pxX >= -8 && pxX <= (tl.width - tl.gutterWidth + 8)
            x: tl.gutterWidth + pxX
            y: 0
            height: parent.height
            z: 20

            Rectangle {
                x: -4; y: 1
                width: 9; height: 14; radius: 3
                color: "#FFFFFF"
                border.color: "#0A0D12"; border.width: 1
            }
            Rectangle {
                x: -0.75; y: 14
                width: 1.5; height: parent.height - 14
                color: "#FFFFFF"
            }
        }
    }
}
