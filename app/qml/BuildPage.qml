import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "components"
import "."

Item {
    id: page

    property string estimateText: ""
    property var storage: ({})

    function loadSettings() {
        sourceField.text = backend.sourceRoot
        dockerField.text = backend.dockerImage
        aresField.text = backend.aresCommand
    }

    function refreshEstimate() {
        estimateText = backend.estimate()
        storage = backend.storageEstimate()
    }

    function storageColor() {
        if (storage.overLimit) return Theme.danger
        if (storage.warn) return Theme.warn
        return Theme.ok
    }

    function usedFraction() {
        return Math.max(0, Math.min(1, (storage.percent || 0) / 100))
    }

    function storageUsedLabel() {
        if (storage.overLimit) return "OVER LIMIT"
        var used = Number(storage.usedMb || 0).toFixed(1)
        var limit = Number(storage.limitMb || 64).toFixed(0)
        var pct = Number(storage.percent || 0).toFixed(0)
        return used + " / " + limit + " MB  ·  " + pct + "%"
    }

    function storageFreeLabel() {
        var used = Number(storage.usedMb || 0)
        var limit = Number(storage.limitMb || 64)
        if (storage.overLimit) return (used - limit).toFixed(1) + " MB over the limit"
        return Number(storage.freeMb || 0).toFixed(1) + " MB free"
    }

    function storageBreakdownLabel() {
        return "Audio " + Number(storage.audioMb || 0).toFixed(1) + " MB"
             + "  ·  Visuals " + Number(storage.visMb || 0).toFixed(1) + " MB"
             + "  ·  Images " + Number(storage.imageMb || 0).toFixed(1) + " MB"
             + "  ·  Runtime " + Number(storage.baseMb || 0).toFixed(1) + " MB"
    }

    Component.onCompleted: {
        loadSettings()
        refreshEstimate()
    }

    Connections {
        target: backend
        function onSourceRootChanged() {
            if (!sourceField.activeFocus) sourceField.text = backend.sourceRoot
        }
        function onDockerImageChanged() {
            if (!dockerField.activeFocus) dockerField.text = backend.dockerImage
        }
        function onAresCommandChanged() {
            if (!aresField.activeFocus) aresField.text = backend.aresCommand
        }
        function onProjectChanged() { page.refreshEstimate() }
        function onTracksChanged() { page.refreshEstimate() }
        function onNotesChanged() { page.refreshEstimate() }
        function onCoverChanged() { page.refreshEstimate() }
        function onCurrentTrackDataChanged() { page.refreshEstimate() }
        function onImageBuildFinished(success) {
            if (success) page.estimateText = "Builder Image Ready. " + backend.estimate()
        }
        function onBuildFinished(success) {
            if (success) page.refreshEstimate()
        }
    }

    FolderDialog {
        id: sourceFolderDialog
        title: "Select the 64RPM Source Root"
        onAccepted: backend.setSourceRootUrl(selectedFolder)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: settingsCol.implicitHeight + 32
            radius: Theme.radius
            color: Theme.panel
            border.width: 1
            border.color: Theme.lineSoft

            ColumnLayout {
                id: settingsCol
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12

                Text {
                    text: "Toolchain"
                    color: Theme.muted
                    font.pixelSize: 10
                    font.letterSpacing: 0.3
                    font.weight: Font.Medium
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Field {
                        id: sourceField
                        Layout.fillWidth: true
                        label: "Source Root"
                        placeholderText: "Path to the engine folder"
                        onTextEdited: backend.sourceRoot = value
                    }
                    SecondaryButton {
                        text: "Browse"
                        Layout.alignment: Qt.AlignBottom
                        onClicked: sourceFolderDialog.open()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space3

                    Field {
                        id: dockerField
                        Layout.fillWidth: true
                        label: "Docker Image"
                        placeholderText: "rpm64-builder"
                        onTextEdited: backend.dockerImage = value
                    }
                    Field {
                        id: aresField
                        Layout.fillWidth: true
                        label: "Ares Command"
                        placeholderText: "ares --system \"Nintendo 64\" \"{rom}\""
                        onTextEdited: backend.aresCommand = value
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space3

                    Text {
                        text: "Resolution"
                        color: Theme.muted
                        font.pixelSize: 10
                        font.letterSpacing: 0.3
                        font.weight: Font.Medium
                    }

                    Repeater {
                        model: [
                            { label: "320x240", value: "320x240" },
                            { label: "640x480", value: "640x480" }
                        ]
                        delegate: SegmentButton {
                            text: modelData.label
                            selected: backend.resolution === modelData.value
                            onClicked: backend.resolution = modelData.value
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                Text {
                    Layout.fillWidth: true
                    text: "Builds run in Docker. The finished ROM is copied to the project's dist folder."
                    color: Theme.dim
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: page.estimateText
                        color: page.estimateText.indexOf("over the") >= 0 ? Theme.danger : Theme.muted
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    SecondaryButton {
                        text: backend.busy ? "Busy…" : "Build Image"
                        enabled: !backend.busy
                        onClicked: backend.buildImage()
                    }
                }
            }
        }

        Rectangle {
            id: storageCard
            Layout.fillWidth: true
            implicitHeight: storageCol.implicitHeight + 32
            radius: Theme.radius
            color: Theme.panel
            border.width: 1
            border.color: Theme.lineSoft

            ColumnLayout {
                id: storageCol
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: "ESTIMATED CARTRIDGE STORAGE"
                        color: Theme.muted
                        font.pixelSize: 10
                        font.letterSpacing: 0.3
                        font.weight: Font.Medium
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: page.storageUsedLabel()
                        color: page.storageColor()
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 12
                    radius: 6
                    color: Theme.input
                    border.width: 1
                    border.color: Theme.lineSoft
                    clip: true

                    Rectangle {
                        width: parent.width * page.usedFraction()
                        height: parent.height
                        radius: parent.radius
                        color: page.storageColor()
                    }

                    Rectangle {
                        x: parent.width * Math.min(1, (Number(storage.targetMb || 32)
                                                       / Number(storage.limitMb || 64)))
                        width: 2
                        height: parent.height
                        color: Theme.bg
                        opacity: 0.85
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: page.storageFreeLabel()
                        color: storage.overLimit ? Theme.danger : Theme.muted
                        font.pixelSize: 10
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: Number(storage.limitMb || 64).toFixed(0) + " MB cart limit"
                              + "  ·  " + Number(storage.targetMb || 32).toFixed(0) + " MB target"
                        color: Theme.dim
                        font.pixelSize: 10
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: page.storageBreakdownLabel()
                    color: Theme.dim
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: actionRow.implicitHeight + 32
            radius: Theme.radius
            color: Theme.panel
            border.width: 1
            border.color: Theme.lineSoft

            RowLayout {
                id: actionRow
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8

                AccentButton {
                    text: backend.busy ? "Building…" : "Build ROM"
                    enabled: backend.hasProject && !backend.busy
                    onClicked: backend.build()
                }
                SecondaryButton {
                    text: "Run in Ares"
                    enabled: backend.lastRom.length > 0 && !backend.busy
                    onClicked: backend.runAres()
                }
                SecondaryButton {
                    text: "Open Output Folder"
                    enabled: backend.hasProject
                    onClicked: backend.openOutput()
                }

                Item { Layout.fillWidth: true }

                BusyIndicator {
                    running: backend.busy
                    visible: backend.busy
                    implicitWidth: 26
                    implicitHeight: 26
                }

                ColumnLayout {
                    spacing: 1
                    Text {
                        text: backend.busy ? "BUILDING" : backend.lastRom.length ? "ROM READY" : "NO ROM YET"
                        color: backend.busy ? Theme.accent : backend.lastRom.length ? Theme.ok : Theme.dim
                        font.pixelSize: 10
                        font.letterSpacing: 0.25
                        font.weight: Font.Bold
                        Layout.alignment: Qt.AlignRight
                    }
                    Text {
                        visible: backend.lastRom.length > 0
                        text: backend.lastRom
                        color: Theme.dim
                        font.pixelSize: 10
                        elide: Text.ElideMiddle
                        Layout.maximumWidth: 300
                        Layout.alignment: Qt.AlignRight
                    }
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

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "Build Log"
                        color: Theme.dim
                        font.pixelSize: 10
                        font.weight: Font.Medium
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: backend.log.length ? "docker · make" : ""
                        color: Theme.dim
                        font.pixelSize: 10
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: Theme.radiusSmall
                    color: Theme.logBg
                    border.width: 1
                    border.color: Theme.lineSoft
                    clip: true

                    ScrollView {
                        id: logScroll
                        anchors.fill: parent
                        anchors.margins: 10
                        clip: true

                        TextArea {
                            id: logArea
                            width: logScroll.width - 24
                            text: backend.log
                            readOnly: true
                            color: Theme.logText
                            selectionColor: Theme.accent
                            selectedTextColor: Theme.accentText
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            background: null
                            font.family: "monospace"
                            font.pixelSize: 11
                            onTextChanged: {
                                if (backend.busy) {
                                    cursorPosition = length
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: backend.log.length === 0
                        text: "No build output yet."
                        color: Theme.dim
                        font.pixelSize: 12
                    }
                }
            }
        }
    }
}
