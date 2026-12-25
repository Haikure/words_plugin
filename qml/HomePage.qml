import QtQuick 2.12
import "components"

// 主页：zhiri 风格双区卡片（左：主学习行动 + Anki 新/学/复数字；右：练习/易忘词/词库/设置）
Item {
    id: root
    objectName: "homePage"
    property var theme

    signal requestStudy()
    signal requestExtraStudy(int count)
    signal requestPractice()
    signal requestForgetfulWords()
    signal requestDictSelect()
    signal requestSettings()
    signal requestHeatmap()
    signal requestExit()

    readonly property int newCount:      wordController ? wordController.newRemainingCount : 0
    readonly property int learningCount: wordController ? wordController.learningCount : 0
    readonly property int reviewCount:   wordController ? wordController.dueReviewCount : 0
    readonly property int totalTodo:     newCount + learningCount + reviewCount
    readonly property int learnedTotal:  wordController ? wordController.learnedCount : 0
    readonly property int dictTotal:     wordController ? wordController.totalWords : 0
    readonly property int streak:        wordController ? wordController.streakDays : 0
    readonly property bool canAddNew: wordController && !wordController.hasUnfinishedStudy
                                     && totalTodo === 0 && dictTotal > learnedTotal
    readonly property string dictName:   wordController && wordController.currentDictName
                                         ? wordController.currentDictName : "未选择词库"

    TopBar {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        theme: root.theme
        title: "背单词"
        rightIcon: "flame"
        rightText: "连续 " + root.streak + "天"
        rightClickable: true
        rightObjectName: "openHeatmap"
        rightBg: root.streak > 0 ? theme.accentAltSoft : theme.surfaceRaised
        rightBorder: root.streak > 0
                     ? Qt.rgba(theme.accentAlt.r, theme.accentAlt.g, theme.accentAlt.b, 0.55)
                     : theme.border
        rightInk: root.streak > 0 ? theme.accentAlt : theme.textFaint
        rightIconInk: root.streak > 0 ? theme.accentAlt : theme.textFaint
        onBackClicked: root.requestExit()
        onRightClicked: root.requestHeatmap()
    }

    Row {
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 8
        anchors.topMargin: 6
        spacing: 8

        // 左区：主学习卡片（Anki 统计 + 开始学习按钮）
        PressureCard {
            objectName: "homeStudyCard"
            theme: root.theme
            width: 174
            height: parent.height
            radius: 12
            color: theme.surface
            border.width: 1
            border.color: theme.border

            Column {
                anchors.fill: parent
                anchors.margins: 9
                spacing: 7

                // 词库进度条
                Column {
                    width: parent.width
                    spacing: 3
                    Row {
                        width: parent.width
                        Text {
                            width: parent.width - progLbl.implicitWidth - 4
                            text: root.dictName
                            color: theme.textPrimary
                            font.pixelSize: 11
                            font.bold: true
                            font.family: theme.fontFamily
                            elide: Text.ElideRight
                        }
                        Text {
                            id: progLbl
                            text: root.learnedTotal + "/" + root.dictTotal
                            color: theme.textFaint
                            font.pixelSize: 10
                            font.family: theme.fontFamily
                        }
                    }
                    ProgressBar {
                        objectName: "homeProgress"
                        theme: root.theme
                        width: parent.width
                        value: root.dictTotal ? root.learnedTotal / root.dictTotal : 0
                    }
                }

                // Anki 三色数字：新词 / 学习中 / 待复习
                Row {
                    width: parent.width
                    spacing: 5
                    Repeater {
                        model: 3
                        delegate: Rectangle {
                            id: stat
                            readonly property string label: ["新词", "学习", "复习"][index]
                            readonly property int value: index === 0 ? root.newCount
                                                        : index === 1 ? root.learningCount : root.reviewCount
                            readonly property color ink: [theme.easy, theme.warning, theme.success][index]
                            width: (parent.width - 10) / 3
                            height: 36
                            radius: 8
                            color: theme.surfaceRaised
                            border.width: 1
                            border.color: theme.border
                            Column {
                                anchors.centerIn: parent
                                spacing: 1
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    objectName: "homeStatValue" + index
                                    text: stat.value
                                    color: stat.ink
                                    font.pixelSize: 13
                                    font.bold: true
                                    font.family: theme.fontFamily
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: stat.label
                                    color: theme.textFaint
                                    font.pixelSize: 9
                                    font.family: theme.fontFamily
                                }
                            }
                        }
                    }
                }

                PillButton {
                    objectName: "startStudy"
                    visible: !root.canAddNew
                    theme: root.theme
                    width: parent.width
                    height: 34
                    icon: "play"
                    primary: true
                    text: wordController && wordController.hasUnfinishedStudy ? "继续学习"
                        : root.totalTodo > 0 ? "开始学习"
                        : (wordController && wordController.nextLearningText) || "今日已完成"
                    onClicked: root.requestStudy()
                }
                Row {
                    visible: root.canAddNew
                    width: parent.width
                    spacing: 5
                    Repeater {
                        model: [5,10]
                        delegate: PillButton {
                            objectName: "extraStudy" + modelData
                            theme: root.theme
                            primary: true
                            width: (parent.width - 5) / 2
                            height: 34
                            text: "再学" + modelData + "个"
                            onClicked: root.requestExtraStudy(modelData)
                        }
                    }
                }
            }
        }

        Column {
            width: parent.width - 182
            height: parent.height
            spacing: 4

            Repeater {
                model: [
                    { icon: "practice", title: "自由练习", name: "startPractice", ink: theme.accentText },
                    { icon: "forgetful", title: "易忘词", name: "openForgetfulWords", ink: theme.danger },
                    { icon: "book", title: "切换词库", name: "openDicts", ink: theme.success },
                    { icon: "settings", title: "学习设置", name: "openSettings", ink: theme.warning }
                ]
                delegate: Rectangle {
                    objectName: modelData.name
                    width: parent.width
                    height: (parent.height - 12) / 4
                    radius: 8
                    color: navMa.pressed ? theme.surfaceRaised : theme.surface
                    border.width: 1
                    border.color: Qt.darker(color, 1.18)
                    scale: navMa.pressed ? 0.96 : 1.0
                    Behavior on scale { NumberAnimation { duration: 75 } }

                    AppIcon {
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        kind: modelData.icon
                        ink: modelData.ink
                    }
                    Text {
                        x: 38
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.icon === "practice" && wordController && wordController.hasUnfinishedPractice
                              ? "继续练习" : modelData.title
                        color: theme.textPrimary
                        font.pixelSize: 12
                        font.bold: true
                        font.family: theme.fontFamily
                    }
                    Text {
                        visible: modelData.icon === "forgetful"
                        anchors.right: arrow.left
                        anchors.rightMargin: 2
                        anchors.verticalCenter: parent.verticalCenter
                        text: wordController ? wordController.forgetfulWordCount : 0
                        color: theme.danger
                        font.pixelSize: 10
                        font.family: theme.fontFamily
                    }
                    AppIcon {
                        id: arrow
                        anchors.right: parent.right
                        anchors.rightMargin: 7
                        anchors.verticalCenter: parent.verticalCenter
                        width: 11
                        height: 11
                        kind: "chevron"
                        ink: theme.textFaint
                    }
                    MouseArea {
                        id: navMa
                        anchors.fill: parent
                        onClicked: {
                            if (modelData.icon === "practice") root.requestPractice();
                            else if (modelData.icon === "forgetful") root.requestForgetfulWords();
                            else if (modelData.icon === "book") root.requestDictSelect();
                            else root.requestSettings();
                        }
                    }
                }
            }
        }
    }
}
