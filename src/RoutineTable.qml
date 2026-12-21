import QtQuick
import QtQuick.Layouts

// Hours, start and kind of each weekday.
ColumnLayout {
    id: table
    spacing: Ui.px(8)
    Repeater {
        model: 7
        delegate: GridLayout {
            id: line
            required property int index
            readonly property int minutes: backend.settings["minutes" + index]
            readonly property string kind: backend.settings["kind" + index]
            Layout.fillWidth: true
            columns: Ui.narrow ? 1 : 2
            columnSpacing: Ui.px(14)
            RowLayout {
                spacing: Ui.px(10)
                AppText { text: { backend.settings; translator.language; return backend.dayName(line.index) } Layout.preferredWidth: Ui.px(112) }
                AppField {
                    id: hours
                    objectName: "hours" + line.index
                    implicitWidth: Ui.px(70)
                    text: Ui.hours(line.minutes)
                    enabled: line.kind !== "off"
                    wrong: Ui.minutes(text) < 0
                    Accessible.name: qsTr("Hours")
                    onEditingFinished: {
                        const m = Ui.minutes(text)
                        if (m >= 0)
                            backend.set("minutes" + line.index, m)
                        text = Qt.binding(() => Ui.hours(line.minutes))
                    }
                }
                AppText { text: qsTr("at"); muted: true }
                AppField {
                    implicitWidth: Ui.px(62)
                    text: backend.settings["start" + line.index]
                    enabled: line.kind !== "off"
                    Accessible.name: qsTr("Starting time")
                    onEditingFinished: {
                        const m = Ui.minutes(text.includes(":") || text.includes("h") ? text : text + "h")
                        if (m >= 0 && m < 1440)
                            backend.set("start" + line.index, Ui.hours(m).replace("h", ":").padStart(5, "0"))
                        text = Qt.binding(() => backend.settings["start" + line.index])
                    }
                }
            }
            RowLayout {
                spacing: Ui.px(10)
                Choice {
                    label: qsTr("Kind of day")
                    options: [{ value: "normal", text: qsTr("Normal") }, { value: "mock", text: qsTr("Mock") }, { value: "light", text: qsTr("Light") }, { value: "off", text: qsTr("Off") }]
                    value: line.kind
                    onPicked: v => backend.set("kind" + line.index, v)
                }
                AppText { visible: !Ui.narrow; Layout.fillWidth: true; text: { backend.settings; translator.language; return line.kind === "off" ? "" : qsTr("%Ln focuses", "", backend.focusesIn(line.minutes)) } muted: true; small: true }
            }
        }
    }
    AppText { Layout.fillWidth: true; text: qsTr("A mock day holds the mock exam when one is due, and is a normal day otherwise. A light day only has reviews. A day off doesn't break your streak."); muted: true; small: true; wrapMode: Text.Wrap }
}
