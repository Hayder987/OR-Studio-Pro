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
    signal addTextRequested(var preset)
    signal addTransitionRequested(string trId, string trName, real trDur)
    signal assetDragStarted(var item, real winX, real winY)
    signal assetDragMoved(real winX, real winY)
    signal assetDragEnded(real winX, real winY)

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

    function filterCatalog(list) {
        var q = searchQuery.trim().toLowerCase();
        if (q === "") return list;
        var out = [];
        for (var i = 0; i < list.length; ++i) {
            var nm = (list[i].name || "").toLowerCase();
            var cat = (list[i].category || "").toLowerCase();
            var desc = (list[i].description || "").toLowerCase();
            if (nm.indexOf(q) >= 0 || cat.indexOf(q) >= 0 || desc.indexOf(q) >= 0) out.push(list[i]);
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
            var p = projectModel.normalizeLocalPath(selectedFile.toString());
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
            var p = projectModel.normalizeLocalPath(selectedFile.toString());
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
            var p = projectModel.normalizeLocalPath(selectedFile.toString());
            var fmt = p.toLowerCase().endsWith(".vtt") ? "vtt" : "srt";
            if (p !== "") subtitleCodec.exportFromTimeline(timelineModel, p, fmt);
        }
    }

    Dialog {
        id: newBinDlg
        title: "New Media Bin"
        modal: true
        anchors.centerIn: parent
        width: 340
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
            implicitHeight: 36
            placeholderText: "Bin name..."
            color: Theme.textPrimary
            font.pixelSize: Theme.fontMd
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
                    font.pixelSize: Theme.fontLg
                    font.weight: Font.DemiBold
                }
                Label {
                    text: {
                        if (browser.activeCategory === "effects") return browser.filterCatalog(effectRegistry.effects).length + " effects";
                        if (browser.activeCategory === "transitions") return browser.filterCatalog(effectRegistry.transitions).length + " transitions";
                        if (browser.activeCategory === "text") return browser.filterCatalog(subtitleCodec.titleTemplates).length + " templates";
                        if (browser.activeCategory === "stickers") return browser.filterCatalog(subtitleCodec.stickerPresets).length + " stickers";
                        var n = browser.filteredItems().length;
                        return n + " item" + (n === 1 ? "" : "s");
                    }
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontXs
                }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: browser.closeRequested()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: OrIcon { name: "close"; color: Theme.textSecondary; width: 13; height: 13; anchors.centerIn: parent }
            }
        }

        // Search box
        TextField {
            Layout.fillWidth: true
            implicitHeight: 34
            placeholderText: "Search " + browser.activeCategory + "..."
            placeholderTextColor: Theme.textMuted
            color: Theme.textPrimary
            font.pixelSize: Theme.fontMd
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
                width: 14; height: 14
                anchors.left: parent.left
                anchors.leftMargin: 9
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        // Media category chips
        GridLayout {
            visible: browser.activeCategory === "media"
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 6
            rowSpacing: 5

            Repeater {
                model: ["All media", "Favorites", "Audio", "Captions", "Footage", "Graphics"]
                Button {
                    required property string modelData
                    readonly property bool isActive: browser.activeBin === modelData
                    Layout.fillWidth: true
                    implicitHeight: 29
                    onClicked: browser.activeBin = modelData
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: parent.isActive ? Theme.accentSubtle : Theme.bgSurface
                        border.color: parent.isActive ? Theme.selectionBorder : Theme.border
                        border.width: 1
                    }
                    contentItem: RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8; anchors.rightMargin: 8
                        spacing: 5
                        OrIcon {
                            name: modelData === "Favorites" ? "star" : "folder"
                            color: parent.parent.isActive ? Theme.selectionBorder : Theme.textMuted
                            width: 12; height: 12
                        }
                        Label {
                            text: modelData
                            font.pixelSize: Theme.fontXs
                            color: parent.parent.isActive ? Theme.textPrimary : Theme.textSecondary
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: browser.countForBin(modelData)
                            font.pixelSize: Theme.fontXs
                            color: parent.parent.isActive ? Theme.selectionBorder : Theme.textMuted
                        }
                    }
                }
            }
        }

        // + New bin / Import folder link row
        RowLayout {
            visible: browser.activeCategory === "media"
            Layout.fillWidth: true
            spacing: 8
            ToolButton {
                implicitHeight: 26; leftPadding: 4; rightPadding: 6
                onClicked: newBinDlg.open()
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: RowLayout {
                    spacing: 4
                    OrIcon { name: "plus"; color: Theme.textMuted; width: 12; height: 12 }
                    Label { text: "New bin"; color: Theme.textSecondary; font.pixelSize: Theme.fontXs }
                }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitHeight: 26; leftPadding: 4; rightPadding: 6
                onClicked: importFolderDlg.open()
                ToolTip.visible: hovered; ToolTip.text: "Import all supported media from a folder"
                background: Rectangle { radius: 4; color: parent.hovered ? Theme.bgHover : "transparent" }
                contentItem: RowLayout {
                    spacing: 4
                    OrIcon { name: "folder"; color: Theme.textMuted; width: 12; height: 12 }
                    Label { text: "Import folder"; color: Theme.textSecondary; font.pixelSize: Theme.fontXs }
                }
            }
        }

        // Import + filter bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            visible: browser.activeCategory === "media" || browser.activeCategory === "audio" || browser.activeCategory === "captions"

            Button {
                id: importBtn
                implicitHeight: 32; leftPadding: 11; rightPadding: 12
                onClicked: importFilesDlg.open()
                background: Rectangle { radius: Theme.radiusSm; color: importBtn.hovered ? Theme.bgHover : Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: RowLayout {
                    spacing: 5
                    OrIcon { name: "import"; color: Theme.accentHover; width: 14; height: 14 }
                    Label { text: "Import"; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.weight: Font.Medium }
                }
            }
            ComboBox {
                visible: browser.activeCategory === "media"
                Layout.fillWidth: true
                implicitHeight: 32
                font.pixelSize: Theme.fontXs
                model: ["All types", "Video", "Audio", "Image", "Caption", "Favorites"]
                onCurrentTextChanged: browser.typeFilter = currentText
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 9; rightPadding: 20; text: parent.displayText; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 11; height: 11; x: parent.width - 17; y: (parent.height - 11) / 2 }
            }
            Item { visible: browser.activeCategory !== "media"; Layout.fillWidth: true }
        }

        // Sort + grid/list toggle row
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            visible: browser.activeCategory === "media" || browser.activeCategory === "audio" || browser.activeCategory === "captions"

            ComboBox {
                implicitWidth: 108
                implicitHeight: 28
                font.pixelSize: Theme.fontXs
                model: ["Added", "Name", "Duration"]
                onCurrentTextChanged: browser.sortMode = currentText
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                contentItem: Label { leftPadding: 9; rightPadding: 20; text: parent.displayText; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; verticalAlignment: Text.AlignVCenter }
                indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 11; height: 11; x: parent.width - 17; y: (parent.height - 11) / 2 }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: browser.gridView = true
                background: Rectangle { radius: 4; color: browser.gridView ? Theme.accentSubtle : "transparent"; border.color: browser.gridView ? Theme.selectionBorder : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "grid"; color: browser.gridView ? Theme.selectionBorder : Theme.textMuted; width: 13; height: 13; anchors.centerIn: parent }
            }
            ToolButton {
                implicitWidth: 28; implicitHeight: 28
                onClicked: browser.gridView = false
                background: Rectangle { radius: 4; color: !browser.gridView ? Theme.accentSubtle : "transparent"; border.color: !browser.gridView ? Theme.selectionBorder : "transparent"; border.width: 1 }
                contentItem: OrIcon { name: "list"; color: !browser.gridView ? Theme.selectionBorder : Theme.textMuted; width: 13; height: 13; anchors.centerIn: parent }
            }
        }

        // Background asset status pill
        Rectangle {
            visible: mediaManager.busy
            Layout.fillWidth: true
            implicitHeight: 26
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
                    font.pixelSize: Theme.fontXs
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
            }
        }

        // Reusable draggable catalog card delegate helper for Text (30), Effects (30), Transitions (30), Stickers (30)
        // ─── 30 EDITABLE TITLE TEMPLATES ─────────────────────────────────────
        ScrollView {
            id: txtScroll
            visible: browser.activeCategory === "text"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                width: Math.max(0, txtScroll.availableWidth - 10)
                spacing: 6
                Label {
                    text: "Drag to timeline or click + to insert at playhead."
                    color: Theme.textMuted; font.pixelSize: Theme.fontXs; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Repeater {
                    model: browser.filterCatalog(subtitleCodec.titleTemplates)
                    Rectangle {
                        id: txtCard
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 54
                        radius: Theme.radiusSm
                        HoverHandler { id: txtHover }
                        color: txtHover.hovered ? Theme.bgHover : Theme.bgSurface
                        border.color: txtHover.hovered ? Theme.selectionBorder : Theme.border
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 8; spacing: 9
                            Rectangle {
                                width: 38; height: 34; radius: 5
                                color: modelData.textBgOpacity > 0.2 ? modelData.textBgColor : "#1E293B"
                                border.color: modelData.textColor || "#FFFFFF"; border.width: 1
                                Label {
                                    anchors.centerIn: parent; text: "Aa"
                                    color: modelData.textColor || "#FFFFFF"
                                    font.pixelSize: 15; font.weight: Font.Bold
                                }
                            }
                            ColumnLayout {
                                spacing: 1; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
                                Label { text: modelData.category + " · " + modelData.textAnimationIn; color: Theme.textMuted; font.pixelSize: Theme.fontXs; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            ToolButton {
                                visible: txtHover.hovered || hovered
                                implicitWidth: 28; implicitHeight: 28; z: 3
                                ToolTip.visible: hovered; ToolTip.text: "Insert at playhead"
                                onClicked: browser.addTextRequested(txtCard.modelData)
                                background: Rectangle { radius: 14; color: parent.hovered ? Theme.exportBlueHover : Theme.exportBlue }
                                contentItem: OrIcon { name: "plus"; color: "#FFFFFF"; width: 14; height: 14; anchors.centerIn: parent }
                            }
                        }

                        MouseArea {
                            id: txtMouse
                            anchors.fill: parent; anchors.rightMargin: 36
                            hoverEnabled: true; preventStealing: true; cursorShape: Qt.OpenHandCursor
                            property bool dragging: false
                            property real startX: 0; property real startY: 0
                            onPressed: function(mouse) { startX = mouse.x; startY = mouse.y; dragging = false; }
                            onPositionChanged: function(mouse) {
                                if (!pressed) return;
                                var pt = mapToItem(null, mouse.x, mouse.y);
                                if (!dragging && (Math.abs(mouse.x - startX) > 6 || Math.abs(mouse.y - startY) > 6)) {
                                    dragging = true;
                                    browser.assetDragStarted({ kind: "text", id: txtCard.modelData.id, label: txtCard.modelData.name, payload: txtCard.modelData }, pt.x, pt.y);
                                } else if (dragging) {
                                    browser.assetDragMoved(pt.x, pt.y);
                                }
                            }
                            onReleased: function(mouse) {
                                if (dragging) {
                                    var pt = mapToItem(null, mouse.x, mouse.y);
                                    browser.assetDragEnded(pt.x, pt.y);
                                    dragging = false;
                                }
                            }
                            onCanceled: {
                                if (dragging) {
                                    browser.assetDragEnded(-1, -1);
                                    dragging = false;
                                }
                            }
                            onDoubleClicked: browser.addTextRequested(txtCard.modelData)
                        }
                    }
                }
            }
        }

        // ─── 30 TRANSITIONS CATALOG ──────────────────────────────────────────
        ScrollView {
            id: trScroll
            visible: browser.activeCategory === "transitions"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                width: Math.max(0, trScroll.availableWidth - 10)
                spacing: 6
                Label {
                    text: "Select a clip or drag onto the timeline to add at the cut."
                    color: Theme.textMuted; font.pixelSize: Theme.fontXs; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Repeater {
                    model: browser.filterCatalog(effectRegistry.transitions)
                    Rectangle {
                        id: trCard
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 52
                        radius: Theme.radiusSm
                        HoverHandler { id: trHover }
                        color: trHover.hovered ? Theme.bgHover : Theme.bgSurface
                        border.color: trHover.hovered ? Theme.selectionBorder : Theme.border
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 8; spacing: 9
                            Rectangle {
                                width: 34; height: 32; radius: 5; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1
                                OrIcon { name: "transitions"; color: Theme.selectionBorder; width: 15; height: 15; anchors.centerIn: parent }
                            }
                            ColumnLayout {
                                spacing: 1; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
                                Label { text: modelData.category + " · " + modelData.defaultDurationSec.toFixed(1) + "s"; color: Theme.textMuted; font.pixelSize: Theme.fontXs; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            ToolButton {
                                visible: trHover.hovered || hovered
                                implicitWidth: 28; implicitHeight: 28; z: 3
                                ToolTip.visible: hovered; ToolTip.text: "Apply transition"
                                onClicked: browser.addTransitionRequested(trCard.modelData.id, trCard.modelData.name, trCard.modelData.defaultDurationSec)
                                background: Rectangle { radius: 14; color: parent.hovered ? Theme.exportBlueHover : Theme.exportBlue }
                                contentItem: OrIcon { name: "plus"; color: "#FFFFFF"; width: 14; height: 14; anchors.centerIn: parent }
                            }
                        }

                        MouseArea {
                            id: trMouse
                            anchors.fill: parent; anchors.rightMargin: 36
                            hoverEnabled: true; preventStealing: true; cursorShape: Qt.OpenHandCursor
                            property bool dragging: false
                            property real startX: 0; property real startY: 0
                            onPressed: function(mouse) { startX = mouse.x; startY = mouse.y; dragging = false; }
                            onPositionChanged: function(mouse) {
                                if (!pressed) return;
                                var pt = mapToItem(null, mouse.x, mouse.y);
                                if (!dragging && (Math.abs(mouse.x - startX) > 6 || Math.abs(mouse.y - startY) > 6)) {
                                    dragging = true;
                                    browser.assetDragStarted({ kind: "transition", id: trCard.modelData.id, label: trCard.modelData.name, payload: trCard.modelData }, pt.x, pt.y);
                                } else if (dragging) {
                                    browser.assetDragMoved(pt.x, pt.y);
                                }
                            }
                            onReleased: function(mouse) {
                                if (dragging) {
                                    var pt = mapToItem(null, mouse.x, mouse.y);
                                    browser.assetDragEnded(pt.x, pt.y);
                                    dragging = false;
                                }
                            }
                            onCanceled: {
                                if (dragging) {
                                    browser.assetDragEnded(-1, -1);
                                    dragging = false;
                                }
                            }
                            onDoubleClicked: browser.addTransitionRequested(trCard.modelData.id, trCard.modelData.name, trCard.modelData.defaultDurationSec)
                        }
                    }
                }
            }
        }

        // ─── 30 EFFECTS CATALOG ──────────────────────────────────────────────
        ScrollView {
            id: fxScroll
            visible: browser.activeCategory === "effects"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                width: Math.max(0, fxScroll.availableWidth - 10)
                spacing: 6
                Label {
                    text: timelineModel.selectedClipId !== ""
                          ? "Drag onto timeline or click + to apply to selected clip."
                          : "Select a clip or drag an effect to the timeline."
                    color: Theme.textMuted; font.pixelSize: Theme.fontXs; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Repeater {
                    model: browser.filterCatalog(effectRegistry.effects)
                    Rectangle {
                        id: fxCatCard
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 52
                        radius: Theme.radiusSm
                        HoverHandler { id: fxCatHover }
                        color: fxCatHover.hovered ? Theme.bgHover : Theme.bgSurface
                        border.color: fxCatHover.hovered ? Theme.selectionBorder : Theme.border
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 8; spacing: 9
                            Rectangle {
                                width: 34; height: 32; radius: 5; color: "#1A2540"; border.color: "#3B82F6"; border.width: 1
                                OrIcon { name: "effects"; color: Theme.selectionBorder; width: 15; height: 15; anchors.centerIn: parent }
                            }
                            ColumnLayout {
                                spacing: 1; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
                                Label { text: modelData.category + " · " + modelData.description; color: Theme.textMuted; font.pixelSize: Theme.fontXs; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            ToolButton {
                                visible: fxCatHover.hovered || hovered
                                implicitWidth: 28; implicitHeight: 28; z: 3
                                ToolTip.visible: hovered; ToolTip.text: "Apply effect to selected clip"
                                onClicked: {
                                    var target = timelineModel.selectedClipId;
                                    if (target !== "") {
                                        var inst = effectRegistry.defaultEffectInstanceVariant(fxCatCard.modelData.id);
                                        timelineModel.addEffectToClip(target, inst);
                                    }
                                }
                                background: Rectangle { radius: 14; color: parent.hovered ? Theme.exportBlueHover : Theme.exportBlue }
                                contentItem: OrIcon { name: "plus"; color: "#FFFFFF"; width: 14; height: 14; anchors.centerIn: parent }
                            }
                        }

                        MouseArea {
                            id: fxCatMouse
                            anchors.fill: parent; anchors.rightMargin: 36
                            hoverEnabled: true; preventStealing: true; cursorShape: Qt.OpenHandCursor
                            property bool dragging: false
                            property real startX: 0; property real startY: 0
                            onPressed: function(mouse) { startX = mouse.x; startY = mouse.y; dragging = false; }
                            onPositionChanged: function(mouse) {
                                if (!pressed) return;
                                var pt = mapToItem(null, mouse.x, mouse.y);
                                if (!dragging && (Math.abs(mouse.x - startX) > 6 || Math.abs(mouse.y - startY) > 6)) {
                                    dragging = true;
                                    browser.assetDragStarted({ kind: "effect", id: fxCatCard.modelData.id, label: fxCatCard.modelData.name, payload: fxCatCard.modelData }, pt.x, pt.y);
                                } else if (dragging) {
                                    browser.assetDragMoved(pt.x, pt.y);
                                }
                            }
                            onReleased: function(mouse) {
                                if (dragging) {
                                    var pt = mapToItem(null, mouse.x, mouse.y);
                                    browser.assetDragEnded(pt.x, pt.y);
                                    dragging = false;
                                }
                            }
                            onCanceled: {
                                if (dragging) {
                                    browser.assetDragEnded(-1, -1);
                                    dragging = false;
                                }
                            }
                            onDoubleClicked: {
                                if (timelineModel.selectedClipId !== "") {
                                    var inst = effectRegistry.defaultEffectInstanceVariant(fxCatCard.modelData.id);
                                    timelineModel.addEffectToClip(timelineModel.selectedClipId, inst);
                                }
                            }
                        }
                    }
                }
            }
        }

        // ─── 30 ORIGINAL COLORFUL ANIMATED STICKERS ──────────────────────────
        ScrollView {
            id: stkScroll
            visible: browser.activeCategory === "stickers"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            GridLayout {
                width: Math.max(0, stkScroll.availableWidth - 10)
                columns: 2
                columnSpacing: 6
                rowSpacing: 6
                Repeater {
                    model: browser.filterCatalog(subtitleCodec.stickerPresets)
                    Rectangle {
                        id: stkCard
                        required property var modelData
                        readonly property string svgPath: subtitleCodec.generateStickerSvg(modelData.id)
                        Layout.fillWidth: true; implicitHeight: 82
                        radius: Theme.radiusSm
                        color: stkMouse.containsMouse ? Theme.bgHover : Theme.bgSurface
                        border.color: stkMouse.containsMouse ? Theme.selectionBorder : Theme.border
                        border.width: 1

                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 6; spacing: 3
                            Item {
                                Layout.fillWidth: true; Layout.fillHeight: true
                                Image {
                                    anchors.centerIn: parent
                                    width: 44; height: 44
                                    source: stkCard.svgPath !== "" ? browser.fileUrlFromPath(stkCard.svgPath) : ""
                                    fillMode: Image.PreserveAspectFit
                                    asynchronous: true
                                }
                            }
                            Label {
                                text: modelData.name
                                color: Theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium
                                elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true
                            }
                        }

                        ToolButton {
                            visible: stkMouse.containsMouse || hovered
                            anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 4
                            implicitWidth: 24; implicitHeight: 24; z: 3
                            ToolTip.visible: hovered; ToolTip.text: "Add sticker at playhead"
                            onClicked: {
                                if (stkCard.svgPath !== "") {
                                    var trkId = timelineModel.findOrCreateCompatibleTrack("sticker", timelineModel.playheadTicks, 240000);
                                    timelineModel.addClip(trkId, {
                                        name: stkCard.modelData.name,
                                        kind: "image",
                                        stickerId: stkCard.modelData.id,
                                        stickerAnim: stkCard.modelData.anim || "pulse",
                                        sourcePath: stkCard.svgPath,
                                        startTicks: timelineModel.playheadTicks,
                                        durationTicks: 240000
                                    });
                                }
                            }
                            background: Rectangle { radius: 12; color: parent.hovered ? Theme.exportBlueHover : Theme.exportBlue }
                            contentItem: OrIcon { name: "plus"; color: "#FFFFFF"; width: 12; height: 12; anchors.centerIn: parent }
                        }

                        MouseArea {
                            id: stkMouse
                            anchors.fill: parent
                            hoverEnabled: true; preventStealing: true; cursorShape: Qt.OpenHandCursor
                            property bool dragging: false
                            property real startX: 0; property real startY: 0
                            onPressed: function(mouse) { startX = mouse.x; startY = mouse.y; dragging = false; }
                            onPositionChanged: function(mouse) {
                                if (!pressed) return;
                                var pt = mapToItem(null, mouse.x, mouse.y);
                                if (!dragging && (Math.abs(mouse.x - startX) > 6 || Math.abs(mouse.y - startY) > 6)) {
                                    dragging = true;
                                    browser.assetDragStarted({ kind: "sticker", id: stkCard.modelData.id, label: stkCard.modelData.name, svgPath: stkCard.svgPath, anim: stkCard.modelData.anim || "pulse" }, pt.x, pt.y);
                                } else if (dragging) {
                                    browser.assetDragMoved(pt.x, pt.y);
                                }
                            }
                            onReleased: function(mouse) {
                                if (dragging) {
                                    var pt = mapToItem(null, mouse.x, mouse.y);
                                    browser.assetDragEnded(pt.x, pt.y);
                                    dragging = false;
                                }
                            }
                            onCanceled: {
                                if (dragging) {
                                    browser.assetDragEnded(-1, -1);
                                    dragging = false;
                                }
                            }
                            onDoubleClicked: {
                                if (stkCard.svgPath !== "") {
                                    var trkId = timelineModel.findOrCreateCompatibleTrack("sticker", timelineModel.playheadTicks, 240000);
                                    timelineModel.addClip(trkId, {
                                        name: stkCard.modelData.name,
                                        kind: "image",
                                        stickerId: stkCard.modelData.id,
                                        stickerAnim: stkCard.modelData.anim || "pulse",
                                        sourcePath: stkCard.svgPath,
                                        startTicks: timelineModel.playheadTicks,
                                        durationTicks: 240000
                                    });
                                }
                            }
                        }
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
                Layout.fillWidth: true; implicitHeight: 30
                onClicked: importSubDlg.open()
                background: Rectangle { radius: Theme.radiusSm; color: Theme.accentSubtle; border.color: Theme.accent; border.width: 1 }
                contentItem: Label { text: "Import SRT/VTT → Timeline"; color: Theme.accentHover; font.pixelSize: Theme.fontXs; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
            Button {
                implicitHeight: 30; leftPadding: 10; rightPadding: 10
                onClicked: exportSubDlg.open()
                background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                contentItem: Label { text: "Export"; color: Theme.textSecondary; font.pixelSize: Theme.fontXs; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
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
                cellWidth: browser.gridView ? Math.max(124, width / 2) : width
                cellHeight: browser.gridView ? 128 : 56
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

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 3
                        radius: Theme.radiusMd
                        HoverHandler { id: mediaHover }
                        color: mediaHover.hovered ? Theme.bgHover : Theme.bgSurface
                        border.color: modelData.missing ? Theme.danger
                                      : (mediaHover.hovered ? Theme.selectionBorder : Theme.border)
                        border.width: mediaHover.hovered ? 1.5 : 1

                        ColumnLayout {
                            visible: browser.gridView
                            anchors.fill: parent
                            anchors.margins: 5
                            spacing: 4
                            z: 2

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: 5
                                color: modelData.mediaType === "audio" ? Theme.clipAudioBody
                                       : (modelData.mediaType === "caption" ? Theme.clipCaptionBg : Theme.bgInput)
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
                                    width: 24; height: 24
                                    anchors.centerIn: parent
                                }

                                // Favorite star badge
                                ToolButton {
                                    visible: modelData.favorite === true || mediaHover.hovered || hovered
                                    anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 3
                                    implicitWidth: 22; implicitHeight: 22; padding: 0; z: 3
                                    onClicked: mediaManager.toggleFavorite(modelData.id)
                                    background: Rectangle { radius: 11; color: "#AA0A0D12" }
                                    contentItem: OrIcon {
                                        name: modelData.favorite ? "starFilled" : "star"
                                        color: modelData.favorite ? "#FBBF24" : Theme.textSecondary
                                        width: 12; height: 12; anchors.centerIn: parent
                                    }
                                }

                                // Hover-visible + button to insert at playhead!
                                ToolButton {
                                    visible: mediaHover.hovered || hovered
                                    anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 3
                                    implicitWidth: 26; implicitHeight: 26; padding: 0; z: 4
                                    ToolTip.visible: hovered; ToolTip.text: "Insert at playhead"
                                    onClicked: mediaManager.addMediaToTimeline(modelData.id, -1, "")
                                    background: Rectangle { radius: 13; color: parent.hovered ? Theme.exportBlueHover : Theme.exportBlue; border.color: "#93C5FD"; border.width: 1 }
                                    contentItem: OrIcon { name: "plus"; color: "#FFFFFF"; width: 14; height: 14; anchors.centerIn: parent }
                                }

                                // Missing badge
                                Rectangle {
                                    visible: modelData.missing === true
                                    anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 3
                                    radius: 3; color: "#DDDC2626"
                                    implicitWidth: missLbl.implicitWidth + 8; implicitHeight: 16
                                    Label { id: missLbl; anchors.centerIn: parent; text: "MISSING"; color: "#FFFFFF"; font.pixelSize: 10; font.weight: Font.Bold }
                                }

                                // Duration pill
                                Rectangle {
                                    visible: modelData.durationSec !== undefined && modelData.durationSec > 0
                                    anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 3
                                    radius: 3; color: "#CC0A0D12"
                                    implicitWidth: durLbl.implicitWidth + 8; implicitHeight: 18
                                    Label {
                                        id: durLbl
                                        anchors.centerIn: parent
                                        text: timelineModel.formatTicksShort(modelData.durationTicks || 0)
                                        color: Theme.textPrimary
                                        font.pixelSize: 11; font.family: Theme.fontMono
                                    }
                                }
                            }

                            Label {
                                text: modelData.name
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.Medium
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            visible: !browser.gridView
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 8
                            z: 2
                            Rectangle {
                                width: 46; height: 34; radius: 4; color: Theme.bgInput; clip: true
                                Image { anchors.fill: parent; visible: cardWrap.thumbSrc !== ""; source: cardWrap.thumbSrc; fillMode: Image.PreserveAspectCrop; asynchronous: true }
                                OrIcon { visible: cardWrap.thumbSrc === ""; name: modelData.mediaType === "audio" ? "audio" : (modelData.mediaType === "caption" ? "captions" : "video"); color: Theme.accentHover; width: 16; height: 16; anchors.centerIn: parent }
                            }
                            ColumnLayout {
                                spacing: 1; Layout.fillWidth: true
                                Label { text: modelData.name; color: Theme.textPrimary; font.pixelSize: Theme.fontSm; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                Label { text: modelData.resolutionLabel || modelData.mediaType; color: Theme.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            ToolButton {
                                visible: mediaHover.hovered || hovered
                                implicitWidth: 24; implicitHeight: 24; z: 4
                                onClicked: mediaManager.addMediaToTimeline(modelData.id, -1, "")
                                background: Rectangle { radius: 12; color: Theme.exportBlue }
                                contentItem: OrIcon { name: "plus"; color: "#FFFFFF"; width: 12; height: 12; anchors.centerIn: parent }
                            }
                        }

                        MouseArea {
                            id: cardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            preventStealing: true
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            cursorShape: Qt.OpenHandCursor
                            property bool dragging: false
                            property real startX: 0; property real startY: 0
                            onPressed: function(mouse) {
                                startX = mouse.x; startY = mouse.y; dragging = false;
                            }
                            onPositionChanged: function(mouse) {
                                if (!pressed || !(mouse.buttons & Qt.LeftButton)) return;
                                var pt = mapToItem(null, mouse.x, mouse.y);
                                if (!dragging && (Math.abs(mouse.x - startX) > 6 || Math.abs(mouse.y - startY) > 6)) {
                                    dragging = true;
                                    browser.assetDragStarted({ kind: "media", id: modelData.id, label: modelData.name }, pt.x, pt.y);
                                } else if (dragging) {
                                    browser.assetDragMoved(pt.x, pt.y);
                                }
                            }
                            onReleased: function(mouse) {
                                if (dragging) {
                                    var pt = mapToItem(null, mouse.x, mouse.y);
                                    browser.assetDragEnded(pt.x, pt.y);
                                    dragging = false;
                                }
                            }
                            onCanceled: {
                                if (dragging) {
                                    browser.assetDragEnded(-1, -1);
                                    dragging = false;
                                }
                            }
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
                            MenuItem { text: "Insert at Playhead"; onTriggered: mediaManager.addMediaToTimeline(modelData.id, -1, "") }
                            MenuItem {
                                visible: timelineModel.selectedClipId !== "" && (modelData.mediaType === "video" || modelData.mediaType === "image" || modelData.mediaType === "audio")
                                height: visible ? implicitHeight : 0
                                text: "Replace Selected Clip"
                                onTriggered: timelineModel.replaceClipMedia(timelineModel.selectedClipId, modelData)
                            }
                            MenuItem { text: modelData.favorite ? "Remove from Favorites" : "Add to Favorites"; onTriggered: mediaManager.toggleFavorite(modelData.id) }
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
                            MenuItem { text: "Relink Media..."; onTriggered: { browser.pendingRelinkMediaId = modelData.id; relinkDlg.open(); } }
                            MenuSeparator {}
                            MenuItem { text: "Remove from Project"; onTriggered: mediaManager.removeMedia(modelData.id) }
                        }
                    }
                }
            }
        }
    }
}
