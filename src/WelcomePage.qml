import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Templates as T

// The first run: language, routine, and how to start the plan.
Item {
    id: page
    property var app
    property int step: Math.max(1, Math.min(3, Number(backend.state("welcome")) || 1))

    // The welcome ends in one of two ways: the notice, read by Claude, or a
    // plan written by hand. Either way the plan's details are asked once,
    // when it is made.
    function finish(how) {
        backend.setState("welcome", 3)
        page.app.skipWelcome()
        if (how === "import")
            page.app.push("import")
        else if (how === "write")
            page.app.writePlan()
    }
    function forward() {
        if (step === 3)
            return finish("import")
        step += 1
        backend.setState("welcome", step)
    }
    function back() {
        if (step > 1)
            step -= 1
        backend.setState("welcome", step)
    }

    Flickable {
        id: scroll
        anchors.fill: parent
        contentHeight: Math.max(height, column.implicitHeight + 2 * Ui.margin)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        ColumnLayout {
            id: column
            anchors.centerIn: parent
            width: Math.min(scroll.width - 2 * Ui.margin, Ui.px(760))
            spacing: Ui.px(16)

            // The mark, and the steps as a small progress line.
            RowLayout {
                Layout.fillWidth: true
                spacing: Ui.px(10)
                Image { source: "qrc:/omastudy.svg"; sourceSize: Qt.size(Ui.px(72), Ui.px(72)); Layout.preferredWidth: Ui.px(36); Layout.preferredHeight: Ui.px(36) }
                AppText { text: "Omastudy"; font.family: Ui.displayFamily; font.pixelSize: Ui.heading; font.weight: Font.DemiBold; Layout.fillWidth: true }
                AppText { text: qsTr("Step %1 of 3").arg(page.step); muted: true; small: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(4)
                spacing: Ui.px(8)
                Repeater {
                    model: [qsTr("Language"), qsTr("Routine"), qsTr("Start")]
                    delegate: ColumnLayout {
                        required property string modelData
                        required property int index
                        readonly property bool reached: index < page.step
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        spacing: Ui.px(6)
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: Ui.px(4)
                            radius: height / 2
                            color: parent.reached ? roles.accent : Qt.alpha(roles.text, .1)
                            Behavior on color { ColorAnimation { duration: Ui.calm; easing.type: Easing.OutCubic } }
                        }
                        AppText {
                            text: parent.modelData
                            font.pixelSize: Ui.caption
                            font.weight: Font.DemiBold
                            color: parent.reached ? roles.text : roles.textMuted
                        }
                    }
                }
            }
            AppText {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(18)
                text: page.step === 1 ? qsTr("Your syllabus, one day at a time") : page.step === 2 ? qsTr("How much do you study each day?") : qsTr("How do you want to start?")
                font.family: Ui.displayFamily
                font.pixelSize: Math.round(Ui.title * 1.15)
                font.weight: Font.DemiBold
                font.letterSpacing: -0.6
                lineHeight: .95
                wrapMode: Text.Wrap
            }
            AppText {
                Layout.fillWidth: true
                text: page.step === 1 ? qsTr("Omastudy turns what the exam asks for into a list for each day: theory, questions and reviews, in a cycle that waits for you when you miss a day.")
                      : page.step === 2 ? qsTr("These are only a start. You can change them at any time, and the hours of a single day too.")
                                        : qsTr("The name, dates and board of the plan are asked once, when it is made.")
                muted: true
                font.pixelSize: Ui.base + 1
                wrapMode: Text.Wrap
                // Two lines' room on every step, so nothing below moves.
                Layout.preferredHeight: lineCount > 0 ? 2 * implicitHeight / lineCount : implicitHeight
            }

            // The steps' bodies take the room of the tallest, so the page
            // keeps its size from one step to the next.
            Item {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(6)
                implicitHeight: Math.max(first.implicitHeight, second.implicitHeight, third.implicitHeight)
                ColumnLayout {
                    id: first
                    width: parent.width
                    visible: page.step === 1
                    spacing: Ui.px(16)
                    // What the app does, at a glance, on the first step.
                    GridLayout {
                                        Layout.fillWidth: true
                        Layout.topMargin: Ui.px(6)
                        columns: Ui.narrow ? 1 : 3
                        columnSpacing: Ui.px(12)
                        rowSpacing: Ui.px(12)
                        Repeater {
                            model: [[G.pdf, qsTr("Import the notice"), qsTr("Claude lists its subjects and topics.")],
                                    [G.today, qsTr("Study each day"), qsTr("Theory, questions and reviews, sized to your hours.")],
                                    [G.fire, qsTr("Keep the streak"), qsTr("A day of study keeps it going.")]]
                            delegate: Card {
                                required property var modelData
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                padding: Ui.px(16)
                                spacing: Ui.px(6)
                                Icon { glyph: modelData[0]; color: roles.accent; size: Ui.heading + 4 }
                                AppText { Layout.fillWidth: true; text: modelData[1]; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
                                AppText { Layout.fillWidth: true; text: modelData[2]; muted: true; small: true; wrapMode: Text.Wrap }
                            }
                        }
                    }

                    Card {
                        Layout.topMargin: Ui.px(6)
                                        spacing: Ui.px(10)
                        AppText { text: qsTr("Language"); font.weight: Font.DemiBold }
                        Choice {
                            Layout.fillWidth: true
                            label: qsTr("Language")
                            options: [{ value: "system", text: qsTr("Follow the system") }, { value: "en", text: "English" }, { value: "pt-BR", text: "Português (Brasil)" }]
                            value: language.choice
                            onPicked: v => language.choose(v)
                        }
                    }
                }
                Card {
                    id: second
                    width: parent.width
                    visible: page.step === 2
                    RoutineTable { Layout.fillWidth: true }
                }
                GridLayout {
                    id: third
                    width: parent.width
                    visible: page.step === 3
                    columns: Ui.narrow ? 1 : 2
                    columnSpacing: Ui.px(14)
                    rowSpacing: Ui.px(14)
                    Repeater {
                        model: [{ how: "import", glyph: G.pdf, name: qsTr("Import the notice"), text: qsTr("Claude reads the PDF and lists its subjects and topics. Then you check them and make the plan."), tag: qsTr("Recommended") },
                                { how: "write", glyph: G.edit, name: qsTr("Write the plan"), text: qsTr("Without a notice yet: name the plan, then type or paste its subjects."), tag: "" }]
                        delegate: Card {
                            id: way
                            required property var modelData
                            objectName: "start-" + modelData.how
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 1
                            hoverable: true
                            padding: Ui.px(20)
                            spacing: Ui.px(8)
                            onClicked: page.finish(modelData.how)
                                RowLayout {
                                    Layout.fillWidth: true
                                    Rectangle {
                                        implicitWidth: Ui.px(44)
                                        implicitHeight: Ui.px(44)
                                        radius: Ui.radius
                                        color: Qt.alpha(roles.accent, .13)
                                        Icon { anchors.centerIn: parent; glyph: way.modelData.glyph; color: roles.accent; size: Ui.heading }
                                    }
                                    Item { Layout.fillWidth: true }
                                    Pill { visible: way.modelData.tag !== ""; glyph: G.sparkle; text: way.modelData.tag; ink: roles.accent }
                                }
                                AppText { Layout.topMargin: Ui.px(6); text: way.modelData.name; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 2 }
                                AppText { Layout.fillWidth: true; text: way.modelData.text; muted: true; small: true; wrapMode: Text.Wrap }
                                Item { Layout.fillHeight: true }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(8)
                spacing: Ui.px(10)
                AppButton { visible: page.step > 1; quiet: true; glyph: G.back; key: "Esc"; text: qsTr("Back"); onClicked: page.back() }
                Item { Layout.fillWidth: true }
                AppButton { objectName: "skip"; visible: page.step === 3; quiet: true; text: qsTr("Decide later"); onClicked: page.finish("") }
                AppButton { objectName: "forward"; visible: page.step < 3; primary: true; key: "Ctrl+Enter"; glyph: G.chevronRight; text: qsTr("Continue"); onClicked: page.forward() }
            }
        }
    }
}
