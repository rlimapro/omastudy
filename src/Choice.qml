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
    property int measured: 0   // bumped as an option's width changes
    readonly property real line: {
        measured
        let sum = -row.spacing
        for (let i = 0; i < repeater.count; ++i)
            sum += (repeater.itemAt(i)?.implicitWidth || 0) + row.spacing
        return Math.max(0, sum)
    }
    implicitWidth: Math.ceil(line) + Ui.px(8) + 1
    implicitHeight: row.implicitHeight + Ui.px(8)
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

    // A segmented control: a soft track holding the options, the chosen one
    // lifted on it.
    Rectangle {
        id: track
        width: Math.min(choice.width, row.childrenRect.width) + Ui.px(8)
        height: row.childrenRect.height + Ui.px(8)
        radius: Ui.corner + Ui.px(3)
        color: Qt.alpha(roles.text, .06)
        border.width: choice.activeFocus ? 2 : 1
        border.color: choice.activeFocus ? Qt.alpha(roles.accent, .7) : Ui.line
    }
    Flow {
        id: row
        x: Ui.px(4)
        y: Ui.px(4)
        width: Math.max(0, choice.width - Ui.px(8))
        spacing: Ui.px(2)
        Repeater {
            id: repeater
            model: choice.options
            delegate: Rectangle {
                id: option
                required property var modelData
                required property int index
                readonly property bool on: modelData.value === choice.value
                implicitWidth: content.implicitWidth + Ui.px(choice.numbered ? 20 : 26)
                onImplicitWidthChanged: choice.measured++
                implicitHeight: content.implicitHeight + Ui.px(12)
                color: on ? roles.accent : area.containsMouse ? Qt.alpha(roles.text, .08) : "transparent"
                radius: Ui.corner
                Behavior on color { ColorAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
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
                        color: option.on ? roles.onAccent : area.containsMouse ? roles.text : Qt.alpha(roles.text, .8)
                        font.weight: option.on ? Font.DemiBold : Font.Medium
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: choice.picked(option.modelData.value)
                }
            }
        }
    }
}
