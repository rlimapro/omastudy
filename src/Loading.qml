import QtQuick
import QtQuick.Layouts

// Something slow under way: a bar, the time it has taken and about how long
// is left. With steps counted (done of total) the pace says it; otherwise
// the last times the same work took, kept by kind, and a first guess until
// then. The bar never says done before it is.
ColumnLayout {
    id: loading
    property bool running: false
    property string name                 // what is being done
    property string kind                 // which times to learn from; "" learns nothing
    property int guess: 60               // seconds, before it has been timed
    property int done: 0
    property int total: 0
    property int secondsLeft: -1                // seconds, when the owner knows better
    property bool failed: false          // it ended without its result: not timed
    property bool paused: false
    Layout.fillWidth: true
    implicitWidth: Ui.px(280)
    visible: running || paused
    spacing: Ui.px(6)

    property real since: 0
    property int spent: 0
    property int expected: guess
    readonly property bool counted: total > 0
    readonly property int remaining: !running ? -1
                                     : secondsLeft >= 0 ? secondsLeft
                                     : counted && done > 0 && spent > 0 ? Math.round(spent / done * (total - done))
                                     : counted ? -1
                                     : Math.max(0, expected - spent)
    readonly property real share: counted ? done / total : running ? Math.min(0.95, spent / expected) : 0

    // Rounded as one would say it: under a minute, minutes, then hours.
    function span(secs) {
        if (secs < 60)
            return qsTr("%Ln seconds", "", Math.max(5, Math.ceil(secs / 5) * 5))
        const mins = Math.ceil(secs / 60)
        if (mins < 60)
            return qsTr("%Ln min", "", mins)
        return qsTr("%1 h %2 min").arg(Math.floor(mins / 60)).arg(mins % 60)
    }
    function begin() {
        since = Date.now()
        spent = 0
        const learned = kind ? Number(backend.state("took:" + kind)) || 0 : 0
        expected = Math.max(5, learned > 0 ? learned : guess)
    }
    onRunningChanged: {
        if (running)
            return begin()
        // Timed only when it went the whole way, and took long enough to say.
        if (kind && !failed && !counted && spent >= 3) {
            const before = Number(backend.state("took:" + kind)) || 0
            backend.setState("took:" + kind, Math.round(before > 0 ? before * 0.5 + spent * 0.5 : spent))
        }
    }
    onKindChanged: if (running) begin()
    Component.onCompleted: if (running) begin()
    Timer { interval: 1000; repeat: true; running: loading.running; onTriggered: loading.spent = Math.round((Date.now() - loading.since) / 1000) }

    Meter {
        name: loading.name
        detail: loading.counted ? qsTr("%1 of %2").arg(loading.done).arg(loading.total) : Math.round(loading.share * 100) + "%"
        share: loading.share
        ink: loading.paused ? roles.textMuted : roles.accent
    }
    AppText {
        Layout.fillWidth: true
        visible: loading.running
        small: true
        muted: true
        wrapMode: Text.Wrap
        text: {
            translator.language
            const took = Ui.clock(loading.spent)
            if (loading.remaining < 0)
                return qsTr("%1 · working out how long it takes").arg(took)
            if (loading.remaining === 0)
                return loading.counted || loading.secondsLeft >= 0 ? qsTr("%1 · almost done").arg(took) : qsTr("%1 · taking longer than usual").arg(took)
            return qsTr("%1 · about %2 left").arg(took).arg(loading.span(loading.remaining))
        }
    }
}
