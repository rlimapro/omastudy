import QtQuick
import QtQuick.Layouts

// A new achievement, the way a game says so: a card that rises in the corner
// with the medal, stays a few seconds and slips away; several come one after
// the other. Only while the window is in front, so none is missed.
Item {
    id: toast
    property var queue: []
    property var item: null
    readonly property bool shown: item !== null && !leaving
    property bool leaving: false
    readonly property color hue: medalLoader.item ? medalLoader.item.hue : roles.accent
    width: Ui.px(360)
    height: Ui.px(92)
    visible: item !== null

    function push(list) {
        queue = queue.concat(list)
        next()
    }
    function next() {
        if (item !== null || queue.length === 0 || !Window.window || !Window.window.active)
            return
        item = queue[0]
        queue = queue.slice(1)
        leaving = false
        stay.restart()
    }
    function dismiss() {
        if (item === null || leaving)
            return
        leaving = true
        gone.restart()
    }
    Connections { target: toast.Window.window; function onActiveChanged() { toast.next() } }
    Timer { id: stay; interval: 5500; onTriggered: if (hover.hovered) restart(); else toast.dismiss() }
    Timer { id: gone; interval: 200; onTriggered: { toast.item = null; toast.leaving = false; toast.next() } }

    Rectangle {
        id: card
        width: parent.width
        height: parent.height
        y: toast.shown ? 0 : Ui.px(24)
        opacity: toast.shown ? 1 : 0
        scale: toast.shown ? 1 : .97
        Behavior on y { NumberAnimation { duration: toast.leaving ? 160 : 280; easing.type: Easing.OutCubic } }
        Behavior on opacity { NumberAnimation { duration: toast.leaving ? 160 : 220; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
        radius: Ui.radius
        color: Ui.raised
        border.width: 1
        border.color: Qt.alpha(toast.hue, .45)
        Accessible.role: Accessible.AlertMessage
        Accessible.name: toast.item ? qsTr("Achievement unlocked: %1").arg(toast.item.title) : ""
        // A sheen of the medal's colour from the left.
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.alpha(toast.hue, .16) }
                GradientStop { position: .6; color: "transparent" }
            }
        }
        HoverHandler { id: hover }
        TapHandler { onTapped: toast.dismiss() }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Ui.px(16)
            anchors.rightMargin: Ui.px(18)
            spacing: Ui.px(14)
            // Just the medal of the badge, its title cut away.
            Item {
                Layout.preferredWidth: Ui.px(58)
                Layout.preferredHeight: Ui.px(66)
                clip: true
                // Made only with an achievement to show.
                Loader {
                    id: medalLoader
                    active: toast.item !== null
                    anchors.horizontalCenter: parent.horizontalCenter
                    scale: toast.shown ? 1 : .6
                    Behavior on scale { NumberAnimation { duration: 420; easing.type: Easing.OutBack } }
                    sourceComponent: Badge { item: toast.item; enabled: false }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Ui.px(2)
                AppText { text: qsTr("Achievement unlocked").toUpperCase(); font.pixelSize: Ui.caption; font.weight: Font.DemiBold; font.letterSpacing: 1; color: toast.hue }
                AppText { Layout.fillWidth: true; text: toast.item ? toast.item.title : ""; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1; elide: Text.ElideRight }
                AppText { Layout.fillWidth: true; text: toast.item ? toast.item.text : ""; muted: true; small: true; maximumLineCount: 2; wrapMode: Text.Wrap; elide: Text.ElideRight }
            }
        }
    }
}
