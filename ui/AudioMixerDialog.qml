import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: mixerDlg
    title: "Audio Studio Mixer"
    modal: false
    anchors.centerIn: parent
    width: 820
    height: 510
    padding: 0
    background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }
    header: Rectangle {
        height: 46; color: Theme.bgSurface; radius: Theme.radiusLg
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 12; color: Theme.bgSurface }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: Theme.border }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 10
            Label { text: mixerDlg.title; color: Theme.textPrimary; font.pixelSize: Theme.fontLg; font.weight: Font.DemiBold; Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30; padding: 0
                onClicked: mixerDlg.close()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
        }
    }
    footer: Rectangle {
        height: 46; color: Theme.bgSurface; radius: Theme.radiusLg
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 12; color: Theme.bgSurface }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.border }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16
            Label { text: "WASAPI live device routing & track bus monitoring."; color: Theme.textMuted; font.pixelSize: Theme.fontXs; Layout.fillWidth: true }
            Button {
                implicitHeight: 30; leftPadding: 18; rightPadding: 18
                onClicked: mixerDlg.close()
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: Label { text: "Close"; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }
    }

    contentItem: Item {
        clip: true
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

        // WASAPI Device Selection Row + Clipping Status
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Output"; color: Theme.textMuted; font.pixelSize: Theme.fontSm }
            ComboBox {
                Layout.fillWidth: true; implicitHeight: 32; font.pixelSize: Theme.fontSm
                model: audioEngine.outputDevices
                textRole: "name"; valueRole: "id"
                onActivated: audioEngine.selectedOutputDevice = currentValue
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 9; rightPadding: 20; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 11; height: 11; x: parent.width - 17; y: (parent.height - 11) / 2 }
            }
            Label { text: "Input"; color: Theme.textMuted; font.pixelSize: Theme.fontSm }
            ComboBox {
                Layout.fillWidth: true; implicitHeight: 32; font.pixelSize: Theme.fontSm
                model: audioEngine.inputDevices
                textRole: "name"; valueRole: "id"
                onActivated: audioEngine.selectedInputDevice = currentValue
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 9; rightPadding: 20; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 11; height: 11; x: parent.width - 17; y: (parent.height - 11) / 2 }
            }
        }

        // Gain staging & clipping status banner
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 30; radius: Theme.radiusSm
            color: audioEngine.clippingDetected ? "#450A0A" : Theme.bgSurface
            border.color: audioEngine.clippingDetected ? Theme.danger : Theme.border
            border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10; spacing: 8
                Rectangle {
                    width: 8; height: 8; radius: 4
                    color: audioEngine.clippingDetected ? Theme.danger : Theme.success
                }
                Label {
                    text: audioEngine.clippingDetected
                          ? "CLIPPING DETECTED — Reduce channel or master gain to avoid distortion."
                          : "Safe gain staging active · Per-clip limiter defaults ON (-0.5 dB ceiling)."
                    color: audioEngine.clippingDetected ? Theme.danger : Theme.textSecondary
                    font.pixelSize: Theme.fontXs; font.weight: audioEngine.clippingDetected ? Font.Bold : Font.Normal
                    Layout.fillWidth: true; elide: Text.ElideRight
                }
                Label {
                    text: "Peak: " + audioEngine.meterPeakDb.toFixed(1) + " dB"
                    color: audioEngine.clippingDetected ? Theme.danger : Theme.accentHover
                    font.pixelSize: Theme.fontXs; font.family: Theme.fontMono
                }
            }
        }

        // Track Channel Strips + Master Bus
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 10

            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                ScrollBar.horizontal.policy: ScrollBar.AsNeeded
                Row {
                    spacing: 8; height: parent.height
                    Repeater {
                        model: timelineModel.tracks
                        Rectangle {
                            required property var modelData
                            visible: modelData.kind === "audio" || modelData.kind === "video"
                            width: visible ? 116 : 0
                            height: 260
                            radius: Theme.radiusMd
                            color: Theme.bgSurface; border.color: Theme.border; border.width: 1
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 8; spacing: 6
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter }
                                Slider {
                                    Layout.alignment: Qt.AlignHCenter; Layout.fillHeight: true
                                    orientation: Qt.Vertical; from: 0; to: 2.0; value: modelData.volume !== undefined ? modelData.volume : 1.0
                                    onMoved: timelineModel.setTrackVolume(modelData.id, value)
                                }
                                Label { text: Math.round((modelData.volume !== undefined ? modelData.volume : 1.0) * 100) + "%"; color: Theme.accentHover; font.pixelSize: Theme.fontXs; font.family: Theme.fontMono; Layout.alignment: Qt.AlignHCenter }
                                RowLayout {
                                    Layout.alignment: Qt.AlignHCenter; spacing: 5
                                    Button {
                                        implicitWidth: 38; implicitHeight: 26; padding: 0
                                        onClicked: timelineModel.toggleTrackMuted(modelData.id)
                                        background: Rectangle { radius: 4; color: modelData.muted ? Theme.warning : Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                                        contentItem: Label { text: "M"; color: modelData.muted ? "#071117" : Theme.textSecondary; font.pixelSize: Theme.fontXs; font.weight: Font.Bold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                    Button {
                                        implicitWidth: 38; implicitHeight: 26; padding: 0
                                        onClicked: timelineModel.toggleTrackSolo(modelData.id)
                                        background: Rectangle { radius: 4; color: modelData.solo ? Theme.accent : Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                                        contentItem: Label { text: "S"; color: modelData.solo ? "#071117" : Theme.textSecondary; font.pixelSize: Theme.fontXs; font.weight: Font.Bold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Master Bus Strip with Live Stereo Peak Meters
            Rectangle {
                Layout.preferredWidth: 148; Layout.fillHeight: true
                radius: Theme.radiusMd; color: "#121826"
                border.color: audioEngine.clippingDetected ? Theme.danger : Theme.accent
                border.width: audioEngine.clippingDetected ? 2 : 1
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 6
                    Label { text: "MASTER"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.Bold; Layout.alignment: Qt.AlignHCenter }
                    RowLayout {
                        Layout.fillHeight: true; Layout.alignment: Qt.AlignHCenter; spacing: 10
                        Row {
                            spacing: 4; Layout.fillHeight: true
                            Rectangle {
                                width: 10; height: 142; radius: 2; color: Theme.bgInput
                                Rectangle {
                                    anchors.bottom: parent.bottom; width: parent.width; radius: 2
                                    height: Math.max(2, parent.height * Math.min(1, audioEngine.meterLeft))
                                    color: audioEngine.meterLeft > 0.9 ? Theme.danger : (audioEngine.meterLeft > 0.72 ? Theme.warning : Theme.success)
                                }
                            }
                            Rectangle {
                                width: 10; height: 142; radius: 2; color: Theme.bgInput
                                Rectangle {
                                    anchors.bottom: parent.bottom; width: parent.width; radius: 2
                                    height: Math.max(2, parent.height * Math.min(1, audioEngine.meterRight))
                                    color: audioEngine.meterRight > 0.9 ? Theme.danger : (audioEngine.meterRight > 0.72 ? Theme.warning : Theme.success)
                                }
                            }
                        }
                        Slider {
                            Layout.fillHeight: true; orientation: Qt.Vertical
                            from: 0; to: 2.0; value: playbackController.masterVolume
                            onMoved: playbackController.masterVolume = value
                        }
                    }
                    Label {
                        text: audioEngine.meterPeakDb.toFixed(1) + " dB"
                        color: audioEngine.clippingDetected ? Theme.danger : Theme.textPrimary
                        font.pixelSize: Theme.fontXs; font.family: Theme.fontMono; Layout.alignment: Qt.AlignHCenter
                    }
                    Button {
                        Layout.fillWidth: true; implicitHeight: 28
                        onClicked: playbackController.muted = !playbackController.muted
                        background: Rectangle { radius: 4; color: playbackController.muted ? Theme.warning : Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { text: playbackController.muted ? "MUTED" : "MUTE"; color: playbackController.muted ? "#071117" : Theme.textSecondary; font.pixelSize: Theme.fontXs; font.weight: Font.Bold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }
        }
        }
    }
}
