#pragma once

#include "Sqlite.h"

#include <QString>
#include <QSet>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

namespace word {

struct WordEntry {
    int id = 0;
    QString word;
    QString phonetic;
    QString definition;
    QString translation;
    QString pos;
    QString tag;
    int frq = 0;
    QString exchange;

    bool isValid() const { return id > 0; }
    QStringList bilingualExample() const;
    QVariantMap toVariantMap() const;
};

struct DictInfo {
    QString dictId;
    QString fileName;
    QString name;
    QString description;
    QString version;
    int wordCount = 0;
};

class DictDatabase {
public:
    int scan(const QString& dictsDir);
    const QVector<DictInfo>& dicts() const { return m_dicts; }
    bool open(const QString& dictId);
    void swap(DictDatabase& other) noexcept;
    bool isOpen() const { return m_db.isOpen(); }
    const DictInfo& currentInfo() const { return m_current; }
    QString currentDictId() const { return m_current.dictId; }
    int totalWords() const { return m_current.wordCount; }

    WordEntry wordById(int id);
    QVector<int> allWordIdsByFreq();
    QStringList distractors(int count, int excludeId, bool enToCn, QStringList* wordKeys = nullptr);
    QStringList randomTranslations(int count, int excludeId) { return distractors(count, excludeId, true); }
    QStringList randomWords(int count, int excludeId) { return distractors(count, excludeId, false); }

    static QString wordKey(const QString& text);
    void setExcludedWords(const QSet<QString>& words);
    void setLearnedWords(const QSet<int>& ids) { m_learnedIds = ids; }
    const QSet<int>& learnedIds() const { return m_learnedIds; }
    const QSet<int>& excludedIds() const { return m_excludedIds; }
    bool isExcluded(int id) const { return m_excludedIds.contains(id); }

private:
    struct Candidate {
        int id = 0;
        QString word;
        QString translation;
        QString pos;
        QString meaning;
        QSet<QString> senses;
        int frq = 0;
    };

    void loadCandidates();
    QString m_dictsDir;
    QVector<DictInfo> m_dicts;
    DictInfo m_current;
    Sqlite m_db;
    QVector<int> m_allIds;
    QVector<Candidate> m_candidates;
    QSet<QString> m_excludedWords;
    QSet<int> m_excludedIds;
    QSet<int> m_learnedIds;
};

} // namespace word
