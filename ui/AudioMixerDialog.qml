import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: mixerDlg
    title: "Audio Studio Mixer"
    modal: false
    anchors.centerIn: parent
    width: 660
    height: 390
    standardButtons: Dialog.Close
    background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // WASAPI Device Selection Row
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Output"; color: Theme.textMuted; font.pixelSize: 10 }
            ComboBox {
                Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                model: audioEngine.outputDevices
                textRole: "name"; valueRole: "id"
                onActivated: audioEngine.selectedOutputDevice = currentValue
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
            }
            Label { text: "Input"; color: Theme.textMuted; font.pixelSize: 10 }
            ComboBox {
                Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                model: audioEngine.inputDevices
                textRole: "name"; valueRole: "id"
                onActivated: audioEngine.selectedInputDevice = currentValue
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
            }
        }

        // Track Channel Strips + Master Bus
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 8

            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                Row {
                    spacing: 8; height: parent.height
                    Repeater {
                        model: timelineModel.tracks
                        Rectangle {
                            required property var modelData
                            visible: modelData.kind === "audio" || modelData.kind === "video"
                            width: visible ? 104 : 0
                            height: 225
                            radius: Theme.radiusMd
                            color: Theme.bgSurface; border.color: Theme.border; border.width: 1
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 7; spacing: 5
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter }
                                Slider {
                                    Layout.alignment: Qt.AlignHCenter; Layout.fillHeight: true
                                    orientation: Qt.Vertical; from: 0; to: 2.0; value: modelData.volume !== undefined ? modelData.volume : 1.0
                                    onMoved: timelineModel.setTrackVolume(modelData.id, value)
                                }
                                Label { text: Math.round((modelData.volume !== undefined ? modelData.volume : 1.0) * 100) + "%"; color: Theme.accentHover; font.pixelSize: 9; font.family: Theme.fontMono; Layout.alignment: Qt.AlignHCenter }
                                RowLayout {
                                    Layout.alignment: Qt.AlignHCenter; spacing: 4
                                    Button {
                                        implicitWidth: 32; implicitHeight: 20; padding: 0
                                        onClicked: timelineModel.toggleTrackMuted(modelData.id)
                                        background: Rectangle { radius: 3; color: modelData.muted ? Theme.warning : Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                                        contentItem: Label { text: "M"; color: modelData.muted ? "#071117" : Theme.textSecondary; font.pixelSize: 9; font.weight: Font.Bold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                    Button {
                                        implicitWidth: 32; implicitHeight: 20; padding: 0
                                        onClicked: timelineModel.toggleTrackSolo(modelData.id)
                                        background: Rectangle { radius: 3; color: modelData.solo ? Theme.accent : Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                                        contentItem: Label { text: "S"; color: modelData.solo ? "#071117" : Theme.textSecondary; font.pixelSize: 9; font.weight: Font.Bold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Master Bus Strip with Live Stereo Peak Meters
            Rectangle {
                Layout.preferredWidth: 128; Layout.fillHeight: true
                radius: Theme.radiusMd; color: "#121826"; border.color: Theme.accent; border.width: 1
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 8; spacing: 5
                    Label { text: "MASTER"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.Bold; Layout.alignment: Qt.AlignHCenter }
                    RowLayout {
                        Layout.fillHeight: true; Layout.alignment: Qt.AlignHCenter; spacing: 8
                        // L/R meter bars
                        Row {
                            spacing: 3; Layout.fillHeight: true
                            Rectangle {
                                width: 8; height: 120; radius: 2; color: Theme.bgInput
                                Rectangle {
                                    anchors.bottom: parent.bottom; width: parent.width; radius: 2
                                    height: Math.max(2, parent.height * audioEngine.meterLeft)
                                    color: audioEngine.meterLeft > 0.9 ? Theme.danger : (audioEngine.meterLeft > 0.7 ? Theme.warning : Theme.success)
                                }
                            }
                            Rectangle {
                                width: 8; height: 120; radius: 2; color: Theme.bgInput
                                Rectangle {
                                    anchors.bottom: parent.bottom; width: parent.width; radius: 2
                                    height: Math.max(2, parent.height * audioEngine.meterRight)
                                    color: audioEngine.meterRight > 0.9 ? Theme.danger : (audioEngine.meterRight > 0.7 ? Theme.warning : Theme.success)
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
                        color: Theme.textPrimary; font.pixelSize: 9; font.family: Theme.fontMono; Layout.alignment: Qt.AlignHCenter
                    }
                    Button {
                        Layout.fillWidth: true; implicitHeight: 22
                        onClicked: playbackController.muted = !playbackController.muted
                        background: Rectangle { radius: 3; color: playbackController.muted ? Theme.warning : Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { text: playbackController.muted ? "MUTED" : "MUTE"; color: playbackController.muted ? "#071117" : Theme.textSecondary; font.pixelSize: 9; font.weight: Font.Bold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }
        }
    }
}
