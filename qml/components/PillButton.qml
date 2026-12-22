import QtQuick 2.12

// 主按钮 / 次按钮。primary=true 时高对比填充，否则低调描边。
Rectangle {
    id: root
    property var theme
    property string text: ""
    property bool primary: false
    property bool selected: false
    property string icon: ""
    signal clicked()

    implicitHeight: 30
    height: implicitHeight
    radius: 7
    opacity: (enabled || selected) ? 1.0 : 0.4

    color: {
        if (!theme) return primary ? "#78D6C6" : (selected ? "#163733" : "#1B2430");
        if (primary) return theme.accent;
        if (selected) return theme.accentSoft;
        return theme.surfaceRaised;
    }
    border.width: 1
    border.color: Qt.darker(color, 1.24)

    Behavior on color { ColorAnimation { duration: 180; easing.type: Easing.OutCubic } }
    Behavior on border.color { ColorAnimation { duration: 180; easing.type: Easing.OutCubic } }

    Row {
        anchors.centerIn: parent
        spacing: 6
        AppIcon {
            visible: root.icon !== ""
            anchors.verticalCenter: parent.verticalCenter
            kind: root.icon
            width: 18
            height: 18
            ink: label.color
        }
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.primary ? "#FFFFFF" : (root.selected ? theme.accentText : theme.textPrimary)
            font.family: theme ? theme.fontFamily : "sans-serif"
            font.pixelSize: 12
            font.bold: root.primary || root.selected
        }
    }

    scale: pressArea.pressed ? 0.96 : 1.0
    Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }

    MouseArea {
        id: pressArea
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        onClicked: root.clicked()
    }
}
