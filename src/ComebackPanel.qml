import QtQuick
import QtQuick.Layouts

// The exam that came up on the way has passed: the goal may have the focus again.
Panel {
    id: panel
    property bool answered: false
    title: qsTr("The day of the exam has passed")
    onAboutToShow: answered = false
    onAccepted: { answered = true; close(); backend.comeBack() }
    onClosed: if (!answered) backend.comeBackLater()
    AppText { Layout.fillWidth: true; text: qsTr("“%1” is over. Put the focus back on “%2”?").arg(backend.comeback.name || "").arg(backend.comeback.goalName || ""); wrapMode: Text.Wrap }
    AppText { Layout.fillWidth: true; text: qsTr("What only the other exam asked leaves your days, and its plan is archived. What you studied for it stays, and counts for the topics both share."); muted: true; wrapMode: Text.Wrap }
    buttons: [
        AppButton { objectName: "comeback"; primary: true; text: qsTr("Put the focus back"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { text: qsTr("Not now"); key: "Esc"; onClicked: panel.close() }
    ]
}
