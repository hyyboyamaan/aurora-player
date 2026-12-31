pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property PreferencesViewModel viewModel: PreferencesViewModel {}
    property ShortcutController shortcutController: ShortcutController {}
    property string capturingActionId: ""
    readonly property var sections: ["Playback", "Appearance", "Shortcuts", "Privacy", "Library", "Advanced"]

    Rectangle {
        anchors.fill: root
        color: Theme.surface
    }

    ColumnLayout {
        anchors.fill: root
        anchors.margins: Theme.spacingLg
        spacing: Theme.spacingMd

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingSm

            Text {
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeXl
                font.weight: Theme.fontWeightBold
                text: qsTr("Preferences")
            }

            Item {
                Layout.fillWidth: true
            }

            TextField {
                id: searchField

                Accessible.name: qsTr("Search preferences")
                Accessible.role: Accessible.EditableText
                Layout.preferredWidth: Theme.minTargetSize * 5
                objectName: "preferencesSearchField"
                placeholderText: qsTr("Search settings...")

                onTextChanged: root.viewModel.searchQuery = text
            }

            AuroraButton {
                accessibleName: qsTr("Reset current section")
                objectName: "resetSectionButton"
                text: qsTr("Reset Section")

                onClicked: root.viewModel.resetSection(root.viewModel.selectedSection)
            }

            AuroraButton {
                accessibleName: qsTr("Reset all preferences")
                objectName: "resetAllButton"
                text: qsTr("Reset All")

                onClicked: root.viewModel.resetAll()
            }
        }

        AuroraBanner {
            Layout.fillWidth: true
            accessibleName: qsTr("Settings validation error")
            objectName: "preferencesValidationBanner"
            text: root.viewModel.validationError
            tone: "danger"

            onDismissed: root.viewModel.clearValidationError()
        }

        AuroraBanner {
            Layout.fillWidth: true
            accessibleName: qsTr("Shortcut conflict error")
            objectName: "shortcutConflictBanner"
            text: root.shortcutController.lastConflictMessage
            tone: "danger"

            onDismissed: root.shortcutController.clearConflictMessage()
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingXs

            Repeater {
                model: root.sections

                delegate: AuroraButton {
                    required property string modelData

                    accessibleName: qsTr("Preferences section %1").arg(modelData)
                    enabled: modelData !== "Library"
                    objectName: "sectionTab_" + modelData
                    primary: root.viewModel.selectedSection === modelData
                    text: modelData === "Library" ? qsTr("Library (Phase 6)") : modelData

                    onClicked: root.viewModel.selectedSection = modelData
                }
            }
        }

        ScrollView {
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true

            ColumnLayout {
                spacing: Theme.spacingSm
                width: parent.width

                Repeater {
                    model: root.viewModel.visibleSettings

                    delegate: Rectangle {
                        id: rowRect

                        required property var modelData

                        Layout.fillWidth: true
                        color: Theme.surfaceVariant
                        implicitHeight: Theme.minTargetSize + Theme.spacingSm
                        radius: Theme.radiusMd

                        RowLayout {
                            anchors.fill: rowRect
                            anchors.leftMargin: Theme.spacingMd
                            anchors.rightMargin: Theme.spacingMd
                            spacing: Theme.spacingMd

                            Text {
                                Layout.fillWidth: true
                                color: Theme.onSurface
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeMd
                                text: rowRect.modelData.requiresRestart
                                      ? rowRect.modelData.label + qsTr(" (Restart required)")
                                      : rowRect.modelData.label
                            }

                            AuroraToggle {
                                accessibleName: rowRect.modelData.label
                                checked: Boolean(rowRect.modelData.value)
                                visible: rowRect.modelData.kind === "bool"

                                onToggled: function(newChecked) {
                                    root.viewModel.setSettingValue(rowRect.modelData.key, newChecked)
                                }
                            }

                            TextField {
                                Accessible.name: rowRect.modelData.label
                                Accessible.role: Accessible.EditableText
                                Layout.preferredWidth: Theme.minTargetSize * 2
                                text: String(rowRect.modelData.value)
                                visible: rowRect.modelData.kind === "int"

                                onEditingFinished: root.viewModel.setSettingValue(
                                                       rowRect.modelData.key, text)
                            }

                            ComboBox {
                                Accessible.name: rowRect.modelData.label
                                currentIndex: Math.max(0,
                                                       rowRect.modelData.choices.indexOf(
                                                           String(rowRect.modelData.value)))
                                model: rowRect.modelData.choices
                                visible: rowRect.modelData.kind === "choice"

                                onActivated: function(idx) {
                                    root.viewModel.setSettingValue(rowRect.modelData.key,
                                                                   rowRect.modelData.choices[idx])
                                }
                            }
                        }
                    }
                }

                // Shortcuts section backed by ShortcutController
                ColumnLayout {
                    Layout.fillWidth: true
                    objectName: "shortcutsSectionContainer"
                    spacing: Theme.spacingSm
                    visible: root.viewModel.selectedSection === "Shortcuts"

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacingSm

                        Text {
                            Layout.fillWidth: true
                            color: Theme.onSurface
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeMd
                            font.weight: Theme.fontWeightBold
                            text: qsTr("Keyboard Shortcuts")
                        }

                        AuroraButton {
                            accessibleName: qsTr("Reset all keyboard shortcuts")
                            objectName: "resetAllShortcutsButton"
                            text: qsTr("Reset All Shortcuts")

                            onClicked: {
                                root.capturingActionId = ""
                                root.shortcutController.resetToDefaults()
                            }
                        }
                    }

                    Repeater {
                        model: root.shortcutController.shortcutItems

                        delegate: Rectangle {
                            id: shortcutRow

                            required property var modelData
                            readonly property bool matchesSearch: root.viewModel.searchQuery === ""
                                || String(modelData.label).toLowerCase().indexOf(
                                    root.viewModel.searchQuery.toLowerCase()) >= 0
                                || String(modelData.keys).toLowerCase().indexOf(
                                    root.viewModel.searchQuery.toLowerCase()) >= 0

                            Layout.fillWidth: true
                            color: Theme.surfaceVariant
                            implicitHeight: Theme.minTargetSize + Theme.spacingSm
                            radius: Theme.radiusMd
                            visible: matchesSearch

                            RowLayout {
                                anchors.fill: shortcutRow
                                anchors.leftMargin: Theme.spacingMd
                                anchors.rightMargin: Theme.spacingMd
                                spacing: Theme.spacingMd

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.spacingXs

                                    Text {
                                        color: Theme.onSurface
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeMd
                                        text: String(shortcutRow.modelData.label)
                                    }

                                    Text {
                                        color: Theme.disabled
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeXs
                                        text: String(shortcutRow.modelData.category)
                                    }
                                }

                                AuroraButton {
                                    id: captureButton

                                    accessibleName: qsTr("Change shortcut for %1").arg(
                                                        String(shortcutRow.modelData.label))
                                    objectName: "shortcutBind_" + String(shortcutRow.modelData.id)
                                    primary: root.capturingActionId === String(shortcutRow.modelData.id)
                                    text: root.capturingActionId === String(shortcutRow.modelData.id)
                                          ? qsTr("Press key...")
                                          : (String(shortcutRow.modelData.keys) !== ""
                                             ? String(shortcutRow.modelData.keys)
                                             : qsTr("Unbound"))

                                    onClicked: {
                                        root.capturingActionId = String(shortcutRow.modelData.id)
                                        captureButton.forceActiveFocus()
                                    }

                                    Keys.onPressed: function(event) {
                                        if (root.capturingActionId !== String(shortcutRow.modelData.id)) {
                                            return
                                        }
                                        if (event.key === Qt.Key_Escape) {
                                            root.capturingActionId = ""
                                            event.accepted = true
                                            return
                                        }
                                        if (root.shortcutController.remapFromQtKey(
                                                String(shortcutRow.modelData.id),
                                                event.key,
                                                event.modifiers)) {
                                            root.capturingActionId = ""
                                        }
                                        event.accepted = true
                                    }
                                }

                                AuroraButton {
                                    accessibleName: qsTr("Reset shortcut for %1").arg(
                                                        String(shortcutRow.modelData.label))
                                    enabled: Boolean(shortcutRow.modelData.isModified)
                                    objectName: "shortcutReset_" + String(shortcutRow.modelData.id)
                                    text: qsTr("Reset")

                                    onClicked: {
                                        root.capturingActionId = ""
                                        root.shortcutController.resetShortcut(
                                            String(shortcutRow.modelData.id))
                                    }
                                }
                            }
                        }
                    }
                }

                // Privacy actions card when Privacy section is active
                Rectangle {
                    Layout.fillWidth: true
                    color: Theme.surfaceVariant
                    implicitHeight: privacyRow.implicitHeight + Theme.spacingMd * 2
                    radius: Theme.radiusMd
                    visible: root.viewModel.selectedSection === "Privacy"

                    RowLayout {
                        id: privacyRow

                        anchors.fill: parent
                        anchors.margins: Theme.spacingMd
                        spacing: Theme.spacingSm

                        Text {
                            Layout.fillWidth: true
                            color: Theme.onSurface
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSm
                            objectName: "privacySummaryText"
                            text: root.viewModel.privacySummary
                        }

                        AuroraButton {
                            accessibleName: qsTr("Clear history")
                            objectName: "clearHistoryButton"
                            text: qsTr("Clear History")

                            onClicked: root.viewModel.clearHistory()
                        }

                        AuroraButton {
                            accessibleName: qsTr("Clear recent items")
                            objectName: "clearRecentButton"
                            text: qsTr("Clear Recent")

                            onClicked: root.viewModel.clearRecent()
                        }

                        AuroraButton {
                            accessibleName: qsTr("Delete all app data")
                            objectName: "deleteAllDataButton"
                            text: qsTr("Delete All App Data")

                            onClicked: deleteConfirmDialog.openDialog()
                        }
                    }
                }
            }
        }
    }

    AuroraDialog {
        id: deleteConfirmDialog

        anchors.centerIn: root
        cancelText: qsTr("Cancel")
        confirmText: qsTr("Delete All")
        message: qsTr("This clears all preferences, playback history, and recent items.")
        objectName: "deleteConfirmDialog"
        title: qsTr("Delete All App Data?")

        onAccepted: root.viewModel.deleteAllAppData()
    }
}
