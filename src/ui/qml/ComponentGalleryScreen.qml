import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    Rectangle {
        anchors.fill: root
        color: Theme.surface
    }

    ScrollView {
        anchors.fill: root
        anchors.margins: Theme.spacingLg
        contentWidth: availableWidth

        ColumnLayout {
            spacing: Theme.spacingLg
            width: parent.width

            Text {
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeXl
                font.weight: Theme.fontWeightBold
                text: qsTr("Aurora Component Gallery (Dev)")
            }

            RowLayout {
                spacing: Theme.spacingSm

                AuroraButton {
                    accessibleName: qsTr("Switch to Light theme")
                    text: qsTr("Light")
                    onClicked: Theme.themeMode = "light"
                }
                AuroraButton {
                    accessibleName: qsTr("Switch to Dark theme")
                    text: qsTr("Dark")
                    onClicked: Theme.themeMode = "dark"
                }
                AuroraButton {
                    accessibleName: qsTr("Switch to High Contrast theme")
                    text: qsTr("High Contrast")
                    onClicked: Theme.themeMode = "highContrast"
                }
            }

            RowLayout {
                spacing: Theme.spacingSm

                AuroraIconButton {
                    accessibleName: qsTr("Play")
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/play.svg"
                    primary: true
                }
                AuroraIconButton {
                    accessibleName: qsTr("Pause")
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/pause.svg"
                }
                AuroraIconButton {
                    accessibleName: qsTr("Disabled icon button")
                    enabled: false
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/volume.svg"
                }
                AuroraButton {
                    accessibleName: qsTr("Primary action")
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
                    primary: true
                    text: qsTr("Primary")
                }
                AuroraButton {
                    accessibleName: qsTr("Secondary action")
                    text: qsTr("Secondary")
                }
                AuroraButton {
                    accessibleName: qsTr("Disabled button")
                    enabled: false
                    text: qsTr("Disabled")
                }
            }

            ColumnLayout {
                spacing: Theme.spacingSm

                AuroraSlider {
                    Layout.fillWidth: true
                    accessibleName: qsTr("Seek slider sample")
                    from: 0
                    to: 100
                    value: 40
                    variant: "seek"
                }
                AuroraSlider {
                    accessibleName: qsTr("Volume slider sample")
                    from: 0
                    to: 1.5
                    value: 0.8
                    variant: "volume"
                }
                AuroraSlider {
                    accessibleName: qsTr("Disabled slider sample")
                    enabled: false
                    from: 0
                    to: 100
                    value: 25
                    variant: "seek"
                }
            }

            RowLayout {
                spacing: Theme.spacingMd

                AuroraToggle {
                    accessibleName: qsTr("Toggle off")
                    checked: false
                    text: qsTr("Off")
                }
                AuroraToggle {
                    accessibleName: qsTr("Toggle on")
                    checked: true
                    text: qsTr("On")
                }
                AuroraToggle {
                    accessibleName: qsTr("Disabled toggle")
                    checked: true
                    enabled: false
                    text: qsTr("Disabled")
                }
            }

            AuroraTooltip {
                shown: true
                text: qsTr("Keyboard shortcut: Space")
            }

            AuroraBanner {
                Layout.fillWidth: true
                text: qsTr("Informational banner with theme tokens")
                tone: "info"
            }

            AuroraBanner {
                Layout.fillWidth: true
                text: qsTr("Danger banner with high-contrast text")
                tone: "danger"
            }

            AuroraToast {
                open: true
                text: qsTr("Saved preferences")
            }

            AuroraMenu {
                accessibleName: qsTr("Sample context menu")
                open: true

                AuroraMenuItem {
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/play.svg"
                    text: qsTr("Play")
                }
                AuroraMenuItem {
                    enabled: false
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/mute.svg"
                    text: qsTr("Mute (Disabled)")
                }
            }

            AuroraListRow {
                Layout.fillWidth: true
                leadingIcon: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/info.svg"
                subtitle: qsTr("Secondary metadata line")
                title: qsTr("Interactive List Row")
                trailingIcon: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/chevron-right.svg"
            }

            AuroraListRow {
                Layout.fillWidth: true
                enabled: false
                subtitle: qsTr("Disabled state")
                title: qsTr("Disabled List Row")
            }

            AuroraButton {
                accessibleName: qsTr("Open sample dialog")
                text: qsTr("Show Dialog")
                onClicked: sampleDialog.openDialog()
            }
        }
    }

    AuroraDialog {
        id: sampleDialog

        message: qsTr("This modal dialog uses Theme.overlayScrim and keyboard Escape.")
        title: qsTr("Sample Dialog")
    }
}
