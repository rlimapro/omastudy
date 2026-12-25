import QtQuick
import QtQuick.Layouts

// Every achievement, by group: medals with a short title; what each asks for
// opens on hover or a click.
Panel {
    id: panel
    readonly property var all: backend.progress.achievements || []
    readonly property var groups: [
        { key: "streak", name: qsTr("Consistency") }, { key: "questions", name: qsTr("Questions") }, { key: "method", name: qsTr("Method") },
        { key: "review", name: qsTr("Reviews") }, { key: "syllabus", name: qsTr("Syllabus") }, { key: "routine", name: qsTr("Routine") },
        { key: "mock", name: qsTr("Mock exams") }, { key: "secret", name: qsTr("Hidden") }]
    title: qsTr("Achievements")
    subtitle: qsTr("%1 earned. Hover or click a medal to see what it asks for.").arg(backend.progress.achieved || "")
    width: Math.min(Ui.px(780), parent.width - 32)

    Repeater {
        model: panel.groups
        delegate: ColumnLayout {
            id: group
            required property var modelData
            readonly property var items: panel.all.filter(a => a.group === modelData.key)
            readonly property int earned: items.filter(a => a.earned).length
            visible: items.length > 0
            Layout.fillWidth: true
            Layout.rightMargin: Ui.px(14)
            spacing: Ui.px(10)
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(6)
                AppText { text: group.modelData.name.toUpperCase(); small: true; font.weight: Font.DemiBold; font.letterSpacing: 1; muted: true }
                Rectangle { Layout.fillWidth: true; Layout.alignment: Qt.AlignVCenter; implicitHeight: 1; color: Ui.line }
                AppText { text: group.earned + "/" + group.items.length; small: true; muted: true }
            }
            Flow {
                Layout.fillWidth: true
                spacing: Ui.px(4)
                Repeater {
                    model: group.items
                    delegate: Badge { required property var modelData; item: modelData }
                }
            }
        }
    }
    buttons: [AppButton { primary: true; text: qsTr("Close"); key: "Esc"; onClicked: panel.close() }]
}
