import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ".."

ColumnLayout {
    id: root
    property string label: "Genre"
    property alias text: input.text
    property alias placeholderText: input.placeholderText
    signal textEdited(string value)

    function commit() {
        const tag = input.text.trim()
        if (tag.length === 0) return
        const stored = backend.addGenre(tag)
        if (stored.length > 0) {
            input.text = stored
            root.textEdited(stored)
        }
    }

    spacing: 6

    Text {
        text: root.label
        color: Theme.muted
        font.pixelSize: 10
        font.weight: Font.Medium
    }

    RowLayout {
        spacing: 6

        InlineField {
            id: input
            Layout.fillWidth: true
            placeholderText: root.placeholderText
            onTextEdited: root.textEdited(text)
            onEditingFinished: root.commit()
        }

        SecondaryButton {
            id: pickButton
            small: true
            text: "▾"
            onClicked: genreMenu.popup()
        }
    }

    Menu {
        id: genreMenu
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        MenuItem {
            text: "＋ Add “" + input.text.trim() + "”"
            visible: input.text.trim().length > 0 && backend.genres.indexOf(input.text.trim()) < 0
            onClicked: {
                root.commit()
                genreMenu.close()
            }
        }
        MenuSeparator {
            visible: input.text.trim().length > 0 && backend.genres.indexOf(input.text.trim()) < 0
        }
        Repeater {
            model: backend.genres
            delegate: MenuItem {
                text: modelData
                onClicked: {
                    input.text = modelData
                    root.textEdited(modelData)
                    genreMenu.close()
                }
            }
        }
    }
}
