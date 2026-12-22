#include "StudySession.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QtGlobal>

namespace word {

static const int kMaxStudyQueueLen = 256;

void StudySession::start(const QVector<int>& newWords) {
    m_queue.clear();
    m_cursor = 0;
    m_roundNewWords = newWords;
    m_totalNew = newWords.size();
    m_pendingReinforce = 0;
    m_reinforceAttempts.clear();
    m_deferred.clear();

    for (int i = 0; i < newWords.size(); ++i)
        m_queue.append({newWords[i], true, 0});
}

QString StudySession::toJson() const {
    QJsonArray queue;
    for (const Item& it : m_queue) {
        QJsonObject o;
        o[QStringLiteral("w")] = it.wordId;
        o[QStringLiteral("c")] = it.counted;
        o[QStringLiteral("r")] = it.reinforceLevel;
        o[QStringLiteral("n")] = double(it.notBefore);
        queue.append(o);
    }
    QJsonArray newWords;
    for (int id : m_roundNewWords) newWords.append(id);

    QJsonObject root;
    root[QStringLiteral("queue")]    = queue;
    root[QStringLiteral("cursor")]   = m_cursor;
    root[QStringLiteral("totalNew")] = m_totalNew;
    root[QStringLiteral("newWords")] = newWords;
    root[QStringLiteral("pending")]  = m_pendingReinforce;
    root[QStringLiteral("version")] = 2;
    QJsonObject attempts;
    for (auto it = m_reinforceAttempts.constBegin(); it != m_reinforceAttempts.constEnd(); ++it)
        attempts[QString::number(it.key())] = it.value();
    root[QStringLiteral("attempts")] = attempts;
    QJsonArray deferred;
    for (int id : m_deferred) deferred.append(id);
    root[QStringLiteral("deferred")] = deferred;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

bool StudySession::fromJson(const QString& json) {
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) return false;
    const QJsonObject root = doc.object();
    if (!root[QStringLiteral("queue")].isArray() || !root[QStringLiteral("newWords")].isArray() ||
        root[QStringLiteral("version")].toInt() > 2)
        return false;
    for (const QString& field : {QStringLiteral("cursor"), QStringLiteral("totalNew")})
        if (!root[field].isDouble() || root[field].toDouble() != root[field].toInt(-1)) return false;

    m_queue.clear();
    const QJsonArray queue = root[QStringLiteral("queue")].toArray();
    for (const QJsonValue& v : queue) {
        const QJsonObject o = v.toObject();
        if (!o[QStringLiteral("c")].isBool()) return false;
        if (o.contains(QStringLiteral("n")) && (!o[QStringLiteral("n")].isDouble() ||
            o[QStringLiteral("n")].toDouble() < 0 || o[QStringLiteral("n")].toDouble() > 1e12)) return false;
        m_queue.append({
            o[QStringLiteral("w")].toInt(),
            o[QStringLiteral("c")].toBool(),
            o[QStringLiteral("r")].toInt(),
            qint64(o[QStringLiteral("n")].toDouble())
        });
    }
    m_cursor   = root[QStringLiteral("cursor")].toInt();
    m_totalNew = root[QStringLiteral("totalNew")].toInt();
    m_pendingReinforce = root[QStringLiteral("pending")].toInt();

    m_roundNewWords.clear();
    const QJsonArray newWords = root[QStringLiteral("newWords")].toArray();
    for (const QJsonValue& v : newWords) {
        if (v.toInt() <= 0 || m_roundNewWords.contains(v.toInt())) return false;
        m_roundNewWords.append(v.toInt());
    }

    m_reinforceAttempts.clear();
    const QJsonObject attempts = root[QStringLiteral("attempts")].toObject();
    for (auto it = attempts.constBegin(); it != attempts.constEnd(); ++it)
        m_reinforceAttempts[it.key().toInt()] = qBound(0, it.value().toInt(), 2);
    if (!root.contains(QStringLiteral("attempts")))
        for (const Item& it : m_queue)
            if (!it.counted) ++m_reinforceAttempts[it.wordId];
    m_deferred.clear();
    for (const QJsonValue& v : root[QStringLiteral("deferred")].toArray())
        if (v.toInt() > 0 && !m_deferred.contains(v.toInt())) m_deferred.append(v.toInt());
    for (const Item& it : m_queue)
        if (it.wordId <= 0) return false;
    if (m_queue.size() > kMaxStudyQueueLen) return false;
    if (m_cursor < 0 || m_cursor > m_queue.size()) return false;
    if (m_totalNew != m_roundNewWords.size()) return false;
    m_pendingReinforce = 0;
    for (int i = 0; i < m_queue.size(); ++i) {
        if (!m_roundNewWords.contains(m_queue[i].wordId)) return false;
        if (i >= m_cursor && m_queue[i].reinforceLevel > 0) ++m_pendingReinforce;
    }
    return true;
}

int StudySession::currentWordId() const {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return -1;
    return m_queue[m_cursor].wordId;
}

bool StudySession::currentIsReview() const {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return false;
    return !m_queue[m_cursor].counted;
}

bool StudySession::currentCounted() const {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return false;
    return m_queue[m_cursor].counted;
}

bool StudySession::currentNeedsReview() const {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return false;
    return m_queue[m_cursor].reinforceLevel > 0;
}

int StudySession::currentReinforceLevel() const {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return 0;
    return m_queue[m_cursor].reinforceLevel;
}

void StudySession::submitRating(StudyRating rating, qint64 now) {
    if (m_cursor < 0 || m_cursor >= m_queue.size()) return;

    const Item current = m_queue[m_cursor];
    if (current.reinforceLevel > 0 && m_pendingReinforce > 0)
        --m_pendingReinforce;

    if (rating == StudyRating::Unknown) {
        const int attempts = m_reinforceAttempts.value(current.wordId);
        if (attempts < 2)
            insertDelayedReinforce(current.wordId, 3, 6, 3, attempts == 0 ? 2 : 1, now);
        else if (!m_deferred.contains(current.wordId))
            m_deferred.append(current.wordId);
    }

    ++m_cursor;
}

void StudySession::insertDelayedReinforce(int wordId, int minGap, int maxGap,
                                         int minSameWordGap, int level, qint64 now) {
    const auto defer = [&] {
        if (!m_deferred.contains(wordId)) m_deferred.append(wordId);
    };
    if (m_queue.size() >= kMaxStudyQueueLen) { defer(); return; }

    const int afterCurrent = m_cursor + 1;
    if (m_queue.size() - afterCurrent < minGap) { defer(); return; }

    if (maxGap < minGap) maxGap = minGap;
    const int lower = qMin(afterCurrent + minGap, m_queue.size());
    const int upper = qMin(afterCurrent + maxGap, m_queue.size());

    QVector<int> positions;
    for (int pos = lower; pos <= upper; ++pos) {
        if (canInsertReinforceAt(wordId, pos, minSameWordGap, true))
            positions.append(pos);
    }

    if (positions.isEmpty()) {
        for (int pos = lower; pos <= upper; ++pos) {
            if (canInsertReinforceAt(wordId, pos, minSameWordGap, false))
                positions.append(pos);
        }
    }

    int pos = -1;
    if (!positions.isEmpty()) {
        pos = positions[QRandomGenerator::global()->bounded(positions.size())];
    } else if (m_queue.size() > afterCurrent &&
               canInsertReinforceAt(wordId, m_queue.size(), minSameWordGap, false)) {
        pos = m_queue.size();
    }

    if (pos < 0) { defer(); return; }
    m_queue.insert(pos, {wordId, false, level, now + 60});
    ++m_reinforceAttempts[wordId];
    ++m_pendingReinforce;
}

bool StudySession::prepareCurrent(qint64 now) {
    if (isFinished()) return false;
    if (m_queue[m_cursor].notBefore <= now) return true;
    for (int i = m_cursor + 1; i < m_queue.size(); ++i) {
        if (m_queue[i].notBefore <= now) {
            const Item eligible = m_queue.takeAt(i);
            m_queue.insert(m_cursor, eligible);
            return true;
        }
    }
    for (int i = m_cursor; i < m_queue.size(); ++i) {
        const Item& it = m_queue[i];
        if (!m_deferred.contains(it.wordId)) m_deferred.append(it.wordId);
        if (it.reinforceLevel > 0 && m_pendingReinforce > 0) --m_pendingReinforce;
    }
    m_queue.resize(m_cursor);
    return false;
}

void StudySession::removeWord(int wordId) {
    for (int i = m_queue.size() - 1; i >= 0; --i) {
        if (m_queue[i].wordId != wordId) continue;
        if (i >= m_cursor && m_queue[i].reinforceLevel > 0 && m_pendingReinforce > 0)
            --m_pendingReinforce;
        m_queue.removeAt(i);
        if (i < m_cursor) --m_cursor;
    }
    m_roundNewWords.removeAll(wordId);
    m_totalNew = m_roundNewWords.size();
    m_deferred.removeAll(wordId);
    m_reinforceAttempts.remove(wordId);
}

bool StudySession::hasPendingReinforceForWord(int wordId) const {
    for (int i = m_cursor + 1; i < m_queue.size(); ++i) {
        if (m_queue[i].wordId == wordId && !m_queue[i].counted)
            return true;
    }
    return false;
}

bool StudySession::canInsertReinforceAt(int wordId, int pos, int minSameWordGap, bool avoidReinforceNeighbor) const {
    if (pos <= m_cursor || pos > m_queue.size()) return false;

    for (int i = m_cursor; i < m_queue.size(); ++i) {
        if (m_queue[i].wordId != wordId) continue;
        const int distance = (i < pos) ? (pos - i) : (i + 1 - pos);
        if (distance <= minSameWordGap) return false;
    }

    if (avoidReinforceNeighbor) {
        if (pos > m_cursor + 1 && !m_queue[pos - 1].counted) return false;
        if (pos < m_queue.size() && !m_queue[pos].counted) return false;
    }

    return true;
}

int StudySession::learnedIndex() const {
    // 统计 [0, cursor] 区间内的计数项数量
    int n = 0;
    for (int i = 0; i <= m_cursor && i < m_queue.size(); ++i) {
        if (m_queue[i].counted) ++n;
    }
    return n;
}

int StudySession::completedNew() const {
    int n = 0;
    for (int i = 0; i < m_cursor && i < m_queue.size(); ++i)
        if (m_queue[i].counted) ++n;
    return n;
}

} // namespace word
