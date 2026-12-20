import QtQuick
import QtQuick.Layouts

Item {
    id: page
    property var app
    property var copies: backend.failure ? backend.backups() : []
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Ui.margin, Ui.px(520))
        spacing: Ui.px(14)
        AppText { Layout.fillWidth: true; text: qsTr("Your data couldn't be opened"); font.pixelSize: Ui.title; font.bold: true; wrapMode: Text.Wrap }
        AppText {
            Layout.fillWidth: true
            text: backend.failure === "newer" ? qsTr("It was written by a newer Omastudy. Update the app.")
                  : backend.failure === "damaged" ? qsTr("The file is damaged. Nothing was changed. A backup can take its place.")
                                                  : qsTr("The file can't be read or written. Check the disk and the folder's permissions.")
            muted: true
            wrapMode: Text.Wrap
        }
        Repeater {
            model: backend.failure === "damaged" ? page.copies.slice(0, 6) : []
            delegate: RowLayout {
                id: copy
                required property var modelData
                Layout.fillWidth: true
                AppText { text: copy.modelData.label; Layout.fillWidth: true }
                AppButton { text: qsTr("Restore"); onClicked: page.app.confirmRestore(copy.modelData) }
            }
        }
        AppText { visible: backend.failure === "damaged" && page.copies.length === 0; text: qsTr("There are no backups."); muted: true }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(10)
            AppButton { primary: true; text: qsTr("Try again"); onClicked: backend.open() }
            AppButton { text: qsTr("Quit"); key: "Q"; onClicked: page.app.close() }
        }
    }
}
