import QtQuick

// A short label in a tinted pill, with an icon, and a "?" when there is more
// to say than fits in it.
Rectangle {
    id: pill
    property string glyph
    property string text
    property color ink: roles.textMuted
    property string help
    implicitWidth: row.implicitWidth + Ui.px(20)
    implicitHeight: Ui.px(28)
    radius: height / 2
    color: Qt.alpha(ink, .13)
    border.color: Qt.alpha(ink, .28)
    Row {
        id: row
        anchors.centerIn: parent
        spacing: Ui.px(6)
        Icon { visible: pill.glyph !== ""; anchors.verticalCenter: parent.verticalCenter; glyph: pill.glyph; size: Ui.small; color: pill.ink }
        AppText { anchors.verticalCenter: parent.verticalCenter; text: pill.text; font.pixelSize: Ui.caption + 1; font.weight: Font.DemiBold; color: pill.ink }
        HelpTip { visible: pill.help !== ""; anchors.verticalCenter: parent.verticalCenter; implicitWidth: Ui.px(16); implicitHeight: Ui.px(16); title: pill.text; body: pill.help }
    }
}
