import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: rail
    width: Theme.railWidth
    color: Theme.bgPanel

    property string activeCategory: "media"
    signal categorySelected(string cat)

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.border
    }

    readonly property var items: [
        { id: "media", label: "Media", icon: "media" },
        { id: "audio", label: "Audio", icon: "audio" },
        { id: "text", label: "Text", icon: "text" },
        { id: "effects", label: "Effects", icon: "effects" },
        { id: "transitions", label: "Transit.", icon: "transitions" },
        { id: "stickers", label: "Stickers", icon: "stickers" },
        { id: "captions", label: "Captions", icon: "captions" }
    ]

    Column {
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 5

        Repeater {
            model: rail.items
            Button {
                required property var modelData
                readonly property bool isActive: rail.activeCategory === modelData.id
                width: 62
                height: 54
                onClicked: rail.categorySelected(modelData.id)
                ToolTip.visible: hovered; ToolTip.text: modelData.id.charAt(0).toUpperCase() + modelData.id.slice(1)
                background: Rectangle {
                    radius: Theme.radiusMd
                    color: parent.isActive ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent")
                    border.color: parent.isActive ? Theme.selectionBorder : "transparent"
                    border.width: parent.isActive ? 1.5 : 0
                }
                contentItem: Column {
                    anchors.centerIn: parent
                    spacing: 4
                    OrIcon {
                        name: modelData.icon
                        width: 19; height: 19
                        anchors.horizontalCenter: parent.horizontalCenter
                        color: parent.parent.isActive ? Theme.selectionBorder : Theme.textSecondary
                    }
                    Label {
                        text: modelData.label
                        font.pixelSize: 12
                        font.weight: parent.parent.isActive ? Font.DemiBold : Font.Normal
                        color: parent.parent.isActive ? Theme.selectionBorder : Theme.textSecondary
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }
            }
        }
    }
}
