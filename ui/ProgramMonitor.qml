import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: monitor
    color: Theme.bgRoot
    clip: true

    property string previewRes: "Full"
    property bool showGuides: false
    property bool isPlaying: false
    property bool muted: false
    property string playbackSpeed: "1x"

    // Simple preview clock until Phase 5 attaches the real FFmpeg/QtMultimedia frame decoder
    Timer {
        interval: 33
        repeat: true
        running: monitor.isPlaying
        onTriggered: {
            var mult = parseFloat(monitor.playbackSpeed);
            var step = Math.round(1980 * (isNaN(mult) ? 1.0 : mult));
            var next = timelineModel.playheadTicks + step;
            if (next >= timelineModel.durationTicks) {
                monitor.isPlaying = false;
                timelineModel.playheadTicks = timelineModel.durationTicks;
            } else {
                timelineModel.playheadTicks = next;
            }
        }
    }

    function activeVisualClip() {
        var tracks = timelineModel.tracks;
        var ph = timelineModel.playheadTicks;
        for (var t = 0; t < tracks.length; ++t) {
            var tr = tracks[t];
            if (!tr.visible || (tr.kind !== "video" && tr.kind !== "image")) continue;
            for (var c = 0; c < tr.clips.length; ++c) {
                var cl = tr.clips[c];
                if (ph >= cl.startTicks && ph <= cl.startTicks + cl.durationTicks) return cl;
            }
        }
        return null;
    }

    function activeTextClip() {
        var tracks = timelineModel.tracks;
        var ph = timelineModel.playheadTicks;
        for (var t = 0; t < tracks.length; ++t) {
            var tr = tracks[t];
            if (!tr.visible || (tr.kind !== "text" && tr.kind !== "subtitle")) continue;
            for (var c = 0; c < tr.clips.length; ++c) {
                var cl = tr.clips[c];
                if (ph >= cl.startTicks && ph <= cl.startTicks + cl.durationTicks) return cl;
            }
        }
        return null;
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

            Rectangle { width: 6; height: 6; radius: 3; color: Theme.success }
            Label {
                text: renderCaps.backendName + " · " + renderCaps.adapterName
                color: Theme.textSecondary
                font.pixelSize: 10
                elide: Text.ElideRight
                Layout.maximumWidth: 260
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
                            readonly property bool active: monitor.previewRes === modelData
                            implicitHeight: 20; leftPadding: 7; rightPadding: 7
                            onClicked: monitor.previewRes = modelData
                            background: Rectangle { radius: 3; color: parent.active ? Theme.bgRaised : "transparent" }
                            contentItem: Label { text: modelData; font.pixelSize: 10; color: parent.active ? Theme.textPrimary : Theme.textMuted; font.weight: parent.active ? Font.DemiBold : Font.Normal }
                        }
                    }
                }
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
                ToolTip.visible: hovered; ToolTip.text: "Crop (Phase 5)"
                enabled: false
                background: Rectangle { radius: 4; color: "transparent" }
                contentItem: OrIcon { name: "crop"; color: Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                ToolTip.visible: hovered; ToolTip.text: "Fullscreen Preview (Phase 5)"
                enabled: false
                background: Rectangle { radius: 4; color: "transparent" }
                contentItem: OrIcon { name: "fullscreen"; color: Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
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

                readonly property var vClip: monitor.activeVisualClip()
                readonly property var tClip: monitor.activeTextClip()

                Image {
                    anchors.fill: parent
                    visible: canvasFrame.vClip !== null && canvasFrame.vClip.kind === "image" && canvasFrame.vClip.sourcePath !== ""
                    source: (canvasFrame.vClip && canvasFrame.vClip.kind === "image") ? ("file:///" + canvasFrame.vClip.sourcePath.replace(/\\/g, "/")) : ""
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }

                Column {
                    anchors.centerIn: parent
                    spacing: 6
                    visible: !canvasFrame.vClip || canvasFrame.vClip.kind !== "image"
                    OrIcon { name: "video"; color: "#334155"; width: 40; height: 40; anchors.horizontalCenter: parent.horizontalCenter }
                    Label {
                        text: canvasFrame.vClip ? canvasFrame.vClip.name : "No clip under playhead"
                        color: Theme.textPrimary
                        font.pixelSize: 13; font.weight: Font.Medium
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                    Label {
                        text: canvasFrame.vClip ? "Live video decode engine connects in Phase 5" : "Import media or move the playhead over a clip"
                        color: Theme.textMuted; font.pixelSize: 10
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }

                // Subtitle / Text overlay preview
                Label {
                    visible: canvasFrame.tClip !== null
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: parent.height * 0.10
                    text: canvasFrame.tClip ? (canvasFrame.tClip.textContent || canvasFrame.tClip.name) : ""
                    color: "#FFFFFF"
                    font.pixelSize: Math.max(14, canvasFrame.height * 0.052)
                    font.weight: Font.Bold
                    style: Text.Outline
                    styleColor: "#DD000000"
                }

                // Top-left & top-center monitor pills (matching upper-ui.png)
                Rectangle {
                    visible: canvasFrame.vClip !== null
                    anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 8
                    radius: 10; color: "#BB0A0D12"
                    implicitWidth: leftPillLbl.implicitWidth + 14; implicitHeight: 20
                    Label {
                        id: leftPillLbl; anchors.centerIn: parent
                        text: "● " + (canvasFrame.vClip ? canvasFrame.vClip.kind.toUpperCase() : "VIDEO") + " · " + timelineModel.playheadTimecode
                        color: Theme.accentHover; font.pixelSize: 9; font.weight: Font.DemiBold; font.family: Theme.fontMono
                    }
                }
                Rectangle {
                    visible: canvasFrame.vClip !== null
                    anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; anchors.margins: 8
                    radius: 10; color: "#BB0A0D12"
                    implicitWidth: midPillLbl.implicitWidth + 16; implicitHeight: 20
                    Label {
                        id: midPillLbl; anchors.centerIn: parent
                        text: canvasFrame.vClip ? (canvasFrame.vClip.name + " · " + Math.round((canvasFrame.vClip.scale || 1) * 100) + "% · " + Math.round(canvasFrame.vClip.rotation || 0) + "°") : ""
                        color: Theme.textPrimary; font.pixelSize: 9; font.weight: Font.DemiBold
                    }
                }

                // Safe-area guides
                Rectangle {
                    visible: monitor.showGuides
                    anchors.centerIn: parent
                    width: parent.width * 0.9; height: parent.height * 0.9
                    color: "transparent"; border.color: "#5538BDF8"; border.width: 1
                }
                Rectangle {
                    visible: monitor.showGuides
                    anchors.centerIn: parent
                    width: parent.width * 0.8; height: parent.height * 0.8
                    color: "transparent"; border.color: "#3338BDF8"; border.width: 1
                }

                // Corner selection handles matching upper-ui.png
                Repeater {
                    model: timelineModel.selectedClipId !== "" ? 4 : 0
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
            onMoved: timelineModel.playheadTicks = Math.round(value)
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
                onClicked: timelineModel.playheadTicks = 0
                ToolTip.visible: hovered; ToolTip.text: "Go to start (Home)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "skipStart"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: timelineModel.stepFrames(-1)
                ToolTip.visible: hovered; ToolTip.text: "Previous frame (Left)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "prevFrame"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }

            // Large circular Play/Pause primary button
            Button {
                implicitWidth: 38; implicitHeight: 38
                onClicked: monitor.isPlaying = !monitor.isPlaying
                ToolTip.visible: hovered; ToolTip.text: "Play / Pause (Space)"
                background: Rectangle { radius: 19; color: parent.hovered ? Theme.accentHover : Theme.accent }
                contentItem: OrIcon { name: monitor.isPlaying ? "pause" : "play"; color: Theme.accentText; width: 15; height: 15; anchors.centerIn: parent }
            }

            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: timelineModel.stepFrames(1)
                ToolTip.visible: hovered; ToolTip.text: "Next frame (Right)"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "nextFrame"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: timelineModel.playheadTicks = timelineModel.durationTicks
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
                model: ["0.5x", "1x", "1.5x", "2x"]
                currentIndex: 1
                implicitWidth: 68; implicitHeight: 26
                onCurrentTextChanged: monitor.playbackSpeed = currentText
                background: Rectangle { radius: 4; color: Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - width - 8; y: (parent.height - height) / 2 }
                contentItem: Label { text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 11; verticalAlignment: Text.AlignVCenter; leftPadding: 8 }
            }

            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: monitor.muted = !monitor.muted
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: monitor.muted ? "mute" : "volume"; color: monitor.muted ? Theme.warning : Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
        }
    }
}
