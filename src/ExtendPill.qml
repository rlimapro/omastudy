import QtQuick
import QtQuick.Layouts

// More time for the focus under way, five minutes a click: a small capsule
// under the clock. Once minutes are added it shows how many, with a step back.
Rectangle {
    id: pill
    property var app
    readonly property var timer: backend.timer
    readonly property int added: timer.addedMin
    readonly property bool reopens: timer.extendable && timer.phase !== "focus"
    visible: timer.extendable
    implicitHeight: Ui.px(30)
    implicitWidth: row.implicitWidth + Ui.px(6)
    radius: height / 2
    color: added > 0 ? Qt.alpha(roles.accent, .14) : Qt.alpha(roles.text, .05)
    border.width: 1
    border.color: added > 0 ? Qt.alpha(roles.accent, .35) : Ui.line
    Behavior on color { ColorAnimation { duration: Ui.fast } }
    Behavior on implicitWidth { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }

    component Step: Rectangle {
        id: step
        property string glyph
        property string tip
        signal hit(bool back)
        implicitWidth: Ui.px(24)
        implicitHeight: Ui.px(24)
        radius: width / 2
        color: area.containsMouse ? Qt.alpha(roles.text, .1) : "transparent"
        scale: area.pressed ? .92 : 1
        Behavior on scale { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
        Icon { anchors.centerIn: parent; glyph: step.glyph; size: Ui.base; color: pill.added > 0 ? roles.accent : roles.text }
        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: m => step.hit(m.button === Qt.RightButton)
        }
        Accessible.role: Accessible.Button
        Accessible.name: tip
    }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: Ui.px(2)
        Step {
            visible: pill.added > 0
            glyph: G.minus
            tip: qsTr("5 min less")
            onHit: pill.app.extend(-5)
        }
        AppText {
            Layout.leftMargin: Ui.px(pill.added > 0 ? 4 : 10)
            Layout.rightMargin: Ui.px(2)
            text: pill.added > 0 ? qsTr("+%1 min").arg(pill.added) : pill.reopens ? qsTr("5 more min") : qsTr("+5 min")
            color: pill.added > 0 ? roles.accent : roles.textMuted
            small: true
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
        }
        Step {
            glyph: G.plus
            tip: qsTr("5 min more")
            onHit: back => pill.app.extend(back ? -5 : 5)
        }
    }
    // The whole capsule adds, when there is nothing to take back yet.
    MouseArea {
        visible: pill.added === 0
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: pill.app.extend(5)
    }
}
