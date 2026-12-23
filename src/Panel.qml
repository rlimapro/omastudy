import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// A dialog: Enter confirms from anywhere in it, Escape closes it.
T.Popup {
    id: panel
    property string title
    property string subtitle
    property bool enterAccepts: true
    property bool multiline: false  // Enter is a new line; Ctrl+Enter confirms
    property list<Item> buttons
    property Item firstFocus: null
    default property alias body: column.data
    property bool second: false     // Ctrl+Enter does something else than Enter
    signal accepted()
    signal acceptedSecond()

    parent: T.Overlay.overlay
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(Ui.px(560), parent.width - 32)
    height: Math.min(implicitHeight, parent.height - 32)
    implicitHeight: content.implicitHeight + topPadding + bottomPadding
    padding: Ui.px(28)
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape
    onOpened: (firstFocus || content).forceActiveFocus(Qt.TabFocusReason)

    readonly property Item focused: opened ? content.Window.activeFocusItem : null
    readonly property bool onButton: focused instanceof T.AbstractButton && !(focused instanceof T.CheckBox)

    T.Overlay.modal: Rectangle { color: Qt.alpha(Ui.sunken, .72) }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Ui.fast + 60; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: .97; to: 1; duration: Ui.fast + 60; easing.type: Easing.OutCubic }
    }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Ui.fast; easing.type: Easing.OutCubic } }
    background: Rectangle {
        color: Qt.tint(roles.background, Qt.alpha(roles.text, .06))
        border.color: Ui.lineStrong
        radius: Ui.panelRadius
    }
    contentItem: FocusScope {
        id: content
        implicitHeight: head.implicitHeight + column.implicitHeight + foot.implicitHeight + Ui.px(18) * (foot.visible ? 2 : 1)
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Shortcut { sequence: "Return"; enabled: panel.opened && panel.enterAccepts && !panel.multiline && !panel.onButton; onActivated: panel.accepted() }
        Shortcut { sequence: "Enter"; enabled: panel.opened && panel.enterAccepts && !panel.multiline && !panel.onButton; onActivated: panel.accepted() }
        Shortcut { sequence: "Ctrl+Return"; enabled: panel.opened && panel.enterAccepts; onActivated: panel.second ? panel.acceptedSecond() : panel.accepted() }
        Shortcut { sequence: "Ctrl+Enter"; enabled: panel.opened && panel.enterAccepts; onActivated: panel.second ? panel.acceptedSecond() : panel.accepted() }

        Column {
            id: head
            width: parent.width
            spacing: Ui.px(3)
            AppText { width: parent.width; text: panel.title; font.family: Ui.displayFamily; font.weight: Font.DemiBold; font.pixelSize: Ui.heading + 2; wrapMode: Text.Wrap }
            AppText { width: parent.width; visible: text !== ""; text: panel.subtitle; muted: true; wrapMode: Text.Wrap }
        }
        Flickable {
            id: scroll
            anchors.top: head.bottom
            anchors.topMargin: Ui.px(18)
            anchors.bottom: foot.visible ? foot.top : parent.bottom
            anchors.bottomMargin: foot.visible ? Ui.px(18) : 0
            width: parent.width
            contentHeight: column.implicitHeight
            clip: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            T.ScrollBar.vertical: ScrollMark {}
            ColumnLayout {
                id: column
                width: scroll.width
                spacing: Ui.px(14)
            }
        }
        Flow {
            id: foot
            anchors.bottom: parent.bottom
            width: parent.width
            spacing: Ui.px(10)
            visible: panel.buttons.length > 0
            data: panel.buttons
        }
    }
}
