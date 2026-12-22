#pragma once

// ---------------------------------------------------------------------------
// ReviewSession —— 回忆与选项练习队列，支持轮次巩固、独立复习与自由练习
//
// 行为：
//   * 计数项 = 本次要复习的词；题目方向由偏好设置决定，可随机混合
//   * 答错 → 在当前会话内做延迟随机纠错重现（不计数）
//   * 首次作答与反馈结束分别保存，恢复时不跳过尚未纠正的题
//   * 补考最多两次；间隔不足时留作后续重学，跨日回忆成功才累计连对
//
// 选项内容由上层（WordController + DictDatabase）生成，本类只管队列与方向。
// 可序列化为 JSON 以支持中断恢复。
// ---------------------------------------------------------------------------

#include "UserDatabase.h"
#include "Fsrs.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QSet>
#include <QVariantList>
#include <QVector>

namespace word {

enum class ReviewDirectionMode {
    Mixed = 0,
    CnToEn = 1,
    EnToCn = 2,
};

class ReviewSession {
public:
    ReviewSession() = default;

    // 开始复习：words 为参与复习的词（计数项），按给定顺序。
    void start(const QVector<int>& words,
               ReviewDirectionMode mode = ReviewDirectionMode::Mixed);

    QString toJson() const;
    QJsonObject toObject() const;
    bool    fromJson(const QString& json);

    bool isFinished() const { return m_cursor >= m_queue.size() && m_upcoming.isEmpty(); }

    int  currentWordId() const;     // 当前题目的词 id，-1 表示无
    bool currentIsCounted() const;  // 当前项是否计数（false=纠错重现）
    bool askEnToCn() const;         // 当前题目方向：true=看英文选中文
    bool mixedDirection() const { return m_directionMode == ReviewDirectionMode::Mixed; }

    // 首次作答结算；反馈结束后才推进队列。
    void submitAnswer(bool correct);
    void advance(qint64 now);
    void advanceAnki(bool requeue, qint64 notBefore);
    bool prepareCurrent(qint64 now);
    qint64 nextReadyAt() const;
    void removeWord(int wordId) { prune({wordId}); }
    void prune(const QSet<int>& excluded, const QSet<int>& learned = {}, int newQuota = -1);
    void setDirection(int wordId, bool enToCn) { m_dir[wordId] = enToCn; }
    bool answerSubmitted() const { return m_answerPending; }
    bool firstAnswerCorrect() const { return m_pendingCorrect; }
    const QVector<int>& deferredWordIds() const { return m_deferred; }

    int answeredCount() const;      // 已完成的计数项数
    int totalCount() const { return m_totalCount; }
    int correctCount() const { return m_correctCount; }
    int wrongCount() const { return m_answeredCount - m_correctCount; }
    int remainingCount() const { return qMax(0, m_queue.size() - m_cursor) + m_upcoming.size(); }
    int displayIndex() const;

    // 根据计数题的对错更新单词的长期复习状态（跨会话调度）。
    static void applyResult(WordState& st, bool correct, qint64 now,
                            bool independent = true, bool counted = true);
    // Anki 4 级评分（Again/Hard/Good/Easy）+ 学习步（1m / 10m）+ FSRS-6 调度。
    static void applyAnkiRating(WordState& st, MemoryRating rating, qint64 now,
                                bool assisted = false, bool counted = true);
    static QString formatInterval(qint64 seconds);
    static QVariantList previewAnkiIntervals(const WordState& st, qint64 now, bool assisted = false);
    static MemoryState memoryState(const WordState& st);

private:
    struct Item { int wordId; bool counted; qint64 notBefore = 0; };

    void refill();
    void scheduleRetry(int wordId, qint64 notBefore);
    void insertDelayedRetry(int wordId, int minGap, int maxGap, int minSameWordGap, qint64 notBefore);
    bool hasPendingRetryForWord(int wordId) const;
    bool canInsertRetryAt(int wordId, int pos, int minSameWordGap, bool avoidRetryNeighbor) const;

    QVector<Item>      m_queue;
    QJsonArray         m_upcoming;  // 未进入出题窗口的词只保留 ID，断点沿用原顺序
    ReviewDirectionMode m_directionMode = ReviewDirectionMode::Mixed;
    int                m_cursor = 0;
    int                m_totalCount = 0;
    int                m_answeredCount = 0;
    int                m_correctCount = 0;
    QHash<int, int>    m_sessionError;  // 会话内每词错误次数
    QHash<int, bool>   m_dir;           // 每词题目方向（true=看英文选中文）
    QVector<int>      m_deferred;
    bool             m_answerPending = false;
    bool             m_pendingCorrect = false;
};

} // namespace word
