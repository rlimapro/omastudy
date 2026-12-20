import QtQuick
import QtQuick.Layouts

// What the material is written from, and the ways to add to it.
ColumnLayout {
    id: box
    property var app
    readonly property bool here: library.busy !== "" && library.busyTopic === library.current.topic
    spacing: Ui.px(8)
    AppText { text: qsTr("Sources"); font.bold: true }
    AppText { visible: (library.current.sources || []).length === 0; text: qsTr("None yet."); muted: true }
    Repeater {
        model: library.current.sources || []
        delegate: RowLayout {
            id: line
            required property var modelData
            Layout.fillWidth: true
            spacing: Ui.px(12)
            AppText { Layout.fillWidth: true; text: line.modelData.title }
            AppText { text: line.modelData.detail; muted: true; small: true }
            AppButton { visible: line.modelData.pdf; bare: true; text: qsTr("Read"); onClicked: box.app.readPdf(line.modelData.source) }
            AppButton { visible: line.modelData.url !== ""; bare: true; text: qsTr("Open the page"); onClicked: Qt.openUrlExternally(line.modelData.url) }
            AppButton { bare: true; text: qsTr("Remove"); onClicked: library.removeSource(line.modelData.source) }
        }
    }
    Repeater {
        model: library.offers
        delegate: ColumnLayout {
            id: offer
            required property var modelData
            Layout.fillWidth: true
            spacing: Ui.px(2)
            AppText { Layout.fillWidth: true; text: offer.modelData.title; wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; text: [offer.modelData.who, offer.modelData.why].filter(t => t).join(". "); muted: true; small: true; wrapMode: Text.Wrap }
            Flow {
                Layout.fillWidth: true
                spacing: Ui.px(14)
                AppButton { visible: offer.modelData.allowed; enabled: library.busy === ""; bare: true; text: qsTr("Add it"); onClicked: library.download(offer.modelData.url, offer.modelData.title) }
                AppButton { bare: true; text: offer.modelData.url; onClicked: Qt.openUrlExternally(offer.modelData.url) }
            }
        }
    }
    Flow {
        Layout.fillWidth: true
        spacing: Ui.px(10)
        AppButton { text: qsTr("Attach a PDF"); key: "Shift+A"; onClicked: library.attach() }
        AppButton { text: qsTr("Paste a text"); onClicked: box.app.writeOn("source", {}, "") }
        AppButton { enabled: library.busy === ""; text: qsTr("Find official ones"); key: "B"; onClicked: box.app.withClaude(() => library.findSources()) }
    }
    AppText { Layout.fillWidth: true; visible: text !== ""; text: box.here ? ({ sources: qsTr("Claude is looking for official pages, %1"), download: qsTr("Downloading, %1"), material: qsTr("Claude is writing the material, %1. You can leave this screen.") })[library.busy]?.arg(Ui.clock(library.seconds)) || "" : library.error; color: box.here ? roles.textMuted : roles.warning; wrapMode: Text.Wrap }
}
