import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ".."

ColumnLayout {
    id: root
    property string label
    property alias text: input.text
    property alias placeholderText: input.placeholderText
    property alias readOnly: input.readOnly
    signal editingFinished()
    signal textEdited(string value)

    spacing: 6

    Text {
        text: root.label
        color: Theme.muted
        font.pixelSize: 10
        font.weight: Font.Medium
    }

    TextArea {
        id: input
        Layout.fillWidth: true
        Layout.fillHeight: true
        implicitHeight: 96
        color: readOnly ? Theme.muted : Theme.text
        placeholderTextColor: Theme.dim
        selectByMouse: true
        wrapMode: TextEdit.Wrap
        font.pixelSize: 12
        topPadding: 10
        bottomPadding: 10
        leftPadding: 10
        rightPadding: 10
        background: Rectangle {
            color: readOnly ? Theme.panel2 : Theme.input
            radius: Theme.radiusSmall
            border.width: 1
            border.color: input.activeFocus ? Theme.accent : Theme.line
            Behavior on border.color { ColorAnimation { duration: 100 } }
        }
        onEditingFinished: root.editingFinished()
        onTextChanged: root.textEdited(text)
    }
}
