import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The first run: language, routine, plan. The syllabus comes next, on its page.
Item {
    id: page
    property var app
    property int step: Math.max(1, Math.min(3, Number(backend.state("welcome")) || 1))

    function forward() {
        if (step === 3) {
            form.asked = true
            if (form.valid && backend.createPlan(form.values.name, form.values.options, form.values.start, form.values.exam, form.values.notice) > 0)
                app.go("syllabus")
            return
        }
        step += 1
        backend.setState("welcome", step)
        if (step === 3)
            form.first.forceActiveFocus(Qt.TabFocusReason)
    }
    function back() {
        if (step > 1)
            step -= 1
        backend.setState("welcome", step)
    }
    onVisibleChanged: if (visible) form.load({})
    Component.onCompleted: form.load({})

    Flickable {
        id: scroll
        anchors.fill: parent
        contentHeight: Math.max(height, column.implicitHeight + 2 * Ui.margin)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        ColumnLayout {
            id: column
            anchors.centerIn: parent
            width: Math.min(scroll.width - 2 * Ui.margin, Ui.px(page.step === 2 ? 820 : 640))
            spacing: Ui.px(16)

            // The mark, and the steps as a small progress line.
            RowLayout {
                Layout.fillWidth: true
                spacing: Ui.px(10)
                Rectangle {
                    implicitWidth: Ui.px(34)
                    implicitHeight: Ui.px(34)
                    radius: Ui.corner + 2
                    gradient: Gradient {
                        GradientStop { position: 0; color: Qt.lighter(roles.accent, 1.15) }
                        GradientStop { position: 1; color: roles.accent }
                    }
                    Icon { anchors.centerIn: parent; glyph: G.sparkle; color: roles.onAccent; size: Ui.base + 2 }
                }
                AppText { text: "Omastudy"; font.family: Ui.displayFamily; font.pixelSize: Ui.heading; font.weight: Font.DemiBold; Layout.fillWidth: true }
                AppText { text: qsTr("Step %1 of 3").arg(page.step); muted: true; small: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(4)
                spacing: Ui.px(8)
                Repeater {
                    model: [qsTr("Language"), qsTr("Routine"), qsTr("Plan")]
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
                text: page.step === 1 ? qsTr("Your syllabus, one day at a time") : page.step === 2 ? qsTr("How much do you study each day?") : qsTr("What are you studying for?")
                font.family: Ui.displayFamily
                font.pixelSize: page.step === 1 ? Ui.display : Math.round(Ui.title * 1.15)
                font.weight: Font.DemiBold
                font.letterSpacing: -0.6
                lineHeight: .95
                wrapMode: Text.Wrap
            }
            AppText {
                Layout.fillWidth: true
                text: page.step === 1 ? qsTr("Omastudy turns what the exam asks for into a list for each day: theory, questions and reviews, in a cycle that waits for you when you miss a day.")
                      : page.step === 2 ? qsTr("These are only a start. You can change them at any time, and the hours of a single day too.")
                                        : qsTr("The exam date may stay blank. The cycle works without one. You may also skip this, and make the plan later.")
                muted: true
                font.pixelSize: Ui.base + 1
                wrapMode: Text.Wrap
            }

            // What the app does, at a glance, on the first step.
            GridLayout {
                visible: page.step === 1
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
                visible: page.step === 1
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
            Card { visible: page.step === 2; Layout.topMargin: Ui.px(6); RoutineTable { Layout.fillWidth: true } }
            Card { visible: page.step === 3; Layout.topMargin: Ui.px(6); PlanForm { id: form; Layout.fillWidth: true } }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(8)
                spacing: Ui.px(10)
                AppButton { visible: page.step > 1; quiet: true; glyph: G.back; key: "Esc"; text: qsTr("Back"); onClicked: page.back() }
                Item { Layout.fillWidth: true }
                AppButton { visible: page.step === 3; quiet: true; glyph: G.pdf; text: qsTr("Import a PDF"); onClicked: page.app.push("import") }
                AppButton { objectName: "skip"; visible: page.step === 3; text: qsTr("Skip for now"); onClicked: page.app.skipWelcome() }
                AppButton { objectName: "forward"; primary: true; key: "Ctrl+Enter"; glyph: page.step === 3 ? G.check : G.chevronRight; text: page.step === 3 ? qsTr("Create the plan") : qsTr("Continue"); onClicked: page.forward() }
            }
        }
    }
}
