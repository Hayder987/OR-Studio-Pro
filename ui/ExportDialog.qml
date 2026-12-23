import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Dialog {
    id: expDlg
    title: "Export Studio & Render Queue"
    modal: true
    anchors.centerIn: parent
    width: 780
    height: 520
    standardButtons: Dialog.Close
    background: Rectangle { radius: Theme.radiusLg; color: Theme.bgPanel; border.color: Theme.borderStrong; border.width: 1 }

    property string outPath: ""
    property string selContainer: "mp4"
    property string selEncoder: "libx264"
    property string selAudioCodec: "aac"
    property int selWidth: projectModel.width || 1920
    property int selHeight: projectModel.height || 1080
    property int selFps: 30
    property int selCrf: 20
    property bool selUseCrf: true
    property int selBitrateKbps: 8000
    property bool useRange: false
    property bool burnSubs: true

    readonly property var resPresets: [
        { label: "3840 × 2160 (4K)", w: 3840, h: 2160 },
        { label: "1920 × 1080 (FHD)", w: 1920, h: 1080 },
        { label: "1280 × 720 (HD)", w: 1280, h: 720 },
        { label: "1080 × 1920 (9:16)", w: 1080, h: 1920 },
        { label: "854 × 480 (SD)", w: 854, h: 480 }
    ]
    readonly property var fpsPresets: [24, 25, 30, 50, 60]

    function findIndexById(list, targetId) {
        if (!list) return 0;
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === targetId) return i;
        }
        return 0;
    }
    function findResIndex(w, h) {
        for (var i = 0; i < resPresets.length; ++i) {
            if (resPresets[i].w === w && resPresets[i].h === h) return i;
        }
        return 1;
    }
    function supportsCrf(enc) {
        return enc === "libx264" || enc === "libx265" || enc === "libvpx-vp9";
    }

    onOpened: {
        if (outPath === "") {
            var baseName = (projectModel.projectName || "or_studio_export").replace(/[^a-zA-Z0-9_-]/g, "_");
            outPath = exportEngine.defaultOutputDir + "/" + baseName + "." + selContainer;
        }
    }

    FileDialog {
        id: saveOutDlg
        title: "Choose Export Output Path"
        fileMode: FileDialog.SaveFile
        nameFilters: ["MP4 Video (*.mp4)", "Matroska (*.mkv)", "QuickTime (*.mov)", "WebM (*.webm)"]
        onAccepted: {
            var p = selectedFile.toString().replace(/^file:\/\/\//, "");
            if (p !== "") expDlg.outPath = p;
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 14

        // LEFT: Export Configuration
        ColumnLayout {
            Layout.preferredWidth: 370
            Layout.fillHeight: true
            spacing: 8

            Label { text: "PRESETS"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold }
            GridLayout {
                Layout.fillWidth: true; columns: 2; columnSpacing: 5; rowSpacing: 5
                Repeater {
                    model: exportEngine.presets
                    Button {
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: 26
                        onClicked: {
                            expDlg.selContainer = modelData.container;
                            expDlg.selEncoder = modelData.encoder;
                            expDlg.selWidth = modelData.width;
                            expDlg.selHeight = modelData.height;
                            expDlg.selFps = modelData.fpsNum;
                            expDlg.selCrf = modelData.crf || 20;
                            expDlg.selUseCrf = expDlg.supportsCrf(modelData.encoder);
                            if (expDlg.outPath !== "") {
                                expDlg.outPath = expDlg.outPath.replace(/\.[^.\/]+$/, "." + modelData.container);
                            }
                        }
                        background: Rectangle { radius: Theme.radiusSm; color: Theme.bgSurface; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { text: modelData.name; color: Theme.textSecondary; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                    }
                }
            }

            Label { text: "OUTPUT FILE"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold }
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                TextField {
                    Layout.fillWidth: true; implicitHeight: 28
                    text: expDlg.outPath
                    onTextChanged: expDlg.outPath = text
                    color: Theme.textPrimary; font.pixelSize: 10; font.family: Theme.fontMono
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                }
                Button {
                    implicitHeight: 28; leftPadding: 10; rightPadding: 10
                    onClicked: saveOutDlg.open()
                    background: Rectangle { radius: Theme.radiusSm; color: Theme.bgRaised; border.color: Theme.borderStrong; border.width: 1 }
                    contentItem: Label { text: "Browse"; color: Theme.textPrimary; font.pixelSize: 10 }
                }
            }

            GridLayout {
                Layout.fillWidth: true; columns: 2; columnSpacing: 8; rowSpacing: 6
                ColumnLayout {
                    spacing: 2; Layout.fillWidth: true
                    Label { text: "CONTAINER"; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold }
                    ComboBox {
                        Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                        model: ["mp4", "mkv", "mov", "webm"]
                        currentIndex: Math.max(0, model.indexOf(expDlg.selContainer))
                        onActivated: {
                            expDlg.selContainer = currentText;
                            if (expDlg.outPath !== "") {
                                expDlg.outPath = expDlg.outPath.replace(/\.[^.\/]+$/, "." + currentText);
                            }
                            if (currentText === "webm" && expDlg.selAudioCodec === "aac") {
                                expDlg.selAudioCodec = "libopus";
                            }
                        }
                        background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { leftPadding: 8; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                        indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                    }
                }
                ColumnLayout {
                    spacing: 2; Layout.fillWidth: true
                    Label { text: "VIDEO ENCODER"; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold }
                    ComboBox {
                        Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                        model: exportEngine.availableEncoders
                        textRole: "label"; valueRole: "id"
                        currentIndex: expDlg.findIndexById(exportEngine.availableEncoders, expDlg.selEncoder)
                        onActivated: {
                            expDlg.selEncoder = currentValue;
                            expDlg.selUseCrf = expDlg.supportsCrf(currentValue);
                        }
                        background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                        indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                    }
                }
                ColumnLayout {
                    spacing: 2; Layout.fillWidth: true
                    Label { text: "RESOLUTION"; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold }
                    ComboBox {
                        Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                        model: expDlg.resPresets
                        textRole: "label"
                        currentIndex: expDlg.findResIndex(expDlg.selWidth, expDlg.selHeight)
                        onActivated: {
                            var p = expDlg.resPresets[currentIndex];
                            expDlg.selWidth = p.w;
                            expDlg.selHeight = p.h;
                        }
                        background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { leftPadding: 8; rightPadding: 18; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                        indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                    }
                }
                ColumnLayout {
                    spacing: 2; Layout.fillWidth: true
                    Label { text: "FRAME RATE"; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold }
                    ComboBox {
                        Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                        model: expDlg.fpsPresets
                        currentIndex: Math.max(0, expDlg.fpsPresets.indexOf(expDlg.selFps))
                        onActivated: expDlg.selFps = expDlg.fpsPresets[currentIndex]
                        background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { leftPadding: 8; text: parent.displayText + " fps"; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                        indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                    }
                }
                ColumnLayout {
                    spacing: 2; Layout.fillWidth: true; Layout.columnSpan: 2
                    Label { text: "AUDIO CODEC"; color: Theme.textMuted; font.pixelSize: 8; font.weight: Font.Bold }
                    ComboBox {
                        Layout.fillWidth: true; implicitHeight: 26; font.pixelSize: 10
                        model: exportEngine.availableAudioCodecs
                        textRole: "label"; valueRole: "id"
                        currentIndex: expDlg.findIndexById(exportEngine.availableAudioCodecs, expDlg.selAudioCodec)
                        onActivated: expDlg.selAudioCodec = currentValue
                        background: Rectangle { radius: Theme.radiusSm; color: Theme.bgInput; border.color: Theme.border; border.width: 1 }
                        contentItem: Label { leftPadding: 8; text: parent.displayText; color: Theme.textPrimary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                        indicator: OrIcon { name: "chevronDown"; color: Theme.textSecondary; width: 10; height: 10; x: parent.width - 15; y: (parent.height - 10) / 2 }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true; spacing: 10
                visible: expDlg.selUseCrf
                Label { text: "Quality (CRF)"; color: Theme.textSecondary; font.pixelSize: 10 }
                Slider {
                    Layout.fillWidth: true; from: 14; to: 30; stepSize: 1; value: expDlg.selCrf
                    onMoved: expDlg.selCrf = Math.round(value)
                }
                Label { text: expDlg.selCrf; color: Theme.accentHover; font.pixelSize: 10; font.family: Theme.fontMono }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                visible: !expDlg.selUseCrf && expDlg.selEncoder !== "prores_ks" && expDlg.selEncoder !== "dnxhd"
                Label { text: "Bitrate (Mbps)"; color: Theme.textSecondary; font.pixelSize: 10 }
                Slider {
                    Layout.fillWidth: true; from: 2; to: 40; stepSize: 1; value: Math.round(expDlg.selBitrateKbps / 1000)
                    onMoved: expDlg.selBitrateKbps = Math.round(value) * 1000
                }
                Label { text: (expDlg.selBitrateKbps / 1000) + "M"; color: Theme.accentHover; font.pixelSize: 10; font.family: Theme.fontMono }
            }

            RowLayout {
                Layout.fillWidth: true; spacing: 14
                CheckBox {
                    id: rangeChk; text: "In/Out range only"; checked: expDlg.useRange
                    onToggled: expDlg.useRange = checked
                    indicator: Rectangle { implicitWidth: 13; implicitHeight: 13; radius: 3; y: (parent.height - height) / 2; color: rangeChk.checked ? Theme.accent : Theme.bgInput; border.color: rangeChk.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1 }
                    contentItem: Label { leftPadding: 19; text: rangeChk.text; color: Theme.textSecondary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                }
                CheckBox {
                    id: subChk; text: "Burn subtitles"; checked: expDlg.burnSubs
                    onToggled: expDlg.burnSubs = checked
                    indicator: Rectangle { implicitWidth: 13; implicitHeight: 13; radius: 3; y: (parent.height - height) / 2; color: subChk.checked ? Theme.accent : Theme.bgInput; border.color: subChk.checked ? Theme.accentHover : Theme.borderStrong; border.width: 1 }
                    contentItem: Label { leftPadding: 19; text: subChk.text; color: Theme.textSecondary; font.pixelSize: 10; verticalAlignment: Text.AlignVCenter }
                }
            }

            Item { Layout.fillHeight: true }

            Button {
                Layout.fillWidth: true; implicitHeight: 36
                enabled: expDlg.outPath.trim() !== ""
                onClicked: {
                    exportEngine.enqueueExport({
                        outputPath: expDlg.outPath,
                        container: expDlg.selContainer,
                        videoEncoder: expDlg.selEncoder,
                        audioCodec: expDlg.selAudioCodec,
                        width: expDlg.selWidth,
                        height: expDlg.selHeight,
                        fpsNum: expDlg.selFps,
                        crf: expDlg.selCrf,
                        useCrf: expDlg.selUseCrf,
                        videoBitrateKbps: expDlg.selBitrateKbps,
                        useInOutRange: expDlg.useRange,
                        burnSubtitles: expDlg.burnSubs
                    });
                }
                background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.accentHover : Theme.accent }
                contentItem: Label { text: "Add to Render Queue & Start"; color: Theme.accentText; font.pixelSize: 12; font.weight: Font.Bold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }

        // RIGHT: Render Queue Monitor
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                Label { text: "RENDER QUEUE"; color: Theme.textMuted; font.pixelSize: 9; font.weight: Font.Bold; Layout.fillWidth: true }
                Button {
                    implicitHeight: 22; leftPadding: 7; rightPadding: 7
                    onClicked: exportEngine.clearCompletedJobs()
                    background: Rectangle { radius: Theme.radiusSm; color: "transparent"; border.color: Theme.border; border.width: 1 }
                    contentItem: Label { text: "Clear Done"; color: Theme.textMuted; font.pixelSize: 9 }
                }
            }

            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                radius: Theme.radiusMd; color: "#090D14"; border.color: Theme.border; border.width: 1

                Label {
                    anchors.centerIn: parent
                    visible: exportEngine.jobs.length === 0
                    text: "No export jobs queued yet."
                    color: Theme.textMuted; font.pixelSize: 11
                }

                ListView {
                    anchors.fill: parent; anchors.margins: 8; spacing: 6; clip: true
                    model: exportEngine.jobs
                    delegate: Rectangle {
                        required property var modelData
                        width: ListView.view.width
                        height: modelData.status === "Failed" ? 98 : 84; radius: Theme.radiusSm
                        color: Theme.bgSurface; border.color: modelData.status === "Completed" ? Theme.success : (modelData.status === "Failed" ? Theme.danger : Theme.border); border.width: 1
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 8; spacing: 4
                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: modelData.title; color: Theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                Label { text: modelData.status.toUpperCase(); color: modelData.status === "Completed" ? Theme.success : (modelData.status === "Failed" ? Theme.danger : Theme.accentHover); font.pixelSize: 8; font.weight: Font.Bold }
                            }
                            Rectangle {
                                Layout.fillWidth: true; height: 5; radius: 2.5; color: Theme.bgInput
                                Rectangle { width: parent.width * (modelData.progress || 0); height: 5; radius: 2.5; color: modelData.status === "Failed" ? Theme.danger : (modelData.status === "Completed" ? Theme.success : Theme.accent) }
                            }
                            Label {
                                visible: modelData.status === "Failed" && (modelData.errorText || "") !== ""
                                Layout.fillWidth: true
                                text: modelData.errorText || ""
                                color: Theme.danger; font.pixelSize: 8; font.family: Theme.fontMono; elide: Text.ElideRight
                            }
                            RowLayout {
                                Layout.fillWidth: true; spacing: 6
                                Label {
                                    text: (modelData.status === "Completed" && modelData.outputSizeMB > 0)
                                          ? (modelData.width + "×" + modelData.height + " · " + modelData.videoEncoder + " · " + modelData.outputSizeMB.toFixed(2) + " MB")
                                          : (Math.round((modelData.progress || 0) * 100) + "% · " + modelData.videoEncoder
                                             + (modelData.fps > 0 ? (" · " + modelData.fps.toFixed(0) + " fps") : "")
                                             + ((modelData.speedText || "") !== "" ? (" · " + modelData.speedText) : "")
                                             + (modelData.etaText !== "" ? (" · " + modelData.etaText) : ""))
                                    color: Theme.textMuted; font.pixelSize: 9; font.family: Theme.fontMono; Layout.fillWidth: true; elide: Text.ElideRight
                                }
                                Button {
                                    visible: modelData.status === "Completed"
                                    implicitHeight: 20; leftPadding: 6; rightPadding: 6
                                    onClicked: exportEngine.revealOutputFile(modelData.outputPath)
                                    background: Rectangle { radius: 3; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                                    contentItem: Label { text: "Folder"; color: Theme.accentHover; font.pixelSize: 8 }
                                }
                                Button {
                                    visible: modelData.status === "Rendering" || modelData.status === "Queued"
                                    implicitHeight: 20; leftPadding: 6; rightPadding: 6
                                    onClicked: exportEngine.cancelJob(modelData.id)
                                    background: Rectangle { radius: 3; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                                    contentItem: Label { text: "Cancel"; color: Theme.warning; font.pixelSize: 8 }
                                }
                                Button {
                                    visible: modelData.status === "Failed" || modelData.status === "Cancelled"
                                    implicitHeight: 20; leftPadding: 6; rightPadding: 6
                                    onClicked: exportEngine.retryJob(modelData.id)
                                    background: Rectangle { radius: 3; color: Theme.bgRaised; border.color: Theme.border; border.width: 1 }
                                    contentItem: Label { text: "Retry"; color: Theme.accentHover; font.pixelSize: 8 }
                                }
                                Button {
                                    visible: modelData.status !== "Rendering"
                                    implicitHeight: 20; leftPadding: 5; rightPadding: 5
                                    onClicked: exportEngine.removeJob(modelData.id)
                                    background: Rectangle { radius: 3; color: "transparent"; border.color: Theme.border; border.width: 1 }
                                    contentItem: Label { text: "×"; color: Theme.textMuted; font.pixelSize: 9 }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
