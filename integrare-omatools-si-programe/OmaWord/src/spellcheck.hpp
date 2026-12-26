#pragma once

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

class Hunspell;

namespace omaword {

enum class SpellIssueKind {
    Misspelled,
    Diacritic,
    DoubleSpace,
    RepeatedWord
};

struct SpellIssue {
    SpellIssueKind kind = SpellIssueKind::Misspelled;
    int start = 0;       // absolute position in document (or block-local in highlightBlock)
    int length = 0;
    QString original;
    QStringList suggestions;
    QString reasonRo;
    QString reasonEn;
};

class SpellChecker {
public:
    SpellChecker();
    ~SpellChecker();

    SpellChecker(const SpellChecker &) = delete;
    SpellChecker &operator=(const SpellChecker &) = delete;

    bool hasHunspellRo() const { return m_hunspellRo != nullptr; }
    bool hasHunspellEn() const { return m_hunspellEn != nullptr; }
    QString engineStatusRo() const;
    QString engineStatusEn() const;

    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool isEnabled() const { return m_enabled; }

    void addUserWord(const QString &word);
    bool isUserWord(const QString &word) const;
    QStringList userWords() const;

    QVector<SpellIssue> checkText(const QString &text, bool assumeRomanian = true) const;
    QStringList suggestionsForWord(const QString &word, bool assumeRomanian = true) const;
    bool looksRomanian(const QString &text) const;

    static const QHash<QString, QString> &roDiacriticsMap();
    static const QHash<QString, QString> &commonTyposMap();

private:
    void loadHunspellDictionaries();
    void loadUserDictionary();
    void saveUserDictionary() const;
    QString userDictPath() const;
    static QString preserveCase(const QString &source, const QString &target);

    Hunspell *m_hunspellRo = nullptr;
    Hunspell *m_hunspellEn = nullptr;
    QSet<QString> m_userWords;
    bool m_enabled = true;
};

class SpellHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit SpellHighlighter(QTextDocument *parent, SpellChecker *checker);

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }
    int lastIssueCount() const { return m_lastIssueCount; }
    void setRomanianMode(bool isRo);
    bool isRomanianMode() const { return m_romanianMode; }
    int countAllIssues(const QTextDocument *doc) const;

protected:
    void highlightBlock(const QString &text) override;

private:
    SpellChecker *m_checker = nullptr;
    bool m_enabled = true;
    bool m_romanianMode = true;
    int m_lastIssueCount = 0;
    QTextCharFormat m_errorFmt;
    QTextCharFormat m_diacriticFmt;
    QTextCharFormat m_spacingFmt;
};

} // namespace omaword
