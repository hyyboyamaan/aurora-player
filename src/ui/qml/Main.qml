pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Aurora.Ui 1.0

ApplicationWindow {
    id: root
    property PlaybackViewModel playbackViewModel: PlaybackViewModel {}
    property ShortcutController shortcutController: ShortcutController {}
    visible: true
    visibility: root.playbackViewModel.fullscreen ? Window.FullScreen : Window.Windowed
    width: 1024
    height: 640
    minimumWidth: 360
    minimumHeight: 360
    title: Qt.application.name + " " + Qt.application.version

    header: ToolBar {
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
        SettingsScreen {}
    }
}
