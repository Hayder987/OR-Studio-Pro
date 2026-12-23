import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1440
    height: 860
    minimumWidth: 1024
    minimumHeight: 640
    visible: true
    title: appMeta.name + " v" + appMeta.version
    color: "#0B0E14"

    Rectangle {
        anchors.fill: parent
        color: "#0B0E14"

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16
            width: Math.min(parent.width - 80, 680)

            Image {
                source: "qrc:/icons/or_studio_pro.svg"
                Layout.preferredWidth: 72
                Layout.preferredHeight: 72
                Layout.alignment: Qt.AlignHCenter
                fillMode: Image.PreserveAspectFit
            }

            Label {
                text: appMeta.name
                color: "#F1F5F9"
                font.pixelSize: 28
                font.weight: Font.DemiBold
                Layout.alignment: Qt.AlignHCenter
            }

            Label {
                text: "Foundation Initialized — Phase 1 Complete"
                color: "#38BDF8"
                font.pixelSize: 13
                Layout.alignment: Qt.AlignHCenter
            }

            Rectangle {
                Layout.fillWidth: true
                color: "#11151D"
                border.color: "#283040"
                border.width: 1
                radius: 10
                implicitHeight: infoCol.implicitHeight + 28

                ColumnLayout {
                    id: infoCol
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 6

                    Label { text: "CPU: " + hwInfo.cpuName + " (" + hwInfo.logicalCores + " threads)"; color: "#CBD5E1"; font.pixelSize: 12 }
                    Label { text: "RAM: " + (hwInfo.totalRamMB / 1024).toFixed(1) + " GB total / " + (hwInfo.availableRamMB / 1024).toFixed(1) + " GB free"; color: "#CBD5E1"; font.pixelSize: 12 }
                    Label { text: "GPU Backend: " + renderCaps.backendName + " — " + renderCaps.adapterName + " (FL " + renderCaps.featureLevel + ")"; color: "#CBD5E1"; font.pixelSize: 12 }
                    Label { text: "HLSL Compute Self-Test: " + (renderCaps.computeSelfTestPassed ? "PASS" : "SKIP/FAIL"); color: renderCaps.computeSelfTestPassed ? "#34D399" : "#F59E0B"; font.pixelSize: 12 }
                    Label { text: "FFmpeg: " + (hwInfo.ffmpegPath !== "" ? hwInfo.ffmpegPath : "Not detected"); color: "#94A3B8"; font.pixelSize: 11; elide: Text.ElideMiddle; Layout.fillWidth: true }
                    Label { text: "Log: " + appMeta.logPath; color: "#64748B"; font.pixelSize: 11; elide: Text.ElideMiddle; Layout.fillWidth: true }
                }
            }
        }
    }
}
