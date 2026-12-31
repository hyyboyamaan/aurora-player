pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property PlaybackViewModel viewModel: PlaybackViewModel {
    }
    property ShortcutController shortcutController: ShortcutController {
    }
    property var seekPreviewBridge: null
    property bool platformOpenerActive: false
    property bool sidePanelOpen: false

    signal platformSelectionAccepted(list<url> urls)
    signal platformSelectionCancelled()
    property string customSpeedError: ""
    property Item trackedFocusItem: root.Window.activeFocusItem
    onTrackedFocusItemChanged: root.syncOverlayInteractionState()

    function isDescendantOf(item: Item, ancestor: Item): bool {
        let cur = item
        while (cur !== null) {
            if (cur === ancestor) {
                return true
            }
            cur = cur.parent
        }
        return false
    }

    function syncOverlayInteractionState() {
        root.viewModel.pointerOverControls = titleHoverHandler.hovered
                                             || controlBarHoverHandler.hovered
        root.viewModel.menuOrDialogOpen = speedMenu.open || overflowMenu.open
                                          || audioTrackMenu.open || subtitleTrackMenu.open
                                          || videoContextMenu.open
                                          || fileDialog.visible || folderDialog.visible
        root.viewModel.keyboardFocusInOverlay = root.isDescendantOf(root.trackedFocusItem, controlBar)
                                               || root.isDescendantOf(root.trackedFocusItem,
                                                                      titleStrip)
    }

    function closeAllMenusExcept(activeMenu: var): void {
        if (activeMenu !== speedMenu && speedMenu.open) {
            speedMenu.closeMenu()
        }
        if (activeMenu !== audioTrackMenu && audioTrackMenu.open) {
            audioTrackMenu.closeMenu()
        }
        if (activeMenu !== subtitleTrackMenu && subtitleTrackMenu.open) {
            subtitleTrackMenu.closeMenu()
        }
        if (activeMenu !== overflowMenu && overflowMenu.open) {
            overflowMenu.closeMenu()
        }
        if (activeMenu !== videoContextMenu && videoContextMenu.open) {
            videoContextMenu.closeMenu()
        }
    }

    function syncSubtitleMargin() {
        // TODO(106): Slice 106 will wire userMarginPx to a settings value and may
        // change the composition rule to max(user, overlay) or user + overlay
        // based on 106's own instruction 5.
        const overlayClearance = (root.viewModel.fullscreen && root.viewModel.overlayVisible)
                                 ? Math.round(controlBar.height + Theme.spacingMd)
                                 : Theme.spacingMd
        root.viewModel.subtitleBottomMarginPx = Math.max(root.viewModel.userMarginPx,
                                                         overlayClearance)
    }

    Component.onCompleted: root.syncSubtitleMargin()

    Keys.onPressed: function(event) {
        root.viewModel.onUserActivity()
        if (event.key === Qt.Key_Escape) {
            if (videoContextMenu.open) {
                videoContextMenu.closeMenu()
                event.accepted = true
                return
            }
            if (audioTrackMenu.open) {
                audioTrackMenu.closeMenu()
                event.accepted = true
                return
            }
            if (subtitleTrackMenu.open) {
                subtitleTrackMenu.closeMenu()
                event.accepted = true
                return
            }
            if (speedMenu.open) {
                speedMenu.closeMenu()
                event.accepted = true
                return
            }
            if (overflowMenu.open) {
                overflowMenu.closeMenu()
                event.accepted = true
                return
            }
            if (fileDialog.visible || folderDialog.visible) {
                event.accepted = true
                return
            }
            if (root.viewModel.fullscreen) {
                root.viewModel.exitFullscreen()
                event.accepted = true
                return
            }
        }
        if ((event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab)
                && root.viewModel.fullscreen && !root.viewModel.overlayVisible) {
            root.viewModel.onUserActivity()
            playPauseButton.forceActiveFocus()
            event.accepted = true
            return
        }
        const focusItem = root.Window.activeFocusItem
        const isTextInput = focusItem !== null
                            && focusItem.Accessible.role === Accessible.EditableText
        const isButton = focusItem !== null
                         && (focusItem.Accessible.role === Accessible.Button
                             || focusItem.Accessible.role === Accessible.CheckBox
                             || focusItem.Accessible.role === Accessible.MenuItem)
        if (root.shortcutController.dispatchKeyEvent(event.key, event.modifiers, isTextInput,
                                                     isButton)) {
            event.accepted = true
        }
    }

    readonly property bool isCompact: root.width < 480
    readonly property bool isMedium: root.width >= 480 && root.width < 840
    readonly property bool isExpanded: root.width >= 840
    readonly property string breakpointName: root.isCompact
                                           ? "compact"
                                           : (root.isMedium ? "medium" : "expanded")

    function formatTime(ms: real): string {
        return root.viewModel.formatPositionMs(Math.round(ms))
    }

    function applyCustomSpeedText() {
        var parsed = Number(customSpeedInput.text)
        if (!isFinite(parsed) || !root.viewModel.setCustomSpeed(parsed)) {
            root.customSpeedError = qsTr("Enter 0.25 to 4.0")
            return
        }
        root.customSpeedError = ""
        speedMenu.closeMenu()
    }

    function openPlatformDialog(mode: int, nameFilters: list<string>, initialFolder: url) {
        root.platformOpenerActive = true
        if (mode === 3) {
            if (initialFolder.toString() !== "") {
                folderDialog.currentFolder = initialFolder
            }
            folderDialog.open()
            return
        }
        fileDialog.fileMode = (mode === 1) ? FileDialog.OpenFiles : FileDialog.OpenFile
        fileDialog.nameFilters = nameFilters
        if (initialFolder.toString() !== "") {
            fileDialog.currentFolder = initialFolder
        }
        fileDialog.open()
    }

    FileDialog {
        id: fileDialog

        fileMode: FileDialog.OpenFiles
        nameFilters: root.viewModel.mediaNameFilters
        title: qsTr("Open Media Files")
        onVisibleChanged: root.syncOverlayInteractionState()

        onAccepted: {
            if (root.platformOpenerActive) {
                root.platformSelectionAccepted(fileDialog.selectedFiles)
            } else {
                const urls = []
                for (const u of fileDialog.selectedFiles) {
                    urls.push(u.toString())
                }
                root.viewModel.openLocalFiles(urls)
            }
            root.platformOpenerActive = false
        }
        onRejected: {
            if (root.platformOpenerActive) {
                root.platformSelectionCancelled()
            }
            root.platformOpenerActive = false
        }
    }

    FolderDialog {
        id: folderDialog

        title: qsTr("Open Media Folder")
        onVisibleChanged: root.syncOverlayInteractionState()

        onAccepted: {
            if (root.platformOpenerActive) {
                root.platformSelectionAccepted([folderDialog.selectedFolder])
            } else {
                root.viewModel.openFolder(folderDialog.selectedFolder.toString())
            }
            root.platformOpenerActive = false
        }
        onRejected: {
            if (root.platformOpenerActive) {
                root.platformSelectionCancelled()
            }
            root.platformOpenerActive = false
        }
    }

    Connections {
        target: root.viewModel

        function onOpenFileDialogRequested(multiSelect: bool, nameFilters: list<string>, initialFolder: url) {
            root.platformOpenerActive = false
            fileDialog.fileMode = multiSelect ? FileDialog.OpenFiles : FileDialog.OpenFile
            fileDialog.nameFilters = nameFilters
            if (initialFolder.toString() !== "") {
                fileDialog.currentFolder = initialFolder
            }
            fileDialog.open()
        }

        function onOpenFolderDialogRequested(initialFolder: url) {
            root.platformOpenerActive = false
            if (initialFolder.toString() !== "") {
                folderDialog.currentFolder = initialFolder
            }
            folderDialog.open()
        }

        function onFullscreenChanged(): void {
            root.syncSubtitleMargin()
        }

        function onOverlayStateChanged(): void {
            root.syncSubtitleMargin()
        }

        function onUserMarginPxChanged(): void {
            root.syncSubtitleMargin()
        }
    }

    Timer {
        id: overlayAutoHideTimer

        interval: 250
        repeat: true
        running: root.viewModel.fullscreen && root.viewModel.overlayVisible

        onTriggered: root.viewModel.tickOverlayAutoHide()
    }

    Rectangle {
        anchors.fill: root
        color: Theme.surface
    }

    // Title / status strip (floats over stage in fullscreen)
    Rectangle {
        id: titleStrip

        anchors.left: root.left
        anchors.right: root.right
        anchors.top: root.top
        color: Theme.surfaceVariant
        height: Theme.minTargetSize
        objectName: "titleStrip"
        opacity: (!root.viewModel.fullscreen || root.viewModel.overlayVisible) ? 1.0 : 0.0
        visible: opacity > 0.0
        z: 20

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionNormalMs
            }
        }

        HoverHandler {
            id: titleHoverHandler

            onHoveredChanged: root.syncOverlayInteractionState()
        }

            RowLayout {
                anchors.fill: titleStrip
                anchors.leftMargin: Theme.spacingMd
                anchors.rightMargin: Theme.spacingMd
                spacing: Theme.spacingSm

                Text {
                    Accessible.name: text
                    Accessible.role: Accessible.StaticText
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

                Rectangle {
                    color: Theme.surfaceVariant
                    implicitHeight: abBadgeLabel.implicitHeight + Theme.spacingXs * 2
                    implicitWidth: abBadgeLabel.implicitWidth + Theme.spacingMd * 2
                    objectName: "abLoopBadge"
                    radius: Theme.radiusPill
                    visible: root.viewModel.abLoopBadgeText !== ""

                    Text {
                        id: abBadgeLabel

                        anchors.centerIn: parent
                        color: Theme.accent
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeXs
                        font.weight: Theme.fontWeightBold
                        text: root.viewModel.abLoopBadgeText
                    }
                }

                Text {
                    Accessible.name: qsTr("Playback state: %1").arg(root.viewModel.playbackState)
                    Accessible.role: Accessible.StaticText
                    color: Theme.disabled
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    objectName: "statusLabel"
                    text: root.viewModel.playbackState
                    visible: !root.isCompact
                }

                AuroraButton {
                    id: abLoopButton

                    accessibleName: qsTr("Cycle A-B loop")
                    enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
                    objectName: "abLoopButton"
                    primary: root.viewModel.abLoopActive || root.viewModel.abLoopHasA
                    text: root.viewModel.abLoopActive
                          ? qsTr("A-B On")
                          : (root.viewModel.abLoopHasA ? qsTr("Set B") : qsTr("A-B"))
                    tooltipText: root.shortcutController.tooltipWithShortcut(
                                     "playback.ab_loop_cycle", qsTr("Cycle A-B Loop"))
                    visible: root.isExpanded

                    onClicked: root.viewModel.cycleAbLoop()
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

    // Accessible live-region announcement target for playback state and error updates
    Item {
        Accessible.name: errorBanner.visible
                         ? errorBanner.text
                         : qsTr("Playback %1").arg(root.viewModel.playbackState)
        Accessible.role: Accessible.AlertMessage
        height: 0
        objectName: "a11yLiveRegion"
        width: 0
    }

    ColumnLayout {
        anchors.bottom: root.viewModel.fullscreen ? root.bottom : controlBar.top
        anchors.left: root.left
        anchors.right: root.right
        anchors.top: root.viewModel.fullscreen ? root.top : titleStrip.bottom
        spacing: 0

        // Drop processing progress + cancellation bar
        Rectangle {
            id: dropProgressBanner

            Layout.fillWidth: true
            Layout.preferredHeight: Theme.minTargetSize + Theme.spacingSm
            color: Theme.surfaceVariant
            objectName: "dropProgressBanner"
            visible: root.viewModel.dropProcessing

            RowLayout {
                anchors.fill: dropProgressBanner
                anchors.leftMargin: Theme.spacingMd
                anchors.rightMargin: Theme.spacingMd
                spacing: Theme.spacingSm

                Text {
                    Layout.fillWidth: true
                    color: Theme.onSurface
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    objectName: "dropStatusLabel"
                    text: root.viewModel.dropStatusText
                }

                AuroraButton {
                    id: cancelDropButton

                    accessibleName: qsTr("Cancel drop processing")
                    objectName: "cancelDropButton"
                    text: qsTr("Cancel")

                    onClicked: root.viewModel.cancelDropProcessing()
                }
            }
        }

        // Inline error banner
        AuroraBanner {
            id: errorBanner

            Layout.fillWidth: true
            accessibleName: text !== "" ? text : qsTr("Playback error notification")
            dismissible: true
            objectName: "errorBanner"
            text: root.viewModel.inlineErrorMessage !== ""
                  ? root.viewModel.inlineErrorMessage
                  : (root.viewModel.errorMessageKey !== ""
                     ? qsTr("Playback error: %1").arg(root.viewModel.errorMessageKey)
                     : (videoSurface.renderError !== ""
                        ? qsTr("Render error: %1").arg(videoSurface.renderError)
                        : ""))
            tone: "danger"
            visible: text !== ""

            onDismissed: root.viewModel.clearError()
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

                MouseArea {
                    id: stageMouseArea

                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    anchors.fill: stage
                    cursorShape: root.viewModel.cursorHidden ? Qt.BlankCursor : Qt.ArrowCursor
                    hoverEnabled: true
                    objectName: "stageMouseArea"

                    onClicked: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            root.closeAllMenusExcept(videoContextMenu)
                            videoContextMenu.showMenu()
                        } else {
                            root.closeAllMenusExcept(null)
                            root.forceActiveFocus()
                        }
                    }
                    onDoubleClicked: function(mouse) {
                        if (mouse.button === Qt.LeftButton) {
                            root.viewModel.toggleFullscreen()
                        }
                    }
                    onPositionChanged: root.viewModel.onUserActivity()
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

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: Theme.spacingSm

                        AuroraButton {
                            id: emptyOpenButton

                            accessibleName: qsTr("Open local media files")
                            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
                            objectName: "emptyOpenButton"
                            primary: true
                            text: qsTr("Open File")

                            onClicked: root.viewModel.requestOpenFiles(true)
                        }

                        AuroraButton {
                            id: emptyOpenFolderButton

                            accessibleName: qsTr("Open a folder of media files")
                            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
                            objectName: "emptyOpenFolderButton"
                            text: qsTr("Open Folder")

                            onClicked: root.viewModel.requestOpenFolder()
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

                AuroraQueuePanel {
                    anchors.fill: sidePanelSlot
                    objectName: "queuePanel"
                }
            }
        }
    }

    // Bottom control bar (floats over stage in fullscreen)
    Rectangle {
        id: controlBar

        anchors.bottom: root.bottom
        anchors.left: root.left
        anchors.right: root.right
        color: Theme.surfaceVariant
        height: Theme.minTargetSize + Theme.spacingMd
        objectName: "controlBar"
        opacity: (!root.viewModel.fullscreen || root.viewModel.overlayVisible) ? 1.0 : 0.0
        visible: opacity > 0.0
        z: 20

        onHeightChanged: root.syncSubtitleMargin()

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionNormalMs
            }
        }

        HoverHandler {
            id: controlBarHoverHandler

            onHoveredChanged: root.syncOverlayInteractionState()
        }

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

                    onClicked: root.viewModel.requestOpenFiles(true)
                }

                AuroraIconButton {
                    id: previousButton

                    accessibleName: qsTr("Previous item")
                    enabled: root.viewModel.playbackState !== "Idle"
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/previous.svg"
                    objectName: "previousButton"
                    tooltipText: root.shortcutController.tooltipWithShortcut("queue.previous",
                                                                             qsTr("Previous"))
                    visible: !root.isCompact

                    onClicked: root.viewModel.previous()
                }

                AuroraIconButton {
                    id: skipBackButton

                    accessibleDescription: root.viewModel.seekSupported
                                           ? qsTr("Skip backward by configured interval")
                                           : qsTr("Seeking is unavailable for this media")
                    accessibleName: qsTr("Skip back %1 seconds").arg(root.viewModel.skipBackwardSeconds)
                    enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/skip-back.svg"
                    objectName: "skipBackButton"
                    tooltipText: root.viewModel.seekSupported
                                 ? root.shortcutController.tooltipWithShortcut(
                                       "playback.seek_back",
                                       qsTr("Skip back %1s").arg(root.viewModel.skipBackwardSeconds))
                                 : qsTr("Seeking is unavailable for this media")
                    visible: root.isExpanded

                    onClicked: root.viewModel.skipBackward()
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
                    tooltipText: root.shortcutController.tooltipWithShortcut(
                                     "playback.play_pause",
                                     root.viewModel.playbackState === "Playing"
                                     ? qsTr("Pause")
                                     : qsTr("Play"))

                    onClicked: root.viewModel.togglePlayPause()
                }

                AuroraIconButton {
                    id: skipForwardButton

                    accessibleDescription: root.viewModel.seekSupported
                                           ? qsTr("Skip forward by configured interval")
                                           : qsTr("Seeking is unavailable for this media")
                    accessibleName: qsTr("Skip forward %1 seconds").arg(root.viewModel.skipForwardSeconds)
                    enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/skip-forward.svg"
                    objectName: "skipForwardButton"
                    tooltipText: root.viewModel.seekSupported
                                 ? root.shortcutController.tooltipWithShortcut(
                                       "playback.seek_forward",
                                       qsTr("Skip forward %1s").arg(root.viewModel.skipForwardSeconds))
                                 : qsTr("Seeking is unavailable for this media")
                    visible: root.isExpanded

                    onClicked: root.viewModel.skipForward()
                }

                AuroraIconButton {
                    id: nextButton

                    accessibleName: qsTr("Next item")
                    enabled: root.viewModel.playbackState !== "Idle"
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/next.svg"
                    objectName: "nextButton"
                    tooltipText: root.shortcutController.tooltipWithShortcut("queue.next",
                                                                             qsTr("Next"))
                    visible: !root.isCompact

                    onClicked: root.viewModel.next()
                }

                Item {
                    id: timeToggleButton

                    Accessible.description: qsTr("Toggle elapsed or remaining time")
                    Accessible.focusable: true
                    Accessible.name: root.viewModel.showRemainingTime
                                     ? qsTr("Remaining time %1").arg(root.viewModel.primaryTimeText)
                                     : qsTr("Elapsed time %1").arg(root.viewModel.primaryTimeText)
                    Accessible.role: Accessible.Button
                    Layout.minimumWidth: Theme.minTargetSize
                    Layout.preferredHeight: Theme.minTargetSize
                    Layout.preferredWidth: elapsedLabel.implicitWidth + Theme.spacingSm * 2
                    activeFocusOnTab: true
                    focus: true
                    objectName: "timeToggleButton"
                    visible: !root.isCompact

                    Keys.onEnterPressed: function(event) {
                        root.viewModel.toggleRemainingTime()
                        event.accepted = true
                    }
                    Keys.onReturnPressed: function(event) {
                        root.viewModel.toggleRemainingTime()
                        event.accepted = true
                    }
                    Keys.onSpacePressed: function(event) {
                        root.viewModel.toggleRemainingTime()
                        event.accepted = true
                    }

                    Text {
                        id: elapsedLabel

                        anchors.centerIn: timeToggleButton
                        color: Theme.onSurface
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSm
                        horizontalAlignment: Text.AlignRight
                        objectName: "elapsedLabel"
                        text: root.viewModel.primaryTimeText
                    }

                    MouseArea {
                        anchors.fill: timeToggleButton

                        onClicked: {
                            timeToggleButton.forceActiveFocus()
                            root.viewModel.toggleRemainingTime()
                        }
                    }
                }

                AuroraSlider {
                    id: seekSlider

                    Layout.fillWidth: true
                    accessibleDescription: root.viewModel.seekSupported
                                           ? qsTr("Scrub or step through playback timeline")
                                           : qsTr("Seeking is unavailable for this media")
                    accessibleName: qsTr("Seek position")
                    bufferedProgress: root.viewModel.bufferedProgress
                    chapterMarkers: root.viewModel.chapterMarkersMs
                    enabled: root.viewModel.seekSupported
                             && root.viewModel.durationKnown
                             && root.viewModel.durationMs > 0
                    from: 0
                    objectName: "seekSlider"
                    stepSize: root.viewModel.skipForwardSeconds * 1000
                    to: root.viewModel.durationKnown && root.viewModel.durationMs > 0
                        ? root.viewModel.durationMs
                        : 1
                    value: root.viewModel.scrubbing ? value : root.viewModel.positionMs
                    variant: "seek"

                    onBeginScrub: function(ratio01) {
                        root.viewModel.beginScrub(ratio01)
                    }
                    onEndScrub: function(ratio01) {
                        root.viewModel.endScrub(ratio01)
                    }
                    onHoveredChanged: {
                        if (!seekSlider.hovered && !seekSlider.pressed
                                && root.seekPreviewBridge !== null) {
                            root.seekPreviewBridge.hidePreview()
                        }
                    }
                    onHoverPositionChanged: function(ratio01) {
                        if (root.viewModel.durationKnown && root.viewModel.durationMs > 0) {
                            const formatted = root.viewModel.formatPositionMs(
                                        Math.round(ratio01 * root.viewModel.durationMs))
                            if (root.seekPreviewBridge !== null) {
                                seekSlider.hoverPreviewText = ""
                                root.seekPreviewBridge.updateHover(
                                            ratio01 * seekSlider.width,
                                            seekPreviewPopup.width,
                                            seekSlider.width,
                                            ratio01,
                                            formatted)
                            } else {
                                seekSlider.hoverPreviewText = formatted
                            }
                        } else {
                            seekSlider.hoverPreviewText = ""
                            if (root.seekPreviewBridge !== null) {
                                root.seekPreviewBridge.hidePreview()
                            }
                        }
                    }

                    SeekPreviewPopup {
                        id: seekPreviewPopup

                        chapterTitle: root.seekPreviewBridge !== null
                                      ? root.seekPreviewBridge.chapterTitle
                                      : ""
                        hasThumbnail: root.seekPreviewBridge !== null
                                      && root.seekPreviewBridge.hasThumbnail
                        objectName: "seekPreviewPopup"
                        previewVisible: root.seekPreviewBridge !== null
                                        && root.seekPreviewBridge.previewVisible
                                        && (seekSlider.hovered || seekSlider.pressed)
                        thumbnailSource: root.seekPreviewBridge !== null
                                         ? root.seekPreviewBridge.thumbnailSource
                                         : ""
                        timestampText: root.seekPreviewBridge !== null
                                       ? root.seekPreviewBridge.timestampText
                                       : ""
                        x: root.seekPreviewBridge !== null
                           ? root.seekPreviewBridge.popupX
                           : 0
                        y: -height - Theme.spacingSm
                        z: 100
                    }
                    onMoved: function(newValue) {
                        if (!root.viewModel.scrubbing) {
                            root.viewModel.seekAbsoluteMs(Math.round(newValue))
                        }
                    }
                    onScrubMoved: function(ratio01) {
                        root.viewModel.updateScrub(ratio01)
                    }
                }

                Text {
                    id: durationLabel

                    Layout.minimumWidth: Theme.minTargetSize
                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    objectName: "durationLabel"
                    text: root.viewModel.secondaryTimeText
                    visible: !root.isCompact
                }

                AuroraButton {
                    id: speedButton

                    accessibleDescription: root.viewModel.speedSupported
                                           ? qsTr("Open playback speed and seek options")
                                           : qsTr("Speed control is unavailable for this media")
                    accessibleName: qsTr("Playback speed %1x").arg(root.viewModel.speed.toFixed(2))
                    enabled: root.viewModel.speedSupported
                    objectName: "speedButton"
                    text: root.viewModel.speed.toFixed(2) + "x"
                    tooltipText: root.viewModel.speedSupported
                                 ? qsTr("Playback speed & seek options")
                                 : qsTr("Speed control is unavailable for this media")
                    visible: root.isExpanded

                    onClicked: {
                        if (speedMenu.open) {
                            speedMenu.closeMenu()
                        } else {
                            root.closeAllMenusExcept(speedMenu)
                            root.customSpeedError = ""
                            speedMenu.showMenu()
                        }
                    }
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

                AuroraButton {
                    id: audioTracksButton

                    accessibleName: qsTr("Audio tracks")
                    enabled: root.viewModel.audioTracks.length > 0
                    objectName: "audioTracksButton"
                    text: qsTr("Audio")
                    tooltipText: root.shortcutController.tooltipWithShortcut(
                                     "tracks.cycle_audio", qsTr("Audio Tracks"))
                    visible: root.isExpanded

                    onClicked: {
                        if (audioTrackMenu.open) {
                            audioTrackMenu.closeMenu()
                        } else {
                            root.closeAllMenusExcept(audioTrackMenu)
                            audioTrackMenu.showMenu()
                        }
                    }
                }

                AuroraButton {
                    id: subtitleTracksButton

                    accessibleName: qsTr("Subtitle tracks and delay")
                    objectName: "subtitleTracksButton"
                    text: qsTr("Subtitles")
                    tooltipText: root.shortcutController.tooltipWithShortcut(
                                     "tracks.cycle_subtitle", qsTr("Subtitles"))
                    visible: root.isExpanded

                    onClicked: {
                        if (subtitleTrackMenu.open) {
                            subtitleTrackMenu.closeMenu()
                        } else {
                            root.closeAllMenusExcept(subtitleTrackMenu)
                            subtitleTrackMenu.showMenu()
                        }
                    }
                }

                AuroraIconButton {
                    id: fullscreenButton

                    accessibleName: root.viewModel.fullscreen
                                    ? qsTr("Exit Fullscreen")
                                    : qsTr("Fullscreen")
                    iconSource: root.viewModel.fullscreen
                                ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/close.svg"
                                : "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/chevron-right.svg"
                    objectName: "fullscreenButton"
                    tooltipText: root.shortcutController.tooltipWithShortcut(
                                     "view.fullscreen",
                                     root.viewModel.fullscreen
                                     ? qsTr("Exit Fullscreen")
                                     : qsTr("Fullscreen"))
                    visible: !root.isCompact

                    onClicked: root.viewModel.toggleFullscreen()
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
                            root.closeAllMenusExcept(overflowMenu)
                            overflowMenu.showMenu()
                        }
                    }
                }
            }
        }

    MouseArea {
        id: menuDismissBackdrop

        anchors.fill: root
        objectName: "menuDismissBackdrop"
        visible: speedMenu.open || overflowMenu.open || audioTrackMenu.open
                 || subtitleTrackMenu.open || videoContextMenu.open
        z: 35

        onClicked: {
            root.closeAllMenusExcept(null)
            root.forceActiveFocus()
        }
    }

    AuroraMenu {
        id: speedMenu

        accessibleName: qsTr("Playback speed and seek settings")
        anchors.bottom: root.bottom
        z: 40
        anchors.bottomMargin: Theme.minTargetSize + Theme.spacingLg
        anchors.right: root.right
        anchors.rightMargin: Theme.spacingMd
        objectName: "speedMenu"
        onClosed: {
            if (root.isDescendantOf(root.trackedFocusItem, speedMenu)) {
                root.forceActiveFocus()
            }
        }
        onOpenChanged: root.syncOverlayInteractionState()

        AuroraMenuItem {
            enabled: root.viewModel.speedSupported
            text: qsTr("0.5x")

            onTriggered: {
                root.viewModel.setSpeed(0.5)
                speedMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.speedSupported
            text: qsTr("1.0x")

            onTriggered: {
                root.viewModel.setSpeed(1.0)
                speedMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.speedSupported
            text: qsTr("1.5x")

            onTriggered: {
                root.viewModel.setSpeed(1.5)
                speedMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.speedSupported
            text: qsTr("2.0x")

            onTriggered: {
                root.viewModel.setSpeed(2.0)
                speedMenu.closeMenu()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingXs

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.minTargetSize
                border.color: customSpeedInput.activeFocus ? Theme.focusRing : Theme.surfaceVariant
                border.width: 1
                color: Theme.surface
                radius: Theme.radiusSm

                TextInput {
                    id: customSpeedInput

                    Accessible.name: qsTr("Custom speed")
                    Accessible.role: Accessible.EditableText
                    anchors.fill: parent
                    anchors.leftMargin: Theme.spacingSm
                    anchors.rightMargin: Theme.spacingSm
                    color: Theme.onSurface
                    enabled: root.viewModel.speedSupported
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    objectName: "customSpeedInput"
                    verticalAlignment: TextInput.AlignVCenter

                    onAccepted: root.applyCustomSpeedText()
                }
            }

            AuroraButton {
                id: applyCustomSpeedButton

                accessibleName: qsTr("Apply custom speed")
                enabled: root.viewModel.speedSupported
                objectName: "applyCustomSpeedButton"
                text: qsTr("Apply")

                onClicked: root.applyCustomSpeedText()
            }
        }

        Text {
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeXs
            objectName: "customSpeedErrorLabel"
            text: root.customSpeedError
            visible: root.customSpeedError !== ""
        }

        AuroraToggle {
            id: exactSeekToggle

            accessibleName: qsTr("Exact seek")
            checked: root.viewModel.exactSeek
            objectName: "exactSeekToggle"
            text: qsTr("Exact seek")

            onToggled: function(checked) {
                root.viewModel.exactSeek = checked
            }
        }
    }

    AuroraMenu {
        id: overflowMenu

        accessibleName: qsTr("Overflow playback controls")
        anchors.bottom: root.bottom
        z: 40
        anchors.bottomMargin: Theme.minTargetSize + Theme.spacingLg
        anchors.right: root.right
        anchors.rightMargin: Theme.spacingSm
        objectName: "overflowMenu"
        onClosed: {
            if (root.isDescendantOf(root.trackedFocusItem, overflowMenu)) {
                root.forceActiveFocus()
            }
        }
        onOpenChanged: root.syncOverlayInteractionState()

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetAMenuItem"
            text: qsTr("Set Loop A (%1)").arg(root.viewModel.abLoopAText)

            onTriggered: {
                root.viewModel.setAbLoopA()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetBMenuItem"
            text: qsTr("Set Loop B (%1)").arg(root.viewModel.abLoopBText)

            onTriggered: {
                root.viewModel.setAbLoopB()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.abLoopHasA || root.viewModel.abLoopActive
            objectName: "abLoopClearMenuItem"
            text: qsTr("Clear A-B Loop")

            onTriggered: {
                root.viewModel.clearAbLoop()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
            objectName: "openFolderMenuItem"
            text: qsTr("Open Folder")

            onTriggered: {
                root.viewModel.requestOpenFolder()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle"
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/previous.svg"
            text: qsTr("Previous")
            visible: root.isCompact

            onTriggered: {
                root.viewModel.previous()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetAMenuItem"
            text: qsTr("Set Loop A (%1)").arg(root.viewModel.abLoopAText)

            onTriggered: {
                root.viewModel.setAbLoopA()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetBMenuItem"
            text: qsTr("Set Loop B (%1)").arg(root.viewModel.abLoopBText)

            onTriggered: {
                root.viewModel.setAbLoopB()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.abLoopHasA || root.viewModel.abLoopActive
            objectName: "abLoopClearMenuItem"
            text: qsTr("Clear A-B Loop")

            onTriggered: {
                root.viewModel.clearAbLoop()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
            objectName: "openFolderMenuItem"
            text: qsTr("Open Folder")

            onTriggered: {
                root.viewModel.requestOpenFolder()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle"
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/next.svg"
            text: qsTr("Next")
            visible: root.isCompact

            onTriggered: {
                root.viewModel.next()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetAMenuItem"
            text: qsTr("Set Loop A (%1)").arg(root.viewModel.abLoopAText)

            onTriggered: {
                root.viewModel.setAbLoopA()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetBMenuItem"
            text: qsTr("Set Loop B (%1)").arg(root.viewModel.abLoopBText)

            onTriggered: {
                root.viewModel.setAbLoopB()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.abLoopHasA || root.viewModel.abLoopActive
            objectName: "abLoopClearMenuItem"
            text: qsTr("Clear A-B Loop")

            onTriggered: {
                root.viewModel.clearAbLoop()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
            objectName: "openFolderMenuItem"
            text: qsTr("Open Folder")

            onTriggered: {
                root.viewModel.requestOpenFolder()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/skip-back.svg"
            text: qsTr("Skip back %1s").arg(root.viewModel.skipBackwardSeconds)
            visible: !root.isExpanded

            onTriggered: {
                root.viewModel.skipBackward()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetAMenuItem"
            text: qsTr("Set Loop A (%1)").arg(root.viewModel.abLoopAText)

            onTriggered: {
                root.viewModel.setAbLoopA()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            objectName: "abLoopSetBMenuItem"
            text: qsTr("Set Loop B (%1)").arg(root.viewModel.abLoopBText)

            onTriggered: {
                root.viewModel.setAbLoopB()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.abLoopHasA || root.viewModel.abLoopActive
            objectName: "abLoopClearMenuItem"
            text: qsTr("Clear A-B Loop")

            onTriggered: {
                root.viewModel.clearAbLoop()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
            objectName: "openFolderMenuItem"
            text: qsTr("Open Folder")

            onTriggered: {
                root.viewModel.requestOpenFolder()
                overflowMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle" && root.viewModel.seekSupported
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/skip-forward.svg"
            text: qsTr("Skip forward %1s").arg(root.viewModel.skipForwardSeconds)
            visible: !root.isExpanded

            onTriggered: {
                root.viewModel.skipForward()
                overflowMenu.closeMenu()
            }
        }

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

        AuroraMenuItem {
            objectName: "fullscreenMenuItem"
            text: root.viewModel.fullscreen ? qsTr("Exit Fullscreen") : qsTr("Fullscreen")
            visible: root.isCompact

            onTriggered: {
                root.viewModel.toggleFullscreen()
                overflowMenu.closeMenu()
            }
        }
    }

    AuroraMenu {
        id: audioTrackMenu

        accessibleName: qsTr("Audio tracks")
        anchors.bottom: root.bottom
        z: 40
        anchors.bottomMargin: Theme.minTargetSize + Theme.spacingLg
        anchors.right: root.right
        anchors.rightMargin: Theme.spacingLg
        objectName: "audioTrackMenu"
        onClosed: {
            if (root.isDescendantOf(root.trackedFocusItem, audioTrackMenu)) {
                root.forceActiveFocus()
            }
        }
        onOpenChanged: root.syncOverlayInteractionState()

        Repeater {
            model: root.viewModel.audioTracks

            delegate: AuroraMenuItem {
                required property var modelData

                iconSource: modelData.selected
                            ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/check.svg"
                            : ""
                text: String(modelData.label)

                onTriggered: {
                    root.viewModel.selectAudioTrack(Number(modelData.id))
                    audioTrackMenu.closeMenu()
                }
            }
        }
    }

    AuroraMenu {
        id: subtitleTrackMenu

        accessibleName: qsTr("Subtitle tracks and delay")
        anchors.bottom: root.bottom
        z: 40
        anchors.bottomMargin: Theme.minTargetSize + Theme.spacingLg
        anchors.right: root.right
        anchors.rightMargin: Theme.spacingMd
        objectName: "subtitleTrackMenu"
        onClosed: {
            if (root.isDescendantOf(root.trackedFocusItem, subtitleTrackMenu)) {
                root.forceActiveFocus()
            }
        }
        onOpenChanged: root.syncOverlayInteractionState()

        AuroraMenuItem {
            iconSource: root.viewModel.selectedSubtitleTrackId < 0
                        ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/check.svg"
                        : ""
            objectName: "subtitleOffMenuItem"
            text: qsTr("Off")

            onTriggered: {
                root.viewModel.selectSubtitleTrack(-1)
                subtitleTrackMenu.closeMenu()
            }
        }

        Repeater {
            model: root.viewModel.subtitleTracks

            delegate: AuroraMenuItem {
                required property var modelData

                iconSource: modelData.selected
                            ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/check.svg"
                            : ""
                text: String(modelData.label)

                onTriggered: {
                    root.viewModel.selectSubtitleTrack(Number(modelData.id))
                    subtitleTrackMenu.closeMenu()
                }
            }
        }

        AuroraMenuItem {
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
            objectName: "loadSubtitleMenuItem"
            text: qsTr("Load subtitle file...")

            onTriggered: {
                root.viewModel.requestOpenFiles(false)
                subtitleTrackMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            objectName: "subDelayMinusMenuItem"
            text: qsTr("Subtitle delay -100 ms (%1 ms)").arg(root.viewModel.subDelayMs)

            onTriggered: root.viewModel.adjustSubDelayMs(-100)
        }

        AuroraMenuItem {
            objectName: "subDelayPlusMenuItem"
            text: qsTr("Subtitle delay +100 ms (%1 ms)").arg(root.viewModel.subDelayMs)

            onTriggered: root.viewModel.adjustSubDelayMs(100)
        }

        AuroraMenuItem {
            enabled: root.viewModel.subDelayMs !== 0
            objectName: "subDelayResetMenuItem"
            text: qsTr("Reset subtitle delay")

            onTriggered: root.viewModel.resetSubDelay()
        }
    }

    AuroraMenu {
        id: videoContextMenu

        accessibleName: qsTr("Video player context menu")
        anchors.centerIn: root
        z: 40
        objectName: "videoContextMenu"
        onClosed: {
            if (root.isDescendantOf(root.trackedFocusItem, videoContextMenu)) {
                root.forceActiveFocus()
            }
        }
        onOpenChanged: root.syncOverlayInteractionState()

        AuroraMenuItem {
            enabled: root.viewModel.playbackState !== "Idle"
            text: root.shortcutController.tooltipWithShortcut(
                      "playback.play_pause",
                      root.viewModel.playbackState === "Playing" ? qsTr("Pause") : qsTr("Play"))

            onTriggered: {
                root.viewModel.togglePlayPause()
                videoContextMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            text: root.shortcutController.tooltipWithShortcut(
                      "playback.mute", root.viewModel.muted ? qsTr("Unmute") : qsTr("Mute"))

            onTriggered: {
                root.viewModel.setMuted(!root.viewModel.muted)
                videoContextMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            text: root.shortcutController.tooltipWithShortcut(
                      "view.fullscreen",
                      root.viewModel.fullscreen ? qsTr("Exit Fullscreen") : qsTr("Fullscreen"))

            onTriggered: {
                root.viewModel.toggleFullscreen()
                videoContextMenu.closeMenu()
            }
        }

        AuroraMenuItem {
            enabled: root.viewModel.audioTracks.length > 0
            text: root.shortcutController.tooltipWithShortcut(
                      "tracks.cycle_audio", qsTr("Audio Tracks..."))

            onTriggered: {
                root.closeAllMenusExcept(audioTrackMenu)
                audioTrackMenu.showMenu()
            }
        }

        AuroraMenuItem {
            text: root.shortcutController.tooltipWithShortcut(
                      "tracks.cycle_subtitle", qsTr("Subtitles & Delay..."))

            onTriggered: {
                root.closeAllMenusExcept(subtitleTrackMenu)
                subtitleTrackMenu.showMenu()
            }
        }
    }

    // Window-wide drag-and-drop affordance
    DropArea {
        id: windowDropArea

        anchors.fill: root
        objectName: "windowDropArea"
        z: 50

        onDropped: function(drop) {
            if (drop.hasUrls && drop.urls.length > 0) {
                const urls = []
                for (const u of drop.urls) {
                    urls.push(u.toString())
                }
                root.viewModel.handleDroppedUrls(urls)
                drop.acceptProposedAction()
            }
        }
        onEntered: function(drag) {
            if (drag.hasUrls) {
                drag.acceptProposedAction()
            }
        }
    }

    Rectangle {
        id: dropOverlay

        anchors.fill: root
        anchors.margins: Theme.spacingMd
        border.color: Theme.accent
        border.width: 2
        color: Theme.surfaceVariant
        objectName: "dropOverlay"
        opacity: 0.92
        radius: Theme.radiusLg
        visible: windowDropArea.containsDrag
        z: 60

        ColumnLayout {
            anchors.centerIn: dropOverlay
            spacing: Theme.spacingMd

            AuroraIcon {
                Layout.alignment: Qt.AlignHCenter
                color: Theme.accent
                size: Theme.iconSizeLg
                source: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/folder.svg"
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLg
                font.weight: Theme.fontWeightBold
                text: qsTr("Drop media, folders, or subtitles here")
            }
        }
    }
}
