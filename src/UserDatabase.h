#pragma once

// ---------------------------------------------------------------------------
// UserDatabase —— 用户数据（读写）访问层
//
// 职责：
//   * 建表并维护 settings / word_state / session_state / daily_stat
//   * 学习进度与复习状态（按 dict_id 区分不同词库）
//   * 每日学习/复习统计与连续打卡天数
//   * 按学习、自由练习分别持久化会话断点
// 全局一个 user.db；切换词库不丢状态（word_state 以 dict_id 区分）。
// ---------------------------------------------------------------------------

#include "Sqlite.h"

#include <QString>
#include <QSet>
#include <QVector>

namespace word {

// 单词的学习/复习状态（word_state 表一行）
struct WordState {
    int     wordId = 0;
    int     status = 0;            // 0未学 / 1旧版学习中 / 2已学(进复习池)
    int     ebbinghausStage = 0;   // 0..5 → 1/2/4/7/15/30 天
    qint64  dueAt = 0;             // 下次复习到期(unix秒)
    int     streakCorrect = 0;     // 旧版错词连对记录，仅保留兼容
    int     errorFlag = 0;         // 旧版错词标记，仅保留兼容
    int     pendingRepeat = 0;     // 本会话待再现次数
    int     totalAttempts = 0;
    int     totalCorrect = 0;
    qint64  firstLearnedAt = 0;
    qint64  lastReviewAt = 0;
    double  stability = 0.0;
    double  difficulty = 0.0;
    int     schedulerVersion = 0;
    int     phase = 0;            // 0 legacy, 1 learning, 2 review, 3 relearning
    qint64  lastSeenAt = 0;
    qint64  lastEvidenceAt = 0;
    qint64  lastFailureAt = 0;
    qint64  cutAt = 0;
    int     enToCnReviews = 0;
    int     cnToEnReviews = 0;
};

struct ReviewRecord {
    QString id;
    QString kind;
    int direction = -1;
    bool correct = false;
    bool counted = false;
    bool assisted = false;
    QString selectedWord;
    qint64 durationMs = 0;
    qint64 reviewedAt = 0;
    int rating = 0;               // FSRS 四档评分；0 表示旧记录或非 FSRS 作答
    int phaseBefore = -1;         // 评分前阶段；-1 表示历史记录缺少此信息
};

struct ForgetfulWordStats {
    int wordId = 0;
    int reviewCount = 0;
    int lapseCount = 0;
    qint64 lastLapseAt = 0;
};

struct DailyActivity {
    QString day;
    int learned = 0;
    int reviewed = 0;
    double studySeconds = 0.0;
};

// 会话断点，slot 区分学习和自由练习；6 仅保留旧存档编号。
struct SessionSnapshot {
    int     mode = 0;          // 0无 / 1旧学习 / 2 FSRS / 3旧巩固 / 5自由练习
    QString dictId;
    QString queueJson;         // 队列与进度的 JSON
    int     cursor = 0;
    qint64  updatedAt = 0;
    int     slot = 0;

    bool hasUnfinished() const { return mode != 0; }
    static int slotForMode(int mode) { return mode == 0 ? 0 : (mode == 5 || mode == 6 ? mode : 1); }
};

class UserDatabase {
public:
    UserDatabase() = default;

    // 打开（不存在则创建）用户库并建表。
    bool open(const QString& path);
    bool isOpen() const { return m_db.isOpen(); }

    // ---- 设置（kv）----
    QString getSetting(const QString& key, const QString& defValue = QString());
    bool    setSetting(const QString& key, const QString& value);
    int     getSettingInt(const QString& key, int defValue);
    void    setSettingInt(const QString& key, int value);

    // ---- 单词状态 ----
    WordState wordState(const QString& dictId, int wordId);
    bool      saveWordState(const QString& dictId, const WordState& st);
    QVector<WordState> reviewCandidates(const QString& dictId, bool onlyDue, qint64 now);
    QSet<QString> excludedWords();
    bool syncExclusions(const QString& dictId, const QSet<int>& ids, qint64 now);
    bool saveProgress(const QString& dictId, const WordState& st, const ReviewRecord& record,
                      const SessionSnapshot& snap, bool learned, bool reviewed);
    bool excludeWord(const QString& key, const QString& dictId, const WordState& st,
                     const ReviewRecord& record, const SessionSnapshot& snap,
                     const QSet<int>& matchingIds);

    // 取指定词库中 status=0 的「未学」词 id（外部再按词频排序选取）。
    QVector<int> unlearnedIds(const QString& dictId);
    // 取已学（status>=1）的词 id，用于学习时随机插入。
    QVector<int> learnedIds(const QString& dictId);
    // 取复习池：status=2 的词 id；onlyDue=true 时仅取已到期(due_at<=now)。
    QVector<int> reviewPoolIds(const QString& dictId, bool onlyDue, qint64 now);
    // 取已学习但尚未完成首次复习的词（优先用于承接上次学习后的复习）。
    QVector<int> pendingFirstReviewIds(const QString& dictId);
    // 最近 10 次独立正式复习至少遗忘两次的已学词；列表不参与调度。
    QVector<ForgetfulWordStats> forgetfulWords(const QString& dictId);

    int learnedCount(const QString& dictId);    // status>=1 的数量
    int reviewPoolCount(const QString& dictId); // status=2 的数量
    int dueCount(const QString& dictId, qint64 now); // status=2 且到期的数量
    qint64 nextLearningAt(const QString& dictId, qint64 now);
    int forgetfulWordCount(const QString& dictId);

    // ---- 每日统计 / 打卡 ----
    bool addTodayLearned(const QString& day, int delta);
    // 记录某天复习过某词；按「天×词库×词」去重，重复复习同一词不重复计数。
    bool recordReviewedWord(const QString& day, const QString& dictId, int wordId);
    bool addStudySeconds(const QString& day, double seconds);
    double studySeconds(const QString& day);
    int  learnedBetween(qint64 startSecs, qint64 endSecs);
    int  todayLearned(const QString& day);
    int  todayReviewed(const QString& day);  // 当天复习过的不同单词数
    // 连续打卡天数：从 endDay 往前数连续有学习/复习记录的天数。
    int  streakDays(const QString& endDay);
    // 查询 [startDay, endDay] 闭区间内每日有效学习/复习活动（按日期升序）。
    QVector<DailyActivity> dailyActivities(const QString& startDay, const QString& endDay);

    // ---- 会话断点 ----
    SessionSnapshot loadSession(int slot = 0); // 0 读取最近保存的会话
    bool            saveSession(const SessionSnapshot& snap);
    bool            clearSession(int slot = 0); // 0 清除全部会话

private:
    bool ensureSchema();
    bool saveRecord(const QString& dictId, const WordState& st, const ReviewRecord& record);

    Sqlite m_db;
};

} // namespace word
