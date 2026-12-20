import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// What a newer document changes in the plan: before and after, each with its
// mark. Nothing is applied until the whole is confirmed.
GridLayout {
    id: view
    property var app
    readonly property var about: importer.view
    readonly property var row: list.count && list.currentIndex >= 0 && list.currentIndex < importer.rows.count && importer.rows.revision >= 0 ? importer.rows.at(list.currentIndex) : null
    readonly property bool change: row !== null && row.row === "change"
    columns: Ui.wide ? 2 : 1
    columnSpacing: Ui.px(36)
    rowSpacing: Ui.px(16)

    function load() { list.currentIndex = -1; list.positionViewAtBeginning(); move(1) }
    function move(by) {
        for (let i = list.currentIndex + by; i >= 0 && i < list.count; i += by)
            if (importer.rows.at(i).row === "change") {
                list.currentIndex = i
                // The heading of the first one stays in sight.
                if (i === 1)
                    list.positionViewAtBeginning()
                return
            }
    }
    function toggle() { if (change) importer.toggle(row.change) }
    function page() { importer.showPage(change && row.quotes.length ? row.quotes[0].page : 1) }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 58
        spacing: 0
        AppText { Layout.fillWidth: true; text: qsTr("What changes in the plan"); font.pixelSize: Ui.title; font.bold: true }
        AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(3); text: [view.about.plan, view.about.chosenText].filter(t => t).join(", "); muted: true; wrapMode: Text.Wrap }
        AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(8); visible: text !== ""; text: view.about.alarm || ""; color: roles.warning; wrapMode: Text.Wrap }
        AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(16); visible: list.count === 0; text: qsTr("This document changes nothing that is in your plan."); wrapMode: Text.Wrap }
        ListView {
            id: list
            objectName: "changeList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Ui.px(12)
            clip: true
            model: importer.amending ? importer.rows : null
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollMark {}
            delegate: Item {
                id: item
                required property var row
                required property int index
                readonly property bool head: row.row === "group"
                readonly property bool off: !head && !row.on
                width: ListView.view.width - Ui.px(8)
                height: Ui.px(head ? 42 : 30)
                Accessible.role: head ? Accessible.Heading : Accessible.CheckBox
                Accessible.name: row.name + ", " + (row.detail || "")
                Accessible.checked: !head && (row.on || false)
                RowGround { visible: !item.head; cursor: item.ListView.isCurrentItem; onClicked: list.currentIndex = item.index; onDoubleClicked: view.toggle() }
                Rectangle {
                    id: box
                    visible: !item.head
                    x: Ui.px(9)
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Ui.px(9)
                    width: Ui.px(13)
                    height: width
                    color: item.off ? "transparent" : roles.accent
                    border.color: item.off ? roles.control : roles.accent
                    TapHandler { onTapped: { list.currentIndex = item.index; view.toggle() } }
                }
                AppText {
                    id: sign
                    visible: !item.head
                    anchors.left: box.right
                    anchors.leftMargin: Ui.px(10)
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Ui.px(7)
                    width: Ui.px(14)
                    text: item.head ? "" : item.row.sign
                    muted: true
                }
                AppText {
                    anchors.left: item.head ? parent.left : sign.right
                    anchors.leftMargin: Ui.px(item.head ? 9 : 2)
                    anchors.right: detail.left
                    anchors.rightMargin: Ui.px(10)
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Ui.px(7)
                    text: item.row.name
                    font.bold: item.head
                    color: item.off ? roles.textMuted : !item.head && item.row.doubt ? roles.warning : roles.text
                }
                AppText {
                    id: detail
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(9)
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Ui.px(7)
                    width: Math.min(implicitWidth, item.width * .6)
                    text: item.row.detail || ""
                    muted: true
                    small: true
                }
            }
        }
    }
    Flickable {
        Layout.fillWidth: true
        Layout.fillHeight: Ui.wide
        Layout.preferredWidth: 42
        Layout.preferredHeight: Ui.wide ? -1 : view.height * .45
        contentHeight: aside.implicitHeight + Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}
        component Part: ColumnLayout {
            id: part
            property string label
            property string text
            visible: text !== ""
            Layout.fillWidth: true
            spacing: Ui.px(2)
            AppText { text: part.label; muted: true; small: true }
            AppText { Layout.fillWidth: true; text: part.text; wrapMode: Text.Wrap }
        }
        ColumnLayout {
            id: aside
            width: parent.width - Ui.px(10)
            spacing: Ui.px(12)
            AppText { Layout.fillWidth: true; visible: view.change; text: view.change ? view.row.what + (view.row.field ? ", " + view.row.field : "") : ""; font.bold: true; font.pixelSize: Math.round(Ui.base * 1.25); wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; visible: text !== ""; text: view.change ? view.row.doubt : ""; color: roles.warning; wrapMode: Text.Wrap }
            Part { label: qsTr("About"); text: view.change && view.row.title !== view.row.before && view.row.title !== view.row.after && view.row.title !== view.row.field ? view.row.title : "" }
            Part { label: qsTr("Before"); text: view.change ? view.row.before : "" }
            Part { label: qsTr("After"); text: view.change ? view.row.after : "" }
            Part { label: qsTr("Topics"); text: view.change ? view.row.topics : "" }
            Repeater {
                model: view.change ? view.row.quotes : []
                delegate: Part { required property var modelData; label: modelData.page > 0 ? qsTr("In the document, page %1").arg(modelData.page) : qsTr("In the document"); text: view.row && modelData.text !== view.row.after ? modelData.text : modelData.page > 0 ? qsTr("the same text") : "" }
            }
            Flow {
                Layout.fillWidth: true
                spacing: Ui.px(10)
                AppButton { visible: view.change; text: view.change && view.row.on ? qsTr("Leave this out") : qsTr("Accept this"); key: "Enter"; onClicked: view.toggle() }
                AppButton { visible: view.about.hasPages || false; text: qsTr("See the page"); key: "O"; onClicked: view.page() }
            }
            AppText { visible: (view.about.warnings || []).length > 0; Layout.topMargin: Ui.px(12); text: qsTr("Worth knowing"); font.bold: true }
            Repeater {
                model: view.about.warnings || []
                delegate: AppText { required property string modelData; Layout.fillWidth: true; text: modelData; muted: true; small: true; wrapMode: Text.Wrap }
            }
            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(12)
                spacing: Ui.px(10)
                AppButton { objectName: "applyChanges"; visible: view.about.chosen > 0; primary: true; text: qsTr("Update the plan"); key: "Ctrl+Enter"; onClicked: view.app.saveForm() }
                AppButton { text: view.about.full ? qsTr("Read as a list of changes") : qsTr("Read as a whole notice"); onClicked: view.app.confirmReadAgain(!view.about.full) }
                AppButton { text: view.about.chosen > 0 ? qsTr("Give up") : qsTr("Close"); onClicked: view.about.chosen > 0 ? view.app.confirmDiscardImport() : importer.discard() }
            }
        }
    }
}
