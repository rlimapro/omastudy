import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One achievement, as a medal: a body in the colour of its group, a rim in
// the metal of its tier, and the emblem cut by its own bounds so every glyph
// sits in the middle. Faded until earned; what it asks for, and when it came,
// open on hover or a click.
T.AbstractButton {
    id: badge
    required property var item
    readonly property bool earned: item.earned || false
    readonly property bool secret: item.hidden || false
    readonly property int tier: item.tier || 1
    readonly property color hue: ({ streak: "#ff9632", questions: roles.kindQuestions, review: roles.kindReview, syllabus: roles.kindTheory,
                                    routine: roles.accent, mock: roles.kindMock, method: roles.success, secret: "#b48ead" })[item.group] || roles.accent
    readonly property color metal: tier >= 3 ? "#f2c14e" : tier === 2 ? "#c9d1d9" : "#d08b5b"
    readonly property real medal: Ui.px(58)
    implicitWidth: Ui.px(96)
    // Room for a title of two lines whatever the title, so the rows line up.
    implicitHeight: medal + Ui.px(18) + Math.ceil(2 * metrics.lineSpacing)
    FontMetrics { id: metrics; font: titleText.font }
    Accessible.name: secret ? qsTr("Hidden achievement") : item.title + (earned ? ", " + qsTr("earned") : "")
    hoverEnabled: true
    activeFocusOnTab: true

    property bool pinned: false
    onClicked: { pinned = !pinned; pinned ? card.open() : card.close() }
    onHoveredChanged: hovered ? card.open() : linger.restart()
    Timer { id: linger; interval: 150; onTriggered: if (!badge.pinned && !badge.hovered) card.close() }

    Item {
        id: art
        anchors.horizontalCenter: parent.horizontalCenter
        y: Ui.px(4)
        width: badge.medal
        height: badge.medal
        scale: badge.hovered || badge.activeFocus ? 1.07 : 1
        Behavior on scale { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }

        // A soft halo around what was earned.
        Rectangle {
            visible: badge.earned
            anchors.centerIn: parent
            width: parent.width + Ui.px(10)
            height: width
            radius: width / 2
            color: Qt.alpha(badge.hue, badge.hovered ? .22 : .12)
        }
        // The body, lit from above.
        Rectangle {
            id: body
            anchors.fill: parent
            radius: width / 2
            gradient: Gradient {
                GradientStop { position: 0; color: badge.earned ? Qt.lighter(badge.hue, 1.25) : Qt.alpha(roles.text, .11) }
                GradientStop { position: 1; color: badge.earned ? Qt.darker(badge.hue, 1.55) : Qt.alpha(roles.text, .04) }
            }
            border.width: badge.earned ? Ui.px(2.5) : 1
            border.color: badge.earned ? badge.metal : Qt.alpha(roles.text, badge.hovered ? .22 : .12)
        }
        // An inner ring, as on a coin.
        Rectangle {
            anchors.centerIn: parent
            width: parent.width - Ui.px(12)
            height: width
            radius: width / 2
            color: "transparent"
            border.width: 1
            border.color: badge.earned ? Qt.alpha("#ffffff", .3) : Qt.alpha(roles.text, .07)
        }
        // A gleam on the top.
        Rectangle {
            visible: badge.earned
            anchors.horizontalCenter: parent.horizontalCenter
            y: Ui.px(7)
            width: parent.width * .55
            height: parent.height * .22
            radius: height / 2
            color: Qt.alpha("#ffffff", .13)
        }
        // The emblem, centred by the ink it draws rather than by the font's box.
        Text {
            id: glyph
            readonly property string sign: badge.secret ? "?" : G[badge.item.icon] || G.trophy
            text: sign
            font.family: badge.secret ? Ui.family : Ui.icons
            font.pixelSize: Ui.px(badge.secret ? 24 : 26)
            font.weight: badge.secret ? Font.Bold : Font.Normal
            textFormat: Text.PlainText
            color: badge.earned ? "#ffffff" : roles.textMuted
            opacity: badge.earned ? .96 : .5
            x: Math.round(art.width / 2 - (ink.tightBoundingRect.x + ink.tightBoundingRect.width / 2))
            y: Math.round(art.height / 2 - (ink.tightBoundingRect.y + ink.tightBoundingRect.height / 2) - inkMetrics.ascent)
            TextMetrics { id: ink; font: glyph.font; text: glyph.sign }
            FontMetrics { id: inkMetrics; font: glyph.font }
        }
        // Its tier, as pips on the rim.
        Row {
            visible: badge.earned
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: -Ui.px(3)
            spacing: Ui.px(3)
            Repeater {
                model: badge.tier
                Rectangle {
                    width: Ui.px(7)
                    height: width
                    radius: width / 2
                    color: badge.metal
                    border.width: 1
                    border.color: Qt.darker(badge.metal, 1.6)
                }
            }
        }
    }
    AppText {
        id: titleText
        anchors.top: art.bottom
        anchors.topMargin: Ui.px(12)
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: badge.secret ? "???" : badge.item.title
        small: true
        font.weight: badge.earned ? Font.DemiBold : Font.Normal
        muted: !badge.earned
        opacity: badge.earned ? 1 : .7
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }

    T.Popup {
        id: card
        readonly property real room: Ui.px(240)
        x: Math.round(badge.width / 2 - width / 2)
        y: badge.height + Ui.px(4)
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
                color: badge.hue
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
                    Rectangle { width: parent.width * (badge.item.share || 0); height: parent.height; radius: height / 2; color: badge.hue }
                }
            }
        }
    }
}
