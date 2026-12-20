import QtQuick

Row {
    id: stepper
    property int value: 0
    property string label: qsTr("Your level")
    signal changed(int by)
    readonly property var words: [qsTr("never seen"), qsTr("heard of it"), qsTr("know a little"),
                                  qsTr("know the basics"), qsTr("know it well"), qsTr("mastered it")]
    spacing: Ui.px(10)
    AppText { text: stepper.label; anchors.verticalCenter: parent.verticalCenter }
    AppButton {
        text: "−"
        enabled: stepper.value > 0
        Accessible.name: qsTr("Lower the level")
        anchors.verticalCenter: parent.verticalCenter
        onClicked: stepper.changed(-1)
    }
    AppText { text: stepper.value; font.pixelSize: Math.round(Ui.base * 1.35); anchors.verticalCenter: parent.verticalCenter }
    AppButton {
        text: "+"
        enabled: stepper.value < 5
        Accessible.name: qsTr("Raise the level")
        anchors.verticalCenter: parent.verticalCenter
        onClicked: stepper.changed(1)
    }
    AppText { text: stepper.words[stepper.value]; muted: true; small: true; anchors.verticalCenter: parent.verticalCenter }
}
