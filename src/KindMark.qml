import QtQuick

// The kind's shape, drawn rather than typed: square for theory, diamond for
// questions, circle for review.
Item {
    id: mark
    property string kind
    property bool muted: false
    property bool named: false
    property string name
    readonly property color ink: muted ? roles.textMuted : kind === "theory" ? roles.kindTheory
                                 : kind === "questions" ? roles.kindQuestions : roles.kindReview
    implicitWidth: Ui.px(10) + (named ? Ui.px(8) + label.implicitWidth : 0)
    implicitHeight: named ? Math.max(Ui.px(10), label.implicitHeight) : Ui.px(10)

    Rectangle {
        id: shape
        readonly property real side: mark.kind === "questions" ? Ui.px(8) : mark.kind === "theory" ? Ui.px(9) : Ui.px(10)
        visible: mark.kind !== ""
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: (Ui.px(10) - side) / 2
        width: side
        height: side
        rotation: mark.kind === "questions" ? 45 : 0
        radius: mark.kind === "review" ? side / 2 : 0
        color: mark.ink
        antialiasing: true
    }
    AppText {
        id: label
        visible: mark.named
        anchors.left: parent.left
        anchors.leftMargin: Ui.px(18)
        anchors.verticalCenter: parent.verticalCenter
        text: mark.name
        color: mark.ink
        small: true
    }
}
