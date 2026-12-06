import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "components"
import "."

Item {
    id: page

    property bool loading: false
    property bool dragging: false
    readonly property int currentTrackIndex: backend.currentTrack
    property int dragSource: -1
    property int dragTarget: -1

    function loadTrack() {
        loading = true
        titleField.text = backend.trackTitle
        audioField.text = backend.trackAudio
        artField.text = backend.trackArtwork
        durationLabel.text = backend.trackDuration
        color1Field.text = backend.trackColor1
        color2Field.text = backend.trackColor2
        pluginField.text = backend.trackPlugin
        lyricsArea.text = backend.trackLyrics
        loading = false
    }

    Component.onCompleted: loadTrack()

    Connections {
        target: backend
        function onCurrentTrackChanged() { page.loadTrack() }
        function onCurrentTrackDataChanged() { page.loadTrack() }
        function onProjectChanged() { page.loadTrack() }
    }

    FileDialog {
        id: addTracksDialog
        title: "Add Audio Tracks"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Audio (*.wav *.flac *.mp3 *.ogg)"]
        onAccepted: backend.importTracks(selectedFiles)
    }

    FileDialog {
        id: audioDialog
        title: "Choose Track Audio"
        nameFilters: ["Audio (*.wav *.flac *.mp3 *.ogg)"]
        onAccepted: backend.importAudio(selectedFile)
    }

    FileDialog {
        id: artDialog
        title: "Choose Track Artwork"
        nameFilters: ["Images (*.png *.jpg *.jpeg)"]
        onAccepted: backend.importArtwork(selectedFile)
    }

    FolderDialog {
        id: addFolderDialog
        title: "Add a Folder of Audio Tracks"
        onAccepted: backend.importTracksFolder(selectedFolder)
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12

        Rectangle {
            Layout.preferredWidth: 280
            Layout.fillHeight: true
            radius: Theme.radius
            color: Theme.panel
            border.width: 1
            border.color: Theme.lineSoft

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "Tracks"
                        color: Theme.dim
                        font.pixelSize: 10
                        font.weight: Font.Medium
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: backend.trackCount
                        color: Theme.muted
                        font.pixelSize: 11
                    }
                }

                ListView {
                    id: trackList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 3
                    model: backend.tracksModel
                    currentIndex: backend.currentTrack
                    boundsBehavior: Flickable.StopAtBounds
                    interactive: !page.dragging
                    ScrollBar.vertical: ScrollBar {}

                    delegate: Rectangle {
                        id: trackRow
                        property int rowIndex: index
                        width: trackList.width
                        height: 44
                        radius: Theme.radiusSmall
                        color: index === page.currentTrackIndex ? Theme.panel2 : "transparent"
                        Behavior on color { ColorAnimation { duration: 110 } }

                        Rectangle {
                            id: rowBg
                            anchors.fill: parent
                            radius: Theme.radiusSmall
                            color: rowMouse.containsMouse ? (Theme.dark ? Qt.lighter(Theme.panel2, 1.05)
                                                                         : Qt.darker(Theme.panel2, 1.02))
                                                          : (index === page.currentTrackIndex ? Theme.panel2 : "transparent")
                            visible: rowMouse.containsMouse || index === page.currentTrackIndex
                            z: -1
                        }

                        Rectangle {
                            height: 2
                            color: Theme.accent
                            visible: page.dragging && page.dragTarget === index
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                        }

                        Rectangle {
                            width: 2
                            height: 24
                            radius: 1
                            color: Theme.accent
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            visible: index === page.currentTrackIndex
                        }

                        MouseArea {
                            id: rowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                const b = backend
                                b.currentTrack = index
                            }
                            z: -2
                        }

                        Item {
                            id: dragHandle
                            width: 16
                            anchors.left: parent.left
                            anchors.leftMargin: 6
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom

                            Column {
                                anchors.centerIn: parent
                                spacing: 3
                                Repeater {
                                    model: 3
                                    delegate: Rectangle {
                                        width: 7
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
                                    backend.currentTrack = index
                                    page.dragSource = index
                                    page.dragTarget = index
                                    page.dragging = true
                                }
                                onPositionChanged: {
                                    if (!pressed) return
                                    const p = dragArea.mapToItem(trackList, dragArea.mouseX, dragArea.mouseY)
                                    const idx = trackList.indexAt(trackList.width / 2,
                                                                  p.y + trackList.contentY)
                                    if (idx >= 0 && idx < backend.trackCount)
                                        page.dragTarget = idx
                                }
                                onReleased: {
                                    const source = page.dragSource
                                    const target = page.dragTarget
                                    page.dragging = false
                                    page.dragSource = -1
                                    page.dragTarget = -1
                                    if (source >= 0 && target >= 0 && target !== source) {
                                        const b = backend
                                        b.moveTrack(source, target)
                                        b.currentTrack = target
                                    }
                                }
                                onCanceled: {
                                    page.dragging = false
                                    page.dragSource = -1
                                    page.dragTarget = -1
                                }
                            }
                        }

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 28
                            anchors.verticalCenter: parent.verticalCenter
                            text: String(index + 1).padStart(2, "0")
                            color: index === page.currentTrackIndex ? Theme.accent : Theme.dim
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                        }

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 50
                            anchors.right: durationText.left
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            text: model.title.length ? model.title: "Untitled track"
                            color: index === page.currentTrackIndex ? Theme.text : Theme.muted
                            font.pixelSize: 12
                            font.weight: index === page.currentTrackIndex ? Font.DemiBold : Font.Normal
                            elide: Text.ElideRight
                        }

                        Text {
                            id: durationText
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            text: model.duration
                            color: Theme.dim
                            font.pixelSize: 10
                        }

                        MouseArea {
                            anchors.fill: parent
                            anchors.leftMargin: 24
                            cursorShape: Qt.PointingHandCursor
                            onClicked: backend.currentTrack = index
                        }

                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.lineSoft
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    SecondaryButton {
                        text: "Add Files"
                        Layout.fillWidth: true
                        onClicked: addTracksDialog.open()
                    }
                    SecondaryButton {
                        text: "Add Folder"
                        onClicked: addFolderDialog.open()
                    }
                    SecondaryButton {
                        text: "Remove"
                        enabled: backend.currentTrack >= 0
                        onClicked: backend.removeTrack(backend.currentTrack)
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: "Drag a track by its handle to reorder."
                    color: Theme.dim
                    font.pixelSize: 10
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radius
            color: Theme.panel
            border.width: 1
            border.color: Theme.lineSoft

            Text {
                anchors.centerIn: parent
                visible: backend.currentTrack < 0
                text: backend.trackCount === 0 ? "No Tracks." : "Select a Track."
                color: Theme.dim
                font.pixelSize: 13
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: Theme.space3
                visible: backend.currentTrack >= 0

                RowLayout {
                    Layout.fillWidth: true

                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "Track " + String(backend.currentTrack + 1).padStart(2, "0")
                            color: Theme.dim
                            font.pixelSize: 10
                            font.weight: Font.Medium
                        }
                        Text {
                            text: backend.trackTitle.length ? backend.trackTitle : "Untitled track"
                            color: Theme.text
                            font.pixelSize: 17
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        id: durationLabel
                        color: Theme.muted
                        font.pixelSize: 12
                    }
                }

                Field {
                    id: titleField
                    Layout.fillWidth: true
                    label: "Title"
                    placeholderText: "e.g. First Light"
                    onTextEdited: backend.trackTitle = value
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Field {
                        id: audioField
                        Layout.fillWidth: true
                        label: "Audio"
                        readOnly: true
                    }
                    SecondaryButton {
                        text: "Choose"
                        Layout.alignment: Qt.AlignBottom
                        onClicked: audioDialog.open()
                    }
                    SecondaryButton {
                        text: "Preview"
                        Layout.alignment: Qt.AlignBottom
                        enabled: audioField.text.length > 0
                        onClicked: backend.previewCurrent()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Field {
                        id: artField
                        Layout.fillWidth: true
                        label: "Artwork"
                        readOnly: true
                    }

                    Rectangle {
                        Layout.alignment: Qt.AlignBottom
                        Layout.preferredWidth: Theme.controlHeight
                        Layout.preferredHeight: Theme.controlHeight
                        radius: Theme.radiusSmall
                        color: Theme.input
                        border.width: 1
                        border.color: Theme.line
                        clip: true

                        Image {
                            anchors.fill: parent
                            source: backend.trackArtUrl
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            visible: status === Image.Ready
                        }
                    }

                    SecondaryButton {
                        text: "Choose"
                        Layout.alignment: Qt.AlignBottom
                        onClicked: artDialog.open()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        spacing: 6

                        Text {
                            text: "Visualizer"
                            color: Theme.muted
                            font.pixelSize: 10
                            font.letterSpacing: 0.3
                            font.weight: Font.Medium
                        }

                        RowLayout {
                            spacing: 6
                            Repeater {
                                model: [
                                    { label: "Bars", value: "bars" },
                                    { label: "Wave", value: "wave" },
                                    { label: "Rings", value: "rings" },
                                    { label: "Plugin", value: "plugin" }
                                ]
                                delegate: SegmentButton {
                                    text: modelData.label
                                    selected: backend.trackPreset === modelData.value
                                    onClicked: backend.trackPreset = modelData.value
                                }
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    ColorField {
                        id: color1Field
                        Layout.preferredWidth: 132
                        label: "Color 1"
                        onColorEdited: (value) => backend.trackColor1 = value
                    }

                    ColorField {
                        id: color2Field
                        Layout.preferredWidth: 132
                        label: "Color 2"
                        onColorEdited: (value) => backend.trackColor2 = value
                    }
                }

                Field {
                    id: pluginField
                    Layout.fillWidth: true
                    visible: backend.trackPreset === "plugin"
                    label: "Plugin ID"
                    placeholderText: "e.g. orbit"
                    onTextEdited: backend.trackPlugin = value
                }

                Text {
                    text: "Lyrics"
                    color: Theme.muted
                    font.pixelSize: 10
                    font.letterSpacing: 0.3
                    font.weight: Font.Medium
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 140
                    radius: Theme.radiusSmall
                    color: Theme.input
                    border.width: 1
                    border.color: lyricsArea.activeFocus ? Theme.accent : Theme.line
                    Behavior on border.color { ColorAnimation { duration: 120 } }
                    clip: true

                    ScrollView {
                        id: lyricsScroll
                        anchors.fill: parent
                        anchors.margins: 10
                        clip: true

                        TextArea {
                            id: lyricsArea
                            width: lyricsScroll.width - 24
                            color: Theme.text
                            placeholderText: "Plain lyrics or LRC timestamps."
                            placeholderTextColor: Theme.dim
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            background: null
                            font.pixelSize: 12
                            onTextChanged: {
                                if (!page.loading)
                                    backend.trackLyrics = text
                            }
                        }
                    }
                }
            }
        }
    }

    DropArea {
        anchors.fill: parent
        onDropped: (drop) => {
            if (drop.hasUrls)
                backend.importPaths(drop.urls)
        }
    }
}
