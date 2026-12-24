import QtQuick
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

        AppText {
            objectName: "time"
            Layout.row: card.compact ? 0 : 0
            Layout.column: card.compact ? 0 : 1
            Layout.alignment: card.compact ? Qt.AlignLeft : Qt.AlignRight | Qt.AlignVCenter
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
        ColumnLayout {
            Layout.row: card.compact ? 1 : 0
            Layout.column: 0
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 0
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
            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(14)
                spacing: Ui.px(10)
                AppButton {
                    objectName: "mainButton"
                    primary: !card.over
                    visible: card.state_ !== "none" && card.state_ !== "rest" || (card.state_ === "rest" && card.next)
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
