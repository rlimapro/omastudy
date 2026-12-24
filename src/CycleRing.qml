import QtQuick

// The round of the cycle as a ring: one arc per pass through a subject, lit
// as its focuses are done, with the focuses done in the middle.
Item {
    id: ring
    property var segments: []
    property real thickness: Ui.px(9)
    readonly property int total: segments.reduce((sum, s) => sum + s.focuses, 0)
    readonly property int done: segments.reduce((sum, s) => sum + (s.state === "done" ? s.focuses : Math.min(s.done, s.focuses)), 0)
    property int hovered: -1
    implicitWidth: Ui.px(108)
    implicitHeight: implicitWidth
    Accessible.role: Accessible.ProgressBar
    Accessible.name: qsTr("%1 of %2 focuses").arg(done).arg(total)

    onSegmentsChanged: canvas.requestPaint()
    onHoveredChanged: canvas.requestPaint()
    Connections { target: roles; function onAccentChanged() { canvas.requestPaint() } }

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true
        renderStrategy: Canvas.Cooperative
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const r = Math.min(width, height) / 2 - ring.thickness / 2 - 1
            const cx = width / 2, cy = height / 2
            const gap = ring.segments.length > 1 ? Math.min(.05, 1.2 / ring.segments.length / 6) : 0
            ctx.lineWidth = ring.thickness
            ctx.lineCap = "round"
            let at = -Math.PI / 2
            for (let i = 0; i < ring.segments.length; ++i) {
                const s = ring.segments[i]
                const sweep = ring.total > 0 ? 2 * Math.PI * s.focuses / ring.total : 0
                const from = at + gap, to = at + sweep - gap
                const share = s.state === "done" ? 1 : s.focuses > 0 ? Math.min(1, s.done / s.focuses) : 0
                ctx.strokeStyle = s.state === "today" ? Qt.alpha(roles.accent, .3) : Qt.alpha(roles.text, i === ring.hovered ? .2 : .09)
                ctx.beginPath(); ctx.arc(cx, cy, r, from, Math.max(from, to)); ctx.stroke()
                if (share > 0 && s.state !== "skipped") {
                    ctx.strokeStyle = roles.accent
                    ctx.beginPath(); ctx.arc(cx, cy, r, from, from + Math.max(0, to - from) * share); ctx.stroke()
                }
                at += sweep
            }
        }
    }
    Column {
        anchors.centerIn: parent
        AppText {
            anchors.horizontalCenter: parent.horizontalCenter
            text: ring.done
            font.family: Ui.displayFamily
            font.pixelSize: Math.round(ring.width * .24)
            font.weight: Font.DemiBold
        }
        AppText {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("of %1").arg(ring.total)
            muted: true
            font.pixelSize: Ui.caption
        }
    }
}
