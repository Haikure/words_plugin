import QtQuick 2.12

// 短内容垂直居中，长内容可拖动，滚动条保持在视口内。
Item {
    id: root
    default property alias contents: holder.data
    property alias contentItem: holder
    property alias contentHeight: scroll.contentHeight
    property alias offset: scroll.contentY
    readonly property bool dragging: scroll.dragging
    property color indicator: "#8BB0D6"
    property real inset: 0
    function reset() { scroll.cancelFlick(); scroll.contentY = 0; }

    Flickable {
        id: scroll
        anchors.fill: parent
        clip: true
        contentWidth: width
        interactive: contentHeight > height
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        Item { id: holder; width: scroll.width; height: scroll.contentHeight }
    }
    Rectangle {
        visible: scroll.interactive
        anchors.right: parent.right
        anchors.rightMargin: root.inset
        width: 2
        radius: 1
        readonly property real trackHeight: parent.height - 2 * root.inset
        height: Math.max(6, trackHeight * scroll.visibleArea.heightRatio)
        y: root.inset + (trackHeight - height) * scroll.contentY / Math.max(1, scroll.contentHeight - scroll.height)
        color: root.indicator
        opacity: scroll.moving ? 1 : 0.65
    }
}
