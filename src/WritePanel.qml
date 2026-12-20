import QtQuick
import QtQuick.Layouts

// One text, for whatever asks for one while reading.
Panel {
    id: panel
    property var app
    property string mode: "note"  // "note", "mark", "ask", "report", "block" or "source"
    property var where: ({})
    title: ({ note: qsTr("Note"), mark: qsTr("Note"), ask: qsTr("Ask Claude about this"), report: qsTr("What is wrong here?"), block: qsTr("Edit this passage"), source: qsTr("Paste a text") })[mode]
    subtitle: mode === "report" ? qsTr("Claude checks the passage against the sources, and corrects it if that is the case.") : mode === "block" ? qsTr("It will be marked as revised by you.") : mode !== "source" && where.quote ? "“" + where.quote.slice(0, 160) + "”" : ""
    multiline: true
    firstFocus: mode === "source" ? name : box.area
    function openFor(what, place, text) {
        mode = what
        where = place || {}
        name.text = ""
        box.text = text || ""
        open()
    }
    onAccepted: {
        const text = box.text.trim()
        if (mode === "source" ? !library.addText(name.text, text) : !text && mode !== "report")
            return
        close()
        if (mode === "note")
            library.mark("note", where, text)
        else if (mode === "mark")
            library.editMark(where.id, text)
        else if (mode === "ask")
            app.withClaude(() => library.ask(where, text))
        else if (mode === "report")
            app.withClaude(() => library.report(where.block, text))
        else if (mode === "block")
            library.editBlock(where.block, text)
    }
    FormRow { visible: panel.mode === "source"; label: qsTr("Title"); AppField { id: name; Layout.fillWidth: true } }
    TextBox { id: box; objectName: "writeText"; lines: panel.mode === "source" || panel.mode === "block" ? 14 : 5 }
    buttons: [AppButton { primary: true; text: panel.mode === "ask" || panel.mode === "report" ? qsTr("Send") : qsTr("Save"); key: "Ctrl+Enter"; onClicked: panel.accepted() }]
}
