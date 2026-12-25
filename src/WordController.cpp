#include "WordController.h"

#include <QDateTime>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QTime>
#include <QUuid>
#include <algorithm>

namespace word {
namespace {
enum Mode {
    ModeIdle = 0, ModeStudy = 1, ModeReview = 2, ModeConsolidate = 3,
    ModeSummary = 4, ModeRandomReview = 5
};
bool reviewLike(int mode) {
    return mode == ModeReview || mode == ModeConsolidate ||
        mode == ModeRandomReview;
}
QString norm(QString text) { return text.replace(QStringLiteral("\\n"), QStringLiteral("\n")); }
QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
ReviewDirectionMode directionMode(int mode) {
    return mode == 1 ? ReviewDirectionMode::CnToEn :
        (mode == 2 ? ReviewDirectionMode::EnToCn : ReviewDirectionMode::Mixed);
}
void shuffle(QVector<int>& values) {
    for (int i = values.size() - 1; i > 0; --i)
        values.swapItemsAt(i, QRandomGenerator::global()->bounded(i + 1));
}
qint64 dayStart(const QDate& date) {
    return QDateTime(date, QTime(0, 0)).toSecsSinceEpoch();
}
bool questionSafe(const QVariantMap& question, int id, const QSet<QString>& exclusions) {
    if (id <= 0 || question.value(QStringLiteral("wordId")).toInt() != id) return false;
    const QStringList options = question.value(QStringLiteral("options")).toStringList();
    QStringList keys = question.value(QStringLiteral("optionWordKeys")).toStringList();
    if (keys.size() != options.size()) {
        // Legacy Chinese options have no source identity. Rebuild only if needed.
        if (question.value(QStringLiteral("askEnToCn")).toBool()) return exclusions.isEmpty();
        keys.clear();
        for (const QString& option : options) keys.append(DictDatabase::wordKey(option));
    }
    for (const QString& key : keys) if (exclusions.contains(key)) return false;
    return true;
}
}

WordController* WordController::instance() {
    static WordController controller;
    return &controller;
}

WordController::WordController(QObject* parent) : QObject(parent) {
    m_activityTimer.setInterval(5000);
    connect(&m_activityTimer, &QTimer::timeout, this, [this] {
        if (!m_pageActive) return;
        if (isActiveSession()) {
            if (m_clockDay != today()) flushTime();
            else checkReminder(true);
        }
        emit statsChanged();
    });
}

qint64 WordController::nowSecs() { return QDateTime::currentSecsSinceEpoch(); }
QString WordController::today() { return QDate::currentDate().toString(Qt::ISODate); }
bool WordController::isActiveSession() const {
    return m_sessionMode == ModeStudy || reviewLike(m_sessionMode);
}

void WordController::setMessage(const QString& message, bool notify) {
    m_lastMessage = message;
    emit messageChanged();
    if (notify && !message.isEmpty()) emit userMessage(message);
}

void WordController::setSessionMode(int mode, bool notify) {
    if (m_sessionMode == mode) return;
    flushTime();
    m_sessionMode = mode;
    updateClock();
    if (notify) emit sessionModeChanged();
}

void WordController::updateClock() {
    const bool running = m_pageActive && isActiveSession();
    if (running && !m_activityClock.isValid()) {
        m_activityClock.start();
        m_clockDay = today();
    } else if (!running) {
        m_activityClock.invalidate();
    }
    if (m_pageActive) m_activityTimer.start();
    else m_activityTimer.stop();
}

void WordController::setPageActive(bool active) {
    if (active == m_pageActive) return;
    flushTime();
    m_pageActive = active;
    updateClock();
    emit statsChanged();
}

void WordController::flushTime() {
    if (m_activityClock.isValid()) {
        const qint64 milliseconds = m_activityClock.elapsed();
        m_activityClock.invalidate();
        m_itemDurationMs += milliseconds;
        const qint64 end = QDateTime::currentMSecsSinceEpoch();
        qint64 start = end - milliseconds;
        while (start < end) {
            const QDate date = QDateTime::fromMSecsSinceEpoch(start).date();
            const qint64 midnight = dayStart(date.addDays(1)) * 1000;
            const qint64 until = qMin(end, midnight);
            if (until <= start) break;
            m_pendingSeconds[date.toString(Qt::ISODate)] += double(until - start) / 1000.0;
            start = until;
        }
    }
    if (m_user.isOpen()) {
        for (auto it = m_pendingSeconds.begin(); it != m_pendingSeconds.end();) {
            if (m_user.addStudySeconds(it.key(), it.value())) it = m_pendingSeconds.erase(it);
            else ++it;
        }
    }
    if (m_pageActive && isActiveSession()) checkReminder(true);
    updateClock();
}

void WordController::checkReminder(bool notify) {
    if (m_reminderMinutes == 0) return;
    const int period = int(todayStudySeconds() / (m_reminderMinutes * 60));
    const bool crossed = period > m_reminderPeriod;
    m_reminderPeriod = period;
    if (notify && crossed)
        emit userMessage(QStringLiteral("已学习 %1 分钟，休息一下吧").arg(period * m_reminderMinutes));
}

void WordController::resetItemTimer() {
    flushTime();
    m_itemDurationMs = 0;
}

void WordController::setBaseDir(const QString& dir) {
    setPageActive(false);
    m_activityTimer.stop();
    m_sessionMode = ModeIdle;
    m_currentCard.clear();
    m_currentQuestion.clear();
    m_currentSummary.clear();
    m_pendingSeconds.clear();
    m_baseDir = dir;
    m_dictsDir = dir + QStringLiteral("/dicts");
    QDir().mkpath(dir + QStringLiteral("/userdata"));
    if (!m_user.open(dir + QStringLiteral("/userdata/user.db"))) {
        setMessage(QStringLiteral("无法打开学习进度"));
        emit sessionModeChanged();
        return;
    }
    m_dict.scan(m_dictsDir);
    m_dailyNewLimit = qBound(5, m_user.getSettingInt(QStringLiteral("daily_new_limit"), 20), 100);
    m_practiceCount = qBound(5, m_user.getSettingInt(QStringLiteral("practice_count"), 20), 100);
    m_wordOrderMode = qBound(0, m_user.getSettingInt(QStringLiteral("word_order_mode"), 0), 1);
    m_reviewMode = qBound(0, m_user.getSettingInt(QStringLiteral("review_mode"), 0), 2);
    m_reminderMinutes = qBound(0, m_user.getSettingInt(QStringLiteral("reminder_minutes"), 0), 60);
    checkReminder(false);
    QString current = m_user.getSetting(QStringLiteral("current_dict"));
    if (!openDict(current) && !m_dict.dicts().isEmpty()) openDict(m_dict.dicts().first().dictId);
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    emit sessionModeChanged();
    emit dictChanged();
    emit statsChanged();
    emit dailyNewLimitChanged();
    emit practiceCountChanged();
    emit wordOrderModeChanged();
    emit reviewModeChanged();
    emit reminderMinutesChanged();
    emit unfinishedChanged();
}

bool WordController::openDict(const QString& dictId) {
    DictDatabase next;
    next.scan(m_dictsDir);
    if (dictId.isEmpty() || !next.open(dictId)) return false;
    next.setExcludedWords(m_user.excludedWords());
    if (!m_user.syncExclusions(dictId, next.excludedIds(), nowSecs())) {
        setMessage(QStringLiteral("无法保存学习进度"), true);
        return false;
    }
    const QVector<int> learned = m_user.learnedIds(dictId);
    next.setLearnedWords(QSet<int>(learned.constBegin(), learned.constEnd()));
    m_dict.swap(next);
    m_user.setSetting(QStringLiteral("current_dict"), dictId);
    return true;
}

int WordController::learnedCount() const {
    return const_cast<UserDatabase&>(m_user).learnedCount(m_dict.currentDictId());
}
int WordController::todayLearned() const {
    const QDate date = QDate::currentDate();
    return const_cast<UserDatabase&>(m_user).learnedBetween(dayStart(date), dayStart(date.addDays(1)));
}
int WordController::todayReviewed() const {
    return const_cast<UserDatabase&>(m_user).todayReviewed(today());
}
bool WordController::hasUnfinishedStudy() const {
    return const_cast<UserDatabase&>(m_user).loadSession(ModeStudy).hasUnfinished();
}
bool WordController::hasUnfinishedPractice() const {
    return const_cast<UserDatabase&>(m_user).loadSession(ModeRandomReview).hasUnfinished();
}
int WordController::streakDays() const {
    return const_cast<UserDatabase&>(m_user).streakDays(today());
}
int WordController::dueCount() const {
    return const_cast<UserDatabase&>(m_user).dueCount(m_dict.currentDictId(), nowSecs());
}
QString WordController::nextLearningText() const {
    const qint64 now = nowSecs();
    const qint64 due = const_cast<UserDatabase&>(m_user).nextLearningAt(m_dict.currentDictId(), now);
    if (!due) return {};
    return due - now < 60 ? QStringLiteral("不到1分钟后复习") :
        QStringLiteral("%1分钟后复习").arg((due - now + 59) / 60);
}
int WordController::extraNewQuota() const {
    const QJsonObject extra = QJsonDocument::fromJson(
        const_cast<UserDatabase&>(m_user).getSetting(QStringLiteral("extra_new_quota")).toUtf8()).object();
    return extra.value(QStringLiteral("day")).toString() == today()
        ? qMax(0, extra.value(QStringLiteral("count")).toInt()) : 0;
}
int WordController::newRemainingCount() const {
    const int unlearned = qMax(0, m_dict.totalWords() - learnedCount());
    const qint64 remainingQuota = qMax(qint64(0), qint64(m_dailyNewLimit) + extraNewQuota() - todayLearned());
    return int(qMin(qint64(unlearned), remainingQuota));
}
int WordController::learningCount() const {
    auto& user = const_cast<UserDatabase&>(m_user);
    int count = 0;
    for (const WordState& st : user.reviewCandidates(m_dict.currentDictId(), true, nowSecs())) {
        if (m_dict.isExcluded(st.wordId)) continue;
        if (st.phase == 1 || st.phase == 3) ++count;
    }
    return count;
}
int WordController::dueReviewCount() const {
    auto& user = const_cast<UserDatabase&>(m_user);
    const qint64 now = nowSecs();
    int count = 0;
    for (const WordState& st : user.reviewCandidates(m_dict.currentDictId(), true, now)) {
        if (m_dict.isExcluded(st.wordId)) continue;
        if (st.phase != 1 && st.phase != 3) ++count;
    }
    return count;
}
int WordController::forgetfulWordCount() const {
    return const_cast<UserDatabase&>(m_user).forgetfulWordCount(m_dict.currentDictId());
}
double WordController::todayStudySeconds() const {
    double seconds = const_cast<UserDatabase&>(m_user).studySeconds(today()) + m_pendingSeconds.value(today());
    if (m_activityClock.isValid()) {
        const double sinceMidnight = qMax(0.0, double(QDateTime::currentMSecsSinceEpoch() -
            dayStart(QDate::currentDate()) * 1000) / 1000.0);
        seconds += qMin(double(m_activityClock.elapsed()) / 1000.0, sinceMidnight);
    }
    return seconds;
}

QVariantList WordController::dictList() {
    QVariantList out;
    for (const DictInfo& info : m_dict.dicts()) {
        const int learned = m_user.learnedCount(info.dictId);
        out.append(QVariantMap{
            {QStringLiteral("dictId"), info.dictId}, {QStringLiteral("name"), info.name},
            {QStringLiteral("description"), info.description}, {QStringLiteral("wordCount"), info.wordCount},
            {QStringLiteral("learnedCount"), learned},
            {QStringLiteral("progress"), info.wordCount > 0 ? double(learned) / info.wordCount : 0.0},
            {QStringLiteral("current"), info.dictId == m_dict.currentDictId()}});
    }
    return out;
}

QVariantList WordController::forgetfulWordList() {
    QVariantList out;
    for (const ForgetfulWordStats& stats : m_user.forgetfulWords(m_dict.currentDictId())) {
        const int id = stats.wordId;
        if (m_dict.isExcluded(id)) continue;
        const WordEntry entry = m_dict.wordById(id);
        if (!entry.isValid()) continue;
        out.append(QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("word"), entry.word},
            {QStringLiteral("phonetic"), entry.phonetic},
            {QStringLiteral("translation"), norm(entry.translation)},
            {QStringLiteral("reviewCount"), stats.reviewCount},
            {QStringLiteral("lapseCount"), stats.lapseCount}});
    }
    return out;
}

QVariantMap WordController::heatmapData(int weeks) {
    weeks = qBound(1, weeks, 53);
    const QDate todayDate = QDate::currentDate();
    const QString todayKey = todayDate.toString(Qt::ISODate);
    const QDate currentWeekMonday = todayDate.addDays(-(todayDate.dayOfWeek() - 1));
    const QDate startDate = currentWeekMonday.addDays(-7 * (weeks - 1));

    QMap<QString, DailyActivity> activityMap;
    if (m_user.isOpen()) {
        for (const DailyActivity& item : m_user.dailyActivities(startDate.toString(Qt::ISODate), todayKey))
            activityMap.insert(item.day, item);
    }
    const double pendingToday = m_pendingSeconds.value(todayKey);
    if (pendingToday > 0.0) {
        DailyActivity& item = activityMap[todayKey];
        item.day = todayKey;
        item.studySeconds += pendingToday;
    }

    int maxTotal = 0;
    int activeDays = 0;
    int totalWords = 0;
    int longestStreak = 0;
    int run = 0;
    for (QDate date = startDate; date <= todayDate; date = date.addDays(1)) {
        const auto it = activityMap.constFind(date.toString(Qt::ISODate));
        if (it != activityMap.constEnd() &&
            (it->learned > 0 || it->reviewed > 0 || it->studySeconds > 0.0)) {
            const int total = it->learned + it->reviewed;
            maxTotal = qMax(maxTotal, total);
            totalWords += total;
            ++activeDays;
            ++run;
            longestStreak = qMax(longestStreak, run);
        } else {
            run = 0;
        }
    }

    const int cap = qMax(maxTotal, qMax(m_dailyNewLimit, 4));
    QVariantList cells;
    cells.reserve(weeks * 7);
    int todayIndex = -1;

    QVariantList months;
    int lastMonthWeek = -10;
    int firstMonthWeek = -1;

    for (int w = 0; w < weeks; ++w) {
        int monthStart = 0;
        for (int d = 0; d < 7; ++d) {
            const QDate date = startDate.addDays(w * 7 + d);
            const bool isFuture = date > todayDate;
            const bool isToday = date == todayDate;
            if (!isFuture && date.day() == 1 && monthStart == 0) monthStart = date.month();

            const QString key = date.toString(Qt::ISODate);
            int learned = 0;
            int reviewed = 0;
            double seconds = 0.0;
            if (!isFuture) {
                const auto it = activityMap.constFind(key);
                if (it != activityMap.constEnd()) {
                    learned = it->learned;
                    reviewed = it->reviewed;
                    seconds = it->studySeconds;
                }
            }
            const int total = learned + reviewed;
            int level = -1;
            if (!isFuture) {
                if (total <= 0 && seconds <= 0.0) level = 0;
                else if (total <= 0 || total * 4 <= cap) level = 1;
                else if (total * 2 <= cap) level = 2;
                else if (total * 4 <= cap * 3) level = 3;
                else level = 4;
            }
            if (isToday) todayIndex = cells.size();

            cells.append(QVariantMap{
                {QStringLiteral("day"), key},
                {QStringLiteral("month"), date.month()},
                {QStringLiteral("dateNum"), date.day()},
                {QStringLiteral("learned"), learned},
                {QStringLiteral("reviewed"), reviewed},
                {QStringLiteral("total"), total},
                {QStringLiteral("seconds"), int(qRound(seconds))},
                {QStringLiteral("level"), level},
                {QStringLiteral("isToday"), isToday},
                {QStringLiteral("isFuture"), isFuture}
            });
        }

        if (w > 0 && monthStart > 0 && w - lastMonthWeek >= 3) {
            if (firstMonthWeek < 0) firstMonthWeek = w;
            months.append(QVariantMap{
                {QStringLiteral("week"), w},
                {QStringLiteral("label"), QStringLiteral("%1月").arg(monthStart)}
            });
            lastMonthWeek = w;
        }
    }

    if (firstMonthWeek < 0 || firstMonthWeek >= 3) {
        months.prepend(QVariantMap{
            {QStringLiteral("week"), 0},
            {QStringLiteral("label"), QStringLiteral("%1月").arg(startDate.month())}
        });
    }

    return QVariantMap{
        {QStringLiteral("weeks"), weeks},
        {QStringLiteral("todayIndex"), todayIndex},
        {QStringLiteral("streakDays"), m_user.isOpen() ? streakDays() : 0},
        {QStringLiteral("longestStreak"), longestStreak},
        {QStringLiteral("activeDays"), activeDays},
        {QStringLiteral("totalWords"), totalWords},
        {QStringLiteral("months"), months},
        {QStringLiteral("cells"), cells}
    };
}

bool WordController::selectDict(const QString& dictId) {
    if (isActiveSession() && !persistSession()) return false;
    if (!openDict(dictId)) return false;
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    m_currentCard.clear();
    m_currentQuestion.clear();
    emit unfinishedChanged();
    emit dictChanged();
    emit statsChanged();
    setSessionMode(ModeIdle);
    emit currentCardChanged();
    emit currentQuestionChanged();
    return true;
}

void WordController::setDailyNewLimit(int n) {
    n = qBound(5, n, 100);
    if (n == m_dailyNewLimit) return;
    m_dailyNewLimit = n;
    m_user.setSettingInt(QStringLiteral("daily_new_limit"), n);
    emit dailyNewLimitChanged();
    emit statsChanged();
}

void WordController::setPracticeCount(int n) {
    n = qBound(5, n, 100);
    if (n == m_practiceCount) return;
    m_practiceCount = n;
    m_user.setSettingInt(QStringLiteral("practice_count"), n);
    emit practiceCountChanged();
}

void WordController::setWordOrderMode(int mode) {
    mode = qBound(0, mode, 1);
    if (mode == m_wordOrderMode) return;
    m_wordOrderMode = mode;
    m_user.setSettingInt(QStringLiteral("word_order_mode"), mode);
    emit wordOrderModeChanged();
}
void WordController::setReviewMode(int mode) {
    mode = qBound(0, mode, 2);
    if (mode == m_reviewMode) return;
    m_reviewMode = mode;
    m_user.setSettingInt(QStringLiteral("review_mode"), mode);
    emit reviewModeChanged();
}
void WordController::setReminderMinutes(int minutes) {
    minutes = qBound(0, minutes, 60);
    if (minutes == m_reminderMinutes) return;
    m_reminderMinutes = minutes;
    m_user.setSettingInt(QStringLiteral("reminder_minutes"), minutes);
    checkReminder(false);
    emit reminderMinutesChanged();
}

bool WordController::canStart() {
    setMessage(QString());
    if (!m_user.isOpen() || !m_dict.isOpen()) {
        setMessage(QStringLiteral("请先选择词库"));
        return false;
    }
    return true;
}

QVector<int> WordController::pickReviews(bool onlyDue) {
    struct Pick { WordState state; double risk; };
    QVector<Pick> urgent, normal;
    const qint64 now = nowSecs();
    for (const WordState& state : m_user.reviewCandidates(m_dict.currentDictId(), onlyDue, now)) {
        if (m_dict.isExcluded(state.wordId)) continue;
        if (!onlyDue && state.lastSeenAt > 0 && now - state.lastSeenAt < 60) continue;
        if (!onlyDue && state.phase != 2) continue;
        const MemoryState memory = ReviewSession::memoryState(state);
        const qint64 seen = state.lastSeenAt > 0 ? state.lastSeenAt : state.lastReviewAt;
        const double days = seen > 0 ? double(qMax(qint64(0), now - seen) / 86400) : 0.0;
        const double probability = Fsrs().retrievability(memory.stability, days);
        Pick pick{state, probability};
        if (state.phase == 3) urgent.append(pick);
        else normal.append(pick);
    }
    const auto order = [](const Pick& a, const Pick& b) {
        if (a.risk != b.risk) return a.risk < b.risk;
        if (a.state.dueAt != b.state.dueAt) return a.state.dueAt < b.state.dueAt;
        return a.state.wordId < b.state.wordId;
    };
    std::sort(urgent.begin(), urgent.end(), order);
    std::sort(normal.begin(), normal.end(), order);
    QVector<int> out;
    out.reserve(urgent.size() + normal.size());
    for (const Pick& pick : urgent) out.append(pick.state.wordId);
    for (const Pick& pick : normal) out.append(pick.state.wordId);
    return out;
}

bool WordController::startStudy() {
    if (!canStart()) return false;
    QVector<int> queue = pickReviews(true);
    const int newQuota = newRemainingCount();
    if (newQuota > 0) {
        const QVector<int> learned = m_user.learnedIds(m_dict.currentDictId());
        const QSet<int> learnedSet(learned.constBegin(), learned.constEnd());
        QVector<int> candidates;
        for (int id : m_dict.allWordIdsByFreq())
            if (!learnedSet.contains(id)) candidates.append(id);
        if (m_wordOrderMode == 0) {
            shuffle(candidates);
        }
        if (candidates.size() > newQuota) candidates.resize(newQuota);
        queue += candidates;
    }

    if (queue.isEmpty()) {
        const QString next = nextLearningText();
        setMessage(next.isEmpty() ? QStringLiteral("今日学习与复习已全部完成") : next);
        return false;
    }
    return beginReview(queue, ModeReview);
}

bool WordController::startExtraStudy(int count) {
    if (!canStart()) return false;
    if (isActiveSession() || hasUnfinishedStudy() || (count != 5 && count != 10) || newRemainingCount() > 0)
        return false;
    const int unlearned = qMax(0, m_dict.totalWords() - learnedCount());
    if (unlearned == 0) return false;

    const QString key = QStringLiteral("extra_new_quota");
    const QString previous = m_user.getSetting(key);
    const int extra = qMax(extraNewQuota(), todayLearned() - m_dailyNewLimit) + qMin(count, unlearned);
    const QJsonObject quota{{QStringLiteral("day"), today()}, {QStringLiteral("count"), extra}};
    if (!m_user.setSetting(key, QString::fromUtf8(QJsonDocument(quota).toJson(QJsonDocument::Compact)))) {
        setMessage(QStringLiteral("无法保存追加新词额度"), true);
        return false;
    }
    if (!startStudy()) {
        if (!m_user.setSetting(key, previous))
            setMessage(QStringLiteral("无法恢复追加新词额度"), true);
        emit statsChanged();
        return false;
    }
    emit statsChanged();
    return true;
}

bool WordController::startPractice() {
    if (!canStart()) return false;
    QVector<int> learned = m_user.learnedIds(m_dict.currentDictId());
    QVector<int> pool;
    for (int id : learned) {
        if (!m_dict.isExcluded(id)) pool.append(id);
    }
    if (pool.isEmpty()) {
        setMessage(QStringLiteral("还没有已学单词，先去学习吧"));
        return false;
    }
    shuffle(pool);
    if (pool.size() > m_practiceCount) pool.resize(m_practiceCount);
    return beginReview(pool, ModeRandomReview);
}

void WordController::refreshStudyCard() {
    while (m_study.prepareCurrent(nowSecs())) {
        const int id = m_study.currentWordId();
        const WordEntry entry = m_dict.wordById(id);
        if (!entry.isValid() || m_dict.isExcluded(id)) { m_study.removeWord(id); continue; }
        resetItemTimer();
        m_currentCard = entry.toVariantMap();
        m_currentCard[QStringLiteral("eventId")] = newId();
        m_currentCard[QStringLiteral("isReview")] = m_study.currentIsReview();
        m_currentCard[QStringLiteral("index")] = m_study.learnedIndex();
        m_currentCard[QStringLiteral("total")] = m_study.totalNew();
        m_currentCard[QStringLiteral("isLast")] = m_study.isLastCard();
        m_currentCard[QStringLiteral("needsReview")] = m_study.currentNeedsReview();
        m_currentCard[QStringLiteral("reinforceLevel")] = m_study.currentReinforceLevel();
        emit currentCardChanged();
        return;
    }
    finishStudyEnterConsolidate();
}

void WordController::rateStudy(int rating) {
    if (m_sessionMode != ModeStudy) return;
    const int id = m_study.currentWordId();
    if (id <= 0 || m_dict.isExcluded(id)) return;
    flushTime();
    const bool counted = m_study.currentCounted();
    WordState state = m_user.wordState(m_dict.currentDictId(), id);
    const bool newlyLearned = state.status == 0;
    const bool correct = rating <= 0;
    const qint64 now = nowSecs();
    if (newlyLearned) state.firstLearnedAt = now;
    // Initial learning is not evidence of cross-day retention.
    state.lastSeenAt = state.schedulerVersion == Fsrs::Version ? now : state.lastSeenAt;
    ReviewSession::applyResult(state, correct, now, false, false);
    state.phase = 1;
    state.dueAt = now + 600;
    ReviewRecord record;
    record.id = m_currentCard.value(QStringLiteral("eventId")).toString();
    record.kind = counted ? QStringLiteral("study") : QStringLiteral("reinforce");
    record.correct = correct;
    record.counted = counted;
    record.assisted = !counted;
    record.durationMs = m_itemDurationMs;
    record.reviewedAt = now;
    const StudySession before = m_study;
    m_study.submitRating(correct ? StudyRating::Known : StudyRating::Unknown, now);
    if (!m_user.saveProgress(m_dict.currentDictId(), state, record, snapshot(), newlyLearned, false)) {
        m_study = before;
        setMessage(QStringLiteral("无法保存学习进度"), true);
        return;
    }
    emit statsChanged();
    if (m_study.isFinished()) finishStudyEnterConsolidate();
    else { refreshStudyCard(); persistSession(); }
}

void WordController::finishStudyEnterConsolidate() {
    QVector<int> ready;
    const qint64 now = nowSecs();
    for (int id : m_study.roundNewWords()) {
        if (m_dict.isExcluded(id)) continue;
        const WordState state = m_user.wordState(m_dict.currentDictId(), id);
        if (state.lastSeenAt > 0 && now - state.lastSeenAt >= 60) ready.append(id);
    }
    std::sort(ready.begin(), ready.end(), [&](int a, int b) {
        return m_user.wordState(m_dict.currentDictId(), a).lastSeenAt <
            m_user.wordState(m_dict.currentDictId(), b).lastSeenAt;
    });
    m_studyTotalForSummary = m_study.totalNew();
    if (ready.isEmpty()) {
        m_review.start({});
        setSessionMode(ModeConsolidate);
        finishReview();
    } else {
        beginReview(ready, ModeConsolidate);
    }
}

bool WordController::beginReview(const QVector<int>& words, int mode) {
    const int previousMode = m_sessionMode;
    const QVariantMap previousCard = m_currentCard;
    const QVariantMap previousQuestion = m_currentQuestion;
    const ReviewSession previousReview = m_review;
    const int previousStudyTotal = m_studyTotalForSummary;
    m_review.start(words, directionMode(m_reviewMode));
    if (mode != ModeConsolidate) m_studyTotalForSummary = 0;
    m_currentCard.clear();
    m_currentQuestion.clear();
    setSessionMode(mode, false);
    refreshReviewQuestion();
    if (!persistSession()) {
        m_currentCard = previousCard;
        m_currentQuestion = previousQuestion;
        m_review = previousReview;
        m_studyTotalForSummary = previousStudyTotal;
        setSessionMode(previousMode, false);
        emit currentQuestionChanged();
        return false;
    }
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    if (m_sessionMode != previousMode) emit sessionModeChanged();
    emit currentCardChanged();
    emit unfinishedChanged();
    return true;
}

bool WordController::startReview() {
    if (!canStart()) return false;
    QVector<int> words = pickReviews(true);
    int mode = ModeReview;
    if (words.isEmpty()) {
        words = pickReviews(false);
        mode = ModeRandomReview;
    }
    if (words.isEmpty()) { setMessage(QStringLiteral("复习时间还未到，稍后再来")); return false; }
    return beginReview(words, mode);
}

void WordController::refreshReviewQuestion() {
    const bool isAnki = (m_sessionMode == ModeReview);
    while (m_review.prepareCurrent(nowSecs())) {
        const int id = m_review.currentWordId();
        const WordEntry entry = m_dict.wordById(id);
        if (!entry.isValid() || m_dict.isExcluded(id)) { m_review.removeWord(id); continue; }
        resetItemTimer();
        const WordState state = m_user.wordState(m_dict.currentDictId(), id);
        if (m_sessionMode != ModeRandomReview && m_review.mixedDirection() &&
            m_review.currentIsCounted() && !m_review.answerSubmitted() &&
            state.enToCnReviews != state.cnToEnReviews)
            m_review.setDirection(id, state.enToCnReviews < state.cnToEnReviews);
        const bool enToCn = m_review.askEnToCn();
        bool recall = isAnki ||
            (!m_review.currentIsCounted() && m_sessionMode != ModeRandomReview);
        QStringList options, optionKeys;
        const QString correct = enToCn ? norm(entry.translation) : entry.word;
        if (!recall) {
            options = m_dict.distractors(3, id, enToCn, &optionKeys);
            if (options.size() < 3) recall = true;
        }
        m_lastCorrectIndex = -1;
        if (!recall) {
            m_lastCorrectIndex = QRandomGenerator::global()->bounded(4);
            options.insert(m_lastCorrectIndex, correct);
            optionKeys.insert(m_lastCorrectIndex, DictDatabase::wordKey(entry.word));
        } else {
            options.clear();
            optionKeys.clear();
        }
        const bool submitted = m_review.answerSubmitted();
        const bool assisted = !submitted && m_currentQuestion.value(QStringLiteral("wordId")).toInt() == id &&
            (m_currentQuestion.value(QStringLiteral("answerRevealed")).toBool() ||
             m_currentQuestion.value(QStringLiteral("assisted")).toBool());
        const QVariantList previews = isAnki
            ? ReviewSession::previewAnkiIntervals(state, nowSecs(), assisted)
            : QVariantList{};
        const bool resolved = submitted && (recall || m_review.firstAnswerCorrect());
        m_currentQuestion = {
            {QStringLiteral("eventId"), newId()}, {QStringLiteral("wordId"), id},
            {QStringLiteral("askEnToCn"), enToCn},
            {QStringLiteral("prompt"), enToCn ? entry.word : norm(entry.translation)},
            {QStringLiteral("promptPhonetic"), enToCn ? entry.phonetic : QString()},
            {QStringLiteral("answer"), correct},
            {QStringLiteral("example"), entry.bilingualExample()},
            {QStringLiteral("answerPhonetic"), enToCn ? QString() : entry.phonetic},
            {QStringLiteral("options"), options}, {QStringLiteral("answerIndex"), m_lastCorrectIndex},
            {QStringLiteral("optionWordKeys"), optionKeys},
            {QStringLiteral("index"), m_review.displayIndex()}, {QStringLiteral("total"), m_review.totalCount()},
            {QStringLiteral("remaining"), m_review.remainingCount()},
            {QStringLiteral("isAnki"), isAnki},
            {QStringLiteral("cardPhase"), state.phase},
            {QStringLiteral("isNewCard"), state.status == 0 && state.phase == 0},
            {QStringLiteral("intervalPreviews"), previews},
            {QStringLiteral("isConsolidate"), m_sessionMode == ModeConsolidate},
            {QStringLiteral("isRandomReview"), m_sessionMode == ModeRandomReview},
            {QStringLiteral("isRecall"), recall}, {QStringLiteral("answerRevealed"), submitted && recall},
            {QStringLiteral("assisted"), assisted},
            {QStringLiteral("submitted"), submitted}, {QStringLiteral("resolved"), resolved},
            {QStringLiteral("firstCorrect"), submitted && m_review.firstAnswerCorrect()},
            {QStringLiteral("firstPick"), -1}, {QStringLiteral("wrongPicks"), QVariantList{}},
            {QStringLiteral("correctPick"), resolved && !recall ? m_lastCorrectIndex : -1}
        };
        emit currentQuestionChanged();
        return;
    }
    finishReview();
}

bool WordController::commitAnswer(bool correct, int optionIndex) {
    if (m_review.answerSubmitted()) return m_review.firstAnswerCorrect();
    const int id = m_review.currentWordId();
    if (id <= 0 || m_dict.isExcluded(id)) return false;
    flushTime();
    const ReviewSession before = m_review;
    const QVariantMap questionBefore = m_currentQuestion;
    const bool counted = m_review.currentIsCounted();
    const bool recall = m_currentQuestion.value(QStringLiteral("isRecall")).toBool();
    const bool assisted = m_sessionMode == ModeConsolidate || m_sessionMode == ModeRandomReview ||
        !counted || m_currentQuestion.value(QStringLiteral("assisted")).toBool();
    const bool independent = counted && !assisted && m_sessionMode == ModeReview;
    const qint64 now = nowSecs();
    WordState state = m_user.wordState(m_dict.currentDictId(), id);
    if (m_sessionMode != ModeRandomReview) {
        if (assisted && correct) {
            // Record exposure without turning a supplied answer into long-term evidence.
            state.lastSeenAt = now;
            state.dueAt = qMax(state.dueAt, now + 600);
        } else {
            ReviewSession::applyResult(state, correct, now, independent, counted);
        }
    }
    if (independent) {
        if (m_review.askEnToCn()) ++state.enToCnReviews;
        else ++state.cnToEnReviews;
    }
    m_review.submitAnswer(correct);
    m_currentQuestion[QStringLiteral("submitted")] = true;
    m_currentQuestion[QStringLiteral("firstCorrect")] = correct;
    m_currentQuestion[QStringLiteral("firstPick")] = optionIndex;
    m_currentQuestion[QStringLiteral("resolved")] = recall || correct;
    if (!recall && correct) m_currentQuestion[QStringLiteral("correctPick")] = optionIndex;
    if (!recall && !correct) m_currentQuestion[QStringLiteral("wrongPicks")] = QVariantList{optionIndex};
    ReviewRecord record;
    record.id = m_currentQuestion.value(QStringLiteral("eventId")).toString();
    record.kind = !counted ? QStringLiteral("retry") :
        (m_sessionMode == ModeConsolidate ? QStringLiteral("consolidate") :
        (m_sessionMode == ModeRandomReview ? QStringLiteral("practice") : QStringLiteral("recall")));
    record.direction = m_review.askEnToCn() ? 1 : 0;
    record.correct = correct;
    record.counted = counted;
    record.assisted = assisted;
    record.reviewedAt = now;
    record.durationMs = m_itemDurationMs;
    if (optionIndex >= 0)
        record.selectedWord = m_currentQuestion.value(QStringLiteral("options")).toStringList().value(optionIndex);
    if (!m_user.saveProgress(m_dict.currentDictId(), state, record, snapshot(), false, independent)) {
        m_review = before;
        m_currentQuestion = questionBefore;
        setMessage(QStringLiteral("无法保存学习进度"), true);
        return false;
    }
    emit statsChanged();
    emit currentQuestionChanged();
    return correct;
}

bool WordController::answerReview(int optionIndex) {
    if (!reviewLike(m_sessionMode) || m_currentQuestion.value(QStringLiteral("isRecall")).toBool()) return false;
    const QStringList options = m_currentQuestion.value(QStringLiteral("options")).toStringList();
    if (optionIndex < 0 || optionIndex >= options.size()) return false;
    if (m_currentQuestion.value(QStringLiteral("resolved")).toBool())
        return optionIndex == m_lastCorrectIndex;
    const bool correct = optionIndex == m_lastCorrectIndex;
    if (!m_review.answerSubmitted()) return commitAnswer(correct, optionIndex);
    const QVariantMap before = m_currentQuestion;
    if (correct) {
        m_currentQuestion[QStringLiteral("resolved")] = true;
        m_currentQuestion[QStringLiteral("correctPick")] = optionIndex;
    } else {
        QVariantList wrong = m_currentQuestion.value(QStringLiteral("wrongPicks")).toList();
        if (!wrong.contains(optionIndex)) wrong.append(optionIndex);
        m_currentQuestion[QStringLiteral("wrongPicks")] = wrong;
    }
    if (!persistSession()) { m_currentQuestion = before; return false; }
    emit currentQuestionChanged();
    return correct;
}

void WordController::revealRecall() {
    if (!reviewLike(m_sessionMode) || !m_currentQuestion.value(QStringLiteral("isRecall")).toBool() ||
        m_review.answerSubmitted()) return;
    const QVariantMap before = m_currentQuestion;
    m_currentQuestion[QStringLiteral("answerRevealed")] = true;
    if (!persistSession()) { m_currentQuestion = before; return; }
    emit currentQuestionChanged();
}

bool WordController::rateRecall(int rating) {
    if (!reviewLike(m_sessionMode) || !m_currentQuestion.value(QStringLiteral("isRecall")).toBool() ||
        !m_currentQuestion.value(QStringLiteral("answerRevealed")).toBool() || m_review.answerSubmitted())
        return false;
    return commitAnswer(rating <= 0, -1);
}

bool WordController::rateAnki(int rating) {
    if (m_sessionMode != ModeReview || m_review.answerSubmitted() || rating < 1 || rating > 4 ||
        !m_currentQuestion.value(QStringLiteral("answerRevealed")).toBool())
        return false;
    const int id = m_review.currentWordId();
    if (id <= 0 || m_dict.isExcluded(id)) return false;
    flushTime();

    const MemoryRating mr = static_cast<MemoryRating>(rating);
    const bool correct = (mr != MemoryRating::Again);
    const qint64 now = nowSecs();
    WordState state = m_user.wordState(m_dict.currentDictId(), id);
    const bool newlyLearned = (state.status == 0 && state.phase == 0);
    const int phaseBefore = state.phase;
    const ReviewSession before = m_review;
    const QVariantMap questionBefore = m_currentQuestion;

    const bool counted = m_review.currentIsCounted();
    const bool assisted = m_currentQuestion.value(QStringLiteral("assisted")).toBool();
    const bool independent = counted && !assisted;
    const bool enToCn = m_review.askEnToCn();
    ReviewSession::applyAnkiRating(state, mr, now, assisted, counted);
    if (independent) {
        if (enToCn) ++state.enToCnReviews;
        else ++state.cnToEnReviews;
    }

    m_review.submitAnswer(correct);
    m_review.advanceAnki(state.phase == 1 || state.phase == 3, state.dueAt);

    ReviewRecord record;
    record.id = m_currentQuestion.value(QStringLiteral("eventId")).toString();
    record.kind = !counted ? QStringLiteral("retry") :
        (newlyLearned ? QStringLiteral("study") : QStringLiteral("recall"));
    record.direction = enToCn ? 1 : 0;
    record.rating = rating;
    record.phaseBefore = phaseBefore;
    record.correct = correct;
    record.counted = counted;
    record.assisted = assisted;
    record.reviewedAt = now;
    record.durationMs = m_itemDurationMs;

    // 队列已经前进，事务里的断点不能再携带上一题的答案。
    m_currentQuestion.clear();
    if (!m_user.saveProgress(m_dict.currentDictId(), state, record, snapshot(), newlyLearned, independent && !newlyLearned)) {
        m_review = before;
        m_currentQuestion = questionBefore;
        setMessage(QStringLiteral("无法保存学习进度"), true);
        return false;
    }
    if (newlyLearned) {
        const QVector<int> learned = m_user.learnedIds(m_dict.currentDictId());
        m_dict.setLearnedWords(QSet<int>(learned.constBegin(), learned.constEnd()));
    }
    emit statsChanged();
    continueReview();
    return true;
}

void WordController::advanceReview() {
    if (!reviewLike(m_sessionMode) || !m_review.answerSubmitted() ||
        !m_currentQuestion.value(QStringLiteral("resolved")).toBool()) return;
    flushTime();
    const ReviewSession before = m_review;
    const QVariantMap questionBefore = m_currentQuestion;
    m_review.advance(nowSecs());
    m_currentQuestion.clear();
    if (!persistSession()) { m_review = before; m_currentQuestion = questionBefore; return; }
    continueReview();
}

void WordController::continueReview() {
    refreshReviewQuestion();
    if (isActiveSession()) persistSession();
}

void WordController::finishReview() {
    const int mode = m_sessionMode;
    flushTime();
    if (!m_user.clearSession(mode)) {
        setMessage(QStringLiteral("无法保存学习进度"), true);
        return;
    }
    const bool study = mode == ModeConsolidate;
    const int total = study ? m_studyTotalForSummary : m_review.totalCount();
    const int correct = m_review.correctCount();
    const int wrong = m_review.wrongCount();
    m_currentCard.clear();
    m_currentQuestion.clear();
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    if (total == 0) {
        setSessionMode(ModeIdle);
    } else {
        const QString title = mode == ModeRandomReview ? QStringLiteral("自由练习完成") :
            (dueCount() == 0 && newRemainingCount() == 0 && nextLearningText().isEmpty()
                ? QStringLiteral("今日全部完成") : QStringLiteral("本次学习完成"));
        m_currentSummary = {
            {QStringLiteral("kind"), study ? QStringLiteral("study") : QStringLiteral("review")},
            {QStringLiteral("isPractice"), mode == ModeRandomReview},
            {QStringLiteral("title"), title}, {QStringLiteral("total"), total},
            {QStringLiteral("correct"), correct}, {QStringLiteral("wrong"), wrong},
            {QStringLiteral("accuracy"), total > 0 ? double(correct) / total : 0.0},
            {QStringLiteral("due"), dueCount()}
        };
        setSessionMode(ModeSummary);
    }
    emit currentCardChanged();
    emit currentQuestionChanged();
    emit currentSummaryChanged();
    emit unfinishedChanged();
    emit statsChanged();
}

SessionSnapshot WordController::snapshot() const {
    SessionSnapshot out;
    if (!isActiveSession()) return out;
    out.mode = m_sessionMode;
    out.slot = SessionSnapshot::slotForMode(m_sessionMode);
    out.dictId = m_dict.currentDictId();
    out.updatedAt = nowSecs();
    if (m_sessionMode == ModeStudy) {
        out.queueJson = m_study.toJson();
    } else {
        QJsonObject root = m_review.toObject();
        root[QStringLiteral("question")] = QJsonObject::fromVariantMap(m_currentQuestion);
        root[QStringLiteral("studyTotal")] = m_studyTotalForSummary;
        out.queueJson = QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }
    return out;
}

bool WordController::persistSession() {
    if (!isActiveSession()) return true;
    if (m_user.saveSession(snapshot())) return true;
    setMessage(QStringLiteral("无法保存学习进度"), true);
    return false;
}

void WordController::resumeSession(const QString& action) {
    if (!canStart()) { if (!m_lastMessage.isEmpty()) emit userMessage(m_lastMessage); return; }
    const int slot = action == QStringLiteral("study") ? ModeStudy :
        action == QStringLiteral("practice") ? ModeRandomReview : 0;
    if (!action.isEmpty() && slot == 0) return;
    const SessionSnapshot saved = m_user.loadSession(slot);
    if (!saved.hasUnfinished()) return;
    if (!openDict(saved.dictId)) {
        setMessage(QStringLiteral("无法打开未完成学习的词库"), true);
        return;
    }
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    m_currentCard.clear();
    m_currentQuestion.clear();
    const int previousMode = m_sessionMode;
    if (saved.mode == ModeStudy) {
        if (!m_study.fromJson(saved.queueJson)) { discardBrokenSession(saved.slot); return; }
        for (int id : m_dict.excludedIds()) m_study.removeWord(id);
        setSessionMode(ModeStudy, false);
        refreshStudyCard();
    } else if (reviewLike(saved.mode)) {
        if (!m_review.fromJson(saved.queueJson)) { discardBrokenSession(saved.slot); return; }
        const QJsonObject root = QJsonDocument::fromJson(saved.queueJson.toUtf8()).object();
        m_studyTotalForSummary = root.value(QStringLiteral("studyTotal")).toInt(m_review.totalCount());
        m_review.prune(m_dict.excludedIds(), m_dict.learnedIds(),
                       saved.mode == ModeReview ? newRemainingCount() : -1);
        const qint64 wait = m_review.nextReadyAt() - nowSecs();
        if (wait > 0) {
            m_hasUnfinished = true;
            emit dictChanged();
            emit statsChanged();
            setMessage(QStringLiteral("请在%1分钟后继续复习").arg((wait + 59) / 60), true);
            return;
        }
        setSessionMode(saved.mode, false);
        QVariantMap question = root.value(QStringLiteral("question")).toObject().toVariantMap();
        const bool ready = m_review.prepareCurrent(nowSecs());
        const bool safe = ready && questionSafe(question, m_review.currentWordId(), m_user.excludedWords());
        if (safe) {
            m_currentQuestion = question;
            if (!question.contains(QStringLiteral("example")))
                m_currentQuestion[QStringLiteral("example")] = m_dict.wordById(m_review.currentWordId()).bilingualExample();
            m_currentQuestion[QStringLiteral("index")] = m_review.displayIndex();
            m_currentQuestion[QStringLiteral("total")] = m_review.totalCount();
            m_lastCorrectIndex = question.value(QStringLiteral("answerIndex"), -1).toInt();
            m_currentQuestion[QStringLiteral("remaining")] = m_review.remainingCount();
            if (!m_review.answerSubmitted() && question.value(QStringLiteral("isRecall")).toBool()) {
                const bool assisted = question.value(QStringLiteral("answerRevealed")).toBool() ||
                                      question.value(QStringLiteral("assisted")).toBool();
                m_currentQuestion[QStringLiteral("assisted")] = assisted;
                m_currentQuestion[QStringLiteral("answerRevealed")] = false;
                if (saved.mode == ModeReview) {
                    const auto state = m_user.wordState(saved.dictId, m_review.currentWordId());
                    m_currentQuestion[QStringLiteral("intervalPreviews")] =
                        ReviewSession::previewAnkiIntervals(state, nowSecs(), assisted);
                }
            }
            resetItemTimer();
            emit currentQuestionChanged();
        } else {
            m_currentQuestion = question;
            refreshReviewQuestion();
        }
    } else {
        discardBrokenSession(saved.slot);
        return;
    }
    if (isActiveSession()) persistSession();
    if (m_sessionMode != previousMode) emit sessionModeChanged();
    emit dictChanged();
    emit statsChanged();
    emit unfinishedChanged();
}

void WordController::discardBrokenSession(int slot) {
    const bool cleared = m_user.clearSession(slot);
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    if (!cleared) setMessage(QStringLiteral("无法保存学习进度"), true);
    m_currentCard.clear();
    m_currentQuestion.clear();
    setSessionMode(ModeIdle);
    emit currentCardChanged();
    emit currentQuestionChanged();
    emit unfinishedChanged();
    emit statsChanged();
}

void WordController::discardSession() {
    const int slot = isActiveSession() ? m_sessionMode : m_user.loadSession().slot;
    if (slot == 0) return;
    if (!m_user.clearSession(slot)) { setMessage(QStringLiteral("无法保存学习进度"), true); return; }
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    m_currentQuestion.clear();
    m_currentCard.clear();
    setSessionMode(ModeIdle);
    emit unfinishedChanged();
}

void WordController::saveState() {
    flushTime();
    persistSession();
}
void WordController::goHome() {
    if (isActiveSession() && !persistSession()) return;
    m_hasUnfinished = m_user.loadSession().hasUnfinished();
    m_currentCard.clear();
    m_currentQuestion.clear();
    emit unfinishedChanged();
    emit statsChanged();
    setSessionMode(ModeIdle);
    emit currentCardChanged();
    emit currentQuestionChanged();
}

void WordController::cutCurrentWord() {
    const int id = m_sessionMode == ModeStudy ? m_study.currentWordId() :
        (reviewLike(m_sessionMode) ? m_review.currentWordId() : -1);
    if (id > 0) cutWord(id);
}

void WordController::cutWord(int wordId) {
    const WordEntry entry = m_dict.wordById(wordId);
    if (!entry.isValid() || m_dict.isExcluded(wordId)) return;
    flushTime();
    const StudySession studyBefore = m_study;
    const ReviewSession reviewBefore = m_review;
    const QVariantMap questionBefore = m_currentQuestion;
    const QSet<QString> oldExclusions = m_user.excludedWords();
    QSet<QString> exclusions = oldExclusions;
    const QString key = DictDatabase::wordKey(entry.word);
    exclusions.insert(key);
    m_dict.setExcludedWords(exclusions);

    SessionSnapshot saved;
    if (isActiveSession()) {
        if (m_sessionMode == ModeStudy) {
            for (int id : m_dict.excludedIds()) m_study.removeWord(id);
        } else {
            m_review.prune(m_dict.excludedIds());
            if (!questionSafe(m_currentQuestion, m_review.currentWordId(), exclusions))
                m_currentQuestion.clear();
            else {
                m_currentQuestion[QStringLiteral("index")] = m_review.displayIndex();
                m_currentQuestion[QStringLiteral("total")] = m_review.totalCount();
                m_currentQuestion[QStringLiteral("remaining")] = m_review.remainingCount();
            }
        }
        saved = snapshot();
    } else {
        saved = m_user.loadSession();
        if (saved.hasUnfinished()) {
            QSet<int> ids;
            if (saved.dictId == m_dict.currentDictId()) {
                ids = m_dict.excludedIds();
            } else {
                DictDatabase pending;
                pending.scan(m_dictsDir);
                if (pending.open(saved.dictId)) {
                    pending.setExcludedWords(exclusions);
                    ids = pending.excludedIds();
                }
            }
            if (saved.mode == ModeStudy) {
                StudySession pending;
                if (pending.fromJson(saved.queueJson)) {
                    for (int id : ids) pending.removeWord(id);
                    saved.queueJson = pending.toJson();
                    if (pending.isFinished() && pending.totalNew() == 0) saved.mode = ModeIdle;
                }
            } else if (reviewLike(saved.mode)) {
                ReviewSession pending;
                const QJsonObject metadata = QJsonDocument::fromJson(saved.queueJson.toUtf8()).object();
                if (pending.fromJson(saved.queueJson)) {
                    pending.prune(ids);
                    QJsonObject root = pending.toObject();
                    root[QStringLiteral("studyTotal")] = metadata.value(QStringLiteral("studyTotal"));
                    QVariantMap question = metadata.value(QStringLiteral("question")).toObject().toVariantMap();
                    if (!questionSafe(question, pending.currentWordId(), exclusions)) question.clear();
                    else {
                        question[QStringLiteral("index")] = pending.displayIndex();
                        question[QStringLiteral("total")] = pending.totalCount();
                    }
                    root[QStringLiteral("question")] = QJsonObject::fromVariantMap(question);
                    saved.queueJson = QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
                    if (pending.isFinished()) saved.mode = ModeIdle;
                }
            }
        }
    }
    WordState state = m_user.wordState(m_dict.currentDictId(), wordId);
    state.status = 2;
    state.phase = 2;
    state.cutAt = nowSecs();
    state.dueAt = 0;
    state.errorFlag = 0;
    state.pendingRepeat = 0;
    ReviewRecord record;
    record.id = newId();
    record.kind = QStringLiteral("cut");
    record.correct = true;
    record.reviewedAt = state.cutAt;
    record.durationMs = m_itemDurationMs;
    if (!m_user.excludeWord(key, m_dict.currentDictId(), state, record, saved, m_dict.excludedIds())) {
        m_study = studyBefore;
        m_review = reviewBefore;
        m_currentQuestion = questionBefore;
        m_dict.setExcludedWords(oldExclusions);
        setMessage(QStringLiteral("无法保存学习进度"), true);
        return;
    }
    if (m_sessionMode == ModeStudy) {
        refreshStudyCard();
        persistSession();
    } else if (reviewLike(m_sessionMode)) {
        if (m_currentQuestion.isEmpty()) refreshReviewQuestion();
        else emit currentQuestionChanged();
        persistSession();
    } else {
        m_hasUnfinished = m_user.loadSession().hasUnfinished();
        emit unfinishedChanged();
    }
    emit statsChanged();
    emit dictChanged();
}

} // namespace word
