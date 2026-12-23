import QtQuick

// A glyph of the Nerd Font that Omarchy always has, coloured like text.
Text {
    property string glyph
    property int size: Ui.base + 2
    text: glyph
    color: roles.text
    font.family: Ui.icons
    font.pixelSize: size
    textFormat: Text.PlainText
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
}
