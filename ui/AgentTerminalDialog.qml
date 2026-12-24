import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: agentDlg
    title: "AI Agent Terminal & Application Control API"
    modal: false
    anchors.centerIn: parent
    width: 1120
    height: 650
    padding: 0
    background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }
    header: Rectangle {
        height: 46; color: Theme.bgSurface; radius: Theme.radiusLg
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 12; color: Theme.bgSurface }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: Theme.border }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 10
            Label { text: agentDlg.title; color: Theme.textPrimary; font.pixelSize: Theme.fontLg; font.weight: Font.DemiBold; Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 30; implicitHeight: 30; padding: 0
                onClicked: agentDlg.close()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
        }
    }
    footer: Rectangle {
        height: 46; color: Theme.bgSurface; radius: Theme.radiusLg
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 12; color: Theme.bgSurface }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.border }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16
            Label { text: "Loopback API binds strictly to 127.0.0.1 with a per-session token."; color: Theme.textMuted; font.pixelSize: Theme.fontXs; Layout.fillWidth: true }
            Button {
                implicitHeight: 30; leftPadding: 18; rightPadding: 18
                onClicked: agentDlg.close()
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: Label { text: "Close"; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }
    }

    property string selectedRuntime: "opencode"
    property string lastApiResponse: ""

    onOpened: {
        if (agentTerminal.tabs.length === 0) {
            agentTerminal.createTab("powershell");
        }
    }

    readonly property var currentTab: (agentTerminal.activeTabIndex >= 0 && agentTerminal.activeTabIndex < agentTerminal.tabs.length)
                                      ? agentTerminal.tabs[agentTerminal.activeTabIndex] : null

    function selectedRuntimeInfo() {
        var list = agentTerminal.detectedRuntimes || [];
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === selectedRuntime) return list[i];
        }
        return null;
    }

    contentItem: Item {
        clip: true
        RowLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 14

            // LEFT: Multi-tab CLI Terminal Workspace
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 420
                Layout.fillHeight: true
                spacing: 8

            // Launcher + Runtime info row
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                ComboBox {
                    id: runtimeCombo
                    implicitWidth: 190; implicitHeight: 34; font.pixelSize: Theme.fontSm
                    model: agentTerminal.detectedRuntimes
                    textRole: "label"; valueRole: "id"
                    Component.onCompleted: {
                        var idx = indexOfValue(agentDlg.selectedRuntime);
                        if (idx >= 0) currentIndex = idx;
                    }
                    onActivated: agentDlg.selectedRuntime = currentValue
                    ToolTip.visible: hovered
                    ToolTip.text: {
                        var rt = agentDlg.selectedRuntimeInfo();
                        return rt ? ((rt.path || "not found") + (rt.version ? (" · " + rt.version) : "")) : "";
                    }
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                    contentItem: Label { leftPadding: 9; rightPadding: 20; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                    indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 11; height: 11; x: parent.width - 17; y: (parent.height - 11) / 2 }
                }
                Button {
                    implicitHeight: 34; leftPadding: 11; rightPadding: 11
                    onClicked: agentTerminal.createTab(agentDlg.selectedRuntime)
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                    contentItem: Label { text: "+ New Session"; color: Theme.accentHover; font.pixelSize: Theme.fontSm; font.weight: Font.DemiBold }
                }
                Button {
                    implicitHeight: 34; leftPadding: 11; rightPadding: 11
                    onClicked: agentTerminal.launchInteractiveConsole(agentDlg.selectedRuntime)
                    ToolTip.visible: hovered
                    ToolTip.text: "Open an interactive Windows console window with project context & ORSTUDIO_API_URL."
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: Label { text: "Launch Interactive Window"; color: Theme.textPrimary; font.pixelSize: Theme.fontSm }
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: aiAnalyzer.capabilities.localWhisperCaptions ? "Whisper: Ready" : "Whisper: Missing"
                    color: aiAnalyzer.capabilities.localWhisperCaptions ? Theme.success : Theme.textMuted
                    font.pixelSize: Theme.fontXs
                }
            }

            // Detected runtime badges & versions (wrapped cleanly inside left pane)
            Flow {
                Layout.fillWidth: true; spacing: 6
                Repeater {
                    model: agentTerminal.detectedRuntimes
                    Rectangle {
                        required property var modelData
                        visible: modelData.id !== "powershell"
                        radius: 4
                        color: modelData.available ? "#0C2D22" : Theme.bgSurface
                        border.color: modelData.available ? Theme.success : Theme.border
                        border.width: 1
                        implicitWidth: rtBadge.implicitWidth + 12; implicitHeight: 24
                        ToolTip.visible: rtHover.hovered
                        ToolTip.text: (modelData.path || "Not found on PATH") + (modelData.version ? ("\n" + modelData.version) : "")
                        Label {
                            id: rtBadge; anchors.centerIn: parent
                            text: modelData.label + (modelData.available ? (modelData.version ? (" · " + modelData.version) : " ✓") : " —")
                            color: modelData.available ? Theme.success : Theme.textMuted
                            font.pixelSize: Theme.fontXs
                        }
                        HoverHandler { id: rtHover }
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                text: "CWD: " + (agentTerminal.workingDirectory || ".")
                color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.family: Theme.fontMono
                elide: Text.ElideLeft
            }

            // Tab chips
            Row {
                spacing: 5; Layout.fillWidth: true
                Repeater {
                    model: agentTerminal.tabs
                    Rectangle {
                        required property var modelData
                        required property int index
                        readonly property bool act: agentTerminal.activeTabIndex === index
                        height: 28; width: tabLbl.implicitWidth + 36; radius: 5
                        color: act ? Theme.bgRaised : Theme.bgSurface
                        border.color: act ? Theme.selectionBorder : Theme.border
                        border.width: act ? 1.5 : 1
                        Label {
                            id: tabLbl; anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter
                            text: modelData.title + (modelData.running ? " ●" : "")
                            color: parent.act ? Theme.textPrimary : Theme.textSecondary; font.pixelSize: Theme.fontXs
                        }
                        MouseArea { anchors.fill: parent; onClicked: agentTerminal.activeTabIndex = index }
                        ToolButton {
                            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                            implicitWidth: 22; implicitHeight: 22; padding: 0
                            onClicked: agentTerminal.closeTab(modelData.id)
                            contentItem: OrIcon { name: "close"; color: Theme.textMuted; width: 9; height: 9; anchors.centerIn: parent }
                        }
                    }
                }
            }

            // Output buffer
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                radius: Theme.radiusMd; color: "#070A0F"; border.color: Theme.border; border.width: 1
                ScrollView {
                    anchors.fill: parent; anchors.margins: 10; clip: true
                    TextArea {
                        readOnly: true
                        wrapMode: TextEdit.Wrap
                        text: agentDlg.currentTab ? agentDlg.currentTab.output : "Open a CLI session above."
                        color: "#E2E8F0"
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fontSm
                        background: Item {}
                    }
                }
            }

            // Command input bar
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                TextField {
                    id: cmdInput
                    Layout.fillWidth: true; implicitHeight: 36
                    placeholderText: "Type CLI command or AI prompt (Enter to send)..."
                    placeholderTextColor: Theme.textMuted
                    color: Theme.textPrimary; font.family: Theme.fontMono; font.pixelSize: Theme.fontSm
                    onAccepted: {
                        if (agentDlg.currentTab && text.trim() !== "") {
                            agentTerminal.sendInput(agentDlg.currentTab.id, text);
                            text = "";
                        }
                    }
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: parent.activeFocus ? Theme.accent : Theme.border; border.width: 1 }
                }
                Button {
                    implicitHeight: 36; leftPadding: 14; rightPadding: 14
                    onClicked: {
                        if (agentDlg.currentTab && cmdInput.text.trim() !== "") {
                            agentTerminal.sendInput(agentDlg.currentTab.id, cmdInput.text);
                            cmdInput.text = "";
                        }
                    }
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.accent }
                    contentItem: Label { text: "Send"; color: Theme.accentText; font.pixelSize: Theme.fontSm; font.weight: Font.Bold }
                }
                Button {
                    implicitHeight: 36; leftPadding: 10; rightPadding: 10
                    onClicked: if (agentDlg.currentTab) agentTerminal.cancelTab(agentDlg.currentTab.id)
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                    contentItem: Label { text: "Stop"; color: Theme.warning; font.pixelSize: Theme.fontSm }
                }
            }
        }

        // RIGHT: Loopback Bridge Status & Control API JSON Dispatcher
        ColumnLayout {
            Layout.preferredWidth: 340
            Layout.minimumWidth: 320
            Layout.maximumWidth: 360
            Layout.fillHeight: true
            spacing: 7

            Label { text: "LOOPBACK BRIDGE & CONTROL API"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }

            Rectangle {
                Layout.fillWidth: true; implicitHeight: 46; radius: Theme.radiusSm
                color: Theme.bgSurface; border.color: agentTerminal.bridgeRunning ? Theme.success : Theme.border; border.width: 1
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 7; spacing: 1
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Rectangle { width: 8; height: 8; radius: 4; color: agentTerminal.bridgeRunning ? Theme.success : Theme.danger }
                        Label {
                            text: agentTerminal.bridgeRunning ? "ORSTUDIO_API_URL Active (Auth Token)" : "Bridge Stopped"
                            color: agentTerminal.bridgeRunning ? Theme.success : Theme.danger
                            font.pixelSize: Theme.fontXs; font.weight: Font.DemiBold
                        }
                    }
                    Label {
                        text: agentTerminal.bridgeUrl || "127.0.0.1 (inactive)"
                        color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.family: Theme.fontMono
                        elide: Text.ElideRight; Layout.fillWidth: true
                    }
                }
            }

            GridLayout {
                Layout.fillWidth: true; columns: 3; columnSpacing: 5; rowSpacing: 5
                Repeater {
                    model: [
                        { lbl: "State", json: '{"action":"get_state"}' },
                        { lbl: "+Title", json: '{"action":"add_text_clip","args":{"text":"AI Title","durationSec":3}}' },
                        { lbl: "+Marker", json: '{"action":"add_marker","args":{"label":"AI Beat"}}' },
                        { lbl: "Split", json: '{"action":"split_at_playhead"}' },
                        { lbl: "Undo", json: '{"action":"undo"}' },
                        { lbl: "Redo", json: '{"action":"redo"}' }
                    ]
                    Button {
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 28; padding: 0
                        onClicked: apiJsonInput.text = modelData.json
                        background: Rectangle { radius: 4; color: Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { text: modelData.lbl; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true; height: 96
                radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1
                ScrollView {
                    anchors.fill: parent; anchors.margins: 6; clip: true
                    TextArea {
                        id: apiJsonInput
                        text: '{"action":"get_state"}'
                        wrapMode: TextEdit.Wrap
                        color: "#38BDF8"; font.family: Theme.fontMono; font.pixelSize: Theme.fontXs
                        background: Item {}
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true; spacing: 6
                CheckBox {
                    id: destrChk
                    text: "Allow destructive"
                    checked: agentTerminal.bridgeAllowDestructive
                    onToggled: agentTerminal.bridgeAllowDestructive = checked
                    indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; radius: 3; y: (parent.height - height) / 2; color: destrChk.checked ? Theme.warning : Theme.bgInput; border.color: destrChk.checked ? Theme.warning : Theme.borderStrong; border.width: 1 }
                    contentItem: Label { leftPadding: 22; text: destrChk.text; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; verticalAlignment: Text.AlignVCenter }
                }
                Item { Layout.fillWidth: true }
                Button {
                    implicitHeight: 32; leftPadding: 12; rightPadding: 12
                    onClicked: agentDlg.lastApiResponse = appControlApi.executeJson(apiJsonInput.text, agentTerminal.bridgeAllowDestructive)
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.accent }
                    contentItem: Label { text: "Run API"; color: Theme.accentText; font.pixelSize: Theme.fontSm; font.weight: Font.Bold }
                }
            }

            Rectangle {
                Layout.fillWidth: true; height: 80
                radius: Theme.radiusSm; color: "#070A0F"; border.color: Theme.border; border.width: 1
                ScrollView {
                    anchors.fill: parent; anchors.margins: 6; clip: true
                    TextArea {
                        readOnly: true; wrapMode: TextEdit.Wrap
                        text: agentDlg.lastApiResponse || "API response appears here."
                        color: "#CBD5E1"; font.family: Theme.fontMono; font.pixelSize: Theme.fontXs
                        background: Item {}
                    }
                }
            }

            Label { text: "AUDIT LOG"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; font.weight: Font.Bold }
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                radius: Theme.radiusSm; color: "#070A0F"; border.color: Theme.border; border.width: 1
                ListView {
                    anchors.fill: parent; anchors.margins: 6; clip: true
                    model: appControlApi.auditLog
                    delegate: Label {
                        required property var modelData
                        width: ListView.view.width
                        text: "[" + modelData.time + "] " + modelData.action + " — " + modelData.summary
                        color: modelData.ok ? Theme.success : Theme.warning
                        font.family: Theme.fontMono; font.pixelSize: Theme.fontXs
                        elide: Text.ElideRight
                    }
                }
            }
        }
        }
    }
}
