import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Your own folders, one for each subject or one for the whole plan, and how
// well what is in them covers the syllabus, as Claude sees it. The PDFs are
// only read, never changed.
Item {
    id: page
    property var app
    readonly property var view: shelf.view
    readonly property bool working: shelf.busy !== ""
    property var open: ({})       // subjects shown with their topics
    property int at: 0
    function move(by) { scroll.flick(0, -by * 600) }
    function run() { working ? shelf.cancel() : shelf.check() }
    function toggle(id) {
        const next = Object.assign({}, open)
        next[id] = !next[id]
        open = next
    }
    function share(n) { return (view.topics || 0) > 0 ? n / view.topics : 0 }
    readonly property int covered: (view.good || 0) + (view.linked || 0)
    readonly property color good: roles.success
    readonly property color partial: roles.warning
    readonly property color none: roles.danger

    component Chip: Rectangle {
        id: chip
        property string coverage
        readonly property var info: ({
            good: [qsTr("Well covered"), page.good],
            linked: [qsTr("Linked by you"), roles.accent],
            partial: [qsTr("Partly"), page.partial],
            none: [qsTr("Not covered"), page.none],
            unknown: [qsTr("To check"), roles.textMuted],
            nofolder: [qsTr("No folder"), roles.textMuted]
        })[coverage] || ["", roles.textMuted]
        implicitWidth: label.implicitWidth + Ui.px(20)
        implicitHeight: label.implicitHeight + Ui.px(8)
        radius: height / 2
        color: Qt.alpha(info[1], .14)
        AppText { id: label; anchors.centerIn: parent; text: chip.info[0]; color: chip.info[1]; font.pixelSize: Ui.caption; font.weight: Font.DemiBold }
    }

    // How the topics are covered, as one bar.
    component Spread: Item {
        id: spread
        property int good
        property int linked
        property int partial
        property int none
        property int total
        implicitHeight: Ui.px(8)
        Rectangle { anchors.fill: parent; radius: height / 2; color: Qt.alpha(roles.text, .08) }
        Row {
            anchors.fill: parent
            Repeater {
                model: [[spread.good, page.good], [spread.linked, roles.accent], [spread.partial, page.partial], [spread.none, page.none]]
                Rectangle {
                    required property var modelData
                    width: spread.total > 0 ? spread.width * modelData[0] / spread.total : 0
                    height: spread.height
                    color: modelData[1]
                    visible: width > 0
                }
            }
        }
        clip: true
    }

    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        anchors.rightMargin: Ui.margin - gutter
        readonly property int gutter: Ui.px(12)
        contentHeight: column.implicitHeight + Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}

        ColumnLayout {
            id: column
            objectName: "materialsColumn"
            width: scroll.width - scroll.gutter
            spacing: Ui.px(18)

            PageHead {
                eyebrow: qsTr("Your PDFs")
                title: qsTr("Materials")
                subtitle: qsTr("Choose a folder for each subject, or one for the whole plan. Claude can then tell how well they cover the syllabus.")
                AppButton {
                    objectName: "materialsRun"
                    visible: backend.hasPlan && !!page.view.any
                    primary: !page.working
                    glyph: page.working ? G.close : G.ai
                    enabled: page.working || (page.view.unchecked || 0) > 0
                    text: page.working ? qsTr("Stop") : (page.view.unchecked || 0) > 0 ? qsTr("Check %Ln new PDFs", "", page.view.unchecked) : qsTr("All checked")
                    onClicked: page.run()
                }
            }

            // No plan: the folders go by its subjects.
            Card {
                visible: !backend.hasPlan
                AppText { text: qsTr("Import a notice first"); font.weight: Font.DemiBold; font.pixelSize: Ui.heading }
                AppText { Layout.fillWidth: true; text: qsTr("Folders are chosen subject by subject, so they come once the plan has its syllabus."); muted: true; wrapMode: Text.Wrap }
                AppButton { primary: true; text: qsTr("Import the notice"); onClicked: page.app.push("import") }
            }

            // At work: reading, then Claude.
            Card {
                visible: page.working
                accented: true
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(12)
                    BusyIndicator { running: page.working; implicitWidth: Ui.px(26); implicitHeight: Ui.px(26) }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(2)
                        AppText { Layout.fillWidth: true; font.weight: Font.DemiBold
                            text: shelf.busy === "reading" ? qsTr("Reading the PDFs' contents") : qsTr("Claude is checking what they cover") }
                        AppText { Layout.fillWidth: true; muted: true; small: true
                            text: shelf.busy === "reading" ? qsTr("%1 of %2 files, on this computer").arg(shelf.done).arg(shelf.total)
                                                           : qsTr("%1 of %2 parts answered. You can keep studying meanwhile.").arg(shelf.done).arg(shelf.total) }
                    }
                }
                Meter { drawn: true; share: shelf.total > 0 ? shelf.done / shelf.total : 0 }
            }

            AppText {
                visible: shelf.problem !== ""
                Layout.fillWidth: true
                text: shelf.problem
                color: roles.warning
                wrapMode: Text.Wrap
            }

            // The whole picture.
            Card {
                visible: backend.hasPlan && !!page.view.any
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(24)
                    ColumnLayout {
                        spacing: 0
                        AppText {
                            text: Math.round(100 * page.share(page.covered)) + "%"
                            font.family: Ui.displayFamily
                            font.pixelSize: Ui.display
                            font.weight: Font.DemiBold
                            font.letterSpacing: -1
                        }
                        AppText { text: qsTr("of the topics well covered"); muted: true; small: true }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: Ui.narrow ? 2 : 4
                        columnSpacing: Ui.px(20)
                        rowSpacing: Ui.px(10)
                        Repeater {
                            model: [[page.view.good || 0, qsTr("well covered"), page.good], [page.view.linked || 0, qsTr("linked by you"), roles.accent],
                                    [page.view.partial || 0, qsTr("partly"), page.partial], [page.view.none || 0, qsTr("not covered"), page.none]]
                            ColumnLayout {
                                required property var modelData
                                spacing: Ui.px(2)
                                RowLayout {
                                    spacing: Ui.px(6)
                                    Rectangle { width: Ui.px(8); height: width; radius: width / 2; color: modelData[2] }
                                    AppText { text: modelData[0]; font.weight: Font.Bold; font.pixelSize: Ui.heading }
                                }
                                AppText { text: modelData[1]; muted: true; small: true }
                            }
                        }
                    }
                }
                Spread {
                    Layout.fillWidth: true
                    good: page.view.good || 0; linked: page.view.linked || 0; partial: page.view.partial || 0; none: page.view.none || 0; total: page.view.topics || 0
                }
                AppText {
                    Layout.fillWidth: true
                    muted: true
                    small: true
                    wrapMode: Text.Wrap
                    text: (page.view.unchecked || 0) > 0
                          ? qsTr("%Ln PDFs not checked yet. Checking them takes about %1 min; the ones already checked are never read again.", "", page.view.unchecked).arg(page.view.minutes || 1)
                          : qsTr("%Ln PDFs, all checked. Add a PDF to a folder and only it is checked.", "", page.view.files || 0)
                }
            }

            // One folder for everything.
            Card {
                visible: backend.hasPlan
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(14)
                    Rectangle {
                        width: Ui.px(40); height: width; radius: Ui.corner + 2
                        color: Qt.alpha(roles.accent, .14)
                        Icon { anchors.centerIn: parent; glyph: G.folder; color: roles.accent }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(2)
                        AppText { Layout.fillWidth: true; text: qsTr("The whole plan"); font.weight: Font.DemiBold }
                        AppText {
                            Layout.fillWidth: true
                            text: page.view.general ? qsTr("%1 · %Ln PDFs", "", page.view.generalFiles || 0).arg(page.view.general) : qsTr("Optional: one folder with everything, checked against every subject")
                            muted: true; small: true; elide: Text.ElideMiddle
                        }
                    }
                    AppButton { visible: !!page.view.general; quiet: true; glyph: G.open; onClicked: shelf.openFolder(0); Accessible.name: qsTr("Open the folder") }
                    AppButton { visible: !!page.view.general; quiet: true; glyph: G.close; onClicked: shelf.clearFolder(0); Accessible.name: qsTr("Remove the folder") }
                    AppButton { objectName: "generalFolder"; glyph: G.folderPlus; text: page.view.general ? qsTr("Change") : qsTr("Choose"); onClicked: shelf.chooseFolder(0) }
                }
            }

            SectionHead {
                visible: backend.hasPlan
                Layout.topMargin: Ui.px(8)
                title: qsTr("By subject")
                detail: qsTr("A folder of its own, or the plan's")
            }

            Repeater {
                model: backend.hasPlan ? (page.view.subjects || []) : []
                delegate: Card {
                    id: subject
                    required property var modelData
                    readonly property bool expanded: !!page.open[modelData.id]
                    padding: Ui.px(18)
                    spacing: Ui.px(12)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(14)
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Ui.px(3)
                            AppText { Layout.fillWidth: true; text: subject.modelData.label; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                            AppText {
                                Layout.fillWidth: true
                                muted: true; small: true; elide: Text.ElideMiddle
                                text: subject.modelData.folder ? qsTr("%1 · %Ln PDFs", "", subject.modelData.own).arg(subject.modelData.folder)
                                    : page.view.general ? qsTr("Uses the plan's folder") : qsTr("No folder yet")
                            }
                        }
                        AppText {
                            visible: subject.modelData.files > 0
                            text: qsTr("%1 of %2").arg(subject.modelData.good + subject.modelData.linked).arg(subject.modelData.topics)
                            muted: true; small: true
                        }
                        AppButton { visible: !!subject.modelData.folder; quiet: true; glyph: G.open; onClicked: shelf.openFolder(subject.modelData.id); Accessible.name: qsTr("Open the folder") }
                        AppButton { visible: !!subject.modelData.folder; quiet: true; glyph: G.close; onClicked: shelf.clearFolder(subject.modelData.id); Accessible.name: qsTr("Remove the folder") }
                        AppButton { glyph: G.folderPlus; text: subject.modelData.folder ? qsTr("Change") : qsTr("Choose"); onClicked: shelf.chooseFolder(subject.modelData.id) }
                        AppButton { quiet: true; glyph: G.chevronRight; rotation: subject.expanded ? 90 : 0; onClicked: page.toggle(subject.modelData.id); Accessible.name: qsTr("Topics")
                            Behavior on rotation { NumberAnimation { duration: Ui.fast } } }
                    }
                    Spread {
                        Layout.fillWidth: true
                        good: subject.modelData.good; linked: subject.modelData.linked; partial: subject.modelData.partial; none: subject.modelData.none; total: subject.modelData.topics
                    }
                    ColumnLayout {
                        visible: subject.expanded
                        Layout.fillWidth: true
                        spacing: 0
                        Repeater {
                            model: subject.expanded ? (page.view, shelf.topicsOf(subject.modelData.id)) : []
                            delegate: Item {
                                id: topicRow
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: Ui.px(42)
                                RowGround { lined: true; onClicked: page.app.openMaterials(topicRow.modelData.topic, topicRow.modelData.name) }
                                AppText {
                                    anchors.left: parent.left
                                    anchors.leftMargin: Ui.px(10)
                                    anchors.right: files.left
                                    anchors.rightMargin: Ui.px(10)
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: topicRow.modelData.name
                                }
                                AppText {
                                    id: files
                                    anchors.right: chip.left
                                    anchors.rightMargin: Ui.px(10)
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: topicRow.modelData.files > 0
                                    text: qsTr("%Ln PDFs", "", topicRow.modelData.files)
                                    muted: true; small: true
                                }
                                Chip {
                                    id: chip
                                    anchors.right: parent.right
                                    anchors.rightMargin: Ui.px(10)
                                    anchors.verticalCenter: parent.verticalCenter
                                    coverage: topicRow.modelData.coverage
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
