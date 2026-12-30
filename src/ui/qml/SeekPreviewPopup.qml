pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string chapterTitle: ""
    property bool hasThumbnail: false
    property bool previewVisible: false
    property string timestampText: qsTr("0:00")

    Accessible.name: qsTr("Seek Preview")
    Accessible.role: Accessible.ToolTip
    visible: root.previewVisible

    Rectangle {
        anchors.fill: parent
        color: Theme.surfaceVariant
        radius: Theme.radiusSm
        border.color: Theme.focusRing
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.spacingSm
            spacing: Theme.spacingXs

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 90
                color: Theme.surface
                radius: Theme.radiusSm
                visible: root.hasThumbnail
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSm
                font.weight: Theme.fontWeightBold
                text: root.timestampText
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeXs
                elide: Text.ElideRight
                text: root.chapterTitle
                visible: root.chapterTitle !== ""
            }
        }
    }
}
