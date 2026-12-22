.pragma library

// 在调用方刚绘制的封闭路径内填入平行斜线，单独裁剪，保留轮廓。
function fill(ctx, width, height, ink, gap, weight) {
    ctx.save();
    ctx.clip();
    ctx.strokeStyle = ink;
    ctx.lineWidth = weight;
    ctx.beginPath();
    for (var x = -height; x <= width; x += gap) {
        ctx.moveTo(x, height);
        ctx.lineTo(x + height, 0);
    }
    ctx.stroke();
    ctx.restore();
}
