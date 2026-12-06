import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import ".."

ColumnLayout {
    id: root

    property string label
    property alias text: field.text
    property string lastValid: "#000000"
    signal colorEdited(string value)

    spacing: 6

    function isColor(s) {
        return /^#[0-9a-fA-F]{6}$/.test(s)
    }

    function setColor(s) {
        field.text = s
        lastValid = s
    }

    Text {
        text: root.label
        color: Theme.muted
        font.pixelSize: 10
        font.weight: Font.Medium
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        TextField {
            id: field
            Layout.fillWidth: true
            implicitHeight: Theme.controlHeight
            color: Theme.text
            selectByMouse: true
            leftPadding: 10
            rightPadding: 10
            font.pixelSize: 12
            background: Rectangle {
                color: Theme.input
                radius: Theme.radiusSmall
                border.width: 1
                border.color: field.activeFocus ? Theme.accent : Theme.line
                Behavior on border.color { ColorAnimation { duration: 100 } }
            }
            onTextEdited: if (root.isColor(text)) root.lastValid = text
            onEditingFinished: {
                if (root.isColor(text)) root.colorEdited(text)
                else field.text = root.lastValid
            }
        }

        Rectangle {
            id: swatch
            Layout.preferredWidth: Theme.controlHeight
            Layout.preferredHeight: Theme.controlHeight
            radius: Theme.radiusSmall
            color: root.isColor(field.text) ? field.text : Theme.input
            border.width: 1
            border.color: swatchArea.containsPress ? Theme.accent
                        : swatchArea.containsMouse ? Theme.text
                        : Theme.line
            Behavior on border.color { ColorAnimation { duration: 100 } }
            Behavior on scale { NumberAnimation { duration: 100 } }
            scale: swatchArea.containsPress ? 0.96 : 1

            MouseArea {
                id: swatchArea
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                hoverEnabled: true
                onClicked: {
                    colorDialog.selectedColor = root.isColor(field.text)
                        ? field.text : root.lastValid
                    colorDialog.open()
                }
            }
        }
    }

    ColorDialog {
        id: colorDialog
        title: root.label
        onAccepted: {
            const c = selectedColor.toString()
            root.setColor(c)
            root.colorEdited(c)
        }
    }
}
