import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property var day: ({})
    readonly property int minutes: Ui.minutes(field.text)
    title: day.title || ""
    subtitle: qsTr("How long can you study on this day? 0 is a day off.")
    firstFocus: field
    function openFor(date) {
        day = backend.dayHours(date)
        field.text = Ui.hours(day.minutes)
        open()
        field.selectAll()
    }
    onAccepted: if (minutes >= 0) { close(); backend.setDayMinutes(day.date, minutes) }

    RowLayout {
        spacing: Ui.px(12)
        AppField { id: field; objectName: "dayHours"; implicitWidth: Ui.px(90); wrong: panel.minutes < 0 }
        AppText { text: panel.minutes < 0 ? qsTr("like 2h30 or 150") : panel.opened ? backend.focusText(panel.minutes) : ""; muted: true; Layout.fillWidth: true }
    }
    buttons: [
        AppButton { primary: true; text: qsTr("Apply"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { visible: panel.day.own || false; text: qsTr("Back to the routine, %1").arg(Ui.hours(panel.day.usual || 0)); onClicked: { panel.close(); backend.setDayMinutes(panel.day.date, -1) } }
    ]
}
