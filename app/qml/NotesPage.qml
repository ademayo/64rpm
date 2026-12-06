import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "components"
import "."

Item {
    id: page
    property bool dragging: false
    property int dragSource: -1
    property int dragTarget: -1

    FileDialog {
        id: noteImageDialog
        property int noteIndex: -1
        title: "Choose Liner Note Artwork"
        nameFilters: ["Images (*.png *.jpg *.jpeg)"]
        onAccepted: backend.importNoteImage(noteIndex, selectedFile)
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: backend.notes.length + (backend.notes.length === 1 ? " Page" : " Pages")
                    color: Theme.muted
                    font.pixelSize: 11
                }
                Item { Layout.fillWidth: true }
                SecondaryButton {
                    text: "+ Add Page"
                    onClicked: backend.addNote()
                }
            }

            Text {
                Layout.fillWidth: true
                text: "Drag a page by its handle to reorder."
                color: Theme.dim
                font.pixelSize: 10
            }

            ListView {
                id: noteList
                Layout.fillWidth: true
                Layout.fillHeight: backend.notes.length > 0
                clip: true
                spacing: 12
                model: backend.notes
                boundsBehavior: Flickable.StopAtBounds
                interactive: !page.dragging
                ScrollBar.vertical: ScrollBar {}

                delegate: Rectangle {
                    id: noteCard
                    property int noteIndex: index
                    width: noteList.width
                    implicitHeight: noteCol.implicitHeight + 32
                    radius: Theme.radius
                    color: Theme.panel
                    border.width: 1
                    border.color: (page.dragging && page.dragTarget === index)
                        ? Theme.accent : Theme.lineSoft

                    ColumnLayout {
                        id: noteCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            Item {
                                Layout.preferredWidth: 18
                                Layout.preferredHeight: 28
                                Column {
                                    anchors.centerIn: parent
                                    spacing: 3
                                    Repeater {
                                        model: 3
                                        delegate: Rectangle {
                                            width: 8
                                            height: 1
                                            color: Theme.dim
                                        }
                                    }
                                }
                                MouseArea {
                                    id: dragArea
                                    anchors.fill: parent
                                    cursorShape: Qt.SizeVerCursor
                                    preventStealing: true
                                    onPressed: {
                                        page.dragSource = noteIndex
                                        page.dragTarget = noteIndex
                                        page.dragging = true
                                    }
                                    onPositionChanged: {
                                        if (!pressed) return
                                        const p = dragArea.mapToItem(noteList, dragArea.mouseX, dragArea.mouseY)
                                        const idx = noteList.indexAt(noteList.width / 2,
                                                                     p.y + noteList.contentY)
                                        if (idx >= 0 && idx < backend.notes.length)
                                            page.dragTarget = idx
                                    }
                                    onReleased: {
                                        const source = page.dragSource
                                        const target = page.dragTarget
                                        page.dragging = false
                                        page.dragSource = -1
                                        page.dragTarget = -1
                                        if (source >= 0 && target >= 0 && target !== source)
                                            backend.moveNote(source, target)
                                    }
                                    onCanceled: {
                                        page.dragging = false
                                        page.dragSource = -1
                                        page.dragTarget = -1
                                    }
                                }
                            }
                            Text {
                                text: "Page " + String(index + 1)
                                color: Theme.accent
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            Item { Layout.fillWidth: true }
                            SecondaryButton {
                                text: "Remove"
                                onClicked: backend.removeNote(index)
                            }
                        }

                        Field {
                            Layout.fillWidth: true
                            label: "Page Title"
                            text: modelData.title
                            placeholderText: "e.g. Side A"
                            onTextEdited: backend.setNoteField(index, "title", value)
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.space3

                            ColumnLayout {
                                Layout.preferredWidth: 196
                                spacing: 6

                                Text {
                                    text: "Artwork"
                                    color: Theme.muted
                                    font.pixelSize: 10
                                    font.weight: Font.Medium
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 112
                                    radius: Theme.radiusSmall
                                    color: Theme.input
                                    border.width: 1
                                    border.color: Theme.line
                                    clip: true

                                    Image {
                                        anchors.fill: parent
                                        source: modelData.imageurl
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                        visible: status === Image.Ready
                                    }

                                    Text {
                                        anchors.centerIn: parent
                                        visible: !modelData.imageurl.toString().length
                                        text: "No image"
                                        color: Theme.dim
                                        font.pixelSize: 10
                                        font.letterSpacing: 0.3
                                        font.weight: Font.Medium
                                    }
                                }

                                SecondaryButton {
                                    Layout.fillWidth: true
                                    text: "Choose Image"
                                    onClicked: {
                                        noteImageDialog.noteIndex = index
                                        noteImageDialog.open()
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                TextAreaField {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    label: "Body Text"
                                    text: modelData.text
                                    placeholderText: "Text for this page. Each page fills one screen."
                                    onTextEdited: (value) => backend.setNoteField(index, "text", value)
                                }
                            }
                        }
                    }
                }
            }

            Text {
                visible: backend.notes.length === 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: "No liner notes yet."
                color: Theme.dim
                font.pixelSize: 12
            }
        }
}
