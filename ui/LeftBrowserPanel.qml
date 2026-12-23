import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Rectangle {
    id: browser
    color: Theme.bgPanel
    clip: true

    property string activeCategory: "media"
    property string activeBin: "All media"
    property string typeFilter: "All types"
    property string sortMode: "Added"
    property string searchQuery: ""
    property bool gridView: true
    property string pendingRelinkMediaId: ""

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

    function fileUrlFromPath(p) {
        if (!p || p === "") return "";
        return "file:///" + p.replace(/\\/g, "/");
    }

    function countForBin(binName) {
        var items = projectModel.mediaItems;
        if (binName === "All media") return items.length;
        if (binName === "Favorites") {
            var fc = 0;
            for (var j = 0; j < items.length; ++j) if (items[j].favorite) fc++;
            return fc;
        }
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
            if (activeCategory === "media") {
                if (activeBin === "Favorites" && !it.favorite) continue;
                else if (activeBin !== "All media" && activeBin !== "Favorites" && it.bin !== activeBin) continue;
                if (typeFilter === "Video" && it.mediaType !== "video") continue;
                if (typeFilter === "Audio" && it.mediaType !== "audio") continue;
                if (typeFilter === "Image" && it.mediaType !== "image") continue;
                if (typeFilter === "Caption" && it.mediaType !== "caption") continue;
                if (typeFilter === "Favorites" && !it.favorite) continue;
            }
            if (q !== "" && it.name.toLowerCase().indexOf(q) < 0) continue;
            out.push(it);
        }
        if (sortMode === "Name") {
            out.sort(function(a, b) { return a.name.localeCompare(b.name); });
        } else if (sortMode === "Duration") {
            out.sort(function(a, b) { return (b.durationTicks || 0) - (a.durationTicks || 0); });
        }
        return out;
    }

    FileDialog {
        id: importFilesDlg
        title: "Import Media Files"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "All Supported Media (*.mp4 *.mov *.mkv *.avi *.webm *.m4v *.mp3 *.wav *.aac *.flac *.m4a *.ogg *.png *.jpg *.jpeg *.tiff *.tif *.webp *.gif *.avif *.svg *.exr *.srt *.vtt)",
            "Video (*.mp4 *.mov *.mkv *.avi *.webm *.m4v)",
            "Audio (*.mp3 *.wav *.aac *.flac *.m4a *.ogg)",
            "Images (*.png *.jpg *.jpeg *.tiff *.tif *.webp *.gif *.avif *.svg *.exr)",
            "Captions (*.srt *.vtt)",
            "All Files (*)"
        ]
        onAccepted: mediaManager.importUrls(selectedFiles)
    }

    FolderDialog {
        id: importFolderDlg
        title: "Import Media Folder"
        onAccepted: mediaManager.importUrls([selectedFolder])
    }

    FileDialog {
        id: relinkDlg
        title: "Relink Missing Media"
        fileMode: FileDialog.OpenFile
        onAccepted: {
            var p = selectedFile.toString().replace(/^file:\/\/\//, "");
            if (browser.pendingRelinkMediaId !== "" && p !== "") {
                mediaManager.relinkMedia(browser.pendingRelinkMediaId, p);
            }
            browser.pendingRelinkMediaId = "";
        }
    }

    FileDialog {
        id: importSubDlg
        title: "Import Subtitles (SRT / VTT)"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Subtitle Files (*.srt *.vtt)", "All Files (*)"]
        onAccepted: {
            var p = selectedFile.toString().replace(/^file:\/\/\//, "");
            if (p !== "") subtitleCodec.importToTimeline(timelineModel, p);
        }
    }

    FileDialog {
        id: exportSubDlg
        title: "Export Subtitles (SRT / VTT)"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "srt"
        nameFilters: ["SubRip (*.srt)", "WebVTT (*.vtt)"]
        onAccepted: {
            var p = selectedFile.toString().replace(/^file:\/\/\//, "");
            var fmt = p.toLowerCase().endsWith(".vtt") ? "vtt" : "srt";
            if (p !== "") subtitleCodec.exportFromTimeline(timelineModel, p, fmt);
        }
    }

    Dialog {
        id: newBinDlg
        title: "New Media Bin"
        modal: true
        anchors.centerIn: parent
        width: 300
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }
        onAccepted: {
            if (newBinInput.text.trim() !== "") {
                projectModel.addBin(newBinInput.text.trim());
                newBinInput.text = "";
            }
        }
        TextField {
            id: newBinInput
            width: parent.width
            placeholderText: "Bin name..."
            color: Theme.textPrimary
            background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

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
            implicitHeight: 30
            placeholderText: "Search " + browser.activeCategory + "..."
            placeholderTextColor: Theme.textMuted
            color: Theme.textPrimary
            font.pixelSize: 12
            leftPadding: 28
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
                anchors.leftMargin: 8
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        // Media category chips (2-column matching upper-ui.png)
        GridLayout {
            visible: browser.activeCategory === "media"
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            rowSpacing: 4

            Repeater {
                model: ["All media", "Favorites", "Audio", "Captions", "Footage", "Graphics"]
                Button {
                    required property string modelData
                    readonly property bool isActive: browser.activeBin === modelData
                    Layout.fillWidth: true
                    implicitHeight: 25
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
                        OrIcon {
                            name: modelData === "Favorites" ? "star" : "folder"
                            color: parent.parent.isActive ? Theme.accentHover : Theme.textMuted
                            width: 11; height: 11
                        }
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

        // + New folder / Import folder link row
        RowLayout {
            visible: browser.activeCategory === "media"
            Layout.fillWidth: true
            spacing: 8
            ToolButton {
                implicitHeight: 22; leftPadding: 4; rightPadding: 6
                onClicked: newBinDlg.open()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: RowLayout {
                    spacing: 4
                    OrIcon { name: "plus"; color: Theme.textMuted; width: 10; height: 10 }
                    Label { text: "New bin"; color: Theme.textSecondary; font.pixelSize: 10 }
                }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitHeight: 22; leftPadding: 4; rightPadding: 6
                onClicked: importFolderDlg.open()
                ToolTip.visible: hovered; ToolTip.text: "Import all supported media from a folder"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: RowLayout {
                    spacing: 4
                    OrIcon { name: "folder"; color: Theme.textMuted; width: 10; height: 10 }
                    Label { text: "Import folder"; color: Theme.textSecondary; font.pixelSize: 10 }
                }
            }
        }

        // Import + filter bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 5
            visible: browser.activeCategory === "media" || browser.activeCategory === "audio" || browser.activeCategory === "captions"

            Button {
                id: importBtn
                implicitHeight: 28; leftPadding: 9; rightPadding: 10
                onClicked: importFilesDlg.open()
                background: Rectangle { radius: Theme.radiusSm; color: importBtn.hovered ? Theme.bgHover : Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: RowLayout {
                    spacing: 4
                    OrIcon { name: "import"; color: Theme.accentHover; width: 12; height: 12 }
                    Label { text: "Import"; color: Theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium }
                }
            }
            ComboBox {
                visible: browser.activeCategory === "media"
                Layout.fillWidth: true
                implicitHeight: 28
                font.pixelSize: 10
                model: ["All types", "Video", "Audio", "Image", "Caption", "Favorites"]
                onCurrentTextChanged: browser.typeFilter = currentText
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 8; rightPadding: 20; text: parent.displayText; color: Theme.textSecondary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 16; y: (parent.height - 10) / 2 }
            }
            Item { visible: browser.activeCategory !== "media"; Layout.fillWidth: true }
        }

        // Sort + grid/list toggle row
        RowLayout {
            Layout.fillWidth: true
            spacing: 5
            visible: browser.activeCategory === "media" || browser.activeCategory === "audio" || browser.activeCategory === "captions"

            ComboBox {
                implicitWidth: 92
                implicitHeight: 24
                font.pixelSize: 10
                model: ["Added", "Name", "Duration"]
                onCurrentTextChanged: browser.sortMode = currentText
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 8; rightPadding: 20; text: parent.displayText; color: Theme.textSecondary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 16; y: (parent.height - 10) / 2 }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 24; implicitHeight: 24
                onClicked: browser.gridView = true
                background: Rectangle { radius: 4; color: browser.gridView ? Theme.accentSubtle : "transparent"; border.color: browser.gridView ? Theme.accent : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "grid"; color: browser.gridView ? Theme.accentHover : Theme.textMuted; width: 12; height: 12; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 24; implicitHeight: 24
                onClicked: browser.gridView = false
                background: Rectangle { radius: 4; color: !browser.gridView ? Theme.accentSubtle : "transparent"; border.color: !browser.gridView ? Theme.accent : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "list"; color: !browser.gridView ? Theme.accentHover : Theme.textMuted; width: 12; height: 12; anchors.centerIn: parent }
            }
        }

        // Live OS Dropzone banner (matches upper-ui.png)
        Rectangle {
            id: dropBanner
            visible: browser.activeCategory === "media"
            Layout.fillWidth: true
            implicitHeight: 46
            radius: Theme.radiusMd
            color: browserDrop.containsDrag ? Theme.accentSubtle : Theme.bgInput
            border.color: browserDrop.containsDrag ? Theme.accent : Theme.borderStrong
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8
                OrIcon { name: "import"; color: browserDrop.containsDrag ? Theme.accentHover : Theme.textMuted; width: 14; height: 14 }
                Label {
                    text: browserDrop.containsDrag
                          ? "Release to import media files or folders..."
                          : "Drop video, audio or images anywhere in the window to import them."
                    color: browserDrop.containsDrag ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
            DropArea {
                id: browserDrop
                anchors.fill: parent
                onDropped: function(drop) {
                    if (drop.hasUrls) {
                        mediaManager.importUrls(drop.urls);
                        drop.acceptProposedAction();
                    }
                }
            }
        }

        // Background asset generation status pill
        Rectangle {
            visible: mediaManager.busy
            Layout.fillWidth: true
            implicitHeight: 22
            radius: Theme.radiusSm
            color: Theme.accentSubtle
            border.color: Theme.accent
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8; anchors.rightMargin: 8
                spacing: 6
                Rectangle { width: 6; height: 6; radius: 3; color: Theme.accentHover }
                Label {
                    text: mediaManager.statusText + " (" + mediaManager.pendingJobs + ")"
                    color: Theme.textPrimary
                    font.pixelSize: 9
                    Layout.fillWidth: true
                    elide: Text.ElideRight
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

        // Transitions catalog (all registered transitions)
        ScrollView {
            visible: browser.activeCategory === "transitions"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ColumnLayout {
                width: parent.width - 4
                spacing: 5
                Label {
                    text: "Select a clip on the timeline, then click a transition to place it across the cut."
                    color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Repeater {
                    model: effectRegistry.transitions
                    Button {
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 42
                        onClicked: timelineModel.addTransitionAtSelectedCut(modelData.id, modelData.name, modelData.defaultDurationSec)
                        background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: parent.hovered ? Theme.accent : Theme.border; border.width: 1 }
                        contentItem: RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 9; anchors.rightMargin: 9; spacing: 8
                            OrIcon { name: "transitions"; color: Theme.accentHover; width: 13; height: 13 }
                            ColumnLayout {
                                spacing: 0; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium }
                                Label { text: modelData.description; color: Theme.textMuted; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            Label { text: "Apply"; color: Theme.accentHover; font.pixelSize: 9 }
                        }
                    }
                }
            }
        }

        // Effects catalog (all registered effects)
        ScrollView {
            visible: browser.activeCategory === "effects"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ColumnLayout {
                width: parent.width - 4
                spacing: 5
                Label {
                    text: timelineModel.selectedClipId !== ""
                          ? "Click any effect to append it to the selected clip's FX stack."
                          : "Select a video or image clip on the timeline to apply effects."
                    color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Repeater {
                    model: effectRegistry.effects
                    Button {
                        required property var modelData
                        enabled: timelineModel.selectedClipId !== ""
                        Layout.fillWidth: true; implicitHeight: 42
                        onClicked: {
                            var inst = effectRegistry.defaultEffectInstanceVariant(modelData.id);
                            timelineModel.addEffectToClip(timelineModel.selectedClipId, inst);
                        }
                        background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: parent.hovered ? Theme.accent : Theme.border; border.width: 1 }
                        contentItem: RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 9; anchors.rightMargin: 9; spacing: 8
                            OrIcon { name: "effects"; color: Theme.accentHover; width: 13; height: 13 }
                            ColumnLayout {
                                spacing: 0; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium }
                                Label { text: modelData.category + " · " + modelData.description; color: Theme.textMuted; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            Label { text: "+ FX"; color: parent.parent.enabled ? Theme.accentHover : Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold }
                        }
                    }
                }
            }
        }

        // Stickers & SVG shapes catalog
        ColumnLayout {
            visible: browser.activeCategory === "stickers"
            Layout.fillWidth: true
            spacing: 6
            Label {
                text: "Original vector SVG graphics added directly to the overlay track."
                color: Theme.textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
            Repeater {
                model: subtitleCodec.stickerPresets
                Button {
                    required property var modelData
                    Layout.fillWidth: true; implicitHeight: 38
                    onClicked: {
                        var svgPath = subtitleCodec.generateStickerSvg(modelData.id);
                        if (svgPath !== "") {
                            var trkId = timelineModel.firstTrackIdByKind("image");
                            timelineModel.addClip(trkId, {
                                name: modelData.name,
                                kind: "image",
                                sourcePath: svgPath,
                                startTicks: timelineModel.playheadTicks,
                                durationTicks: 240000
                            });
                        }
                    }
                    background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.bgHover : Theme.bgSurface; border.color: parent.hovered ? Theme.accent : Theme.border; border.width: 1 }
                    contentItem: RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                        OrIcon { name: "stickers"; color: "#FBBF24"; width: 13; height: 13 }
                        Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: 11; Layout.fillWidth: true }
                        Label { text: "+ Add"; color: Theme.accentHover; font.pixelSize: 10 }
                    }
                }
            }
        }

        // Subtitle import/export quick row inside Captions view
        RowLayout {
            visible: browser.activeCategory === "captions"
            Layout.fillWidth: true
            spacing: 6
            Button {
                Layout.fillWidth: true; implicitHeight: 26
                onClicked: importSubDlg.open()
                background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                contentItem: Label { text: "Import SRT/VTT → Timeline"; color: Theme.accentHover; font.pixelSize: 9; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
            Button {
                implicitHeight: 26; leftPadding: 8; rightPadding: 8
                onClicked: exportSubDlg.open()
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: Label { text: "Export"; color: Theme.textSecondary; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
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
                cellHeight: browser.gridView ? 116 : 48
                model: browser.filteredItems()

                delegate: Item {
                    id: cardWrap
                    required property var modelData
                    readonly property string thumbSrc: (modelData.thumbnailPath && modelData.thumbnailPath !== "")
                                                       ? browser.fileUrlFromPath(modelData.thumbnailPath)
                                                       : ((modelData.mediaType === "image" && modelData.filePath && !modelData.filePath.toLowerCase().endsWith(".avif"))
                                                          ? browser.fileUrlFromPath(modelData.filePath) : "")
                    width: mediaGrid.cellWidth
                    height: mediaGrid.cellHeight

                    Item {
                        id: dragPayload
                        Drag.dragType: Drag.Automatic
                        Drag.keys: ["orstudio-media"]
                        Drag.mimeData: ({ "text/plain": modelData.id })
                        Drag.active: cardMouse.drag.active
                        Drag.hotSpot.x: 12
                        Drag.hotSpot.y: 12
                    }

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 3
                        radius: Theme.radiusMd
                        color: cardMouse.containsMouse ? Theme.bgHover : Theme.bgSurface
                        border.color: modelData.missing ? Theme.danger
                                      : (cardMouse.containsMouse ? Theme.accent : Theme.border)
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
                                    visible: cardWrap.thumbSrc !== ""
                                    source: cardWrap.thumbSrc
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    cache: true
                                }

                                OrIcon {
                                    visible: cardWrap.thumbSrc === ""
                                    name: modelData.mediaType === "audio" ? "audio" : (modelData.mediaType === "caption" ? "captions" : "video")
                                    color: modelData.mediaType === "audio" ? Theme.waveBar : Theme.accentHover
                                    width: 22; height: 22
                                    anchors.centerIn: parent
                                }

                                // Favorite star badge
                                ToolButton {
                                    visible: modelData.favorite === true || cardMouse.containsMouse
                                    anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 3
                                    implicitWidth: 18; implicitHeight: 18; padding: 0
                                    onClicked: mediaManager.toggleFavorite(modelData.id)
                                    background: Rectangle { radius: 9; color: "#AA0A0D12" }
                                    contentItem: OrIcon {
                                        name: modelData.favorite ? "starFilled" : "star"
                                        color: modelData.favorite ? "#FBBF24" : Theme.textSecondary
                                        width: 10; height: 10; anchors.centerIn: parent
                                    }
                                }

                                // Proxy badge
                                Rectangle {
                                    visible: modelData.proxyPath !== undefined && modelData.proxyPath !== ""
                                    anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 3
                                    radius: 3; color: modelData.useProxy ? Theme.accent : "#CC0A0D12"
                                    implicitWidth: proxyLbl.implicitWidth + 6; implicitHeight: 14
                                    Label {
                                        id: proxyLbl
                                        anchors.centerIn: parent
                                        text: modelData.useProxy ? "PROXY ON" : "PROXY"
                                        color: modelData.useProxy ? "#071117" : Theme.accentHover
                                        font.pixelSize: 8; font.weight: Font.Bold
                                    }
                                }

                                // Missing badge
                                Rectangle {
                                    visible: modelData.missing === true
                                    anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 3
                                    radius: 3; color: "#DDDC2626"
                                    implicitWidth: missLbl.implicitWidth + 6; implicitHeight: 14
                                    Label {
                                        id: missLbl
                                        anchors.centerIn: parent
                                        text: "MISSING"
                                        color: "#FFFFFF"
                                        font.pixelSize: 8; font.weight: Font.Bold
                                    }
                                }

                                // Duration pill
                                Rectangle {
                                    visible: modelData.durationSec !== undefined && modelData.durationSec > 0
                                    anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 3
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
                            Rectangle {
                                width: 42; height: 28; radius: 3; color: Theme.bgInput; clip: true
                                Image {
                                    anchors.fill: parent
                                    visible: cardWrap.thumbSrc !== ""
                                    source: cardWrap.thumbSrc
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                }
                                OrIcon {
                                    visible: cardWrap.thumbSrc === ""
                                    name: modelData.mediaType === "audio" ? "audio" : (modelData.mediaType === "caption" ? "captions" : "video")
                                    color: Theme.accentHover; width: 14; height: 14; anchors.centerIn: parent
                                }
                            }
                            ColumnLayout {
                                spacing: 1; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: 11; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                Label { text: modelData.resolutionLabel || modelData.mediaType; color: Theme.textMuted; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            OrIcon {
                                visible: modelData.missing === true
                                name: "warning"; color: Theme.danger; width: 13; height: 13
                            }
                            Label {
                                text: timelineModel.formatTicksShort(modelData.durationTicks || 0)
                                color: Theme.textMuted; font.pixelSize: 9; font.family: Theme.fontMono
                            }
                        }

                        MouseArea {
                            id: cardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            cursorShape: Qt.PointingHandCursor
                            drag.target: dragPayload
                            drag.threshold: 6
                            onClicked: function(mouse) {
                                if (mouse.button === Qt.RightButton) {
                                    cardCtxMenu.open();
                                } else if (modelData.missing) {
                                    browser.pendingRelinkMediaId = modelData.id;
                                    relinkDlg.open();
                                }
                            }
                            onDoubleClicked: function(mouse) {
                                if (mouse.button === Qt.LeftButton) {
                                    mediaManager.addMediaToTimeline(modelData.id, -1, "");
                                }
                            }
                        }

                        Menu {
                            id: cardCtxMenu
                            MenuItem {
                                text: "Add to Timeline"
                                onTriggered: mediaManager.addMediaToTimeline(modelData.id, -1, "")
                            }
                            MenuItem {
                                text: modelData.favorite ? "Remove from Favorites" : "Add to Favorites"
                                onTriggered: mediaManager.toggleFavorite(modelData.id)
                            }
                            MenuItem {
                                visible: modelData.mediaType === "video"
                                height: visible ? implicitHeight : 0
                                text: (modelData.proxyPath && modelData.proxyPath !== "") ? "Rebuild 540p Proxy" : "Generate 540p Proxy"
                                onTriggered: mediaManager.generateProxyForMedia(modelData.id)
                            }
                            MenuItem {
                                visible: modelData.proxyPath !== undefined && modelData.proxyPath !== ""
                                height: visible ? implicitHeight : 0
                                text: modelData.useProxy ? "Switch to Original Media" : "Switch to Proxy Media"
                                onTriggered: mediaManager.toggleUseProxy(modelData.id)
                            }
                            MenuItem {
                                text: "Relink Media..."
                                onTriggered: {
                                    browser.pendingRelinkMediaId = modelData.id;
                                    relinkDlg.open();
                                }
                            }
                            MenuSeparator {}
                            MenuItem {
                                text: "Remove from Project"
                                onTriggered: mediaManager.removeMedia(modelData.id)
                            }
                        }
                    }
                }
            }
        }
    }
}
