import QtQuick

// Where everything is, always in the same place: the screens on top, the
// session and the plan at the foot.
Item {
    id: menu
    property var app
    readonly property bool named: Ui.named
    readonly property int inset: named ? Ui.px(24) : 0

    AppText {
        id: brand
        visible: menu.named
        anchors.left: parent.left
        anchors.leftMargin: menu.inset
        y: Ui.margin + Ui.px(4)
        text: "omastudy"
        font.bold: true
    }
    Column {
        id: places
        visible: menu.app.ready
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: menu.named ? Ui.px(12) : Ui.px(6)
        anchors.rightMargin: menu.named ? Ui.px(12) : Ui.px(6)
        y: menu.named ? brand.y + brand.height + Ui.px(26) : Ui.margin
        spacing: Ui.px(2)
        Repeater {
            model: [{ page: "today", name: qsTr("Today") }, { page: "trail", name: qsTr("Schedule") }, { page: "syllabus", name: qsTr("Syllabus") }, { page: "progress", name: qsTr("Progress") }, { page: "notebook", name: qsTr("Notebook") }, { page: "materials", name: qsTr("Materials") }, { page: "settings", name: qsTr("Settings") }]
            delegate: Rectangle {
                id: place
                required property var modelData
                required property int index
                // Settings and Materials open over the screen of the moment.
                readonly property bool over: modelData.page === "settings" || modelData.page === "materials"
                readonly property bool on: over ? menu.app.screen_ === modelData.page : menu.app.page === modelData.page && menu.app.screen_ !== "settings" && menu.app.screen_ !== "materials"
                width: places.width
                height: Ui.px(32)
                radius: Ui.corner
                color: on || area.containsMouse ? roles.card : "transparent"
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData.name
                Rectangle { visible: place.on; anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; width: Ui.px(2); height: Ui.px(16); color: roles.accent }
                AppText {
                    id: number
                    // One anchor that stays: switching to a centre anchor and
                    // back left the name with no width after a resize.
                    anchors.left: parent.left
                    anchors.leftMargin: menu.named ? Ui.px(12) : Math.round((parent.width - width) / 2)
                    anchors.verticalCenter: parent.verticalCenter
                    text: place.index + 1
                    color: place.on ? roles.accent : roles.textMuted
                    small: menu.named
                    font.bold: place.on
                }
                AppText {
                    visible: menu.named
                    anchors.left: number.right
                    anchors.leftMargin: Ui.px(14)
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: place.modelData.name
                    muted: !place.on && !area.containsMouse
                }
                MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: place.modelData.page === "settings" ? menu.app.openSettings() : place.modelData.page === "materials" ? menu.app.openMaterialsPage() : menu.app.go(place.modelData.page) }
            }
        }
    }

    Column {
        id: foot
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: menu.inset
        anchors.rightMargin: menu.named ? Ui.px(16) : 0
        anchors.bottomMargin: Ui.px(20)
        spacing: Ui.px(18)
        // On a short window the foot gives way, the least needed first: the
        // way to the notice, then the plan's name; the session always stays.
        readonly property real room: menu.height - places.y - places.height - anchors.bottomMargin - Ui.px(12)
        readonly property real sessionTakes: session.visible ? session.implicitHeight + spacing : 0
        readonly property bool planFits: room >= sessionTakes + planFoot.implicitHeight
        readonly property bool noticeFits: room >= sessionTakes + planFoot.implicitHeight + spacing + noticeLink.implicitHeight

        // Away from Today, the session stays in sight.
        Column {
            id: session
            visible: backend.timer.active && menu.app.screen_ !== "today"
            width: parent.width
            spacing: Ui.px(4)
            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Session: %1").arg(backend.sessionTask.title || "")
            AppText {
                x: menu.named ? 0 : Math.round((parent.width - width) / 2)
                text: Ui.clock(backend.timer.shownSecs)
                color: backend.timer.paused ? roles.textMuted : roles.accent
                font.pixelSize: menu.named ? Math.round(Ui.unit * 1.7) : Ui.small - 1
            }
            AppText { visible: menu.named; width: parent.width; text: backend.sessionTask.title || ""; small: true }
            Rectangle {
                visible: menu.named
                width: parent.width
                height: Ui.px(2)
                color: roles.track
                Rectangle { width: parent.width * backend.timer.progress; height: parent.height; color: roles.accent }
            }
            TapHandler { onTapped: menu.app.go("today") }
        }
        Column {
            id: planFoot
            visible: menu.named && menu.app.planned && foot.planFits
            width: parent.width
            spacing: Ui.px(3)
            AppText { width: parent.width; text: backend.plan.name || ""; small: true; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight }
            AppText { width: parent.width; text: backend.plan.when || ""; muted: true; small: true }
            TapHandler { onTapped: menu.app.openPlans() }
        }
        // Before the notice: the way to the new one, in sight.
        AppText {
            id: noticeLink
            objectName: "noticeLink"
            visible: menu.named && menu.app.ready && menu.app.planned && !backend.plan.notice && foot.noticeFits
            width: parent.width
            text: qsTr("Is the notice out?")
            color: noticeArea.containsMouse ? roles.text : roles.accent
            small: true
            MouseArea { id: noticeArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: menu.app.askNotice() }
        }
        Column {
            visible: menu.named && menu.app.ready && !menu.app.planned && foot.planFits
            width: parent.width
            spacing: Ui.px(3)
            AppText { width: parent.width; text: qsTr("No plan yet"); small: true }
            AppText { width: parent.width; text: qsTr("Import the notice"); color: roles.accent; small: true }
            TapHandler { onTapped: menu.app.push("import") }
        }
    }
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: roles.border }
}
