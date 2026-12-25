#pragma once

#include "DictDatabase.h"
#include "ReviewSession.h"
#include "StudySession.h"
#include "UserDatabase.h"

#include <QObject>
#include <QElapsedTimer>
#include <QMap>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace word {

class WordController : public QObject {
    Q_OBJECT
    Q_PROPERTY(int sessionMode READ sessionMode NOTIFY sessionModeChanged)
    Q_PROPERTY(QString currentDictName READ currentDictName NOTIFY dictChanged)
    Q_PROPERTY(int totalWords READ totalWords NOTIFY dictChanged)
    Q_PROPERTY(int learnedCount READ learnedCount NOTIFY statsChanged)
    Q_PROPERTY(int todayLearned READ todayLearned NOTIFY statsChanged)
    Q_PROPERTY(int todayReviewed READ todayReviewed NOTIFY statsChanged)
    Q_PROPERTY(int streakDays READ streakDays NOTIFY statsChanged)
    Q_PROPERTY(int dueCount READ dueCount NOTIFY statsChanged)
    Q_PROPERTY(int newRemainingCount READ newRemainingCount NOTIFY statsChanged)
    Q_PROPERTY(int learningCount READ learningCount NOTIFY statsChanged)
    Q_PROPERTY(QString nextLearningText READ nextLearningText NOTIFY statsChanged)
    Q_PROPERTY(int dueReviewCount READ dueReviewCount NOTIFY statsChanged)
    Q_PROPERTY(int forgetfulWordCount READ forgetfulWordCount NOTIFY statsChanged)
    Q_PROPERTY(int dailyNewLimit READ dailyNewLimit WRITE setDailyNewLimit NOTIFY dailyNewLimitChanged)
    Q_PROPERTY(int practiceCount READ practiceCount WRITE setPracticeCount NOTIFY practiceCountChanged)
    Q_PROPERTY(int wordOrderMode READ wordOrderMode WRITE setWordOrderMode NOTIFY wordOrderModeChanged)
    Q_PROPERTY(int reviewMode READ reviewMode WRITE setReviewMode NOTIFY reviewModeChanged)
    Q_PROPERTY(int reminderMinutes READ reminderMinutes WRITE setReminderMinutes NOTIFY reminderMinutesChanged)
    Q_PROPERTY(double todayStudySeconds READ todayStudySeconds NOTIFY statsChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY messageChanged)
    Q_PROPERTY(bool hasUnfinishedSession READ hasUnfinishedSession NOTIFY unfinishedChanged)
    Q_PROPERTY(bool hasUnfinishedStudy READ hasUnfinishedStudy NOTIFY unfinishedChanged)
    Q_PROPERTY(bool hasUnfinishedPractice READ hasUnfinishedPractice NOTIFY unfinishedChanged)
    Q_PROPERTY(QVariantMap currentCard READ currentCard NOTIFY currentCardChanged)
    Q_PROPERTY(QVariantMap currentQuestion READ currentQuestion NOTIFY currentQuestionChanged)
    Q_PROPERTY(QVariantMap currentSummary READ currentSummary NOTIFY currentSummaryChanged)

public:
    static WordController* instance();
    void setBaseDir(const QString& dir);

    int sessionMode() const { return m_sessionMode; }
    QString currentDictName() const { return m_dict.currentInfo().name; }
    int totalWords() const { return m_dict.totalWords(); }
    int learnedCount() const;
    int todayLearned() const;
    int todayReviewed() const;
    int streakDays() const;
    int dueCount() const;
    int newRemainingCount() const;
    int learningCount() const;
    QString nextLearningText() const;
    int dueReviewCount() const;
    int forgetfulWordCount() const;
    int dailyNewLimit() const { return m_dailyNewLimit; }
    int practiceCount() const { return m_practiceCount; }
    int wordOrderMode() const { return m_wordOrderMode; }
    int reviewMode() const { return m_reviewMode; }
    int reminderMinutes() const { return m_reminderMinutes; }
    double todayStudySeconds() const;
    QString lastMessage() const { return m_lastMessage; }
    bool hasUnfinishedSession() const { return m_hasUnfinished; }
    bool hasUnfinishedStudy() const;
    bool hasUnfinishedPractice() const;
    QVariantMap currentCard() const { return m_currentCard; }
    QVariantMap currentQuestion() const { return m_currentQuestion; }
    QVariantMap currentSummary() const { return m_currentSummary; }

    Q_INVOKABLE QVariantList dictList();
    Q_INVOKABLE bool selectDict(const QString& dictId);
    Q_INVOKABLE QVariantList forgetfulWordList();
    Q_INVOKABLE QVariantMap heatmapData(int weeks = 52);
    Q_INVOKABLE void setDailyNewLimit(int n);
    Q_INVOKABLE void setPracticeCount(int n);
    Q_INVOKABLE void setWordOrderMode(int mode);
    Q_INVOKABLE void setReviewMode(int mode);
    Q_INVOKABLE void setReminderMinutes(int minutes);
    Q_INVOKABLE void setPageActive(bool active);

    Q_INVOKABLE bool startStudy();
    Q_INVOKABLE bool startExtraStudy(int count);
    Q_INVOKABLE bool startPractice();
    Q_INVOKABLE void rateStudy(int rating);
    Q_INVOKABLE bool startReview();
    Q_INVOKABLE bool answerReview(int optionIndex);
    Q_INVOKABLE void revealRecall();
    Q_INVOKABLE bool rateRecall(int rating);
    Q_INVOKABLE bool rateAnki(int rating);
    Q_INVOKABLE int lastCorrectIndex() const { return m_lastCorrectIndex; }
    Q_INVOKABLE void advanceReview();
    Q_INVOKABLE void cutCurrentWord();
    Q_INVOKABLE void cutWord(int wordId);

    Q_INVOKABLE void resumeSession(const QString& action = QString());
    Q_INVOKABLE void discardSession();
    Q_INVOKABLE void saveState();
    Q_INVOKABLE void goHome();

signals:
    void sessionModeChanged();
    void dictChanged();
    void statsChanged();
    void dailyNewLimitChanged();
    void practiceCountChanged();
    void wordOrderModeChanged();
    void reviewModeChanged();
    void reminderMinutesChanged();
    void messageChanged();
    void userMessage(const QString& message);
    void unfinishedChanged();
    void currentCardChanged();
    void currentQuestionChanged();
    void currentSummaryChanged();

private:
    explicit WordController(QObject* parent = nullptr);
    bool isActiveSession() const;
    bool canStart();
    bool openDict(const QString& dictId);
    void setSessionMode(int mode, bool notify = true);
    int extraNewQuota() const;
    void setMessage(const QString& message, bool notify = false);
    void refreshStudyCard();
    void refreshReviewQuestion();
    void continueReview();
    void finishStudyEnterConsolidate();
    bool beginReview(const QVector<int>& words, int mode);
    void finishReview();
    void discardBrokenSession(int slot);
    bool persistSession();
    SessionSnapshot snapshot() const;
    bool commitAnswer(bool correct, int optionIndex);
    QVector<int> pickReviews(bool onlyDue);
    void resetItemTimer();
    void flushTime();
    void updateClock();
    void checkReminder(bool notify);

    static qint64 nowSecs();
    static QString today();

    QString m_baseDir;
    QString m_dictsDir;
    DictDatabase m_dict;
    UserDatabase m_user;
    StudySession m_study;
    ReviewSession m_review;

    int m_sessionMode = 0;
    int m_dailyNewLimit = 20;
    int m_practiceCount = 20;
    int m_wordOrderMode = 0; // 0=随机, 1=按词频
    int m_reviewMode = 0;
    int m_reminderMinutes = 0;
    int m_reminderPeriod = 0;
    int m_studyTotalForSummary = 0;
    bool m_hasUnfinished = false;
    bool m_pageActive = false;
    QString m_lastMessage;
    QElapsedTimer m_activityClock;
    QTimer m_activityTimer;
    QMap<QString, double> m_pendingSeconds;
    qint64 m_itemDurationMs = 0;
    QString m_clockDay;

    QVariantMap m_currentCard;
    QVariantMap m_currentQuestion;
    QVariantMap m_currentSummary;
    int m_lastCorrectIndex = -1;
};

} // namespace word
