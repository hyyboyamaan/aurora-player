import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root
    property PlaybackViewModel viewModel: PlaybackViewModel {}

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
        color: "#0B0E14"
    }

    ColumnLayout {
        anchors.fill: root
        spacing: 0

        Rectangle {
            id: errorBanner
            objectName: "errorBanner"
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 36 : 0
            visible: root.viewModel.errorMessageKey !== "" || videoSurface.renderError !== ""
            color: "#7F1D1D"

            Label {
                anchors.centerIn: errorBanner
                color: "#FEE2E2"
                text: root.viewModel.errorMessageKey !== ""
                      ? qsTr("Playback error: %1").arg(root.viewModel.errorMessageKey)
                      : qsTr("Render error: %1").arg(videoSurface.renderError)
            }
        }

        Item {
            id: stage
            Layout.fillWidth: true
            Layout.fillHeight: true

            VideoSurface {
                id: videoSurface
                objectName: "videoSurface"
                anchors.fill: stage
                viewModel: root.viewModel
            }

            Label {
                id: stateLabel
                objectName: "playerStateLabel"
                anchors.centerIn: stage
                visible: root.viewModel.playbackState === "Idle"
                color: "#CBD5E1"
                text: qsTr("Open a local media file to play (%1)").arg(root.viewModel.playbackState)
            }
        }

        Rectangle {
            id: controlBar
            Layout.fillWidth: true
            Layout.preferredHeight: 64
            color: "#111827"

            RowLayout {
                anchors.fill: controlBar
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                Button {
                    id: openFileButton
                    objectName: "openFileButton"
                    text: qsTr("Open File")
                    onClicked: fileDialog.open()
                }

                Button {
                    id: playPauseButton
                    objectName: "playPauseButton"
                    text: root.viewModel.playbackState === "Playing" ? qsTr("Pause") : qsTr("Play")
                    enabled: root.viewModel.playbackState !== "Idle"
                    onClicked: root.viewModel.togglePlayPause()
                }

                Label {
                    id: elapsedLabel
                    color: "#E2E8F0"
                    text: root.formatTime(root.viewModel.positionMs)
                }

                Slider {
                    id: seekSlider
                    objectName: "seekSlider"
                    Layout.fillWidth: true
                    from: 0
                    to: root.viewModel.durationKnown && root.viewModel.durationMs > 0
                        ? root.viewModel.durationMs
                        : 1
                    enabled: root.viewModel.durationKnown && root.viewModel.durationMs > 0
                    value: pressed ? value : root.viewModel.positionMs
                    onMoved: root.viewModel.seekAbsoluteMs(Math.round(seekSlider.value))
                }

                Label {
                    id: durationLabel
                    color: "#E2E8F0"
                    text: root.viewModel.durationKnown
                          ? root.formatTime(root.viewModel.durationMs)
                          : "--:--"
                }

                Button {
                    id: muteButton
                    objectName: "muteButton"
                    text: root.viewModel.muted ? qsTr("Unmute") : qsTr("Mute")
                    onClicked: root.viewModel.setMuted(!root.viewModel.muted)
                }

                Slider {
                    id: volumeSlider
                    objectName: "volumeSlider"
                    Layout.preferredWidth: 110
                    from: 0.0
                    to: 1.5
                    stepSize: 0.05
                    value: root.viewModel.volume
                    onMoved: root.viewModel.setVolume(volumeSlider.value)
                }
            }
        }
    }
}
