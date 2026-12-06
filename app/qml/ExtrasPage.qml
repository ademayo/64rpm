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
        id: sourceDialog
        property int extraIndex: -1
        title: "Choose Plugin C Source"
        nameFilters: ["C source (*.c)"]
        onAccepted: backend.importExtraSource(extraIndex, selectedFile)
    }

    FileDialog {
        id: iconDialog
        property int extraIndex: -1
        title: "Choose Plugin Icon"
        nameFilters: ["Images (*.png *.jpg *.jpeg)"]
        onAccepted: backend.importExtraIcon(extraIndex, selectedFile)
    }

    FileDialog {
        id: assetDialog
        property int extraIndex: -1
        title: "Add Plugin Assets"
        fileMode: FileDialog.OpenFiles
        onAccepted: backend.addExtraAssets(extraIndex, selectedFiles)
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: backend.extras.length + (backend.extras.length === 1 ? " Extra" : " Extras")
                    color: Theme.muted
                    font.pixelSize: 11
                }
                Item { Layout.fillWidth: true }
                SecondaryButton {
                    text: "+ Add Extra"
                    onClicked: backend.addExtra()
                }
            }

            Text {
                Layout.fillWidth: true
                text: "Drag a card by its handle to reorder. Press B in a plugin to return to the menu."
                color: Theme.dim
                font.pixelSize: 10
            }

            ListView {
                id: extraList
                Layout.fillWidth: true
                Layout.fillHeight: backend.extras.length > 0
                clip: true
                spacing: 12
                model: backend.extras
                boundsBehavior: Flickable.StopAtBounds
                interactive: !page.dragging
                ScrollBar.vertical: ScrollBar {}

                delegate: Rectangle {
                    id: extraCard
                    property int extraIndex: index
                    width: extraList.width
                    implicitHeight: extraCol.implicitHeight + 32
                    radius: Theme.radius
                    color: Theme.panel
                    border.width: 1
                    border.color: (page.dragging && page.dragTarget === index)
                        ? Theme.accent : Theme.lineSoft

                    ColumnLayout {
                        id: extraCol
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
                                        page.dragSource = extraIndex
                                        page.dragTarget = extraIndex
                                        page.dragging = true
                                    }
                                    onPositionChanged: {
                                        if (!pressed) return
                                        const p = dragArea.mapToItem(extraList, dragArea.mouseX, dragArea.mouseY)
                                        const idx = extraList.indexAt(extraList.width / 2,
                                                                      p.y + extraList.contentY)
                                        if (idx >= 0 && idx < backend.extras.length)
                                            page.dragTarget = idx
                                    }
                                    onReleased: {
                                        const source = page.dragSource
                                        const target = page.dragTarget
                                        page.dragging = false
                                        page.dragSource = -1
                                        page.dragTarget = -1
                                        if (source >= 0 && target >= 0 && target !== source)
                                            backend.moveExtra(source, target)
                                    }
                                    onCanceled: {
                                        page.dragging = false
                                        page.dragSource = -1
                                        page.dragTarget = -1
                                    }
                                }
                            }
                            Text {
                                text: "Extra " + String(index + 1)
                                color: Theme.accent
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            SegmentButton {
                                text: "App"
                                selected: modelData.type === "app"
                                onClicked: backend.setExtraField(index, "type", "app")
                            }
                            SegmentButton {
                                text: "Visual"
                                selected: modelData.type === "visual"
                                onClicked: backend.setExtraField(index, "type", "visual")
                            }
                            Item { Layout.fillWidth: true }
                            SecondaryButton {
                                text: "Remove"
                                onClicked: backend.removeExtra(index)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.space3

                            Field {
                                Layout.fillWidth: true
                                label: "Menu Title"
                                text: modelData.title
                                placeholderText: "e.g. Jukebox"
                                onTextEdited: backend.setExtraField(index, "title", value)
                            }
                            Field {
                                Layout.preferredWidth: 190
                                label: "Plugin ID"
                                text: modelData.id
                                placeholderText: "e.g. orbit"
                                onTextEdited: backend.setExtraField(index, "id", value)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Field {
                                Layout.fillWidth: true
                                label: "C Source"
                                text: modelData.source
                                placeholderText: "extras/dodge.c"
                                readOnly: true
                            }
                            SecondaryButton {
                                text: "Choose"
                                Layout.alignment: Qt.AlignBottom
                                onClicked: {
                                    sourceDialog.extraIndex = index
                                    sourceDialog.open()
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.space3

                            ColumnLayout {
                                spacing: 6
                                Text {
                                    text: "Icon"
                                    color: Theme.muted
                                    font.pixelSize: 10
                                    font.weight: Font.Medium
                                }
                                Rectangle {
                                    Layout.preferredWidth: 64
                                    Layout.preferredHeight: 64
                                    radius: Theme.radiusSmall
                                    color: Theme.input
                                    border.width: 1
                                    border.color: Theme.line
                                    clip: true
                                    Image {
                                        anchors.fill: parent
                                        source: modelData.iconurl
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                        visible: status === Image.Ready
                                    }
                                    Text {
                                        anchors.centerIn: parent
                                        visible: !modelData.iconurl.toString().length
                                        text: "Icon"
                                        color: Theme.dim
                                        font.pixelSize: 10
                                        font.letterSpacing: 0.3
                                        font.weight: Font.Medium
                                    }
                                }
                                SecondaryButton {
                                    text: "Icon"
                                    onClicked: {
                                        iconDialog.extraIndex = index
                                        iconDialog.open()
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "Assets"
                                        color: Theme.muted
                                        font.pixelSize: 10
                                        font.letterSpacing: 0.3
                                        font.weight: Font.Medium
                                    }
                                    Item { Layout.fillWidth: true }
                                    SecondaryButton {
                                        text: "+ Files"
                                        onClicked: {
                                            assetDialog.extraIndex = index
                                            assetDialog.open()
                                        }
                                    }
                                }

                                Repeater {
                                    model: modelData.assets
                                    delegate: RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.split("/").pop()
                                            color: Theme.text
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                        }
                                        SecondaryButton {
                        small: true
                                            text: "×"
                                            onClicked: backend.removeExtraAsset(extraIndex, index)
                                        }
                                    }
                                }

                                Text {
                                    visible: modelData.assets.length === 0
                                    text: "No assets yet. PNG files become sprites; other files are copied as-is."
                                    color: Theme.dim
                                    font.pixelSize: 10
                                }
                            }
                        }

                    }
                }
            }

            Text {
                visible: backend.extras.length === 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: "No extras yet."
                color: Theme.dim
                font.pixelSize: 12
            }
        }
}
