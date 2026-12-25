import QtQuick 2.12
import "components"

// 打卡热力图页：GitHub 风格按周列 × 星期行矩阵，支持横向滑动查看近一年记录并点选查看当日明细。
Item {
    id: root
    objectName: "heatmapPage"
    property var theme
    signal back()

    readonly property int cellSize: 9
    readonly property int cellGap: 2
    readonly property int step: cellSize + cellGap
    readonly property int gridHeight: 7 * cellSize + 6 * cellGap

    property int weeks: 52
    property int todayIndex: -1
    property int streakDays: 0
    property int longestStreak: 0
    property int activeDays: 0
    property int totalWords: 0
    property var months: []
    property var cells: []
    property int selectedIndex: -1
    property bool ready: false
    property bool initialScrollDone: false

    readonly property int gridWidth: Math.max(1, weeks) * step - cellGap
    readonly property var selectedCell: (selectedIndex >= 0 && selectedIndex < cells.length)
                                        ? cells[selectedIndex] : null

    function levelColor(level) {
        if (!theme) return "#23252E";
        if (level === 1) return theme.heat1;
        if (level === 2) return theme.heat2;
        if (level === 3) return theme.heat3;
        if (level >= 4) return theme.heat4;
        return theme.heat0;
    }

    function badgeText() {
        if (streakDays > 0 && activeDays > streakDays)
            return "连" + streakDays + " · 共" + activeDays + "天";
        if (streakDays > 0)
            return "连续 " + streakDays + "天";
        if (activeDays > 0)
            return "共 " + activeDays + "天";
        return "0天";
    }

    function formatDetail(cell) {
        if (!cell || cell.isFuture) return "点选方格查看当日记录";
        var dateText = cell.month + "月" + cell.dateNum + "日";
        if (cell.isToday) dateText += " (今天)";
        if (cell.total > 0) {
            var parts = [];
            if (cell.learned > 0) parts.push("新" + cell.learned);
            if (cell.reviewed > 0) parts.push("复" + cell.reviewed);
            if (cell.seconds >= 60) parts.push(Math.round(cell.seconds / 60) + "分");
            return dateText + " · " + parts.join(" ");
        }
        if (cell.seconds > 0) {
            var mins = Math.round(cell.seconds / 60);
            return dateText + " · 练习 " + (mins > 0 ? (mins + "分") : "<1分");
        }
        return dateText + " · 无学习记录";
    }

    function scrollToLatest() {
        flick.cancelFlick();
        flick.contentX = Math.max(0, flick.contentWidth - flick.width);
    }

    function refresh(resetView) {
        var data = wordController ? wordController.heatmapData(52) : null;
        if (!data) return;
        var prevDay = selectedCell ? selectedCell.day : "";
        weeks = data.weeks || 52;
        todayIndex = data.todayIndex !== undefined ? data.todayIndex : -1;
        streakDays = data.streakDays || 0;
        longestStreak = data.longestStreak || 0;
        activeDays = data.activeDays || 0;
        totalWords = data.totalWords || 0;
        months = data.months || [];
        cells = data.cells || [];

        var nextIndex = todayIndex;
        if (!resetView && prevDay !== "") {
            for (var i = 0; i < cells.length; ++i) {
                if (cells[i].day === prevDay && !cells[i].isFuture) {
                    nextIndex = i;
                    break;
                }
            }
        }
        selectedIndex = nextIndex;
        gridCanvas.requestPaint();
        if (resetView || !initialScrollDone) {
            initialScrollDone = true;
            Qt.callLater(scrollToLatest);
        }
    }

    Component.onCompleted: {
        ready = true;
        refresh(true);
    }
    onVisibleChanged: {
        if (visible && ready) refresh(true);
    }

    Connections {
        target: wordController
        function onStatsChanged() {
            if (root.visible) root.refresh(false);
        }
    }

    TopBar {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        theme: root.theme
        title: "学习热力图"
        rightIcon: "flame"
        rightText: root.badgeText()
        rightBg: root.streakDays > 0 ? theme.accentAltSoft
               : (root.activeDays > 0 ? theme.accentSoft : theme.surfaceRaised)
        rightBorder: root.streakDays > 0
                     ? Qt.rgba(theme.accentAlt.r, theme.accentAlt.g, theme.accentAlt.b, 0.55)
                     : (root.activeDays > 0 ? theme.accentLine : theme.border)
        rightInk: root.streakDays > 0 ? theme.accentAlt
                : (root.activeDays > 0 ? theme.accentText : theme.textFaint)
        rightIconInk: root.streakDays > 0 ? theme.accentAlt : theme.textFaint
        onBackClicked: root.back()
    }

    // 主热力图卡片
    Rectangle {
        id: card
        anchors.top: topBar.bottom
        anchors.topMargin: 6
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        height: 102
        radius: 10
        color: theme.surface
        border.width: 1
        border.color: theme.border

        // 左侧固定星期刻度（隔行标注，避免 7 行拥挤）
        Item {
            x: 6
            y: 18
            width: 12
            height: root.gridHeight

            Repeater {
                model: [
                    { row: 0, label: "一" },
                    { row: 2, label: "三" },
                    { row: 4, label: "五" },
                    { row: 6, label: "日" }
                ]
                delegate: Text {
                    y: modelData.row * root.step
                    width: parent.width
                    height: root.cellSize
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: modelData.label
                    color: theme.textFaint
                    font.pixelSize: 8
                    font.family: theme.fontFamily
                }
            }
        }

        // 右侧可横向滑动的 52 周热力图（275px 精确对齐 25 个完整周列，避免左缘截断半格）
        Flickable {
            id: flick
            objectName: "heatmapFlick"
            anchors.left: parent.left
            anchors.leftMargin: 21
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.top: parent.top
            anchors.topMargin: 5
            height: 91
            clip: true
            contentWidth: contentHolder.width
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds

            Item {
                id: contentHolder
                width: Math.max(flick.width, root.gridWidth + 2)
                height: flick.height

                // 月份标签随网格同步滚动；临近左边缘将发生半字裁切时隐藏
                Repeater {
                    model: root.months
                    delegate: Text {
                        x: modelData.week * root.step + 1
                        y: 0
                        visible: x >= flick.contentX - 1 && x + implicitWidth <= flick.contentX + flick.width + 2
                        text: modelData.label
                        color: theme.textFaint
                        font.pixelSize: 8
                        font.family: theme.fontFamily
                    }
                }

                Canvas {
                    id: gridCanvas
                    objectName: "heatmapCanvas"
                    x: 0
                    y: 12
                    width: root.gridWidth + 2
                    height: root.gridHeight + 2
                    antialiasing: true

                    onPaint: {
                        var ctx = getContext("2d");
                        ctx.clearRect(0, 0, width, height);
                        var list = root.cells;
                        if (!list || list.length === 0) return;

                        var cs = root.cellSize;
                        var st = root.step;
                        var r = 2;
                        var emptyBorder = Qt.rgba(theme.border.r, theme.border.g, theme.border.b, 0.85);

                        for (var i = 0; i < list.length; ++i) {
                            var cell = list[i];
                            if (!cell || cell.isFuture) continue;
                            var col = Math.floor(i / 7);
                            var row = i % 7;
                            var cx = 1 + col * st;
                            var cy = 1 + row * st;

                            ctx.beginPath();
                            ctx.roundedRect(cx, cy, cs, cs, r, r);
                            ctx.fillStyle = root.levelColor(cell.level);
                            ctx.fill();

                            if (cell.level === 0) {
                                ctx.lineWidth = 0.7;
                                ctx.strokeStyle = emptyBorder;
                                ctx.stroke();
                            }

                            if (i === root.selectedIndex) {
                                ctx.beginPath();
                                ctx.roundedRect(cx - 0.5, cy - 0.5, cs + 1, cs + 1, r + 0.5, r + 0.5);
                                ctx.lineWidth = 1.25;
                                ctx.strokeStyle = theme.textPrimary;
                                ctx.stroke();
                            } else if (cell.isToday) {
                                ctx.beginPath();
                                ctx.roundedRect(cx + 0.4, cy + 0.4, cs - 0.8, cs - 0.8, r, r);
                                ctx.lineWidth = 0.9;
                                ctx.strokeStyle = theme.accentAlt;
                                ctx.stroke();
                            }
                        }
                    }

                    MouseArea {
                        id: gridMa
                        anchors.fill: parent
                        onClicked: {
                            var col = Math.floor((mouse.x - 1) / root.step);
                            var row = Math.floor((mouse.y - 1) / root.step);
                            if (col < 0 || col >= root.weeks || row < 0 || row >= 7) return;
                            var idx = col * 7 + row;
                            var cell = root.cells[idx];
                            if (cell && !cell.isFuture) {
                                root.selectedIndex = idx;
                                gridCanvas.requestPaint();
                            }
                        }
                    }
                }
            }
        }

        // 底部极细横向滚动条，提示可左右查看近一年记录
        Rectangle {
            visible: flick.contentWidth > flick.width
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 3
            height: 2
            radius: 1
            readonly property real trackLeft: flick.x
            readonly property real trackWidth: flick.width
            width: Math.max(18, trackWidth * flick.visibleArea.widthRatio)
            x: trackLeft + (trackWidth - width) * flick.contentX / Math.max(1, flick.contentWidth - flick.width)
            color: theme.accentText
            opacity: flick.moving ? 0.85 : 0.32
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }
    }

    // 底部：左侧选中日期详情 + 右侧五级图例
    Item {
        anchors.top: card.bottom
        anchors.topMargin: 5
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        height: 20

        Text {
            objectName: "heatmapDetail"
            anchors.left: parent.left
            anchors.right: legendRow.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            text: root.formatDetail(root.selectedCell)
            color: root.selectedCell && (root.selectedCell.total > 0 || root.selectedCell.seconds > 0)
                   ? theme.textPrimary : theme.textSecondary
            font.pixelSize: 10
            font.family: theme.fontFamily
            elide: Text.ElideRight
        }

        Row {
            id: legendRow
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "少"
                color: theme.textFaint
                font.pixelSize: 8
                font.family: theme.fontFamily
                rightPadding: 2
            }

            Repeater {
                model: 5
                delegate: Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 7
                    height: 7
                    radius: 2
                    color: root.levelColor(index)
                    border.width: index === 0 ? 1 : 0
                    border.color: theme.border
                }
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "多"
                color: theme.textFaint
                font.pixelSize: 8
                font.family: theme.fontFamily
                leftPadding: 2
            }
        }
    }
}
