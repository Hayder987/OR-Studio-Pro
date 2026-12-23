import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: browser
    color: Theme.bgPanel
    clip: true

    property string activeCategory: "media"
    property string activeBin: "All media"
    property string searchQuery: ""
    property bool gridView: true

    signal closeRequested()
    signal importRequested()
    signal addTextRequested(string presetTitle)
    signal addTransitionRequested()

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.border
    }

    function countForBin(binName) {
        var items = projectModel.mediaItems;
        if (binName === "All media") return items.length;
        var c = 0;
        for (var i = 0; i < items.length; ++i) {
            if (items[i].bin === binName) c++;
        }
        return c;
    }

    function filteredItems() {
        var items = projectModel.mediaItems;
        var q = searchQuery.trim().toLowerCase();
        var out = [];
        for (var i = 0; i < items.length; ++i) {
            var it = items[i];
            if (activeCategory === "audio" && it.mediaType !== "audio") continue;
            if (activeCategory === "captions" && it.mediaType !== "caption") continue;
            if (activeCategory === "media" && activeBin !== "All media" && it.bin !== activeBin) continue;
            if (q !== "" && it.name.toLowerCase().indexOf(q) < 0) continue;
            out.push(it);
        }
        return out;
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        // Header
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 1
                Label {
                    text: browser.activeCategory.charAt(0).toUpperCase() + browser.activeCategory.slice(1)
                    color: Theme.textPrimary
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
                Label {
                    text: browser.filteredItems().length + " item" + (browser.filteredItems().length === 1 ? "" : "s")
                    color: Theme.textMuted
                    font.pixelSize: 10
                }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 24; implicitHeight: 24
                onClicked: browser.closeRequested()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 12; height: 12; anchors.centerIn: parent }
            }
        }

        // Search box
        TextField {
            Layout.fillWidth: true
            implicitHeight: 32
            placeholderText: "Search " + browser.activeCategory + "..."
            placeholderTextColor: Theme.textMuted
            color: Theme.textPrimary
            font.pixelSize: 12
            leftPadding: 30
            onTextChanged: browser.searchQuery = text
            background: Rectangle {
                radius: Theme.radiusSm
                color: Theme.bgInput
                border.color: parent.activeFocus ? Theme.accent : Theme.border
                border.width: 1
            }
            OrIcon {
                name: "search"
                color: Theme.textMuted
                width: 13; height: 13
                anchors.left: parent.left
                anchors.leftMargin: 9
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        // Media category chips (2-column matching upper-ui.png)
        GridLayout {
            visible: browser.activeCategory === "media"
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            rowSpacing: 5

            Repeater {
                model: ["All media", "Audio", "Captions", "Footage", "Graphics", "Imported"]
                Button {
                    required property string modelData
                    readonly property bool isActive: browser.activeBin === modelData
                    Layout.fillWidth: true
                    implicitHeight: 26
                    onClicked: browser.activeBin = modelData
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: parent.isActive ? Theme.accentSubtle : Theme.bgSurface
                        border.color: parent.isActive ? Theme.accent : Theme.border
                        border.width: 1
                    }
                    contentItem: RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 7; anchors.rightMargin: 7
                        spacing: 4
                        OrIcon { name: modelData === "All media" ? "folder" : "folder"; color: parent.parent.isActive ? Theme.accentHover : Theme.textMuted; width: 11; height: 11 }
                        Label {
                            text: modelData
                            font.pixelSize: 10
                            color: parent.parent.isActive ? Theme.textPrimary : Theme.textSecondary
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: browser.countForBin(modelData)
                            font.pixelSize: 10
                            color: parent.parent.isActive ? Theme.accentHover : Theme.textMuted
                        }
                    }
                }
            }
        }

        // Import + filter + view bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            visible: browser.activeCategory === "media" || browser.activeCategory === "audio" || browser.activeCategory === "captions"

            Button {
                id: importBtn
                implicitHeight: 30; leftPadding: 10; rightPadding: 12
                onClicked: browser.importRequested()
                background: Rectangle { radius: Theme.radiusSm; color: importBtn.hovered ? Theme.bgHover : Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: RowLayout {
                    spacing: 5
                    OrIcon { name: "import"; color: Theme.accentHover; width: 13; height: 13 }
                    Label { text: "Import"; color: Theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium }
                }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: browser.gridView = true
                background: Rectangle { radius: 4; color: browser.gridView ? Theme.accentSubtle : "transparent"; border.color: browser.gridView ? Theme.accent : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "grid"; color: browser.gridView ? Theme.accentHover : Theme.textMuted; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 26; implicitHeight: 26
                onClicked: browser.gridView = false
                background: Rectangle { radius: 4; color: !browser.gridView ? Theme.accentSubtle : "transparent"; border.color: !browser.gridView ? Theme.accent : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "list"; color: !browser.gridView ? Theme.accentHover : Theme.textMuted; width: 13; height: 13; anchors.centerIn: parent }
            }
        }

        // Dropzone banner
        Rectangle {
            visible: browser.activeCategory === "media"
            Layout.fillWidth: true
            implicitHeight: 50
            radius: Theme.radiusMd
            color: Theme.bgInput
            border.color: Theme.borderStrong
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8
                OrIcon { name: "import"; color: Theme.textMuted; width: 14; height: 14 }
                Label {
                    text: "Drop video, audio or images to import them (live import engine arrives in Phase 3)."
                    color: Theme.textMuted
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }

        // Quick action tiles for Text / Transitions tabs (real timeline mutations!)
        ColumnLayout {
            visible: browser.activeCategory === "text"
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: ["Default Title", "Lower Third", "End Credits", "Callout Label"]
                Button {
                    required property string modelData
                    Layout.fillWidth: true
                    implicitHeight: 40
                    onClicked: browser.addTextRequested(modelData)
                    background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                    contentItem: RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                        Rectangle { width: 8; height: 8; radius: 2; color: Theme.clipTextBg }
                        Label { text: modelData; color: Theme.textPrimary; font.pixelSize: 12; Layout.fillWidth: true }
                        Label { text: "+ Add"; color: Theme.accentHover; font.pixelSize: 10 }
                    }
                }
            }
        }

        ColumnLayout {
            visible: browser.activeCategory === "transitions"
            Layout.fillWidth: true
            spacing: 6
            Button {
                Layout.fillWidth: true
                implicitHeight: 40
                onClicked: browser.addTransitionRequested()
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                contentItem: RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                    OrIcon { name: "transitions"; color: Theme.accentHover; width: 14; height: 14 }
                    Label { text: "Cross Dissolve"; color: Theme.textPrimary; font.pixelSize: 12; Layout.fillWidth: true }
                    Label { text: "Apply"; color: Theme.accentHover; font.pixelSize: 10 }
                }
            }
            Label {
                text: "Additional GPU transitions arrive in Phase 6."
                color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
        }

        // Phase placeholders communicated honestly for Effects / Stickers
        Label {
            visible: browser.activeCategory === "effects" || browser.activeCategory === "stickers"
            text: browser.activeCategory === "effects"
                  ? "Effects catalog & D3D11 shader stack are scheduled for Phase 6."
                  : "Stickers & SVG/WebP/GIF asset studio are scheduled for Phase 6."
            color: Theme.textSecondary
            font.pixelSize: 11
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        // Media thumbnail grid / list
        ScrollView {
            visible: browser.activeCategory === "media" || browser.activeCategory === "audio" || browser.activeCategory === "captions"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            GridView {
                id: mediaGrid
                anchors.fill: parent
                cellWidth: browser.gridView ? Math.max(108, width / 2) : width
                cellHeight: browser.gridView ? 112 : 46
                model: browser.filteredItems()

                delegate: Item {
                    required property var modelData
                    width: mediaGrid.cellWidth
                    height: mediaGrid.cellHeight

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 3
                        radius: Theme.radiusMd
                        color: hoverArea.containsMouse ? Theme.bgHover : Theme.bgSurface
                        border.color: hoverArea.containsMouse ? Theme.accent : Theme.border
                        border.width: 1

                        ColumnLayout {
                            visible: browser.gridView
                            anchors.fill: parent
                            anchors.margins: 5
                            spacing: 4

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: 5
                                color: modelData.mediaType === "audio" ? Theme.clipAudioBody
                                       : (modelData.mediaType === "caption" ? "#2E251F" : Theme.bgInput)
                                clip: true

                                Image {
                                    anchors.fill: parent
                                    visible: modelData.mediaType === "image" && modelData.filePath !== ""
                                    source: modelData.mediaType === "image" ? ("file:///" + modelData.filePath.replace(/\\/g, "/")) : ""
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                }

                                OrIcon {
                                    visible: modelData.mediaType !== "image"
                                    name: modelData.mediaType === "audio" ? "audio" : (modelData.mediaType === "caption" ? "captions" : "video")
                                    color: modelData.mediaType === "audio" ? Theme.waveBar : Theme.accentHover
                                    width: 22; height: 22
                                    anchors.centerIn: parent
                                }

                                Rectangle {
                                    visible: modelData.durationSec !== undefined && modelData.durationSec > 0
                                    anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 4
                                    radius: 3; color: "#CC0A0D12"
                                    implicitWidth: durLbl.implicitWidth + 8; implicitHeight: 15
                                    Label {
                                        id: durLbl
                                        anchors.centerIn: parent
                                        text: timelineModel.formatTicksShort(modelData.durationTicks || 0)
                                        color: Theme.textPrimary
                                        font.pixelSize: 9; font.family: Theme.fontMono
                                    }
                                }
                            }

                            Label {
                                text: modelData.name
                                color: Theme.textPrimary
                                font.pixelSize: 10
                                font.weight: Font.Medium
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                            Label {
                                text: modelData.resolutionLabel || modelData.mediaType
                                color: Theme.textMuted
                                font.pixelSize: 9
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            visible: !browser.gridView
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 8
                            OrIcon {
                                name: modelData.mediaType === "audio" ? "audio" : (modelData.mediaType === "caption" ? "captions" : "video")
                                color: Theme.accentHover; width: 16; height: 16
                            }
                            ColumnLayout {
                                spacing: 1; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: 11; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                Label { text: modelData.resolutionLabel || modelData.mediaType; color: Theme.textMuted; font.pixelSize: 9 }
                            }
                        }

                        MouseArea {
                            id: hoverArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onDoubleClicked: {
                                var kind = modelData.mediaType === "caption" ? "text" : modelData.mediaType;
                                var trkId = timelineModel.firstTrackIdByKind(kind);
                                timelineModel.addClip(trkId, {
                                    mediaId: modelData.id,
                                    name: modelData.name,
                                    kind: kind,
                                    sourcePath: modelData.filePath,
                                    thumbnailPath: modelData.mediaType === "image" ? modelData.filePath : "",
                                    startTicks: timelineModel.playheadTicks,
                                    durationTicks: modelData.durationTicks || 240000
                                });
                            }
                        }
                    }
                }
            }
        }
    }
}
