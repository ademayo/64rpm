import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "components"
import "."

Item {
    id: page

    property bool reloading: false

    function reload() {
        reloading = true
        titleField.text = backend.title
        artistField.text = backend.artist
        yearField.text = String(backend.year)
        genreField.text = backend.genre
        romField.text = backend.romName
        descArea.text = backend.description
        themeBgField.text = backend.themeBg
        themeFgField.text = backend.themeFg
        themeAccentField.text = backend.themeAccent
        reloading = false
    }

    Component.onCompleted: reload()

    Connections {
        target: backend
        function onProjectChanged() { page.reload() }
        function onRomNameChanged() {
            if (!romField.activeFocus)
                romField.text = backend.romName
        }
    }

    FileDialog {
        id: coverDialog
        title: "Choose Cover Artwork"
        nameFilters: ["Images (*.png *.jpg *.jpeg)"]
        onAccepted: backend.importCover(selectedFile)
    }

    Flickable {
        id: flick
        anchors.fill: parent
        clip: true
        contentHeight: content.implicitHeight + Theme.pageMargin
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: Theme.pageMargin
            spacing: Theme.space3

            RowLayout {
                Layout.fillWidth: true
                LayoutMirroring.enabled: true
                LayoutMirroring.childrenInherit: false
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 380
                    Layout.maximumWidth: 760
                    Layout.alignment: Qt.AlignTop
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: identity.implicitHeight + 32
                        radius: Theme.radius
                        color: Theme.panel
                        border.width: 1
                        border.color: Theme.lineSoft

                        ColumnLayout {
                            id: identity
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Text {
                                text: "Release Details"
                                color: Theme.muted
                                font.pixelSize: 10
                                font.letterSpacing: 0.3
                                font.weight: Font.Medium
                            }

                            Text {
                                text: "Release Type"
                                color: Theme.muted
                                font.pixelSize: 10
                                font.letterSpacing: 0.3
                                font.weight: Font.Medium
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Repeater {
                                    model: [
                                        { label: "Single", value: "single" },
                                        { label: "EP", value: "ep" },
                                        { label: "Album", value: "album" },
                                        { label: "Compilation", value: "compilation" }
                                    ]
                                    delegate: SegmentButton {
                                        text: modelData.label
                                        selected: backend.kind === modelData.value
                                        onClicked: backend.kind = modelData.value
                                    }
                                }
                                Item { Layout.fillWidth: true }
                            }

                            Field {
                                id: titleField
                                Layout.fillWidth: true
                                label: "Title"
                                placeholderText: "e.g. Blue Hour"
                                onTextEdited: backend.title = value
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12
                                Field {
                                    id: artistField
                                    Layout.fillWidth: true
                                    label: "Artist"
                                    placeholderText: "e.g. The Midnight"
                                    onTextEdited: backend.artist = value
                                }
                                Field {
                                    id: yearField
                                    Layout.preferredWidth: 104
                                    label: "Year"
                                    placeholderText: "e.g. 2026"
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    validator: IntValidator { bottom: 1900; top: 2100 }
                                    onTextEdited: {
                                        const y = parseInt(value)
                                        if (!isNaN(y)) backend.year = y
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12
                                GenreField {
                                    id: genreField
                                    Layout.fillWidth: true
                                    label: "Genre"
                                    placeholderText: "e.g. synthwave"
                                    onTextEdited: backend.genre = value
                                }
                                Field {
                                    id: romField
                                    Layout.preferredWidth: 200
                                    label: "ROM Filename"
                                    placeholderText: "e.g. BlueHour"
                                    onTextEdited: backend.romName = value
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: descCol.implicitHeight + 32
                        radius: Theme.radius
                        color: Theme.panel
                        border.width: 1
                        border.color: Theme.lineSoft

                        ColumnLayout {
                            id: descCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            TextAreaField {
                                id: descArea
                                Layout.fillWidth: true
                                label: "Description"
                                text: backend.description
                                placeholderText: "A short blurb shown on the release screen."
                                onTextEdited: (value) => {
                                    if (!page.reloading) backend.description = value
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: themeCol.implicitHeight + 32
                        radius: Theme.radius
                        color: Theme.panel
                        border.width: 1
                        border.color: Theme.lineSoft

                        ColumnLayout {
                            id: themeCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Text {
                                text: "Theme"
                                color: Theme.muted
                                font.pixelSize: 10
                                font.letterSpacing: 0.3
                                font.weight: Font.Medium
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12

                                ColorField {
                                    id: themeBgField
                                    Layout.fillWidth: true
                                    label: "Background"
                                    onColorEdited: (value) => backend.themeBg = value
                                }
                                ColorField {
                                    id: themeFgField
                                    Layout.fillWidth: true
                                    label: "Text"
                                    onColorEdited: (value) => backend.themeFg = value
                                }
                                ColorField {
                                    id: themeAccentField
                                    Layout.fillWidth: true
                                    label: "Accent"
                                    onColorEdited: (value) => backend.themeAccent = value
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.preferredWidth: 300
                    Layout.maximumWidth: 300
                    Layout.alignment: Qt.AlignTop
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: coverCol.implicitHeight + 32
                        radius: Theme.radius
                        color: Theme.panel
                        border.width: 1
                        border.color: Theme.lineSoft

                        ColumnLayout {
                            id: coverCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: "Cover"
                                    color: Theme.muted
                                    font.pixelSize: 10
                                    font.letterSpacing: 0.3
                                    font.weight: Font.Medium
                                }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: backend.coverUrl.toString().length ? "1:1" : ""
                                    color: Theme.dim
                                    font.pixelSize: 9
                                }
                            }

                            Rectangle {
                                id: coverFrame
                                Layout.fillWidth: true
                                Layout.preferredHeight: width
                                radius: Theme.radiusSmall
                                color: Theme.input
                                clip: true
                                border.width: 1
                                border.color: coverArea.containsPress ? Theme.accent
                                            : coverArea.containsMouse ? Theme.text
                                            : Theme.line
                                Behavior on border.color { ColorAnimation { duration: 100 } }

                                Image {
                                    anchors.fill: parent
                                    source: backend.coverUrl
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    visible: status === Image.Ready
                                }

                                Column {
                                    anchors.centerIn: parent
                                    spacing: 6
                                    visible: !backend.coverUrl.toString().length
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: "No cover"
                                        color: Theme.dim
                                        font.pixelSize: 11
                                        font.letterSpacing: 0.3
                                        font.weight: Font.Medium
                                    }
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: "Choose a square image."
                                        color: Theme.dim
                                        font.pixelSize: 10
                                    }
                                }
                                                            MouseArea {
                                    id: coverArea
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    hoverEnabled: true
                                    onClicked: coverDialog.open()
                                }
}

                            SecondaryButton {
                                Layout.fillWidth: true
                                text: "Choose Cover"
                                onClicked: coverDialog.open()
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: creditsCol.implicitHeight + 32
                        radius: Theme.radius
                        color: Theme.panel
                        border.width: 1
                        border.color: Theme.lineSoft

                        ColumnLayout {
                            id: creditsCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: "Credits"
                                    color: Theme.muted
                                    font.pixelSize: 10
                                    font.letterSpacing: 0.3
                                    font.weight: Font.Medium
                                }
                                Item { Layout.fillWidth: true }
                                SecondaryButton {
                                    text: "+ Add Credit"
                                    onClicked: backend.addCredit()
                                }
                            }

                            Repeater {
                                model: backend.credits
                                delegate: RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    InlineField {
                                        id: roleField
                                        Layout.fillWidth: true
                                        text: modelData.role
                                        placeholderText: "e.g. Producer"
                                        onTextEdited: backend.setCredit(index, text, nameField.text)
                                    }

                                    InlineField {
                                        id: nameField
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        placeholderText: "e.g. Alex Doe"
                                        onTextEdited: backend.setCredit(index, roleField.text, text)
                                    }

                                    SecondaryButton {
                                        small: true
                                        text: "×"
                                        Layout.alignment: Qt.AlignVCenter
                                        onClicked: backend.removeCredit(index)
                                    }
                                }
                            }

                            Text {
                                visible: backend.credits.length === 0
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: "No credits yet."
                                color: Theme.dim
                                font.pixelSize: 12
                            }
                        }
                    }
                }
            }
        }
    }
}
