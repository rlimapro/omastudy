import QtQuick
import QtQuick.Layouts

// A page of the document, as it was published.
Panel {
    id: panel
    property url source
    property int number: 0
    title: qsTr("Page %1").arg(number)
    width: Math.min(Ui.px(820), parent.width - 32)
    function openFor(image, page) { source = image; number = page; open() }
    onAccepted: close()
    Image {
        Layout.fillWidth: true
        Layout.preferredHeight: implicitWidth > 0 ? width * implicitHeight / implicitWidth : 0
        source: panel.source
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        Accessible.name: panel.title
    }
    buttons: [AppButton { text: qsTr("Close"); key: "Esc"; onClicked: panel.close() }]
}
