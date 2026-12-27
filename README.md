# 单词记忆插件 words_plugin

适用于 PenMods 的单词记忆插件

---

## 功能

- **多词库**：一库一文件，启动自动扫描 `dicts/`，可随时切换；各词库进度互不干扰
- **学习** 优先复习全部到期词，再学新词。每日新词目标默认 20 个，各词库共享额度。完成目标后，主页和总结页提供「再学5个 / 再学10个」，可反复主动追加；追加额度仅当天有效，次日恢复设置的目标。已有词的补练时间保持不变。到期复习不限量，学习过程中可以随时退出，回来继续。
- **首页统计** 三个数字分别表示今天剩余可学的新词、已到期的学习或重学词、已到期的正式复习词。主页学习卡片按住后随手指位置倾斜，内部学习按钮仍可正常点击。
- **翻卡复习** 按住卡片时，整张卡片随按压位置变化轻微倾斜，边缘渐亮，松手后回弹。上下拖动可阅读长释义。只有点击「显示答案」才翻面，评分后下一个词从右侧滑入。
- **自由练习** 从已学词中出选择题，过滤同词和重叠释义。选对后题卡向下展开，显示单词、释义和词库提供的双语例句。上下滑动可阅读长释义，左滑卡片或轻点右侧双箭头进入下一题。答错后可重选，统计保留首次作答结果。合适选项不足时改用「忘记了 / 记得」回忆题。自由练习不改变长期调度。
- **易忘词**：展示最近 10 次独立正式复习中至少 2 次选择「重来」的已学词，并显示近期遗忘次数。初学、重学步骤、补练、看过答案的恢复作答和自由练习不计入。列表随复习历史更新，按遗忘次数、FSRS 难度和最近遗忘时间排序；复习统一由学习页按 FSRS 计划安排。
- **间隔调度**：使用 FSRS-6 的稳定性和难度模型，默认目标保持率 90%。新词首次选择「良好」后，10 分钟后再复习。
- **休息提醒** 默认关闭。开启后，按当天累计前台学习时长，每隔 5、10、15、20、30 或 60 分钟在顶栏提示一次，可以继续答题。旧版每日限时和每轮词数设置不再生效。
- **延迟补练**：每词每轮最多两次，至少隔三张卡和 60 秒，且不得早于学习步骤的到期时间。未到期的学习词留给后续轮次。
- **断点恢复**：学习、自由练习分别保存队列、首次结果、选项顺序和反馈状态，各入口只继续自己的会话。旧版单会话存档自动迁移。续学时未评分的回忆题从正面开始，已看过答案的成功作答不作为独立回忆证据。原错词专项复习的断点撤销，单词进度、复习时间和历史记录保留。
- **历史记录兼容**：新的 FSRS 作答保存评分和评分前阶段。旧日志缺少这些信息时保留原记录，不推测其是否属于正式复习，因此不用于易忘词筛选。原「三个日期连续成功」的错词移出规则停止使用。
- **偏好设置** 可调整每日新词目标、休息提醒、选词方式（全库随机或按词频）和出题方向（混合、中→英或英→中）。

---

## 目录结构

```
words_plugin/
├── xmake.lua              # 构建配置
├── metadata.json          # 插件元数据
├── README.md              # 本文件
├── docs/
│   └── dict_introduction.md  # 词库 DB 结构文档（供生成自定义词库）
├── tools/
│   ├── make_dict.py       # 示例ECDICT CSV → 词库 .db 转换脚本
│   └── check_dict.py      # 词库 DB 检查工具，检查是否符合要求
├── src/                   # C++ 源码
│   ├── plugin.cpp         # 插件入口（init/attach/destroy）
│   ├── Sqlite.*           # sqlite3 RAII 封装
│   ├── DictDatabase.*     # 词库（只读）访问
│   ├── UserDatabase.*     # 用户库（读写）：进度/复习/统计
│   ├── Fsrs.*             # FSRS-6 记忆模型
│   ├── StudySession.*     # 学习会话
│   ├── ReviewSession.*    # 复习会话
│   └── WordController.*   # QML 门面单例
├── qml/                   # UI界面
│   ├── main.qml           # 根页面 + 路由 + 续学弹窗
│   ├── Theme.qml          # 配色/字体
│   ├── HomePage.qml / SettingsPage.qml / DictSelectPage.qml / StudyPage.qml / ReviewPage.qml / SummaryPage.qml / ForgetfulWordsPage.qml
│   └── components/        # FlipCard / PressureCard / WordTransition / ScrollPane / AppIcon / Hatch.js / ProgressBar / TopBar / PillButton
├── tests/                 # 临时数据核心检查与真实 QML 交互检查
└── dicts/                 # 词库（内含预设词库）
    ├── gaokao.db          # 高考词汇 3677
    ├── cet4.db            # 四级词汇 3849
    └── ecdict_gk_cet4.db  # 高考+四级 5331
```

---

## 构建

依赖：[Qt 开发框架](https://github.com/Redbeanw44602/aarch64-linux-qt-5.15.2)、`libsqlite3`。

```bash
# 配置xmake
xmake f --qt="<your_qt_path>" --arch=arm64-v8a --toolchain=zigcc --cross=aarch64-linux-gnu.2.27 -m release -vD
# 构建并打包
./pack.sh
```

SQLite 由 xmake 包管理器按目标架构提供。产物为 `build/linux/arm64-v8a/release/libwords_plugin.so`。

打包脚本在项目根目录生成 `words_plugin.zip`，可从 [Releases](https://github.com/Haikure/words_plugin/releases) 下载发布包。GitHub Actions 支持手动构建并下载 artifact；推送 tag 后会自动发布，发布正文直接使用 [CHANGELOG.md](CHANGELOG.md)。

主机验证（使用临时词库和进度，不访问真实用户数据）：

```bash
python3 tests/run.py
xvfb-run -a python3 tests/run.py --ui --qt-headers <your_qt_path> --artifacts /tmp/words-ui-validation
```

核心检查需要原生 QtCore 开发包、sqlite3、g++ 和 Qt 工具。交互检查另外需要原生 QtGui/QtTest、QtQml/QtQuick 运行库、QtQuick/QtGraphicalEffects QML 模块和 Xvfb。缺少原生 QML/Quick 头文件时，可用 `--qt-headers` 指定 Qt 5.15 SDK；测试仍链接原生运行库。测试中的宿主弹窗为 stub，设备宿主集成需另行验证。

---

## 部署

部署后目录至少包含：

```
words_plugin/
├── libwords_plugin.so
├── metadata.json
├── icon.png
├── qml/
└── dicts/
```

`userdata/user.db`（学习进度、设置、统计）会在插件首次运行时自动创建，更新时默认保留。升级前请查看 [CHANGELOG.md](CHANGELOG.md) 中的词库和 FSRS 数据重置建议；删除 `userdata/` 会清空学习进度、复习历史、会话断点、设置和统计。

---

## 词库管理

本项目自带示例词库，来自 [ECDICT](https://github.com/skywind3000/ECDICT)

### 添加自有词库

任何符合 `docs/dict_introduction.md` 结构的 `.db` 放进 `dicts/` 即被识别。
词库的中文显示名写在库内 `dict_meta` 表的 `name` 键。

### 用脚本从 ECDICT CSV 生成

```bash
# 整表
python3 tools/make_dict.py input.csv dicts/mybook.db --name "我的词库"

# 仅指定考试标签（如六级）
python3 tools/make_dict.py ecdict.csv dicts/cet6.db --name "六级" --tag-filter cet6

# 四级及以上，排除同时带中考/高考等更低标签的词条
python3 tools/make_dict.py ecdict.csv dicts/cet4_plus.db --name "四级及以上" --tag-filter cet4 --strict-level-filter
```

ECDICT 常见标签：`zk` 中考 · `gk` 高考 · `cet4` 四级 · `cet6` 六级 · `ky` 考研 ·
`toefl` · `ielts` · `gre`。`--strict-level-filter` 仍要求命中 `--tag-filter`，并按这个顺序排除带有更低考试标签的词。

### 生成自定义转换脚本

把 `docs/dict_introduction.md` 连同你的词表样例交给 AI，让它生成
「你的词表 → 本插件词库」的转换脚本。

---

## 数据存储

| 数据 | 位置 | 读写 |
| ---- | ---- | ---- |
| 词库 | `dicts/*.db` | 只读 |
| 进度/复习/设置/统计 | `userdata/user.db` | 读写，运行时生成 |

学习状态按 `dict_id`（词库文件名）区分，切换词库不会丢失各自进度。

升级时自动以事务扩展旧用户库，保留原到期时间、累计统计和词库内容；旧词在下一次真实作答时才初始化新调度状态。`review_log` 保存作答记录，时间统计只累计前台学习或复习页面。90% 是模型的调度目标，不是对个人实际记忆效果的保证。

插件继续导出 `init_plugin`、`attach_engine`、`destroy_plugin`，根页面使用宿主的 `qrc:/qml/commons/YTwoButtonDialog.qml`。设备安装时替换插件代码和资源，保留 `userdata/`；共享库通过临时文件上传后重命名替换，再重启宿主。本地构建和主机测试不能替代设备验证。
