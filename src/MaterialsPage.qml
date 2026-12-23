import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The course materials: what was read in the folder, how much of the syllabus
// it covers, and what is left without material or to check.
Item {
    id: page
    property var app
    readonly property var view: library.view
    readonly property bool working: library.busy === "reading" || library.busy === "linking" || library.busy === "checking"
    // The topics to go through, gaps first: Up and Down, Enter shows them.
    readonly property var rows: (view.gaps || []).map(r => Object.assign({ gap: true }, r)).concat(view.doubts || [])
    property int at: 0
    function move(by) { at = Math.max(0, Math.min(rows.length - 1, at + by)) }
    function enter() { const row = rows[at]; if (row) app.openMaterials(row.topic, row.name) }
    function run() { working ? library.pause() : library.start() }
    // Claude judges the links left to check, from the pages they point to.
    readonly property bool canCheck: backend.hasPlan && (view.doubts || []).length > 0 && library.busy === ""
    function check() { library.check() }
    // Space reads what changed in the folder, then links what is left to
    // link: its name says which of the two is the point now.
    readonly property bool toLink: backend.hasPlan && view.files > 0 && !view.looked && (view.topics || 0) > 0
    readonly property string action: { translator.language
        return working ? qsTr("Pause") : library.busy === "paused" ? qsTr("Go on") : !view.files ? qsTr("Read the folder")
             : toLink ? qsTr("Link to the topics") : qsTr("Look for new PDFs") }
    function editFolder() { folderField.forceActiveFocus(); folderField.selectAll() }
    // When the folder was last read, as a day and an hour.
    function when(secs) {
        translator.language
        const at = new Date(secs * 1000)
        return at.toLocaleDateString(Qt.locale(), Locale.ShortFormat) + " " + at.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
    }

    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        anchors.rightMargin: Ui.margin - gutter  // the scroll bar stays out of the column
        readonly property int gutter: Ui.px(12)
        contentHeight: column.implicitHeight + Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}

        ColumnLayout {
            id: column
            objectName: "materialsColumn"
            width: scroll.width - scroll.gutter
            spacing: Ui.px(22)
            PageHead {
                title: qsTr("Materials")
                subtitle: qsTr("The PDFs of your courses, linked to each topic. The files are only read, never changed.")
                AppButton {
                    primary: !page.working
                    key: "Space"
                    objectName: "materialsRun"
                    text: page.action
                    onClicked: page.run()
                }
            }

            // Where the PDFs are read from, changed here or in Settings.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Ui.px(6)
                FormRow {
                    label: qsTr("Folder")
                    AppField {
                        id: folderField
                        objectName: "materialsFolder"
                        Layout.fillWidth: true
                        text: library.folder
                        Accessible.name: qsTr("Folder of materials")
                        Keys.onEscapePressed: { text = Qt.binding(() => library.folder); page.app.rest() }
                        onEditingFinished: {
                            if (text.trim() === "" || !library.setFolder(text))
                                library.setFolder("")
                            text = Qt.binding(() => library.folder)
                        }
                    }
                    AppButton { text: qsTr("Change"); key: "E"; onClicked: page.editFolder() }
                }
                AppText {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    muted: true
                    small: true
                    text: page.view.checked ? qsTr("Last read %1. New or changed PDFs are read on their own, about half a minute after they arrive; Space looks for them now.").arg(page.when(page.view.checked))
                                            : qsTr("Not read yet. One folder for each course, with its PDFs; a blank field goes back to the standard folder.")
                }
            }

            AppText { visible: library.problem !== ""; Layout.fillWidth: true; text: library.problem; color: roles.warning; wrapMode: Text.Wrap }
            AppText {
                visible: !backend.hasPlan && page.view.files > 0 && !page.working
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("The PDFs are read and kept. Once there is a plan, come back and press Space: Claude then links them to its topics.")
            }
            AppText {
                visible: page.toLink && !page.working && library.problem === ""
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("The PDFs are read, but not linked to this plan yet. Space links them to its topics, with Claude: a few minutes, while you use the app. After that, new PDFs are linked on their own.")
            }

            ColumnLayout {
                visible: library.busy !== ""
                Layout.fillWidth: true
                spacing: Ui.px(6)
                Loading {
                    objectName: "materialsLoading"
                    running: page.working
                    paused: library.busy === "paused"
                    name: library.busy === "reading" ? qsTr("Reading the PDFs") : library.busy === "linking" ? qsTr("Linking topics, with Claude")
                        : library.busy === "checking" ? qsTr("Checking links, with Claude") : qsTr("Paused")
                    done: library.done
                    total: library.total
                    secondsLeft: library.left
                }
                AppText { Layout.fillWidth: true; visible: library.current !== ""; text: library.current; muted: true; small: true; elide: Text.ElideMiddle }
                AppText { Layout.fillWidth: true; visible: library.busy !== "checking"; text: qsTr("It is slow the first time, and runs while you use the app. Next times only new or changed files are read."); muted: true; small: true; wrapMode: Text.Wrap }
            }

            AppText {
                visible: !page.view.files && library.busy === "" && library.problem === ""
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Put a folder for each course in the folder above, with its PDFs, and read it. Claude then links each topic to the chapters that teach it; you can change any link.")
            }

            // In numbers
            ColumnLayout {
                visible: page.view.files > 0
                Layout.fillWidth: true
                spacing: Ui.px(8)
                AppText {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("%Ln PDFs read,", "", page.view.files || 0) + " " + qsTr("%Ln chapters and parts in them.", "", page.view.sections || 0)
                          + (page.view.copies ? " " + qsTr("%Ln copies, marked or short, go with their book.", "", page.view.copies) : "")
                }
                AppText {
                    visible: page.view.asked > 0
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("%1 of %2 topics have material.").arg(page.view.linked || 0).arg(page.view.topics || 0)
                          + (page.view.complemented ? " " + qsTr("%Ln use another course too.", "", page.view.complemented) : "")
                }
                FormRow {
                    visible: (page.view.packages || []).length > 1
                    label: qsTr("Main course")
                    Choice {
                        Layout.fillWidth: true
                        label: qsTr("Main course")
                        options: (page.view.packages || []).map(p => ({ value: p.name, text: p.name }))
                        value: page.view.main
                        onPicked: v => library.setMain(v)
                    }
                }
                AppText { visible: (page.view.packages || []).length > 1; Layout.fillWidth: true; text: qsTr("Its PDFs come first. The others complement it, and say so."); muted: true; small: true; wrapMode: Text.Wrap }
            }

            RowLayout {
                visible: page.view.essays > 0
                Layout.fillWidth: true
                spacing: Ui.px(12)
                AppText { Layout.fillWidth: true; text: qsTr("%Ln PDFs for the essays: in the essay task of the day, and in Essays (L).", "", page.view.essays || 0); wrapMode: Text.Wrap }
                AppButton { text: qsTr("See them"); onClicked: page.app.openMaterials(0, "") }
            }

            ColumnLayout {
                visible: (page.view.subjects || []).length > 0 && page.view.asked > 0
                Layout.fillWidth: true
                spacing: Ui.px(10)
                SectionHead { title: qsTr("By subject") }
                Repeater {
                    model: page.view.asked > 0 ? page.view.subjects : []
                    delegate: Meter {
                        required property var modelData
                        name: modelData.name
                        detail: qsTr("%1 of %2").arg(modelData.linked).arg(modelData.topics) + (modelData.complemented ? " · " + qsTr("%Ln complemented", "", modelData.complemented) : "")
                        share: modelData.topics ? modelData.linked / modelData.topics : 0
                        ink: share >= .999 ? roles.success : share >= .6 ? roles.accent : roles.warning
                    }
                }
            }

            ColumnLayout {
                visible: page.rows.length > 0
                Layout.fillWidth: true
                spacing: 0
                SectionHead {
                    Layout.bottomMargin: Ui.px(8)
                    title: qsTr("To look at")
                    detail: [(page.view.gaps || []).length ? qsTr("%Ln without material", "", page.view.gaps.length) : "",
                             (page.view.doubts || []).length ? qsTr("%Ln to check", "", page.view.doubts.length) : ""].filter(t => t).join(" · ")
                }
                RowLayout {
                    visible: page.canCheck
                    Layout.fillWidth: true
                    Layout.bottomMargin: Ui.px(10)
                    spacing: Ui.px(12)
                    AppText {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        muted: true
                        small: true
                        text: qsTr("Claude can check them for you: it reads the linked pages around the topic's words, then keeps, marks as partial or takes off each link. Ctrl+Z undoes it.")
                    }
                    AppButton { objectName: "materialsCheck"; text: qsTr("Check with Claude"); key: "C"; onClicked: page.check() }
                }
                Repeater {
                    model: page.rows
                    delegate: Item {
                        id: line
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        implicitHeight: Ui.px(32)
                        RowGround { cursor: line.index === page.at; onClicked: { page.at = line.index; page.enter() } }
                        AppText { anchors.left: parent.left; anchors.leftMargin: Ui.px(8); anchors.verticalCenter: parent.verticalCenter; width: parent.width - aside.width - Ui.px(26); text: line.modelData.name; elide: Text.ElideRight }
                        AppText {
                            id: aside
                            anchors.right: parent.right; anchors.rightMargin: Ui.px(8); anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, line.width * .45)
                            elide: Text.ElideRight
                            text: (line.modelData.gap ? qsTr("no material") : qsTr("check")) + " · " + line.modelData.subject
                            color: line.modelData.gap ? roles.warning : roles.textMuted
                            small: true
                        }
                    }
                }
            }

            ColumnLayout {
                visible: (page.view.unrelated || []).length > 0 || (page.view.troubled || []).length > 0
                Layout.fillWidth: true
                spacing: Ui.px(6)
                SectionHead { title: qsTr("Left out") }
                Repeater {
                    model: page.view.unrelated || []
                    delegate: AppText { required property var modelData; Layout.fillWidth: true; text: qsTr("%1: nothing of this syllabus").arg(modelData); muted: true; small: true; elide: Text.ElideMiddle }
                }
                Repeater {
                    model: page.view.troubled || []
                    delegate: AppText { required property var modelData; Layout.fillWidth: true; text: modelData.path + ": " + modelData.why; muted: true; small: true; elide: Text.ElideMiddle }
                }
            }
        }
    }
}
