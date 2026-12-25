import QtQuick 2.12

// zhiri_plugin 深色中性灰 + 湖蓝主题，保留本插件字体。
Item {
    id: root
    visible: false

    // 背景与表面层次（来自 zhiri_plugin）
    readonly property color bg:            "#0D0E14"
    readonly property color bgAlt:         "#12141D"
    readonly property color surface:       "#1A1B21"
    readonly property color surfaceRaised: "#22242D"
    readonly property color surfaceGlass:  "#25303C"
    readonly property color border:        "#2C2D34"

    // 文字层次
    readonly property color textPrimary:   "#EBECF2"
    readonly property color textSecondary: "#D2D4DC"
    readonly property color textFaint:     "#90929A"

    // 湖蓝主强调色
    readonly property color accent:        "#3676B3"
    readonly property color accentDeep:    "#2A5E91"
    readonly property color accentText:    "#8BB0D6"
    readonly property color accentSoft:    "#25303C"
    readonly property color accentLine:    "#335C84"
    readonly property color accentAlt:     "#D9A45B"
    readonly property color accentAltSoft: "#33291A"

    // 语义色（适配 Anki 4 级评分与反馈）
    readonly property color success:       "#6CC484"
    readonly property color successSoft:   "#1D3124"
    readonly property color danger:        "#E06C75"
    readonly property color dangerSoft:    "#351F23"
    readonly property color warning:       "#D9A45B"
    readonly property color warningSoft:   "#33291A"
    readonly property color easy:          "#68B5E8"
    readonly property color easySoft:      "#1D2E3B"

    // 打卡热力图五级色阶（与深色表面及 theme.success 衔接）
    readonly property color heat0:         "#23252E"
    readonly property color heat1:         "#1E3F2C"
    readonly property color heat2:         "#2F6848"
    readonly property color heat3:         "#4B9769"
    readonly property color heat4:         "#6CC484"

    // 保留本插件字体：加载 qml/ 下的 LXGWWenKai-Regular.ttf，失败时回退微软雅黑
    readonly property string fontFileName: "LXGWWenKai-Regular.ttf"
    readonly property string fallbackFontFamily: "Microsoft YaHei"
    readonly property string fontFamily: fontLoader.name !== "" ? fontLoader.name : fallbackFontFamily

    FontLoader {
        id: fontLoader
        source: root.fontFileName !== "" ? Qt.resolvedUrl(root.fontFileName) : ""
    }
}
