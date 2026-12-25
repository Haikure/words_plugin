import QtQuick 2.12

// 通用顶部栏：左自绘返回图标，中标题，右可选徽章/动作按钮。
Item {
    id: root
    property var theme
    property string title: ""
    property string rightText: ""
    property string rightIcon: ""
    property color rightBg: theme ? theme.accentSoft : "#25303C"
    property color rightBorder: theme ? theme.accentLine : "#335C84"
    property color rightInk: theme ? theme.accentText : "#8BB0D6"
    property color rightIconInk: rightInk
    property bool rightClickable: false
    property string rightObjectName: ""
    property string actionIcon: ""
    property string actionText: ""
    property bool actionEnabled: true
    property bool showBack: true

    signal backClicked()
    signal rightClicked()
    signal actionClicked()

    height: 30

    Rectangle {
        anchors.fill: parent
        color: theme.surface
        opacity: 0.94
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 1
            color: theme.border
        }
    }

    // 返回按钮
    Rectangle {
        objectName: "topBarBack"
        visible: root.showBack
        anchors.left: parent.left
        anchors.leftMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        width: 24
        height: 22
        radius: 6
        color: backMa.pressed && backMa.containsMouse ? theme.surfaceRaised : "transparent"
        scale: backMa.pressed && backMa.containsMouse ? 0.92 : 1.0
        Behavior on scale { NumberAnimation { duration: 70 } }

        AppIcon {
            anchors.centerIn: parent
            width: 14
            height: 14
            kind: "back"
            ink: theme.textSecondary
        }

        MouseArea {
            id: backMa
            preventStealing: true
            anchors.fill: parent
            anchors.margins: -3
            onClicked: root.backClicked()
        }
    }

    // 标题
    Text {
        anchors.centerIn: parent
        width: parent.width - 120
        horizontalAlignment: Text.AlignHCenter
        text: root.title
        color: theme.textPrimary
        font.pixelSize: 12
        font.bold: true
        font.family: theme.fontFamily
        elide: Text.ElideRight
    }

    // 右侧计数 + 动作按钮（如“斩”）
    Row {
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        spacing: 5

        Rectangle {
            objectName: root.rightObjectName
            visible: root.rightText !== "" || root.rightIcon !== ""
            anchors.verticalCenter: parent.verticalCenter
            height: 19
            width: rightRow.implicitWidth + (root.rightIcon !== "" ? 11 : 10)
            radius: 9.5
            color: root.rightClickable && rightMa.pressed && rightMa.containsMouse
                   ? Qt.lighter(root.rightBg, 1.2) : root.rightBg
            border.width: 1
            border.color: root.rightBorder
            scale: root.rightClickable && rightMa.pressed && rightMa.containsMouse ? 0.93 : 1.0
            Behavior on scale { NumberAnimation { duration: 70 } }

            Row {
                id: rightRow
                anchors.centerIn: parent
                spacing: 3

                AppIcon {
                    visible: root.rightIcon !== ""
                    anchors.verticalCenter: parent.verticalCenter
                    width: 13
                    height: 13
                    kind: root.rightIcon
                    ink: root.rightIconInk
                }

                Text {
                    id: rightLbl
                    visible: root.rightText !== ""
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.rightText
                    color: root.rightInk
                    font.pixelSize: 10
                    font.bold: root.rightClickable
                    font.family: theme.fontFamily
                }
            }

            MouseArea {
                id: rightMa
                enabled: root.rightClickable
                preventStealing: true
                anchors.fill: parent
                anchors.margins: -3
                onClicked: root.rightClicked()
            }
        }

        Rectangle {
            visible: root.actionIcon !== "" || root.actionText !== ""
            enabled: root.actionEnabled
            anchors.verticalCenter: parent.verticalCenter
            height: 20
            width: actionRow.implicitWidth + 10
            radius: 7
            color: actionMa.pressed ? theme.dangerSoft : theme.surfaceRaised
            border.width: 1
            border.color: Qt.darker(color, 1.22)
            scale: actionMa.pressed ? 0.93 : 1.0
            Behavior on scale { NumberAnimation { duration: 70 } }

            Row {
                id: actionRow
                anchors.centerIn: parent
                spacing: 3
                AppIcon {
                    visible: root.actionIcon !== ""
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    height: 14
                    kind: root.actionIcon
                    ink: theme.danger
                }
                Text {
                    objectName: "topBarAction"
                    visible: root.actionText !== ""
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.actionText
                    color: theme.textSecondary
                    font.pixelSize: 10
                    font.family: theme.fontFamily
                }
            }

            MouseArea {
                id: actionMa
                anchors.fill: parent
                anchors.margins: -2
                onClicked: root.actionClicked()
            }
        }
    }
}
