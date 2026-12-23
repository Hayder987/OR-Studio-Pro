import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia

Rectangle {
    id: monitor
    color: Theme.bgRoot
    clip: true

    signal toggleMaximize()

    property bool showGuides: false
    property bool cropHandlesVisible: true
    property bool isMaximized: false
    property bool beforeAfterSplit: false
    property real splitPosition: 0.5
    property real dragDx: 0
    property real dragDy: 0
    property int pendingVideoSeekMs: -1
    property int pendingAudioSeekMs: -1
    readonly property var activeVideo: playbackController.activeVideoClip
    readonly property var activeVisualsBelow: playbackController.activeVisualBelowVideo
    readonly property var activeVisualsAbove: playbackController.activeVisualAboveVideo
    readonly property var activeTexts: playbackController.activeTextLayers
    readonly property var activeAudios: playbackController.activeAudioLayers
    readonly property bool isVideoActive: activeVideo && activeVideo.id !== undefined && activeVideo.kind === "video"

    function fileUrlFromPath(p) {
        if (!p || p === "") return "";
        return "file:///" + p.replace(/\\/g, "/");
    }

    function syncMediaPlayers() {
        // Video player follows active video clip during live playback
        if (monitor.isVideoActive && playbackController.playing) {
            var vUrl = fileUrlFromPath(activeVideo.playbackPath || activeVideo.sourcePath || "");
            var targetMs = activeVideo.sourcePositionMs || 0;
            if (videoPlayer.source.toString() !== vUrl) {
                monitor.pendingVideoSeekMs = targetMs;
                videoPlayer.source = vUrl;
            } else if (videoPlayer.mediaStatus === MediaPlayer.LoadedMedia || videoPlayer.mediaStatus === MediaPlayer.BufferedMedia) {
                if (Math.abs(videoPlayer.position - targetMs) > 350) {
                    videoPlayer.position = targetMs;
                }
            } else {
                monitor.pendingVideoSeekMs = targetMs;
            }
            videoPlayer.playbackRate = playbackController.playbackSpeed * (activeVideo.speed || 1.0);
            if (videoPlayer.playbackState !== MediaPlayer.PlayingState) {
                videoPlayer.play();
            }
        } else if (videoPlayer.playbackState === MediaPlayer.PlayingState) {
            videoPlayer.pause();
        }

        // Audio player follows first active unmuted audio track clip during live playback
        if (activeAudios && activeAudios.length > 0 && playbackController.playing) {
            var aClip = activeAudios[0];
            var aUrl = fileUrlFromPath(aClip.playbackPath || aClip.sourcePath || "");
            var aTargetMs = aClip.sourcePositionMs || 0;
            if (audioPlayer.source.toString() !== aUrl) {
                monitor.pendingAudioSeekMs = aTargetMs;
                audioPlayer.source = aUrl;
            } else if (audioPlayer.mediaStatus === MediaPlayer.LoadedMedia || audioPlayer.mediaStatus === MediaPlayer.BufferedMedia) {
                if (Math.abs(audioPlayer.position - aTargetMs) > 350) {
                    audioPlayer.position = aTargetMs;
                }
            } else {
                monitor.pendingAudioSeekMs = aTargetMs;
            }
            audioPlayer.playbackRate = playbackController.playbackSpeed * (aClip.speed || 1.0);
            if (audioPlayer.playbackState !== MediaPlayer.PlayingState) {
                audioPlayer.play();
            }
        } else if (audioPlayer.playbackState === MediaPlayer.PlayingState) {
            audioPlayer.pause();
        }
    }

    Connections {
        target: playbackController
        function onFrameChanged() { monitor.syncMediaPlayers(); }
        function onPlaybackSyncTick() { monitor.syncMediaPlayers(); }
        function onStateChanged() { monitor.syncMediaPlayers(); }
    }

    AudioOutput {
        id: videoAudioOut
        muted: playbackController.muted || !monitor.isVideoActive
        volume: monitor.isVideoActive ? Math.min(1.0, (monitor.activeVideo.effectiveGain || 0.0)) : 0.0
    }
    MediaPlayer {
        id: videoPlayer
        audioOutput: videoAudioOut
        videoOutput: videoOutputItem
        onMediaStatusChanged: {
            if ((mediaStatus === MediaPlayer.LoadedMedia || mediaStatus === MediaPlayer.BufferedMedia)
                    && monitor.pendingVideoSeekMs >= 0) {
                videoPlayer.position = monitor.pendingVideoSeekMs;
                monitor.pendingVideoSeekMs = -1;
            }
        }
    }

    AudioOutput {
        id: trackAudioOut
        muted: playbackController.muted
        volume: (monitor.activeAudios && monitor.activeAudios.length > 0)
                ? Math.min(1.0, (monitor.activeAudios[0].effectiveGain || 0.0)) : 0.0
    }
    MediaPlayer {
        id: audioPlayer
        audioOutput: trackAudioOut
        onMediaStatusChanged: {
            if ((mediaStatus === MediaPlayer.LoadedMedia || mediaStatus === MediaPlayer.BufferedMedia)
                    && monitor.pendingAudioSeekMs >= 0) {
                audioPlayer.position = monitor.pendingAudioSeekMs;
                monitor.pendingAudioSeekMs = -1;
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        // Monitor Header bar matching upper-ui.png
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                radius: 4; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1
                implicitWidth: progLbl.implicitWidth + 14; implicitHeight: 22
                Label { id: progLbl; anchors.centerIn: parent; text: "PROGRAM"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.6 }
            }

            Rectangle { width: 6; height: 6; radius: 3; color: playbackController.playing ? Theme.accentHover : Theme.success }
            Label {
                text: renderCaps.backendName + " · " + renderCaps.adapterName
                      + (playbackController.playing && playbackController.currentFps > 0 ? (" · " + playbackController.currentFps.toFixed(1) + " fps") : "")
                color: Theme.textSecondary
                font.pixelSize: 10
                elide: Text.ElideRight
                Layout.maximumWidth: 320
            }

            Item { Layout.fillWidth: true }

            // Preview quality selector: Full | 1/2 | 1/4
            Rectangle {
                radius: Theme.radiusSm; color: Theme.bgPanel; border.color: Theme.border; border.width: 1
                implicitHeight: 26; implicitWidth: resRow.implicitWidth + 4
                Row {
                    id: resRow; anchors.centerIn: parent; spacing: 2
                    Repeater {
                        model: ["Full", "1/2", "1/4"]
                        Button {
                            required property string modelData
                            readonly property bool active: playbackController.previewRes === modelData
                            implicitHeight: 20; leftPadding: 7; rightPadding: 7
                            onClicked: playbackController.previewRes = modelData
                            background: Rectangle { radius: 3; color: parent.active ? Theme.bgRaised : "transparent" }
                            contentItem: Label { text: modelData; font.pixelSize: 10; color: parent.active ? Theme.textPrimary : Theme.textMuted; font.weight: parent.active ? Font.DemiBold : Font.Normal }
                        }
                    }
                }
            }

            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                ToolTip.visible: hovered; ToolTip.text: "Toggle Before / After color split"
                onClicked: monitor.beforeAfterSplit = !monitor.beforeAfterSplit
                background: Rectangle { radius: 4; color: monitor.beforeAfterSplit ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "split"; color: monitor.beforeAfterSplit ? Theme.accentHover : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                ToolTip.visible: hovered; ToolTip.text: "Toggle safe-area guides"
                onClicked: monitor.showGuides = !monitor.showGuides
                background: Rectangle { radius: 4; color: monitor.showGuides ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "eye"; color: monitor.showGuides ? Theme.accentHover : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                ToolTip.visible: hovered; ToolTip.text: "Toggle transform handles"
                onClicked: monitor.cropHandlesVisible = !monitor.cropHandlesVisible
                background: Rectangle { radius: 4; color: monitor.cropHandlesVisible ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "crop"; color: monitor.cropHandlesVisible ? Theme.accentHover : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                ToolTip.visible: hovered; ToolTip.text: "Loop Playback (In/Out or Timeline)"
                onClicked: playbackController.looping = !playbackController.looping
                background: Rectangle { radius: 4; color: playbackController.looping ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "ripple"; color: playbackController.looping ? Theme.accentHover : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                ToolTip.visible: hovered; ToolTip.text: monitor.isMaximized ? "Restore Workspace" : "Expand Program Monitor"
                onClicked: monitor.toggleMaximize()
                background: Rectangle { radius: 4; color: monitor.isMaximized ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "fullscreen"; color: monitor.isMaximized ? Theme.accentHover : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
        }

        // Viewport frame
        Item {
            id: viewportArea
            Layout.fillWidth: true
            Layout.fillHeight: true

            readonly property real targetAspect: projectModel.aspectRatio === "9:16" ? (9.0 / 16.0) : (16.0 / 9.0)
            readonly property real fitWidth: Math.min(width - 16, (height - 8) * targetAspect)
            readonly property real fitHeight: fitWidth / targetAspect

            Rectangle {
                id: canvasFrame
                anchors.centerIn: parent
                width: Math.max(120, viewportArea.fitWidth)
                height: Math.max(80, viewportArea.fitHeight)
                color: "#05070B"
                border.color: timelineModel.selectedClipId !== "" ? Theme.accent : Theme.borderStrong
                border.width: 1
                clip: true

                readonly property bool hasVisuals: (monitor.activeVisualsBelow && monitor.activeVisualsBelow.length > 0)
                                                   || monitor.isVideoActive
                                                   || (monitor.activeVisualsAbove && monitor.activeVisualsAbove.length > 0)

                // Visual layers below the primary video clip
                Repeater {
                    model: monitor.activeVisualsBelow
                    Item {
                        required property var modelData
                        anchors.fill: parent
                        opacity: modelData.evalOpacity !== undefined ? modelData.evalOpacity : 1.0
                        transform: [
                            Translate {
                                x: (modelData.evalPosX || 0) * (canvasFrame.width / Math.max(1, projectModel.width))
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDx : 0)
                                y: (modelData.evalPosY || 0) * (canvasFrame.height / Math.max(1, projectModel.height))
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDy : 0)
                            },
                            Scale {
                                origin.x: canvasFrame.width / 2
                                origin.y: canvasFrame.height / 2
                                xScale: modelData.evalScale !== undefined ? modelData.evalScale : 1.0
                                yScale: modelData.evalScale !== undefined ? modelData.evalScale : 1.0
                            },
                            Rotation {
                                origin.x: canvasFrame.width / 2
                                origin.y: canvasFrame.height / 2
                                angle: modelData.evalRotation || 0
                            }
                        ]

                        Image {
                            anchors.fill: parent
                            visible: modelData.kind === "image" && (modelData.playbackPath || modelData.sourcePath || "") !== ""
                            source: (modelData.kind === "image")
                                    ? monitor.fileUrlFromPath((modelData.thumbnailPath && modelData.sourcePath.toLowerCase().endsWith(".avif")) ? modelData.thumbnailPath : (modelData.playbackPath || modelData.sourcePath))
                                    : ""
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                    }
                }

                // Transformed primary video layer (live VideoOutput when playing, D3D11-graded FFmpeg frame when paused)
                Item {
                    anchors.fill: parent
                    visible: monitor.isVideoActive
                    opacity: monitor.isVideoActive ? (monitor.activeVideo.evalOpacity !== undefined ? monitor.activeVideo.evalOpacity : 1.0) : 1.0
                    transform: [
                        Translate {
                            x: ((monitor.isVideoActive ? (monitor.activeVideo.evalPosX || 0) : 0) * (canvasFrame.width / Math.max(1, projectModel.width)))
                               + ((monitor.isVideoActive && monitor.activeVideo.id === timelineModel.selectedClipId) ? monitor.dragDx : 0)
                            y: ((monitor.isVideoActive ? (monitor.activeVideo.evalPosY || 0) : 0) * (canvasFrame.height / Math.max(1, projectModel.height)))
                               + ((monitor.isVideoActive && monitor.activeVideo.id === timelineModel.selectedClipId) ? monitor.dragDy : 0)
                        },
                        Scale {
                            origin.x: canvasFrame.width / 2
                            origin.y: canvasFrame.height / 2
                            xScale: monitor.isVideoActive && monitor.activeVideo.evalScale !== undefined ? monitor.activeVideo.evalScale : 1.0
                            yScale: monitor.isVideoActive && monitor.activeVideo.evalScale !== undefined ? monitor.activeVideo.evalScale : 1.0
                        },
                        Rotation {
                            origin.x: canvasFrame.width / 2
                            origin.y: canvasFrame.height / 2
                            angle: monitor.isVideoActive ? (monitor.activeVideo.evalRotation || 0) : 0
                        }
                    ]

                    Image {
                        id: scrubImg
                        anchors.fill: parent
                        visible: !playbackController.playing && playbackController.scrubFramePath !== ""
                        source: playbackController.scrubFramePath !== "" ? monitor.fileUrlFromPath(playbackController.scrubFramePath) : ""
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: false
                    }

                    // Before/After ungraded left half when split comparison is enabled
                    Item {
                        visible: monitor.beforeAfterSplit && !playbackController.playing && playbackController.rawFramePath !== ""
                        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                        width: parent.width * monitor.splitPosition
                        clip: true
                        Image {
                            width: canvasFrame.width; height: canvasFrame.height
                            source: playbackController.rawFramePath !== "" ? monitor.fileUrlFromPath(playbackController.rawFramePath) : ""
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            cache: false
                        }
                        Label {
                            anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 8
                            text: "BEFORE"; color: "#FFFFFF"; font.pixelSize: 9; font.weight: Font.Bold
                        }
                    }
                    Rectangle {
                        visible: monitor.beforeAfterSplit && !playbackController.playing
                        x: parent.width * monitor.splitPosition - 1
                        anchors.top: parent.top; anchors.bottom: parent.bottom
                        width: 2; color: Theme.accentHover
                    }

                    VideoOutput {
                        id: videoOutputItem
                        anchors.fill: parent
                        visible: playbackController.playing
                        fillMode: VideoOutput.PreserveAspectFit
                    }
                }

                // Overlay visual layers above the primary video clip (e.g., PiP, logos, images)
                Repeater {
                    model: monitor.activeVisualsAbove
                    Item {
                        required property var modelData
                        anchors.fill: parent
                        opacity: modelData.evalOpacity !== undefined ? modelData.evalOpacity : 1.0
                        transform: [
                            Translate {
                                x: (modelData.evalPosX || 0) * (canvasFrame.width / Math.max(1, projectModel.width))
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDx : 0)
                                y: (modelData.evalPosY || 0) * (canvasFrame.height / Math.max(1, projectModel.height))
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDy : 0)
                            },
                            Scale {
                                origin.x: canvasFrame.width / 2
                                origin.y: canvasFrame.height / 2
                                xScale: modelData.evalScale !== undefined ? modelData.evalScale : 1.0
                                yScale: modelData.evalScale !== undefined ? modelData.evalScale : 1.0
                            },
                            Rotation {
                                origin.x: canvasFrame.width / 2
                                origin.y: canvasFrame.height / 2
                                angle: modelData.evalRotation || 0
                            }
                        ]

                        Image {
                            anchors.fill: parent
                            visible: modelData.kind === "image" && (modelData.playbackPath || modelData.sourcePath || "") !== ""
                            source: (modelData.kind === "image")
                                    ? monitor.fileUrlFromPath((modelData.thumbnailPath && modelData.sourcePath.toLowerCase().endsWith(".avif")) ? modelData.thumbnailPath : (modelData.playbackPath || modelData.sourcePath))
                                    : ""
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                    }
                }

                // Empty state when playhead is over no visual layer
                Column {
                    anchors.centerIn: parent
                    spacing: 6
                    visible: !canvasFrame.hasVisuals
                    OrIcon { name: "video"; color: "#334155"; width: 40; height: 40; anchors.horizontalCenter: parent.horizontalCenter }
                    Label { text: "No clip under playhead"; color: Theme.textPrimary; font.pixelSize: 13; font.weight: Font.Medium; anchors.horizontalCenter: parent.horizontalCenter }
                    Label { text: "Import media or move the playhead over a clip"; color: Theme.textMuted; font.pixelSize: 10; anchors.horizontalCenter: parent.horizontalCenter }
                }

                // Layered text / subtitle overlays (UTF-8 incl. Bengali supported natively by Qt DirectWrite)
                Repeater {
                    model: monitor.activeTexts
                    Label {
                        required property var modelData
                        required property int index
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: parent.height * (0.09 + index * 0.09)
                        text: {
                            var raw = modelData.textContent || modelData.name || "";
                            return modelData.textVertical ? raw.split("").join("\n") : raw;
                        }
                        horizontalAlignment: Text.AlignHCenter
                        opacity: modelData.evalOpacity !== undefined ? modelData.evalOpacity : 1.0
                        color: modelData.textColor || "#FFFFFF"
                        font.pixelSize: Math.max(12, Math.round((modelData.textFontSize || 48) * (canvasFrame.height / Math.max(1, projectModel.height)) * 1.15))
                        font.weight: Font.Bold
                        style: Text.Outline
                        styleColor: modelData.textStrokeColor || "#DD000000"
                    }
                }

                // Drag on canvas to reposition selected clip (posX / posY)
                MouseArea {
                    anchors.fill: parent
                    enabled: monitor.cropHandlesVisible && timelineModel.selectedClipId !== ""
                    cursorShape: Qt.SizeAllCursor
                    property real startX: 0
                    property real startY: 0
                    property real origPosX: 0
                    property real origPosY: 0
                    onPressed: function(mouse) {
                        startX = mouse.x; startY = mouse.y;
                        origPosX = timelineModel.selectedClip.posX || 0;
                        origPosY = timelineModel.selectedClip.posY || 0;
                        monitor.dragDx = 0;
                        monitor.dragDy = 0;
                    }
                    onPositionChanged: function(mouse) {
                        if (pressed) {
                            monitor.dragDx = mouse.x - startX;
                            monitor.dragDy = mouse.y - startY;
                        }
                    }
                    onReleased: function(mouse) {
                        var dx = mouse.x - startX;
                        var dy = mouse.y - startY;
                        monitor.dragDx = 0;
                        monitor.dragDy = 0;
                        if (Math.abs(dx) > 3 || Math.abs(dy) > 3) {
                            var sx = projectModel.width / Math.max(1, canvasFrame.width);
                            var sy = projectModel.height / Math.max(1, canvasFrame.height);
                            timelineModel.updateClipProperty(timelineModel.selectedClipId, "posX", Math.round(origPosX + dx * sx));
                            timelineModel.updateClipProperty(timelineModel.selectedClipId, "posY", Math.round(origPosY + dy * sy));
                        }
                    }
                }

                // Top-left & top-center monitor pills (matching upper-ui.png)
                Rectangle {
                    visible: canvasFrame.hasVisuals
                    anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 8
                    radius: 10; color: "#BB0A0D12"
                    implicitWidth: leftPillLbl.implicitWidth + 14; implicitHeight: 20
                    Label {
                        id: leftPillLbl; anchors.centerIn: parent
                        text: "● " + (monitor.activeVideo && monitor.activeVideo.kind ? monitor.activeVideo.kind.toUpperCase() : "VIDEO") + " · " + timelineModel.playheadTimecode
                        color: Theme.accentHover; font.pixelSize: 9; font.weight: Font.DemiBold; font.family: Theme.fontMono
                    }
                }
                Rectangle {
                    visible: canvasFrame.hasVisuals
                    anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; anchors.margins: 8
                    radius: 10; color: "#BB0A0D12"
                    implicitWidth: midPillLbl.implicitWidth + 16; implicitHeight: 20
                    Label {
                        id: midPillLbl; anchors.centerIn: parent
                        text: monitor.activeVideo && monitor.activeVideo.name
                              ? (monitor.activeVideo.name + " · " + Math.round((monitor.activeVideo.evalScale || 1) * 100) + "% · " + Math.round(monitor.activeVideo.evalRotation || 0) + "°") : ""
                        color: Theme.textPrimary; font.pixelSize: 9; font.weight: Font.DemiBold
                    }
                }

                // Safe-area guides
                Rectangle { visible: monitor.showGuides; anchors.centerIn: parent; width: parent.width * 0.9; height: parent.height * 0.9; color: "transparent"; border.color: "#5538BDF8"; border.width: 1 }
                Rectangle { visible: monitor.showGuides; anchors.centerIn: parent; width: parent.width * 0.8; height: parent.height * 0.8; color: "transparent"; border.color: "#3338BDF8"; border.width: 1 }

                // Corner selection handles matching upper-ui.png
                Repeater {
                    model: (monitor.cropHandlesVisible && timelineModel.selectedClipId !== "") ? 4 : 0
                    Rectangle {
                        width: 7; height: 7; radius: 1
                        color: Theme.textPrimary; border.color: Theme.accent; border.width: 1
                        x: (index % 2 === 0) ? 0 : canvasFrame.width - 7
                        y: (index < 2) ? 0 : canvasFrame.height - 7
                    }
                }
            }
        }

        // Thin scrubber bar directly under preview canvas
        Slider {
            Layout.fillWidth: true
            implicitHeight: 16
            from: 0
            to: Math.max(1, timelineModel.durationTicks)
            value: timelineModel.playheadTicks
            onMoved: playbackController.seekTicks(Math.round(value))
            background: Rectangle {
                x: parent.leftPadding
                y: parent.topPadding + parent.availableHeight / 2 - height / 2
                width: parent.availableWidth; height: 3; radius: 1.5; color: Theme.borderStrong
                Rectangle { width: parent.parent.visualPosition * parent.width; height: parent.height; radius: 1.5; color: Theme.accent }
            }
            handle: Rectangle {
                x: parent.leftPadding + parent.visualPosition * (parent.availableWidth - width)
                y: parent.topPadding + parent.availableHeight / 2 - height / 2
                width: 10; height: 10; radius: 5
                color: Theme.accentHover; border.color: Theme.bgRoot; border.width: 1.5
            }
        }

        // Transport bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: playbackController.stop()
                ToolTip.visible: hovered; ToolTip.text: "Go to start (Home)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "skipStart"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: playbackController.stepFrames(-1)
                ToolTip.visible: hovered; ToolTip.text: "Previous frame (Left)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "prevFrame"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }

            // Large circular Play/Pause primary button
            Button {
                implicitWidth: 38; implicitHeight: 38
                onClicked: playbackController.togglePlayPause()
                ToolTip.visible: hovered; ToolTip.text: "Play / Pause (Space)"
                background: Rectangle { radius: 19; color: parent.hovered ? Theme.accentHover : Theme.accent }
                contentItem: OrIcon { name: playbackController.playing ? "pause" : "play"; color: Theme.accentText; width: 15; height: 15; anchors.centerIn: parent }
            }

            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: playbackController.stepFrames(1)
                ToolTip.visible: hovered; ToolTip.text: "Next frame (Right)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "nextFrame"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: playbackController.seekTicks(timelineModel.durationTicks)
                ToolTip.visible: hovered; ToolTip.text: "Go to end (End)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "skipEnd"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }

            Label {
                text: timelineModel.playheadTimecode + "  /  " + timelineModel.durationTimecode
                color: Theme.textPrimary
                font.pixelSize: 11
                font.family: Theme.fontMono
                Layout.leftMargin: 6
            }

            Item { Layout.fillWidth: true }

            Label { text: "Speed"; color: Theme.textMuted; font.pixelSize: 10 }
            ComboBox {
                model: ["0.5x", "1x", "1.5x", "2x", "4x"]
                currentIndex: 1
                implicitWidth: 68; implicitHeight: 26
                onCurrentTextChanged: {
                    var mult = parseFloat(currentText);
                    if (!isNaN(mult)) playbackController.playbackSpeed = mult;
                }
                background: Rectangle { radius: 4; color: Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - width - 8; y: (parent.height - height) / 2 }
                contentItem: Label { text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 11; verticalAlignment: Text.AlignVCenter; leftPadding: 8 }
            }

            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: playbackController.muted = !playbackController.muted
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: playbackController.muted ? "mute" : "volume"; color: playbackController.muted ? Theme.warning : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
        }
    }
}
