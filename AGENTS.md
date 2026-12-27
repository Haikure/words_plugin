# words_plugin 项目约定

## 项目结构与运行环境

- 本项目是 PenMods 的 Qt/QML 单词记忆插件，C++ 使用 C++17。目标构建使用 ARM64 Qt 5.15.2、Zig 交叉工具链和 `aarch64-linux-gnu.2.27`。
- `src/plugin.cpp` 负责插件入口与引擎接入；`WordController` 是 QML 门面，`StudySession`、`ReviewSession` 管理会话，`Fsrs` 实现 FSRS-6，`DictDatabase`、`UserDatabase` 与 `Sqlite` 管理词库和用户数据。
- 界面位于 `qml/`，配色、字体与公共样式由 `Theme.qml` 管理，通用控件位于 `qml/components/`。只读词库位于 `dicts/`，词库格式与内容说明位于 `docs/`，转换和检查工具位于 `tools/`。
- 保留 `init_plugin`、`attach_engine`、`destroy_plugin` 三个导出入口与 `wordController` 上下文属性；资源和用户数据路径以插件共享库所在目录为基准。

## 修改原则

- 以现有调用链、公开接口、目标机条件和用户需求确定改动范围。临时计划仅用于对应任务，不作为项目长期规范。
- 保留与任务无关的已跟踪和未跟踪更改；不顺带重构、重建词库或改变学习规则。
- 修改 C++/QML 接口时同时检查属性声明、调用者、信号接收者和会话恢复；保留已有翻卡、滑动阅读、评分、返回与续学行为。
- 文档使用项目相对路径或可移植占位符，不写个人机器的绝对路径。

## 更新日志与发布内容

- `CHANGELOG.md` 的正文会直接作为本次发布内容使用。更新时重写整个文件，概括上一个已发布 tag 到本次发布最新代码之间的实际变更，不追加开发流水账或保留多版本历史。
- 本次发布的新 tag 通常尚未创建；撰写时将最新代码视为已经打上该新 tag，按本次发布版本组织内容，不因 tag 尚未创建而写成“未发布”或等待打 tag 后再更新。
- 面向用户描述本次发布最终的功能、修复和必要的兼容变化，覆盖完整发布范围，不局限于最近一次修改，也不记录临时计划和开发过程。
- 发布版本与 `metadata.json` 保持一致，并提供上一个已发布 tag 到本次 tag 的 GitHub compare 链接；不能仅凭版本提交标题确定上一个已发布 tag。
- 升级注意写明必要的用户操作。词库名称以 `dict_meta.name` 为准；建议重置 `userdata/` 时说明需先退出并备份，以及会清空学习进度、复习历史、会话断点、设置和统计。

## 构建、打包与发布

- ARM64 发布配置使用 `xmake f -c -p linux -a arm64-v8a -m release --toolchain=zigcc --cross=aarch64-linux-gnu.2.27 --qt="<qt_sdk_path>" --ccache=n -y`；SQLite 由 xmake 包管理器按目标架构提供。
- `./pack.sh` 编译 `words_plugin` 并生成 `words_plugin.zip`。在临时目录组装新 ZIP，完成后替换旧包，避免重复打包残留旧文件。
- ZIP 只包含 `words_plugin/` 顶层目录，其中有 `libwords_plugin.so`、`metadata.json`、`icon.png`、`qml/` 与 `dicts/`；不打包 `userdata/`、本地测试或构建目录。
- `.github/workflows/build.yaml` 在推送 tag 和手动触发时构建 ARM64 包并上传 artifact；只有推送 tag 才发布 GitHub Release，使用 `softprops/action-gh-release` 与 `body_path: CHANGELOG.md`。
- 发布前确保 tag 对应的代码包含本次 `CHANGELOG.md` 和正确的 `metadata.json`，核对安装包结构、目标架构、插件入口与 Qt/C++ ABI。

## 学习调度与数据

- 区分初学、学习步骤、正式复习、重学、补练与自由练习；自由练习不修改长期 FSRS 调度，看过答案的恢复作答不作为独立回忆证据。
- 改动调度时同时检查到期时间、每日新词额度、补练限制、易忘词筛选与独立会话断点，不能只验证单个评分公式。
- 词库只读，学习状态按词库文件名对应的 `dict_id` 与 `word_id` 区分。更改词库文件名或词条 ID 前需处理进度对应关系。
- 用户数据位于 `userdata/user.db`。升级通过事务扩展旧库，保留已有进度、到期时间、统计和历史；数据重置建议不替代自动迁移，也不自动删除用户数据。

## 验证与清理

- 根据改动执行差异检查、脚本语法检查、工作流静态检查和相关回归；涉及学习逻辑或界面时验证实际答题、续学、切换词库和退出流程。
- 本地测试使用临时词库和用户数据，不访问真实 `userdata/`。已有 `tests/` 保持忽略，不提交或打包本地验证代码。
- 主机检查、ARM 构建、GitHub Actions、部署和目标机交互验证分别报告；静态检查通过不等于工作流已运行或实机已验收。
- 验证结束后清除新增临时测试、探针和编译产物，保留原有测试及与任务无关的文件。
