import QtQuick
import QtQuick.Layouts

// A topic's PDFs: what you linked, what Claude found, and any other PDF of
// the folders to link by hand, with the page to open it at.
Panel {
    id: panel
    property var app
    property int topic: 0
    property string name
    property bool adding: false
    property string filter
    property var files: []
    property var found: []
    readonly property string coverage: topic ? (shelf.view, shelf.coverageOf(topic)) : ""
    enterAccepts: false

    function openFor(t, n) {
        topic = t
        name = n
        adding = false
        filter = ""
        load()
        open()
    }
    function load() {
        files = topic ? shelf.filesOf(topic) : []
        found = topic && adding ? shelf.candidates(topic, filter) : []
    }
    Connections { target: shelf; function onChanged() { if (panel.opened) panel.load() } }

    title: name
    subtitle: ({
        good: qsTr("Well covered by your PDFs."),
        linked: qsTr("Linked by you."),
        partial: qsTr("Only partly covered by your PDFs."),
        none: qsTr("None of your PDFs covers it, as far as Claude can tell."),
        unknown: qsTr("Some PDFs weren't checked yet."),
        nofolder: qsTr("Choose a folder for its subject in Materials.")
    })[coverage] || ""

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Ui.px(6)
        visible: !panel.adding
        AppText { visible: panel.files.length === 0; Layout.fillWidth: true; text: qsTr("No PDF for this topic yet."); muted: true }
        Repeater {
            model: panel.adding ? [] : panel.files
            delegate: Rectangle {
                id: file
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: Ui.px(56)
                radius: Ui.corner + 2
                color: area.containsMouse ? Qt.alpha(roles.text, .07) : Qt.alpha(roles.text, .035)
                border.color: Ui.line
                Icon { id: icon; anchors.left: parent.left; anchors.leftMargin: Ui.px(14); anchors.verticalCenter: parent.verticalCenter; glyph: G.pdf; color: file.modelData.missing ? roles.textMuted : roles.danger }
                Column {
                    anchors.left: icon.right
                    anchors.leftMargin: Ui.px(12)
                    anchors.right: actions.left
                    anchors.rightMargin: Ui.px(8)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Ui.px(2)
                    AppText { width: parent.width; text: file.modelData.name; font.weight: Font.Medium }
                    AppText {
                        width: parent.width
                        muted: true
                        small: true
                        text: [file.modelData.folder, file.modelData.page > 0 ? qsTr("from p. %1").arg(file.modelData.page) : "",
                               file.modelData.missing ? qsTr("not in the folder any more") : file.modelData.mine ? qsTr("linked by you") : file.modelData.coverage === "good" ? qsTr("covers it well") : qsTr("covers part of it")].filter(x => x).join(" · ")
                    }
                }
                MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: if (!file.modelData.missing) shelf.open(file.modelData.id) }
                Row {
                    id: actions
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(8)
                    anchors.verticalCenter: parent.verticalCenter
                    AppButton { quiet: true; glyph: G.unlink; onClicked: shelf.unlink(file.modelData.id); Accessible.name: qsTr("Take it off the topic") }
                }
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Ui.px(8)
        visible: panel.adding
        AppField {
            id: search
            Layout.fillWidth: true
            placeholderText: qsTr("Search the PDFs of your folders")
            onTextChanged: { panel.filter = text; panel.load() }
            Keys.onEscapePressed: panel.adding = false
        }
        AppText { visible: panel.found.length === 0; Layout.fillWidth: true; text: qsTr("No PDF found. Is there a folder for this subject?"); muted: true; wrapMode: Text.Wrap }
        Repeater {
            model: panel.adding ? panel.found.slice(0, 60) : []
            delegate: Item {
                id: candidate
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: Ui.px(44)
                RowGround { lined: true; onClicked: { shelf.link(panel.topic, candidate.modelData.path, 0); panel.adding = false; panel.load() } }
                Icon { id: pdf; anchors.left: parent.left; anchors.leftMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; glyph: G.pdf; color: roles.textMuted; size: Ui.base }
                AppText {
                    anchors.left: pdf.right
                    anchors.leftMargin: Ui.px(10)
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(10)
                    anchors.verticalCenter: parent.verticalCenter
                    text: candidate.modelData.name
                    elide: Text.ElideMiddle
                }
            }
        }
    }

    buttons: [
        AppButton { visible: !panel.adding; primary: true; glyph: G.link; text: qsTr("Link a PDF"); onClicked: { panel.adding = true; panel.load(); search.text = ""; search.forceActiveFocus() } },
        AppButton { visible: panel.adding; text: qsTr("Back"); onClicked: { panel.adding = false; panel.load() } },
        AppButton { visible: !panel.adding; quiet: true; text: qsTr("Materials"); onClicked: { panel.close(); panel.app.openMaterialsPage() } },
        AppButton { text: qsTr("Close"); quiet: true; onClicked: panel.close() }
    ]
}
