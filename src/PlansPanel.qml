import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property var app
    property var plans: []
    property int at: 0
    readonly property var plan: plans[at] || null
    title: qsTr("Plans")
    function load() { plans = backend.plans(); at = Math.min(at, Math.max(0, plans.length - 1)) }
    onAboutToShow: { at = 0; load() }
    enterAccepts: plan !== null && (plan.active || !backend.timer.active)
    onAccepted: { close(); if (!plan.active) backend.activatePlan(plan.id) }
    Shortcut { sequence: "Down"; enabled: panel.opened; onActivated: panel.at = Math.min(panel.plans.length - 1, panel.at + 1) }
    Shortcut { sequence: "Up"; enabled: panel.opened; onActivated: panel.at = Math.max(0, panel.at - 1) }
    function compare() { if (plan && !plan.active) { const other = plan.id; close(); app.comparePlans(other) } }
    Shortcut { sequence: "C"; enabled: panel.opened; onActivated: panel.compare() }
    Shortcut { sequence: "N"; enabled: panel.opened; onActivated: { panel.close(); panel.app.openNewPlan() } }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        Repeater {
            model: panel.plans
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: Ui.px(48)
                RowGround { current: line.modelData.active; cursor: line.index === panel.at; onClicked: panel.at = line.index; onDoubleClicked: panel.accepted() }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.margins: Ui.px(12)
                    AppText { width: parent.width; text: line.modelData.name; muted: line.modelData.archived }
                    AppText { width: parent.width; text: [line.modelData.subjects, line.modelData.exam, line.modelData.goal ? qsTr("final goal") : "", line.modelData.active ? qsTr("active") : line.modelData.archived ? qsTr("archived") : ""].filter(t => t).join(", "); muted: true; small: true }
                }
            }
        }
    }
    AppText { visible: backend.timer.active; Layout.fillWidth: true; text: qsTr("To change plans, finish the current task first."); muted: true; small: true; wrapMode: Text.Wrap }
    buttons: [
        AppButton { primary: true; enabled: panel.enterAccepts; text: panel.plan && panel.plan.active ? qsTr("Close") : qsTr("Activate"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { text: qsTr("New plan"); key: "N"; enabled: !backend.timer.active; onClicked: { panel.close(); panel.app.openNewPlan() } },
        AppButton { visible: panel.plan !== null && !panel.plan.active; text: qsTr("Compare"); key: "C"; onClicked: panel.compare() },
        AppButton { visible: panel.plan !== null && !panel.plan.goal && !panel.plan.archived; text: qsTr("Make it the final goal"); onClicked: { backend.setGoal(panel.plan.id); panel.load() } },
        AppButton { visible: panel.plan !== null && panel.plan.active; text: qsTr("Settings"); onClicked: { panel.close(); panel.app.push("setup") } },
        AppButton { visible: panel.plan !== null && !panel.plan.active; text: panel.plan && panel.plan.archived ? qsTr("Unarchive") : qsTr("Archive"); onClicked: { backend.archivePlan(panel.plan.id, !panel.plan.archived); panel.load() } },
        AppButton { visible: panel.plan !== null; danger: true; enabled: !backend.timer.active; text: qsTr("Delete"); onClicked: { const plan = panel.plan; panel.close(); panel.app.confirmRemovePlan(plan) } }
    ]
}
