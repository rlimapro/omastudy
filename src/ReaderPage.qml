import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Omastudy

// A PDF of the user's own, with marks kept apart from the file.
Item {
    id: page
    property var app
    property bool listing: false
    property real zoom: 1
    property var picked: null  // { page, quote, start, end }
    readonly property int at: list.count ? Math.max(0, list.indexAt(10, list.contentY + list.height / 3)) : 0

    function load() {
        picked = null
        listing = false
        list.positionViewAtIndex(Math.min(list.count - 1, library.reading.last || 0), ListView.Beginning)
    }
    function move(by) { list.contentY = Math.max(list.originY, Math.min(list.originY + Math.max(0, list.contentHeight - list.height), list.contentY + by * list.height * .2)) }
    function turn(by) { list.positionViewAtIndex(Math.max(0, Math.min(list.count - 1, at + by)), ListView.Beginning) }
    function need() { if (!picked) app.say(qsTr("Select some text with the mouse first.")); return picked }
    function highlight() { if (need()) { library.mark("highlight", picked, ""); picked = null } }
    function write(mode) { if (need()) app.writeOn(mode, picked, "") }
    function explain() { if (need()) app.withClaude(() => library.ask(picked, "")) }
    function card() { if (need()) app.cardFrom(library.current.topic, picked.quote) }
    onAtChanged: if (visible) keep.restart()
    Timer { id: keep; interval: 800; onTriggered: if (page.visible && library.reading.document) library.keepPage(page.at) }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        spacing: Ui.px(10)
        RowLayout {
            Layout.fillWidth: true
            AppText { Layout.fillWidth: true; text: library.reading.title || ""; font.bold: true }
            AppText { text: library.busy === "explain" ? qsTr("Claude is working on it, %1").arg(Ui.clock(library.seconds)) : library.error || qsTr("%1 of %2").arg(page.at + 1).arg(library.reading.pages || 0); muted: true }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Ui.px(24)
            ListView {
                id: list
                objectName: "pageList"
                visible: Ui.wide || !page.listing
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: Ui.px(10)
                model: library.reading.pages || 0
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.AutoFlickIfNeeded
                contentWidth: Math.max(width, sheetWidth)
                readonly property real sheetWidth: Math.min(width - Ui.px(12), Ui.px(760)) * page.zoom
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: leaf
                    required property int index
                    width: list.contentWidth
                    height: sheet.implicitHeight
                    PdfPage {
                        id: sheet
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: list.sheetWidth
                        height: implicitHeight
                        document: library.pdf
                        page: leaf.index
                        marks: { library.reading; return library.marksOf(leaf.index) }
                        Connections {
                            target: page
                            function onPickedChanged() { if (!page.picked || page.picked.page !== leaf.index) sheet.clear() }
                        }
                        MouseArea {
                            anchors.fill: parent
                            preventStealing: true
                            cursorShape: Qt.IBeamCursor
                            property real fromX
                            property real fromY
                            onPressed: mouse => { fromX = mouse.x; fromY = mouse.y; page.picked = null; sheet.clear() }
                            onPositionChanged: mouse => sheet.select(fromX, fromY, mouse.x, mouse.y)
                            onReleased: {
                                const found = sheet.selection()
                                page.picked = found.text ? { page: leaf.index, quote: found.text, start: found.start, end: found.end } : null
                            }
                            onWheel: wheel => wheel.accepted = false
                        }
                    }
                }
            }
            MarkList { visible: page.listing; app: page.app; Layout.fillHeight: true; Layout.fillWidth: !Ui.wide; Layout.preferredWidth: Ui.side; onPicked: mark => { if (mark.page >= 0) { if (!Ui.wide) page.listing = false; list.positionViewAtIndex(mark.page, ListView.Beginning) } } }
        }
    }
}
