import QtQuick 2.12

// 只在换题时滑入，同一题的揭示、评分反馈和滚动不触发动画。
Translate {
    id: slide
    property string eventId: ""
    property string previousId: ""
    property real progress: 1
    readonly property bool running: enter.running
    x: 24 * (1 - progress)

    onEventIdChanged: {
        enter.stop();
        progress = 1;
        if (previousId && eventId) enter.start();
        previousId = eventId;
    }
    property NumberAnimation enter: NumberAnimation {
        target: slide
        property: "progress"
        from: 0
        to: 1
        duration: 190
        easing.type: Easing.OutCubic
    }
}
