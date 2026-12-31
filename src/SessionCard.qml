import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// What to do now: the task on one side, its clock on the other, and the two
// keys that matter.
Rectangle {
    id: card
    property var app
    readonly property bool compact: width < Ui.px(560)
    readonly property var timer: backend.timer
    readonly property var session: backend.sessionTask
    readonly property var next: app.nextRow
    readonly property bool over: timer.finished
    // The topic's notebooks and the word left last time.
    readonly property int topic: timer.active ? session.topic || 0 : next ? next.topic || 0 : 0
    readonly property string kindNow: timer.active ? session.kind || "" : next ? next.kind || "" : ""
    property var bank: ({})
    // The topic's materials, each at the page where the topic begins.
    property var files: []
    readonly property var shownFiles: files.filter(f => !f.missing).slice(0, 2)
    function refreshBank() {
        bank = topic ? backend.topicBank(topic) : ({})
        files = topic ? shelf.filesOf(topic) : []
    }
    onTopicChanged: refreshBank()
    Connections { target: backend; function onChanged() { card.refreshBank() } }
    readonly property bool practising: kindNow === "questions" || kindNow === "review"
    readonly property bool errorsFirst: practising && (bank.errors || 0) > 0
    // The mistakes notebook takes the head of the focus: about 2.5 min a
    // question, the whole focus at most; what doesn't fit waits for next time.
    readonly property int errorsMin: Math.round((bank.errors || 0) * 2.5)
    readonly property bool errorsFill: errorsMin >= backend.settings.focus
    // The word for next time: in the theory asked for, or on a later day than
    // the one it was written, never in the focuses right after it.
    readonly property bool noteShown: (bank.note || "") !== "" && (kindNow === "theory" && (bank.asked || 0) > 0 || (bank.noteIso || "") < (backend.today.date || ""))
    readonly property string state_: !timer.active ? (timer.resting ? "rest" : next ? "ready" : "none")
                                     : timer.paused ? "paused"
                                     : timer.phase === "waiting" ? (over ? "done" : "waiting") : timer.phase === "focus" ? (timer.pomodoro ? "focus" : "free") : "break"
    readonly property bool running: state_ === "focus" || state_ === "free"
    readonly property bool barred: timer.active || state_ === "rest"
    readonly property int pad: Ui.px(compact ? 18 : 22)
    implicitHeight: grid.implicitHeight + 2 * pad + (barred ? Ui.px(16) : 0)
    radius: Ui.panelRadius
    color: Qt.tint(Ui.raised, Qt.alpha(roles.accent, running ? .12 : .07))
    border.width: 1
    border.color: Qt.alpha(roles.accent, running ? .4 : .25)
    Behavior on color { ColorAnimation { duration: Ui.calm; easing.type: Easing.OutCubic } }
    GridLayout {
        id: grid
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: card.pad
        columns: card.compact ? 1 : 2
        columnSpacing: Ui.px(24)
        rowSpacing: Ui.px(10)

        ColumnLayout {
            Layout.row: 0
            Layout.column: card.compact ? 0 : 1
            Layout.alignment: card.compact ? Qt.AlignLeft : Qt.AlignRight | Qt.AlignVCenter
            spacing: Ui.px(6)
        AppText {
            objectName: "time"
            Layout.alignment: card.compact ? Qt.AlignLeft : Qt.AlignRight
            text: card.state_ === "ready" ? Ui.clock((backend.settings.pomodoro ? backend.settings.focus : 0) * 60)
                  : card.state_ === "done" || card.state_ === "waiting" ? Ui.clock(card.timer.focusSecs)
                  : Ui.clock(card.timer.shownSecs)
            color: card.running ? roles.text : roles.textMuted
            font.family: Ui.displayFamily
            font.pixelSize: Math.round(Ui.unit * (card.compact ? 3.4 : 5))
            font.weight: Font.Medium
            font.letterSpacing: -1
            font.features: { "tnum": 1 }
            Accessible.name: text
        }
        ExtendPill {
            objectName: "extendPill"
            app: card.app
            Layout.alignment: card.compact ? Qt.AlignLeft : Qt.AlignRight
        }
        }
        ColumnLayout {
            Layout.row: card.compact ? 1 : 0
            Layout.column: 0
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 0
            RowLayout {
            spacing: Ui.px(8)
            KindMark {
                pill: true
                named: true
                kind: card.timer.active ? card.session.kind || "" : card.next ? card.next.kind : "review"
                name: {
                    const t = card.timer
                    switch (card.state_) {
                    case "ready": return card.next.kindName
                    case "focus": return qsTr("Focus %1 of %2").arg(t.focusNumber).arg(Math.max(t.target, t.focusNumber))
                    case "free": return qsTr("Free timer")
                    case "paused": return qsTr("Paused")
                    case "break": case "rest": return t.phase === "long_break" ? qsTr("Long break") : qsTr("Break")
                    case "waiting": return qsTr("Ready for focus %1").arg(t.focusNumber + 1)
                    case "done": return qsTr("Focuses done")
                    }
                    return qsTr("No task")
                }
            }
            GuessMark { kind: card.timer.active ? backend.outsideOf(card.session.subject || "") : card.next ? card.next.outside || "" : "" }
            }
            AppText {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(10)
                text: card.timer.active ? card.session.title || "" : card.next ? card.next.title : card.state_ === "rest" ? qsTr("Rest a little") : qsTr("Nothing to start")
                font.family: Ui.displayFamily
                font.pixelSize: Math.round(Ui.unit * 1.65)
                font.weight: Font.DemiBold
                font.letterSpacing: -0.3
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            AppText {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(4)
                muted: true
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                text: {
                    if (card.timer.active) {
                        const done = qsTr("%1 done").arg(backend.durationText(Math.floor(card.timer.focusSecs / 60)))
                        if (card.state_ === "focus")
                            return qsTr("%1. Then: a break of %2 min").arg(card.session.subject || "").arg(backend.settings["break"])
                        if (card.over)
                            return done + ". " + (card.state_ === "break" ? qsTr("Log the task while you rest.") : qsTr("Log the task to go on to the next."))
                        return (card.session.subject || "") + ". " + done
                    }
                    return card.next ? card.next.detail : ""
                }
            }
            AppText {
                visible: card.errorsFirst
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(8)
                text: card.errorsFill ? qsTr("This focus: the mistakes notebook (%Ln)", "", card.bank.errors || 0)
                                      : qsTr("First ~%1 min: the mistakes notebook (%Ln)", "", card.bank.errors || 0).arg(Math.max(5, card.errorsMin))
                color: roles.accent
                small: true
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }
            AppText {
                visible: !card.practising && card.topic > 0 && (card.bank.errors || 0) > 0
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(8)
                text: qsTr("Mistakes notebook waiting: %Ln, for the next questions", "", card.bank.errors || 0)
                muted: true
                small: true
                wrapMode: Text.Wrap
            }
            AppText {
                visible: card.noteShown
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(card.errorsFirst || (!card.practising && (card.bank.errors || 0) > 0) ? 2 : 8)
                text: qsTr("Note of %1: %2").arg(card.bank.noteOn || "").arg(card.bank.note || "")
                muted: true
                small: true
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(14)
                spacing: Ui.px(10)
                AppButton {
                    objectName: "mainButton"
                    primary: !card.over
                    // A review over is logged, not given another focus.
                    visible: (card.state_ !== "none" && card.state_ !== "rest" || (card.state_ === "rest" && card.next)) && !(card.over && card.kindNow === "review")
                    key: "Space"
                    glyph: card.running ? G.pause : G.play
                    text: card.state_ === "ready" || card.state_ === "rest" ? qsTr("Start") : card.state_ === "paused" ? qsTr("Resume")
                          : card.state_ === "focus" || card.state_ === "free" ? qsTr("Pause")
                          : card.over ? qsTr("One more focus") : card.state_ === "break" ? qsTr("Skip the break") : qsTr("Start the focus")
                    onClicked: card.app.space()
                }
                AppButton {
                    visible: card.timer.active
                    primary: card.over
                    key: "Enter"
                    glyph: G.checkCircle
                    text: qsTr("Log")
                    onClicked: card.app.logSession()
                }
                AppButton {
                    visible: card.timer.active && card.timer.paused
                    quiet: true
                    glyph: G.remove
                    text: qsTr("Discard")
                    onClicked: card.app.confirmDiscard()
                }
                AppButton {
                    visible: card.practising && (card.bank.errorsLink || "") !== ""
                    quiet: true
                    glyph: G.open
                    text: (card.bank.errors || 0) > 0 ? qsTr("Mistakes (%1)").arg(card.bank.errors) : qsTr("Mistakes")
                    onClicked: Qt.openUrlExternally(card.bank.errorsLink)
                }
                // The material: to study in theory, to read the notes again in a review.
                Repeater {
                    model: card.kindNow === "theory" || card.kindNow === "review" ? card.shownFiles : []
                    delegate: AppButton {
                        required property var modelData
                        quiet: true
                        glyph: G.pdf
                        required property int index
                        // One material: "Open the material"; two: numbered.
                        text: card.shownFiles.length > 1 ? qsTr("Material %1").arg(index + 1) : qsTr("Open the material")
                        ToolTip.visible: hovered
                        ToolTip.text: modelData.page > 0 ? qsTr("%1, page %2").arg(modelData.name).arg(modelData.page) : modelData.name
                        onClicked: shelf.open(modelData.id)
                    }
                }
                AppButton {
                    visible: card.kindNow === "theory" && card.topic > 0
                    quiet: true
                    glyph: G.open
                    text: card.shownFiles.length ? qsTr("Topic") : qsTr("Topic and materials")
                    onClicked: card.app.openTopic(card.topic)
                }
                AppButton {
                    visible: card.practising && (card.bank.link || "") !== ""
                    quiet: true
                    glyph: G.open
                    text: (card.bank.perFocus || 0) > 0 && (card.bank.total || 0) > (card.bank.done || 0) ? qsTr("Notebook · ~%1 now").arg(card.bank.perFocus) : qsTr("Notebook")
                    onClicked: Qt.openUrlExternally(card.bank.link)
                }
            }
        }
    }
    // How far it is, a rounded bar along the foot of the card.
    Rectangle {
        visible: card.barred
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: card.pad
        anchors.bottomMargin: Ui.px(card.compact ? 14 : 18)
        height: Ui.px(6)
        radius: height / 2
        color: Qt.alpha(roles.text, .08)
        Rectangle {
            readonly property real share: card.state_ === "done" || card.state_ === "waiting" ? 1 : card.timer.progress
            width: share > 0 ? Math.max(parent.height, parent.width * share) : 0
            height: parent.height
            radius: height / 2
            color: card.state_ === "break" || card.state_ === "rest" ? roles.textMuted : roles.accent
            Behavior on width { NumberAnimation { duration: Ui.calm; easing.type: Easing.OutCubic } }
        }
    }
}
