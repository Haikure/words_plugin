import QtQuick 2.12
import "components"

Item {
    id: root
    objectName: "settingsPage"
    property var theme
    signal back()

    TopBar {
        id: topBar
        width: parent.width
        theme: root.theme
        title: "学习设置"
        onBackClicked: root.back()
    }

    Column {
        anchors.top: topBar.bottom
        anchors.topMargin: 4
        x: 8
        width: parent.width - 16
        spacing: 3

        Repeater {
            model: [
                { label: "每日目标", key: "dailyNewLimit", values: [5,10,20,30,50] },
                { label: "自由练习", key: "practiceCount", values: [5,10,20,30,50],
                  labels: ["5词","10词","20词","30词","50词"] },
                { label: "休息提醒", key: "reminderMinutes", values: [0,5,10,15,20,30,60],
                  labels: ["关","5分","10分","15分","20分","30分","60分"] },
                { label: "选词方式", key: "wordOrderMode", values: [0,1], labels: ["全库随机","按词频"] },
                { label: "出题方向", key: "reviewMode", values: [0,1,2], labels: ["混合","中→英","英→中"] }
            ]
            delegate: Row {
                id: setting
                readonly property var spec: modelData
                readonly property int current: wordController ? wordController[spec.key] : -1
                width: parent.width
                height: 24
                spacing: 4
                Text {
                    width: 58
                    anchors.verticalCenter: parent.verticalCenter
                    text: setting.spec.label
                    color: theme.textSecondary
                    font.pixelSize: 11
                    font.family: theme.fontFamily
                }
                Repeater {
                    model: setting.spec.values
                    delegate: Rectangle {
                        readonly property bool selected: setting.current === modelData
                        objectName: setting.spec.key + modelData
                        width: (setting.width - 58) / setting.spec.values.length - setting.spacing
                        height: setting.height
                        radius: 6
                        color: tap.pressed ? theme.accentDeep : selected ? theme.accent : theme.surfaceRaised
                        border.width: 1
                        border.color: Qt.darker(color, 1.22)
                        Text {
                            anchors.centerIn: parent
                            // 小字号选项使用独立文字纹理，避免与返回按钮缩放共用字形批次。
                            renderType: Text.NativeRendering
                            text: setting.spec.labels ? setting.spec.labels[index] : modelData
                            color: selected ? "#FFFFFF" : theme.textSecondary
                            font.pixelSize: 10
                            font.bold: selected
                            font.family: theme.fontFamily
                        }
                        MouseArea {
                            id: tap
                            anchors.fill: parent
                            onClicked: if (wordController) wordController[setting.spec.key] = modelData
                        }
                    }
                }
            }
        }
    }
}
