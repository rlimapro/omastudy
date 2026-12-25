import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One achievement: an emblem and a short title. Faded until earned; what it
// asks for, and when it came, open on hover or a click.
T.AbstractButton {
    id: badge
    required property var item
    readonly property bool earned: item.earned || false
    readonly property bool secret: item.hidden || false
    implicitWidth: Ui.px(92)
    // Room for a title of two lines whatever the title, so the rows line up.
    implicitHeight: Ui.px(54) + Ui.px(8) + Math.ceil(2 * metrics.lineSpacing) + Ui.px(4)
    FontMetrics { id: metrics; font: titleText.font }
    Accessible.name: secret ? qsTr("Hidden achievement") : item.title + (earned ? ", " + qsTr("earned") : "")
    hoverEnabled: true
    activeFocusOnTab: true

    property bool pinned: false
    onClicked: { pinned = !pinned; pinned ? card.open() : card.close() }
    onHoveredChanged: hovered ? card.open() : linger.restart()
    Timer { id: linger; interval: 150; onTriggered: if (!badge.pinned && !badge.hovered) card.close() }

    Column {
        id: column
        width: parent.width
        spacing: Ui.px(8)
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Ui.px(54)
            height: width
            radius: width / 2
            color: badge.earned ? Qt.alpha(roles.accent, .16) : Qt.alpha(roles.text, .05)
            border.width: badge.earned ? 1.5 : 1
            border.color: badge.earned ? Qt.alpha(roles.accent, .7) : Qt.alpha(roles.text, badge.hovered ? .25 : .12)
            scale: badge.hovered ? 1.06 : 1
            Behavior on scale { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
            Icon {
                visible: !badge.secret
                anchors.centerIn: parent
                glyph: G[badge.item.icon] || G.trophy
                size: Ui.px(24)
                color: badge.earned ? roles.accent : roles.textMuted
                opacity: badge.earned ? 1 : .55
            }
            AppText {
                visible: badge.secret
                anchors.centerIn: parent
                text: "?"
                font.weight: Font.Bold
                font.pixelSize: Ui.px(20)
                muted: true
            }
        }
        AppText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            id: titleText
            text: badge.secret ? "???" : badge.item.title
            small: true
            font.weight: badge.earned ? Font.DemiBold : Font.Normal
            muted: !badge.earned
            opacity: badge.earned ? 1 : .7
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }

    T.Popup {
        id: card
        readonly property real room: Ui.px(240)
        x: Math.round(badge.width / 2 - width / 2)
        y: badge.height + Ui.px(6)
        width: room
        implicitHeight: info.implicitHeight + topPadding + bottomPadding
        padding: Ui.px(14)
        margins: Ui.px(8)
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        onClosed: badge.pinned = false
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Ui.fast; easing.type: Easing.OutCubic } }
        background: Rectangle {
            color: Qt.tint(roles.background, Qt.alpha(roles.text, .07))
            border.color: Ui.lineStrong
            radius: Ui.radius - 2
        }
        contentItem: ColumnLayout {
            id: info
            spacing: Ui.px(6)
            AppText { Layout.fillWidth: true; text: badge.secret ? qsTr("Hidden achievement") : badge.item.title; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; text: badge.secret ? qsTr("It shows what it is once you earn it.") : badge.item.text; small: true; muted: true; wrapMode: Text.Wrap }
            AppText {
                visible: badge.earned
                Layout.fillWidth: true
                text: (badge.item.date || "") !== "" ? qsTr("Earned on %1").arg(badge.item.date) : qsTr("Earned")
                small: true
                color: roles.accent
            }
            ColumnLayout {
                visible: !badge.earned && (badge.item.progress || "") !== ""
                Layout.fillWidth: true
                spacing: Ui.px(4)
                AppText { text: badge.item.progress || ""; small: true; muted: true }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: Ui.px(4)
                    radius: height / 2
                    color: Qt.alpha(roles.text, .08)
                    Rectangle { width: parent.width * (badge.item.share || 0); height: parent.height; radius: height / 2; color: roles.accent }
                }
            }
        }
    }
}
