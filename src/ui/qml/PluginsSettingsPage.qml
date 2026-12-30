pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property bool consentDialogOpen: false
    property string pendingPluginName: ""
    property string pendingCapabilitiesSummary: ""
    property bool pluginsEnabled: false

    signal pluginRemoveRequested(string pluginId)
    signal pluginToggleRequested(string pluginId, bool enabled)
    signal pluginsEnabledToggled(bool enabled)

    Accessible.name: qsTr("Plugin Management")
    Accessible.role: Accessible.Pane

    Rectangle {
        anchors.fill: root
        color: Theme.surface
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacingLg
        spacing: Theme.spacingMd

        Text {
            color: Theme.onSurface
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeXl
            font.weight: Theme.fontWeightBold
            text: qsTr("Plugins")
        }

        AuroraBanner {
            Layout.fillWidth: true
            text: root.pluginsEnabled
                  ? qsTr("Plugins run inside a capability-brokered sandbox. Review permissions carefully.")
                  : qsTr("Plugins are disabled by default. Enable the master switch to manage extensions.")
            tone: "info"
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingMd

            AuroraToggle {
                accessibleName: qsTr("Enable experimental plugin runtime")
                checked: root.pluginsEnabled
                text: qsTr("Enable Plugins (Disabled by Default)")
                onToggled: function(checked) {
                    root.pluginsEnabled = checked;
                    root.pluginsEnabledToggled(checked);
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.surfaceVariant
            radius: Theme.radiusMd
            border.color: Theme.focusRing
            border.width: 1

            Text {
                anchors.centerIn: parent
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSm
                text: qsTr("No plugins installed. Installed plugins display capability grants, fault warnings, and Plugin attribution.")
            }
        }
    }

    AuroraDialog {
        anchors.centerIn: parent
        open: root.consentDialogOpen
        title: qsTr("Approve Plugin Permissions")
        message: root.pendingPluginName + ": " + root.pendingCapabilitiesSummary
        confirmText: qsTr("Grant & Install")
        cancelText: qsTr("Cancel")
        onAccepted: root.consentDialogOpen = false
        onRejected: root.consentDialogOpen = false
    }
}
