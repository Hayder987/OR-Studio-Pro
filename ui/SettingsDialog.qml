import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dlg
    title: "Preferences & Hardware Settings"
    modal: true
    anchors.centerIn: parent
    width: 520
    background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }

    ColumnLayout {
        width: parent.width; spacing: 12

        Label { text: "GRAPHICS & HARDWARE"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.7 }
        CheckBox {
            text: "Enable Direct3D 11 Hardware Acceleration (restart required)"
            checked: appSettings.hardwareAcceleration
            onToggled: { appSettings.hardwareAcceleration = checked; appSettings.sync(); }
        }
        Label { text: "Preferred GPU Adapter (restart required)"; color: Theme.textSecondary; font.pixelSize: 11 }
        ComboBox {
            Layout.fillWidth: true; implicitHeight: 32
            model: {
                var arr = ["Auto (highest dedicated VRAM)"];
                var gs = hwInfo.gpus;
                for (var i = 0; i < gs.length; ++i) arr.push("[" + gs[i].index + "] " + gs[i].name + " (" + gs[i].dedicatedVramMB + " MB VRAM)");
                return arr;
            }
            currentIndex: Math.min(appSettings.preferredGpuIndex + 1, count - 1)
            onActivated: function(idx) { appSettings.preferredGpuIndex = idx - 1; appSettings.sync(); }
        }

        Label { text: "PROJECT & AUTOSAVE"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.7; Layout.topMargin: 6 }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "Autosave Interval (seconds)"; color: Theme.textSecondary; font.pixelSize: 11; Layout.fillWidth: true }
            SpinBox {
                from: 15; to: 600; stepSize: 15
                value: appSettings.autosaveIntervalSec
                onValueModified: { appSettings.autosaveIntervalSec = value; appSettings.sync(); }
            }
        }

        Label { text: "DETECTED SYSTEM ENVIRONMENT"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.7; Layout.topMargin: 6 }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: envCol.implicitHeight + 16
            radius: Theme.radiusMd; color: Theme.bgInput; border.color: Theme.border; border.width: 1
            ColumnLayout {
                id: envCol; anchors.fill: parent; anchors.margins: 8; spacing: 4
                Label { text: "CPU: " + hwInfo.cpuName + " (" + hwInfo.logicalCores + " threads)"; color: Theme.textSecondary; font.pixelSize: 10 }
                Label { text: "Active Renderer: " + renderCaps.statusMessage; color: Theme.textSecondary; font.pixelSize: 10 }
                Label { text: "FFmpeg: " + (hwInfo.ffmpegPath !== "" ? "Detected" : "Missing"); color: hwInfo.ffmpegPath !== "" ? Theme.success : Theme.warning; font.pixelSize: 10 }
                Label { text: "AI CLIs: " + (hwInfo.detectedAiClis.length > 0 ? hwInfo.detectedAiClis.join(", ") : "None detected"); color: Theme.textSecondary; font.pixelSize: 10 }
                Label { text: appMeta.copyright; color: Theme.textMuted; font.pixelSize: 9; Layout.topMargin: 4 }
            }
        }
    }
    standardButtons: Dialog.Close
}
