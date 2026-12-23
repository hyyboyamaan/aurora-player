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
    property int savedX: 100
    property int savedY: 100
    property int savedWidth: 1024
    property int savedHeight: 640
    property int savedVisibility: Window.Windowed
    property var savedScreen: null
    property bool wasFullscreen: false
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
                text: qsTr("Player")
                onClicked: stackView.replace(playerComponent)
            }
            ToolButton {
                text: qsTr("Library")
                onClicked: stackView.replace(libraryComponent)
            }
            ToolButton {
                text: qsTr("Settings")
                onClicked: stackView.replace(settingsComponent)
            }
            Item {
                Layout.fillWidth: true
            }
        }
    }

    StackView {
        id: stackView
        objectName: "mainStackView"
        anchors.fill: parent
        initialItem: playerComponent
    }

    Component {
        id: playerComponent
        PlayerScreen {
            objectName: "playerScreen"
            shortcutController: root.shortcutController
            viewModel: root.playbackViewModel
        }
    }

    Component {
        id: libraryComponent
        LibraryScreen {}
    }

    Component {
        id: settingsComponent
        SettingsScreen {
            viewModel: root.preferencesViewModel
        }
    }
}
