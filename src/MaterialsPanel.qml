import QtQuick
import QtQuick.Layouts

// Where to study one topic: the PDFs linked to it, to open at the page, and
// to set right by hand.
Panel {
    id: panel
    property var app
    property int topic: 0
    property string name
    property var links: []
    property int at: 0
    property bool adding: false
    property var found: []
    property string role: "study"
    readonly property var link: links[at] || null
    // Without a topic: the essays' material, the plan's own, only to open.
    readonly property bool essay: topic === 0
    readonly property bool editing: !adding && !essay && !!link
    title: adding ? qsTr("Link a material") : essay ? qsTr("Essay material") : qsTr("Materials")
    subtitle: name
    firstFocus: adding ? field : null
    enterAccepts: adding ? found.length > 0 : links.length > 0

    function openFor(topic, name) {
        panel.topic = topic
        panel.name = name
        adding = false
        load()
        at = 0
        open()
    }
    function load() {
        links = essay ? library.essayFiles().map(f => ({ essayFile: f.file, section: f.file_title, kindName: f.parts || "", pages: f.pages,
                                                         complement: f.complement, package: f.package, missing: f.missing, partial: false, doubt: false }))
                      : library.linksOf(topic)
        at = Math.max(0, Math.min(at, links.length - 1))
    }
    function add() {
        adding = true
        role = "study"
        field.text = ""
        found = []
        at = 0
        field.forceActiveFocus()
    }
    // The hidden field would keep the keys from the list.
    function back() { adding = false; at = 0; load(); field.focus = false; panel.contentItem.forceActiveFocus() }
    onAccepted: {
        if (adding) {
            const pick = found[at]
            if (pick && library.link(topic, pick.section, pick.file, role))
                back()
        } else if (link) {
            essay ? library.openFile(link.essayFile) : library.open(link.link)
        }
    }
    Connections { target: library; function onChanged() { if (panel.opened && !panel.adding) panel.load() } }

    Shortcut { sequence: "Down"; enabled: panel.opened; onActivated: panel.at = Math.min((panel.adding ? panel.found : panel.links).length - 1, panel.at + 1) }
    Shortcut { sequence: "Up"; enabled: panel.opened; onActivated: panel.at = Math.max(0, panel.at - 1) }
    Shortcut { sequence: "N"; enabled: panel.opened && !panel.adding && !panel.essay; onActivated: panel.add() }
    Shortcut { sequence: "Delete"; enabled: panel.opened && panel.editing; onActivated: library.unlink(panel.link.link) }
    Shortcut { sequence: "E"; enabled: panel.opened && panel.editing; onActivated: library.setRole(panel.link.link, panel.link.role === "review" ? "study" : "review") }
    Shortcut { sequence: "C"; enabled: panel.opened && panel.editing && panel.link.doubt; onActivated: library.confirm(panel.link.link) }
    Shortcut { sequence: "Tab"; enabled: panel.opened && panel.adding; onActivated: panel.role = panel.role === "review" ? "study" : "review" }

    // What linking finds shows here while it goes on.
    readonly property bool working: library.busy === "reading" || library.busy === "linking"
    readonly property bool unlinked: !essay && !working && library.view.files > 0 && !library.view.looked
    Connections {
        target: library
        function onChanged() { if (panel.opened && !panel.adding) panel.load() }
    }

    // The list
    AppText { visible: !panel.adding && panel.links.length === 0; Layout.fillWidth: true; wrapMode: Text.Wrap; muted: true
              text: panel.essay ? qsTr("No material for the essays. A folder of it, read in Materials, shows here.")
                  : panel.working ? qsTr("Claude is linking your PDFs to the topics: %1 of %2. What it finds for this one shows here.").arg(library.done).arg(library.total)
                  : panel.unlinked ? qsTr("Your PDFs are read, but not linked to this plan's topics yet.")
                  : library.view.files ? qsTr("No material for this topic yet. N links one by hand.") : qsTr("No material read yet. Materials (6) reads your folder.") }
    AppText { visible: !panel.adding && panel.unlinked && library.problem !== ""; Layout.fillWidth: true; wrapMode: Text.Wrap; small: true; color: roles.warning; text: library.problem }
    ColumnLayout {
        visible: !panel.adding
        Layout.fillWidth: true
        spacing: 0
        Repeater {
            model: panel.adding ? [] : panel.links
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: text.implicitHeight + Ui.px(14)
                RowGround { cursor: line.index === panel.at; onClicked: { panel.at = line.index; panel.accepted() } }
                ColumnLayout {
                    id: text
                    anchors.left: parent.left; anchors.right: parent.right; anchors.margins: Ui.px(8)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Ui.px(2)
                    AppText {
                        Layout.fillWidth: true
                        text: line.modelData.section || line.modelData.file
                        elide: Text.ElideRight
                        color: line.modelData.missing ? roles.textMuted : roles.text
                        font.strikeout: line.modelData.missing
                    }
                    AppText {
                        Layout.fillWidth: true
                        small: true; muted: true; elide: Text.ElideRight
                        text: [line.modelData.kindName, line.modelData.roleName, line.modelData.pages, line.modelData.section ? line.modelData.file : "",
                               line.modelData.copies ? qsTr("also %1").arg(line.modelData.copies) : ""].filter(t => t).join(" · ")
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Ui.px(6)
                        visible: line.modelData.complement || line.modelData.partial || line.modelData.doubt || line.modelData.missing
                        AppText { visible: line.modelData.complement; small: true; color: roles.accent; text: qsTr("Complemented · %1").arg(line.modelData.package) }
                        AppText { visible: line.modelData.partial; small: true; muted: true; text: qsTr("in part") }
                        AppText { visible: line.modelData.doubt; small: true; color: roles.warning; text: qsTr("check it") }
                        AppText { visible: line.modelData.missing; small: true; color: roles.danger; text: qsTr("not in the folder") }
                    }
                }
            }
        }
    }

    // Adding one by hand
    AppField {
        id: field
        objectName: "materialSearch"
        visible: panel.adding
        Layout.fillWidth: true
        placeholderText: qsTr("Part of the title of a chapter or a file")
        onTextChanged: { panel.found = library.find(text); panel.at = 0 }
    }
    Choice {
        visible: panel.adding
        Layout.fillWidth: true
        label: qsTr("For")
        options: [{ value: "study", text: qsTr("Studying") }, { value: "review", text: qsTr("Reviewing") }]
        value: panel.role
        onPicked: v => panel.role = v
    }
    AppText { visible: panel.adding && field.text.length > 1 && panel.found.length === 0; text: qsTr("Nothing with “%1”.").arg(field.text); muted: true }
    ColumnLayout {
        visible: panel.adding
        Layout.fillWidth: true
        spacing: 0
        Repeater {
            model: panel.adding ? panel.found.slice(0, 10) : []
            delegate: Item {
                id: hit
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: lines.implicitHeight + Ui.px(10)
                RowGround { cursor: hit.index === panel.at; onClicked: { panel.at = hit.index; panel.accepted() } }
                ColumnLayout {
                    id: lines
                    anchors.left: parent.left; anchors.right: parent.right; anchors.margins: Ui.px(8)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 0
                    AppText { Layout.fillWidth: true; text: hit.modelData.name; elide: Text.ElideRight }
                    AppText { Layout.fillWidth: true; text: [hit.modelData.pages, hit.modelData.where].filter(t => t).join(" · "); small: true; muted: true; elide: Text.ElideRight }
                }
            }
        }
    }

    buttons: [
        AppButton { objectName: "linkNow"; visible: !panel.adding && panel.links.length === 0 && panel.unlinked; primary: true; text: qsTr("Link them now"); onClicked: library.start() },
        AppButton { visible: !panel.adding && !!panel.link; primary: true; text: qsTr("Open"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { visible: panel.adding; primary: true; enabled: panel.found.length > 0; text: qsTr("Link"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { visible: panel.adding; text: qsTr("Back"); onClicked: panel.back() },
        AppButton { visible: panel.editing && panel.link.doubt; text: qsTr("It's right"); key: "C"; onClicked: library.confirm(panel.link.link) },
        AppButton { visible: !panel.adding && !panel.essay; text: qsTr("Link one"); key: "N"; onClicked: panel.add() },
        AppButton { visible: panel.editing; text: panel.link && panel.link.role === "review" ? qsTr("For studying") : qsTr("For reviewing"); key: "E"
                    onClicked: library.setRole(panel.link.link, panel.link.role === "review" ? "study" : "review") },
        AppButton { visible: panel.editing; danger: true; text: qsTr("Remove"); key: "Del"; onClicked: library.unlink(panel.link.link) }
    ]
}
