import QtQuick
import QtQuick.Controls
import Aurora.Ui 1.0

Item {
    id: root
    property PlaybackViewModel viewModel: PlaybackViewModel {}

    VideoSurface {
        id: videoSurface
        objectName: "videoSurface"
        anchors.fill: parent
        viewModel: root.viewModel
    }

    Label {
        id: stateLabel
        objectName: "playerStateLabel"
        anchors.centerIn: parent
        text: qsTr("Player State: %1").arg(root.viewModel.playbackState)
    }
}
