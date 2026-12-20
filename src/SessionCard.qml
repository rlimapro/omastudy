import QtQuick

// The stopwatch: what to do now, and the two keys that matter.
Rectangle {
    id: card
    property var app
    property bool compact: !Ui.wide
    readonly property var timer: backend.timer
    readonly property var session: backend.sessionTask
    readonly property var next: app.nextRow
    readonly property bool over: timer.finished
    readonly property string state_: !timer.active ? (timer.resting ? "rest" : next ? "ready" : "none")
                                     : timer.paused ? "paused"
                                     : timer.phase === "waiting" ? (over ? "done" : "waiting") : timer.phase === "focus" ? (timer.pomodoro ? "focus" : "free") : "break"
    implicitHeight: column.implicitHeight + Ui.px(compact ? 28 : 44)
    color: roles.surface
    border.color: roles.border
    radius: theme.radius

    Column {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.margins: Ui.px(compact ? 16 : 20)
        spacing: Ui.px(compact ? 8 : 12)

        Item {
            width: parent.width
            height: status.implicitHeight
            KindMark {
                id: status
                anchors.left: parent.left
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
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: backend.settings.pomodoro ? qsTr("Pomodoro") : qsTr("Free")
                muted: true
                small: true
            }
        }
        AppText {
            objectName: "time"
            text: card.state_ === "ready" ? Ui.clock((backend.settings.pomodoro ? backend.settings.focus : 0) * 60)
                  : card.state_ === "done" || card.state_ === "waiting" ? Ui.clock(card.timer.focusSecs)
                  : Ui.clock(card.timer.shownSecs)
            color: card.state_ === "focus" || card.state_ === "free" ? roles.text : roles.textMuted
            font.pixelSize: Math.round(Ui.base * (card.compact ? 3.5 : 5.5))
            Accessible.name: text
        }
        Rectangle {
            width: parent.width
            height: Ui.px(5)
            color: roles.track
            Rectangle {
                width: parent.width * (card.state_ === "done" || card.state_ === "waiting" ? 1 : card.timer.progress)
                height: parent.height
                color: card.state_ === "break" || card.state_ === "rest" ? roles.control : roles.accent
            }
        }
        Column {
            width: parent.width
            spacing: Ui.px(3)
            AppText {
                width: parent.width
                text: card.timer.active ? card.session.title || "" : card.next ? card.next.title : card.state_ === "rest" ? qsTr("Rest a little") : qsTr("Nothing to start")
                font.pixelSize: Math.round(Ui.base * 1.15)
            }
            AppText {
                width: parent.width
                small: true
                muted: true
                wrapMode: card.over ? Text.Wrap : Text.NoWrap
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
        }
        Flow {
            width: parent.width
            spacing: Ui.px(10)
            AppButton {
                objectName: "mainButton"
                primary: !card.over
                visible: card.state_ !== "none" && card.state_ !== "rest" || (card.state_ === "rest" && card.next)
                key: "Space"
                text: card.state_ === "ready" || card.state_ === "rest" ? qsTr("Start") : card.state_ === "paused" ? qsTr("Resume")
                      : card.state_ === "focus" || card.state_ === "free" ? qsTr("Pause")
                      : card.over ? qsTr("One more focus") : card.state_ === "break" ? qsTr("Skip the break") : qsTr("Start the focus")
                onClicked: card.app.space()
            }
            AppButton {
                visible: card.timer.active
                primary: card.over
                key: "Enter"
                text: qsTr("Log")
                onClicked: card.app.logSession()
            }
            AppButton {
                visible: card.timer.active && card.timer.paused
                text: qsTr("Discard")
                onClicked: card.app.confirmDiscard()
            }
        }
    }
}
