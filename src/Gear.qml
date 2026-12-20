import QtQuick
import QtQuick.Shapes

// Drawn here because a font may show its own as a colored emoji.
Shape {
    id: gear
    property color color: roles.textMuted
    width: 16
    height: 16
    scale: Ui.px(16) / 16
    preferredRendererType: Shape.CurveRenderer
    ShapePath {
        strokeWidth: 1.2
        strokeColor: gear.color
        fillColor: "transparent"
        joinStyle: ShapePath.RoundJoin
        PathSvg { path: "M13.41 6.55 L15.51 6.81 L15.51 9.19 L13.41 9.45 L12.85 10.80 L14.15 12.47 L12.47 14.15 L10.80 12.85 L9.45 13.41 L9.19 15.51 L6.81 15.51 L6.55 13.41 L5.20 12.85 L3.53 14.15 L1.85 12.47 L3.15 10.80 L2.59 9.45 L0.49 9.19 L0.49 6.81 L2.59 6.55 L3.15 5.20 L1.85 3.53 L3.53 1.85 L5.20 3.15 L6.55 2.59 L6.81 0.49 L9.19 0.49 L9.45 2.59 L10.80 3.15 L12.47 1.85 L14.15 3.53 L12.85 5.20 Z M10.4 8 A2.4 2.4 0 1 0 5.6 8 A2.4 2.4 0 1 0 10.4 8 Z" }
    }
}
