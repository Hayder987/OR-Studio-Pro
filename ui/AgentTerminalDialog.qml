import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: agentDlg
    title: "AI Agent Terminal & Application Control API"
    modal: false
    anchors.centerIn: parent
    width: 900
    height: 540
    standardButtons: Dialog.Close
    background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }

    property string selectedRuntime: "opencode"
    property string lastApiResponse: ""
    property bool allowDestructive: false

    Component.onCompleted: {
        if (agentTerminal.tabs.length === 0) {
            agentTerminal.createTab("powershell");
        }
    }

    readonly property var currentTab: (agentTerminal.activeTabIndex >= 0 && agentTerminal.activeTabIndex < agentTerminal.tabs.length)
                                      ? agentTerminal.tabs[agentTerminal.activeTabIndex] : null

    RowLayout {
        anchors.fill: parent
        spacing: 10

        // LEFT: Multi-tab CLI Terminal Workspace
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 6

            // Launcher + Tabs bar
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                ComboBox {
                    implicitWidth: 150; implicitHeight: 26; font.pixelSize: 10
                    model: agentTerminal.detectedRuntimes
                    textRole: "label"; valueRole: "id"
                    onActivated: agentDlg.selectedRuntime = currentValue
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                    contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                    indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                }
                Button {
                    implicitHeight: 26; leftPadding: 9; rightPadding: 9
                    onClicked: agentTerminal.createTab(agentDlg.selectedRuntime)
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                    contentItem: Label { text: "+ New Session"; color: Theme.accentHover; font.pixelSize: 10; font.weight: Font.DemiBold }
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: aiAnalyzer.capabilities.localWhisperCaptions ? "Whisper: Ready" : "Whisper: Not Installed"
                    color: aiAnalyzer.capabilities.localWhisperCaptions ? Theme.success : Theme.textMuted
                    font.pixelSize: 9
                }
            }

            // Tab chips
            Row {
                spacing: 4; Layout.fillWidth: true
                Repeater {
                    model: agentTerminal.tabs
                    Rectangle {
                        required property var modelData
                        required property int index
                        readonly property bool act: agentTerminal.activeTabIndex === index
                        height: 24; width: tabLbl.implicitWidth + 32; radius: 4
                        color: act ? Theme.bgRaised : Theme.bgSurface
                        border.color: act ? Theme.accent : Theme.border; border.width: 1
                        Label {
                            id: tabLbl; anchors.left: parent.left; anchors.leftMargin: 8; anchors.verticalCenter: parent.verticalCenter
                            text: modelData.title + (modelData.running ? " ●" : "")
                            color: parent.act ? Theme.textPrimary : Theme.textSecondary; font.pixelSize: 10
                        }
                        MouseArea { anchors.fill: parent; onClicked: agentTerminal.activeTabIndex = index }
                        ToolButton {
                            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                            implicitWidth: 18; implicitHeight: 18; padding: 0
                            onClicked: agentTerminal.closeTab(modelData.id)
                            contentItem: OrIcon { name: "close"; color: Theme.textMuted; width: 8; height: 8; anchors.centerIn: parent }
                        }
                    }
                }
            }

            // Output buffer
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                radius: Theme.radiusMd; color: "#070A0F"; border.color: Theme.border; border.width: 1
                ScrollView {
                    anchors.fill: parent; anchors.margins: 8; clip: true
                    TextArea {
                        readOnly: true
                        wrapMode: TextEdit.Wrap
                        text: agentDlg.currentTab ? agentDlg.currentTab.output : "Open a CLI session above."
                        color: "#CBD5E1"
                        font.family: Theme.fontMono
                        font.pixelSize: 11
                        background: Item {}
                    }
                }
            }

            // Command input bar
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                TextField {
                    id: cmdInput
                    Layout.fillWidth: true; implicitHeight: 30
                    placeholderText: "Type CLI command or AI prompt (Enter to send)..."
                    placeholderTextColor: Theme.textMuted
                    color: Theme.textPrimary; font.family: Theme.fontMono; font.pixelSize: 11
                    onAccepted: {
                        if (agentDlg.currentTab && text.trim() !== "") {
                            agentTerminal.sendInput(agentDlg.currentTab.id, text);
                            text = "";
                        }
                    }
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: parent.activeFocus ? Theme.accent : Theme.border; border.width: 1 }
                }
                Button {
                    implicitHeight: 30; leftPadding: 12; rightPadding: 12
                    onClicked: {
                        if (agentDlg.currentTab && cmdInput.text.trim() !== "") {
                            agentTerminal.sendInput(agentDlg.currentTab.id, cmdInput.text);
                            cmdInput.text = "";
                        }
                    }
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.accent }
                    contentItem: Label { text: "Send"; color: Theme.accentText; font.pixelSize: 11; font.weight: Font.Bold }
                }
                Button {
                    implicitHeight: 30; leftPadding: 8; rightPadding: 8
                    onClicked: if (agentDlg.currentTab) agentTerminal.cancelTab(agentDlg.currentTab.id)
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                    contentItem: Label { text: "Stop"; color: Theme.warning; font.pixelSize: 10 }
                }
            }
        }

        // RIGHT: Application Control API JSON Dispatcher & Audit Log
        ColumnLayout {
            Layout.preferredWidth: 290
            Layout.fillHeight: true
            spacing: 6

            Label { text: "CONTROL API (JSON)"; color: Theme.textMuted; font.pixelSize: 10; font.weight: Font.Bold }

            GridLayout {
                Layout.fillWidth: true; columns: 3; columnSpacing: 4; rowSpacing: 4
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
                        Layout.fillWidth: true; implicitHeight: 22; padding: 0
                        onClicked: apiJsonInput.text = modelData.json
                        background: Rectangle { radius: 3; color: Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { text: modelData.lbl; color: Theme.textSecondary; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true; height: 92
                radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1
                ScrollView {
                    anchors.fill: parent; anchors.margins: 4; clip: true
                    TextArea {
                        id: apiJsonInput
                        text: '{"action":"get_state"}'
                        wrapMode: TextEdit.Wrap
                        color: "#38BDF8"; font.family: Theme.fontMono; font.pixelSize: 10
                        background: Item {}
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true; spacing: 6
                CheckBox {
                    id: destrChk
                    text: "Allow destructive"
                    checked: agentDlg.allowDestructive
                    onToggled: agentDlg.allowDestructive = checked
                    indicator: Rectangle { implicitWidth: 13; implicitHeight: 13; radius: 3; y: (parent.height - height) / 2; color: destrChk.checked ? Theme.warning : Theme.bgInput; border.color: destrChk.checked ? Theme.warning : Theme.borderStrong; border.width: 1 }
                    contentItem: Label { leftPadding: 18; text: destrChk.text; color: Theme.textSecondary; font.pixelSize: 9; verticalAlignment: Text.AlignVCenter }
                }
                Item { Layout.fillWidth: true }
                Button {
                    implicitHeight: 26; leftPadding: 10; rightPadding: 10
                    onClicked: agentDlg.lastApiResponse = appControlApi.executeJson(apiJsonInput.text, agentDlg.allowDestructive)
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.accent }
                    contentItem: Label { text: "Run API"; color: Theme.accentText; font.pixelSize: 10; font.weight: Font.Bold }
                }
            }

            Rectangle {
                Layout.fillWidth: true; height: 64
                radius: Theme.radiusSm; color: "#070A0F"; border.color: Theme.border; border.width: 1
                ScrollView {
                    anchors.fill: parent; anchors.margins: 4; clip: true
                    TextArea {
                        readOnly: true; wrapMode: TextEdit.Wrap
                        text: agentDlg.lastApiResponse || "API response appears here."
                        color: "#94A3B8"; font.family: Theme.fontMono; font.pixelSize: 9
                        background: Item {}
                    }
                }
            }

            Label { text: "AUDIT LOG"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold }
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                radius: Theme.radiusSm; color: "#070A0F"; border.color: Theme.border; border.width: 1
                ListView {
                    anchors.fill: parent; anchors.margins: 4; clip: true
                    model: appControlApi.auditLog
                    delegate: Label {
                        required property var modelData
                        width: ListView.view.width
                        text: "[" + modelData.time + "] " + modelData.action + " — " + modelData.summary
                        color: modelData.ok ? Theme.success : Theme.warning
                        font.family: Theme.fontMono; font.pixelSize: 9
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
