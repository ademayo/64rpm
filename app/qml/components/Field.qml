import QtQuick
import QtQuick.Layouts
import ".."

ColumnLayout {
    id: root
    property string label
    property alias text: input.text
    property alias placeholderText: input.placeholderText
    property alias readOnly: input.readOnly
    property alias validator: input.validator
    property alias inputMethodHints: input.inputMethodHints
    signal editingFinished()
    signal textEdited(string value)

    spacing: 6

    Text {
        text: root.label
        color: Theme.muted
        font.pixelSize: 10
        font.weight: Font.Medium
    }

    InlineField {
        id: input
        Layout.fillWidth: true
        onEditingFinished: root.editingFinished()
        onTextEdited: root.textEdited(text)
    }
}
