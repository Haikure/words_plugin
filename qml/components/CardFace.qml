import QtQuick 2.12

Item {
    id: card
    property var theme
    property bool showBack: false
    property bool roomy: false
    readonly property bool dragging: pane.dragging
    property alias contentItem: pane.contentItem
    property string prompt: ""
    property string phonetic: ""
    property string answer: ""
    property string answerPhonetic: ""
    property var example: []
    readonly property bool showExample: showBack && example.length === 2
    // 背面统一先显示英文，再显示对应的中文。
    readonly property bool answerFirst: showBack && !englishPrompt
    property bool englishPrompt: true

    function reset() { pane.reset(); }

    // 文字先在卡片内侧裁剪，再随卡片倾斜和翻转，避免滚动时越过边框。
    Item {
        id: viewport
        objectName: "cardViewport"
        anchors.fill: parent
        anchors.margins: pane.inset
        clip: true
        layer.enabled: body.height > height
        layer.smooth: true

        // 独立测量行数，避免答案的对齐方式反过来触发自身布局循环。
        Text {
            id: answerMeasure
            visible: false
            width: body.width
            text: answerLabel.text
            textFormat: Text.PlainText
            font: answerLabel.font
            wrapMode: Text.Wrap
        }

        Column {
            id: body
            width: viewport.width - (card.roomy ? 38 : 14)
            x: 7
            y: Math.max(0, (viewport.height - height)/2) - pane.offset
            spacing: card.showExample && !card.roomy ? 0 : 3

            Text {
                objectName: card.answerFirst ? "cardAnswer" : "cardPrompt"
                width: parent.width
                text: card.answerFirst ? card.answer : card.prompt
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                color: card.showExample || card.answerFirst ? theme.accentText : theme.textPrimary
                font.pixelSize: card.showBack ? (card.showExample && !card.roomy ? 15 : 17) : (card.englishPrompt ? 22 : 14)
                font.bold: true
                font.family: theme.fontFamily
                wrapMode: Text.Wrap
            }
            Text {
                visible: text !== ""
                width: parent.width
                text: card.answerFirst ? card.answerPhonetic : card.phonetic
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                color: theme.accentText
                font.pixelSize: 11
                font.family: theme.fontFamily
                wrapMode: Text.Wrap
            }
            Rectangle {
                visible: card.showBack && !card.showExample
                width: parent.width * 0.55
                height: 1
                anchors.horizontalCenter: parent.horizontalCenter
                color: theme.border
            }
            Text {
                id: answerLabel
                objectName: card.answerFirst ? "cardPrompt" : "cardAnswer"
                visible: card.showBack
                width: parent.width
                text: card.answerFirst ? card.prompt : card.showBack ? card.answer : ""
                textFormat: Text.PlainText
                horizontalAlignment: answerMeasure.lineCount > 2 ? Text.AlignLeft : Text.AlignHCenter
                color: card.showExample ? theme.textPrimary : theme.textSecondary
                font.pixelSize: card.showExample && !card.roomy ? 12 : 13
                font.family: theme.fontFamily
                wrapMode: Text.Wrap
            }
            Rectangle {
                visible: card.showExample
                width: parent.width * 0.55
                height: 1
                anchors.horizontalCenter: parent.horizontalCenter
                color: theme.border
            }
            Text {
                objectName: "exampleEnglish"
                visible: card.showExample
                width: parent.width
                text: card.showExample ? card.example[0] : ""
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                color: theme.textPrimary
                font.pixelSize: card.roomy ? 12 : 11
                font.family: theme.fontFamily
                wrapMode: Text.Wrap
            }
            Text {
                objectName: "exampleTranslation"
                visible: card.showExample
                width: parent.width
                text: card.showExample ? card.example[1] : ""
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                color: theme.textSecondary
                font.pixelSize: card.roomy ? 11 : 10
                font.family: theme.fontFamily
                wrapMode: Text.Wrap
            }
        }
    }

    // 整张卡片都能按压和拖动，手势范围与文字显示范围分开。
    ScrollPane {
        id: pane
        objectName: "cardScroll"
        anchors.fill: parent
        contentHeight: Math.max(height, body.height + 2 * inset)
        inset: card.showExample && !card.roomy ? 4 : 5
        indicator: theme.accentText
    }
}
