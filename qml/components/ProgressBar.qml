import QtQuick 2.12
import "Hatch.js" as Hatch

Rectangle {
    id: root
    property var theme
    property real value: 0
    property color fillColor: theme ? theme.accent : "#3676B3"
    property color trackColor: theme ? theme.border : "#2C2D34"
    implicitHeight: 7
    radius: height / 2
    color: trackColor

    Rectangle {
        id: fill
        width: Math.max(0, Math.min(1, root.value)) * root.width
        height: root.height
        radius: Math.min(height, width) / 2
        color: Qt.darker(root.fillColor, 1.25)
    }

    // 斜纹仅作装饰，首帧和页面恢复时底色与进度始终由矩形绘制。
    Canvas {
        objectName: "progressHatch"
        anchors.fill: parent
        readonly property real length: fill.width
        readonly property color ink: Qt.lighter(root.fillColor, 1.65)
        onLengthChanged: requestPaint()
        onInkChanged: requestPaint()
        onAvailableChanged: if (available) requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        onPaint: {
            if (!width || !height) return;
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            ctx.beginPath();
            ctx.roundedRect(0, 0, width, height, root.radius, root.radius);
            Hatch.fill(ctx, width, height, Qt.rgba(1, 1, 1, 0.07), 3.6, 1.2);
            if (!length) return;
            ctx.beginPath();
            ctx.roundedRect(0, 0, length, height, fill.radius, fill.radius);
            Hatch.fill(ctx, length, height, ink, 3.6, 1.2);
        }
    }
}
