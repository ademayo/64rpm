import QtQuick
import QtQuick.Controls
import ".."

Button {
    id: root

    implicitHeight: Theme.controlHeight
    implicitWidth: Math.max(84, label.implicitWidth + 32)
    leftPadding: 16
    rightPadding: 16
    opacity: enabled ? 1 : 0.5

    contentItem: Text {
        id: label
        text: root.text
        color: Theme.accentText
        font.pixelSize: 12
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        radius: Theme.radiusSmall
        color: !root.enabled ? Theme.panel2
             : root.down ? Qt.darker(Theme.accent, 1.12)
             : root.hovered ? Qt.darker(Theme.accent, 1.06)
             : Theme.accent
        border.width: 1
        border.color: root.activeFocus ? Theme.text: "Transparent"
        Behavior on color { ColorAnimation { duration: 100 } }
    }

    HoverHandler { cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
}
