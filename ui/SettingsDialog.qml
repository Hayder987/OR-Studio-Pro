import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dlg
    title: "Preferences & Hardware Settings"
    modal: true
    anchors.centerIn: parent
    width: 600
    height: 550
    padding: 0
    background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }
    header: Rectangle {
        height: 46; color: Theme.bgSurface; radius: Theme.radiusLg
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 12; color: Theme.bgSurface }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: Theme.border }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 10
            Label { text: dlg.title; color: Theme.textPrimary; font.pixelSize: Theme.fontLg; font.weight: Font.DemiBold; Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30; padding: 0
                onClicked: dlg.close()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
        }
    }
    footer: Rectangle {
        height: 48; color: Theme.bgSurface; radius: Theme.radiusLg
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 12; color: Theme.bgSurface }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.border }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16
            Label { text: "Changes are saved automatically."; color: Theme.textMuted; font.pixelSize: Theme.fontXs; Layout.fillWidth: true }
            Button {
                implicitHeight: 32; leftPadding: 18; rightPadding: 18
                onClicked: dlg.close()
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: Label { text: "Close"; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }
    }

    contentItem: Item {
        clip: true
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 12

            Label { text: "GRAPHICS & HARDWARE"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.Bold; font.letterSpacing: 0.7 }
            CheckBox {
                id: hwChk
                text: "Enable Direct3D 11 Hardware Acceleration (restart required)"
                checked: appSettings.hardwareAcceleration
                onToggled: { appSettings.hardwareAcceleration = checked; appSettings.sync(); }
                indicator: Rectangle {
                    implicitWidth: 16; implicitHeight: 16; radius: 3; y: (parent.height - height) / 2
                    color: hwChk.checked ? Theme.accent : Theme.bgInput
                    border.color: hwChk.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1
                    Rectangle { visible: hwChk.checked; width: 7; height: 7; radius: 1.5; anchors.centerIn: parent; color: "#071117" }
                }
                contentItem: Label { leftPadding: 26; text: hwChk.text; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; verticalAlignment: Text.AlignVCenter }
            }
            Label { text: "Preferred GPU Adapter (restart required)"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
            ComboBox {
                Layout.fillWidth: true; implicitHeight: 36; font.pixelSize: Theme.fontMd
                model: {
                    var arr = ["Auto (highest dedicated VRAM)"];
                    var gs = hwInfo.gpus;
                    for (var i = 0; i < gs.length; ++i) arr.push("[" + gs[i].index + "] " + gs[i].name + " (" + gs[i].dedicatedVramMB + " MB VRAM)");
                    return arr;
                }
                currentIndex: Math.min(appSettings.preferredGpuIndex + 1, count - 1)
                onActivated: function(idx) { appSettings.preferredGpuIndex = idx - 1; appSettings.sync(); }
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: parent.activeFocus ? Theme.accent : Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 10; rightPadding: 24; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 12; height: 12; x: parent.width - 18; y: (parent.height - 12) / 2 }
            }

            Label { text: "PROJECT & AUTOSAVE"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.Bold; font.letterSpacing: 0.7; Layout.topMargin: 4 }
            CheckBox {
                id: restoreChk
                text: "Restore last working project on startup"
                checked: appSettings.restoreLastProject
                onToggled: { appSettings.restoreLastProject = checked; appSettings.sync(); }
                indicator: Rectangle {
                    implicitWidth: 16; implicitHeight: 16; radius: 3; y: (parent.height - height) / 2
                    color: restoreChk.checked ? Theme.accent : Theme.bgInput
                    border.color: restoreChk.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1
                    Rectangle { visible: restoreChk.checked; width: 7; height: 7; radius: 1.5; anchors.centerIn: parent; color: "#071117" }
                }
                contentItem: Label { leftPadding: 26; text: restoreChk.text; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; verticalAlignment: Text.AlignVCenter }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Autosave Interval (seconds)"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd; Layout.fillWidth: true }
                SpinBox {
                    from: 15; to: 600; stepSize: 15
                    value: appSettings.autosaveIntervalSec
                    onValueModified: { appSettings.autosaveIntervalSec = value; appSettings.sync(); }
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                    contentItem: TextInput {
                        text: parent.textFromValue(parent.value, parent.locale)
                        color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.family: Theme.fontMono
                        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; readOnly: true
                    }
                    up.indicator: Rectangle {
                        x: parent.width - width; height: parent.height; width: 28; radius: Theme.radiusSm
                        color: parent.up.pressed ? Theme.bgHover : Theme.bgRaised; border.color: Theme.border; border.width: 1
                        Label { anchors.centerIn: parent; text: "+"; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; font.weight: Font.Bold }
                    }
                    down.indicator: Rectangle {
                        x: 0; height: parent.height; width: 28; radius: Theme.radiusSm
                        color: parent.down.pressed ? Theme.bgHover : Theme.bgRaised; border.color: Theme.border; border.width: 1
                        Label { anchors.centerIn: parent; text: "−"; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; font.weight: Font.Bold }
                    }
                }
            }

            Label { text: "DETECTED SYSTEM ENVIRONMENT"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.Bold; font.letterSpacing: 0.7; Layout.topMargin: 4 }
            Rectangle {
                Layout.fillWidth: true; implicitHeight: envCol.implicitHeight + 18
                radius: Theme.radiusMd; color: Theme.bgInput; border.color: Theme.border; border.width: 1
                ColumnLayout {
                    id: envCol; anchors.fill: parent; anchors.margins: 10; spacing: 5
                    Label { text: "CPU: " + hwInfo.cpuName + " (" + hwInfo.logicalCores + " threads)"; color: Theme.textSecondary; font.pixelSize: Theme.fontSm }
                    Label { text: "Active Renderer: " + renderCaps.statusMessage; color: Theme.textSecondary; font.pixelSize: Theme.fontSm }
                    Label { text: "FFmpeg: " + (hwInfo.ffmpegPath !== "" ? "Detected" : "Missing"); color: hwInfo.ffmpegPath !== "" ? Theme.success : Theme.warning; font.pixelSize: Theme.fontSm }
                    Label { text: "AI CLIs: " + (hwInfo.detectedAiClis.length > 0 ? hwInfo.detectedAiClis.join(", ") : "None detected"); color: Theme.textSecondary; font.pixelSize: Theme.fontSm }
                    Label { text: appMeta.copyright; color: Theme.textMuted; font.pixelSize: Theme.fontXs; Layout.topMargin: 4 }
                }
            }
            Item { Layout.fillHeight: true }
        }
    }
}
