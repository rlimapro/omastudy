pragma Singleton
import QtQuick

// Sizes, all growing with Omarchy's text size, and how wide the window is.
QtObject {
    property real windowWidth: 1080
    property real windowHeight: 675

    readonly property int base: theme.textSize
    readonly property int small: Math.max(11, base - 1)
    readonly property int title: Math.round(base * 1.6)
    readonly property int corner: Math.min(4, theme.radius)

    readonly property bool wide: windowWidth >= px(1000)
    readonly property bool narrow: windowWidth < px(640)
    readonly property bool low: windowHeight < px(560)
    readonly property int margin: narrow ? px(16) : px(24)
    readonly property int side: px(345)

    function px(value) { return Math.round(value * base / 12) }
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
