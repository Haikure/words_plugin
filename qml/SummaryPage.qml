import QtQuick 2.12
import "components"

// 结算页：自绘对勾图标 + 统计卡片 + 返回主页
Item {
    id: root
    property var theme
    signal done()
    signal requestExtraStudy(int count)
    signal requestPracticeAgain()

    readonly property var s: wordController ? wordController.currentSummary : ({})
    readonly property int total: s.total || 0
    readonly property int correct: s.correct || 0
    readonly property int wrong: s.wrong || 0
    readonly property bool isPractice: !!s.isPractice
    readonly property bool canAddNew: !isPractice && wordController && !wordController.hasUnfinishedStudy
                                     && wordController.newRemainingCount === 0
                                     && wordController.totalWords > wordController.learnedCount

    Column {
        anchors.centerIn: parent
        width: parent.width - 28
        spacing: 10

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 26
                height: 26
                radius: 13
                color: theme.successSoft
                border.width: 1
                border.color: theme.success
                AppIcon {
                    anchors.centerIn: parent
                    width: 18
                    height: 18
                    kind: "check"
                    ink: theme.success
                }
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: s.title || "本次学习完成"
                color: theme.textPrimary
                font.pixelSize: 15
                font.bold: true
                font.family: theme.fontFamily
            }
        }

        Rectangle {
            width: parent.width
            height: 44
            radius: 10
            color: theme.surface
            border.width: 1
            border.color: theme.border

            Row {
                anchors.fill: parent
                Repeater {
                    model: [
                        { label: "本次词数", value: root.total,   ink: theme.textPrimary },
                        { label: "记住",     value: root.correct, ink: theme.success },
                        { label: "重来",     value: root.wrong,   ink: theme.danger }
                    ]
                    delegate: Item {
                        width: parent.width / 3
                        height: parent.height
                        Column {
                            anchors.centerIn: parent
                            spacing: 1
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.value
                                color: modelData.ink
                                font.pixelSize: 14
                                font.bold: true
                                font.family: theme.fontFamily
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.label
                                color: theme.textFaint
                                font.pixelSize: 9
                                font.family: theme.fontFamily
                            }
                        }
                    }
                }
            }
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 6
            PillButton {
                objectName: "summaryDone"
                theme: root.theme
                primary: !root.canAddNew && !root.isPractice
                width: root.canAddNew ? 100 : (root.isPractice ? 106 : 120)
                text: "返回主页"
                onClicked: root.done()
            }
            PillButton {
                objectName: "practiceAgain"
                visible: root.isPractice
                theme: root.theme
                primary: true
                width: 106
                text: "再来一轮"
                onClicked: root.requestPracticeAgain()
            }
            Repeater {
                model: root.canAddNew ? [5,10] : []
                delegate: PillButton {
                    objectName: "extraStudy" + modelData
                    theme: root.theme
                    primary: true
                    width: 86
                    text: "再学" + modelData + "个"
                    onClicked: root.requestExtraStudy(modelData)
                }
            }
        }
    }
}
