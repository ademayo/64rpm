import QtQuick
import QtQuick.Controls
import ".."

Button {
    id: root
    property bool small: false

    implicitHeight: Theme.controlHeight
    implicitWidth: Math.max(small ? 28 : 64, label.implicitWidth + (small ? 16 : 28))
    leftPadding: small ? 8 : 14
    rightPadding: small ? 8 : 14
    opacity: enabled ? 1 : 0.5

    contentItem: Text {
        id: label
        text: root.text
        color: root.enabled ? Theme.text : Theme.dim
        font.pixelSize: root.small ? 11 : 12
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Theme.radiusSmall
        color: !root.enabled ? "transparent"
             : root.down ? (Theme.dark ? Qt.darker(Theme.panel2, 1.18)
                                       : Qt.darker(Theme.panel2, 1.08))
             : root.hovered ? (Theme.dark ? Qt.lighter(Theme.panel2, 1.10)
                                          : Qt.darker(Theme.panel2, 1.03))
             : Theme.panel2
        border.width: 1
        border.color: root.activeFocus ? Theme.accent
                    : root.hovered ? Theme.line : Theme.lineSoft
        Behavior on color { ColorAnimation { duration: 100 } }
        Behavior on border.color { ColorAnimation { duration: 100 } }
    }

    HoverHandler { cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
}
