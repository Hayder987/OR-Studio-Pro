import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Rectangle {
    id: welcome
    color: Theme.bgRoot

    signal openProjectRequested()
    signal projectReady()
    signal openSettingsRequested()

    property string searchQuery: ""
    property string errorBanner: ""

    onVisibleChanged: {
        if (visible) {
            projectModel.refreshRecentProjects();
            errorBanner = "";
        }
    }

    FolderDialog {
        id: browseDirDlg
        title: "Choose Project Save Directory"
        onAccepted: {
            var p = projectModel.normalizeLocalPath(selectedFolder.toString());
            if (p !== "") {
                npDir.text = p;
                appSettings.lastProjectDir = p;
                appSettings.sync();
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 36
        spacing: 22

        // Top Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Image {
                source: "qrc:/icons/or_studio_pro.svg"
                Layout.preferredWidth: 48; Layout.preferredHeight: 48
                fillMode: Image.PreserveAspectFit
            }
            ColumnLayout {
                spacing: 2
                Label { text: appMeta.name; color: Theme.textPrimary; font.pixelSize: Theme.fontTitle; font.weight: Font.Bold }
                Label { text: "AI-Powered Professional Video Editing Suite · v" + appMeta.version; color: Theme.textMuted; font.pixelSize: Theme.fontBase }
            }
            Item { Layout.fillWidth: true }
            Button {
                implicitHeight: 38; leftPadding: 16; rightPadding: 16
                onClicked: welcome.openSettingsRequested()
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: RowLayout {
                    spacing: 8
                    OrIcon { name: "settings"; color: Theme.textSecondary; width: 16; height: 16 }
                    Label { text: "Settings"; color: Theme.textPrimary; font.pixelSize: Theme.fontMd }
                }
            }
        }

        // Error feedback banner (if opening/creating a project fails)
        Rectangle {
            visible: welcome.errorBanner !== ""
            Layout.fillWidth: true
            implicitHeight: 46
            radius: Theme.radiusMd
            color: "#2C1618"
            border.color: Theme.danger
            border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 10
                OrIcon { name: "warning"; color: Theme.danger; width: 18; height: 18 }
                Label { text: welcome.errorBanner; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; Layout.fillWidth: true; elide: Text.ElideMiddle }
                ToolButton {
                    implicitWidth: 28; implicitHeight: 28
                    onClicked: welcome.errorBanner = ""
                    contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 12; height: 12; anchors.centerIn: parent }
                }
            }
        }

        // Crash recovery banner if autosaves exist
        Rectangle {
            visible: projectModel.recoveryEntries.length > 0
            Layout.fillWidth: true
            implicitHeight: 54
            radius: Theme.radiusMd
            color: "#1F2937"
            border.color: Theme.warning
            border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.margins: 12; spacing: 10
                Label {
                    text: "Unsaved session recovery available: " + (projectModel.recoveryEntries.length > 0 ? projectModel.recoveryEntries[0].projectName : "")
                    color: Theme.textPrimary; font.pixelSize: Theme.fontBase; Layout.fillWidth: true
                }
                Button {
                    implicitHeight: 32; leftPadding: 14; rightPadding: 14
                    onClicked: {
                        if (projectModel.recoverProject(projectModel.recoveryEntries[0].projectId)) {
                            welcome.projectReady();
                        } else {
                            welcome.errorBanner = projectModel.lastError || "Failed to recover session.";
                        }
                    }
                    background: Rectangle { radius: 5; color: Theme.warning }
                    contentItem: Label { text: "Recover"; color: "#0B0E14"; font.pixelSize: Theme.fontMd; font.weight: Font.Bold }
                }
                Button {
                    implicitHeight: 32; leftPadding: 14; rightPadding: 14
                    onClicked: projectModel.discardRecovery(projectModel.recoveryEntries[0].projectId)
                    background: Rectangle { radius: 5; color: "transparent"; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: Label { text: "Discard"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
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
                Layout.preferredWidth: 370
                Layout.minimumWidth: 340
                Layout.maximumWidth: 400
                Layout.alignment: Qt.AlignTop
                spacing: 12

                Button {
                    Layout.fillWidth: true; implicitHeight: 52
                    onClicked: {
                        if (npDir.text.trim() === "") {
                            npDir.text = appSettings.lastProjectDir || projectModel.defaultProjectsDir();
                        }
                        npError.text = "";
                        newProjDialog.open();
                    }
                    background: Rectangle { radius: Theme.radiusMd; color: parent.hovered ? Theme.exportBlueHover : Theme.exportBlue }
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent; spacing: 8
                            OrIcon { name: "plus"; color: Theme.exportText; width: 18; height: 18; strokeWidth: 2.2; anchors.verticalCenter: parent.verticalCenter }
                            Label { text: "New Project"; color: Theme.exportText; font.pixelSize: Theme.fontLg; font.weight: Font.Bold; anchors.verticalCenter: parent.verticalCenter }
                        }
                    }
                }
                Button {
                    Layout.fillWidth: true; implicitHeight: 46
                    onClicked: welcome.openProjectRequested()
                    background: Rectangle { radius: Theme.radiusMd; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent; spacing: 8
                            OrIcon { name: "folder"; color: Theme.textPrimary; width: 17; height: 17; anchors.verticalCenter: parent.verticalCenter }
                            Label { text: "Open Project (.orsp)..."; color: Theme.textPrimary; font.pixelSize: Theme.fontBase; anchors.verticalCenter: parent.verticalCenter }
                        }
                    }
                }

                Label { text: "STARTER TEMPLATES"; color: Theme.textMuted; font.pixelSize: Theme.fontSm; font.weight: Font.Bold; font.letterSpacing: 0.7; Layout.topMargin: 12 }

                Repeater {
                    model: [
                        { label: "YouTube 1080p", sub: "1920 × 1080 · 30 fps · 16:9", w: 1920, h: 1080, fps: 30 },
                        { label: "YouTube 4K 60", sub: "3840 × 2160 · 60 fps · 16:9", w: 3840, h: 2160, fps: 60 },
                        { label: "Shorts / Reels", sub: "1080 × 1920 · 30 fps · 9:16", w: 1080, h: 1920, fps: 30 }
                    ]
                    Button {
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 62
                        onClicked: {
                            var ok = projectModel.createProject({ name: modelData.label, width: modelData.w, height: modelData.h, fpsNum: modelData.fps, fpsDen: 1 });
                            if (ok) welcome.projectReady();
                            else welcome.errorBanner = projectModel.lastError;
                        }
                        background: Rectangle { radius: Theme.radiusMd; color: parent.hovered ? Theme.bgHover : Theme.bgPanel; border.color: Theme.border; border.width: 1 }
                        contentItem: Item {
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14; spacing: 12
                                OrIcon { name: "video"; color: Theme.accentHover; width: 20; height: 20 }
                                ColumnLayout {
                                    spacing: 2; Layout.fillWidth: true
                                    Label { text: modelData.label; color: Theme.textPrimary; font.pixelSize: Theme.fontBase; font.weight: Font.DemiBold }
                                    Label { text: modelData.sub; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.family: Theme.fontMono }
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
                    anchors.fill: parent; anchors.margins: 20; spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Recent Projects"; color: Theme.textPrimary; font.pixelSize: Theme.fontXl; font.weight: Font.DemiBold; Layout.fillWidth: true }
                        TextField {
                            implicitWidth: 260; implicitHeight: 34
                            placeholderText: "Search projects..."
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary; font.pixelSize: Theme.fontMd
                            leftPadding: 32
                            onTextChanged: welcome.searchQuery = text
                            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: parent.activeFocus ? Theme.accent : Theme.border; border.width: 1 }
                            OrIcon { name: "search"; color: Theme.textMuted; width: 14; height: 14; anchors.left: parent.left; anchors.leftMargin: 10; anchors.verticalCenter: parent.verticalCenter }
                        }
                    }

                    Label {
                        visible: recentPanel.filteredRecent.length === 0
                        text: welcome.searchQuery === "" ? "No recent projects yet. Create a new project or pick a template to begin." : "No projects match '" + welcome.searchQuery + "'."
                        color: Theme.textMuted; font.pixelSize: Theme.fontBase
                        Layout.alignment: Qt.AlignCenter; Layout.fillHeight: true
                    }

                    ListView {
                        visible: recentPanel.filteredRecent.length > 0
                        Layout.fillWidth: true; Layout.fillHeight: true
                        clip: true; spacing: 8
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 10 }
                        model: recentPanel.filteredRecent
                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width - 10; height: 64; radius: Theme.radiusMd
                            color: recHover.containsMouse ? Theme.bgHover : Theme.bgSurface
                            border.color: recHover.containsMouse ? Theme.selectionBorder : Theme.border; border.width: 1
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 12; spacing: 12
                                OrIcon { name: "folder"; color: modelData.exists ? Theme.accentHover : Theme.warning; width: 22; height: 22 }
                                ColumnLayout {
                                    spacing: 2; Layout.fillWidth: true
                                    Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: Theme.fontBase; font.weight: Font.DemiBold }
                                    Label { text: modelData.path + (modelData.exists ? "" : " (missing)"); color: modelData.exists ? Theme.textMuted : Theme.warning; font.pixelSize: Theme.fontXs; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                }
                                Button {
                                    visible: modelData.exists === true
                                    implicitHeight: 30; leftPadding: 12; rightPadding: 12; z: 2
                                    onClicked: {
                                        if (projectModel.openProject(modelData.path)) {
                                            welcome.projectReady();
                                        } else {
                                            welcome.errorBanner = projectModel.lastError || ("Failed to open: " + modelData.path);
                                        }
                                    }
                                    background: Rectangle { radius: 5; color: parent.hovered ? Theme.accentHover : Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                                    contentItem: Label { text: "Open"; color: parent.hovered ? Theme.accentText : Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold }
                                }
                                ToolButton {
                                    implicitWidth: 30; implicitHeight: 30; z: 2
                                    ToolTip.visible: hovered; ToolTip.text: "Remove from recent"
                                    onClicked: projectModel.removeRecentProject(modelData.path)
                                    background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgRaised : "transparent" }
                                    contentItem: OrIcon { name: "close"; color: Theme.textMuted; width: 14; height: 14; anchors.centerIn: parent }
                                }
                            }
                            MouseArea {
                                id: recHover; anchors.fill: parent; anchors.rightMargin: 108; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (projectModel.openProject(modelData.path)) {
                                        welcome.projectReady();
                                    } else {
                                        welcome.errorBanner = projectModel.lastError || ("Could not open project: " + modelData.path);
                                    }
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
            Label { text: renderCaps.backendName + " · " + renderCaps.adapterName + " (FL " + renderCaps.featureLevel + ")"; color: Theme.textMuted; font.pixelSize: Theme.fontXs }
            Item { Layout.fillWidth: true }
            Label { text: appMeta.copyright; color: Theme.textMuted; font.pixelSize: Theme.fontXs }
        }
    }

    // New Project Dialog with Save Location & Browse Button
    Dialog {
        id: newProjDialog
        title: "Create New Project"
        modal: true
        anchors.centerIn: parent
        width: 540
        background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }

        ColumnLayout {
            width: parent.width; spacing: 12
            Label { text: "Project Name"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
            TextField {
                id: npName; Layout.fillWidth: true; implicitHeight: 38; text: "Untitled Project"
                color: Theme.textPrimary; font.pixelSize: Theme.fontBase
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: parent.activeFocus ? Theme.accent : Theme.border; border.width: 1 }
            }

            Label { text: "Save Directory"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                TextField {
                    id: npDir
                    Layout.fillWidth: true; implicitHeight: 38
                    text: appSettings.lastProjectDir || projectModel.defaultProjectsDir()
                    color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.family: Theme.fontMono
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: parent.activeFocus ? Theme.accent : Theme.border; border.width: 1 }
                }
                Button {
                    implicitHeight: 38; leftPadding: 14; rightPadding: 14
                    onClicked: browseDirDlg.open()
                    ToolTip.visible: hovered; ToolTip.text: "Select folder to save your .orsp project"
                    background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: RowLayout {
                        spacing: 6
                        OrIcon { name: "folder"; color: Theme.accentHover; width: 15; height: 15 }
                        Label { text: "Browse..."; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; font.weight: Font.Medium }
                    }
                }
            }
            Label {
                text: "Will save to: " + npDir.text + "/" + (npName.text.trim() || "Untitled Project") + ".orsp"
                color: Theme.textMuted; font.pixelSize: Theme.fontXs; elide: Text.ElideMiddle; Layout.fillWidth: true
            }
            Label {
                id: npError; visible: text !== ""; color: Theme.danger; font.pixelSize: Theme.fontSm; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true; spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Resolution"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
                    ComboBox {
                        id: npRes; Layout.fillWidth: true; implicitHeight: 36; font.pixelSize: Theme.fontSm
                        model: ["1920x1080 (16:9)", "3840x2160 (16:9)", "1080x1920 (9:16)", "1280x720 (16:9)"]
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Frame Rate"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
                    ComboBox {
                        id: npFps; Layout.fillWidth: true; implicitHeight: 36; font.pixelSize: Theme.fontSm
                        model: ["24", "25", "30", "59.94", "60"]
                        currentIndex: 2
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Color Space"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
                    ComboBox { id: npColor; Layout.fillWidth: true; implicitHeight: 36; font.pixelSize: Theme.fontSm; model: ["Rec.709", "Rec.2020 (PQ)", "sRGB"] }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Label { text: "Audio Rate"; color: Theme.textSecondary; font.pixelSize: Theme.fontMd }
                    ComboBox { id: npAudio; Layout.fillWidth: true; implicitHeight: 36; font.pixelSize: Theme.fontSm; model: ["48000 Hz", "44100 Hz"] }
                }
            }
        }
        footer: DialogButtonBox {
            standardButtons: Dialog.Ok | Dialog.Cancel
            background: Rectangle { color: "transparent" }
            onRejected: newProjDialog.close()
            onAccepted: {
                var res = npRes.currentIndex;
                var w = res === 1 ? 3840 : (res === 2 ? 1080 : (res === 3 ? 1280 : 1920));
                var h = res === 1 ? 2160 : (res === 2 ? 1920 : (res === 3 ? 720 : 1080));
                var fpsNum = npFps.currentText === "59.94" ? 60000 : parseInt(npFps.currentText);
                var fpsDen = npFps.currentText === "59.94" ? 1001 : 1;
                var sr = npAudio.currentIndex === 1 ? 44100 : 48000;
                var dir = npDir.text.trim();
                var ok = projectModel.createProject({
                    name: npName.text.trim() || "Untitled Project",
                    location: dir,
                    width: w, height: h, fpsNum: fpsNum, fpsDen: fpsDen,
                    colorSpace: npColor.currentText, sampleRate: sr
                });
                if (ok) {
                    if (dir !== "") { appSettings.lastProjectDir = dir; appSettings.sync(); }
                    newProjDialog.close();
                    welcome.projectReady();
                } else {
                    npError.text = projectModel.lastError || "Failed to create project.";
                }
            }
        }
    }
}
