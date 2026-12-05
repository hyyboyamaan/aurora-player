import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 1024
    height: 640
    minimumWidth: 640
    minimumHeight: 400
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
        anchors.fill: parent
        initialItem: playerComponent
    }

    Component {
        id: playerComponent
        PlayerScreen {}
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
