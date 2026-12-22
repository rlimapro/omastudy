import QtQuick
import QtQuick.Layouts

// The plan's first linking goes to Claude, so it is asked, once. Not now,
// or Escape, leaves it for Space in Materials, or the M of a topic.
Panel {
    id: panel
    property var app
    property bool chosen: false
    title: qsTr("Link your PDFs to the topics?")
    subtitle: backend.plan.name || ""
    onAboutToShow: chosen = false
    onAccepted: { chosen = true; close(); library.start() }
    onClosed: if (!chosen) library.notNow()
    AppText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: qsTr("Your %Ln PDFs are already read. Claude can now find which of them, and which pages, go with each topic of the plan, to open with M on a focus.", "", library.view.files || 0)
    }
    AppText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        muted: true
        small: true
        text: qsTr("It takes a few minutes and a small part of your Claude plan; you may go on studying meanwhile. Not now: link them whenever you like, in Materials (6) with Space.")
    }
    buttons: [AppButton { objectName: "linkOffer"; primary: true; text: qsTr("Link now"); key: "Enter"; onClicked: panel.accepted() },
              AppButton { objectName: "notNow"; text: qsTr("Not now"); key: "Esc"; onClicked: panel.close() }]
}
