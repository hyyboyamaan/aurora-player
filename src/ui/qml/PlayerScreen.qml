import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property PlaybackViewModel viewModel: PlaybackViewModel {
    }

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

        Rectangle {
            id: errorBanner

            Layout.fillWidth: true
            Layout.preferredHeight: visible ? Theme.minTargetSize : 0
            color: Theme.danger
            objectName: "errorBanner"
            visible: root.viewModel.errorMessageKey !== "" || videoSurface.renderError !== ""

            Label {
                anchors.centerIn: errorBanner
                color: Theme.onDanger
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSm
                text: root.viewModel.errorMessageKey !== ""
                      ? qsTr("Playback error: %1").arg(root.viewModel.errorMessageKey)
                      : qsTr("Render error: %1").arg(videoSurface.renderError)
            }
        }
        Item {
            id: stage

            Layout.fillHeight: true
            Layout.fillWidth: true

            VideoSurface {
                id: videoSurface

                anchors.fill: stage
                objectName: "videoSurface"
                viewModel: root.viewModel
            }
            Label {
                id: stateLabel

                anchors.centerIn: stage
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMd
                objectName: "playerStateLabel"
                text: qsTr("Open a local media file to play (%1)").arg(root.viewModel.playbackState)
                visible: root.viewModel.playbackState === "Idle"
            }
        }
        Rectangle {
            id: controlBar

            Layout.fillWidth: true
            Layout.preferredHeight: Theme.minTargetSize + Theme.spacingLg
            color: Theme.surfaceVariant

            RowLayout {
                anchors.fill: controlBar
                anchors.leftMargin: Theme.spacingMd
                anchors.rightMargin: Theme.spacingMd
                spacing: Theme.spacingSm

                Button {
                    id: openFileButton

                    implicitHeight: Theme.minTargetSize
                    objectName: "openFileButton"
                    text: qsTr("Open File")

                    onClicked: fileDialog.open()
                }
                Button {
                    id: playPauseButton

                    enabled: root.viewModel.playbackState !== "Idle"
                    implicitHeight: Theme.minTargetSize
                    objectName: "playPauseButton"
                    text: root.viewModel.playbackState === "Playing" ? qsTr("Pause") : qsTr("Play")

                    onClicked: root.viewModel.togglePlayPause()
                }
                Label {
                    id: elapsedLabel

                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    text: root.formatTime(root.viewModel.positionMs)
                }
                Slider {
                    id: seekSlider

                    Layout.fillWidth: true
                    enabled: root.viewModel.durationKnown && root.viewModel.durationMs > 0
                    from: 0
                    implicitHeight: Theme.minTargetSize
                    objectName: "seekSlider"
                    to: root.viewModel.durationKnown && root.viewModel.durationMs > 0 ? root.viewModel.durationMs : 1
                    value: pressed ? value : root.viewModel.positionMs

                    onMoved: root.viewModel.seekAbsoluteMs(Math.round(seekSlider.value))
                }
                Label {
                    id: durationLabel

                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    text: root.viewModel.durationKnown ? root.formatTime(root.viewModel.durationMs) : "--:--"
                }
                Button {
                    id: muteButton

                    implicitHeight: Theme.minTargetSize
                    objectName: "muteButton"
                    text: root.viewModel.muted ? qsTr("Unmute") : qsTr("Mute")

                    onClicked: root.viewModel.setMuted(!root.viewModel.muted)
                }
                Slider {
                    id: volumeSlider

                    Layout.preferredWidth: 110
                    from: 0.0
                    implicitHeight: Theme.minTargetSize
                    objectName: "volumeSlider"
                    stepSize: 0.05
                    to: 1.5
                    value: root.viewModel.volume

                    onMoved: root.viewModel.setVolume(volumeSlider.value)
                }
            }
        }
    }
}
