import QtQuick
import QtTest
import Aurora.Ui 1.0

Item {
    id: root

    width: 800
    height: 600
    focus: true

    property int iconClicks: 0
    property int buttonClicks: 0
    property int menuTriggers: 0
    property int bannerDismissals: 0
    property int toastDismissals: 0
    property int dialogAccepts: 0
    property int dialogRejects: 0
    property int listRowActivations: 0

    Column {
        id: flow
        anchors.fill: parent
        spacing: Theme.spacingSm

        AuroraIconButton {
            id: iconBtn
            objectName: "iconBtn"
            accessibleName: "Play"
            iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/play.svg"
            onClicked: root.iconClicks += 1
        }

        AuroraButton {
            id: textBtn
            objectName: "textBtn"
            text: "Open"
            onClicked: root.buttonClicks += 1
        }

        AuroraSlider {
            id: seekSlider
            objectName: "seekSlider"
            variant: "seek"
            accessibleName: "Seek"
            from: 0
            to: 100
            stepSize: 10
            value: 20
        }

        AuroraSlider {
            id: volSlider
            objectName: "volSlider"
            variant: "volume"
            accessibleName: "Volume"
            from: 0.0
            to: 1.5
            stepSize: 0.1
            value: 0.5
        }

        AuroraToggle {
            id: toggleCtrl
            objectName: "toggleCtrl"
            text: "Mute"
            checked: false
        }

        AuroraButton {
            id: disabledBtn
            objectName: "disabledBtn"
            text: "Disabled"
            enabled: false
            onClicked: root.buttonClicks += 100
        }

        AuroraListRow {
            id: listRow
            objectName: "listRow"
            title: "Sample Track"
            subtitle: "03:20"
            onActivated: root.listRowActivations += 1
        }

        AuroraBanner {
            id: banner
            objectName: "banner"
            text: "Notice"
            tone: "info"
            onDismissed: root.bannerDismissals += 1
        }

        AuroraTooltip {
            id: tooltip
            objectName: "tooltip"
            text: "Hint"
            shown: true
        }

        AuroraToast {
            id: toast
            objectName: "toast"
            text: "Saved"
            durationMs: 0
            onDismissed: root.toastDismissals += 1
        }
    }

    AuroraMenu {
        id: menu
        objectName: "menu"
        accessibleName: "Actions"

        AuroraMenuItem {
            id: menuItem1
            text: "First"
            onTriggered: root.menuTriggers += 1
        }
        AuroraMenuItem {
            id: menuItem2
            text: "Second"
            onTriggered: root.menuTriggers += 10
        }
    }

    AuroraDialog {
        id: dialog
        objectName: "dialog"
        title: "Confirm"
        message: "Proceed?"
        onAccepted: root.dialogAccepts += 1
        onRejected: root.dialogRejects += 1
    }

    TestCase {
        name: "QmlComponents"
        when: windowShown

        function test_minimum_target_sizes_and_accessible_names() {
            verify(iconBtn.width >= Theme.minTargetSize)
            verify(iconBtn.height >= Theme.minTargetSize)
            verify(textBtn.height >= Theme.minTargetSize)
            verify(seekSlider.height >= Theme.minTargetSize)
            verify(volSlider.height >= Theme.minTargetSize)
            verify(toggleCtrl.height >= Theme.minTargetSize)
            verify(listRow.height >= Theme.minTargetSize)

            compare(iconBtn.Accessible.name, "Play")
            compare(iconBtn.Accessible.role, Accessible.Button)
            compare(textBtn.Accessible.name, "Open")
            compare(seekSlider.Accessible.role, Accessible.Slider)
            compare(toggleCtrl.Accessible.role, Accessible.CheckBox)
            compare(listRow.Accessible.role, Accessible.ListItem)
            compare(banner.Accessible.role, Accessible.AlertMessage)
            compare(tooltip.Accessible.role, Accessible.ToolTip)
            compare(toast.Accessible.role, Accessible.Notification)
            compare(dialog.Accessible.role, Accessible.Dialog)
        }

        function test_keyboard_activation_and_tab_traversal() {
            root.iconClicks = 0
            root.buttonClicks = 0
            root.listRowActivations = 0

            iconBtn.forceActiveFocus()
            verify(iconBtn.activeFocus)
            keyClick(Qt.Key_Space)
            compare(root.iconClicks, 1)

            // Tab to textBtn
            keyClick(Qt.Key_Tab)
            verify(textBtn.activeFocus)
            keyClick(Qt.Key_Return)
            compare(root.buttonClicks, 1)

            // Tab to seekSlider and adjust via Right/Left
            keyClick(Qt.Key_Tab)
            verify(seekSlider.activeFocus)
            keyClick(Qt.Key_Right)
            compare(seekSlider.value, 30)
            keyClick(Qt.Key_Left)
            compare(seekSlider.value, 20)

            // Tab to volSlider
            keyClick(Qt.Key_Tab)
            verify(volSlider.activeFocus)
            keyClick(Qt.Key_Right)
            verify(volSlider.value > 0.55)

            // Tab to toggleCtrl and toggle via Space
            keyClick(Qt.Key_Tab)
            verify(toggleCtrl.activeFocus)
            keyClick(Qt.Key_Space)
            verify(toggleCtrl.checked)

            // Tab skips disabledBtn and lands on listRow
            keyClick(Qt.Key_Tab)
            verify(!disabledBtn.activeFocus)
            verify(listRow.activeFocus)
            keyClick(Qt.Key_Return)
            compare(root.listRowActivations, 1)
        }

        function test_menu_tooltip_toast_and_dialog_keyboard() {
            root.menuTriggers = 0
            root.dialogAccepts = 0
            root.dialogRejects = 0
            root.toastDismissals = 0

            menu.showMenu()
            verify(menu.open)
            verify(menuItem1.activeFocus)
            keyClick(Qt.Key_Down)
            verify(menuItem2.activeFocus)
            keyClick(Qt.Key_Return)
            compare(root.menuTriggers, 10)
            keyClick(Qt.Key_Escape)
            verify(!menu.open)

            toast.show("Hello")
            verify(toast.visible)
            toast.hide()
            verify(!toast.visible)
            compare(root.toastDismissals, 1)

            dialog.openDialog()
            verify(dialog.open)
            keyClick(Qt.Key_Escape)
            verify(!dialog.open)
            compare(root.dialogRejects, 1)

            dialog.openDialog()
            keyClick(Qt.Key_Return)
            verify(!dialog.open)
            compare(root.dialogAccepts, 1)
        }

        function test_missing_accessible_name_warns() {
            ignoreWarning("AuroraButton: missing required accessibleName")
            var obj = Qt.createQmlObject(
                'import QtQuick; import Aurora.Ui 1.0; AuroraButton {}',
                root, "missingNameTest")
            verify(obj !== null)
            obj.destroy()
        }

        function test_pointer_click_vs_keyboard_focus() {
            mouseClick(textBtn)
            verify(!textBtn.keyboardFocus)
            mouseClick(iconBtn)
            verify(!iconBtn.keyboardFocus)
            textBtn.forceActiveFocus()
            verify(textBtn.activeFocus)
            verify(textBtn.keyboardFocus)
        }
    }
}
