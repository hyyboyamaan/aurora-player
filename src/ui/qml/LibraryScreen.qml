pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property LibraryListModel libraryModel: LibraryListModel {}
    readonly property bool compactLayout: width < Theme.spacingLg * 30

    signal addFolderRequested
    signal itemActivated(int index, string title)

    onAddFolderRequested: libraryFolderDialog.open()

    FolderDialog {
        id: libraryFolderDialog

        title: qsTr("Add Library Folder")
        onAccepted: root.libraryModel.addFolderUrl(libraryFolderDialog.selectedFolder)
    }

    Accessible.name: qsTr("Media Library")
    Accessible.role: Accessible.Pane

    Rectangle {
        anchors.fill: parent
        color: Theme.surface
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillHeight: true
            Layout.fillWidth: true
            spacing: 0

            // Desktop sidebar
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Theme.spacingLg * 8
                color: Theme.surfaceVariant
                visible: !root.compactLayout

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.spacingMd
                    spacing: Theme.spacingSm

                    Repeater {
                        model: [
                            { id: "folders", label: qsTr("Folders") },
                            { id: "recent", label: qsTr("Recent") },
                            { id: "videos", label: qsTr("Videos") },
                            { id: "music", label: qsTr("Music") },
                            { id: "playlists", label: qsTr("Playlists") }
                        ]

                        AuroraButton {
                            required property var modelData

                            Layout.fillWidth: true
                            accessibleName: modelData.label
                            primary: root.libraryModel.activeTab === modelData.id
                            text: modelData.label

                            onClicked: root.libraryModel.activeTab = modelData.id
                        }
                    }

                    Item {
                        Layout.fillHeight: true
                    }
                }
            }

            // Main content area
            ColumnLayout {
                Layout.fillHeight: true
                Layout.fillWidth: true
                Layout.margins: Theme.spacingMd
                spacing: Theme.spacingMd

                // Toolbar
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacingSm

                    Text {
                        color: Theme.onSurface
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLg
                        font.weight: Theme.fontWeightBold
                        text: qsTr("Library")
                    }

                    Rectangle {
                        color: Theme.surfaceVariant
                        implicitHeight: scanLabel.implicitHeight + Theme.spacingXs * 2
                        implicitWidth: scanLabel.implicitWidth + Theme.spacingMd * 2
                        radius: Theme.radiusPill
                        visible: root.libraryModel.scanActive

                        Text {
                            id: scanLabel

                            anchors.centerIn: parent
                            color: Theme.onSurface
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeXs
                            text: root.libraryModel.scanProgressText
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    AuroraButton {
                        accessibleName: qsTr("Add library folder")
                        objectName: "toolbarAddFolderButton"
                        text: qsTr("Add Folder")

                        onClicked: root.addFolderRequested()
                    }

                    AuroraButton {
                        accessibleName: qsTr("Sort library")
                        text: root.libraryModel.sortBy === "title"
                              ? qsTr("Sort: Title")
                              : (root.libraryModel.sortBy === "recent" ? qsTr("Sort: Recent") : qsTr("Sort: Duration"))

                        onClicked: {
                            if (root.libraryModel.sortBy === "title") {
                                root.libraryModel.sortBy = "recent";
                            } else if (root.libraryModel.sortBy === "recent") {
                                root.libraryModel.sortBy = "duration";
                            } else {
                                root.libraryModel.sortBy = "title";
                            }
                        }
                    }

                    AuroraButton {
                        accessibleName: qsTr("Toggle grid or list view")
                        text: root.libraryModel.viewMode === "list" ? qsTr("Grid") : qsTr("List")

                        onClicked: root.libraryModel.viewMode = (root.libraryModel.viewMode === "list" ? "grid" : "list")
                    }
                }

                // Music sub-tabs
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacingSm
                    visible: root.libraryModel.activeTab === "music"

                    Repeater {
                        model: [
                            { id: "albums", label: qsTr("Albums") },
                            { id: "artists", label: qsTr("Artists") },
                            { id: "tracks", label: qsTr("Tracks") }
                        ]

                        AuroraButton {
                            required property var modelData

                            accessibleName: modelData.label
                            primary: root.libraryModel.musicSubTab === modelData.id
                            text: modelData.label

                            onClicked: root.libraryModel.musicSubTab = modelData.id
                        }
                    }
                }

                // Error state
                AuroraBanner {
                    Layout.fillWidth: true
                    text: root.libraryModel.errorMessage
                    tone: "danger"
                    visible: root.libraryModel.errorMessage !== ""
                }

                // Loading state
                Item {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    visible: root.libraryModel.loading

                    Text {
                        anchors.centerIn: parent
                        color: Theme.onSurface
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeMd
                        text: qsTr("Loading library...")
                    }
                }

                // Empty state
                ColumnLayout {
                    Layout.alignment: Qt.AlignCenter
                    Layout.fillHeight: true
                    spacing: Theme.spacingMd
                    visible: root.libraryModel.empty

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        color: Theme.onSurface
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLg
                        text: qsTr("No media in this view")
                    }

                    AuroraButton {
                        Layout.alignment: Qt.AlignHCenter
                        accessibleName: qsTr("Add library folder")
                        primary: true
                        text: qsTr("Add Folder")

                        onClicked: root.addFolderRequested()
                    }
                }

                // Virtualized ListView
                ListView {
                    id: libraryListView

                    Accessible.name: qsTr("Library items list")
                    Accessible.role: Accessible.List
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    clip: true
                    model: root.libraryModel
                    spacing: Theme.spacingXs
                    visible: !root.libraryModel.loading && !root.libraryModel.empty && root.libraryModel.viewMode === "list"

                    delegate: Item {
                        id: listRowDelegate

                        required property int index
                        required property string subtitle
                        required property string title

                        implicitHeight: listRow.implicitHeight
                        width: libraryListView.width

                        AuroraListRow {
                            id: listRow

                            anchors.fill: parent
                            subtitle: listRowDelegate.subtitle
                            title: listRowDelegate.title

                            onActivated: root.itemActivated(listRowDelegate.index, listRowDelegate.title)
                        }
                    }

                    onContentYChanged: root.libraryModel.saveScrollOffset(root.libraryModel.activeTab, contentY)
                }

                // Virtualized GridView
                GridView {
                    id: libraryGridView

                    Accessible.name: qsTr("Library items grid")
                    Accessible.role: Accessible.List
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    cellHeight: Theme.spacingLg * 5
                    cellWidth: Theme.spacingLg * 8
                    clip: true
                    model: root.libraryModel
                    visible: !root.libraryModel.loading && !root.libraryModel.empty && root.libraryModel.viewMode === "grid"

                    delegate: Rectangle {
                        id: gridCard

                        required property int index
                        required property string title

                        Accessible.name: gridCard.title
                        Accessible.role: Accessible.ListItem
                        border.color: Theme.focusRing
                        border.width: 1
                        color: Theme.surfaceVariant
                        height: libraryGridView.cellHeight - Theme.spacingSm
                        radius: Theme.radiusMd
                        width: libraryGridView.cellWidth - Theme.spacingSm

                        Text {
                            anchors.centerIn: parent
                            color: Theme.onSurface
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSm
                            text: gridCard.title
                            width: parent.width - Theme.spacingMd
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.itemActivated(gridCard.index, gridCard.title)
                        }
                    }

                    onContentYChanged: root.libraryModel.saveScrollOffset(root.libraryModel.activeTab, contentY)
                }
            }
        }

        // Narrow/Android bottom bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.spacingLg * 2
            color: Theme.surfaceVariant
            visible: root.compactLayout

            RowLayout {
                anchors.fill: parent
                anchors.margins: Theme.spacingXs
                spacing: Theme.spacingXs

                Repeater {
                    model: [
                        { id: "folders", label: qsTr("Folders") },
                        { id: "recent", label: qsTr("Recent") },
                        { id: "videos", label: qsTr("Videos") },
                        { id: "music", label: qsTr("Music") },
                        { id: "playlists", label: qsTr("Playlists") }
                    ]

                    AuroraButton {
                        required property var modelData

                        Layout.fillWidth: true
                        accessibleName: modelData.label
                        primary: root.libraryModel.activeTab === modelData.id
                        text: modelData.label

                        onClicked: root.libraryModel.activeTab = modelData.id
                    }
                }
            }
        }
    }
}
