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
    property real resizeScaleDelta: 0
    property int pendingVideoSeekMs: -1
    property int pendingAudioSeekMs: -1
    readonly property var activeVideo: playbackController.activeVideoClip
    readonly property var activeVisualsBelow: playbackController.activeVisualBelowVideo
    readonly property var activeVisualsAbove: playbackController.activeVisualAboveVideo
    readonly property var activeTexts: playbackController.activeTextLayers
    readonly property var activeAudios: playbackController.activeAudioLayers
    readonly property bool isVideoActive: activeVideo && activeVideo.id !== undefined && activeVideo.kind === "video"

    component MaskPreviewOverlay: Item {
        id: mpo
        property var clipData: ({})
        visible: Boolean(clipData && clipData.maskShape && clipData.maskShape !== "none")

        readonly property string mShape: clipData ? (clipData.maskShape || "none") : "none"
        readonly property real mX: clipData && clipData.maskX !== undefined ? clipData.maskX : 0.0
        readonly property real mY: clipData && clipData.maskY !== undefined ? clipData.maskY : 0.0
        readonly property real mW: clipData && clipData.maskWidth !== undefined ? clipData.maskWidth : 0.72
        readonly property real mH: clipData && clipData.maskHeight !== undefined ? clipData.maskHeight : 0.72
        readonly property real mRot: clipData && clipData.maskRotation !== undefined ? clipData.maskRotation : 0.0
        readonly property real mRadius: clipData && clipData.maskCornerRadius !== undefined ? clipData.maskCornerRadius : 0.12
        readonly property bool mInv: clipData ? (clipData.maskInverted === true) : false
        readonly property string mPts: clipData ? (clipData.maskCustomPoints || "") : ""
        readonly property real mOpacity: clipData && clipData.maskOpacity !== undefined ? clipData.maskOpacity : 1.0

        onMShapeChanged: maskCanvas.requestPaint()
        onMXChanged: maskCanvas.requestPaint()
        onMYChanged: maskCanvas.requestPaint()
        onMWChanged: maskCanvas.requestPaint()
        onMHChanged: maskCanvas.requestPaint()
        onMRotChanged: maskCanvas.requestPaint()
        onMRadiusChanged: maskCanvas.requestPaint()
        onMInvChanged: maskCanvas.requestPaint()
        onMPtsChanged: maskCanvas.requestPaint()
        onMOpacityChanged: maskCanvas.requestPaint()
        onWidthChanged: maskCanvas.requestPaint()
        onHeightChanged: maskCanvas.requestPaint()

        Canvas {
            id: maskCanvas
            anchors.fill: parent
            function traceShape(ctx, w, h) {
                var cx = w * (0.5 + mpo.mX);
                var cy = h * (0.5 + mpo.mY);
                var mw = Math.max(8, w * Math.max(0.05, Math.min(1.5, mpo.mW)));
                var mh = Math.max(8, h * Math.max(0.05, Math.min(1.5, mpo.mH)));
                var rx = cx - mw / 2;
                var ry = cy - mh / 2;
                var shape = mpo.mShape;
                ctx.save();
                if (Math.abs(mpo.mRot) > 0.1) {
                    ctx.translate(cx, cy);
                    ctx.rotate(mpo.mRot * Math.PI / 180.0);
                    ctx.translate(-cx, -cy);
                }
                if (shape === "rect") {
                    ctx.rect(rx, ry, mw, mh);
                } else if (shape === "rounded_rect") {
                    var rad = Math.min(mw, mh) * Math.max(0, Math.min(0.5, mpo.mRadius));
                    ctx.moveTo(rx + rad, ry);
                    ctx.lineTo(rx + mw - rad, ry);
                    ctx.quadraticCurveTo(rx + mw, ry, rx + mw, ry + rad);
                    ctx.lineTo(rx + mw, ry + mh - rad);
                    ctx.quadraticCurveTo(rx + mw, ry + mh, rx + mw - rad, ry + mh);
                    ctx.lineTo(rx + rad, ry + mh);
                    ctx.quadraticCurveTo(rx, ry + mh, rx, ry + mh - rad);
                    ctx.lineTo(rx, ry + rad);
                    ctx.quadraticCurveTo(rx, ry, rx + rad, ry);
                    ctx.closePath();
                } else if (shape === "circle") {
                    var r = Math.min(mw, mh) / 2;
                    ctx.moveTo(cx + r, cy);
                    ctx.arc(cx, cy, r, 0, Math.PI * 2, false);
                } else if (shape === "ellipse") {
                    ctx.ellipse(rx, ry, mw, mh);
                } else if (shape === "triangle") {
                    ctx.moveTo(cx, ry);
                    ctx.lineTo(rx + mw, ry + mh);
                    ctx.lineTo(rx, ry + mh);
                    ctx.closePath();
                } else if (shape === "diamond") {
                    ctx.moveTo(cx, ry);
                    ctx.lineTo(rx + mw, cy);
                    ctx.lineTo(cx, ry + mh);
                    ctx.lineTo(rx, cy);
                    ctx.closePath();
                } else if (shape === "hexagon") {
                    for (var i = 0; i < 6; ++i) {
                        var ang = (i * 60.0 - 90.0) * Math.PI / 180.0;
                        var px = cx + (mw / 2) * Math.cos(ang);
                        var py = cy + (mh / 2) * Math.sin(ang);
                        if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
                    }
                    ctx.closePath();
                } else if (shape === "star") {
                    for (var j = 0; j < 10; ++j) {
                        var sc = (j % 2 === 0) ? 1.0 : 0.44;
                        var sang = (j * 36.0 - 90.0) * Math.PI / 180.0;
                        var sxp = cx + (mw / 2) * sc * Math.cos(sang);
                        var syp = cy + (mh / 2) * sc * Math.sin(sang);
                        if (j === 0) ctx.moveTo(sxp, syp); else ctx.lineTo(sxp, syp);
                    }
                    ctx.closePath();
                } else if (shape === "heart") {
                    var hsx = mw / 2, hsy = mh / 2;
                    ctx.moveTo(cx, cy + hsy * 0.85);
                    ctx.bezierCurveTo(cx - hsx * 1.15, cy + hsy * 0.15, cx - hsx * 1.10, cy - hsy * 0.85, cx, cy - hsy * 0.28);
                    ctx.bezierCurveTo(cx + hsx * 1.10, cy - hsy * 0.85, cx + hsx * 1.15, cy + hsy * 0.15, cx, cy + hsy * 0.85);
                    ctx.closePath();
                } else if (shape === "custom" && mpo.mPts.trim() !== "") {
                    var toks = mpo.mPts.split(";");
                    var started = false;
                    for (var k = 0; k < toks.length; ++k) {
                        var xy = toks[k].split(",");
                        if (xy.length !== 2) continue;
                        var qx = parseFloat(xy[0]) * w;
                        var qy = parseFloat(xy[1]) * h;
                        if (isNaN(qx) || isNaN(qy)) continue;
                        if (!started) { ctx.moveTo(qx, qy); started = true; } else ctx.lineTo(qx, qy);
                    }
                    if (started) ctx.closePath();
                } else {
                    ctx.rect(rx, ry, mw, mh);
                }
                ctx.restore();
            }
            onPaint: {
                var ctx = getContext("2d");
                ctx.reset();
                if (!mpo.visible || width < 4 || height < 4) return;
                ctx.fillStyle = "rgba(8, 12, 20, " + (0.68 * Math.max(0.25, mpo.mOpacity)) + ")";
                ctx.beginPath();
                if (!mpo.mInv) {
                    ctx.rect(0, 0, width, height);
                }
                traceShape(ctx, width, height);
                if (!mpo.mInv) {
                    ctx.fill("evenodd");
                } else {
                    ctx.fill();
                }
                ctx.beginPath();
                traceShape(ctx, width, height);
                ctx.strokeStyle = "#CC7DD3FC";
                ctx.lineWidth = 2;
                ctx.stroke();
            }
        }
        Rectangle {
            anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 8
            radius: 4; color: "#CC0B0E14"; border.color: "#887DD3FC"; border.width: 1
            implicitWidth: maskLbl.implicitWidth + 12; implicitHeight: maskLbl.implicitHeight + 6
            Label {
                id: maskLbl; anchors.centerIn: parent
                text: "MASK: " + mpo.mShape.toUpperCase() + (mpo.mInv ? " (INV)" : "")
                color: Theme.selectionBorder; font.pixelSize: 10; font.weight: Font.Bold
            }
        }
    }

    function fileUrlFromPath(p) {
        if (!p || p === "") return "";
        return "file:///" + p.replace(/\\/g, "/");
    }

    function computeTextAnim(layer) {
        var dur = Math.max(0.2, (layer.durationTicks || 240000) / 60000.0);
        var adur = Math.max(0.1, Math.min(dur * 0.6, layer.textAnimDurationSec || 0.6));
        var ct = layer.clipTimeSec !== undefined ? layer.clipTimeSec : adur;
        var anim = layer.textAnimationIn || "none";
        var res = { opacity: 1.0, dx: 0.0, dy: 0.0, scale: 1.0, chars: -1 };
        if (anim !== "none" && ct < adur) {
            var t = Math.max(0, Math.min(1, ct / adur));
            var e = 1 - Math.pow(1 - t, 3);
            if (anim === "fade") res.opacity = e;
            else if (anim === "slide_up") { res.dy = (1 - e) * 42; res.opacity = e; }
            else if (anim === "slide_left") { res.dx = (1 - e) * 64; res.opacity = e; }
            else if (anim === "pop") { res.scale = 0.45 + 0.55 * e; res.opacity = Math.min(1, t * 2.5); }
            else if (anim === "bounce") { res.scale = t < 0.7 ? (1.12 * (t / 0.7)) : (1.12 - 0.12 * ((t - 0.7) / 0.3)); res.opacity = Math.min(1, t * 3); }
            else if (anim === "zoom") { res.scale = 1.45 - 0.45 * e; res.opacity = e; }
            else if (anim === "typewriter") {
                var full = layer.textContent || layer.name || "";
                res.chars = Math.max(1, Math.round(full.length * t));
            }
        }
        return res;
    }

    function syncMediaPlayers() {
        if (monitor.isVideoActive && playbackController.playing) {
            var vUrl = fileUrlFromPath(activeVideo.playbackPath || activeVideo.sourcePath || "");
            var targetMs = activeVideo.sourcePositionMs || 0;
            if (videoPlayer.source.toString() !== vUrl) {
                monitor.pendingVideoSeekMs = targetMs;
                videoPlayer.source = vUrl;
            } else if (videoPlayer.mediaStatus === MediaPlayer.LoadedMedia || videoPlayer.mediaStatus === MediaPlayer.BufferedMedia) {
                if (Math.abs(videoPlayer.position - targetMs) > 120) {
                    videoPlayer.position = targetMs;
                }
            } else {
                monitor.pendingVideoSeekMs = targetMs;
            }
            videoPlayer.playbackRate = playbackController.playbackSpeed * (activeVideo.speed || 1.0);
            if (videoPlayer.playbackState !== MediaPlayer.PlayingState) videoPlayer.play();
        } else if (videoPlayer.playbackState === MediaPlayer.PlayingState) {
            videoPlayer.pause();
        }

        if (activeAudios && activeAudios.length > 0 && playbackController.playing) {
            var aClip = activeAudios[0];
            var aUrl = fileUrlFromPath(aClip.playbackPath || aClip.sourcePath || "");
            var aTargetMs = aClip.sourcePositionMs || 0;
            if (audioPlayer.source.toString() !== aUrl) {
                monitor.pendingAudioSeekMs = aTargetMs;
                audioPlayer.source = aUrl;
            } else if (audioPlayer.mediaStatus === MediaPlayer.LoadedMedia || audioPlayer.mediaStatus === MediaPlayer.BufferedMedia) {
                if (Math.abs(audioPlayer.position - aTargetMs) > 120) {
                    audioPlayer.position = aTargetMs;
                }
            } else {
                monitor.pendingAudioSeekMs = aTargetMs;
            }
            audioPlayer.playbackRate = playbackController.playbackSpeed * (aClip.speed || 1.0);
            if (audioPlayer.playbackState !== MediaPlayer.PlayingState) audioPlayer.play();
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

    // Visual sticker animation clock (drives pulse / bounce / spin / float / wiggle on stickers)
    property real animPhase: 0.0
    Timer {
        interval: 40; repeat: true
        running: monitor.visible && ((monitor.activeVisualsAbove && monitor.activeVisualsAbove.length > 0) || playbackController.playing)
        onTriggered: monitor.animPhase = (monitor.animPhase + 0.08) % (Math.PI * 20)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        // Monitor Header bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                radius: 4; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1
                implicitWidth: progLbl.implicitWidth + 16; implicitHeight: 26
                Label { id: progLbl; anchors.centerIn: parent; text: "PROGRAM"; color: Theme.accentHover; font.pixelSize: 12; font.weight: Font.Bold; font.letterSpacing: 0.6 }
            }

            Rectangle { width: 7; height: 7; radius: 3.5; color: playbackController.playing ? Theme.accentHover : Theme.success }
            Label {
                text: renderCaps.backendName + " · " + renderCaps.adapterName
                      + (playbackController.playing && playbackController.currentFps > 0 ? (" · " + playbackController.currentFps.toFixed(1) + " fps") : "")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontXs
                elide: Text.ElideRight
                Layout.maximumWidth: 330
            }

            Item { Layout.fillWidth: true }

            // Preview quality selector: Full | 1/2 | 1/4
            Rectangle {
                radius: Theme.radiusSm; color: Theme.bgPanel; border.color: Theme.border; border.width: 1
                implicitHeight: 30; implicitWidth: resRow.implicitWidth + 6
                Row {
                    id: resRow; anchors.centerIn: parent; spacing: 2
                    Repeater {
                        model: ["Full", "1/2", "1/4"]
                        Button {
                            required property string modelData
                            readonly property bool active: playbackController.previewRes === modelData
                            implicitHeight: 24; leftPadding: 9; rightPadding: 9
                            onClicked: playbackController.previewRes = modelData
                            background: Rectangle { radius: 4; color: parent.active ? Theme.bgRaised : "transparent"; border.color: parent.active ? Theme.selectionBorder : "transparent"; border.width: 1 }
                            contentItem: Label { text: modelData; font.pixelSize: Theme.fontXs; color: parent.active ? Theme.textPrimary : Theme.textMuted; font.weight: parent.active ? Font.DemiBold : Font.Normal }
                        }
                    }
                }
            }

            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                ToolTip.visible: hovered; ToolTip.text: "Toggle Before / After color split"
                onClicked: monitor.beforeAfterSplit = !monitor.beforeAfterSplit
                background: Rectangle { radius: 4; color: monitor.beforeAfterSplit ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "split"; color: monitor.beforeAfterSplit ? Theme.accentHover : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                ToolTip.visible: hovered; ToolTip.text: "Toggle safe-area guides"
                onClicked: monitor.showGuides = !monitor.showGuides
                background: Rectangle { radius: 4; color: monitor.showGuides ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "eye"; color: monitor.showGuides ? Theme.accentHover : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                ToolTip.visible: hovered; ToolTip.text: "Toggle transform & resize handles"
                onClicked: monitor.cropHandlesVisible = !monitor.cropHandlesVisible
                background: Rectangle { radius: 4; color: monitor.cropHandlesVisible ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "crop"; color: monitor.cropHandlesVisible ? Theme.accentHover : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                ToolTip.visible: hovered; ToolTip.text: "Loop Playback"
                onClicked: playbackController.looping = !playbackController.looping
                background: Rectangle { radius: 4; color: playbackController.looping ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "ripple"; color: playbackController.looping ? Theme.accentHover : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30
                ToolTip.visible: hovered; ToolTip.text: monitor.isMaximized ? "Restore Workspace" : "Expand Program Monitor"
                onClicked: monitor.toggleMaximize()
                background: Rectangle { radius: 4; color: monitor.isMaximized ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent") }
                contentItem: OrIcon { name: "fullscreen"; color: monitor.isMaximized ? Theme.accentHover : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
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
                border.color: timelineModel.selectedClipId !== "" ? Theme.selectionBorder : Theme.borderStrong
                border.width: timelineModel.selectedClipId !== "" ? 1.5 : 1
                clip: true

                readonly property bool hasVisuals: (monitor.activeVisualsBelow && monitor.activeVisualsBelow.length > 0)
                                                   || monitor.isVideoActive
                                                   || (monitor.activeVisualsAbove && monitor.activeVisualsAbove.length > 0)
                                                   || (monitor.activeTexts && monitor.activeTexts.length > 0)

                // Visual layers below primary video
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
                                origin.x: canvasFrame.width / 2; origin.y: canvasFrame.height / 2
                                xScale: Math.max(0.1, (modelData.evalScale !== undefined ? modelData.evalScale : 1.0) + (modelData.id === timelineModel.selectedClipId ? monitor.resizeScaleDelta : 0))
                                yScale: Math.max(0.1, (modelData.evalScale !== undefined ? modelData.evalScale : 1.0) + (modelData.id === timelineModel.selectedClipId ? monitor.resizeScaleDelta : 0))
                            },
                            Rotation { origin.x: canvasFrame.width / 2; origin.y: canvasFrame.height / 2; angle: modelData.evalRotation || 0 }
                        ]
                        Image {
                            anchors.fill: parent
                            visible: (modelData.kind === "image" || modelData.kind === "sticker") && (modelData.playbackPath || modelData.sourcePath || "") !== ""
                            source: (modelData.playbackPath || modelData.sourcePath || "") !== ""
                                    ? monitor.fileUrlFromPath((modelData.thumbnailPath && modelData.sourcePath.toLowerCase().endsWith(".avif")) ? modelData.thumbnailPath : (modelData.playbackPath || modelData.sourcePath))
                                    : ""
                            fillMode: modelData.fitMode === "fill" ? Image.PreserveAspectCrop : (modelData.fitMode === "stretch" ? Image.Stretch : Image.PreserveAspectFit)
                            asynchronous: true
                        }
                    }
                }

                // Transformed primary video layer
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
                            origin.x: canvasFrame.width / 2; origin.y: canvasFrame.height / 2
                            xScale: Math.max(0.1, (monitor.isVideoActive && monitor.activeVideo.evalScale !== undefined ? monitor.activeVideo.evalScale : 1.0) + (monitor.isVideoActive && monitor.activeVideo.id === timelineModel.selectedClipId ? monitor.resizeScaleDelta : 0))
                            yScale: Math.max(0.1, (monitor.isVideoActive && monitor.activeVideo.evalScale !== undefined ? monitor.activeVideo.evalScale : 1.0) + (monitor.isVideoActive && monitor.activeVideo.id === timelineModel.selectedClipId ? monitor.resizeScaleDelta : 0))
                        },
                        Rotation { origin.x: canvasFrame.width / 2; origin.y: canvasFrame.height / 2; angle: monitor.isVideoActive ? (monitor.activeVideo.evalRotation || 0) : 0 }
                    ]

                    Image {
                        id: scrubImg
                        anchors.fill: parent
                        visible: !playbackController.playing && playbackController.scrubFramePath !== ""
                        source: playbackController.scrubFramePath !== "" ? monitor.fileUrlFromPath(playbackController.scrubFramePath) : ""
                        fillMode: (monitor.activeVideo && monitor.activeVideo.fitMode === "fill") ? Image.PreserveAspectCrop : ((monitor.activeVideo && monitor.activeVideo.fitMode === "stretch") ? Image.Stretch : Image.PreserveAspectFit)
                        asynchronous: true
                        cache: false
                    }

                    // Before/After split view
                    Item {
                        visible: monitor.beforeAfterSplit && !playbackController.playing && playbackController.rawFramePath !== ""
                        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                        width: parent.width * monitor.splitPosition; clip: true
                        Image {
                            width: canvasFrame.width; height: canvasFrame.height
                            source: playbackController.rawFramePath !== "" ? monitor.fileUrlFromPath(playbackController.rawFramePath) : ""
                            fillMode: Image.PreserveAspectFit; asynchronous: true; cache: false
                        }
                        Label { anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 8; text: "BEFORE"; color: "#FFFFFF"; font.pixelSize: 12; font.weight: Font.Bold }
                    }
                    Rectangle {
                        visible: monitor.beforeAfterSplit && !playbackController.playing
                        x: parent.width * monitor.splitPosition - 1
                        anchors.top: parent.top; anchors.bottom: parent.bottom
                        width: 2; color: Theme.selectionBorder
                    }

                    VideoOutput {
                        id: videoOutputItem
                        anchors.fill: parent
                        visible: playbackController.playing
                        fillMode: VideoOutput.PreserveAspectFit
                    }

                    // Live shape mask matte preview (export uses true alpha compositing)
                    MaskPreviewOverlay {
                        anchors.fill: parent
                        clipData: monitor.isVideoActive ? monitor.activeVideo : ({})
                    }
                }

                // Overlay images & animated stickers above main video
                Repeater {
                    model: monitor.activeVisualsAbove
                    Item {
                        required property var modelData
                        readonly property string sAnim: modelData.stickerAnim || "none"
                        readonly property real animScale: sAnim === "pulse" ? (1.0 + 0.08 * Math.sin(monitor.animPhase * 1.4))
                                                          : (sAnim === "pop" ? (1.0 + 0.1 * Math.abs(Math.sin(monitor.animPhase))) : 1.0)
                        readonly property real animRot: sAnim === "spin" ? ((monitor.animPhase * 28) % 360)
                                                        : (sAnim === "wiggle" ? (Math.sin(monitor.animPhase * 2.2) * 8) : 0)
                        readonly property real animDy: sAnim === "bounce" ? (-Math.abs(Math.sin(monitor.animPhase * 1.8)) * 14)
                                                       : (sAnim === "float" ? (Math.sin(monitor.animPhase * 1.1) * 9) : 0)
                        anchors.fill: parent
                        opacity: modelData.evalOpacity !== undefined ? modelData.evalOpacity : 1.0
                        transform: [
                            Translate {
                                x: (modelData.evalPosX || 0) * (canvasFrame.width / Math.max(1, projectModel.width))
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDx : 0)
                                y: (modelData.evalPosY || 0) * (canvasFrame.height / Math.max(1, projectModel.height))
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDy : 0) + animDy
                            },
                            Scale {
                                origin.x: canvasFrame.width / 2; origin.y: canvasFrame.height / 2
                                xScale: Math.max(0.1, (modelData.evalScale !== undefined ? modelData.evalScale : 1.0) * animScale + (modelData.id === timelineModel.selectedClipId ? monitor.resizeScaleDelta : 0))
                                yScale: Math.max(0.1, (modelData.evalScale !== undefined ? modelData.evalScale : 1.0) * animScale + (modelData.id === timelineModel.selectedClipId ? monitor.resizeScaleDelta : 0))
                            },
                            Rotation { origin.x: canvasFrame.width / 2; origin.y: canvasFrame.height / 2; angle: (modelData.evalRotation || 0) + animRot }
                        ]
                        Rectangle {
                            anchors.centerIn: parent
                            width: modelData.stickerId && modelData.stickerId !== "" ? canvasFrame.height * 0.36 : canvasFrame.width
                            height: modelData.stickerId && modelData.stickerId !== "" ? canvasFrame.height * 0.36 : canvasFrame.height
                            color: "transparent"
                            border.color: modelData.borderWidth > 0 ? (modelData.borderColor || "#FFFFFF") : "transparent"
                            border.width: modelData.borderWidth || 0
                            Image {
                                anchors.fill: parent
                                source: monitor.fileUrlFromPath((modelData.thumbnailPath && modelData.sourcePath.toLowerCase().endsWith(".avif")) ? modelData.thumbnailPath : (modelData.playbackPath || modelData.sourcePath))
                                fillMode: modelData.fitMode === "fill" ? Image.PreserveAspectCrop : (modelData.fitMode === "stretch" ? Image.Stretch : Image.PreserveAspectFit)
                                asynchronous: true
                            }
                            MaskPreviewOverlay {
                                anchors.fill: parent
                                clipData: modelData
                            }
                        }
                    }
                }

                // Empty state
                Column {
                    anchors.centerIn: parent; spacing: 8; width: Math.max(80, parent.width - 24); visible: !canvasFrame.hasVisuals
                    OrIcon { name: "video"; color: "#334155"; width: 46; height: 46; anchors.horizontalCenter: parent.horizontalCenter }
                    Label { text: "No clip under playhead"; color: Theme.textPrimary; font.pixelSize: Theme.fontLg; font.weight: Font.Medium; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
                    Label { text: "Import media or move the playhead over a clip"; color: Theme.textMuted; font.pixelSize: Theme.fontSm; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
                }

                // Rich animated Text / Title / Subtitle overlays
                Repeater {
                    model: monitor.activeTexts
                    Item {
                        id: txtOverlay
                        required property var modelData
                        required property int index
                        readonly property var anim: monitor.computeTextAnim(modelData)
                        readonly property string anchorMode: modelData.textAnchor || "bottom"
                        width: txtBox.implicitWidth + 24
                        height: txtBox.implicitHeight + 14
                        opacity: (modelData.evalOpacity !== undefined ? modelData.evalOpacity : 1.0) * anim.opacity
                        x: {
                            var base = (canvasFrame.width - width) / 2;
                            if (anchorMode === "bottom_left" || anchorMode === "top_left") base = canvasFrame.width * 0.06;
                            return base + (modelData.posX || 0) * (canvasFrame.width / Math.max(1, projectModel.width)) + anim.dx
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDx : 0);
                        }
                        y: {
                            var base = canvasFrame.height * (0.80 - index * 0.10) - height / 2;
                            if (anchorMode === "center") base = (canvasFrame.height - height) / 2;
                            else if (anchorMode === "top" || anchorMode === "top_left") base = canvasFrame.height * 0.12;
                            return base + (modelData.posY || 0) * (canvasFrame.height / Math.max(1, projectModel.height)) + anim.dy
                                   + (modelData.id === timelineModel.selectedClipId ? monitor.dragDy : 0);
                        }
                        transform: Scale { origin.x: txtOverlay.width / 2; origin.y: txtOverlay.height / 2; xScale: (modelData.scale || 1) * anim.scale; yScale: (modelData.scale || 1) * anim.scale }

                        Rectangle {
                            anchors.fill: parent
                            radius: 8
                            color: {
                                var op = modelData.textBgOpacity !== undefined ? modelData.textBgOpacity : 0.0;
                                if (op <= 0.01) return "transparent";
                                var c = Qt.color(modelData.textBgColor || "#000000");
                                return Qt.rgba(c.r, c.g, c.b, op);
                            }
                            border.color: modelData.id === timelineModel.selectedClipId ? Theme.selectionBorder : "transparent"
                            border.width: modelData.id === timelineModel.selectedClipId ? 1.5 : 0
                        }

                        Label {
                            id: txtBox
                            anchors.centerIn: parent
                            text: {
                                var raw = modelData.textContent || modelData.name || "";
                                if (txtOverlay.anim.chars >= 0) raw = raw.slice(0, txtOverlay.anim.chars);
                                return modelData.textVertical ? raw.split("").join("\n") : raw;
                            }
                            horizontalAlignment: modelData.textAlign === "left" ? Text.AlignLeft : (modelData.textAlign === "right" ? Text.AlignRight : Text.AlignHCenter)
                            color: modelData.textColor || "#FFFFFF"
                            font.family: modelData.fontFamily || "Segoe UI"
                            font.pixelSize: Math.max(14, Math.round((modelData.textFontSize || 48) * (canvasFrame.height / Math.max(1, projectModel.height)) * 1.15))
                            font.weight: modelData.textFontWeight >= 800 ? Font.Black : (modelData.textFontWeight >= 600 ? Font.Bold : Font.Normal)
                            font.letterSpacing: modelData.textLetterSpacing || 0
                            style: (modelData.textStrokeWidth || 0) > 0.2 ? Text.Outline : Text.Normal
                            styleColor: modelData.textStrokeColor || "#DD000000"
                        }
                    }
                }

                // Direct drag on canvas to reposition selected clip
                MouseArea {
                    anchors.fill: parent
                    enabled: monitor.cropHandlesVisible && timelineModel.selectedClipId !== ""
                    cursorShape: Qt.SizeAllCursor
                    property real startX: 0; property real startY: 0
                    property real origPosX: 0; property real origPosY: 0
                    onPressed: function(mouse) {
                        startX = mouse.x; startY = mouse.y;
                        origPosX = timelineModel.selectedClip.posX || 0;
                        origPosY = timelineModel.selectedClip.posY || 0;
                        monitor.dragDx = 0; monitor.dragDy = 0;
                    }
                    onPositionChanged: function(mouse) {
                        if (pressed) { monitor.dragDx = mouse.x - startX; monitor.dragDy = mouse.y - startY; }
                    }
                    onReleased: function(mouse) {
                        var dx = mouse.x - startX; var dy = mouse.y - startY;
                        monitor.dragDx = 0; monitor.dragDy = 0;
                        if (Math.abs(dx) > 3 || Math.abs(dy) > 3) {
                            var sx = projectModel.width / Math.max(1, canvasFrame.width);
                            var sy = projectModel.height / Math.max(1, canvasFrame.height);
                            timelineModel.updateClipProperty(timelineModel.selectedClipId, "posX", Math.round(origPosX + dx * sx));
                            timelineModel.updateClipProperty(timelineModel.selectedClipId, "posY", Math.round(origPosY + dy * sy));
                        }
                    }
                }

                // Top-left & center status pills
                Rectangle {
                    visible: canvasFrame.hasVisuals
                    anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 8
                    radius: 10; color: "#CC0A0D12"
                    implicitWidth: leftPillLbl.implicitWidth + 16; implicitHeight: 24
                    Label {
                        id: leftPillLbl; anchors.centerIn: parent
                        text: "● " + (monitor.activeVideo && monitor.activeVideo.kind ? monitor.activeVideo.kind.toUpperCase() : "PREVIEW") + " · " + timelineModel.playheadTimecode
                        color: Theme.selectionBorder; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: Theme.fontMono
                    }
                }

                // Safe-area guides
                Rectangle { visible: monitor.showGuides; anchors.centerIn: parent; width: parent.width * 0.9; height: parent.height * 0.9; color: "transparent"; border.color: "#5538BDF8"; border.width: 1 }
                Rectangle { visible: monitor.showGuides; anchors.centerIn: parent; width: parent.width * 0.8; height: parent.height * 0.8; color: "transparent"; border.color: "#3338BDF8"; border.width: 1 }

                // Interactive corner resize handles (scale selected clip directly!)
                Repeater {
                    model: (monitor.cropHandlesVisible && timelineModel.selectedClipId !== "") ? 4 : 0
                    Rectangle {
                        width: 12; height: 12; radius: 2
                        color: Theme.textPrimary; border.color: Theme.selectionBorder; border.width: 2
                        x: (index % 2 === 0) ? 0 : canvasFrame.width - 12
                        y: (index < 2) ? 0 : canvasFrame.height - 12
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: (index === 0 || index === 3) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                            property real startX: 0; property real origScale: 1
                            onPressed: function(mouse) {
                                startX = mapToItem(canvasFrame, mouse.x, mouse.y).x;
                                origScale = timelineModel.selectedClip.scale !== undefined ? timelineModel.selectedClip.scale : 1.0;
                                monitor.resizeScaleDelta = 0;
                            }
                            onPositionChanged: function(mouse) {
                                if (!pressed) return;
                                var curX = mapToItem(canvasFrame, mouse.x, mouse.y).x;
                                var sign = (index % 2 === 0) ? -1 : 1;
                                monitor.resizeScaleDelta = ((curX - startX) * sign) / Math.max(80, canvasFrame.width * 0.5);
                            }
                            onReleased: {
                                var next = Math.max(0.1, Math.min(3.5, origScale + monitor.resizeScaleDelta));
                                monitor.resizeScaleDelta = 0;
                                if (Math.abs(next - origScale) > 0.01) {
                                    timelineModel.updateClipProperty(timelineModel.selectedClipId, "scale", Number(next.toFixed(2)));
                                }
                            }
                        }
                    }
                }
            }
        }

        // Scrubber slider
        Slider {
            Layout.fillWidth: true
            implicitHeight: 18
            from: 0; to: Math.max(1, timelineModel.durationTicks); value: timelineModel.playheadTicks
            onMoved: playbackController.seekTicks(Math.round(value))
            background: Rectangle {
                x: parent.leftPadding; y: parent.topPadding + parent.availableHeight / 2 - 2
                width: parent.availableWidth; height: 4; radius: 2; color: Theme.borderStrong
                Rectangle { width: parent.parent.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
            }
            handle: Rectangle {
                x: parent.leftPadding + parent.visualPosition * (parent.availableWidth - 12)
                y: parent.topPadding + parent.availableHeight / 2 - 6
                width: 12; height: 12; radius: 6; color: Theme.selectionBorder; border.color: Theme.bgRoot; border.width: 1.5
            }
        }

        // Transport bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: playbackController.stop()
                ToolTip.visible: hovered; ToolTip.text: "Go to start (Home)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "skipStart"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: playbackController.stepFrames(-1)
                ToolTip.visible: hovered; ToolTip.text: "Previous frame (Left)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "prevFrame"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            Button {
                implicitWidth: 42; implicitHeight: 42
                onClicked: playbackController.togglePlayPause()
                ToolTip.visible: hovered; ToolTip.text: "Play / Pause (Space)"
                background: Rectangle { radius: 21; color: parent.hovered ? Theme.accentHover : Theme.accent }
                contentItem: OrIcon { name: playbackController.playing ? "pause" : "play"; color: Theme.accentText; width: 17; height: 17; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: playbackController.stepFrames(1)
                ToolTip.visible: hovered; ToolTip.text: "Next frame (Right)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "nextFrame"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: playbackController.seekTicks(timelineModel.durationTicks)
                ToolTip.visible: hovered; ToolTip.text: "Go to end (End)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "skipEnd"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }

            Label {
                text: timelineModel.playheadTimecode + "  /  " + timelineModel.durationTimecode
                color: Theme.textPrimary; font.pixelSize: Theme.fontMd; font.family: Theme.fontMono; Layout.leftMargin: 6
            }
            Item { Layout.fillWidth: true }
            Label { text: "Speed"; color: Theme.textMuted; font.pixelSize: Theme.fontXs }
            ComboBox {
                model: ["0.5x", "1x", "1.5x", "2x", "4x"]
                currentIndex: 1
                implicitWidth: 76; implicitHeight: 30
                onCurrentTextChanged: { var mult = parseFloat(currentText); if (!isNaN(mult)) playbackController.playbackSpeed = mult; }
                background: Rectangle { radius: 4; color: Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 11; height: 11; x: parent.width - width - 8; y: (parent.height - height) / 2 }
                contentItem: Label { text: parent.displayText; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; verticalAlignment: Text.AlignVCenter; leftPadding: 9 }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: playbackController.muted = !playbackController.muted
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: playbackController.muted ? "mute" : "volume"; color: playbackController.muted ? Theme.warning : Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
        }
    }
}
