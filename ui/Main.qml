import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "qrc:/ui"

ApplicationWindow {
    id: root
    width: 1480
    height: 900
    minimumWidth: 1080
    minimumHeight: 680
    visible: true
    title: projectModel.hasProject
           ? (projectModel.projectName + (commandStack.dirty ? " *" : "") + " — " + appMeta.name)
           : (appMeta.name + " v" + appMeta.version)
    color: Theme.bgRoot

    property bool showWelcome: !projectModel.hasProject
    property bool showLeftPanel: true
    property bool showInspector: true
    property bool showTimeline: true
    property bool monitorMaximized: false
    property bool _savedLeft: true
    property bool _savedInsp: true
    property bool _savedTimeline: true
    property string activeCategory: "media"

    readonly property var activeRecoveryEntry: {
        var entries = projectModel.recoveryEntries;
        if (!entries || entries.length === 0) return null;
        for (var i = 0; i < entries.length; ++i) {
            var e = entries[i];
            if (!(e.projectId === projectModel.projectId && projectModel.lastSavedText === "recovered (unsaved)")) {
                return e;
            }
        }
        return null;
    }

    // Preserve recovery autosave safely on window close without overwriting user project file
    onClosing: function(close) {
        if (projectModel.hasProject) {
            playbackController.pause();
            projectModel.preserveRecoveryOnExit();
        }
        appSettings.sync();
        close.accepted = true;
    }

    // Shared custom drag state for rock-solid drag-and-drop (Media, Text, Effects, Stickers, Transitions)
    property var activeAssetDrag: null // { kind: "media"|"text"|"effect"|"sticker"|"transition", id, label }
    property real assetDragX: 0
    property real assetDragY: 0

    function beginAssetDrag(item, winX, winY) {
        activeAssetDrag = item;
        assetDragX = winX;
        assetDragY = winY;
    }
    function updateAssetDrag(winX, winY) {
        assetDragX = winX;
        assetDragY = winY;
    }
    function finishAssetDrag(winX, winY) {
        if (!activeAssetDrag) return;
        var item = activeAssetDrag;
        activeAssetDrag = null;
        if (!timelinePanel || !timelinePanel.visible) return;
        var pt = timelinePanel.mapFromItem(root.contentItem, winX, winY);
        if (pt.x >= 0 && pt.y >= 0 && pt.x <= timelinePanel.width && pt.y <= timelinePanel.height) {
            timelinePanel.handleAssetDrop(item);
        }
    }

    // Global keyboard shortcuts
    Shortcut { sequence: "Ctrl+Z"; onActivated: commandStack.undo() }
    Shortcut { sequence: "Ctrl+Y"; onActivated: commandStack.redo() }
    Shortcut { sequence: "Ctrl+S"; onActivated: if (projectModel.hasProject) projectModel.saveProject() }
    Shortcut { sequence: "Ctrl+B"; onActivated: if (projectModel.hasProject) timelineModel.splitClipAtPlayhead("") }
    Shortcut { sequence: "Delete"; onActivated: if (projectModel.hasProject) timelineModel.deleteSelectedClip(timelineModel.rippleEnabled) }
    Shortcut { sequence: "M"; onActivated: if (projectModel.hasProject) timelineModel.addMarkerAtPlayhead("") }
    Shortcut { sequence: "V"; onActivated: if (projectModel.hasProject) timelineModel.activeTool = "select" }
    Shortcut { sequence: "C"; onActivated: if (projectModel.hasProject) timelineModel.activeTool = "razor" }
    Shortcut { sequence: "H"; onActivated: if (projectModel.hasProject) timelineModel.activeTool = "hand" }
    Shortcut { sequence: "I"; onActivated: if (projectModel.hasProject) timelineModel.setInPointAtPlayhead() }
    Shortcut { sequence: "O"; onActivated: if (projectModel.hasProject) timelineModel.setOutPointAtPlayhead() }
    Shortcut { sequence: "Ctrl+D"; onActivated: if (projectModel.hasProject) timelineModel.duplicateSelectedClips() }
    Shortcut { sequence: "Ctrl+G"; onActivated: if (projectModel.hasProject) timelineModel.groupSelectedClips() }
    Shortcut { sequence: "Ctrl+Shift+G"; onActivated: if (projectModel.hasProject) timelineModel.ungroupSelectedClips() }
    Shortcut { sequence: "Space"; onActivated: if (projectModel.hasProject) playbackController.togglePlayPause() }
    Shortcut { sequence: "J"; onActivated: if (projectModel.hasProject) playbackController.shuttle(-1) }
    Shortcut { sequence: "K"; onActivated: if (projectModel.hasProject) playbackController.shuttle(0) }
    Shortcut { sequence: "L"; onActivated: if (projectModel.hasProject) playbackController.shuttle(1) }
    Shortcut { sequence: "Left"; onActivated: if (projectModel.hasProject) playbackController.stepFrames(-1) }
    Shortcut { sequence: "Right"; onActivated: if (projectModel.hasProject) playbackController.stepFrames(1) }
    Shortcut { sequence: "Home"; onActivated: if (projectModel.hasProject) playbackController.stop() }
    Shortcut { sequence: "End"; onActivated: if (projectModel.hasProject) playbackController.seekTicks(timelineModel.durationTicks) }

    // Welcome Screen
    WelcomeScreen {
        anchors.fill: parent
        visible: root.showWelcome
        onOpenProjectRequested: openProjDlg.open()
        onProjectReady: root.showWelcome = false
        onOpenSettingsRequested: settingsDlg.open()
    }

    // Main Editor Workspace (upper-ui.png + mandatory lower-ui-timeline-design.png)
    ColumnLayout {
        anchors.fill: parent
        visible: !root.showWelcome
        spacing: 0

        TopBar {
            Layout.fillWidth: true
            onToggleLeftPanel: root.showLeftPanel = !root.showLeftPanel
            onToggleInspector: root.showInspector = !root.showInspector
            onToggleTimeline: root.showTimeline = !root.showTimeline
            onOpenSettings: settingsDlg.open()
            onOpenExport: exportDlg.open()
            onOpenTerminal: agentDlg.open()
            onGoHome: root.showWelcome = true
            onSaveRequested: {
                if (projectModel.projectPath === "") saveProjDlg.open();
                else projectModel.saveProject();
            }
        }

        // Crash recovery banner inside Editor (covers restoreLastProject auto-open)
        Rectangle {
            visible: root.activeRecoveryEntry !== null
            Layout.fillWidth: true
            implicitHeight: 44
            color: "#1F2937"
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.warning
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10
                OrIcon { name: "warning"; color: Theme.warning; width: 16; height: 16 }
                Label {
                    text: root.activeRecoveryEntry
                          ? ("Unsaved session recovery available: " + root.activeRecoveryEntry.projectName)
                          : ""
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontSm
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Button {
                    implicitHeight: 28; leftPadding: 14; rightPadding: 14
                    onClicked: {
                        if (!root.activeRecoveryEntry) return;
                        if (projectModel.recoverProject(root.activeRecoveryEntry.projectId)) {
                            playbackController.refreshLayers();
                        } else {
                            noticeDlg.showMessage("Recovery Failed", projectModel.lastError || "Failed to recover session.");
                        }
                    }
                    background: Rectangle { radius: 5; color: Theme.warning }
                    contentItem: Label {
                        text: "Recover"
                        color: "#0B0E14"
                        font.pixelSize: Theme.fontSm
                        font.weight: Font.Bold
                    }
                }
                Button {
                    implicitHeight: 28; leftPadding: 14; rightPadding: 14
                    onClicked: {
                        if (!root.activeRecoveryEntry) return;
                        projectModel.discardRecovery(root.activeRecoveryEntry.projectId);
                    }
                    background: Rectangle { radius: 5; color: "transparent"; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: Label {
                        text: "Discard"
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontSm
                    }
                }
            }
        }

        // Resizable vertical split: Upper Workspace | Lower Mandatory Timeline
        SplitView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: Qt.Vertical
            handle: Rectangle { implicitHeight: 4; color: SplitHandle.pressed ? Theme.accent : Theme.border }

            // Upper workspace: Left Rail | Media Browser | Program Monitor | Inspector
            RowLayout {
                SplitView.fillWidth: true
                SplitView.fillHeight: true
                SplitView.minimumHeight: 280
                spacing: 0

                LeftRail {
                    Layout.fillHeight: true
                    activeCategory: root.activeCategory
                    onCategorySelected: function(cat) {
                        if (root.activeCategory === cat && root.showLeftPanel) {
                            root.showLeftPanel = false;
                        } else {
                            root.activeCategory = cat;
                            root.showLeftPanel = true;
                        }
                    }
                }

                SplitView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    orientation: Qt.Horizontal
                    handle: Rectangle { implicitWidth: 4; color: SplitHandle.pressed ? Theme.accent : Theme.border }

                    LeftBrowserPanel {
                        visible: root.showLeftPanel
                        SplitView.preferredWidth: 320
                        SplitView.minimumWidth: 250
                        SplitView.maximumWidth: 500
                        activeCategory: root.activeCategory
                        onCloseRequested: root.showLeftPanel = false
                        onAddTextRequested: function(preset) {
                            var title = (typeof preset === "string") ? preset : (preset.name || "Title");
                            var tmpl = (typeof preset === "object" && preset) ? preset : {};
                            timelineModel.addStyledTextAtPlayhead(title, tmpl);
                        }
                        onAddTransitionRequested: function(trId, trName, trDur) {
                            timelineModel.addTransitionAtSelectedCut(trId || "cross_dissolve", trName || "Cross Dissolve", trDur || 1.0);
                        }
                        onAssetDragStarted: function(item, gx, gy) { root.beginAssetDrag(item, gx, gy); }
                        onAssetDragMoved: function(gx, gy) { root.updateAssetDrag(gx, gy); }
                        onAssetDragEnded: function(gx, gy) { root.finishAssetDrag(gx, gy); }
                    }

                    ProgramMonitor {
                        id: progMon
                        isMaximized: root.monitorMaximized
                        SplitView.fillWidth: true
                        SplitView.minimumWidth: 420
                        onToggleMaximize: {
                            if (!root.monitorMaximized) {
                                root._savedLeft = root.showLeftPanel;
                                root._savedInsp = root.showInspector;
                                root._savedTimeline = root.showTimeline;
                                root.showLeftPanel = false;
                                root.showInspector = false;
                                root.showTimeline = false;
                                root.monitorMaximized = true;
                            } else {
                                root.showLeftPanel = root._savedLeft;
                                root.showInspector = root._savedInsp;
                                root.showTimeline = root._savedTimeline;
                                root.monitorMaximized = false;
                            }
                        }
                    }

                    InspectorPanel {
                        visible: root.showInspector
                        SplitView.preferredWidth: 336
                        SplitView.minimumWidth: 270
                        SplitView.maximumWidth: 520
                        onCloseRequested: root.showInspector = false
                        onOpenMixerRequested: mixerDlg.open()
                    }
                }
            }

            // Lower workspace: MANDATORY timeline design matching lower-ui-timeline-design.png
            TimelinePanel {
                id: timelinePanel
                visible: root.showTimeline
                SplitView.fillWidth: true
                SplitView.preferredHeight: Math.round(root.height * 0.39)
                SplitView.minimumHeight: 230
            }
        }
    }

    // Visual drag ghost floating above all panels while dragging Media/Text/Effects/Stickers/Transitions
    Rectangle {
        visible: root.activeAssetDrag !== null
        z: 9999
        x: Math.min(root.width - width - 8, Math.max(8, root.assetDragX + 12))
        y: Math.min(root.height - height - 8, Math.max(8, root.assetDragY - 14))
        width: ghostLbl.implicitWidth + 32
        height: 34
        radius: 7
        color: "#E6101B2D"
        border.color: Theme.selectionBorder
        border.width: 1.5
        RowLayout {
            anchors.centerIn: parent; spacing: 7
            OrIcon {
                name: root.activeAssetDrag ? (root.activeAssetDrag.kind === "effect" ? "effects"
                       : (root.activeAssetDrag.kind === "sticker" ? "stickers"
                       : (root.activeAssetDrag.kind === "text" ? "text"
                       : (root.activeAssetDrag.kind === "transition" ? "transitions" : "media")))) : "media"
                color: Theme.selectionBorder; width: 15; height: 15
            }
            Label {
                id: ghostLbl
                text: root.activeAssetDrag ? ("Drop at playhead: " + root.activeAssetDrag.label) : ""
                color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold
            }
        }
    }

    // Global window-level drop handler for importing media from Explorer
    DropArea {
        anchors.fill: parent
        enabled: !root.showWelcome
        onDropped: function(drop) {
            if (drop.hasUrls) {
                mediaManager.importUrls(drop.urls);
                drop.acceptProposedAction();
            }
        }
    }

    SettingsDialog { id: settingsDlg }
    AudioMixerDialog { id: mixerDlg }
    AgentTerminalDialog { id: agentDlg }
    ExportDialog { id: exportDlg }

    Dialog {
        id: noticeDlg
        property string bodyText: ""
        modal: true
        anchors.centerIn: parent
        width: 400
        standardButtons: Dialog.Ok
        background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }
        function showMessage(t, b) { title = t; bodyText = b; open(); }
        Label { width: parent.width; text: noticeDlg.bodyText; color: Theme.textSecondary; font.pixelSize: Theme.fontBase; wrapMode: Text.WordWrap }
    }

    FileDialog {
        id: openProjDlg
        title: "Open OR Studio Pro Project"
        nameFilters: ["OR Studio Pro Project (*.orsp)"]
        onAccepted: {
            var p = projectModel.normalizeLocalPath(selectedFile.toString());
            if (projectModel.openProject(p)) {
                root.showWelcome = false;
            } else {
                noticeDlg.showMessage("Open Project Failed", projectModel.lastError || ("Could not open: " + p));
            }
        }
    }

    FileDialog {
        id: saveProjDlg
        title: "Save OR Studio Pro Project"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "orsp"
        nameFilters: ["OR Studio Pro Project (*.orsp)"]
        onAccepted: {
            var p = projectModel.normalizeLocalPath(selectedFile.toString());
            if (!projectModel.saveProjectAs(p)) {
                noticeDlg.showMessage("Save Project Failed", projectModel.lastError || ("Could not save: " + p));
            }
        }
    }
}
