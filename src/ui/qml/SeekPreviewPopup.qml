pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string chapterTitle: ""
    property bool hasThumbnail: false
    property bool previewVisible: false
    property url thumbnailSource: ""
    property string timestampText: qsTr("0:00")

    Accessible.name: qsTr("Seek Preview")
    Accessible.role: Accessible.ToolTip
    implicitHeight: contentCol.implicitHeight + Theme.spacingSm * 2
    implicitWidth: Math.max(Theme.minTargetSize * 3, Theme.spacingLg * 7)
    visible: root.previewVisible

    Rectangle {
        anchors.fill: parent
        border.color: Theme.focusRing
        border.width: 1
        color: Theme.surfaceVariant
        radius: Theme.radiusSm

        ColumnLayout {
            id: contentCol

            anchors.fill: parent
            anchors.margins: Theme.spacingSm
            spacing: Theme.spacingXs

            Image {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.minTargetSize * 2
                asynchronous: true
                cache: false
                fillMode: Image.PreserveAspectFit
                objectName: "seekPreviewImage"
                source: root.thumbnailSource
                visible: root.hasThumbnail && root.thumbnailSource.toString() !== ""
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSm
                font.weight: Theme.fontWeightBold
                objectName: "seekPreviewTimestamp"
                text: root.timestampText
            }

            Text {
                Layout.fillWidth: true
                color: Theme.onSurface
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeXs
                horizontalAlignment: Text.AlignHCenter
                text: root.chapterTitle
                visible: root.chapterTitle !== ""
            }
        }
    }
}
