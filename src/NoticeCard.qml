import QtQuick
import QtQuick.Layouts

// Once, on the day the exam date came with the notice: what entered and left
// the plan, and whether it all still fits before the final stretch.
Card {
    id: card
    readonly property var notice: backend.today.notice || ({})
    visible: notice.lines !== undefined
    accented: true
    spacing: Ui.px(10)

    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(8)
        Icon { glyph: G.flag; color: roles.accent; size: Ui.base + 2 }
        AppText { text: qsTr("The notice is out"); font.family: Ui.displayFamily; font.weight: Font.DemiBold }
        HelpTip {
            title: qsTr("After the notice")
            body: qsTr("From the notice on, mock exams are weekly and the final stretch is a fifth of the time left. What the notice brought and you haven't seen yet gets more turns, and the firm subjects keep a few. What doesn't fit is left out, the lightest first; the heaviest of it may still come in short in the final stretch.")
        }
        Item { Layout.fillWidth: true }
        AppButton { bare: true; glyph: G.close; text: qsTr("Got it"); onClicked: backend.dismissNoticeCard() }
    }
    AppText {
        visible: card.notice.same === true
        text: qsTr("The syllabus didn't change.")
        muted: true
    }
    Repeater {
        model: card.notice.lines || []
        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: Ui.px(8)
            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: Ui.px(6)
                implicitWidth: Ui.px(8); implicitHeight: Ui.px(8); radius: width / 2
                color: modelData.tone === "in" ? roles.success : roles.warning
            }
            AppText {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: modelData.label + ": " + modelData.names
            }
        }
    }
    AppText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: card.notice.fitText || ""
        font.weight: Font.DemiBold
        color: card.notice.fits ? roles.success : roles.warning
    }
    AppText {
        Layout.fillWidth: true
        visible: text !== ""
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: card.notice.left || ""
        muted: true
        small: true
    }
}
