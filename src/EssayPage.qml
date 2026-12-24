import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One essay: the prompt on one side, the page on the other; then the marking.
Item {
    id: page
    property var app
    readonly property var it: essays.current
    readonly property bool writing: it.prompt > 0 && !it.finished
    readonly property bool timed: backend.timer.active && it.task > 0 && backend.timer.taskId === it.task

    onWritingChanged: if (!writing) Qt.callLater(app.rest)  // the keys are the page's again
    function load() {
        area.text = essays.current.body || ""
        if (writing)
            Qt.callLater(() => area.forceActiveFocus(Qt.TabFocusReason))
    }
    function move(by) { side.contentY = Math.max(0, Math.min(Math.max(0, side.contentHeight - side.height), side.contentY + by * Ui.px(60))) }
    function save() {
        if (writing) {
            if (!area.text.trim()) {
                app.say(qsTr("Write something first."))
                return
            }
            app.askFirst(() => { if (essays.finish()) essays.grade() })
        } else if (!it.marked) {
            app.askFirst(() => essays.grade())
        }
    }
    function again() { if (it.finished && essays.rewrite()) load() }
    component Head: AppText { font.bold: true; Layout.topMargin: Ui.px(8) }
    component Body: AppText { Layout.fillWidth: true; wrapMode: Text.Wrap }

    GridLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        columns: Ui.wide ? 2 : 1
        columnSpacing: Ui.px(40)
        rowSpacing: Ui.px(14)

        Flickable {
            id: side
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 42
            Layout.preferredHeight: 40
            contentHeight: column.implicitHeight + Ui.margin
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollMark {}
            ColumnLayout {
                id: column
                width: side.width - Ui.px(12)
                spacing: Ui.px(9)
                Body { text: page.it.title || ""; font.family: Ui.displayFamily; font.pixelSize: Ui.title; font.weight: Font.DemiBold; font.letterSpacing: -0.4 }
                AppText { visible: text !== ""; text: page.it.part || ""; muted: true; small: true }
                Choice {
                    visible: (page.it.versions || []).length > 1
                    Layout.fillWidth: true
                    label: qsTr("Versions")
                    options: page.it.versions || []
                    value: page.it.version
                    onPicked: v => { essays.show(v); page.load() }
                }

                // The marking, above what it is about.
                ColumnLayout {
                    visible: page.it.marked || false
                    Layout.fillWidth: true
                    spacing: Ui.px(7)
                    RowLayout {
                        spacing: Ui.px(8)
                        AppText { text: page.it.points || ""; font.family: Ui.displayFamily; font.weight: Font.DemiBold; color: roles.accent; font.pixelSize: Math.round(Ui.base * 2.6) }
                        AppText { text: qsTr("of %1, estimated").arg(page.it.most || ""); muted: true; Layout.alignment: Qt.AlignBottom; Layout.bottomMargin: Ui.px(6) }
                    }
                    Body { text: page.it.sum || ""; muted: true; small: true }
                    Body { visible: page.it.standard || false; text: qsTr("The syllabus doesn't say how mistakes count, so this is the app's own rule."); muted: true; small: true }
                }
                Body { visible: (page.it.finished || false) && !page.it.marked && essays.busy === "" && essays.error === ""; text: qsTr("Saved, and not marked yet."); muted: true }
                Loading { running: essays.busy === "grading"; kind: "essay-grading"; guess: 90; failed: essays.error !== ""; name: qsTr("It is being marked. You can leave this screen.") }
                Body { visible: essays.error !== "" && (page.it.finished || false); text: essays.error; color: roles.warning }
                Flow {
                    visible: page.it.finished || false
                    Layout.fillWidth: true
                    spacing: Ui.px(10)
                    AppButton { visible: !page.it.marked && essays.busy === ""; primary: true; glyph: G.ai; text: qsTr("Send to be marked"); key: "Ctrl+Enter"; onClicked: page.save() }
                    AppButton { visible: essays.busy === "grading"; text: qsTr("Cancel"); onClicked: essays.cancel() }
                    AppButton { visible: essays.busy === ""; glyph: G.refresh; text: qsTr("Write it again"); key: "N"; onClicked: page.again() }
                }

                Head { visible: (page.it.aspects || []).length > 0; text: qsTr("What is marked") }
                Repeater {
                    model: page.it.aspects || []
                    delegate: ColumnLayout {
                        id: aspect
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: Ui.px(2)
                        RowLayout {
                            Layout.fillWidth: true
                            Body { text: aspect.modelData.text }
                            AppText { text: aspect.modelData.points; muted: true; Layout.alignment: Qt.AlignTop }
                        }
                        Body { visible: text !== ""; text: aspect.modelData.comment; muted: true; small: true }
                    }
                }

                Head { visible: (page.it.mistakes || []).length > 0; text: qsTr("Mistakes") }
                Repeater {
                    model: page.it.mistakes || []
                    delegate: ColumnLayout {
                        id: slip
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        spacing: Ui.px(2)
                        Body { text: "“" + slip.modelData.quote + "” → “" + slip.modelData.fix + "”"; font.strikeout: slip.modelData.refused; muted: slip.modelData.refused }
                        Body { text: [slip.modelData.kind, slip.modelData.why].filter(t => t).join(". "); muted: true; small: true }
                        AppButton { bare: true; text: slip.modelData.refused ? qsTr("Count it again") : qsTr("It isn't a mistake"); onClicked: essays.refuse(slip.index, !slip.modelData.refused) }
                    }
                }
                Body { visible: (page.it.marked || false) && (page.it.mistakes || []).length === 0; text: qsTr("No mistakes found in the language."); muted: true }

                Head { visible: (page.it.better || []).length > 0; text: qsTr("What would raise the mark") }
                Repeater { model: page.it.better || []; delegate: Body { required property string modelData; text: modelData } }
                Head { visible: (page.it.doubts || []).length > 0; text: qsTr("Check these") }
                Repeater { model: page.it.doubts || []; delegate: Body { required property var modelData; text: "“" + modelData.quote + "”. " + modelData.why } }
                Head { visible: (page.it.strong || []).length > 0; text: qsTr("What works") }
                Repeater { model: page.it.strong || []; delegate: Body { required property string modelData; text: modelData; muted: true } }
                Head { visible: (page.it.outline || []).length > 0; text: qsTr("An outline for the next version") }
                Repeater { model: page.it.outline || []; delegate: Body { required property string modelData; text: modelData; muted: true } }

                Head { text: qsTr("Prompt") }
                Body { text: page.it.statement || "" }
                Body { visible: text !== ""; text: page.it.support || ""; muted: true }
                AppText { visible: (page.it.made || false) && (page.it.support || "") !== ""; text: qsTr("text created by the AI"); muted: true; small: true }
                Repeater {
                    model: page.it.links || []
                    delegate: AppButton { required property string modelData; bare: true; text: modelData; onClicked: Qt.openUrlExternally(modelData) }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 58
            Layout.preferredHeight: 60
            spacing: Ui.px(10)
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: Ui.raised
                border.width: 1
                border.color: area.activeFocus && page.writing ? Qt.alpha(roles.accent, .6) : Ui.line
                Behavior on border.color { ColorAnimation { duration: Ui.fast } }
                radius: Ui.radius
                Flickable {
                    id: sheet
                    anchors.fill: parent
                    anchors.margins: Ui.px(22)
                    contentHeight: page.writing ? area.height : read.implicitHeight
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollMark {}
                    function reveal(r) {
                        if (r.y < contentY)
                            contentY = r.y
                        else if (r.y + r.height > contentY + height)
                            contentY = r.y + r.height - height
                    }
                    TextEdit {
                        id: area
                        objectName: "essayText"
                        visible: page.writing
                        enabled: page.writing
                        width: sheet.width - Ui.px(10)
                        height: Math.max(implicitHeight, sheet.height)
                        color: roles.text
                        selectionColor: roles.accent
                        selectedTextColor: roles.onAccent
                        font.pixelSize: Math.round(Ui.base * 1.15)
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        Accessible.name: qsTr("Your essay")
                        onCursorRectangleChanged: sheet.reveal(cursorRectangle)
                        onTextChanged: if (page.writing && page.visible) essays.write(text)
                    }
                    // Its own escaped text, with only the underlines added.
                    Text {
                        id: read
                        visible: !page.writing
                        width: sheet.width - Ui.px(10)
                        color: roles.text
                        font.pixelSize: Math.round(Ui.base * 1.15)
                        textFormat: Text.StyledText
                        wrapMode: Text.Wrap
                        text: page.it.rich || ""
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: Ui.px(14)
                spacing: Ui.px(12)
                AppButton { visible: page.writing; primary: true; glyph: G.check; text: qsTr("Finish and mark"); key: "Ctrl+Enter"; onClicked: page.save() }
                AppText {
                    Layout.fillWidth: true
                    text: page.it.lines > page.it.limit ? qsTr("about %1 of %2 lines: the rest would be ignored").arg(page.it.lines || 0).arg(page.it.limit || 0)
                                                        : qsTr("about %1 of %2 lines").arg(page.it.lines || 0).arg(page.it.limit || 0)
                    color: page.it.lines > page.it.limit ? roles.warning : roles.textMuted
                    small: true
                }
                AppField {
                    visible: page.it.finished || false
                    implicitWidth: Ui.px(78)
                    placeholderText: qsTr("lines")
                    Accessible.name: qsTr("Lines on paper")
                    validator: IntValidator { bottom: 1; top: 500 }
                    onEditingFinished: { essays.setLines(Number(text) || 0); text = "" }
                }
                AppText { visible: page.timed; text: Ui.clock(backend.timer.focusSecs) }
                AppButton { visible: page.timed; glyph: backend.timer.paused ? G.play : G.pause; text: backend.timer.paused ? qsTr("Resume") : qsTr("Pause"); key: "Ctrl+Space"; onClicked: backend.timer.toggle() }
            }
        }
    }
}
