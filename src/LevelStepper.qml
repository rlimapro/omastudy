import QtQuick

// The level, with a minus and a plus around it, and what it means.
Column {
    id: stepper
    property int value: 0
    property string label: qsTr("Your level")
    property bool spoken: true      // the meaning of the level beside it
    signal changed(int by)
    readonly property var words: [qsTr("never seen"), qsTr("heard of it"), qsTr("know a little"),
                                  qsTr("know the basics"), qsTr("know it well"), qsTr("mastered it")]
    spacing: Ui.px(8)
    AppText { visible: text !== ""; text: stepper.label; muted: true; font.pixelSize: Ui.caption; font.weight: Font.DemiBold }
    Row {
    spacing: Ui.px(12)
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: group.implicitWidth + Ui.px(6)
        implicitHeight: group.implicitHeight + Ui.px(6)
        width: implicitWidth
        height: implicitHeight
        radius: height / 2
        color: Qt.alpha(roles.text, .05)
        border.width: 1
        border.color: Ui.line
        Row {
            id: group
            anchors.centerIn: parent
            spacing: Ui.px(4)
            AppButton {
                quiet: true
                text: "−"
                enabled: stepper.value > 0
                Accessible.name: qsTr("Lower the level")
                anchors.verticalCenter: parent.verticalCenter
                onClicked: stepper.changed(-1)
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(4)
                AppText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: stepper.value
                    font.family: Ui.displayFamily
                    font.pixelSize: Ui.heading
                    font.weight: Font.DemiBold
                }
                Level { value: stepper.value; spacing: Ui.px(2); anchors.horizontalCenter: parent.horizontalCenter }
            }
            AppButton {
                quiet: true
                text: "+"
                enabled: stepper.value < 5
                Accessible.name: qsTr("Raise the level")
                anchors.verticalCenter: parent.verticalCenter
                onClicked: stepper.changed(1)
            }
        }
    }
    AppText { visible: stepper.spoken; text: stepper.words[stepper.value]; muted: true; small: true; anchors.verticalCenter: parent.verticalCenter }
    }
}
