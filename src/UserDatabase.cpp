#include "UserDatabase.h"

#include <QDate>
#include <QDateTime>
#include <QMap>
#include <cmath>

namespace word {

bool UserDatabase::open(const QString& path) {
    if (!m_db.open(path, /*readOnly*/ false)) return false;
    if (ensureSchema()) return true;
    m_db.close();
    return false;
}

bool UserDatabase::ensureSchema() {
    if (!m_db.begin()) return false;
    bool ok = m_db.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS settings("
        "  key TEXT PRIMARY KEY, value TEXT);"

        "CREATE TABLE IF NOT EXISTS word_state("
        "  dict_id TEXT NOT NULL, word_id INTEGER NOT NULL,"
        "  status INTEGER DEFAULT 0,"
        "  ebbinghaus_stage INTEGER DEFAULT 0,"
        "  due_at INTEGER DEFAULT 0,"
        "  streak_correct INTEGER DEFAULT 0,"
        "  error_flag INTEGER DEFAULT 0,"
        "  pending_repeat INTEGER DEFAULT 0,"
        "  total_attempts INTEGER DEFAULT 0,"
        "  total_correct INTEGER DEFAULT 0,"
        "  first_learned_at INTEGER DEFAULT 0,"
        "  last_review_at INTEGER DEFAULT 0,"
        "  PRIMARY KEY(dict_id, word_id));"

        "CREATE INDEX IF NOT EXISTS idx_state_due "
        "  ON word_state(dict_id, status, due_at);"

        "CREATE TABLE IF NOT EXISTS session_state("
        "  id INTEGER PRIMARY KEY,"
        "  dict_id TEXT, mode INTEGER DEFAULT 0,"
        "  queue_json TEXT, cursor INTEGER DEFAULT 0,"
        "  batch_size INTEGER DEFAULT 0, updated_at INTEGER DEFAULT 0,"
        "  saved_order INTEGER NOT NULL DEFAULT 0);"

        "CREATE TABLE IF NOT EXISTS daily_stat("
        "  day TEXT PRIMARY KEY,"
        "  learned INTEGER DEFAULT 0, reviewed INTEGER DEFAULT 0);"

        // 当天复习过的单词集合（按 天+词库+词 去重）——「今日复习」按词计数的依据。
        "CREATE TABLE IF NOT EXISTS daily_review_word("
        "  day TEXT NOT NULL, dict_id TEXT NOT NULL, word_id INTEGER NOT NULL,"
        "  PRIMARY KEY(day, dict_id, word_id));"
        "CREATE TABLE IF NOT EXISTS excluded_word("
        "  word_key TEXT PRIMARY KEY, cut_at INTEGER NOT NULL);"
        "CREATE TABLE IF NOT EXISTS review_log("
        "  id TEXT PRIMARY KEY, dict_id TEXT NOT NULL, word_id INTEGER NOT NULL,"
        "  kind TEXT NOT NULL, direction INTEGER, correct INTEGER, counted INTEGER,"
        "  assisted INTEGER, selected_word TEXT, duration_ms INTEGER, reviewed_at INTEGER,"
        "  stability REAL, difficulty REAL, due_at INTEGER, scheduler_version INTEGER,"
        "  rating INTEGER DEFAULT 0, phase_before INTEGER DEFAULT -1);"
        "CREATE INDEX IF NOT EXISTS idx_review_log_word "
        "  ON review_log(dict_id,word_id,reviewed_at);"));

    bool separateSessions = false;
    {
        Stmt stmt = m_db.prepare(QStringLiteral("PRAGMA table_info(session_state)"));
        while (stmt.step())
            if (stmt.columnText(1) == QStringLiteral("saved_order")) separateSessions = true;
    }
    if (!separateSessions) {
        // 移除旧表只能保存 id=1 的限制，并原样保留已有断点。
        ok = m_db.exec(QStringLiteral(
            "ALTER TABLE session_state RENAME TO session_state_legacy;"
            "CREATE TABLE session_state("
            " id INTEGER PRIMARY KEY, dict_id TEXT, mode INTEGER DEFAULT 0,"
            " queue_json TEXT, cursor INTEGER DEFAULT 0, batch_size INTEGER DEFAULT 0,"
            " updated_at INTEGER DEFAULT 0, saved_order INTEGER NOT NULL DEFAULT 0);"
            "INSERT INTO session_state(id,dict_id,mode,queue_json,cursor,batch_size,updated_at,saved_order)"
            " SELECT CASE WHEN mode IN (5,6) THEN mode ELSE 1 END,"
            " dict_id,mode,queue_json,cursor,batch_size,updated_at,1"
            " FROM session_state_legacy WHERE id=1 AND mode<>0;"
            "DROP TABLE session_state_legacy;")) && ok;
    }

    QSet<QString> logColumns;
    {
        Stmt stmt = m_db.prepare(QStringLiteral("PRAGMA table_info(review_log)"));
        while (stmt.step()) logColumns.insert(stmt.columnText(1));
    }
    for (const QString& spec : {QStringLiteral("rating INTEGER DEFAULT 0"),
                                QStringLiteral("phase_before INTEGER DEFAULT -1")}) {
        if (!logColumns.contains(spec.section(QLatin1Char(' '), 0, 0)))
            ok = m_db.exec(QStringLiteral("ALTER TABLE review_log ADD COLUMN ") + spec) && ok;
    }
    // 专项错词复习已取消，只撤销其断点；单词状态与作答历史保持原样。
    ok = m_db.exec(QStringLiteral("DELETE FROM session_state WHERE mode=6")) && ok;

    QSet<QString> columns;
    {
        Stmt stmt = m_db.prepare(QStringLiteral("PRAGMA table_info(word_state)"));
        while (stmt.step()) columns.insert(stmt.columnText(1));
    }
    const QStringList additions = {
        QStringLiteral("stability REAL DEFAULT 0"),
        QStringLiteral("difficulty REAL DEFAULT 0"),
        QStringLiteral("scheduler_version INTEGER DEFAULT 0"),
        QStringLiteral("phase INTEGER DEFAULT 0"),
        QStringLiteral("last_seen_at INTEGER DEFAULT 0"),
        QStringLiteral("last_evidence_at INTEGER DEFAULT 0"),
        QStringLiteral("last_failure_at INTEGER DEFAULT 0"),
        QStringLiteral("cut_at INTEGER DEFAULT 0"),
        QStringLiteral("en_to_cn_reviews INTEGER DEFAULT 0"),
        QStringLiteral("cn_to_en_reviews INTEGER DEFAULT 0")
    };
    for (const QString& spec : additions) {
        if (!columns.contains(spec.section(QLatin1Char(' '), 0, 0)))
            ok = m_db.exec(QStringLiteral("ALTER TABLE word_state ADD COLUMN ") + spec) && ok;
    }
    bool hasSeconds = false;
    {
        Stmt stmt = m_db.prepare(QStringLiteral("PRAGMA table_info(daily_stat)"));
        while (stmt.step())
            if (stmt.columnText(1) == QStringLiteral("study_seconds")) hasSeconds = true;
    }
    if (!hasSeconds)
        ok = m_db.exec(QStringLiteral("ALTER TABLE daily_stat ADD COLUMN study_seconds REAL DEFAULT 0")) && ok;

    // 旧版本首次学习后会停在 status=1，导致首页「待复习」不增加。
    // 当前逻辑中已学词应立即进入复习池。
    ok = m_db.exec(QStringLiteral(
        "UPDATE word_state SET status=2 WHERE status=1;"
        "UPDATE word_state SET "
        " phase=CASE WHEN last_review_at>0 THEN 2 ELSE 1 END,"
        " last_seen_at=MAX(last_review_at,first_learned_at),"
        " last_evidence_at=last_review_at,"
        " last_failure_at=CASE WHEN error_flag=1 THEN last_review_at ELSE 0 END"
        " WHERE status>=1 AND phase=0;")) && ok;
    if (ok && m_db.commit()) return true;
    m_db.rollback();
    return false;
}

// ---------------------------- 设置 ----------------------------

QString UserDatabase::getSetting(const QString& key, const QString& defValue) {
    Stmt stmt = m_db.prepare(QStringLiteral("SELECT value FROM settings WHERE key=?"));
    stmt.bind(1, key);
    if (stmt.step()) return stmt.columnText(0);
    return defValue;
}

bool UserDatabase::setSetting(const QString& key, const QString& value) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO settings(key,value) VALUES(?,?)"));
    stmt.bind(1, key);
    stmt.bind(2, value);
    return stmt.execute();
}

int UserDatabase::getSettingInt(const QString& key, int defValue) {
    const QString v = getSetting(key);
    bool ok = false;
    const int n = v.toInt(&ok);
    return ok ? n : defValue;
}

void UserDatabase::setSettingInt(const QString& key, int value) {
    setSetting(key, QString::number(value));
}

// ------------------------- 单词状态 -------------------------

namespace {
const QString stateColumns = QStringLiteral(
    "status,ebbinghaus_stage,due_at,streak_correct,error_flag,pending_repeat,"
    "total_attempts,total_correct,first_learned_at,last_review_at,"
    "stability,difficulty,scheduler_version,phase,last_seen_at,last_evidence_at,"
    "last_failure_at,cut_at,en_to_cn_reviews,cn_to_en_reviews");

WordState readState(const Stmt& stmt, int wordId, int offset = 0) {
    WordState st;
    st.wordId = wordId;
    st.status = stmt.columnInt(offset);
    st.ebbinghausStage = stmt.columnInt(offset + 1);
    st.dueAt = stmt.columnInt64(offset + 2);
    st.streakCorrect = stmt.columnInt(offset + 3);
    st.errorFlag = stmt.columnInt(offset + 4);
    st.pendingRepeat = stmt.columnInt(offset + 5);
    st.totalAttempts = stmt.columnInt(offset + 6);
    st.totalCorrect = stmt.columnInt(offset + 7);
    st.firstLearnedAt = stmt.columnInt64(offset + 8);
    st.lastReviewAt = stmt.columnInt64(offset + 9);
    st.stability = stmt.columnDouble(offset + 10);
    st.difficulty = stmt.columnDouble(offset + 11);
    st.schedulerVersion = stmt.columnInt(offset + 12);
    st.phase = stmt.columnInt(offset + 13);
    st.lastSeenAt = stmt.columnInt64(offset + 14);
    st.lastEvidenceAt = stmt.columnInt64(offset + 15);
    st.lastFailureAt = stmt.columnInt64(offset + 16);
    st.cutAt = stmt.columnInt64(offset + 17);
    st.enToCnReviews = stmt.columnInt(offset + 18);
    st.cnToEnReviews = stmt.columnInt(offset + 19);
    return st;
}
}

WordState UserDatabase::wordState(const QString& dictId, int wordId) {
    WordState st;
    st.wordId = wordId;
    Stmt stmt = m_db.prepare(QStringLiteral("SELECT ") + stateColumns +
        QStringLiteral(" FROM word_state WHERE dict_id=? AND word_id=?"));
    stmt.bind(1, dictId);
    stmt.bind(2, wordId);
    return stmt.step() ? readState(stmt, wordId) : st;
}

bool UserDatabase::saveWordState(const QString& dictId, const WordState& st) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO word_state("
        "dict_id,word_id,status,ebbinghaus_stage,due_at,streak_correct,error_flag,"
        "pending_repeat,total_attempts,total_correct,first_learned_at,last_review_at,"
        "stability,difficulty,scheduler_version,phase,last_seen_at,last_evidence_at,"
        "last_failure_at,cut_at,en_to_cn_reviews,cn_to_en_reviews)"
        " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    stmt.bind(1, dictId);
    stmt.bind(2, st.wordId);
    stmt.bind(3, st.status);
    stmt.bind(4, st.ebbinghausStage);
    stmt.bind(5, st.dueAt);
    stmt.bind(6, st.streakCorrect);
    stmt.bind(7, st.errorFlag);
    stmt.bind(8, st.pendingRepeat);
    stmt.bind(9, st.totalAttempts);
    stmt.bind(10, st.totalCorrect);
    stmt.bind(11, st.firstLearnedAt);
    stmt.bind(12, st.lastReviewAt);
    stmt.bind(13, st.stability);
    stmt.bind(14, st.difficulty);
    stmt.bind(15, st.schedulerVersion);
    stmt.bind(16, st.phase);
    stmt.bind(17, st.lastSeenAt);
    stmt.bind(18, st.lastEvidenceAt);
    stmt.bind(19, st.lastFailureAt);
    stmt.bind(20, st.cutAt);
    stmt.bind(21, st.enToCnReviews);
    stmt.bind(22, st.cnToEnReviews);
    return stmt.execute();
}

QVector<WordState> UserDatabase::reviewCandidates(const QString& dictId, bool onlyDue,
                                                 qint64 now) {
    QVector<WordState> out;
    QString sql = QStringLiteral("SELECT word_id,") + stateColumns +
        QStringLiteral(" FROM word_state WHERE dict_id=? AND status=2 AND cut_at=0");
    if (onlyDue) sql += QStringLiteral(" AND due_at<=?");
    sql += QStringLiteral(" ORDER BY due_at,word_id");
    Stmt stmt = m_db.prepare(sql);
    stmt.bind(1, dictId);
    if (onlyDue) stmt.bind(2, now);
    while (stmt.step()) out.append(readState(stmt, stmt.columnInt(0), 1));
    return out;
}

QSet<QString> UserDatabase::excludedWords() {
    QSet<QString> out;
    Stmt stmt = m_db.prepare(QStringLiteral("SELECT word_key FROM excluded_word"));
    while (stmt.step()) out.insert(stmt.columnText(0));
    return out;
}

bool UserDatabase::syncExclusions(const QString& dictId, const QSet<int>& ids, qint64 now) {
    if (ids.isEmpty()) return true;
    if (!m_db.begin()) return false;
    bool ok = true;
    for (int id : ids) {
        WordState st = wordState(dictId, id);
        if (st.cutAt > 0) continue;
        st.status = 2;
        st.phase = 2;
        st.cutAt = now;
        st.dueAt = 0;
        st.errorFlag = 0;
        st.pendingRepeat = 0;
        ok = saveWordState(dictId, st) && ok;
    }
    if (ok && m_db.commit()) return true;
    m_db.rollback();
    return false;
}

bool UserDatabase::saveRecord(const QString& dictId, const WordState& st,
                              const ReviewRecord& record) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "INSERT INTO review_log(id,dict_id,word_id,kind,direction,correct,counted,assisted,"
        "selected_word,duration_ms,reviewed_at,stability,difficulty,due_at,scheduler_version,"
        "rating,phase_before) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    stmt.bind(1, record.id);
    stmt.bind(2, dictId);
    stmt.bind(3, st.wordId);
    stmt.bind(4, record.kind);
    stmt.bind(5, record.direction);
    stmt.bind(6, int(record.correct));
    stmt.bind(7, int(record.counted));
    stmt.bind(8, int(record.assisted));
    stmt.bind(9, record.selectedWord);
    stmt.bind(10, record.durationMs);
    stmt.bind(11, record.reviewedAt);
    stmt.bind(12, st.stability);
    stmt.bind(13, st.difficulty);
    stmt.bind(14, st.dueAt);
    stmt.bind(15, st.schedulerVersion);
    stmt.bind(16, record.rating);
    stmt.bind(17, record.phaseBefore);
    return stmt.execute();
}

bool UserDatabase::saveProgress(const QString& dictId, const WordState& st,
                                const ReviewRecord& record, const SessionSnapshot& snap,
                                bool learned, bool reviewed) {
    if (!m_db.begin()) return false;
    const QString day = QDateTime::fromSecsSinceEpoch(record.reviewedAt).date().toString(Qt::ISODate);
    bool ok = saveWordState(dictId, st) && saveRecord(dictId, st, record);
    if (learned) ok = addTodayLearned(day, 1) && ok;
    if (reviewed) ok = recordReviewedWord(day, dictId, st.wordId) && ok;
    ok = saveSession(snap) && ok;
    if (ok && m_db.commit()) return true;
    m_db.rollback();
    return false;
}

bool UserDatabase::excludeWord(const QString& key, const QString& dictId, const WordState& st,
                               const ReviewRecord& record, const SessionSnapshot& snap,
                               const QSet<int>& matchingIds) {
    if (key.isEmpty() || st.cutAt <= 0 || !m_db.begin()) return false;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO excluded_word(word_key,cut_at) VALUES(?,?)"));
    stmt.bind(1, key);
    stmt.bind(2, st.cutAt);
    bool ok = stmt.execute() && saveWordState(dictId, st) &&
        saveRecord(dictId, st, record) && saveSession(snap);
    for (int id : matchingIds) {
        if (!ok) break;
        WordState matching = wordState(dictId, id);
        if (matching.cutAt > 0) continue;
        matching.status = 2;
        matching.phase = 2;
        matching.cutAt = st.cutAt;
        matching.dueAt = 0;
        matching.errorFlag = 0;
        matching.pendingRepeat = 0;
        ok = saveWordState(dictId, matching);
    }
    if (ok && m_db.commit()) return true;
    m_db.rollback();
    return false;
}

QVector<int> UserDatabase::unlearnedIds(const QString& dictId) {
    // 注意：word_state 中没有记录的词默认视为未学。
    // 真正的「未学候选」= 词库全集 - 已记录为 status>=1 的词，
    // 由上层（StudySession）用词库全集对照已学集合求差，这里只返回已学集合更高效。
    // 为简化，这里直接返回 word_state 中 status=0 的显式记录（一般为空）。
    QVector<int> ids;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT word_id FROM word_state WHERE dict_id=? AND status=0"));
    stmt.bind(1, dictId);
    while (stmt.step()) ids.append(stmt.columnInt(0));
    return ids;
}

QVector<int> UserDatabase::learnedIds(const QString& dictId) {
    QVector<int> ids;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT word_id FROM word_state WHERE dict_id=? AND status>=1"));
    stmt.bind(1, dictId);
    while (stmt.step()) ids.append(stmt.columnInt(0));
    return ids;
}

QVector<int> UserDatabase::reviewPoolIds(const QString& dictId, bool onlyDue, qint64 now) {
    QVector<int> ids;
    QString sql = QStringLiteral(
        "SELECT word_id FROM word_state WHERE dict_id=? AND status=2 AND cut_at=0");
    if (onlyDue) sql += QStringLiteral(" AND due_at<=?");
    Stmt stmt = m_db.prepare(sql);
    stmt.bind(1, dictId);
    if (onlyDue) stmt.bind(2, now);
    while (stmt.step()) ids.append(stmt.columnInt(0));
    return ids;
}

QVector<int> UserDatabase::pendingFirstReviewIds(const QString& dictId) {
    QVector<int> ids;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT word_id FROM word_state "
        "WHERE dict_id=? AND status=2 AND cut_at=0 AND phase=1"));
    stmt.bind(1, dictId);
    while (stmt.step()) ids.append(stmt.columnInt(0));
    return ids;
}

QVector<ForgetfulWordStats> UserDatabase::forgetfulWords(const QString& dictId) {
    QVector<ForgetfulWordStats> words;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "WITH recent AS ("
        " SELECT word_id,rating,reviewed_at,"
        " ROW_NUMBER() OVER(PARTITION BY word_id ORDER BY reviewed_at DESC,rowid DESC) AS position"
        " FROM review_log WHERE dict_id=? AND kind='recall' AND counted=1 AND assisted=0"
        " AND phase_before=2 AND rating BETWEEN 1 AND 4"
        "), summaries AS ("
        " SELECT word_id,COUNT(*) AS reviews,SUM(rating=1) AS lapses,"
        " MAX(CASE WHEN rating=1 THEN reviewed_at ELSE 0 END) AS last_lapse_at"
        " FROM recent WHERE position<=10 GROUP BY word_id HAVING SUM(rating=1)>=2"
        ") SELECT summaries.word_id,reviews,lapses,last_lapse_at"
        " FROM summaries JOIN word_state ON word_state.word_id=summaries.word_id"
        " WHERE word_state.dict_id=? AND status=2 AND cut_at=0"
        " ORDER BY lapses DESC,difficulty DESC,last_lapse_at DESC,summaries.word_id"));
    stmt.bind(1, dictId);
    stmt.bind(2, dictId);
    while (stmt.step())
        words.append(ForgetfulWordStats{stmt.columnInt(0), stmt.columnInt(1), stmt.columnInt(2), stmt.columnInt64(3)});
    return words;
}

int UserDatabase::learnedCount(const QString& dictId) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT count(*) FROM word_state WHERE dict_id=? AND status>=1"));
    stmt.bind(1, dictId);
    return stmt.step() ? stmt.columnInt(0) : 0;
}

int UserDatabase::reviewPoolCount(const QString& dictId) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT count(*) FROM word_state WHERE dict_id=? AND status=2 AND cut_at=0"));
    stmt.bind(1, dictId);
    return stmt.step() ? stmt.columnInt(0) : 0;
}

int UserDatabase::dueCount(const QString& dictId, qint64 now) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT count(*) FROM word_state WHERE dict_id=? AND status=2 AND cut_at=0 AND due_at<=?"));
    stmt.bind(1, dictId);
    stmt.bind(2, now);
    return stmt.step() ? stmt.columnInt(0) : 0;
}

qint64 UserDatabase::nextLearningAt(const QString& dictId, qint64 now) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT MIN(due_at) FROM word_state WHERE dict_id=? AND status=2 "
        "AND cut_at=0 AND phase IN (1,3) AND due_at>?"));
    stmt.bind(1, dictId);
    stmt.bind(2, now);
    return stmt.step() ? stmt.columnInt64(0) : 0;
}

int UserDatabase::forgetfulWordCount(const QString& dictId) {
    return forgetfulWords(dictId).size();
}

// ---------------------- 每日统计 / 打卡 ----------------------

bool UserDatabase::addTodayLearned(const QString& day, int delta) {
    Stmt create = m_db.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO daily_stat(day,learned,reviewed) VALUES(?,0,0)"));
    create.bind(1, day);
    if (!create.execute()) return false;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "UPDATE daily_stat SET learned=learned+? WHERE day=?"));
    stmt.bind(1, delta);
    stmt.bind(2, day);
    return stmt.execute();
}

bool UserDatabase::recordReviewedWord(const QString& day, const QString& dictId, int wordId) {
    // 同一天内重复复习同一个词只计一次（按词计，而非按次数计）。
    Stmt stmt = m_db.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO daily_review_word(day,dict_id,word_id) VALUES(?,?,?)"));
    stmt.bind(1, day);
    stmt.bind(2, dictId);
    stmt.bind(3, wordId);
    return stmt.execute();
}

bool UserDatabase::addStudySeconds(const QString& day, double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.0) return true;
    Stmt create = m_db.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO daily_stat(day,learned,reviewed) VALUES(?,0,0)"));
    create.bind(1, day);
    if (!create.execute()) return false;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "UPDATE daily_stat SET study_seconds=study_seconds+? WHERE day=?"));
    stmt.bind(1, seconds);
    stmt.bind(2, day);
    return stmt.execute();
}

double UserDatabase::studySeconds(const QString& day) {
    Stmt stmt = m_db.prepare(QStringLiteral("SELECT study_seconds FROM daily_stat WHERE day=?"));
    stmt.bind(1, day);
    return stmt.step() ? stmt.columnDouble(0) : 0.0;
}

int UserDatabase::learnedBetween(qint64 startSecs, qint64 endSecs) {
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT count(*) FROM word_state "
        "WHERE status>=1 AND first_learned_at>=? AND first_learned_at<?"));
    stmt.bind(1, startSecs);
    stmt.bind(2, endSecs);
    return stmt.step() ? stmt.columnInt(0) : 0;
}

int UserDatabase::todayLearned(const QString& day) {
    Stmt stmt = m_db.prepare(QStringLiteral("SELECT learned FROM daily_stat WHERE day=?"));
    stmt.bind(1, day);
    return stmt.step() ? stmt.columnInt(0) : 0;
}

int UserDatabase::todayReviewed(const QString& day) {
    // 当天复习过的不同单词数（去重）。
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT count(*) FROM daily_review_word WHERE day=?"));
    stmt.bind(1, day);
    return stmt.step() ? stmt.columnInt(0) : 0;
}

int UserDatabase::streakDays(const QString& endDay) {
    // 从 endDay 往前数：某天有学习(learned>0) 或 有复习记录 即视为有效活动日。
    QDate day = QDate::fromString(endDay, QStringLiteral("yyyy-MM-dd"));
    if (!day.isValid()) return 0;

    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT 1 WHERE EXISTS(SELECT 1 FROM daily_stat WHERE day=? AND (learned>0 OR study_seconds>0))"
        " OR EXISTS(SELECT 1 FROM daily_review_word WHERE day=?)"));
    int streak = 0;
    while (true) {
        const QString d = day.toString(QStringLiteral("yyyy-MM-dd"));
        stmt.reset();
        stmt.bind(1, d);
        stmt.bind(2, d);
        if (stmt.step()) {
            ++streak;
            day = day.addDays(-1);
        } else {
            break;
        }
    }
    return streak;
}

QVector<DailyActivity> UserDatabase::dailyActivities(const QString& startDay, const QString& endDay) {
    QMap<QString, DailyActivity> byDay;
    {
        Stmt stmt = m_db.prepare(QStringLiteral(
            "SELECT day,learned,study_seconds FROM daily_stat WHERE day>=? AND day<=?"));
        stmt.bind(1, startDay);
        stmt.bind(2, endDay);
        while (stmt.step()) {
            const QString day = stmt.columnText(0);
            DailyActivity& item = byDay[day];
            item.day = day;
            item.learned = stmt.columnInt(1);
            item.studySeconds = stmt.columnDouble(2);
        }
    }
    {
        Stmt stmt = m_db.prepare(QStringLiteral(
            "SELECT day,count(*) FROM daily_review_word WHERE day>=? AND day<=? GROUP BY day"));
        stmt.bind(1, startDay);
        stmt.bind(2, endDay);
        while (stmt.step()) {
            const QString day = stmt.columnText(0);
            DailyActivity& item = byDay[day];
            item.day = day;
            item.reviewed = stmt.columnInt(1);
        }
    }
    QVector<DailyActivity> out;
    out.reserve(byDay.size());
    for (auto it = byDay.cbegin(); it != byDay.cend(); ++it) {
        if (it->learned > 0 || it->reviewed > 0 || it->studySeconds > 0.0)
            out.append(*it);
    }
    return out;
}

// ------------------------- 会话断点 -------------------------

SessionSnapshot UserDatabase::loadSession(int slot) {
    SessionSnapshot snap;
    QString sql = QStringLiteral("SELECT dict_id,mode,queue_json,cursor,updated_at,id "
                                 "FROM session_state WHERE mode<>0");
    if (slot != 0) sql += QStringLiteral(" AND id=?");
    sql += QStringLiteral(" ORDER BY saved_order DESC,updated_at DESC LIMIT 1");
    Stmt stmt = m_db.prepare(sql);
    if (slot != 0) stmt.bind(1, SessionSnapshot::slotForMode(slot));
    if (stmt.step()) {
        snap.dictId    = stmt.columnText(0);
        snap.mode      = stmt.columnInt(1);
        snap.queueJson = stmt.columnText(2);
        snap.cursor    = stmt.columnInt(3);
        snap.updatedAt = stmt.columnInt64(4);
        snap.slot      = stmt.columnInt(5);
    }
    return snap;
}

bool UserDatabase::saveSession(const SessionSnapshot& snap) {
    const int slot = snap.slot != 0 ? snap.slot : SessionSnapshot::slotForMode(snap.mode);
    if (snap.mode == 0) return clearSession(slot);
    Stmt stmt = m_db.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO session_state("
        "id,dict_id,mode,queue_json,cursor,updated_at,saved_order)"
        " VALUES(?,?,?,?,?,?,(SELECT COALESCE(MAX(saved_order),0)+1 FROM session_state))"));
    stmt.bind(1, slot);
    stmt.bind(2, snap.dictId);
    stmt.bind(3, snap.mode);
    stmt.bind(4, snap.queueJson);
    stmt.bind(5, snap.cursor);
    stmt.bind(6, snap.updatedAt);
    return stmt.execute();
}

bool UserDatabase::clearSession(int slot) {
    if (slot == 0) return m_db.exec(QStringLiteral("DELETE FROM session_state"));
    Stmt stmt = m_db.prepare(QStringLiteral("DELETE FROM session_state WHERE id=?"));
    stmt.bind(1, SessionSnapshot::slotForMode(slot));
    return stmt.execute();
}

} // namespace word
