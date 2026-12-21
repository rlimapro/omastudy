import QtQuick

// One of a few, side by side: arrows move between them, and so do digits when
// numbered.
FocusScope {
    id: choice
    property var options: []   // [{ value, text }]
    property var value
    property bool numbered: false
    property string label
    signal picked(var value)

    // A Flow knows no width of its own: this is everything on one line.
    readonly property real line: {
        let sum = -row.spacing
        for (let i = 0; i < repeater.count; ++i)
            sum += (repeater.itemAt(i)?.implicitWidth || 0) + row.spacing
        return Math.max(0, sum)
    }
    implicitWidth: line
    implicitHeight: row.implicitHeight
    activeFocusOnTab: true
    Accessible.role: Accessible.RadioButton
    Accessible.name: label

    function move(by) {
        const at = options.findIndex(o => o.value === value)
        const to = at < 0 ? 0 : Math.max(0, Math.min(options.length - 1, at + by))
        picked(options[to].value)
    }
    Keys.onPressed: event => {
        const back = Qt.application.layoutDirection === Qt.RightToLeft ? Qt.Key_Right : Qt.Key_Left
        if (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
            move(event.key === back ? -1 : 1)
        else if (numbered && event.key >= Qt.Key_1 && event.key < Qt.Key_1 + options.length)
            picked(options[event.key - Qt.Key_1].value)
        else
            return
        event.accepted = true
    }

    Flow {
        id: row
        width: choice.width
        spacing: Ui.px(4)
        Repeater {
            id: repeater
            model: choice.options
            delegate: Rectangle {
                id: option
                required property var modelData
                required property int index
                readonly property bool on: modelData.value === choice.value
                implicitWidth: content.implicitWidth + Ui.px(choice.numbered ? 14 : 20)
                implicitHeight: content.implicitHeight + Ui.px(13)
                color: on ? roles.accent : Qt.alpha(roles.text, area.containsMouse ? .16 : .09)
                border.width: choice.activeFocus && (on || (index === 0 && choice.value === undefined)) ? 2 : 0
                border.color: roles.text
                radius: Ui.corner
                Row {
                    id: content
                    anchors.centerIn: parent
                    spacing: Ui.px(7)
                    KeyCap {
                        visible: choice.numbered
                        key: String(option.index + 1)
                        ink: option.on ? roles.onAccent : roles.textMuted
                        ground: option.on ? Qt.alpha(roles.onAccent, .16) : Qt.alpha(roles.text, .1)
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    AppText {
                        text: option.modelData.text
                        color: option.on ? roles.onAccent : roles.text
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: choice.picked(option.modelData.value)
                }
            }
        }
    }
}
