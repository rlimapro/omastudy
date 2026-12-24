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
        Image {
            id: mark
            width: Ui.px(32)
            height: width
            source: "qrc:/omastudy.svg"
            sourceSize: Qt.size(width * 2, height * 2)
            smooth: true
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
        // Away from Today, the session stays in sight: a small card with the
        // phase, the clock, the task and a pause button; clicked, it goes back.
        Rectangle {
            id: session
            readonly property string phase: backend.timer.phase
            readonly property bool resting: phase === "break" || phase === "long_break"
            readonly property color ink: backend.timer.paused ? roles.textMuted : resting ? "#5cc8a0" : roles.accent
            visible: backend.timer.active && menu.app.screen_ !== "today"
            width: parent.width
            implicitHeight: menu.named ? sessionBody.implicitHeight + Ui.px(24) : Ui.px(48)
            radius: Ui.radius - 2
            color: Qt.tint(roles.surface, Qt.alpha(session.ink, sessionTap.hovered ? .16 : .1))
            border.color: Qt.alpha(session.ink, .3)
            Behavior on color { ColorAnimation { duration: Ui.fast } }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Session: %1").arg(backend.sessionTask.title || "")
            HoverHandler { id: sessionTap; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: menu.app.go("today") }

            AppText {
                visible: !menu.named
                anchors.centerIn: parent
                text: Ui.clock(backend.timer.shownSecs)
                color: session.ink
                font.pixelSize: Ui.small - 1
                font.weight: Font.DemiBold
            }
            Column {
                id: sessionBody
                visible: menu.named
                x: Ui.px(12)
                y: Ui.px(12)
                width: parent.width - Ui.px(24)
                spacing: Ui.px(6)
                Row {
                    spacing: Ui.px(6)
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Ui.px(7); height: width; radius: width / 2
                        color: session.ink
                        SequentialAnimation on opacity {
                            running: session.visible && !backend.timer.paused
                            loops: Animation.Infinite
                            NumberAnimation { to: .35; duration: 800; easing.type: Easing.InOutSine }
                            NumberAnimation { to: 1; duration: 800; easing.type: Easing.InOutSine }
                        }
                    }
                    AppText {
                        anchors.verticalCenter: parent.verticalCenter
                        text: backend.timer.paused ? qsTr("Paused") : session.resting ? qsTr("Break") : qsTr("Focus")
                        font.pixelSize: Ui.caption
                        font.weight: Font.DemiBold
                        color: session.ink
                    }
                }
                Item {
                    width: parent.width
                    height: clockText.implicitHeight
                    AppText {
                        id: clockText
                        text: Ui.clock(backend.timer.shownSecs)
                        font.family: Ui.displayFamily
                        font.pixelSize: Math.round(Ui.unit * 1.9)
                        font.weight: Font.DemiBold
                        color: backend.timer.paused ? roles.textMuted : roles.text
                    }
                    AppButton {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        glyph: backend.timer.paused ? G.play : G.pause
                        quiet: true
                        Accessible.name: backend.timer.paused ? qsTr("Resume") : qsTr("Pause")
                        onClicked: backend.timer.toggle()
                    }
                }
                AppText { width: parent.width; text: backend.sessionTask.title || ""; muted: true; small: true; elide: Text.ElideRight }
                Rectangle {
                    width: parent.width
                    height: Ui.px(4)
                    radius: height / 2
                    color: Qt.alpha(roles.text, .08)
                    Rectangle {
                        width: parent.width * Math.max(0, Math.min(1, backend.timer.progress))
                        height: parent.height
                        radius: height / 2
                        color: session.ink
                        Behavior on width { NumberAnimation { duration: Ui.calm } }
                    }
                }
            }
        }
        // The plan: its initials, its name, the days to the exam and how much
        // of the way is behind. Clicked, it opens the plans.
        Rectangle {
            id: planFoot
            visible: menu.named && menu.app.planned && foot.planFits
            width: parent.width
            implicitHeight: planBody.implicitHeight + Ui.px(20)
            radius: Ui.radius - 2
            color: planHover.hovered ? Ui.hover : Qt.alpha(roles.text, .035)
            border.color: Ui.line
            Behavior on color { ColorAnimation { duration: Ui.fast } }
            Accessible.role: Accessible.Button
            Accessible.name: backend.plan.name || ""
            HoverHandler { id: planHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: menu.app.openPlans() }
            readonly property string initials: {
                const words = String(backend.plan.name || "").split(/[^A-Za-zÀ-ÿ0-9]+/).filter(w => w.length > 1)
                return words.slice(0, 2).map(w => w[0].toUpperCase()).join("") || "?"
            }
            Column {
                id: planBody
                x: Ui.px(10)
                y: Ui.px(10)
                width: parent.width - Ui.px(20)
                spacing: Ui.px(9)
                Row {
                    width: parent.width
                    spacing: Ui.px(10)
                    Rectangle {
                        id: badge
                        anchors.verticalCenter: parent.verticalCenter
                        width: Ui.px(34)
                        height: width
                        radius: Ui.px(10)
                        gradient: Gradient {
                            GradientStop { position: 0; color: Qt.alpha(roles.accent, .32) }
                            GradientStop { position: 1; color: Qt.alpha(roles.accent, .16) }
                        }
                        border.color: Qt.alpha(roles.accent, .35)
                        AppText { anchors.centerIn: parent; text: planFoot.initials; font.weight: Font.Bold; font.pixelSize: Ui.caption + 1; color: roles.accent }
                    }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - badge.width - unfold.width - 2 * parent.spacing
                        spacing: Ui.px(1)
                        AppText { width: parent.width; text: backend.plan.name || ""; font.weight: Font.DemiBold; font.pixelSize: Ui.small; elide: Text.ElideRight }
                        AppText { width: parent.width; text: backend.plan.when || ""; muted: true; font.pixelSize: Ui.caption; elide: Text.ElideRight }
                    }
                    Icon { id: unfold; anchors.verticalCenter: parent.verticalCenter; glyph: G.chevronRight; size: Ui.small; color: roles.textMuted; opacity: planHover.hovered ? 1 : .5 }
                }
                // The way to the exam, as a line.
                Rectangle {
                    visible: backend.plan.hasExam === true
                    width: parent.width
                    height: Ui.px(3)
                    radius: height / 2
                    color: Qt.alpha(roles.text, .08)
                    Rectangle { width: parent.width * (backend.plan.elapsed || 0); height: parent.height; radius: height / 2; color: roles.accent }
                }
            }
        }
        // Before the notice: the way to the new one, in sight.
        Row {
            id: noticeLink
            objectName: "noticeLink"
            visible: menu.named && menu.app.ready && menu.app.planned && !backend.plan.notice && foot.noticeFits
            leftPadding: Ui.px(10)
            spacing: Ui.px(7)
            Icon { anchors.verticalCenter: parent.verticalCenter; glyph: G.flag; size: Ui.small; color: noticeArea.containsMouse ? roles.text : roles.accent }
            AppText {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Is the notice out?")
                color: noticeArea.containsMouse ? roles.text : roles.accent
                font.pixelSize: Ui.caption + 1
                font.weight: Font.Medium
            }
            HoverHandler { id: noticeArea; cursorShape: Qt.PointingHandCursor; readonly property bool containsMouse: hovered }
            TapHandler { onTapped: menu.app.askNotice() }
        }
        // No plan yet: a card in the place of the plan's, the way to make one.
        Rectangle {
            id: noPlanFoot
            objectName: "noPlanFoot"
            visible: menu.named && menu.app.ready && !menu.app.planned && foot.planFits
            width: parent.width
            implicitHeight: noPlanRow.implicitHeight + Ui.px(20)
            radius: Ui.radius - 2
            color: noPlanHover.hovered ? Qt.tint(Ui.raised, Qt.alpha(roles.accent, .1)) : Qt.alpha(roles.accent, .06)
            border.color: Qt.alpha(roles.accent, noPlanHover.hovered ? .5 : .28)
            Behavior on color { ColorAnimation { duration: Ui.fast } }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Import the notice")
            HoverHandler { id: noPlanHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: menu.app.push("import") }
            Row {
                id: noPlanRow
                x: Ui.px(10)
                y: Ui.px(10)
                width: parent.width - Ui.px(20)
                spacing: Ui.px(10)
                Rectangle {
                    id: plusBadge
                    anchors.verticalCenter: parent.verticalCenter
                    width: Ui.px(34)
                    height: width
                    radius: Ui.px(10)
                    color: Qt.alpha(roles.accent, .16)
                    border.color: Qt.alpha(roles.accent, .35)
                    Icon { anchors.centerIn: parent; glyph: menu.app.reading ? G.pdf : G.plus; size: Ui.base; color: roles.accent }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - plusBadge.width - noPlanGo.width - 2 * parent.spacing
                    spacing: Ui.px(1)
                    AppText { width: parent.width; text: menu.app.reading ? qsTr("Reading the notice") : qsTr("No plan yet"); font.weight: Font.DemiBold; font.pixelSize: Ui.small; elide: Text.ElideRight }
                    AppText { width: parent.width; text: menu.app.reading ? qsTr("See where it is") : qsTr("Import the notice"); color: roles.accent; font.pixelSize: Ui.caption; elide: Text.ElideRight }
                }
                Icon { id: noPlanGo; anchors.verticalCenter: parent.verticalCenter; glyph: G.chevronRight; size: Ui.small; color: roles.accent; opacity: noPlanHover.hovered ? 1 : .5 }
            }
        }
    }
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Ui.line }
}
