import QtQuick 2.12
import "Hatch.js" as Hatch

Canvas {
    id: icon
    width: 20
    height: 20
    property string kind: "play"
    property color ink: "#8BB0D6"
    property real strokeWidth: 1.65

    onKindChanged: requestPaint()
    onInkChanged: requestPaint()
    onStrokeWidthChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        var ctx = getContext("2d");
        ctx.clearRect(0, 0, width, height);
        ctx.save();
        ctx.scale(width / 24, height / 24);
        ctx.strokeStyle = ink;
        ctx.lineWidth = strokeWidth;
        ctx.lineCap = "round";
        ctx.lineJoin = "round";
        ctx.beginPath();
        var hatch = true;
        if (kind === "back" || kind === "chevron") {
            var dx = kind === "back" ? -1 : 1;
            ctx.moveTo(12 - 3.5*dx, 4);
            ctx.lineTo(12 + 4*dx, 12);
            ctx.lineTo(12 - 3.5*dx, 20);
            ctx.lineWidth = 2.4;
            hatch = false;
        } else if (kind === "play") {
            ctx.moveTo(5, 2.8);
            ctx.lineTo(21, 12);
            ctx.lineTo(5, 21.2);
            ctx.closePath();
        } else if (kind === "book") {
            ctx.moveTo(2, 4);
            ctx.quadraticCurveTo(7, 2, 12, 5.5);
            ctx.quadraticCurveTo(17, 2, 22, 4);
            ctx.lineTo(22, 19);
            ctx.quadraticCurveTo(17, 17, 12, 20.5);
            ctx.quadraticCurveTo(7, 17, 2, 19);
            ctx.closePath();
            ctx.moveTo(12, 5.5);
            ctx.lineTo(12, 20.5);
        } else if (kind === "practice") {
            ctx.moveTo(14, 1.5);
            ctx.lineTo(3, 14);
            ctx.lineTo(10, 14);
            ctx.lineTo(9, 22.5);
            ctx.lineTo(21, 9.5);
            ctx.lineTo(14, 9.5);
            ctx.closePath();
        } else if (kind === "forgetful") {
            ctx.roundedRect(4, 2, 16, 20, 2, 2);
            ctx.moveTo(8, 2);
            ctx.lineTo(8, 22);
            ctx.stroke();
            ctx.beginPath();
            ctx.rect(4, 3, 4, 18);
            Hatch.fill(ctx, 24, 24, ink, 3.2, 1.15);
            ctx.beginPath();
            ctx.moveTo(11, 9);
            ctx.lineTo(17, 15);
            ctx.moveTo(11, 15);
            ctx.lineTo(17, 9);
            ctx.lineWidth = 2;
            hatch = false;
        } else if (kind === "settings") {
            for (var i = 0; i < 32; ++i) {
                var a = (i + 0.5) * Math.PI / 16;
                var r = (i % 4 === 0 || i % 4 === 3) ? 10.8 : 8.2;
                var x = 12 + Math.cos(a) * r, y = 12 + Math.sin(a) * r;
                if (i === 0) ctx.moveTo(x, y);
                else ctx.lineTo(x, y);
            }
            ctx.closePath();
            ctx.moveTo(15.5, 12);
            ctx.arc(12, 12, 3.5, 0, -2*Math.PI, true);
        } else if (kind === "cut") {
            ctx.moveTo(3, 21);
            ctx.lineTo(15, 4);
            ctx.lineTo(22, 2);
            ctx.lineTo(20, 9);
            ctx.closePath();
            ctx.moveTo(4, 12);
            ctx.lineTo(12, 20);
        } else if (kind === "check") {
            ctx.moveTo(1.8, 12);
            ctx.lineTo(5, 9);
            ctx.lineTo(10, 14);
            ctx.lineTo(19, 4);
            ctx.lineTo(22, 7);
            ctx.lineTo(10, 20);
            ctx.closePath();
        } else if (kind === "eye") {
            ctx.moveTo(1, 12);
            ctx.quadraticCurveTo(12, -2, 23, 12);
            ctx.quadraticCurveTo(12, 26, 1, 12);
            ctx.closePath();
            ctx.stroke();
            ctx.beginPath();
            ctx.arc(12, 12, 4.4, 0, Math.PI*2);
        } else if (kind === "flame") {
            ctx.moveTo(13.2, 1.8);
            ctx.bezierCurveTo(14.0, 5.8, 19.8, 8.6, 19.6, 14.3);
            ctx.bezierCurveTo(19.5, 18.8, 16.2, 21.8, 12.0, 21.8);
            ctx.bezierCurveTo(7.5, 21.8, 4.3, 18.6, 4.4, 14.1);
            ctx.bezierCurveTo(4.5, 10.6, 6.4, 8.2, 8.0, 6.2);
            ctx.bezierCurveTo(7.9, 8.8, 8.8, 10.6, 10.3, 11.2);
            ctx.bezierCurveTo(9.4, 7.6, 10.8, 4.2, 13.2, 1.8);
            ctx.closePath();
            ctx.lineWidth = 1.9;
        }
        ctx.stroke();
        if (hatch) Hatch.fill(ctx, 24, 24, ink, 3.6, 1.05);
        ctx.restore();
    }
}
