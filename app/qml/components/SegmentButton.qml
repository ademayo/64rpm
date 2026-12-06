import QtQuick
import QtQuick.Controls
import ".."

Button {
    id: root
    property bool selected: false

    implicitHeight: Theme.controlHeight
    implicitWidth: Math.max(64, label.implicitWidth + 24)
    leftPadding: 12
    rightPadding: 12

    contentItem: Text {
        id: label
        text: root.text
        color: root.selected ? Theme.accentText : Theme.text
        font.pixelSize: 12
        font.weight: root.selected ? Font.DemiBold : Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        radius: Theme.radiusSmall
        color: root.selected ? Theme.accent
             : root.down ? (Theme.dark ? Qt.darker(Theme.panel2, 1.18)
                                       : Qt.darker(Theme.panel2, 1.08))
             : root.hovered ? (Theme.dark ? Qt.lighter(Theme.panel2, 1.08)
                                          : Qt.darker(Theme.panel2, 1.03))
             : Theme.input
        border.width: 1
        border.color: root.selected ? Theme.accent
                    : root.down ? Theme.accent
                    : root.hovered ? Theme.line : Theme.lineSoft
        Behavior on color { ColorAnimation { duration: 100 } }
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
