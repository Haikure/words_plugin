#include "DictDatabase.h"

#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace word {
namespace {
QString normalizeText(QString text) {
    return text.replace(QStringLiteral("\\n"), QStringLiteral("\n"));
}

QString meaningKey(QString text) {
    static const QRegularExpression punctuation(QStringLiteral("[^\\p{L}\\p{N}]"));
    return text.toCaseFolded().remove(punctuation);
}

QSet<QString> senseKeys(const QString& text) {
    static const QRegularExpression tags(QStringLiteral("\\[[^\\]]*\\]"));
    static const QRegularExpression pos(QStringLiteral(
        "^\\s*(?:(?:n|v|vt|vi|a|adj|ad|adv|pron|prep|conj|num|int|interj|aux)\\.?\\s*)+(?=[^a-z])"));
    static const QRegularExpression separators(QStringLiteral("[,，;；\\n]"));
    QSet<QString> out;
    QString cleaned = normalizeText(text);
    cleaned.remove(tags);
    const QStringList lines = cleaned.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (QString line : lines) {
        line.remove(pos);
        for (const QString& piece : line.split(separators, Qt::SkipEmptyParts)) {
            const QString key = meaningKey(piece);
            if (!key.isEmpty()) out.insert(key);
        }
    }
    return out;
}

QString primaryPos(QString pos, const QString& translation) {
    static const QRegularExpression prefix(QStringLiteral("^([a-z]+)"));
    if (pos.isEmpty()) pos = translation;
    const auto match = prefix.match(pos.toLower().trimmed());
    QString value = match.hasMatch() ? match.captured(1) : QString();
    if (value == QStringLiteral("vt") || value == QStringLiteral("vi")) value = QStringLiteral("v");
    if (value == QStringLiteral("a")) value = QStringLiteral("adj");
    if (value == QStringLiteral("ad")) value = QStringLiteral("adv");
    return value;
}

bool overlaps(const QSet<QString>& a, const QSet<QString>& b) {
    for (const QString& sense : a)
        if (b.contains(sense)) return true;
    return false;
}

QString formatExchange(const QString& exchange) {
    struct Label { QChar code; const char* text; };
    static const Label labels[] = {
        {'p', "过去式"}, {'d', "过去分词"}, {'i', "现在分词"},
        {'3', "三单"}, {'r', "比较级"}, {'t', "最高级"}, {'s', "复数"}
    };
    QStringList out;
    for (const QString& token : exchange.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        const int colon = token.indexOf(QLatin1Char(':'));
        if (colon <= 0 || token.mid(colon + 1).trimmed().isEmpty()) continue;
        for (const Label& label : labels) {
            if (token.at(0) == label.code) {
                out.append(QString::fromUtf8(label.text) + QStringLiteral(": ") + token.mid(colon + 1).trimmed());
                break;
            }
        }
    }
    return out.join(QStringLiteral("   "));
}
}

QString DictDatabase::wordKey(const QString& text) {
    return text.normalized(QString::NormalizationForm_KC).simplified().toCaseFolded();
}

QStringList WordEntry::bilingualExample() const {
    // 词组库在 definition 中存放英中对照句，普通词库的英文释义不作为例句。
    if (definition.isEmpty()) return {};
    const auto lines = normalizeText(definition).trimmed().split(QLatin1Char('\n'));
    static const QRegularExpression english(QStringLiteral("^[A-Za-z].*[.!?]$"));
    static const QRegularExpression chinese(QStringLiteral("[\\p{Han}].*[。！？]$"));
    if (lines.size() != 2 || !lines[0].trimmed().contains(english) || !lines[1].trimmed().contains(chinese))
        return {};
    return {lines[0].trimmed(), lines[1].trimmed()};
}

QVariantMap WordEntry::toVariantMap() const {
    return {{QStringLiteral("id"), id}, {QStringLiteral("word"), word},
        {QStringLiteral("example"), bilingualExample()},
        {QStringLiteral("phonetic"), phonetic}, {QStringLiteral("definition"), normalizeText(definition)},
        {QStringLiteral("translation"), normalizeText(translation)}, {QStringLiteral("pos"), pos},
        {QStringLiteral("tag"), tag}, {QStringLiteral("exchange"), formatExchange(exchange)}};
}

int DictDatabase::scan(const QString& dictsDir) {
    m_dictsDir = dictsDir;
    m_dicts.clear();
    const QDir dir(dictsDir);
    for (const QString& file : dir.entryList({QStringLiteral("*.db")}, QDir::Files, QDir::Name)) {
        Sqlite probe;
        if (!probe.open(dir.absoluteFilePath(file), true)) continue;
        DictInfo info;
        info.fileName = file;
        info.dictId = QFileInfo(file).completeBaseName();
        Stmt meta = probe.prepare(QStringLiteral("SELECT key,value FROM dict_meta"));
        while (meta.step()) {
            const QString key = meta.columnText(0);
            const QString value = meta.columnText(1);
            if (key == QStringLiteral("name")) info.name = value;
            else if (key == QStringLiteral("description")) info.description = value;
            else if (key == QStringLiteral("version")) info.version = value;
            else if (key == QStringLiteral("word_count")) info.wordCount = value.toInt();
        }
        if (info.name.isEmpty()) info.name = info.dictId;
        if (info.wordCount <= 0) {
            Stmt count = probe.prepare(QStringLiteral("SELECT count(*) FROM words"));
            if (count.step()) info.wordCount = count.columnInt(0);
        }
        m_dicts.append(info);
    }
    return m_dicts.size();
}

void DictDatabase::swap(DictDatabase& other) noexcept {
    m_db.swap(other.m_db);
    qSwap(m_dictsDir, other.m_dictsDir);
    qSwap(m_dicts, other.m_dicts);
    qSwap(m_current, other.m_current);
    qSwap(m_allIds, other.m_allIds);
    qSwap(m_candidates, other.m_candidates);
    qSwap(m_excludedWords, other.m_excludedWords);
    qSwap(m_excludedIds, other.m_excludedIds);
    qSwap(m_learnedIds, other.m_learnedIds);
}

bool DictDatabase::open(const QString& dictId) {
    for (const DictInfo& info : m_dicts) {
        if (info.dictId != dictId) continue;
        if (!m_db.open(QDir(m_dictsDir).absoluteFilePath(info.fileName), true)) return false;
        m_current = info;
        m_learnedIds.clear();
        m_allIds.clear();
        Stmt ids = m_db.prepare(QStringLiteral(
            "SELECT id FROM words ORDER BY CASE WHEN frq>0 THEN 0 ELSE 1 END,frq,id"));
        while (ids.step()) m_allIds.append(ids.columnInt(0));
        loadCandidates();
        setExcludedWords(m_excludedWords);
        return true;
    }
    return false;
}

WordEntry DictDatabase::wordById(int id) {
    WordEntry out;
    Stmt stmt = m_db.prepare(QStringLiteral(
        "SELECT id,word,phonetic,definition,translation,pos,tag,frq,exchange FROM words WHERE id=?"));
    stmt.bind(1, id);
    if (!stmt.step()) return out;
    out.id = stmt.columnInt(0);
    out.word = stmt.columnText(1);
    out.phonetic = stmt.columnText(2);
    out.definition = stmt.columnText(3);
    out.translation = stmt.columnText(4);
    out.pos = stmt.columnText(5);
    out.tag = stmt.columnText(6);
    out.frq = stmt.columnInt(7);
    out.exchange = stmt.columnText(8);
    return out;
}

void DictDatabase::setExcludedWords(const QSet<QString>& words) {
    m_excludedWords = words;
    m_excludedIds.clear();
    if (words.isEmpty() || !m_db.isOpen()) return;
    Stmt stmt = m_db.prepare(QStringLiteral("SELECT id,word FROM words"));
    while (stmt.step())
        if (words.contains(wordKey(stmt.columnText(1)))) m_excludedIds.insert(stmt.columnInt(0));
}

QVector<int> DictDatabase::allWordIdsByFreq() {
    QVector<int> out;
    out.reserve(m_allIds.size());
    for (int id : m_allIds)
        if (!m_excludedIds.contains(id)) out.append(id);
    return out;
}

void DictDatabase::loadCandidates() {
    // Bound memory use for custom dictionaries. The bundled books fit entirely.
    constexpr int cacheLimit = 8192;
    m_candidates.clear();
    Stmt stmt = m_db.prepare(QStringLiteral("SELECT id,word,translation,pos,frq FROM words"));
    int seen = 0;
    while (stmt.step()) {
        ++seen;
        const int slot = seen <= cacheLimit ? seen - 1 : int(QRandomGenerator::global()->bounded(seen));
        if (slot >= cacheLimit) continue;
        Candidate candidate;
        candidate.id = stmt.columnInt(0);
        candidate.word = stmt.columnText(1).trimmed();
        candidate.translation = normalizeText(stmt.columnText(2)).trimmed();
        candidate.pos = primaryPos(stmt.columnText(3), candidate.translation);
        candidate.frq = stmt.columnInt(4);
        if (slot == m_candidates.size()) m_candidates.append(candidate);
        else m_candidates[slot] = candidate;
    }
    for (Candidate& candidate : m_candidates) {
        candidate.meaning = meaningKey(candidate.translation);
        candidate.senses = senseKeys(candidate.translation);
    }
}

QStringList DictDatabase::distractors(int count, int excludeId, bool enToCn, QStringList* wordKeys) {
    QStringList out;
    if (wordKeys) wordKeys->clear();
    if (count <= 0 || !m_db.isOpen() || isExcluded(excludeId)) return out;
    const WordEntry target = wordById(excludeId);
    if (!target.isValid()) return out;
    const QString targetWord = wordKey(target.word);
    const QString targetMeaning = meaningKey(normalizeText(target.translation));
    const QSet<QString> targetSenses = senseKeys(target.translation);
    const QString targetPos = primaryPos(target.pos, target.translation);
    struct Scored { int index; double score; };
    QVector<Scored> eligible;
    QSet<int> sampled;
    QSet<QString> unique;
    const int sampleSize = qMin(256, m_candidates.size());
    auto consider = [&](int index) {
        const Candidate& candidate = m_candidates[index];
        if (candidate.id == excludeId || isExcluded(candidate.id) ||
            candidate.word.isEmpty() || candidate.translation.isEmpty() ||
            wordKey(candidate.word) == targetWord || candidate.meaning == targetMeaning ||
            overlaps(candidate.senses, targetSenses)) return;
        const QString key = enToCn ? candidate.meaning : wordKey(candidate.word);
        if (unique.contains(key)) return;
        unique.insert(key);
        double score = QRandomGenerator::global()->generateDouble() * 5.0;
        if (!targetPos.isEmpty() && candidate.pos == targetPos) score += 30.0;
        if (m_learnedIds.contains(candidate.id)) score += 20.0;
        if (target.frq > 0 && candidate.frq > 0) {
            const double distance = std::abs(std::log(double(candidate.frq + 50) / (target.frq + 50)));
            score += qMax(0.0, 20.0 - distance * 5.0);
        }
        eligible.append({index, score});
    };
    while (sampled.size() < sampleSize) {
        const int index = int(QRandomGenerator::global()->bounded(m_candidates.size()));
        if (sampled.contains(index)) continue;
        sampled.insert(index);
        consider(index);
    }
    if (eligible.size() < count) {
        for (int i = 0; i < m_candidates.size() && eligible.size() < count; ++i)
            if (!sampled.contains(i)) consider(i);
    }
    const int selected = qMin(count, eligible.size());
    std::partial_sort(eligible.begin(), eligible.begin() + selected, eligible.end(),
        [](const Scored& a, const Scored& b) { return a.score > b.score; });
    for (int i = 0; i < selected; ++i) {
        const Candidate& candidate = m_candidates[eligible[i].index];
        out.append(enToCn ? candidate.translation : candidate.word);
        if (wordKeys) wordKeys->append(wordKey(candidate.word));
    }
    return out;
}

} // namespace word
