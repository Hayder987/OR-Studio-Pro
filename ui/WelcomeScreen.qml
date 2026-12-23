import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: welcome
    color: Theme.bgRoot

    signal openProjectRequested()
    signal projectReady()
    signal openSettingsRequested()

    property string searchQuery: ""

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 36
        spacing: 24

        // Top Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Image {
                source: "qrc:/icons/or_studio_pro.svg"
                Layout.preferredWidth: 42; Layout.preferredHeight: 42
                fillMode: Image.PreserveAspectFit
            }
            ColumnLayout {
                spacing: 1
                Label { text: appMeta.name; color: Theme.textPrimary; font.pixelSize: 22; font.weight: Font.Bold }
                Label { text: "AI-Powered Professional Video Editing Suite · v" + appMeta.version; color: Theme.textMuted; font.pixelSize: 12 }
            }
            Item { Layout.fillWidth: true }
            Button {
                implicitHeight: 34; leftPadding: 14; rightPadding: 14
                onClicked: welcome.openSettingsRequested()
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: RowLayout {
                    spacing: 6
                    OrIcon { name: "settings"; color: Theme.textSecondary; width: 14; height: 14 }
                    Label { text: "Settings"; color: Theme.textPrimary; font.pixelSize: 12 }
                }
            }
        }

        // Crash recovery banner if autosaves exist
        Rectangle {
            visible: projectModel.recoveryEntries.length > 0
            Layout.fillWidth: true
            implicitHeight: 48
            radius: Theme.radiusMd
            color: "#1F2937"
            border.color: Theme.warning
            border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 10
                Label {
                    text: "Unsaved session recovery available: " + (projectModel.recoveryEntries.length > 0 ? projectModel.recoveryEntries[0].projectName : "")
                    color: Theme.textPrimary; font.pixelSize: 12; Layout.fillWidth: true
                }
                Button {
                    text: "Recover"
                    onClicked: {
                        if (projectModel.recoverProject(projectModel.recoveryEntries[0].projectId)) welcome.projectReady();
                    }
                    background: Rectangle { radius: 4; color: Theme.warning }
                    contentItem: Label { text: "Recover"; color: "#0B0E14"; font.pixelSize: 11; font.weight: Font.Bold }
                }
                Button {
                    text: "Discard"
                    onClicked: projectModel.discardRecovery(projectModel.recoveryEntries[0].projectId)
                    background: Rectangle { radius: 4; color: "transparent"; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: Label { text: "Discard"; color: Theme.textSecondary; font.pixelSize: 11 }
                }
            }
        }

        // Main 2-column content: Create / Actions on left, Recent Projects on right
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 28

            // Left column: Actions + Quick Templates
            ColumnLayout {
                Layout.fillWidth: false
                Layout.preferredWidth: 340
                Layout.minimumWidth: 320
                Layout.maximumWidth: 360
                Layout.alignment: Qt.AlignTop
                spacing: 12

                Button {
                    Layout.fillWidth: true; implicitHeight: 48
                    onClicked: newProjDialog.open()
                    background: Rectangle { radius: Theme.radiusMd; color: parent.hovered ? Theme.accentHover : Theme.accent }
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent; spacing: 8
                            OrIcon { name: "plus"; color: Theme.accentText; width: 16; height: 16; strokeWidth: 2.2; anchors.verticalCenter: parent.verticalCenter }
                            Label { text: "New Project"; color: Theme.accentText; font.pixelSize: 14; font.weight: Font.Bold; anchors.verticalCenter: parent.verticalCenter }
                        }
                    }
                }
                Button {
                    Layout.fillWidth: true; implicitHeight: 42
                    onClicked: welcome.openProjectRequested()
                    background: Rectangle { radius: Theme.radiusMd; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent; spacing: 8
                            OrIcon { name: "folder"; color: Theme.textPrimary; width: 15; height: 15; anchors.verticalCenter: parent.verticalCenter }
                            Label { text: "Open Project (.orsp)..."; color: Theme.textPrimary; font.pixelSize: 13; anchors.verticalCenter: parent.verticalCenter }
                        }
                    }
                }

                Label { text: "STARTER TEMPLATES"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.7; Layout.topMargin: 12 }

                Repeater {
                    model: [
                        { label: "YouTube 1080p", sub: "1920 × 1080 · 30 fps · 16:9", w: 1920, h: 1080, fps: 30 },
                        { label: "YouTube 4K 60", sub: "3840 × 2160 · 60 fps · 16:9", w: 3840, h: 2160, fps: 60 },
                        { label: "Shorts / Reels", sub: "1080 × 1920 · 30 fps · 9:16", w: 1080, h: 1920, fps: 30 }
                    ]
                    Button {
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 54
                        onClicked: {
                            projectModel.createProject({ name: modelData.label, width: modelData.w, height: modelData.h, fpsNum: modelData.fps, fpsDen: 1 });
                            welcome.projectReady();
                        }
                        background: Rectangle { radius: Theme.radiusMd; color: parent.hovered ? Theme.bgHover : Theme.bgPanel; border.color: Theme.border; border.width: 1 }
                        contentItem: Item {
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12; spacing: 10
                                OrIcon { name: "video"; color: Theme.accentHover; width: 18; height: 18 }
                                ColumnLayout {
                                    spacing: 1; Layout.fillWidth: true
                                    Label { text: modelData.label; color: Theme.textPrimary; font.pixelSize: 12; font.weight: Font.DemiBold }
                                    Label { text: modelData.sub; color: Theme.textMuted; font.pixelSize: 10; font.family: Theme.fontMono }
                                }
                            }
                        }
                    }
                }
            }

            // Right column: Recent projects + Search
            Rectangle {
                id: recentPanel
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radiusLg
                color: Theme.bgPanel
                border.color: Theme.border
                border.width: 1

                readonly property var filteredRecent: projectModel.searchRecentProjects(welcome.searchQuery)

                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 18; spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Recent Projects"; color: Theme.textPrimary; font.pixelSize: 15; font.weight: Font.DemiBold; Layout.fillWidth: true }
                        TextField {
                            implicitWidth: 240; implicitHeight: 30
                            placeholderText: "Search projects..."
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary; font.pixelSize: 11
                            leftPadding: 28
                            onTextChanged: welcome.searchQuery = text
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                            OrIcon { name: "search"; color: Theme.textMuted; width: 12; height: 12; anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter }
                        }
                    }

                    Label {
                        visible: recentPanel.filteredRecent.length === 0
                        text: welcome.searchQuery === "" ? "No recent projects yet. Create a new project or pick a template to begin." : "No projects match '" + welcome.searchQuery + "'."
                        color: Theme.textMuted; font.pixelSize: 12
                        Layout.alignment: Qt.AlignCenter; Layout.fillHeight: true
                    }

                    ListView {
                        visible: recentPanel.filteredRecent.length > 0
                        Layout.fillWidth: true; Layout.fillHeight: true
                        clip: true; spacing: 6
                        model: recentPanel.filteredRecent
                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width; height: 52; radius: Theme.radiusMd
                            color: recHover.containsMouse ? Theme.bgHover : Theme.bgSurface
                            border.color: Theme.border; border.width: 1
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 10
                                OrIcon { name: "folder"; color: modelData.exists ? Theme.accentHover : Theme.warning; width: 18; height: 18 }
                                ColumnLayout {
                                    spacing: 1; Layout.fillWidth: true
                                    Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: 12; font.weight: Font.DemiBold }
                                    Label { text: modelData.path + (modelData.exists ? "" : " (missing)"); color: modelData.exists ? Theme.textMuted : Theme.warning; font.pixelSize: 10; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                }
                                ToolButton {
                                    implicitWidth: 26; implicitHeight: 26; z: 2
                                    ToolTip.visible: hovered; ToolTip.text: "Remove from recent"
                                    onClicked: projectModel.removeRecentProject(modelData.path)
                                    background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgRaised : "transparent" }
                                    contentItem: OrIcon { name: "close"; color: Theme.textMuted; width: 12; height: 12; anchors.centerIn: parent }
                                }
                            }
                            MouseArea {
                                id: recHover; anchors.fill: parent; anchors.rightMargin: 34; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (projectModel.openProject(modelData.path)) welcome.projectReady();
                                }
                            }
                        }
                    }
                }
            }
        }

        // Bottom hardware/copyright status bar
        RowLayout {
            Layout.fillWidth: true
            Label { text: renderCaps.backendName + " · " + renderCaps.adapterName + " (FL " + renderCaps.featureLevel + ")"; color: Theme.textMuted; font.pixelSize: 10 }
            Item { Layout.fillWidth: true }
            Label { text: appMeta.copyright; color: Theme.textMuted; font.pixelSize: 10 }
        }
    }

    // New Project Dialog
    Dialog {
        id: newProjDialog
        title: "Create New Project"
        modal: true
        anchors.centerIn: parent
        width: 440
        background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }

        ColumnLayout {
            width: parent.width; spacing: 10
            Label { text: "Project Name"; color: Theme.textSecondary; font.pixelSize: 11 }
            TextField {
                id: npName; Layout.fillWidth: true; implicitHeight: 34; text: "Untitled Project"
                color: Theme.textPrimary
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Resolution"; color: Theme.textSecondary; font.pixelSize: 11 }
                    ComboBox {
                        id: npRes; Layout.fillWidth: true; implicitHeight: 32
                        model: ["1920x1080 (16:9)", "3840x2160 (16:9)", "1080x1920 (9:16)", "1280x720 (16:9)"]
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Frame Rate"; color: Theme.textSecondary; font.pixelSize: 11 }
                    ComboBox {
                        id: npFps; Layout.fillWidth: true; implicitHeight: 32
                        model: ["24", "25", "30", "59.94", "60"]
                        currentIndex: 2
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Color Space"; color: Theme.textSecondary; font.pixelSize: 11 }
                    ComboBox { id: npColor; Layout.fillWidth: true; implicitHeight: 32; model: ["Rec.709", "Rec.2020 (PQ)", "sRGB"] }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Audio Rate"; color: Theme.textSecondary; font.pixelSize: 11 }
                    ComboBox { id: npAudio; Layout.fillWidth: true; implicitHeight: 32; model: ["48000 Hz", "44100 Hz"] }
                }
            }
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            var res = npRes.currentIndex;
            var w = res === 1 ? 3840 : (res === 2 ? 1080 : (res === 3 ? 1280 : 1920));
            var h = res === 1 ? 2160 : (res === 2 ? 1920 : (res === 3 ? 720 : 1080));
            var fpsNum = npFps.currentText === "59.94" ? 60000 : parseInt(npFps.currentText);
            var fpsDen = npFps.currentText === "59.94" ? 1001 : 1;
            var sr = npAudio.currentIndex === 1 ? 44100 : 48000;
            projectModel.createProject({ name: npName.text, width: w, height: h, fpsNum: fpsNum, fpsDen: fpsDen, colorSpace: npColor.currentText, sampleRate: sr });
            welcome.projectReady();
        }
    }
}
