import QtQuick 2.12

Rectangle {
    id: card
    property var theme
    property real pressX: 0
    property real pressY: 0
    property real pressure: 0
    property bool pressed: false
    property bool pressEnabled: true
    property bool scrolling: false
    property bool compactGlow: false
    radius: 12
    color: theme ? theme.surface : "#1A1B21"
    border.width: 1
    border.color: theme ? theme.border : "#2C2D34"

    function updatePress(x, y) {
        pressX = Math.max(-1, Math.min(1, 2 * x / width - 1));
        pressY = Math.max(-1, Math.min(1, 2 * y / height - 1));
        rim.requestPaint();
    }
    function resetPress() {
        pressed = false;
        sink.stop();
        rebound.stop();
        pressure = 0;
    }
    function releasePress() {
        if (!pressed) return;
        pressed = false;
        // 极短的轻点仍完成按下动画，再由 sink.onFinished 回弹。
        if (!sink.running || pressure > 0.4) {
            sink.stop();
            rebound.restart();
        }
    }
    // 滚动接管后冻结触点，后续移动和抬手都不再改变本次回弹。
    onScrollingChanged: if (scrolling) releasePress()
    onVisibleChanged: if (!visible) resetPress()
    onEnabledChanged: if (!enabled) resetPress()

    transform: [
        Rotation {
            origin.x: card.width / 2
            origin.y: card.height / 2
            axis { x: 1; y: 0; z: 0 }
            angle: -12 * card.pressY * card.pressure
        },
        Rotation {
            origin.x: card.width / 2
            origin.y: card.height / 2
            axis { x: 0; y: 1; z: 0 }
            angle: 8 * card.pressX * card.pressure
        },
        Scale {
            origin.x: card.width / 2
            origin.y: card.height / 2
            xScale: 1 - 0.018 * card.pressure
            yScale: 1 - 0.045 * card.pressure
        }
    ]
    NumberAnimation {
        id: sink
        target: card
        property: "pressure"
        to: 1
        duration: 125
        easing.type: Easing.OutQuad
        onFinished: if (!card.pressed) rebound.restart()
    }
    NumberAnimation {
        id: rebound
        target: card
        property: "pressure"
        to: 0
        duration: 175
        easing.type: Easing.OutCubic
    }
    Canvas {
        id: rim
        anchors.fill: parent
        anchors.margins: -1
        z: 1
        antialiasing: true
        smooth: true
        opacity: card.pressure
        onPaint: {
            if (!card.theme) return;
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            var px = 1 + (1 + card.pressX) * card.width / 2;
            var py = 1 + (1 + card.pressY) * card.height / 2;
            var reach = card.compactGlow ? card.height * 0.95 : width * 0.52;
            var glow = ctx.createRadialGradient(px, py, 0, px, py, reach);
            glow.addColorStop(0, card.theme.accentText);
            glow.addColorStop(0.52, Qt.rgba(card.theme.accent.r, card.theme.accent.g, card.theme.accent.b, 0.40));
            glow.addColorStop(1, Qt.rgba(card.theme.accentLine.r, card.theme.accentLine.g, card.theme.accentLine.b,
                                         card.compactGlow ? 0 : 0.08));
            ctx.strokeStyle = glow;
            ctx.lineWidth = 2;
            ctx.beginPath();
            ctx.roundedRect(2, 2, card.width - 2, card.height - 2, card.radius - 1, card.radius - 1);
            ctx.stroke();
        }
    }
    // 在按钮上方被动观察触点，先收到按压轨迹，再让按钮接收点击。
    Loader {
        id: inputLoader
        anchors.fill: parent
        z: 2
        // 页面在点击中隐藏时，销毁观察器以清理 Qt 5 残留的被动抓取。
        active: card.visible && card.enabled && card.pressEnabled
        sourceComponent: Item {
            PointHandler {
                target: null
                acceptedButtons: Qt.LeftButton
                onPointChanged: if (active && card.pressed) card.updatePress(point.position.x, point.position.y)
                onActiveChanged: {
                    if (active && !card.scrolling) {
                        card.pressed = true;
                        rebound.stop();
                        card.updatePress(point.position.x, point.position.y);
                        sink.restart();
                    } else card.releasePress();
                }
            }
        }
    }
}
