import QtQuick

// The keys still work, but the app is no longer taught by them: their caps
// are not drawn.
Item {
    property string key
    property color ink
    property color ground
    visible: false
    implicitWidth: 0
    implicitHeight: 0
}
