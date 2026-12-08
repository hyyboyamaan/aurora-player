import QtQuick
import QtQuick.Effects
import Aurora.Ui 1.0

Item {
    id: root

    property url source: ""
    property color color: Theme.onSurface
    property int size: Theme.iconSizeMd

    implicitWidth: root.size
    implicitHeight: root.size
    Accessible.ignored: true

    Image {
        id: iconImage

        anchors.fill: root
        fillMode: Image.PreserveAspectFit
        smooth: true
        source: root.source
        sourceSize.height: Math.max(Theme.iconSizeSm, Math.ceil(root.size * Screen.devicePixelRatio))
        sourceSize.width: Math.max(Theme.iconSizeSm, Math.ceil(root.size * Screen.devicePixelRatio))
        visible: false
    }

    MultiEffect {
        anchors.fill: iconImage
        colorization: 1.0
        colorizationColor: root.color
        source: iconImage
        visible: root.source.toString() !== ""
    }
}
