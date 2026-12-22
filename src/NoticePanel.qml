import QtQuick
import QtQuick.Layouts

// The plan studies by the last notice: when the new one comes out, the best
// is to import it over the plan, which shows each change before making it.
Panel {
    id: panel
    property var app
    title: qsTr("Is the notice out?")
    subtitle: qsTr("“%1” studies by the last notice, with no exam date.").arg(backend.plan.name || "")
    onAccepted: { close(); app.importOver() }
    AppText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: qsTr("Import the new notice over this plan: Claude reads it, and you see what changes, new topics, weights and dates, before it is made. What you have studied stays.")
    }
    AppText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        muted: true
        small: true
        text: qsTr("If the syllabus is the same, you may only say it is out and give the exam date.")
    }
    buttons: [AppButton { objectName: "importOver"; primary: true; text: qsTr("Import the new notice"); key: "Enter"; onClicked: panel.accepted() },
              AppButton { objectName: "onlyOut"; text: qsTr("Only say it is out"); onClicked: { panel.close(); panel.app.noticeOut() } },
              AppButton { text: qsTr("Not yet"); key: "Esc"; onClicked: panel.close() }]
}
