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
            width: Math.min(scroll.width - 2 * Ui.margin, Ui.px(page.step === 2 ? 800 : 540))
            spacing: Ui.px(16)

            AppText { text: "omastudy"; font.bold: true; muted: true }
            AppText {
                Layout.fillWidth: true
                text: page.step === 1 ? qsTr("Your syllabus, one day at a time") : page.step === 2 ? qsTr("How much do you study each day?") : qsTr("What are you studying for?")
                font.pixelSize: Math.round(Ui.title * 1.2)
                font.bold: true
                wrapMode: Text.Wrap
            }
            AppText {
                Layout.fillWidth: true
                text: page.step === 1 ? qsTr("Omastudy turns what the exam asks for into a list for each day: theory, questions and reviews, in a cycle that waits for you when you miss a day.")
                      : page.step === 2 ? qsTr("These are only a start. You can change them at any time, and the hours of a single day too.")
                                        : qsTr("The exam date may stay blank. The cycle works without one. You may also skip this, and make the plan later.")
                muted: true
                wrapMode: Text.Wrap
            }

            Choice {
                visible: page.step === 1
                Layout.fillWidth: true
                label: qsTr("Language")
                options: [{ value: "system", text: qsTr("Follow the system") }, { value: "en", text: "English" }, { value: "pt-BR", text: "Português (Brasil)" }]
                value: language.choice
                onPicked: v => language.choose(v)
            }
            RoutineTable { visible: page.step === 2; Layout.fillWidth: true }
            PlanForm { id: form; visible: page.step === 3; Layout.fillWidth: true }

            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(8)
                spacing: Ui.px(10)
                AppButton { objectName: "forward"; primary: true; key: "Ctrl+Enter"; text: page.step === 3 ? qsTr("Create the plan") : qsTr("Continue"); onClicked: page.forward() }
                AppButton { visible: page.step === 3; text: qsTr("Import a PDF"); onClicked: page.app.push("import") }
                AppButton { objectName: "skip"; visible: page.step === 3; text: qsTr("Skip for now"); onClicked: page.app.skipWelcome() }
                AppButton { visible: page.step > 1; key: "Esc"; text: qsTr("Back"); onClicked: page.back() }
            }
            AppText { text: qsTr("Step %1 of 3").arg(page.step); muted: true; small: true }
        }
    }
}
