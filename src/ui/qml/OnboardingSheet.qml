pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property int currentStep: 0
    property bool onboardingVisible: false
    property string stepBody: qsTr("Open local files or drag-and-drop media to start playing immediately.")
    property string stepTitle: qsTr("Welcome to Aurora Player")

    signal nextRequested
    signal skipRequested

    Accessible.name: qsTr("Welcome Onboarding")
    Accessible.role: Accessible.Dialog
    visible: root.onboardingVisible

    Rectangle {
        anchors.fill: parent
        color: Theme.surface
        opacity: 0.92
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - Theme.spacingLg * 2, 480)
        implicitHeight: contentCol.implicitHeight + Theme.spacingLg * 2
        color: Theme.surfaceVariant
        radius: Theme.radiusMd
        border.color: Theme.focusRing
        border.width: 1

        ColumnLayout {
            id: contentCol
            anchors.fill: parent
            anchors.margins: Theme.spacingLg
            spacing: Theme.spacingMd

            Text {
                Layout.fillWidth: true
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeXl
                font.weight: Theme.fontWeightBold
                text: root.stepTitle
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMd
                text: root.stepBody
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacingSm

                AuroraButton {
                    accessibleName: qsTr("Skip onboarding")
                    text: qsTr("Skip")
                    onClicked: root.skipRequested()
                }

                Item {
                    Layout.fillWidth: true
                }

                AuroraButton {
                    accessibleName: root.currentStep >= 2 ? qsTr("Finish onboarding") : qsTr("Next onboarding step")
                    primary: true
                    text: root.currentStep >= 2 ? qsTr("Done") : qsTr("Next")
                    onClicked: root.nextRequested()
                }
            }
        }
    }
}
