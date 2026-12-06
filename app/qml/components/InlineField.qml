import QtQuick
import QtQuick.Controls
import ".."

TextField {
    id: root

    implicitHeight: Theme.controlHeight
    color: readOnly ? Theme.muted : Theme.text
    placeholderTextColor: Theme.dim
    selectByMouse: true
    leftPadding: 10
    rightPadding: 10
    font.pixelSize: 12
    background: Rectangle {
        color: readOnly ? Theme.panel2 : Theme.input
        radius: Theme.radiusSmall
        border.width: 1
        border.color: root.activeFocus ? Theme.accent : Theme.line
        Behavior on border.color { ColorAnimation { duration: 100 } }
    }
}
