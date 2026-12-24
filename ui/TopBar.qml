import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: topBar
    height: Theme.topBarHeight
    color: Theme.bgPanel

    signal toggleLeftPanel()
    signal toggleInspector()
    signal toggleTimeline()
    signal openSettings()
    signal openExport()
    signal goHome()
    signal saveRequested()
    signal openTerminal()

    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 10

        // Brand mark + OR Studio Pro wordmark
        RowLayout {
            spacing: 9
            Layout.alignment: Qt.AlignVCenter
            Image {
                source: "qrc:/icons/or_studio_pro.svg"
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                fillMode: Image.PreserveAspectFit
            }
            ColumnLayout {
                spacing: 0
                Label {
                    text: "OR STUDIO PRO"
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontMd
                    font.weight: Font.Bold
                    font.letterSpacing: 0.7
                }
                Label {
                    text: "AI VIDEO EDITOR"
                    color: Theme.textMuted
                    font.pixelSize: 11
                    font.letterSpacing: 0.6
                }
            }
        }

        Rectangle { width: 1; height: 26; color: Theme.border; Layout.leftMargin: 6; Layout.rightMargin: 2 }

        // Project pill
        ColumnLayout {
            spacing: 0
            Layout.alignment: Qt.AlignVCenter
            Label {
                text: "PROJECT"
                color: Theme.textMuted
                font.pixelSize: 11
                font.letterSpacing: 0.5
            }
            Label {
                text: projectModel.hasProject ? projectModel.projectName : "No Project"
                color: Theme.textPrimary
                font.pixelSize: Theme.fontBase
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.maximumWidth: 230
            }
        }

        Rectangle { width: 1; height: 26; color: Theme.border; Layout.leftMargin: 4; Layout.rightMargin: 2 }

        // Undo / Redo / Save
        ToolButton {
            id: undoBtn
            enabled: commandStack.canUndo
            implicitWidth: 32; implicitHeight: 32
            onClicked: commandStack.undo()
            ToolTip.visible: hovered; ToolTip.text: commandStack.canUndo ? "Undo: " + commandStack.undoText : "Undo (Ctrl+Z)"
            background: Rectangle { radius: Theme.radiusSm; color: undoBtn.hovered && undoBtn.enabled ? Theme.bgHover : "transparent" }
            contentItem: OrIcon { name: "undo"; color: undoBtn.enabled ? Theme.textPrimary : Theme.textMuted; width: 16; height: 16; anchors.centerIn: parent }
        }
        ToolButton {
            id: redoBtn
            enabled: commandStack.canRedo
            implicitWidth: 32; implicitHeight: 32
            onClicked: commandStack.redo()
            ToolTip.visible: hovered; ToolTip.text: commandStack.canRedo ? "Redo: " + commandStack.redoText : "Redo (Ctrl+Y)"
            background: Rectangle { radius: Theme.radiusSm; color: redoBtn.hovered && redoBtn.enabled ? Theme.bgHover : "transparent" }
            contentItem: OrIcon { name: "redo"; color: redoBtn.enabled ? Theme.textPrimary : Theme.textMuted; width: 16; height: 16; anchors.centerIn: parent }
        }

        Button {
            id: saveBtn
            implicitHeight: 34
            leftPadding: 12; rightPadding: 12
            onClicked: topBar.saveRequested()
            ToolTip.visible: hovered; ToolTip.text: "Save project (Ctrl+S)"
            background: Rectangle {
                radius: Theme.radiusSm
                color: saveBtn.hovered ? Theme.bgHover : Theme.bgSurface
                border.color: commandStack.dirty ? Theme.selectionBorder : Theme.border
                border.width: 1
            }
            contentItem: RowLayout {
                spacing: 6
                OrIcon { name: "save"; color: Theme.textPrimary; width: 15; height: 15 }
                Label { text: "Save"; color: Theme.textPrimary; font.pixelSize: Theme.fontMd; font.weight: Font.Medium }
                Rectangle { width: 7; height: 7; radius: 3.5; color: Theme.accentHover; visible: commandStack.dirty }
            }
        }

        Item { Layout.fillWidth: true }

        // Saved timestamp
        Label {
            text: projectModel.lastSavedText
            color: Theme.textMuted
            font.pixelSize: Theme.fontXs
            font.family: Theme.fontMono
        }

        // Aspect toggle 16:9 | 9:16
        Rectangle {
            radius: Theme.radiusSm
            color: Theme.bgInput
            border.color: Theme.border
            border.width: 1
            implicitHeight: 32
            implicitWidth: aspectRow.implicitWidth + 6
            Row {
                id: aspectRow
                anchors.centerIn: parent
                spacing: 2
                Repeater {
                    model: ["16:9", "9:16"]
                    Button {
                        required property string modelData
                        readonly property bool active: projectModel.aspectRatio === modelData
                        implicitHeight: 26; leftPadding: 10; rightPadding: 10
                        onClicked: projectModel.aspectRatio = modelData
                        background: Rectangle {
                            radius: 4
                            color: parent.active ? Theme.accentSubtle : "transparent"
                            border.color: parent.active ? Theme.selectionBorder : "transparent"
                            border.width: 1
                        }
                        contentItem: Label {
                            text: modelData
                            font.pixelSize: Theme.fontSm
                            font.weight: parent.active ? Font.DemiBold : Font.Normal
                            color: parent.active ? Theme.selectionBorder : Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
        }

        // Panel layout toggles
        Row {
            spacing: 4
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: topBar.toggleLeftPanel()
                ToolTip.visible: hovered; ToolTip.text: "Toggle Media Browser"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "panelLeft"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: topBar.toggleInspector()
                ToolTip.visible: hovered; ToolTip.text: "Toggle Inspector"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "panelRight"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: topBar.toggleTimeline()
                ToolTip.visible: hovered; ToolTip.text: "Toggle Timeline"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "panelBottom"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: topBar.openTerminal()
                ToolTip.visible: hovered; ToolTip.text: "AI Agent CLI Terminal (OpenCode / Claude / Codex / PowerShell)"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "terminal"; color: Theme.accentHover; width: 15; height: 15; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 32; implicitHeight: 32
                onClicked: topBar.openSettings()
                ToolTip.visible: hovered; ToolTip.text: "Preferences & GPU Settings"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "settings"; color: Theme.textSecondary; width: 16; height: 16; anchors.centerIn: parent }
            }
        }

        // Project dropdown
        Button {
            id: projBtn
            implicitHeight: 34; leftPadding: 10; rightPadding: 8
            onClicked: projMenu.open()
            background: Rectangle { radius: Theme.radiusSm; color: projBtn.hovered ? Theme.bgHover : "transparent" }
            contentItem: RowLayout {
                spacing: 5
                OrIcon { name: "folder"; color: Theme.textSecondary; width: 14; height: 14 }
                Label { text: "Project"; color: Theme.textPrimary; font.pixelSize: Theme.fontMd }
                OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 12; height: 12 }
            }
            Menu {
                id: projMenu
                y: projBtn.height + 4
                MenuItem { text: "Welcome / Projects..."; onTriggered: topBar.goHome() }
                MenuItem { text: "Save Project"; onTriggered: topBar.saveRequested() }
                MenuItem { text: "Project Settings..."; onTriggered: topBar.openSettings() }
            }
        }

        // Primary saturated BLUE Export button with crisp white readable text
        Button {
            id: expBtn
            implicitHeight: 36; leftPadding: 16; rightPadding: 16
            onClicked: topBar.openExport()
            ToolTip.visible: hovered; ToolTip.text: "Open Export Studio"
            background: Rectangle {
                radius: Theme.radiusSm
                color: expBtn.pressed ? Theme.exportBlueActive : (expBtn.hovered ? Theme.exportBlueHover : Theme.exportBlue)
                border.color: "#60A5FA"
                border.width: 1
            }
            contentItem: RowLayout {
                spacing: 7
                OrIcon { name: "export"; color: Theme.exportText; width: 15; height: 15; strokeWidth: 2.2 }
                Label { text: "Export"; color: Theme.exportText; font.pixelSize: Theme.fontBase; font.weight: Font.Bold }
            }
        }
    }
}
