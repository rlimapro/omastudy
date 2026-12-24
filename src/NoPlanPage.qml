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

            Rectangle {
                implicitWidth: Ui.px(56)
                implicitHeight: Ui.px(56)
                radius: Ui.radius
                color: Qt.alpha(roles.accent, .12)
                Icon { anchors.centerIn: parent; glyph: ({ today: G.today, trail: G.schedule, syllabus: G.syllabus, progress: G.progress, notebook: G.notebook })[page.place] || G.info; color: roles.accent; size: Ui.title }
            }
            AppText { Layout.topMargin: Ui.px(6); text: page.said[0].toUpperCase(); color: roles.accent; font.pixelSize: Ui.caption; font.weight: Font.DemiBold; font.letterSpacing: Ui.px(1.2) }
            AppText {
                Layout.fillWidth: true
                text: qsTr("There is no plan yet")
                font.family: Ui.displayFamily
                font.pixelSize: Math.round(Ui.title * 1.2)
                font.weight: Font.DemiBold
                font.letterSpacing: -0.5
                wrapMode: Text.Wrap
            }
            AppText { Layout.fillWidth: true; text: page.said[1]; muted: true; font.pixelSize: Ui.base + 1; wrapMode: Text.Wrap }
            // A notice being read, or waiting to be checked: the way back to it.
            Card {
                visible: page.app.reading
                Layout.topMargin: Ui.px(4)
                padding: Ui.px(18)
                accented: true
                spacing: Ui.px(12)
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(12)
                    Icon { glyph: importer.step === "failed" ? G.alert : G.pdf; color: importer.step === "failed" ? roles.warning : roles.accent; size: Ui.heading }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(2)
                        AppText {
                            Layout.fillWidth: true
                            text: importer.busy ? qsTr("Claude is reading the notice") : importer.step === "role" ? qsTr("The notice is read: choose your role")
                                  : importer.step === "draft" ? qsTr("The notice is read: check its syllabus") : qsTr("The notice couldn't be read")
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                        }
                        AppText { Layout.fillWidth: true; text: importer.view.file || ""; muted: true; small: true; elide: Text.ElideMiddle }
                    }
                }
                Loading { visible: importer.busy; Layout.fillWidth: true; running: importer.busy; kind: ""; guess: importer.step === "reading" ? 240 : 60; name: "" }
                AppButton { objectName: "backToImport"; primary: true; glyph: G.chevronRight; key: "Enter"; text: importer.busy ? qsTr("See the reading") : qsTr("Continue"); onClicked: page.enter() }
            }
            Card {
                visible: !page.app.reading
                Layout.topMargin: Ui.px(4)
                padding: Ui.px(18)
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(12)
                    Icon { Layout.alignment: Qt.AlignTop; glyph: G.info; color: roles.textMuted; size: Ui.base + 2 }
                    AppText {
                        Layout.fillWidth: true
                        text: qsTr("Import the exam notice and Claude reads its syllabus, or write the plan yourself. Meanwhile the materials can be read, ready for the plan.")
                        muted: true
                        small: true
                        wrapMode: Text.Wrap
                    }
                }
            }
            Flow {
                visible: !page.app.reading
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(8)
                spacing: Ui.px(10)
                AppButton { objectName: "importNotice"; primary: true; glyph: G.pdf; key: "Enter"; text: qsTr("Import the notice"); onClicked: page.enter() }
                AppButton { objectName: "writePlan"; glyph: G.edit; text: qsTr("Write the plan"); onClicked: page.app.writePlan() }
                AppButton { objectName: "readMaterials"; quiet: true; glyph: G.materials; text: qsTr("Read the materials"); key: "6"; onClicked: page.app.openMaterialsPage() }
            }
        }
    }
}
