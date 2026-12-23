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
            onOpenExport: noticeDlg.showMessage("Export Studio", "Export Studio & FFmpeg render queue connect in Phase 9.")
            onOpenTerminal: noticeDlg.showMessage("AI Agent Terminal", "Multi-session AI CLI terminal & Application Control API connect in Phase 8. Detected CLIs: " + hwInfo.detectedAiClis.join(", "))
            onGoHome: root.showWelcome = true
            onSaveRequested: {
                if (projectModel.projectPath === "") saveProjDlg.open();
                else projectModel.saveProject();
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
                        SplitView.preferredWidth: 278
                        SplitView.minimumWidth: 210
                        SplitView.maximumWidth: 460
                        activeCategory: root.activeCategory
                        onCloseRequested: root.showLeftPanel = false
                        onAddTextRequested: function(presetTitle) {
                            var trkId = timelineModel.firstTrackIdByKind("text");
                            timelineModel.addClip(trkId, {
                                name: presetTitle,
                                kind: "text",
                                textContent: presetTitle,
                                startTicks: timelineModel.playheadTicks,
                                durationTicks: 240000
                            });
                        }
                        onAddTransitionRequested: timelineModel.addDissolveAtSelectedCut()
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
                        SplitView.preferredWidth: 296
                        SplitView.minimumWidth: 230
                        SplitView.maximumWidth: 460
                        onCloseRequested: root.showInspector = false
                        onOpenMixerRequested: mixerDlg.open()
                    }
                }
            }

            // Lower workspace: MANDATORY timeline design matching lower-ui-timeline-design.png
            TimelinePanel {
                visible: root.showTimeline
                SplitView.fillWidth: true
                SplitView.preferredHeight: Math.round(root.height * 0.37)
                SplitView.minimumHeight: 210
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

    Dialog {
        id: noticeDlg
        property string bodyText: ""
        modal: true
        anchors.centerIn: parent
        width: 400
        standardButtons: Dialog.Ok
        background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }
        function showMessage(t, b) { title = t; bodyText = b; open(); }
        Label { width: parent.width; text: noticeDlg.bodyText; color: Theme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
    }

    FileDialog {
        id: openProjDlg
        title: "Open OR Studio Pro Project"
        nameFilters: ["OR Studio Pro Project (*.orsp)"]
        onAccepted: {
            var p = selectedFile.toString().replace(/^file:\/\/\//, "");
            if (projectModel.openProject(p)) root.showWelcome = false;
        }
    }

    FileDialog {
        id: saveProjDlg
        title: "Save OR Studio Pro Project"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "orsp"
        nameFilters: ["OR Studio Pro Project (*.orsp)"]
        onAccepted: {
            var p = selectedFile.toString().replace(/^file:\/\/\//, "");
            projectModel.saveProjectAs(p);
        }
    }
}
