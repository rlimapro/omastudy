import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A screen of the plan, before there is one: what it will show, and the ways
// to make the plan. The materials can be read meanwhile.
Item {
    id: page
    property var app
    property string place   // the screen asked for: today, trail, syllabus...

    readonly property var says: ({
        today: [qsTr("Today"), qsTr("Each day's theory, questions and reviews show up here, once there is a plan.")],
        trail: [qsTr("Schedule"), qsTr("The days ahead, subject by subject, show up here once there is a plan.")],
        syllabus: [qsTr("Syllabus"), qsTr("The subjects and topics of the exam show up here, once you import its notice or write them.")],
        progress: [qsTr("Progress"), qsTr("Your hours, questions and mocks show up here, once there is a plan to count them against.")],
        notebook: [qsTr("Notebook"), qsTr("Notes and flashcards go with the topics of a plan; they show up here once there is one.")]
    })
    readonly property var said: says[place] || [qsTr("No plan yet"), qsTr("This screen needs a plan.")]

    function enter() { app.push("import") }

    Flickable {
        id: scroll
        anchors.fill: parent
        contentHeight: Math.max(height, column.implicitHeight + 2 * Ui.margin)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        ColumnLayout {
            id: column
            anchors.centerIn: parent
            width: Math.min(scroll.width - 2 * Ui.margin, Ui.px(540))
            spacing: Ui.px(16)

            AppText { text: page.said[0]; muted: true; font.bold: true }
            AppText {
                Layout.fillWidth: true
                text: qsTr("There is no plan yet")
                font.pixelSize: Math.round(Ui.title * 1.2)
                font.bold: true
                wrapMode: Text.Wrap
            }
            AppText { Layout.fillWidth: true; text: page.said[1]; muted: true; wrapMode: Text.Wrap }
            AppText {
                Layout.fillWidth: true
                text: qsTr("Import the exam notice and Claude reads its syllabus, or write the plan yourself. Meanwhile the materials can be read, ready for the plan.")
                muted: true
                wrapMode: Text.Wrap
            }
            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(8)
                spacing: Ui.px(10)
                AppButton { objectName: "importNotice"; primary: true; key: "Enter"; text: qsTr("Import the notice"); onClicked: page.enter() }
                AppButton { objectName: "writePlan"; text: qsTr("Write the plan"); onClicked: page.app.makePlan() }
                AppButton { objectName: "readMaterials"; text: qsTr("Read the materials"); key: "6"; onClicked: page.app.openMaterialsPage() }
            }
        }
    }
}
