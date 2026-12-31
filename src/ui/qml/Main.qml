pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Aurora.Ui 1.0

ApplicationWindow {
    id: root

    property PlaybackViewModel playbackViewModel: PlaybackViewModel {}
    property ShortcutController shortcutController: ShortcutController {}
    property PreferencesViewModel preferencesViewModel: PreferencesViewModel {}
    property LibraryListModel libraryModel: LibraryListModel {}
    property var seekPreviewBridge: null
    property string activeTab: "player"
    property bool devGalleryOpen: false
    property int savedX: 100
    property int savedY: 100
    property int savedWidth: 1024
    property int savedHeight: 640
    property int savedVisibility: Window.Windowed
    property var savedScreen: null
    property bool wasFullscreen: false

    function selectTab(tabId: string): void {
        if (!root.devGalleryOpen && root.activeTab === tabId) {
            return
        }
        root.devGalleryOpen = false
        root.activeTab = tabId
    }

    function openDevGallery(): void {
        root.devGalleryOpen = true
    }

    visible: true
    visibility: Window.Windowed
    width: 1024
    height: 640
    minimumWidth: 360
    minimumHeight: 360
    title: Qt.application.name + " " + Qt.application.version

    onActiveChanged: root.playbackViewModel.windowActive = root.active

    Connections {
        target: root.playbackViewModel
        function onFullscreenChanged(): void {
            if (root.playbackViewModel.fullscreen && !root.wasFullscreen) {
                root.savedX = root.x
                root.savedY = root.y
                root.savedWidth = root.width
                root.savedHeight = root.height
                root.savedScreen = root.screen
                root.savedVisibility = root.visibility === Window.Maximized ? Window.Maximized : Window.Windowed
                root.wasFullscreen = true
                root.visibility = Window.FullScreen
            } else if (!root.playbackViewModel.fullscreen && root.wasFullscreen) {
                root.wasFullscreen = false
                if (root.savedScreen !== null) {
                    root.screen = root.savedScreen
                }
                root.visibility = root.savedVisibility
                if (root.savedVisibility === Window.Windowed) {
                    root.x = root.savedX
                    root.y = root.savedY
                    root.width = root.savedWidth
                    root.height = root.savedHeight
                }
            }
        }
    }

    header: ToolBar {
        visible: !root.playbackViewModel.fullscreen
        RowLayout {
            anchors.fill: parent
            ToolButton {
                checked: !root.devGalleryOpen && root.activeTab === "player"
                objectName: "navPlayerButton"
                text: qsTr("Player")
                onClicked: root.selectTab("player")
            }
            ToolButton {
                checked: !root.devGalleryOpen && root.activeTab === "library"
                objectName: "navLibraryButton"
                text: qsTr("Library")
                onClicked: root.selectTab("library")
            }
            ToolButton {
                checked: !root.devGalleryOpen && root.activeTab === "settings"
                objectName: "navSettingsButton"
                text: qsTr("Settings")
                onClicked: root.selectTab("settings")
            }
            Item {
                Layout.fillWidth: true
            }
        }
    }

    StackLayout {
        id: mainStackView
        objectName: "mainStackView"
        anchors.fill: parent
        currentIndex: root.devGalleryOpen
                      ? 3
                      : (root.activeTab === "player"
                         ? 0
                         : (root.activeTab === "library" ? 1 : 2))

        PlayerScreen {
            id: playerScreen
            objectName: "playerScreen"
            seekPreviewBridge: root.seekPreviewBridge
            shortcutController: root.shortcutController
            viewModel: root.playbackViewModel
        }

        LibraryScreen {
            id: libraryScreen
            objectName: "libraryScreen"
            libraryModel: root.libraryModel
            onItemActivated: function(index, _title) {
                const path = root.libraryModel.pathForIndex(index)
                if (path !== "") {
                    root.playbackViewModel.openLocalFile(path)
                    root.selectTab("player")
                }
            }
        }

        SettingsScreen {
            id: settingsScreen
            objectName: "settingsScreen"
            shortcutController: root.shortcutController
            viewModel: root.preferencesViewModel
        }

        Loader {
            active: root.devGalleryOpen
            source: "qrc:/qt/qml/Aurora/Ui/ComponentGalleryScreen.qml"
        }
    }
}
