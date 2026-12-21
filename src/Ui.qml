pragma Singleton
import QtQuick

// Sizes, all growing with Omarchy's text size, and how wide the window is.
QtObject {
    property real windowWidth: 1120
    property real windowHeight: 700

    readonly property int unit: theme.textSize      // what everything grows with
    readonly property int base: unit + 1
    readonly property int small: Math.max(11, unit)
    readonly property int title: Math.round(unit * 1.85)
    readonly property int corner: Math.min(4, theme.radius)

    // The menu on the side: with names, or only numbers when room is short.
    readonly property bool named: windowWidth >= px(1000)
    readonly property int menu: named ? px(196) : px(windowWidth < px(600) ? 42 : 54)
    readonly property real pane: windowWidth - menu
    // Every page is the same column, in the middle of what the menu leaves.
    readonly property int measure: Math.min(pane, px(1000))

    readonly property bool wide: pane >= px(790)     // two things fit side by side
    readonly property bool narrow: pane < px(580)
    readonly property bool low: windowHeight < px(560)
    readonly property int margin: narrow ? px(16) : wide ? px(36) : px(26)
    readonly property int inset: px(12)              // of a row, whose words stand in line with the title

    function px(value) { return Math.round(value * unit / 12) }
    // "25 min", "4h30", "4:30" or plain minutes; -1 for anything else.
    function minutes(text) {
        const match = text.trim().toLowerCase().match(/^(?:(\d{1,2})\s*[h:]\s*(\d{0,2})|(\d{1,4}))\s*(?:min|m)?$/)
        if (!match)
            return -1
        const value = match[3] !== undefined ? Number(match[3]) : Number(match[1]) * 60 + Number(match[2] || 0)
        return value <= 1440 ? value : -1
    }
    function hours(value) {
        return Math.floor(value / 60) + "h" + String(value % 60).padStart(2, "0")
    }
    function clock(secs) {
        const s = Math.max(0, secs), h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60
        const tail = String(s % 60).padStart(2, "0")
        return h ? h + ":" + String(m).padStart(2, "0") + ":" + tail : String(m).padStart(2, "0") + ":" + tail
    }
}
