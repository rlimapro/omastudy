import QtQuick

// Where everything is, always in the same place: the screens on top, the
// session and the plan at the foot.
Item {
    id: menu
    property var app
    readonly property bool named: Ui.named
    readonly property int inset: named ? Ui.px(22) : 0

    Rectangle { anchors.fill: parent; color: roles.surface }

    Row {
        id: brand
        anchors.left: parent.left
        anchors.leftMargin: menu.named ? Ui.px(22) : Math.round((parent.width - mark.width) / 2)
        y: Ui.px(26)
        spacing: Ui.px(10)
        Rectangle {
            id: mark
            width: Ui.px(30)
            height: width
            radius: Ui.px(9)
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.lighter(roles.accent, 1.15) }
                GradientStop { position: 1; color: Qt.darker(roles.accent, 1.15) }
            }
            AppText { anchors.centerIn: parent; text: "o"; color: roles.onAccent; font.family: Ui.displayFamily; font.weight: Font.Bold; font.pixelSize: Ui.heading }
        }
        AppText {
            visible: menu.named
            anchors.verticalCenter: parent.verticalCenter
            text: "Omastudy"
            font.family: Ui.displayFamily
            font.weight: Font.DemiBold
            font.pixelSize: Ui.heading
            font.letterSpacing: -0.3
        }
    }

    Column {
        id: places
        visible: menu.app.ready
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: menu.named ? Ui.px(14) : Ui.px(8)
        anchors.rightMargin: menu.named ? Ui.px(14) : Ui.px(8)
        y: brand.y + brand.height + Ui.px(30)
        spacing: Ui.px(3)
        Repeater {
            model: [{ page: "today", name: qsTr("Today"), glyph: G.today }, { page: "trail", name: qsTr("Schedule"), glyph: G.schedule }, { page: "syllabus", name: qsTr("Syllabus"), glyph: G.syllabus }, { page: "progress", name: qsTr("Progress"), glyph: G.progress }, { page: "notebook", name: qsTr("Notebook"), glyph: G.notebook }, { page: "materials", name: qsTr("Materials"), glyph: G.materials }, { page: "settings", name: qsTr("Settings"), glyph: G.settings }]
            delegate: Rectangle {
                id: place
                required property var modelData
                required property int index
                // Settings and Materials open over the screen of the moment.
                readonly property bool over: modelData.page === "settings" || modelData.page === "materials"
                readonly property bool on: over ? menu.app.screen_ === modelData.page : menu.app.page === modelData.page && menu.app.screen_ !== "settings" && menu.app.screen_ !== "materials"
                width: places.width
                height: Ui.px(40)
                radius: Ui.corner + 2
                color: on ? Qt.alpha(roles.accent, .14) : area.containsMouse ? Ui.hover : "transparent"
                Behavior on color { ColorAnimation { duration: Ui.fast } }
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData.name
                Icon {
                    id: number
                    // One anchor that stays: switching to a centre anchor and
                    // back left the name with no width after a resize.
                    anchors.left: parent.left
                    anchors.leftMargin: menu.named ? Ui.px(12) : Math.round((parent.width - width) / 2)
                    anchors.verticalCenter: parent.verticalCenter
                    width: Ui.px(22)
                    glyph: place.modelData.glyph
                    size: Ui.base + 4
                    color: place.on ? roles.accent : area.containsMouse ? roles.text : roles.textMuted
                }
                AppText {
                    visible: menu.named
                    anchors.left: number.right
                    anchors.leftMargin: Ui.px(12)
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: place.modelData.name
                    color: place.on ? roles.text : area.containsMouse ? roles.text : roles.textMuted
                    font.weight: place.on ? Font.DemiBold : Font.Medium
                }
                MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: place.modelData.page === "settings" ? menu.app.openSettings() : place.modelData.page === "materials" ? menu.app.openMaterialsPage() : menu.app.go(place.modelData.page) }
            }
        }
    }

    Column {
        id: foot
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: menu.named ? Ui.px(14) : Ui.px(8)
        anchors.rightMargin: menu.named ? Ui.px(14) : Ui.px(8)
        anchors.bottomMargin: Ui.px(18)
        spacing: Ui.px(12)
        // On a short window the foot gives way, the least needed first: the
        // way to the notice, then the plan's name; the session always stays.
        readonly property real room: menu.height - places.y - places.height - anchors.bottomMargin - Ui.px(12)
        readonly property real sessionTakes: session.visible ? session.implicitHeight + spacing : 0
        readonly property bool planFits: room >= sessionTakes + planFoot.implicitHeight
        readonly property bool noticeFits: room >= sessionTakes + planFoot.implicitHeight + spacing + noticeLink.implicitHeight

        // The streak, always in sight, as Duolingo keeps it.
        StreakChip {
            visible: menu.app.ready && menu.app.planned
            width: parent.width
            compact: !menu.named
            onClicked: menu.app.go("progress")
        }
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
            leftPadding: Ui.px(8)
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
            leftPadding: Ui.px(8)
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
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Ui.line }
}
