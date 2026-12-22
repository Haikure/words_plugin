import QtQuick 2.12
import "components"

// 兼容旧版保存的 ModeStudy 队列。
Item {
    id: root
    property var theme
    signal back()
    readonly property var card: wordController ? wordController.currentCard : ({})
    property bool revealed: false
    onCardChanged: revealed = false

    TopBar {
        id: topBar
        width: parent.width
        theme: root.theme
        title: root.card.needsReview ? "再看一眼" : "学习"
        rightText: (root.card.index || 0) + " / " + (root.card.total || 0)
        actionText: "斩"
        actionIcon: "cut"
        actionEnabled: !!root.card.id
        onActionClicked: if (wordController) wordController.cutCurrentWord()
        onBackClicked: root.back()
    }

    FlipCard {
        id: face
        theme: root.theme
        anchors.top: topBar.bottom
        anchors.bottom: actions.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 7
        prompt: root.card.word || ""
        phonetic: root.card.phonetic || ""
        answer: (root.card.translation || "") + (root.card.exchange ? "\n" + root.card.exchange : "")
        example: root.card.example || []
        eventId: root.card.eventId || ""
        revealed: root.revealed
    }

    Item {
        id: actions
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width - 16
        height: 36
        enabled: !face.flipping

        PillButton {
            objectName: "revealAnswer"
            visible: !face.showBack
            theme: root.theme
            anchors.fill: parent
            primary: true
            icon: "eye"
            text: "显示答案"
            onClicked: root.revealed = true
        }
        Row {
            anchors.fill: parent
            visible: face.showBack
            spacing: 6
            Repeater {
                model: ["不认识","认识"]
                delegate: PillButton {
                    theme: root.theme
                    width: (parent.width - 6) / 2
                    height: parent.height
                    primary: index === 1
                    text: modelData
                    onClicked: if (wordController) wordController.rateStudy(1 - index)
                }
            }
        }
    }
}
