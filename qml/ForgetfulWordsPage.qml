import QtQuick 2.12
import "components"

Item {
    id: root
    objectName: "forgetfulWordsPage"
    property var theme
    signal back()

    property var words: []
    property bool ready: false
    readonly property int wordCount: words.length
    function refresh() {
        var next = wordController ? wordController.forgetfulWordList() : [];
        if (JSON.stringify(next) !== JSON.stringify(words)) words = next;
    }
    Component.onCompleted: { ready = true; refresh(); }
    onVisibleChanged: if (visible && ready) refresh()
    Connections {
        target: wordController
        function onDictChanged() { root.refresh(); }
        function onStatsChanged() {
            if (root.visible) root.refresh();
        }
    }

    TopBar {
        id: topBar
        theme: root.theme
        width: parent.width
        title: "易忘词"
        rightText: root.wordCount + " 个词"
        onBackClicked: root.back()
    }

    Text {
        anchors.centerIn: parent
        visible: !root.wordCount
        text: "暂无易忘词\n反复没想起来的已学词会显示在这里"
        color: theme.textSecondary
        horizontalAlignment: Text.AlignHCenter
        font.family: theme.fontFamily
        font.pixelSize: 12
        lineHeight: 1.4
    }

    ListView {
        id: list
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 6
        model: root.words
        spacing: 5
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        delegate: Rectangle {
            id: card
            property bool expanded: false
            width: list.width
            height: contentCol.height + 16
            radius: 7
            color: theme ? theme.surface : "#141A22"
            border.width: 1
            border.color: theme ? theme.border : "#2B3646"
            clip: true

            Column {
                id: contentCol
                z: 1
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.top: parent.top
                anchors.topMargin: 8
                spacing: 3

                Row {
                    width: parent.width
                    spacing: 8

                    Text {
                        width: parent.width - statText.width - cutButton.width - parent.spacing * 2
                        text: modelData.word
                        color: theme ? theme.textPrimary : "#F4F7F8"
                        font.family: theme ? theme.fontFamily : "sans-serif"
                        font.pixelSize: 14
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    Text {
                        id: statText
                        objectName: "forgetfulWordStats" + modelData.id
                        anchors.verticalCenter: parent.verticalCenter
                        text: "忘 " + modelData.lapseCount + " / " + modelData.reviewCount
                        color: theme ? theme.danger : "#FF7A7A"
                        font.family: theme ? theme.fontFamily : "sans-serif"
                        font.pixelSize: 9
                    }
                    PillButton {
                        id: cutButton
                        objectName: "forgetfulWordCut" + modelData.id
                        theme: root.theme
                        width: 30
                        height: 22
                        text: "斩"
                        onClicked: if (wordController) wordController.cutWord(modelData.id)
                    }
                }

                Text {
                    visible: !!modelData.phonetic
                    text: modelData.phonetic ? "[" + modelData.phonetic + "]" : ""
                    color: theme ? theme.accentAlt : "#F0B45A"
                    font.family: theme ? theme.fontFamily : "sans-serif"
                    font.pixelSize: 10
                }

                Text {
                    width: parent.width
                    text: modelData.translation
                    color: theme ? theme.textSecondary : "#A9B7C3"
                    font.family: theme ? theme.fontFamily : "sans-serif"
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                    maximumLineCount: card.expanded ? 2147483647 : 2
                    elide: Text.ElideRight
                    lineHeight: 1.15
                }

                Text {
                    visible: card.expanded
                    width: parent.width
                    text: "点一下收起"
                    color: theme ? theme.textFaint : "#647482"
                    font.family: theme ? theme.fontFamily : "sans-serif"
                    font.pixelSize: 8
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: card.expanded = !card.expanded
            }
        }
        footer: Text {
            visible: root.wordCount > 0
            width: list.width
            text: "按原计划在学习页复习"
            color: theme.textFaint
            font.family: theme.fontFamily
            font.pixelSize: 10
            horizontalAlignment: Text.AlignHCenter
        }
    }

}
