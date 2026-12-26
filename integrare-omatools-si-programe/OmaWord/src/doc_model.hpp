#pragma once

#include <QColor>
#include <QString>
#include <QTextCursor>
#include <QTextDocument>
#include <QVector>

namespace omaword {

enum class PaperTheme {
    Light,
    DarkStudio
};

enum class ParagraphStyle {
    Normal = 0,
    Heading1 = 1,
    Heading2 = 2,
    Heading3 = 3,
    Quote = 4,
    Code = 5
};

struct DocumentMeta {
    QString title;
    QString author;
    QString headerText;
    QString footerText;
    bool showPageNumbers = true;
    bool showHeader = false;
    bool showFooter = false;
    double marginMmTop = 22.0;
    double marginMmBottom = 22.0;
    double marginMmLeft = 22.0;
    double marginMmRight = 22.0;
};

struct OutlineEntry {
    int level = 1; // 1..3
    QString text;
    int blockNumber = 0;
    int position = 0;
};

struct DocumentStats {
    int words = 0;
    int characters = 0;
    int charsNoSpaces = 0;
    int paragraphs = 0;
    int pages = 1;
    int readingMinutes = 1;
};

QVector<OutlineEntry> extractOutline(const QTextDocument *doc);
DocumentStats computeStats(const QTextDocument *doc);
void applyParagraphStyle(QTextCursor &cursor, ParagraphStyle style, PaperTheme paperTheme);
ParagraphStyle detectParagraphStyle(const QTextCursor &cursor);
QString expandHeaderFooter(const QString &tpl, int page, int totalPages, const QString &docTitle = {});
QString formatPageNumberLabel(int page, int totalPages);
QColor paperBackgroundColor(PaperTheme theme);
QColor paperTextColor(PaperTheme theme);
QColor paperMutedColor(PaperTheme theme);
QColor paperBorderColor(PaperTheme theme);
void rethemeDocumentColors(QTextDocument *doc, PaperTheme fromTheme, PaperTheme toTheme);

} // namespace omaword
