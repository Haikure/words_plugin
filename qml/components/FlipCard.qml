import QtQuick 2.12

PressureCard {
    id: card
    objectName: "recallCard"
    property string eventId: ""
    property alias prompt: face.prompt
    property alias phonetic: face.phonetic
    property alias answer: face.answer
    property alias answerPhonetic: face.answerPhonetic
    property alias example: face.example
    property alias englishPrompt: face.englishPrompt
    property alias showBack: face.showBack
    property alias showExample: face.showExample
    property bool revealed: false
    readonly property bool flipping: turn.running
    readonly property bool entering: slide.running
    pressEnabled: !flipping
    scrolling: face.dragging
    opacity: 0.35 + 0.65 * slide.progress
    radius: 11
    border.color: showBack ? theme.accentLine : theme.border

    onEventIdChanged: {
        resetPress();
        turn.stop();
        pivot.angle = 0;
        showBack = revealed;
        face.reset();
    }
    onRevealedChanged: {
        if (revealed && !showBack) {
            resetPress();
            turn.restart();
        } else if (!revealed) {
            turn.stop();
            pivot.angle = 0;
            showBack = false;
            face.reset();
        }
    }
    transform: [
        WordTransition { id: slide; eventId: card.eventId },
        Rotation {
            id: pivot
            origin.x: card.width / 2
            origin.y: card.height / 2
            axis { x: 0; y: 1; z: 0 }
        }
    ]
    SequentialAnimation {
        id: turn
        NumberAnimation { target: pivot; property: "angle"; from: 0; to: -90; duration: 135; easing.type: Easing.InQuad }
        ScriptAction { script: { card.showBack = true; face.reset(); } }
        NumberAnimation { target: pivot; property: "angle"; from: 90; to: 0; duration: 175; easing.type: Easing.OutCubic }
    }

    CardFace {
        id: face
        anchors.fill: parent
        theme: card.theme
    }
}
