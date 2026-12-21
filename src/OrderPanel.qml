import QtQuick
import QtQuick.Layouts

// The order suggested for each subject. Nothing changes before the yes.
Panel {
    id: panel
    title: qsTr("An order to study in")
    subtitle: qsTr("New topics come in this order within their subject. You can move any of them later, in Syllabus.")
    width: Math.min(Ui.px(640), parent.width - 32)
    enterAccepts: notebook.orders.some(o => o.on)
    onAccepted: { close(); notebook.acceptOrders() }
    Repeater {
        model: notebook.orders
        delegate: ColumnLayout {
            id: one
            required property var modelData
            required property int index
            Layout.fillWidth: true
            Layout.bottomMargin: Ui.px(8)
            spacing: Ui.px(6)
            AppCheck { Layout.fillWidth: true; text: one.modelData.name; checked: one.modelData.on; font.bold: true; onToggled: { notebook.toggleOrder(one.index); checked = Qt.binding(() => one.modelData.on) } }
            AppText { Layout.fillWidth: true; Layout.leftMargin: Ui.px(24); visible: text !== ""; text: one.modelData.why; muted: true; small: true; wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; Layout.leftMargin: Ui.px(24); text: one.modelData.topics.map((t, i) => (i + 1) + ". " + t).join("\n"); muted: !one.modelData.on; wrapMode: Text.Wrap; lineHeight: 1.2 }
        }
    }
    buttons: [
        AppButton { objectName: "acceptOrder"; primary: true; enabled: panel.enterAccepts; text: qsTr("Use this order"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { text: qsTr("Decide later"); key: "Esc"; onClicked: panel.close() },
        AppButton { text: qsTr("Throw it away"); onClicked: { panel.close(); notebook.dropOrders() } }
    ]
}
