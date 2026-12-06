import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "components"
import "."

ApplicationWindow {
    id: root
    width: 1240
    height: 820
    minimumWidth: 1120
    minimumHeight: 700
    visible: true
    color: Theme.bg

    property int page: 0
    property string pendingAction: ""
    property bool skipClosePrompt: false
    property string toast: ""

    Component.onCompleted: {
        Theme.dark = backend.darkMode
        if (typeof initialPage !== "undefined")
            page = Math.max(0, Math.min(4, initialPage))
    }

    readonly property var pageTitles: ["Release", "Tracks", "Notes", "Extras", "Build"]

    title: backend.projectName + (backend.dirty ? " *" : "") + " - 64RPM"

    function beginNew() {
        if (backend.dirty) {
            pendingAction = "new"
            unsavedDialog.open()
        } else {
            newFolderDialog.open()
        }
    }

    function beginOpen() {
        if (backend.dirty) {
            pendingAction = "open"
            unsavedDialog.open()
        } else {
            openFolderDialog.open()
        }
    }

    function beginOpenBundle() {
        if (backend.dirty) {
            pendingAction = "openBundle"
            unsavedDialog.open()
        } else {
            openBundleDialog.open()
        }
    }

    function finishPending(saveFirst) {
        const action = pendingAction
        if (saveFirst && !backend.save())
            return
        if (!saveFirst)
            backend.discardChanges()
        pendingAction = ""
        unsavedDialog.close()
        if (action === "new")
            newFolderDialog.open()
        else if (action === "open")
            openFolderDialog.open()
        else if (action === "openBundle")
            openBundleDialog.open()
        else if (action === "close") {
            skipClosePrompt = true
            root.close()
        }
    }

    function showToast(message) {
        toast = message
        toastTimer.restart()
    }

    onClosing: (close) => {
        if (backend.dirty && !skipClosePrompt) {
            close.accepted = false
            pendingAction = "close"
            unsavedDialog.open()
        }
    }

    Shortcut { sequences: [StandardKey.New]; onActivated: root.beginNew() }
    Shortcut { sequences: [StandardKey.Open]; onActivated: root.beginOpen() }
    Shortcut { sequence: "Ctrl+Shift+O"; onActivated: root.beginOpenBundle() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: if (backend.hasProject) saveBundleDialog.open() }
    Shortcut { sequences: [StandardKey.Save]; onActivated: if (backend.hasProject) backend.save() }
    Shortcut { sequence: "Ctrl+B"; onActivated: if (backend.hasProject) { root.page = 4; backend.build() } }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.preferredWidth: Theme.sidebarWidth
            Layout.fillHeight: true
            color: Theme.panel

            Rectangle {
                anchors.right: parent.right
                width: 1
                height: parent.height
                color: Theme.lineSoft
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Theme.sidebarMargin
                spacing: Theme.space3

                RowLayout {
                    spacing: 2
                    Text {
                        text: "64"
                        color: Theme.accent
                        font.pixelSize: 26
                        font.weight: Font.Black
                        font.letterSpacing: -1
                    }
                    Text {
                        text: "RPM"
                        color: Theme.text
                        font.pixelSize: 26
                        font.weight: Font.Black
                        font.letterSpacing: -1
                    }
                    Item { Layout.fillWidth: true }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 82
                    radius: Theme.radius
                    color: Theme.panel2
                    border.width: 1
                    border.color: Theme.lineSoft
                    visible: backend.hasProject

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.space3
                        spacing: Theme.space3
                        Rectangle {
                            Layout.preferredWidth: 42
                            Layout.preferredHeight: 42
                            radius: Theme.radiusSmall
                            color: Theme.input
                            border.width: 1
                            border.color: Theme.lineSoft
                            clip: true
                            Image {
                                anchors.fill: parent
                                source: backend.coverUrl
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                visible: status === Image.Ready
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text {
                                text: backend.kind.charAt(0).toUpperCase() + backend.kind.slice(1)
                                color: Theme.accent
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            Text {
                                Layout.fillWidth: true
                                text: backend.projectName
                                color: Theme.text
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: backend.artist.length ? backend.artist : "No Artist"
                                color: Theme.muted
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    spacing: 2

                    Repeater {
                        model: ["Release", "Tracks", "Notes", "Extras", "Build"]
                        delegate: Item {
                            Layout.fillWidth: true
                            implicitHeight: 34
                            opacity: backend.hasProject ? 1 : 0.35

                            Rectangle {
                                anchors.fill: parent
                                radius: Theme.radiusSmall
                                color: root.page === index ? Theme.panel2
                                     : navMouse.containsMouse ? (Theme.dark ? Qt.lighter(Theme.panel2, 1.05)
                                                                             : Qt.darker(Theme.panel2, 1.03))
                                     : "transparent"
                                Behavior on color { ColorAnimation { duration: 100 } }
                            }
                            Rectangle {
                                width: 2
                                height: 16
                                radius: 1
                                color: Theme.accent
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                visible: root.page === index
                            }
                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData
                                color: root.page === index ? Theme.text : Theme.muted
                                font.pixelSize: 12
                                font.weight: root.page === index ? Font.DemiBold : Font.Normal
                                Behavior on color { ColorAnimation { duration: 120 } }
                            }
                            MouseArea {
                                id: navMouse
                                anchors.fill: parent
                                enabled: backend.hasProject
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.page = index
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                SecondaryButton {
                    Layout.fillWidth: true
                    text: Theme.dark ? "Light Mode" : "Dark Mode"
                    onClicked: backend.darkMode = !backend.darkMode
                }

                Text {
                    text: "v" + backend.version
                    color: Theme.dim
                    font.pixelSize: 9
                    font.letterSpacing: 1
                    Layout.alignment: Qt.AlignHCenter
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.bg

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    color: "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 8

                        Text {
                            text: root.pageTitles[root.page]
                            color: Theme.text
                            font.pixelSize: 22
                            font.weight: Font.DemiBold
                            font.letterSpacing: -0.2
                        }

                        Item { Layout.fillWidth: true }

                        SecondaryButton { id: openButton; text: "Open"; enabled: backend.hasProject; onClicked: openMenu.popup() }
                        SecondaryButton { text: "New"; onClicked: root.beginNew() }
                        SecondaryButton {
                            text: "Save"
                            enabled: backend.hasProject && backend.dirty
                            onClicked: backend.save()
                        }
                        SecondaryButton {
                            text: "Save Bundle"
                            enabled: backend.hasProject
                            onClicked: saveBundleDialog.open()
                        }
                        AccentButton {
                            text: backend.busy ? "Building…" : "Build ROM"
                            enabled: backend.hasProject && !backend.busy
                            onClicked: {
                                root.page = 4
                                backend.build()
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.lineSoft
                }

                StackLayout {
                    currentIndex: root.page
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ReleasePage {}
                    TracksPage {}
                    NotesPage {}
                    ExtrasPage {}
                    BuildPage {}
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 26
                    color: Theme.panel

                    Rectangle {
                        anchors.top: parent.top
                        width: parent.width
                        height: 1
                        color: Theme.lineSoft
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24

                        Text {
                            text: backend.statusMessage
                            color: Theme.muted
                            font.pixelSize: 10
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                color: Theme.bg
                visible: !backend.hasProject
                z: 5

                ColumnLayout {
                    anchors.centerIn: parent
                    width: 320
                    spacing: 12

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "No Release Open"
                        color: Theme.text
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                    }

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: "Open a release folder or create a new one."
                        color: Theme.muted
                        font.pixelSize: 12
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 8
                        AccentButton { text: "New Release"; onClicked: root.beginNew() }
                        SecondaryButton { text: "Open Release"; onClicked: root.beginOpen() }
                        SecondaryButton { text: "Open Bundle"; onClicked: root.beginOpenBundle() }
                    }
                }
            }
        }
    }

    Rectangle {
        id: toastPill
        visible: root.toast.length > 0
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 24
        anchors.bottomMargin: 44
        width: toastText.implicitWidth + 34
        height: 32
        radius: Theme.radiusSmall
        color: Theme.panel2
        border.width: 1
        border.color: Theme.line
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 160 } }

        Row {
            anchors.centerIn: parent
            spacing: 9
            Rectangle {
                width: 6
                height: 6
                radius: 3
                color: Theme.ok
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                id: toastText
                text: root.toast
                color: Theme.text
                font.pixelSize: 11
            }
        }
    }

    Timer {
        id: toastTimer
        interval: 2600
        onTriggered: root.toast = ""
    }

    Connections {
        target: backend
        function onDarkModeChanged() { Theme.dark = backend.darkMode }
        function onErrorOccurred(message) {
            errorText.text = message
            errorDialog.open()
        }
        function onBuildFinished(success) {
            if (success)
                root.showToast("ROM Ready")
        }
    }

    Menu {
        id: openMenu

        MenuItem {
            text: "Open Folder…"
            onClicked: root.beginOpen()
        }
        MenuItem {
            text: "Open Bundle…"
            onClicked: root.beginOpenBundle()
        }
    }

    FolderDialog {
        id: newFolderDialog
        title: "Choose an Empty Folder for the New Release"
        onAccepted: backend.createProject(selectedFolder)
    }

    FolderDialog {
        id: openFolderDialog
        title: "Open a Release Folder"
        onAccepted: backend.openProject(selectedFolder)
    }

    FileDialog {
        id: openBundleDialog
        title: "Open a 64RPM Bundle"
        nameFilters: ["64RPM Bundle (*.rpm64)"]
        onAccepted: backend.openBundle(selectedFile)
    }

    FileDialog {
        id: saveBundleDialog
        title: "Save 64RPM Bundle"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "rpm64"
        nameFilters: ["64RPM Bundle (*.rpm64)"]
        onAccepted: backend.saveBundle(selectedFile)
    }

    Dialog {
        id: unsavedDialog
        modal: true
        title: ""
        width: 430
        padding: 24
        closePolicy: Popup.NoAutoClose
        parent: Overlay.overlay
        x: Math.round((parent.width - width) / 2)
        y: Math.round((parent.height - height) / 2)

        background: Rectangle {
            color: Theme.panel
            radius: Theme.radius
            border.width: 1
            border.color: Theme.line
        }

        contentItem: ColumnLayout {
            spacing: 14

            Text {
                text: "Unsaved Changes"
                color: Theme.text
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                text: "Save This Release Before Continuing?"
                color: Theme.muted
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 6
                spacing: 8
                Item { Layout.fillWidth: true }
                SecondaryButton {
                    text: "Cancel"
                    onClicked: {
                        root.pendingAction = ""
                        unsavedDialog.close()
                    }
                }
                SecondaryButton {
                    text: "Discard"
                    onClicked: root.finishPending(false)
                }
                AccentButton {
                    text: "Save"
                    onClicked: root.finishPending(true)
                }
            }
        }
    }

    Dialog {
        id: errorDialog
        modal: true
        title: ""
        width: 500
        padding: 24
        parent: Overlay.overlay
        x: Math.round((parent.width - width) / 2)
        y: Math.round((parent.height - height) / 2)

        background: Rectangle {
            color: Theme.panel
            radius: Theme.radius
            border.width: 1
            border.color: Theme.line
        }

        contentItem: ColumnLayout {
            spacing: 14
            RowLayout {
                spacing: 10
                Rectangle {
                    Layout.preferredWidth: 10
                    Layout.preferredHeight: 10
                    radius: 5
                    color: Theme.accent
                    Layout.alignment: Qt.AlignVCenter
                }
                Text {
                    text: "Something Went Wrong"
                    color: Theme.text
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }
            }
            Text {
                id: errorText
                Layout.fillWidth: true
                color: Theme.muted
                font.pixelSize: 13
                wrapMode: Text.WordWrap
                lineHeight: 1.35
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Item { Layout.fillWidth: true }
                AccentButton {
                    text: "Close"
                    onClicked: errorDialog.close()
                }
            }
        }
    }
}
