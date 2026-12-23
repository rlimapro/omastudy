import QtQuick

Text {
    property bool muted: false
    property bool small: false
    color: muted ? roles.textMuted : roles.text
    font.family: Ui.family
    font.pixelSize: small ? Ui.small : Ui.base
    font.features: { "tnum": 1, "cv11": 1 }
    elide: wrapMode === Text.NoWrap ? Text.ElideRight : Text.ElideNone
    horizontalAlignment: Text.AlignLeft  // said outright, so that mirroring flips it
    textFormat: Text.PlainText
    lineHeight: wrapMode === Text.NoWrap ? 1 : 1.12
}
