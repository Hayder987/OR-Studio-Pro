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
        { id: "transitions", label: "Transitions", icon: "transitions" },
        { id: "stickers", label: "Stickers", icon: "stickers" },
        { id: "captions", label: "Captions", icon: "captions" }
    ]

    Column {
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 4

        Repeater {
            model: rail.items
            Button {
                required property var modelData
                readonly property bool isActive: rail.activeCategory === modelData.id
                width: 48
                height: 48
                onClicked: rail.categorySelected(modelData.id)
                background: Rectangle {
                    radius: Theme.radiusMd
                    color: parent.isActive ? Theme.accentSubtle : (parent.hovered ? Theme.bgHover : "transparent")
                    border.color: parent.isActive ? Theme.accent : "transparent"
                    border.width: parent.isActive ? 1 : 0
                }
                contentItem: Column {
                    anchors.centerIn: parent
                    spacing: 3
                    OrIcon {
                        name: modelData.icon
                        width: 17; height: 17
                        anchors.horizontalCenter: parent.horizontalCenter
                        color: parent.parent.isActive ? Theme.accentHover : Theme.textSecondary
                    }
                    Label {
                        text: modelData.label
                        font.pixelSize: 9
                        font.weight: parent.parent.isActive ? Font.DemiBold : Font.Normal
                        color: parent.parent.isActive ? Theme.accentHover : Theme.textSecondary
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }
            }
        }
    }
}
