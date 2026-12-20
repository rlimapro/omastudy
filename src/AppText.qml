import QtQuick

Text {
    property bool muted: false
    property bool small: false
    color: muted ? roles.textMuted : roles.text
    font.pixelSize: small ? Ui.small : Ui.base
    elide: wrapMode === Text.NoWrap ? Text.ElideRight : Text.ElideNone
    horizontalAlignment: Text.AlignLeft  // said outright, so that mirroring flips it
    textFormat: Text.PlainText
}
