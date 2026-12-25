import QtQuick 2.12
import "qrc:/qml/commons"
import "components"

// 背单词插件根页面。固定 320×170，zhiri_plugin 深色中性灰 + 湖蓝主题。
Rectangle {
    id: root
    width: 320
    height: 170
    radius: 8
    clip: true
    color: appTheme.bg

    signal backButtonClicked()
    property string pluginName: ""

    Theme { id: appTheme }

    // 柔和顶部光晕，避免平面僵硬感
    Rectangle {
        width: parent.width
        height: 48
        anchors.top: parent.top
        gradient: Gradient {
            GradientStop { position: 0.0; color: appTheme.accentSoft }
            GradientStop { position: 1.0; color: "transparent" }
        }
        opacity: 0.45
    }

    // 空闲时在主页、词库、易忘词和设置之间切换。
    property string internalPage: "home"
    property string pendingAction: ""
    property var openedPages: ["home"]
    readonly property int sessionMode: wordController ? wordController.sessionMode : 0
    readonly property bool appActive: Qt.application.active
    onAppActiveChanged: if (wordController) wordController.setPageActive(root.visible && appActive)
    onVisibleChanged: if (wordController) wordController.setPageActive(root.visible && appActive)
    Component.onCompleted: if (wordController) wordController.setPageActive(root.visible && appActive)
    Component.onDestruction: if (wordController) {
        wordController.setPageActive(false);
        wordController.saveState();
    }

    function toast(msg) { toastText.text = msg; toastRect.opacity = 1; toastTimer.restart(); }
    function showPage(page) {
        if (openedPages.indexOf(page) < 0) openedPages = openedPages.concat([page]);
        internalPage = page;
    }
    function startSession(action) {
        if (!wordController) return;
        var started = action === "practice" ? wordController.startPractice()
                    : wordController.startStudy();
        if (started) root.internalPage = "home";
        if (!started && wordController.lastMessage) root.toast(wordController.lastMessage);
    }
    function requestSession(action) {
        if (!wordController) return;
        var pending = action === "practice" ? wordController.hasUnfinishedPractice
                    : wordController.hasUnfinishedStudy;
        if (pending) {
            root.pendingAction = action;
            resumeDialog.show();
        } else {
            root.startSession(action);
        }
    }
    function startExtraSession(count) {
        if (!wordController) return;
        if (wordController.startExtraStudy(count)) root.internalPage = "home";
        else if (wordController.lastMessage) root.toast(wordController.lastMessage);
    }

    Connections {
        target: wordController
        ignoreUnknownSignals: true
        function onUserMessage(message) { root.toast(message); }
    }

    function exitPlugin() {
        if (wordController) wordController.setPageActive(false);
        if (wordController) wordController.saveState();
        root.backButtonClicked();
    }

    // 空闲页首次打开后保留，切换时只改变可见性。
    Item {
        anchors.fill: parent
        z: 2
        visible: root.sessionMode === 0
        Loader {
            anchors.fill: parent
            visible: root.internalPage === "home"
            enabled: visible
            sourceComponent: homeComp
        }
        Loader {
            anchors.fill: parent
            visible: root.internalPage === "settings"
            enabled: visible
            active: root.openedPages.indexOf("settings") >= 0
            sourceComponent: settingsComp
        }
        Loader {
            anchors.fill: parent
            visible: root.internalPage === "dictSelect"
            enabled: visible
            active: root.openedPages.indexOf("dictSelect") >= 0
            sourceComponent: dictComp
        }
        Loader {
            anchors.fill: parent
            visible: root.internalPage === "forgetful"
            enabled: visible
            active: root.openedPages.indexOf("forgetful") >= 0
            sourceComponent: forgetfulComp
        }
        Loader {
            anchors.fill: parent
            visible: root.internalPage === "heatmap"
            enabled: visible
            active: root.openedPages.indexOf("heatmap") >= 0
            sourceComponent: heatmapComp
        }
    }
    Loader {
        id: pageLoader
        anchors.fill: parent
        z: 2
        visible: root.sessionMode !== 0
        enabled: visible
        active: root.sessionMode !== 0
        sourceComponent: {
            var m = root.sessionMode;
            if (m === 1) return studyComp;
            if (m === 2 || m === 3 || m === 5) return reviewComp;
            if (m === 4) return summaryComp;
            return null;
        }
    }

    Component {
        id: homeComp
        HomePage {
            theme: appTheme
            onRequestStudy: root.requestSession("study")
            onRequestExtraStudy: root.startExtraSession(count)
            onRequestPractice: root.requestSession("practice")
            onRequestForgetfulWords: root.showPage("forgetful")
            onRequestDictSelect: root.showPage("dictSelect")
            onRequestSettings: root.showPage("settings")
            onRequestHeatmap: root.showPage("heatmap")
            onRequestExit: root.exitPlugin()
        }
    }
    Component {
        id: forgetfulComp
        ForgetfulWordsPage {
            theme: appTheme
            onBack: root.internalPage = "home"
        }
    }
    Component {
        id: dictComp
        DictSelectPage {
            theme: appTheme
            onBack: root.internalPage = "home"
        }
    }
    Component {
        id: settingsComp
        SettingsPage {
            theme: appTheme
            onBack: root.internalPage = "home"
        }
    }
    Component {
        id: heatmapComp
        HeatmapPage {
            theme: appTheme
            onBack: root.internalPage = "home"
        }
    }
    Component {
        id: studyComp
        StudyPage {
            theme: appTheme
            onBack: if (wordController) wordController.goHome()
        }
    }
    Component {
        id: reviewComp
        ReviewPage {
            theme: appTheme
            onBack: if (wordController) wordController.goHome()
        }
    }
    Component {
        id: summaryComp
        SummaryPage {
            theme: appTheme
            onDone: if (wordController) wordController.goHome()
            onRequestExtraStudy: root.startExtraSession(count)
            onRequestPracticeAgain: root.startSession("practice")
        }
    }

    YTwoButtonDialog {
        id: resumeDialog
        anchors.fill: parent
        z: 10
        tipItem.text: root.pendingAction === "practice" ? "继续上次练习？"
                    : "继续上次学习？"
        Component.onCompleted: {
            // 320×170 宿主的左键发出 clickedCancel，右键发出 clickedConfirm，别名与信号相反。
            if (resumeDialog.buttonItemConfirm && resumeDialog.buttonItemCancel) {
                resumeDialog.buttonItemConfirm.text = "重新开始";
                resumeDialog.buttonItemCancel.text = "继续";
            }
        }
        onClickedCancel: {
            resumeDialog.close();
            // 新一轮创建成功后直接覆盖断点，启动失败时保留原队列。
            root.startSession(root.pendingAction);
        }
        onClickedConfirm: {
            resumeDialog.close();
            if (wordController) {
                wordController.resumeSession(root.pendingAction);
                if (wordController.sessionMode !== 0) root.internalPage = "home";
            }
        }
    }

    Rectangle {
        id: toastRect
        z: 20
        anchors.horizontalCenter: parent.horizontalCenter
        // 学习时在顶栏显示提示，留出底部的答案和评分按钮。
        readonly property bool studying: wordController && [1,2,3,5].indexOf(wordController.sessionMode) >= 0
        y: studying ? 3 : parent.height - height - 10
        height: 24
        width: Math.min(parent.width - 24, toastText.implicitWidth + 20)
        radius: 12
        color: appTheme.surfaceRaised
        border.width: 1
        border.color: appTheme.accentLine
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 160 } }

        Text {
            id: toastText
            objectName: "toastText"
            anchors.centerIn: parent
            color: appTheme.textPrimary
            font.pixelSize: 11
            font.family: appTheme.fontFamily
        }
        Timer {
            id: toastTimer
            interval: 1800
            onTriggered: toastRect.opacity = 0
        }
    }
}
