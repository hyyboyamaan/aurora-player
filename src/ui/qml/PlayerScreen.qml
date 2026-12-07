import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property PlaybackViewModel viewModel: PlaybackViewModel {
    }
    property bool sidePanelOpen: false

    readonly property bool isCompact: root.width < 480
    readonly property bool isMedium: root.width >= 480 && root.width < 840
    readonly property bool isExpanded: root.width >= 840
    readonly property string breakpointName: root.isCompact
                                           ? "compact"
                                           : (root.isMedium ? "medium" : "expanded")

    function formatTime(ms) {
        var totalSec = Math.max(0, Math.floor(ms / 1000))
        var hours = Math.floor(totalSec / 3600)
        var mins = Math.floor((totalSec % 3600) / 60)
        var secs = totalSec % 60
        var mm = (mins < 10 ? "0" : "") + mins
        var ss = (secs < 10 ? "0" : "") + secs
        if (hours > 0) {
            return hours + ":" + mm + ":" + ss
        }
        return mm + ":" + ss
    }

    FileDialog {
        id: fileDialog

        title: qsTr("Open Media File")

        onAccepted: root.viewModel.openLocalFile(fileDialog.selectedFile.toString())
    }

    Rectangle {
        anchors.fill: root
        color: Theme.surface
    }

    ColumnLayout {
        anchors.fill: root
        spacing: 0

        // Title / status strip
        Rectangle {
            id: titleStrip

            Layout.fillWidth: true
            Layout.preferredHeight: Theme.minTargetSize
            color: Theme.surfaceVariant
            objectName: "titleStrip"

            RowLayout {
                anchors.fill: titleStrip
                anchors.leftMargin: Theme.spacingMd
                anchors.rightMargin: Theme.spacingMd
                spacing: Theme.spacingSm

                Text {
                    Layout.fillWidth: true
                    color: Theme.onSurface
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeMd
                    font.weight: Theme.fontWeightMedium
                    objectName: "titleLabel"
                    text: root.viewModel.mediaTitle !== ""
                          ? root.viewModel.mediaTitle
                          : qsTr("Aurora Player")
                }

                Text {
                    color: Theme.disabled
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    objectName: "statusLabel"
                    text: root.viewModel.playbackState
                    visible: !root.isCompact
                }

                AuroraButton {
                    accessibleName: qsTr("Toggle side panel")
                    objectName: "sidePanelToggleButton"
                    text: root.sidePanelOpen ? qsTr("Hide Panel") : qsTr("Panel")
                    visible: root.isExpanded

                    onClicked: root.sidePanelOpen = !root.sidePanelOpen
                }
            }
        }

        // Inline error banner
        AuroraBanner {
            id: errorBanner

            Layout.fillWidth: true
            dismissible: false
            objectName: "errorBanner"
            text: root.viewModel.errorMessageKey !== ""
                  ? qsTr("Playback error: %1").arg(root.viewModel.errorMessageKey)
                  : (videoSurface.renderError !== ""
                     ? qsTr("Render error: %1").arg(videoSurface.renderError)
                     : "")
            tone: "danger"
            visible: text !== ""
        }

        // Stage + side-panel slot
        RowLayout {
            Layout.fillHeight: true
            Layout.fillWidth: true
            spacing: 0

            Item {
                id: stage

                Layout.fillHeight: true
                Layout.fillWidth: true
                objectName: "stage"

                VideoSurface {
                    id: videoSurface

                    anchors.fill: stage
                    objectName: "videoSurface"
                    viewModel: root.viewModel
                    visible: root.viewModel.hasVideo || root.viewModel.playbackState === "Idle"
                }

                // Audio-only presentation
                ColumnLayout {
                    id: audioOnlyView

                    anchors.centerIn: stage
                    objectName: "audioOnlyView"
                    spacing: Theme.spacingMd
                    visible: root.viewModel.playbackState !== "Idle" && !root.viewModel.hasVideo

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        color: Theme.surfaceVariant
                        implicitHeight: Theme.minTargetSize * 2
                        implicitWidth: Theme.minTargetSize * 2
                        radius: Theme.radiusLg

                        AuroraIcon {
                            anchors.centerIn: parent
                            color: Theme.accent
                            size: Theme.iconSizeLg
                            source: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/volume.svg"
                        }
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        color: Theme.onSurface
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeXl
                        font.weight: Theme.fontWeightBold
                        objectName: "audioTitleLabel"
                        text: root.viewModel.mediaTitle !== ""
                              ? root.viewModel.mediaTitle
                              : qsTr("Audio Playback")
                    }
                }

                // Empty state ("Open or drop a file")
                ColumnLayout {
                    id: emptyState

                    anchors.centerIn: stage
                    objectName: "emptyState"
                    spacing: Theme.spacingMd
                    visible: root.viewModel.playbackState === "Idle"

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        color: Theme.onSurface
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLg
                        font.weight: Theme.fontWeightMedium
                        objectName: "playerStateLabel"
                        text: qsTr("Open or drop a file")
                    }

                    AuroraButton {
                        id: emptyOpenButton

                        Layout.alignment: Qt.AlignHCenter
                        accessibleName: qsTr("Open a local media file")
                        iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
                        objectName: "emptyOpenButton"
                        primary: true
                        text: qsTr("Open File")

                        onClicked: fileDialog.open()
                    }
                }

                DropArea {
                    anchors.fill: stage

                    onDropped: function(drop) {
                        if (drop.hasUrls && drop.urls.length > 0) {
                            root.viewModel.openLocalFile(drop.urls[0].toString())
                        }
                    }
                }
            }

            Rectangle {
                id: sidePanelSlot

                Layout.fillHeight: true
                Layout.preferredWidth: Theme.minTargetSize * 6
                color: Theme.surfaceVariant
                objectName: "sidePanelSlot"
                visible: root.sidePanelOpen && !root.isCompact

                Text {
                    anchors.centerIn: sidePanelSlot
                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    text: qsTr("Queue / Info Panel Slot")
                }
            }
        }

        // Responsive control bar
        Rectangle {
            id: controlBar

            Layout.fillWidth: true
            Layout.preferredHeight: Theme.minTargetSize + Theme.spacingMd
            color: Theme.surfaceVariant
            objectName: "controlBar"

            RowLayout {
                anchors.fill: controlBar
                anchors.leftMargin: Theme.spacingSm
                anchors.rightMargin: Theme.spacingSm
                spacing: Theme.spacingSm

                AuroraIconButton {
                    id: openFileButton

                    accessibleName: qsTr("Open File")
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
                    objectName: "openFileButton"

                    onClicked: fileDialog.open()
                }

                AuroraIconButton {
                    id: playPauseButton

                    accessibleName: root.viewModel.playbackState === "Playing"
                                    ? qsTr("Pause")
                                    : qsTr("Play")
                    enabled: root.viewModel.playbackState !== "Idle"
                    iconSource: root.viewModel.playbackState === "Playing"
                                ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/pause.svg"
                                : "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/play.svg"
                    objectName: "playPauseButton"
                    primary: true

                    onClicked: root.viewModel.togglePlayPause()
                }

                Text {
                    id: elapsedLabel

                    Layout.minimumWidth: Theme.minTargetSize
                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    horizontalAlignment: Text.AlignRight
                    objectName: "elapsedLabel"
                    text: root.formatTime(root.viewModel.positionMs)
                    visible: !root.isCompact
                }

                AuroraSlider {
                    id: seekSlider

                    Layout.fillWidth: true
                    accessibleName: qsTr("Seek position")
                    enabled: root.viewModel.durationKnown && root.viewModel.durationMs > 0
                    from: 0
                    objectName: "seekSlider"
                    to: root.viewModel.durationKnown && root.viewModel.durationMs > 0
                        ? root.viewModel.durationMs
                        : 1
                    value: pressed ? value : root.viewModel.positionMs
                    variant: "seek"

                    onMoved: function(newValue) {
                        root.viewModel.seekAbsoluteMs(Math.round(newValue))
                    }
                }

                Text {
                    id: durationLabel

                    Layout.minimumWidth: Theme.minTargetSize
                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    objectName: "durationLabel"
                    text: root.viewModel.durationKnown
                          ? root.formatTime(root.viewModel.durationMs)
                          : "--:--"
                    visible: !root.isCompact
                }

                AuroraIconButton {
                    id: muteButton

                    accessibleName: root.viewModel.muted ? qsTr("Unmute") : qsTr("Mute")
                    iconSource: root.viewModel.muted
                                ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/mute.svg"
                                : "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/volume.svg"
                    objectName: "muteButton"
                    visible: !root.isCompact

                    onClicked: root.viewModel.setMuted(!root.viewModel.muted)
                }

                AuroraSlider {
                    id: volumeSlider

                    Layout.preferredWidth: Theme.minTargetSize * 3
                    accessibleName: qsTr("Volume")
                    from: 0.0
                    objectName: "volumeSlider"
                    stepSize: 0.05
                    to: 1.5
                    value: root.viewModel.volume
                    variant: "volume"
                    visible: root.isExpanded

                    onMoved: function(newValue) {
                        root.viewModel.setVolume(newValue)
                    }
                }

                AuroraIconButton {
                    id: overflowButton

                    accessibleName: qsTr("More playback controls")
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/chevron-right.svg"
                    objectName: "overflowButton"
                    visible: root.isCompact || root.isMedium

                    onClicked: {
                        if (overflowMenu.open) {
                            overflowMenu.closeMenu()
                        } else {
                            overflowMenu.showMenu()
                        }
                    }
                }
            }
        }
    }

    AuroraMenu {
        id: overflowMenu

        accessibleName: qsTr("Overflow playback controls")
        anchors.bottom: root.bottom
        anchors.bottomMargin: Theme.minTargetSize + Theme.spacingLg
        anchors.right: root.right
        anchors.rightMargin: Theme.spacingSm
        objectName: "overflowMenu"

        AuroraMenuItem {
            iconSource: root.viewModel.muted
                        ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/mute.svg"
                        : "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/volume.svg"
            text: root.viewModel.muted ? qsTr("Unmute") : qsTr("Mute")
            visible: root.isCompact

            onTriggered: {
                root.viewModel.setMuted(!root.viewModel.muted)
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            text: root.sidePanelOpen ? qsTr("Hide Panel") : qsTr("Show Panel")
            visible: !root.isCompact

            onTriggered: {
                root.sidePanelOpen = !root.sidePanelOpen
                overflowMenu.closeMenu()
            }
        }
    }
}
