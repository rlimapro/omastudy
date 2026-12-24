import QtQuick

// The kind's shape, drawn rather than typed: square for theory, diamond for
// questions, circle for review.
Item {
    id: mark
    property string kind
    property bool muted: false
    property bool named: false
    property string name
    property bool pill: false      // a soft tinted chip around mark and name
    readonly property int lead: pill ? Ui.px(10) : 0
    readonly property color ink: muted ? roles.textMuted : kind === "theory" || kind === "lesson" ? roles.kindTheory
                                 : kind === "mock" || kind === "essay" ? roles.kindMock
                                 : kind === "questions" ? roles.kindQuestions : roles.kindReview
    implicitWidth: Ui.px(10) + (named ? Ui.px(8) + label.implicitWidth : 0) + 2 * lead
    implicitHeight: (named ? Math.max(Ui.px(10), label.implicitHeight) : Ui.px(10)) + (pill ? Ui.px(10) : 0)

    Rectangle {
        visible: mark.pill
        anchors.fill: parent
        radius: height / 2
        color: Qt.alpha(mark.ink, .14)
    }

    Canvas {
        visible: mark.kind === "mock"
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: mark.lead
        width: Ui.px(10)
        height: Ui.px(9)
        property color ink: mark.ink
        onInkChanged: requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.reset()
            c.fillStyle = ink
            c.moveTo(width / 2, 0); c.lineTo(width, height); c.lineTo(0, height); c.closePath(); c.fill()
        }
    }
    Rectangle {
        id: shape
        readonly property real side: mark.kind === "questions" ? Ui.px(8) : mark.kind === "theory" || mark.kind === "lesson" ? Ui.px(9) : Ui.px(10)
        visible: mark.kind !== "" && mark.kind !== "mock"
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: mark.lead + (Ui.px(10) - side) / 2
        width: side
        height: mark.kind === "essay" ? Ui.px(5) : side
        rotation: mark.kind === "questions" ? 45 : 0
        radius: mark.kind === "review" || mark.kind === "mock_fix" || mark.kind === "practice" ? side / 2 : Ui.px(2)
        color: mark.ink
        antialiasing: true
    }
    AppText {
        id: label
        visible: mark.named
        anchors.left: parent.left
        anchors.leftMargin: mark.lead + Ui.px(18)
        anchors.verticalCenter: parent.verticalCenter
        text: mark.name
        color: mark.ink
        small: true
        font.weight: mark.pill ? Font.DemiBold : Font.Normal
    }
}
