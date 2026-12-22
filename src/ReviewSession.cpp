#include "ReviewSession.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QDateTime>
#include <algorithm>
#include <cmath>
#include <limits>

namespace word {

static constexpr int kWindowSize = 64;
static constexpr int kRetryLookahead = 12;

static bool pickDirection(ReviewDirectionMode mode) {
    if (mode == ReviewDirectionMode::EnToCn) return true;
    if (mode == ReviewDirectionMode::CnToEn) return false;
    return QRandomGenerator::global()->bounded(2) == 0;
}

void ReviewSession::start(const QVector<int>& words, ReviewDirectionMode mode) {
    m_queue.clear();
    m_upcoming = {};
    m_directionMode = mode;
    m_sessionError.clear();
    m_dir.clear();
    m_cursor = 0;
    m_answeredCount = 0;
    m_correctCount = 0;
    m_deferred.clear();
    m_answerPending = false;
    m_pendingCorrect = false;

    QSet<int> seen;
    for (int id : words) {
        if (id <= 0 || seen.contains(id)) continue;
        seen.insert(id);
        m_upcoming.append(id);
    }
    m_totalCount = m_upcoming.size();
    refill();
}

void ReviewSession::refill() {
    // 只保留核对实际补练间隔需要的最近三题。统计跨窗口累计。
    if (m_cursor >= kWindowSize) {
        m_queue.remove(0, m_cursor - 3);
        m_cursor = 3;
        QSet<int> active;
        for (const Item& item : m_queue) active.insert(item.wordId);
        for (int id : m_dir.keys()) {
            if (active.contains(id)) continue;
            m_dir.remove(id);
            m_sessionError.remove(id);
        }
    }
    const int count = qMin(kWindowSize, m_upcoming.size());
    for (int i = 0; i < count; ++i) {
        const int id = m_upcoming.first().toInt();
        m_upcoming.removeFirst();
        m_queue.append({id, true});
        m_dir[id] = pickDirection(m_directionMode);
    }
}

QString ReviewSession::toJson() const {
    return QString::fromUtf8(QJsonDocument(toObject()).toJson(QJsonDocument::Compact));
}

QJsonObject ReviewSession::toObject() const {
    QJsonArray queue;
    for (const Item& it : m_queue) {
        QJsonObject o;
        o[QStringLiteral("w")] = it.wordId;
        o[QStringLiteral("c")] = it.counted;
        o[QStringLiteral("n")] = double(it.notBefore);
        queue.append(o);
    }
    QJsonObject errs;
    for (auto it = m_sessionError.constBegin(); it != m_sessionError.constEnd(); ++it)
        errs[QString::number(it.key())] = it.value();
    QJsonObject dirs;
    for (auto it = m_dir.constBegin(); it != m_dir.constEnd(); ++it)
        dirs[QString::number(it.key())] = it.value();

    QJsonObject root;
    root[QStringLiteral("queue")]  = queue;
    root[QStringLiteral("cursor")] = m_cursor;
    root[QStringLiteral("total")]  = m_totalCount;
    root[QStringLiteral("answered")] = m_answeredCount;
    root[QStringLiteral("correct")] = m_correctCount;
    root[QStringLiteral("errs")]   = errs;
    root[QStringLiteral("dirs")]   = dirs;
    root[QStringLiteral("version")] = 3;
    root[QStringLiteral("upcoming")] = m_upcoming;
    root[QStringLiteral("directionMode")] = int(m_directionMode);
    root[QStringLiteral("submitted")] = m_answerPending;
    root[QStringLiteral("firstCorrect")] = m_pendingCorrect;
    QJsonArray deferred;
    for (int id : m_deferred) deferred.append(id);
    root[QStringLiteral("deferred")] = deferred;
    return root;
}

bool ReviewSession::fromJson(const QString& json) {
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) return false;
    const QJsonObject root = doc.object();
    if (!root[QStringLiteral("queue")].isArray() || root[QStringLiteral("version")].toInt() > 3)
        return false;
    for (const QString& field : {QStringLiteral("cursor"), QStringLiteral("total"), QStringLiteral("correct")})
        if (!root[field].isDouble() || root[field].toDouble() != root[field].toInt(-1)) return false;

    m_queue.clear();
    const QJsonArray queue = root[QStringLiteral("queue")].toArray();
    m_upcoming = root[QStringLiteral("upcoming")].toArray();
    for (const QJsonValue& id : qAsConst(m_upcoming))
        if (id.toInt() <= 0) return false;
    const int mode = root[QStringLiteral("directionMode")].toInt();
    if (mode < 0 || mode > 2) return false;
    m_directionMode = ReviewDirectionMode(mode);
    for (const QJsonValue& v : queue) {
        const QJsonObject o = v.toObject();
        const int id = o[QStringLiteral("w")].toInt();
        if (id <= 0 || !o[QStringLiteral("c")].isBool()) return false;
        if (o.contains(QStringLiteral("n")) && (!o[QStringLiteral("n")].isDouble() ||
            o[QStringLiteral("n")].toDouble() < 0 || o[QStringLiteral("n")].toDouble() > 1e12)) return false;
        m_queue.append({id, o[QStringLiteral("c")].toBool(),
            qint64(o[QStringLiteral("n")].toDouble())});
    }
    m_cursor     = root[QStringLiteral("cursor")].toInt();
    m_totalCount = root[QStringLiteral("total")].toInt();
    int completed = 0;
    for (int i = 0; i < m_cursor && i < m_queue.size(); ++i)
        if (m_queue[i].counted) ++completed;
    m_answeredCount = root.contains(QStringLiteral("answered"))
        ? root[QStringLiteral("answered")].toInt() : completed;
    m_correctCount = root[QStringLiteral("correct")].toInt();

    m_sessionError.clear();
    const QJsonObject errs = root[QStringLiteral("errs")].toObject();
    for (auto it = errs.constBegin(); it != errs.constEnd(); ++it)
        m_sessionError[it.key().toInt()] = it.value().toInt();

    m_dir.clear();
    const QJsonObject dirs = root[QStringLiteral("dirs")].toObject();
    for (auto it = dirs.constBegin(); it != dirs.constEnd(); ++it)
        m_dir[it.key().toInt()] = it.value().toBool();
    for (const Item& it : m_queue) {
        if (it.wordId > 0 && !m_dir.contains(it.wordId))
            m_dir[it.wordId] = pickDirection(ReviewDirectionMode::Mixed);
    }

    m_answerPending = root[QStringLiteral("submitted")].toBool();
    m_pendingCorrect = root[QStringLiteral("firstCorrect")].toBool();
    m_deferred.clear();
    for (const QJsonValue& v : root[QStringLiteral("deferred")].toArray())
        if (v.toInt() > 0 && !m_deferred.contains(v.toInt())) m_deferred.append(v.toInt());
    if (m_cursor < 0 || m_cursor > m_queue.size()) return false;
    if (m_totalCount < 0) return false;
    if (m_answerPending && m_cursor >= m_queue.size()) return false;
    if (m_answeredCount < 0 || m_answeredCount > m_totalCount ||
        m_correctCount < 0 || m_correctCount > m_answeredCount) return false;
    int pending = m_upcoming.size();
    for (int i = m_cursor; i < m_queue.size(); ++i)
        if (m_queue[i].counted && !(i == m_cursor && m_answerPending)) ++pending;
    if (pending != m_totalCount - m_answeredCount) return false;
    if (m_cursor == m_queue.size() && !m_upcoming.isEmpty()) refill();
    return true;
}

int ReviewSession::currentWordId() const {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return -1;
    return m_queue[m_cursor].wordId;
}

bool ReviewSession::currentIsCounted() const {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return false;
    return m_queue[m_cursor].counted;
}

bool ReviewSession::askEnToCn() const {
    const int id = currentWordId();
    return id > 0 ? m_dir.value(id, true) : true;
}

void ReviewSession::submitAnswer(bool correct) {
    const int id = currentWordId();
    if (id <= 0 || m_answerPending) return;
    m_answerPending = true;
    m_pendingCorrect = correct;

    if (currentIsCounted()) {
        ++m_answeredCount;
        if (correct) ++m_correctCount;
    }
}

void ReviewSession::advance(qint64 now) {
    if (!m_answerPending || isFinished()) return;
    advanceAnki(!m_pendingCorrect, now + 60);
}

void ReviewSession::advanceAnki(bool requeue, qint64 notBefore) {
    if (!m_answerPending || isFinished()) return;
    if (requeue) scheduleRetry(currentWordId(), notBefore);
    ++m_cursor;
    m_answerPending = false;
    m_pendingCorrect = false;
    if (m_queue.size() - m_cursor <= kRetryLookahead && !m_upcoming.isEmpty()) refill();
}

void ReviewSession::scheduleRetry(int wordId, qint64 notBefore) {
    if (hasPendingRetryForWord(wordId)) return;
    const int count = ++m_sessionError[wordId];
    if (count > 2) {
        if (!m_deferred.contains(wordId)) m_deferred.append(wordId);
        return;
    }
    insertDelayedRetry(wordId, count == 1 ? 3 : 5, count == 1 ? 8 : kRetryLookahead, 3, notBefore);
}

void ReviewSession::insertDelayedRetry(int wordId, int minGap, int maxGap,
                                       int minSameWordGap, qint64 notBefore) {
    const auto defer = [&] {
        if (!m_deferred.contains(wordId)) m_deferred.append(wordId);
    };

    const int afterCurrent = m_cursor + 1;
    if (m_queue.size() - afterCurrent < minGap) { defer(); return; }

    if (maxGap < minGap) maxGap = minGap;
    const int lower = qMin(afterCurrent + minGap, m_queue.size());
    const int upper = qMin(afterCurrent + maxGap, m_queue.size());

    QVector<int> positions;
    for (int pos = lower; pos <= upper; ++pos) {
        if (canInsertRetryAt(wordId, pos, minSameWordGap, true))
            positions.append(pos);
    }

    if (positions.isEmpty()) {
        for (int pos = lower; pos <= upper; ++pos) {
            if (canInsertRetryAt(wordId, pos, minSameWordGap, false))
                positions.append(pos);
        }
    }

    int pos = -1;
    if (!positions.isEmpty()) {
        pos = positions[QRandomGenerator::global()->bounded(positions.size())];
    } else if (m_queue.size() > afterCurrent &&
               canInsertRetryAt(wordId, m_queue.size(), minSameWordGap, false)) {
        pos = m_queue.size();
    }

    if (pos >= 0)
        m_queue.insert(pos, {wordId, false, notBefore});
    else
        defer();
}

qint64 ReviewSession::nextReadyAt() const {
    if (isFinished() || m_answerPending || !m_upcoming.isEmpty()) return 0;
    qint64 earliest = m_queue[m_cursor].notBefore;
    for (int i = m_cursor + 1; i < m_queue.size(); ++i)
        earliest = qMin(earliest, m_queue[i].notBefore);
    return earliest;
}

bool ReviewSession::prepareCurrent(qint64 now) {
    if (isFinished()) return false;
    if (m_answerPending) return true;
    for (int i = m_cursor; i < m_queue.size(); ++i) {
        if (m_queue[i].notBefore <= now) {
            // 排队后可能跳过未到期卡或移除已斩词，出题时再核对实际间隔。
            if (!m_queue[i].counted) {
                bool recent = false;
                for (int j = qMax(0, m_cursor - 3); j < m_cursor; ++j)
                    if (m_queue[j].wordId == m_queue[i].wordId) recent = true;
                if (recent) continue;
            }
            if (i == m_cursor) return true;
            const Item eligible = m_queue.takeAt(i);
            m_queue.insert(m_cursor, eligible);
            return true;
        }
    }
    // 当前窗口只剩尚未到期的补练时，优先取下一批可以立即出示的词。
    if (!m_upcoming.isEmpty()) {
        refill();
        return prepareCurrent(now);
    }
    for (int i = m_cursor; i < m_queue.size(); ++i) {
        const int id = m_queue[i].wordId;
        if (!m_deferred.contains(id)) m_deferred.append(id);
    }
    m_queue.resize(m_cursor);
    return false;
}

void ReviewSession::prune(const QSet<int>& excluded, const QSet<int>& learned, int newQuota) {
    // 恢复断点时可能已调低每日新词上限。只调整还没答的新词，保留到期词及补练。
    const auto keep = [&](int id, bool unanswered) {
        if (excluded.contains(id)) return false;
        if (!unanswered || newQuota < 0 || learned.contains(id)) return true;
        if (!newQuota) return false;
        --newQuota;
        return true;
    };
    int write = m_cursor;
    for (int i = m_cursor; i < m_queue.size(); ++i) {
        const Item item = m_queue[i];
        const bool unanswered = item.counted && !(i == m_cursor && m_answerPending);
        if (keep(item.wordId, unanswered)) {
            if (write != i) m_queue[write] = item;
            ++write;
            continue;
        }
        if (unanswered) --m_totalCount;
        if (i == m_cursor) {
            m_answerPending = false;
            m_pendingCorrect = false;
        }
        m_dir.remove(item.wordId);
        m_sessionError.remove(item.wordId);
    }
    m_queue.resize(write);
    QJsonArray upcoming;
    for (const QJsonValue& id : qAsConst(m_upcoming)) {
        if (keep(id.toInt(), true)) upcoming.append(id);
        else --m_totalCount;
    }
    m_upcoming = upcoming;
    for (int id : excluded) m_deferred.removeAll(id);
    if (m_queue.size() - m_cursor <= kRetryLookahead && !m_upcoming.isEmpty()) refill();
}

bool ReviewSession::hasPendingRetryForWord(int wordId) const {
    for (int i = m_cursor + 1; i < m_queue.size(); ++i) {
        if (m_queue[i].wordId == wordId && !m_queue[i].counted)
            return true;
    }
    return false;
}

bool ReviewSession::canInsertRetryAt(int wordId, int pos, int minSameWordGap, bool avoidRetryNeighbor) const {
    if (pos <= m_cursor || pos > m_queue.size()) return false;

    for (int i = m_cursor; i < m_queue.size(); ++i) {
        if (m_queue[i].wordId != wordId) continue;
        const int distance = (i < pos) ? (pos - i) : (i + 1 - pos);
        if (distance <= minSameWordGap) return false;
    }

    if (avoidRetryNeighbor) {
        if (pos > m_cursor + 1 && !m_queue[pos - 1].counted) return false;
        if (pos < m_queue.size() && !m_queue[pos].counted) return false;
    }

    return true;
}

int ReviewSession::answeredCount() const {
    return m_answeredCount;
}

int ReviewSession::displayIndex() const {
    const int countedDone = answeredCount();
    if (currentIsCounted() && !m_answerPending) return countedDone + 1;
    return countedDone > 0 ? countedDone : 1;
}

MemoryState ReviewSession::memoryState(const WordState& st) {
    if (st.schedulerVersion == Fsrs::Version && std::isfinite(st.stability) &&
        std::isfinite(st.difficulty) && st.stability > 0.0 &&
        st.difficulty >= 1.0 && st.difficulty <= 10.0)
        return {st.stability, st.difficulty};
    if (st.lastReviewAt > 0) {
        // Legacy records have no event history. Seed from the last scheduled interval,
        // without changing their due date until an actual answer is submitted.
        static const int days[] = {1, 2, 4, 7, 15, 30};
        const double previous = double(st.dueAt - st.lastReviewAt) / 86400.0;
        const double fallback = days[qBound(0, st.ebbinghausStage - 1, 5)];
        return {qBound(1.0, previous > 0.0 ? previous : fallback, 36500.0),
            Fsrs::initialDifficulty(MemoryRating::Good)};
    }
    return {};
}

static void recordEvidence(WordState& st, bool correct, qint64 now, bool independent) {
    if (!independent) return;
    ++st.totalAttempts;
    if (correct) ++st.totalCorrect;
    st.lastReviewAt = now;
    if (!correct) st.lastFailureAt = now;
}

void ReviewSession::applyResult(WordState& st, bool correct, qint64 now,
                                bool independent, bool counted) {
    if (st.cutAt > 0) return;
    const qint64 previousSeen = st.lastSeenAt > 0 ? st.lastSeenAt : st.lastReviewAt;
    const qint64 elapsed = previousSeen > 0 ? qMax(qint64(0), now - previousSeen) / 86400 : 0;
    const MemoryState next = Fsrs().review(memoryState(st),
        correct ? MemoryRating::Good : MemoryRating::Again,
        int(qMin(elapsed, qint64(std::numeric_limits<int>::max()))));
    st.stability = next.stability;
    st.difficulty = next.difficulty;
    st.schedulerVersion = Fsrs::Version;
    st.status = 2;
    st.lastSeenAt = now;
    st.phase = correct ? 2 : 3;
    st.pendingRepeat = correct ? 0 : 1;
    st.dueAt = now + (correct ? qint64(Fsrs().intervalDays(st.stability)) * 86400 : 600);

    recordEvidence(st, correct, now, independent && counted);
}

void ReviewSession::applyAnkiRating(WordState& st, MemoryRating rating, qint64 now,
                                    bool assisted, bool counted) {
    if (st.cutAt > 0) return;

    const Fsrs fsrs;
    const bool isNew = (st.status == 0 && st.phase == 0);
    const bool isLearning = isNew || st.phase == 1;
    const bool isRelearning = (st.phase == 3);

    if (isNew && st.firstLearnedAt <= 0)
        st.firstLearnedAt = now;

    // 恢复已看过答案的卡片时，成功只安排复查，不提升记忆强度。
    if (assisted && rating != MemoryRating::Again) {
        st.status = 2;
        if (isNew) st.phase = 1;
        st.lastSeenAt = now;
        st.dueAt = qMax(st.dueAt, now + 600);
        return;
    }

    const qint64 prevSeen = st.lastSeenAt > 0 ? st.lastSeenAt : st.lastReviewAt;
    const int elapsedDays = (prevSeen > 0)
        ? int(qMin(qMax(qint64(0), now - prevSeen) / 86400, qint64(std::numeric_limits<int>::max())))
        : 0;

    MemoryState mem = memoryState(st);
    const MemoryState nextMem = fsrs.review(mem, rating, elapsedDays);

    st.stability = nextMem.stability;
    st.difficulty = nextMem.difficulty;
    st.schedulerVersion = Fsrs::Version;
    st.status = 2;
    st.lastSeenAt = now;
    recordEvidence(st, rating != MemoryRating::Again, now, counted && !assisted);

    if (isLearning) {
        const int step = isNew ? 0 : qBound(0, st.pendingRepeat, 1);
        if (rating == MemoryRating::Again) {
            st.phase = 1;
            st.pendingRepeat = 0;
            st.dueAt = now + 60; // 1m
        } else if (rating == MemoryRating::Hard) {
            st.phase = 1;
            st.pendingRepeat = step;
            st.dueAt = now + (step == 0 ? 360 : 600); // 6m or 10m
        } else if (rating == MemoryRating::Good) {
            if (step == 0) {
                st.phase = 1;
                st.pendingRepeat = 1;
                st.dueAt = now + 600; // 10m
            } else {
                st.phase = 2;
                st.pendingRepeat = 0;
                const int days = qMax(1, fsrs.intervalDays(st.stability));
                st.dueAt = now + qint64(days) * 86400;
            }
        } else { // Easy
            st.phase = 2;
            st.pendingRepeat = 0;
            const int days = qMax(2, fsrs.intervalDays(st.stability));
            st.dueAt = now + qint64(days) * 86400;
        }
    } else if (isRelearning) {
        if (rating == MemoryRating::Again) {
            st.phase = 3;
            st.pendingRepeat = 0;
            st.dueAt = now + 60; // 1m
        } else if (rating == MemoryRating::Hard) {
            st.phase = 3;
            st.pendingRepeat = 0;
            st.dueAt = now + 360; // 6m
        } else {
            st.phase = 2;
            st.pendingRepeat = 0;
            const int baseDays = qMax(1, fsrs.intervalDays(st.stability));
            const int days = (rating == MemoryRating::Easy) ? qMax(baseDays + 1, 2) : baseDays;
            st.dueAt = now + qint64(days) * 86400;
        }
    } else {
        // Review card (phase == 2)
        if (rating == MemoryRating::Again) {
            st.phase = 3;
            st.pendingRepeat = 0;
            st.dueAt = now + 600; // 10m relearning
        } else {
            st.phase = 2;
            st.pendingRepeat = 0;
            const int hardDays = qMax(1, fsrs.intervalDays(fsrs.review(mem, MemoryRating::Hard, elapsedDays).stability));
            const int goodDays = qMax(hardDays, fsrs.intervalDays(fsrs.review(mem, MemoryRating::Good, elapsedDays).stability));
            const int easyDays = qMax(goodDays + 1, fsrs.intervalDays(fsrs.review(mem, MemoryRating::Easy, elapsedDays).stability));
            int days = goodDays;
            if (rating == MemoryRating::Hard) days = hardDays;
            else if (rating == MemoryRating::Easy) days = easyDays;
            st.dueAt = now + qint64(days) * 86400;
        }
    }
}

QString ReviewSession::formatInterval(qint64 seconds) {
    if (seconds < 60) return QStringLiteral("<1分");
    if (seconds < 3600) return QString::number(qMax(qint64(1), (seconds + 30) / 60)) + QStringLiteral("分");
    if (seconds < 86400) return QString::number(qMax(qint64(1), (seconds + 1800) / 3600)) + QStringLiteral("小时");
    const double days = double(seconds) / 86400.0;
    if (days < 30.0) return QString::number(qMax(1, int(std::lround(days)))) + QStringLiteral("天");
    if (days < 365.0) return QString::number(days / 30.0, 'f', 1) + QStringLiteral("月");
    return QString::number(days / 365.0, 'f', 1) + QStringLiteral("年");
}

QVariantList ReviewSession::previewAnkiIntervals(const WordState& st, qint64 now, bool assisted) {
    QVariantList out;
    const MemoryRating ratings[4] = {
        MemoryRating::Again, MemoryRating::Hard, MemoryRating::Good, MemoryRating::Easy
    };
    for (MemoryRating r : ratings) {
        WordState copy = st;
        applyAnkiRating(copy, r, now, assisted);
        out.append(formatInterval(qMax(qint64(0), copy.dueAt - now)));
    }
    return out;
}

} // namespace word
