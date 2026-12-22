import QtQuick 2.12
import "components"

// Anki 翻卡学习页 + 自由练习（选择题）页
Item {
    id: root
    property var theme
    signal back()

    readonly property var q: wordController ? wordController.currentQuestion : ({})
    readonly property bool isAnki: Boolean(q && q.isAnki)
    readonly property bool isRecall: Boolean(q && q.isRecall)
    readonly property bool revealed: Boolean(q && q.answerRevealed)
    readonly property bool resolved: Boolean(q && q.resolved)
    readonly property bool askEnToCn: Boolean(q && q.askEnToCn)
    readonly property var previews: (q && q.intervalPreviews) ? q.intervalPreviews : ["1分", "6分", "10分", "4天"]

    readonly property string phaseLabel: {
        if (q.isConsolidate) return "巩固";
        if (!isAnki) return "自由练习";
        if (q.isNewCard) return "新词";
        if (q.cardPhase === 1) return "学习中";
        if (q.cardPhase === 3) return "重学中";
        return "复习";
    }

    TopBar {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        theme: root.theme
        title: root.phaseLabel
        rightText: root.isAnki
                   ? ("剩 " + (q.remaining || 0))
                   : ((q.index || 1) + "/" + (q.total || 1))
        actionIcon: "cut"
        actionText: "斩"
        onBackClicked: root.back()
        onActionClicked: if (wordController) wordController.cutCurrentWord()
    }

    Item {
        visible: root.isRecall
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 8
        anchors.topMargin: 6

        FlipCard {
            id: card
            anchors.fill: parent
            anchors.bottomMargin: 43
            theme: root.theme
            eventId: q.eventId || ""
            prompt: q.prompt || ""
            phonetic: q.promptPhonetic || ""
            answer: q.answer || ""
            answerPhonetic: q.answerPhonetic || ""
            example: q.example || []
            englishPrompt: root.askEnToCn
            revealed: root.revealed
        }

        Item {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 36
            enabled: !card.flipping

            PillButton {
                objectName: "revealAnswer"
                theme: root.theme
                visible: !card.showBack && !root.resolved
                anchors.fill: parent
                primary: true
                icon: "eye"
                text: "显示答案"
                onClicked: if (wordController && !root.revealed) wordController.revealRecall()
            }

            Row {
                visible: card.showBack && !root.resolved
                anchors.fill: parent
                spacing: 5

                Repeater {
                    model: root.isAnki ? [
                        { rating: 1, label: "重来", bg: theme.dangerSoft, ink: theme.danger },
                        { rating: 2, label: "困难", bg: theme.warningSoft, ink: theme.warning },
                        { rating: 3, label: "良好", bg: theme.successSoft, ink: theme.success },
                        { rating: 4, label: "简单", bg: theme.easySoft, ink: theme.easy }
                    ] : [
                        { rating: 1, label: "忘记了", bg: theme.dangerSoft, ink: theme.danger },
                        { rating: 0, label: "记得", bg: theme.successSoft, ink: theme.success }
                    ]
                    delegate: Rectangle {
                        objectName: root.isAnki ? "ankiRating" + modelData.rating
                                                 : (index === 0 ? "recallAgain" : "recallGood")
                        width: root.isAnki ? (parent.width - 15)/4 : (parent.width - 5)/2
                        height: parent.height
                        radius: 8
                        color: rateMa.pressed ? Qt.lighter(modelData.bg, 1.35) : modelData.bg
                        border.width: 1
                        border.color: Qt.darker(color, 1.25)
                        scale: rateMa.pressed ? 0.94 : 1.0
                        Behavior on scale { NumberAnimation { duration: 70 } }

                        Column {
                            anchors.centerIn: parent
                            spacing: 1
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.label
                                color: modelData.ink
                                font.pixelSize: 12
                                font.bold: true
                                font.family: theme.fontFamily
                            }
                            Text {
                                visible: root.isAnki
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: root.previews[index] || ""
                                color: theme.textSecondary
                                font.pixelSize: 9
                                font.family: theme.fontFamily
                            }
                        }
                        MouseArea {
                            id: rateMa
                            anchors.fill: parent
                            onClicked: {
                                if (!wordController) return;
                                if (root.isAnki) {
                                    wordController.rateAnki(modelData.rating);
                                } else {
                                    wordController.rateRecall(modelData.rating);
                                    if (wordController.currentQuestion.resolved) wordController.advanceReview();
                                }
                            }
                        }
                    }
                }
            }

            PillButton {
                visible: root.resolved
                theme: root.theme
                anchors.fill: parent
                primary: true
                text: "下一题"
                onClicked: if (wordController) wordController.advanceReview()
            }
        }
    }

    // 选择题。拖动长选项只滚动文字，轻触才提交。
    Item {
        id: practice
        objectName: "practiceCard"
        readonly property bool entering: practiceSlide.running
        readonly property string eventId: q.eventId || ""
        readonly property bool answered: root.resolved && !root.isRecall
        readonly property int promptHeight: 40
        property real expansion: 0
        property bool ready: false
        Component.onCompleted: { expansion = answered ? 1 : 0; ready = true; }
        onAnsweredChanged: {
            if (!ready) return;
            expand.stop();
            if (answered) expand.start();
            else expansion = 0;
        }
        NumberAnimation {
            id: expand
            target: practice
            property: "expansion"
            from: 0
            to: 1
            duration: 290
            easing.type: Easing.InOutCubic
        }
        transform: WordTransition { id: practiceSlide; eventId: practice.eventId }
        opacity: 0.35 + 0.65 * practiceSlide.progress
        visible: !root.isRecall
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 8
        anchors.topMargin: 5
        clip: true

        onEventIdChanged: {
            settle.stop();
            practicePrompt.x = 0;
            practicePrompt.resetPress();
            promptPane.reset();
            practiceBack.reset();
        }

        NumberAnimation {
            id: settle
            target: practicePrompt
            property: "x"
            duration: 160
            easing.type: Easing.OutCubic
            onFinished: {
                if (to < 0 && practice.answered && wordController)
                    wordController.advanceReview();
                // 保存失败时仍留在本题，允许再次滑动。
                practicePrompt.x = 0;
            }
        }

        PressureCard {
            id: practicePrompt
            objectName: "practicePrompt"
            theme: root.theme
            compactGlow: !practice.answered
            pressEnabled: !practice.answered
            scrolling: promptPane.dragging
            width: parent.width
            height: practice.promptHeight + (practice.height - practice.promptHeight) * practice.expansion
            radius: 9 + 2 * practice.expansion
            border.color: practice.answered ? theme.accentLine : theme.border
            opacity: width > 0 ? 1 + 0.55 * x / width : 1

            ScrollPane {
                id: promptPane
                x: 3
                y: 3
                width: parent.width - 6
                height: practice.promptHeight - 6
                opacity: Math.max(0, 1 - 2 * practice.expansion)
                visible: opacity > 0
                enabled: !practice.answered
                contentHeight: promptText.height
                Text {
                    id: promptText
                    y: Math.max(0, (promptPane.height-height)/2)
                    x: 5
                    width: promptPane.width - 10
                    horizontalAlignment: Text.AlignHCenter
                    text: (q.prompt || "") + (q.promptPhonetic ? "   /" + q.promptPhonetic + "/" : "")
                    textFormat: Text.PlainText
                    color: theme.textPrimary
                    font.pixelSize: root.askEnToCn ? 15 : 12
                    font.bold: true
                    font.family: theme.fontFamily
                    wrapMode: Text.Wrap
                }
            }

            CardFace {
                id: practiceBack
                anchors.fill: parent
                theme: root.theme
                roomy: true
                showBack: practice.answered
                opacity: Math.max(0, (practice.expansion - 0.35) / 0.65)
                visible: opacity > 0
                enabled: practice.expansion === 1 && !settle.running
                prompt: q.prompt || ""
                phonetic: q.promptPhonetic || ""
                answer: q.answer || ""
                answerPhonetic: q.answerPhonetic || ""
                example: q.example || []
                englishPrompt: root.askEnToCn
            }

            Row {
                id: hint
                objectName: "practiceNext"
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: 9
                spacing: -7
                opacity: practiceBack.opacity
                visible: practice.answered
                AppIcon { kind: "back"; width: 17; height: 17; ink: theme.accentText }
                AppIcon { kind: "back"; width: 17; height: 17; ink: theme.accentText; opacity: 0.55 }
            }

            // 在 Flickable 内观察拖动。先确定方向，再让横滑独占本次手势。
            MouseArea {
                parent: practiceBack.contentItem
                anchors.fill: parent
                property point start
                property bool ignoreSwipe
                onPressed: {
                    start = mapToItem(practice, mouse.x, mouse.y);
                    ignoreSwipe = false;
                }
                onPositionChanged: {
                    if (!pressed || ignoreSwipe) return;
                    var pos = mapToItem(practice, mouse.x, mouse.y);
                    var dx = pos.x - start.x;
                    var dy = pos.y - start.y;
                    if (!preventStealing) {
                        if (Math.max(Math.abs(dx), Math.abs(dy)) < 8) return;
                        if (-dx < 1.4 * Math.abs(dy)) { ignoreSwipe = true; return; }
                        preventStealing = true;
                    }
                    practicePrompt.x = Math.max(-practice.width, Math.min(0, dx));
                }
                onReleased: {
                    var tapHint = !ignoreSwipe && !preventStealing && start.x > practice.width - 38
                                  && Math.abs(start.y - practice.height / 2) < 23;
                    preventStealing = false;
                    var next = tapHint || practicePrompt.x <= -practice.width * 0.2;
                    if (next || practicePrompt.x !== 0) {
                        settle.to = next ? -practice.width : 0;
                        settle.start();
                    }
                }
                onCanceled: {
                    preventStealing = false;
                    practicePrompt.x = 0;
                }
            }
        }

        // 2×2 选项区
        Grid {
            id: optGrid
            objectName: "practiceOptions"
            visible: practice.expansion < 1
            enabled: !practice.answered
            anchors.top: practicePrompt.bottom
            anchors.topMargin: 6
            anchors.left: parent.left
            anchors.right: parent.right
            height: practice.height - practice.promptHeight - anchors.topMargin
            columns: 2
            columnSpacing: 6
            rowSpacing: 6

            Repeater {
                model: (q && q.options) ? q.options : []
                delegate: Rectangle {
                    objectName: "reviewOption" + index
                    readonly property bool isCorrectPick: q.correctPick === index
                    readonly property bool isWrongPick: (q.wrongPicks || []).indexOf(index) >= 0
                    width: (optGrid.width - 6) / 2
                    height: (optGrid.height - 6) / 2
                    radius: 9
                    color: isCorrectPick ? theme.successSoft
                         : isWrongPick ? theme.dangerSoft
                         : (optMa.pressed ? theme.surfaceRaised : theme.surface)
                    border.width: 1
                    border.color: Qt.darker(color, 1.22)
                    scale: optMa.pressed ? 0.96 : 1.0
                    Behavior on scale { NumberAnimation { duration: 70 } }

                    ScrollPane {
                        id: optionPane
                        anchors.fill: parent
                        anchors.margins: 3
                        contentHeight: Math.max(height, optionText.height)
                        Text {
                            id: optionText
                            y: (optionPane.contentHeight - height)/2
                            x: 3
                            width: optionPane.width - 6
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData
                            textFormat: Text.PlainText
                            color: isCorrectPick ? theme.success : isWrongPick ? theme.danger : theme.textSecondary
                            font.pixelSize: 11
                            font.family: theme.fontFamily
                            wrapMode: Text.Wrap
                        }
                        MouseArea {
                            id: optMa
                            anchors.fill: parent
                            enabled: !root.resolved
                            onClicked: if (wordController) wordController.answerReview(index)
                        }
                    }
                }
            }
        }

    }
}
