import QtQuick
import QtQuick.Layouts

// The points seen in a session: the topic's own as pills to switch on and
// off, and a field at the end for a new one. Only what was seen; questions
// and right answers stay with the topic.
ColumnLayout {
    id: field
    property int topic: 0
    property var chosen: []            // names, as typed or as kept
    property var known: []             // the topic's points
    readonly property var all: {
        const names = known.map(p => p.name)
        return names.concat(chosen.filter(n => !names.some(k => field.key(k) === field.key(n))))
    }
    readonly property string typed: entry.text.trim()
    // What is typed and a point already has, accents and case aside.
    readonly property string match: {
        const k = key(typed)
        if (!k)
            return ""
        const same = all.find(n => key(n) === k)
        if (same)
            return same
        return all.find(n => key(n).startsWith(k)) || ""
    }
    spacing: Ui.px(8)

    function key(name) { return String(name).normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().replace(/\s+/g, " ").trim() }
    function isOn(name) { return chosen.some(n => key(n) === key(name)) }
    function toggle(name) { chosen = isOn(name) ? chosen.filter(n => key(n) !== key(name)) : chosen.concat([name]) }
    function load(topicId, names) {
        topic = topicId
        known = topicId ? backend.pointsOf(topicId) : []
        chosen = (names || []).slice()
        entry.text = ""
    }
    function commit() {
        const name = typed.replace(/,+$/, "").trim()
        if (!name)
            return
        const same = all.find(n => key(n) === key(name))
        if (same) {
            if (!isOn(same))
                toggle(same)
        } else {
            chosen = chosen.concat([name])
        }
        entry.text = ""
    }

    RowLayout {
        spacing: Ui.px(6)
        Icon { glyph: G.numbered; size: Ui.small; color: roles.textMuted }
        AppText { text: qsTr("What did you see?"); font.weight: Font.DemiBold; small: true }
        AppText { text: qsTr("optional"); muted: true; font.pixelSize: Ui.caption }
        HelpTip { title: qsTr("Points seen"); body: qsTr("The parts of the topic you went through, in your words: hyphen, paronyms… They only keep what you saw and when, on the topic's page. Questions and right answers stay with the whole topic.") }
    }
    Flow {
        Layout.fillWidth: true
        spacing: Ui.px(6)
        Repeater {
            model: field.all
            delegate: Rectangle {
                id: pill
                required property string modelData
                readonly property bool on: field.isOn(modelData)
                readonly property bool hinted: field.match !== "" && field.key(field.match) === field.key(modelData)
                width: pillRow.implicitWidth + Ui.px(22)
                height: Ui.px(30)
                radius: height / 2
                color: on ? Qt.alpha(roles.accent, .18) : pillHover.hovered ? Ui.hover : Ui.sunken
                border.width: 1
                border.color: on ? Qt.alpha(roles.accent, .6) : hinted ? Qt.alpha(roles.accent, .45) : Ui.line
                Behavior on color { ColorAnimation { duration: Ui.fast } }
                Accessible.role: Accessible.CheckBox
                Accessible.name: modelData
                Accessible.checked: on
                Row {
                    id: pillRow
                    anchors.centerIn: parent
                    spacing: Ui.px(6)
                    Icon { anchors.verticalCenter: parent.verticalCenter; glyph: pill.on ? G.check : G.plus; size: Ui.caption + 1; color: pill.on ? roles.accent : roles.textMuted }
                    AppText { anchors.verticalCenter: parent.verticalCenter; text: pill.modelData; small: true; color: pill.on ? roles.text : roles.textMuted; font.weight: pill.on ? Font.DemiBold : Font.Normal }
                }
                HoverHandler { id: pillHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: field.toggle(pill.modelData) }
            }
        }
        // A new one, typed at the end of the row.
        Rectangle {
            width: Math.max(Ui.px(150), entry.implicitWidth + addIcon.width + Ui.px(30))
            height: Ui.px(30)
            radius: height / 2
            color: "transparent"
            border.width: 1
            border.color: entry.activeFocus ? roles.accent : Qt.alpha(roles.text, .22)
            Icon { id: addIcon; anchors.left: parent.left; anchors.leftMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; glyph: G.plus; size: Ui.caption + 1; color: entry.activeFocus ? roles.accent : roles.textMuted }
            TextInput {
                id: entry
                objectName: "pointEntry"
                anchors.left: addIcon.right
                anchors.leftMargin: Ui.px(6)
                anchors.right: parent.right
                anchors.rightMargin: Ui.px(12)
                anchors.verticalCenter: parent.verticalCenter
                clip: true
                color: roles.text
                selectionColor: Qt.alpha(roles.accent, .35)
                font.family: Ui.family
                font.pixelSize: Ui.small
                maximumLength: 80
                activeFocusOnTab: true
                Accessible.name: qsTr("New point")
                onTextEdited: if (text.endsWith(",")) field.commit()
                Keys.onReturnPressed: event => { if (field.typed) { field.commit(); event.accepted = true } else event.accepted = false }
                Keys.onEnterPressed: event => { if (field.typed) { field.commit(); event.accepted = true } else event.accepted = false }
                Keys.onTabPressed: event => {
                    // Tab takes the point the typing suggests.
                    if (field.match && field.typed) { entry.text = field.match; field.commit(); event.accepted = true } else event.accepted = false
                }
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Backspace && text === "" && field.chosen.length) {
                        field.chosen = field.chosen.slice(0, -1)
                        event.accepted = true
                    }
                }
                AppText {
                    visible: !entry.text
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("New point")
                    small: true
                    muted: true
                }
            }
        }
    }
    AppText {
        visible: field.typed !== "" && field.match !== "" && field.key(field.match) !== field.key(field.typed)
        text: qsTr("Tab: %1").arg(field.match)
        font.pixelSize: Ui.caption
        color: roles.accent
    }
}
