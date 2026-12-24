import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    property bool inTopics: false
    readonly property var subject: subjects.count && subjects.currentIndex >= 0 && subjects.currentIndex < backend.subjectRows.count && backend.subjectRows.revision >= 0 ? backend.subjectRows.at(subjects.currentIndex) : null
    readonly property var topic: inTopics && topics.count && topics.currentIndex >= 0 && topics.currentIndex < backend.topicRows.count && backend.topicRows.revision >= 0 ? backend.topicRows.at(topics.currentIndex) : null

    function move(by) {
        if (inTopics)
            topics.currentIndex = Math.max(0, Math.min(topics.count - 1, topics.currentIndex + by))
        else
            place(subjects.currentIndex + by)
    }
    function place(index) {
        if (!subjects.count)
            return
        inTopics = false
        subjects.currentIndex = Math.max(0, Math.min(subjects.count - 1, index))
        const id = backend.subjectRows.at(subjects.currentIndex).subject
        if (id !== backend.syllabus.subject) {
            topics.currentIndex = 0
            backend.selectSubject(id)
        }
    }
    function enterTopics() {
        if (topics.count) {
            inTopics = true
            topics.currentIndex = Math.max(0, topics.currentIndex)
        }
    }
    function shift(by) {
        if (!topic)
            return
        const key = topic.key
        backend.moveTopic(topic.topic, by)
        topics.currentIndex = backend.topicRows.indexOf(key)
    }
    function level(by) {
        if (topic)
            backend.changeTopicLevel(topic.topic, by)
        else if (subject)
            backend.changeSubjectLevel(subject.subject, by)
    }
    function sync() {
        subjects.currentIndex = backend.subjectRows.indexOf("subject" + backend.syllabus.subject)
        if (!topics.count)
            inTopics = false
        if (topics.currentIndex >= topics.count)
            topics.currentIndex = topics.count - 1
    }
    Connections { target: backend; function onChanged() { page.sync() } }
    Component.onCompleted: sync()

    // Nothing yet: the ways in.
    Column {
        visible: subjects.count === 0
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Ui.margin, Ui.px(460))
        spacing: Ui.px(14)
        Rectangle {
            width: Ui.px(52); height: width; radius: Ui.radius
            color: Qt.alpha(roles.accent, .12)
            Icon { anchors.centerIn: parent; glyph: G.syllabus; color: roles.accent; size: Ui.title }
        }
        AppText { width: parent.width; text: qsTr("What does the exam ask for?"); font.family: Ui.displayFamily; font.pixelSize: Ui.title; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
        AppText { width: parent.width; text: qsTr("Import the PDF and Claude lists the subjects and topics for you. Or paste a list, with # before each subject and one topic per line, or add the subjects by hand."); muted: true; wrapMode: Text.Wrap }
        Flow {
            width: parent.width
            spacing: Ui.px(10)
            AppButton { primary: true; glyph: G.pdf; text: qsTr("Import a PDF"); key: "I"; onClicked: page.app.push("import") }
            AppButton { text: qsTr("Paste the syllabus"); key: "Ctrl+V"; onClicked: page.app.openPaste() }
            AppButton { glyph: G.plus; text: qsTr("New subject"); key: "Shift+N"; onClicked: page.app.newSubject() }
        }
    }

    // Everything here is kept as it is changed; this says so, and leads on.
    RowLayout {
        id: done
        visible: subjects.count > 0 && (backend.syllabus.unbuilt || false)
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Ui.margin
        anchors.bottomMargin: Ui.px(14)
        spacing: Ui.px(16)
        AppButton { objectName: "levelsDone"; primary: true; glyph: G.check; text: qsTr("Done"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
        AppText { Layout.fillWidth: true; text: qsTr("Already saved. Set the level of each subject with + and −, then go on to your day."); muted: true; wrapMode: Text.Wrap }
    }

    // A pane of the page: a card that a list fills.
    component Pane: Rectangle {
        default property alias inside: paneColumn.data
        Layout.fillWidth: true
        Layout.fillHeight: true
        radius: Ui.radius
        color: Ui.raised
        border.width: 1
        border.color: Ui.line
        ColumnLayout {
            id: paneColumn
            anchors.fill: parent
            anchors.margins: Ui.px(Ui.narrow ? 14 : 20)
            anchors.bottomMargin: Ui.px(10)
            spacing: 0
        }
    }
    // How much of it is in review: a small rounded bar and its share.
    component Share: Row {
        id: share
        property real value: 0
        spacing: Ui.px(8)
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: Ui.px(44)
            height: Ui.px(5)
            radius: height / 2
            color: Qt.alpha(roles.text, .08)
            Rectangle {
                visible: share.value > 0
                width: Math.max(parent.height, parent.width * Math.min(1, share.value))
                height: parent.height
                radius: height / 2
                color: share.value >= 1 ? roles.success : roles.accent
            }
        }
        AppText {
            anchors.verticalCenter: parent.verticalCenter
            width: Ui.px(34)
            horizontalAlignment: Text.AlignRight
            text: Math.round(100 * share.value) + "%"
            color: share.value > 0 ? roles.text : roles.textMuted
            font.pixelSize: Ui.caption
            font.weight: Font.Medium
        }
    }

    ColumnLayout {
        visible: subjects.count > 0
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: done.visible ? done.height + Ui.px(26) : Ui.px(18)
        spacing: Ui.px(18)
        PageHead { eyebrow: qsTr("Syllabus"); title: backend.plan.name || ""; subtitle: backend.syllabus.text || "" }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: Ui.px(18)

        Pane {
            visible: Ui.wide || !page.inTopics
            Layout.preferredWidth: 58
            Item {
                Layout.fillWidth: true
                implicitHeight: Ui.px(30)
                readonly property int levelAt: Ui.px(Ui.narrow ? 110 : 218)
                AppText { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Subject"); muted: true; font.pixelSize: Ui.caption; font.weight: Font.DemiBold }
                AppText { anchors.left: parent.right; anchors.leftMargin: -parent.levelAt; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Level"); muted: true; font.pixelSize: Ui.caption; font.weight: Font.DemiBold }
                AppText { anchors.right: parent.right; anchors.rightMargin: Ui.px(Ui.narrow ? 0 : 92); anchors.verticalCenter: parent.verticalCenter; text: qsTr("Weight"); muted: true; font.pixelSize: Ui.caption; font.weight: Font.DemiBold }
                AppText { visible: !Ui.narrow; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: qsTr("In review"); muted: true; font.pixelSize: Ui.caption; font.weight: Font.DemiBold }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Ui.line }
            }
            ListView {
                id: subjects
                objectName: "subjectList"
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(6)
                Layout.leftMargin: -Ui.inset + Ui.px(4)
                Layout.rightMargin: -Ui.inset + Ui.px(4)
                Layout.fillHeight: true
                clip: true
                model: backend.subjectRows
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                spacing: Ui.px(2)
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: item
                    required property var row
                    required property int index
                    width: ListView.view.width
                    height: Ui.px(40)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: [row.name, (row.estimated ? qsTr("estimated") + " " : "") + row.weight, qsTr("Level %1 of 5").arg(row.level), Math.round(100 * row.reviewed) + "%"].join(", ")
                    RowGround {
                        current: item.ListView.isCurrentItem
                        cursor: item.ListView.isCurrentItem && !page.inTopics
                        onClicked: page.place(item.index)
                        onDoubleClicked: page.enterTopics()
                    }
                    AppText {
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.inset
                        anchors.right: item.row.essayOnly ? only.left : level.left
                        anchors.rightMargin: Ui.px(12)
                        anchors.verticalCenter: parent.verticalCenter
                        text: item.row.name
                        muted: item.row.essayOnly
                        font.weight: item.ListView.isCurrentItem ? Font.DemiBold : Font.Normal
                    }
                    Rectangle {
                        id: only
                        visible: item.row.essayOnly
                        anchors.right: parent.right
                        anchors.rightMargin: Ui.inset
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: onlyText.implicitWidth + Ui.px(18)
                        implicitHeight: onlyText.implicitHeight + Ui.px(6)
                        width: implicitWidth
                        height: implicitHeight
                        radius: height / 2
                        color: Qt.alpha(roles.text, .07)
                        AppText { id: onlyText; anchors.centerIn: parent; text: qsTr("essay only"); muted: true; font.pixelSize: Ui.caption; font.weight: Font.Medium }
                    }
                    Level { id: level; visible: !item.row.essayOnly; anchors.left: parent.right; anchors.leftMargin: -Ui.inset - Ui.px(Ui.narrow ? 110 : 218); anchors.verticalCenter: parent.verticalCenter; value: item.row.level }
                    AppText {
                        visible: !item.row.essayOnly
                        anchors.right: parent.right
                        anchors.rightMargin: Ui.inset + Ui.px(Ui.narrow ? 0 : 92)
                        anchors.verticalCenter: parent.verticalCenter
                        // An estimate says so by a sign, and in words to who listens.
                        text: (item.row.estimated ? "~" : "") + item.row.weight
                        muted: true
                        small: true
                    }
                    Share {
                        visible: !item.row.essayOnly && !Ui.narrow
                        anchors.right: parent.right
                        anchors.rightMargin: Ui.inset
                        anchors.verticalCenter: parent.verticalCenter
                        value: item.row.reviewed
                    }
                }
            }
        }

        Pane {
            visible: Ui.wide || page.inTopics
            Layout.preferredWidth: 42
            AppText { text: backend.syllabus.subjectName || ""; font.family: Ui.displayFamily; font.pixelSize: Ui.heading; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
            AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(4); text: backend.syllabus.subjectText || ""; muted: true; small: true; wrapMode: Text.Wrap }
            LevelStepper {
                Layout.topMargin: Ui.px(16)
                Layout.bottomMargin: Ui.px(16)
                value: backend.syllabus.level || 0
                onChanged: by => backend.changeSubjectLevel(backend.syllabus.subject, by)
            }
            Rectangle { Layout.fillWidth: true; Layout.bottomMargin: Ui.px(10); implicitHeight: 1; color: Ui.line }
            // How new topics are chosen here, and the way to have it otherwise.
            RowLayout {
                visible: topics.count > 1
                Layout.fillWidth: true
                Layout.bottomMargin: Ui.px(8)
                spacing: Ui.px(12)
                AppText { Layout.fillWidth: true; text: backend.syllabus.ordered ? qsTr("In the order to learn") : qsTr("The heavier in the exam first"); muted: true; font.pixelSize: Ui.caption; font.weight: Font.DemiBold; elide: Text.ElideRight }
                Loading { Layout.fillWidth: false; Layout.preferredWidth: Ui.px(260); running: notebook.busy === "order"; kind: "order"; guess: 60; failed: notebook.error !== ""; name: qsTr("Looking for an order") }
                AppButton { visible: notebook.orders.length > 0; primary: true; text: qsTr("Check the order"); key: "O"; onClicked: page.app.checkOrder() }
                AppButton { visible: !notebook.orders.length && notebook.busy !== "order"; bare: true; glyph: G.sparkle; text: qsTr("Suggest an order"); key: "O"; onClicked: page.app.checkOrder() }
            }
            ColumnLayout {
                visible: topics.count === 0
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(24)
                spacing: Ui.px(8)
                Icon { Layout.alignment: Qt.AlignHCenter; glyph: G.document; color: roles.textMuted; size: Ui.title }
                AppText { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: qsTr("No topics yet"); font.weight: Font.DemiBold }
                AppText { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: qsTr("Add one with New topic, below."); muted: true; small: true; wrapMode: Text.Wrap }
            }
            ListView {
                id: topics
                objectName: "topicList"
                Layout.fillWidth: true
                Layout.leftMargin: -Ui.inset + Ui.px(4)
                Layout.rightMargin: -Ui.inset + Ui.px(4)
                Layout.fillHeight: true
                clip: true
                model: backend.topicRows
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                spacing: Ui.px(2)
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: line
                    required property var row
                    required property int index
                    width: ListView.view.width
                    height: Ui.px(36)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: row.name + ", " + row.status
                    RowGround {
                        cursor: line.ListView.isCurrentItem && page.inTopics
                        onClicked: { page.inTopics = true; topics.currentIndex = line.index }
                        onDoubleClicked: page.app.enter()
                    }
                    readonly property bool on: ListView.isCurrentItem && page.inTopics
                    AppText { id: place; visible: line.row.place > 0; anchors.left: parent.left; anchors.leftMargin: Ui.inset; anchors.verticalCenter: parent.verticalCenter; width: Ui.px(22); text: line.row.place; muted: true; font.pixelSize: Ui.caption }
                    AppText { anchors.left: parent.left; anchors.leftMargin: Ui.inset + (place.visible ? Ui.px(24) : 0); anchors.right: arrows.visible ? arrows.left : status.left; anchors.rightMargin: Ui.px(12); anchors.verticalCenter: parent.verticalCenter; text: line.row.name; elide: Text.ElideRight }
                    Row {
                        id: arrows
                        visible: line.on && topics.count > 1
                        anchors.right: status.left
                        anchors.rightMargin: Ui.px(10)
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Ui.px(8)
                        AppButton { bare: true; enabled: line.index > 0; text: "↑"; Accessible.name: qsTr("Earlier"); onClicked: page.shift(-1) }
                        AppButton { bare: true; enabled: line.index < topics.count - 1; text: "↓"; Accessible.name: qsTr("Later"); onClicked: page.shift(1) }
                    }
                    // The state of a topic, as a small pill.
                    Rectangle {
                        id: status
                        anchors.right: parent.right
                        anchors.rightMargin: Ui.inset
                        anchors.verticalCenter: parent.verticalCenter
                        readonly property color ink: line.on ? roles.text : roles.textMuted
                        width: Math.min(statusText.implicitWidth + Ui.px(18), line.width * .55)
                        height: statusText.implicitHeight + Ui.px(6)
                        radius: height / 2
                        color: Qt.alpha(roles.text, line.on ? .1 : .06)
                        AppText {
                            id: statusText
                            anchors.centerIn: parent
                            width: Math.min(implicitWidth, parent.width - Ui.px(18))
                            elide: Text.ElideRight
                            text: line.row.status + (line.row.ownLevel ? " · " + line.row.level : "")
                            color: status.ink
                            font.pixelSize: Ui.caption
                            font.weight: Font.Medium
                        }
                    }
                }
            }
        }
    }
    }
}
