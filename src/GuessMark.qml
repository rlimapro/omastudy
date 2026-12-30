import QtQuick
import QtQuick.Controls

// A subject outside the last notice: a target for a bet, planned as any
// other, a softer trend mark for one only likely to come. Nothing otherwise.
Item {
    id: mark
    property string kind          // "bet", "high", "medium", "low" or ""
    property bool compact: false  // the icon alone, the name in the tooltip
    readonly property bool bet: kind === "bet"
    readonly property color ink: bet ? roles.accent : roles.textMuted
    readonly property string name: bet ? qsTr("Bet") : kind === "high" ? qsTr("Likely · high")
                                   : kind === "low" ? qsTr("Likely · low") : qsTr("Likely · medium")
    visible: kind !== ""
    implicitWidth: visible ? row.implicitWidth + (compact ? 0 : Ui.px(16)) : 0
    implicitHeight: visible ? row.implicitHeight + (compact ? 0 : Ui.px(6)) : 0
    Accessible.role: Accessible.StaticText
    Accessible.name: name

    Rectangle {
        visible: !mark.compact
        anchors.fill: parent
        radius: height / 2
        color: Qt.alpha(mark.ink, mark.bet ? .16 : .10)
        border.width: mark.bet ? 0 : 1
        border.color: Qt.alpha(mark.ink, .35)
    }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: Ui.px(5)
        Icon { anchors.verticalCenter: parent.verticalCenter; glyph: mark.bet ? G.target : G.trend; size: Ui.small; color: mark.ink }
        AppText {
            visible: !mark.compact
            anchors.verticalCenter: parent.verticalCenter
            text: mark.name
            color: mark.ink
            small: true
            font.weight: Font.DemiBold
        }
    }
    HoverHandler { id: hover; enabled: mark.compact }
    ToolTip.visible: compact && hover.hovered
    ToolTip.text: name
    ToolTip.delay: 300
}
