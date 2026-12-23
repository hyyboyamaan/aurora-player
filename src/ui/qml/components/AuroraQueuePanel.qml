pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property QueueListModel queueModel: QueueListModel {}

    implicitWidth: Theme.minTargetSize * 6
    implicitHeight: Theme.minTargetSize * 8

    ColumnLayout {
        anchors.fill: root
        anchors.margins: Theme.spacingSm
        spacing: Theme.spacingSm

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingXs

            Text {
                Layout.fillWidth: true
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMd
                font.weight: Theme.fontWeightBold
                text: qsTr("Queue (%1)").arg(root.queueModel.count)
            }

            AuroraButton {
                accessibleName: root.queueModel.shuffleEnabled ? qsTr("Disable shuffle") : qsTr("Enable shuffle")
                objectName: "queueShuffleButton"
                primary: root.queueModel.shuffleEnabled
                text: qsTr("Shuffle")

                onClicked: root.queueModel.toggleShuffle()
            }

            AuroraButton {
                accessibleName: qsTr("Repeat mode %1").arg(root.queueModel.repeatMode)
                objectName: "queueRepeatButton"
                text: qsTr("Repeat: %1").arg(root.queueModel.repeatMode)

                onClicked: root.queueModel.cycleRepeatMode()
            }

            AuroraButton {
                accessibleName: qsTr("Clear queue")
                enabled: root.queueModel.count > 0
                objectName: "queueClearButton"
                text: qsTr("Clear")

                onClicked: root.queueModel.clear()
            }
        }

        ListView {
            id: queueListView

            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            model: root.queueModel
            objectName: "queueListView"
            spacing: Theme.spacingXs

            delegate: Item {
                id: rowItem

                required property string title
                required property string durationText
                required property bool isCurrent
                required property int rowIndex

                height: rowControl.implicitHeight
                width: queueListView.width

                Keys.onPressed: function(event) {
                    if ((event.modifiers & Qt.AltModifier) && event.key === Qt.Key_Up) {
                        if (root.queueModel.moveRow(rowItem.rowIndex, rowItem.rowIndex - 1)) {
                            event.accepted = true
                        }
                    } else if ((event.modifiers & Qt.AltModifier) && event.key === Qt.Key_Down) {
                        if (root.queueModel.moveRow(rowItem.rowIndex, rowItem.rowIndex + 1)) {
                            event.accepted = true
                        }
                    } else if (event.key === Qt.Key_Delete) {
                        root.queueModel.removeAt(rowItem.rowIndex)
                        event.accepted = true
                    }
                }

                RowLayout {
                    id: rowControl

                    anchors.left: rowItem.left
                    anchors.right: rowItem.right
                    spacing: Theme.spacingXs

                    AuroraListRow {
                        Layout.fillWidth: true
                        accessibleDescription: rowItem.isCurrent ? qsTr("Currently playing") : rowItem.durationText
                        accessibleName: rowItem.title
                        leadingIcon: rowItem.isCurrent
                                     ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/play.svg"
                                     : ""
                        subtitle: rowItem.durationText
                        title: rowItem.title

                        onActivated: root.queueModel.activateAt(rowItem.rowIndex)
                    }

                    AuroraIconButton {
                        accessibleName: qsTr("Remove %1 from queue").arg(rowItem.title)
                        iconSize: Theme.iconSizeSm
                        iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/close.svg"

                        onClicked: root.queueModel.removeAt(rowItem.rowIndex)
                    }
                }
            }
        }
    }
}
