import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T

// A month to pick a day from, under a calendar button beside a date field.
T.AbstractButton {
    id: picker
    property string iso               // the day shown, or empty
    property string least             // no day before it, ISO; empty for none
    signal picked(string iso)
    implicitWidth: Ui.px(38)
    implicitHeight: Ui.px(38)
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    Accessible.name: qsTr("Pick on a calendar")
    onClicked: {
        const day = iso ? new Date(iso + "T12:00:00") : new Date()
        month.year = day.getFullYear()
        month.month = day.getMonth()
        popup.open()
    }
    background: Rectangle { radius: Ui.corner + 2; color: picker.hovered || popup.opened ? Ui.hover : Ui.sunken; border.color: popup.opened ? roles.accent : Ui.line }
    contentItem: Item { Icon { anchors.centerIn: parent; glyph: G.calendar; size: Ui.base; color: popup.opened ? roles.accent : roles.textMuted } }

    function isoOf(date) { return Qt.formatDate(date, "yyyy-MM-dd") }

    T.Popup {
        id: popup
        y: picker.height + Ui.px(6)
        x: Math.min(0, picker.width - width)
        padding: Ui.px(14)
        implicitWidth: Ui.px(300)
        implicitHeight: content.implicitHeight + topPadding + bottomPadding
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Ui.fast; easing.type: Easing.OutCubic } }
        background: Rectangle { color: Qt.tint(roles.background, Qt.alpha(roles.text, .07)); border.color: Ui.lineStrong; radius: Ui.radius }
        contentItem: Column {
            id: content
            spacing: Ui.px(8)
            Item {
                width: parent.width
                height: Ui.px(32)
                AppButton { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; quiet: true; glyph: G.chevronLeft; onClicked: month.step(-1) }
                AppText {
                    anchors.centerIn: parent
                    text: { const t = Qt.locale().standaloneMonthName(month.month) + " " + month.year; return t.charAt(0).toUpperCase() + t.slice(1) }
                    font.weight: Font.DemiBold
                }
                AppButton { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; quiet: true; glyph: G.chevronRight; onClicked: month.step(1) }
            }
            DayOfWeekRow {
                width: parent.width
                locale: Qt.locale()
                delegate: AppText { required property string shortName; text: shortName.charAt(0).toUpperCase(); horizontalAlignment: Text.AlignHCenter; muted: true; font.pixelSize: Ui.caption }
            }
            MonthGrid {
                id: month
                width: parent.width
                // Six weeks always: the grid gets no height from its cells.
                height: 6 * Ui.px(34) + 5 * spacing
                locale: Qt.locale()
                function step(by) {
                    const m = month.month + by
                    month.year += Math.floor(m / 12)
                    month.month = (m % 12 + 12) % 12
                }
                delegate: Rectangle {
                    id: cell
                    required property var model
                    readonly property string iso: picker.isoOf(model.date)
                    readonly property bool chosen: iso === picker.iso
                    readonly property bool blocked: picker.least !== "" && iso < picker.least
                    implicitWidth: Ui.px(34)
                    implicitHeight: Ui.px(34)
                    radius: height / 2
                    opacity: model.month === month.month ? (blocked ? .3 : 1) : .3
                    color: chosen ? roles.accent : cellHover.hovered && !blocked ? Ui.hover : "transparent"
                    border.width: model.today && !chosen ? 1 : 0
                    border.color: Qt.alpha(roles.accent, .7)
                    HoverHandler { id: cellHover; cursorShape: cell.blocked ? Qt.ArrowCursor : Qt.PointingHandCursor }
                    TapHandler { enabled: !cell.blocked; onTapped: { popup.close(); picker.picked(cell.iso) } }
                    AppText { anchors.centerIn: parent; text: cell.model.day; small: true; color: cell.chosen ? roles.onAccent : roles.text; font.weight: cell.chosen || cell.model.today ? Font.DemiBold : Font.Normal }
                }
            }
        }
    }
}
