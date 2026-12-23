import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: topBar
    height: Theme.topBarHeight
    color: Theme.bgPanel
    border.color: Theme.border
    border.width: 0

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
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 10

        // Brand mark + OR Studio Pro wordmark
        RowLayout {
            spacing: 8
            Layout.alignment: Qt.AlignVCenter
            Image {
                source: "qrc:/icons/or_studio_pro.svg"
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                fillMode: Image.PreserveAspectFit
            }
            ColumnLayout {
                spacing: 0
                Label {
                    text: "OR STUDIO PRO"
                    color: Theme.textPrimary
                    font.pixelSize: 12
                    font.weight: Font.Bold
                    font.letterSpacing: 0.7
                }
                Label {
                    text: "AI VIDEO EDITOR"
                    color: Theme.textMuted
                    font.pixelSize: 9
                    font.letterSpacing: 0.6
                }
            }
        }

        Rectangle { width: 1; height: 22; color: Theme.border; Layout.leftMargin: 6; Layout.rightMargin: 2 }

        // Project pill
        ColumnLayout {
            spacing: 0
            Layout.alignment: Qt.AlignVCenter
            Label {
                text: "PROJECT"
                color: Theme.textMuted
                font.pixelSize: 8
                font.letterSpacing: 0.6
            }
            Label {
                text: projectModel.hasProject ? projectModel.projectName : "No Project"
                color: Theme.textPrimary
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.maximumWidth: 220
            }
        }

        Rectangle { width: 1; height: 22; color: Theme.border; Layout.leftMargin: 4; Layout.rightMargin: 2 }

        // Undo / Redo / Save
        ToolButton {
            id: undoBtn
            enabled: commandStack.canUndo
            implicitWidth: 28; implicitHeight: 28
            onClicked: commandStack.undo()
            ToolTip.visible: hovered; ToolTip.text: commandStack.canUndo ? "Undo: " + commandStack.undoText : "Undo (Ctrl+Z)"
            background: Rectangle { radius: Theme.radiusSm; color: undoBtn.hovered && undoBtn.enabled ? Theme.bgHover : "transparent" }
            contentItem: OrIcon { name: "undo"; color: undoBtn.enabled ? Theme.textPrimary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
        }
        ToolButton {
            id: redoBtn
            enabled: commandStack.canRedo
            implicitWidth: 28; implicitHeight: 28
            onClicked: commandStack.redo()
            ToolTip.visible: hovered; ToolTip.text: commandStack.canRedo ? "Redo: " + commandStack.redoText : "Redo (Ctrl+Y)"
            background: Rectangle { radius: Theme.radiusSm; color: redoBtn.hovered && redoBtn.enabled ? Theme.bgHover : "transparent" }
            contentItem: OrIcon { name: "redo"; color: redoBtn.enabled ? Theme.textPrimary : Theme.textMuted; width: 15; height: 15; anchors.centerIn: parent }
        }

        Button {
            id: saveBtn
            implicitHeight: 30
            leftPadding: 10; rightPadding: 10
            onClicked: topBar.saveRequested()
            ToolTip.visible: hovered; ToolTip.text: "Save project (Ctrl+S)"
            background: Rectangle {
                radius: Theme.radiusSm
                color: saveBtn.hovered ? Theme.bgHover : Theme.bgSurface
                border.color: commandStack.dirty ? Theme.accent : Theme.border
                border.width: 1
            }
            contentItem: RowLayout {
                spacing: 6
                OrIcon { name: "save"; color: Theme.textPrimary; width: 13; height: 13 }
                Label { text: "Save"; color: Theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium }
                Rectangle { width: 6; height: 6; radius: 3; color: Theme.accent; visible: commandStack.dirty }
            }
        }

        Item { Layout.fillWidth: true }

        // Saved timestamp
        Label {
            text: projectModel.lastSavedText
            color: Theme.textMuted
            font.pixelSize: 11
            font.family: Theme.fontMono
        }

        // Aspect toggle 16:9 | 9:16
        Rectangle {
            radius: Theme.radiusSm
            color: Theme.bgInput
            border.color: Theme.border
            border.width: 1
            implicitHeight: 28
            implicitWidth: aspectRow.implicitWidth + 4
            Row {
                id: aspectRow
                anchors.centerIn: parent
                spacing: 2
                Repeater {
                    model: ["16:9", "9:16"]
                    Button {
                        required property string modelData
                        readonly property bool active: projectModel.aspectRatio === modelData
                        implicitHeight: 22; leftPadding: 8; rightPadding: 8
                        onClicked: projectModel.aspectRatio = modelData
                        background: Rectangle {
                            radius: 4
                            color: parent.active ? Theme.accentSubtle : "transparent"
                            border.color: parent.active ? Theme.accent : "transparent"
                            border.width: 1
                        }
                        contentItem: Label {
                            text: modelData
                            font.pixelSize: 11
                            font.weight: parent.active ? Font.DemiBold : Font.Normal
                            color: parent.active ? Theme.accentHover : Theme.textSecondary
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
                implicitWidth: 28; implicitHeight: 28
                onClicked: topBar.toggleLeftPanel()
                ToolTip.visible: hovered; ToolTip.text: "Toggle Media Browser"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "panelLeft"; color: Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: topBar.toggleInspector()
                ToolTip.visible: hovered; ToolTip.text: "Toggle Inspector"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "panelRight"; color: Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: topBar.toggleTimeline()
                ToolTip.visible: hovered; ToolTip.text: "Toggle Timeline"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "panelBottom"; color: Theme.textSecondary; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: topBar.openTerminal()
                ToolTip.visible: hovered; ToolTip.text: "AI Agent Terminal (Phase 8)"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: OrIcon { name: "terminal"; color: Theme.accentHover; width: 14; height: 14; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: topBar.openSettings()
                ToolTip.visible: hovered; ToolTip.text: "Preferences & GPU Settings"
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "settings"; color: Theme.textSecondary; width: 15; height: 15; anchors.centerIn: parent }
            }
        }

        // Project dropdown
        Button {
            id: projBtn
            implicitHeight: 30; leftPadding: 10; rightPadding: 8
            onClicked: projMenu.open()
            background: Rectangle { radius: Theme.radiusSm; color: projBtn.hovered ? Theme.bgHover : "transparent" }
            contentItem: RowLayout {
                spacing: 4
                OrIcon { name: "folder"; color: Theme.textSecondary; width: 13; height: 13 }
                Label { text: "Project"; color: Theme.textPrimary; font.pixelSize: 12 }
                OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 11; height: 11 }
            }
            Menu {
                id: projMenu
                y: projBtn.height + 4
                MenuItem { text: "Welcome / Projects..."; onTriggered: topBar.goHome() }
                MenuItem { text: "Save Project"; onTriggered: topBar.saveRequested() }
                MenuItem { text: "Project Settings..."; onTriggered: topBar.openSettings() }
            }
        }

        // Primary Export button
        Button {
            id: expBtn
            implicitHeight: 32; leftPadding: 14; rightPadding: 14
            onClicked: topBar.openExport()
            ToolTip.visible: hovered; ToolTip.text: "Open Export Studio"
            background: Rectangle {
                radius: Theme.radiusSm
                color: expBtn.hovered ? Theme.accentHover : Theme.accent
            }
            contentItem: RowLayout {
                spacing: 6
                OrIcon { name: "export"; color: Theme.accentText; width: 14; height: 14; strokeWidth: 2.0 }
                Label { text: "Export"; color: Theme.accentText; font.pixelSize: 12; font.weight: Font.Bold }
            }
        }
    }
}
