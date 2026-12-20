import QtQuick
import QtQuick.Templates as T

T.ScrollBar {
    id: bar
    implicitWidth: Ui.px(4)
    implicitHeight: Ui.px(4)
    policy: size < 1 ? T.ScrollBar.AlwaysOn : T.ScrollBar.AlwaysOff
    visible: size < 1
    minimumSize: 0.08
    contentItem: Rectangle {
        implicitWidth: Ui.px(4)
        implicitHeight: Ui.px(4)
        color: bar.pressed || bar.hovered ? roles.control : roles.border
        radius: Ui.corner
    }
}
