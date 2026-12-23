pragma Singleton
import QtQuick

// Sizes, all growing with Omarchy's text size, and how wide the window is.
QtObject {
    property real windowWidth: 1120
    property real windowHeight: 700

    readonly property int unit: theme.textSize      // what everything grows with
    readonly property int base: unit + 2
    readonly property int small: Math.max(11, unit)
    readonly property int caption: Math.max(10, unit - 1)
    readonly property int heading: Math.round(unit * 1.35)
    readonly property int title: Math.round(unit * 2.1)
    readonly property int display: Math.round(unit * 3.6)

    // A refined, web-like look (the user's wish, over Omarchy's square
    // corners): soft corners, cards that lift a little off the page, and a
    // sans-serif face. The colours still come from the theme.
    readonly property string family: "Inter"
    readonly property string displayFamily: "Inter Display"
    readonly property string icons: "JetBrainsMono Nerd Font"
    readonly property int corner: px(8)              // controls and rows
    readonly property int radius: px(14)             // cards
    readonly property int panelRadius: px(18)
    readonly property color line: Qt.alpha(roles.text, .08)
    readonly property color lineStrong: Qt.alpha(roles.text, .14)
    readonly property color hover: Qt.alpha(roles.text, .05)
    readonly property color raised: Qt.tint(roles.background, Qt.alpha(roles.text, .045))
    readonly property color sunken: Qt.tint(roles.background, Qt.alpha("#000000", .18))
    readonly property int fast: 120
    readonly property int calm: 220

    // The menu on the side: with names, or only numbers when room is short.
    readonly property bool named: windowWidth >= px(1000)
    readonly property int menu: named ? px(232) : px(windowWidth < px(600) ? 56 : 68)
    readonly property real pane: windowWidth - menu
    // Every page is the same column, in the middle of what the menu leaves.
    readonly property int measure: Math.min(pane, px(1080))

    readonly property bool wide: pane >= px(790)     // two things fit side by side
    readonly property bool narrow: pane < px(580)
    readonly property bool low: windowHeight < px(560)
    readonly property int margin: narrow ? px(18) : wide ? px(44) : px(30)
    readonly property int inset: px(14)              // of a row, whose words stand in line with the title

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
