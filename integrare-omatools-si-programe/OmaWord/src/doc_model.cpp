#include "doc_model.hpp"
#include "i18n.hpp"

#include <QDate>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextFragment>
#include <cmath>

namespace omaword {

QColor paperBackgroundColor(PaperTheme theme) {
    return theme == PaperTheme::Light ? QColor(QStringLiteral("#FFFFFF")) : QColor(QStringLiteral("#141922"));
}

QColor paperTextColor(PaperTheme theme) {
    return theme == PaperTheme::Light ? QColor(QStringLiteral("#1A202C")) : QColor(QStringLiteral("#E6ECF5"));
}

QColor paperMutedColor(PaperTheme theme) {
    return theme == PaperTheme::Light ? QColor(QStringLiteral("#64748B")) : QColor(QStringLiteral("#8B97A8"));
}

QColor paperBorderColor(PaperTheme theme) {
    return theme == PaperTheme::Light ? QColor(QStringLiteral("#CBD5E1")) : QColor(QStringLiteral("#222B38"));
}

QVector<OutlineEntry> extractOutline(const QTextDocument *doc) {
    QVector<OutlineEntry> out;
    if (!doc)
        return out;

    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const QString text = b.text().trimmed();
        if (text.isEmpty())
            continue;
        const int lvl = b.blockFormat().headingLevel();
        if (lvl >= 1 && lvl <= 3) {
            out.push_back(OutlineEntry{lvl, text, b.blockNumber(), b.position()});
        }
    }
    return out;
}

DocumentStats computeStats(const QTextDocument *doc) {
    DocumentStats s;
    if (!doc)
        return s;

    const QString plain = doc->toPlainText();
    s.characters = plain.size();
    for (QChar ch : plain) {
        if (!ch.isSpace())
            ++s.charsNoSpaces;
    }

    static const QRegularExpression wordRe(QStringLiteral(R"([\p{L}\p{N}]+(?:['’\-][\p{L}\p{N}]+)*)"));
    auto it = wordRe.globalMatch(plain);
    while (it.hasNext()) {
        it.next();
        ++s.words;
    }

    int paras = 0;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        if (!b.text().trimmed().isEmpty())
            ++paras;
    }
    s.paragraphs = paras;

    const int docPages = doc->pageCount();
    if (docPages > 1) {
        s.pages = docPages;
    } else {
        s.pages = std::max(1, static_cast<int>(std::ceil(std::max(1, s.words) / 300.0)));
    }

    s.readingMinutes = s.words == 0 ? 0 : std::max(1, static_cast<int>(std::ceil(s.words / 200.0)));
    return s;
}

void applyParagraphStyle(QTextCursor &cursor, ParagraphStyle style, PaperTheme paperTheme) {
    cursor.beginEditBlock();

    QTextBlockFormat bf;
    QTextCharFormat cf;
    const QColor fg = paperTextColor(paperTheme);
    const QColor muted = paperMutedColor(paperTheme);

    switch (style) {
    case ParagraphStyle::Heading1:
        bf.setHeadingLevel(1);
        bf.setTopMargin(16);
        bf.setBottomMargin(6);
        bf.setLineHeight(120, QTextBlockFormat::ProportionalHeight);
        bf.setLeftMargin(0);
        bf.setBackground(Qt::NoBrush);
        cf.setFontFamilies({QStringLiteral("Inter")});
        cf.setFontPointSize(22);
        cf.setFontWeight(QFont::Bold);
        cf.setFontItalic(false);
        cf.setForeground(paperTheme == PaperTheme::Light ? QColor(QStringLiteral("#0F172A")) : QColor(QStringLiteral("#F1F5F9")));
        break;
    case ParagraphStyle::Heading2:
        bf.setHeadingLevel(2);
        bf.setTopMargin(13);
        bf.setBottomMargin(5);
        bf.setLineHeight(122, QTextBlockFormat::ProportionalHeight);
        bf.setLeftMargin(0);
        bf.setBackground(Qt::NoBrush);
        cf.setFontFamilies({QStringLiteral("Inter")});
        cf.setFontPointSize(16);
        cf.setFontWeight(QFont::Bold);
        cf.setFontItalic(false);
        cf.setForeground(paperTheme == PaperTheme::Light ? QColor(QStringLiteral("#1E3A8A")) : QColor(QStringLiteral("#7FB0FF")));
        break;
    case ParagraphStyle::Heading3:
        bf.setHeadingLevel(3);
        bf.setTopMargin(10);
        bf.setBottomMargin(4);
        bf.setLineHeight(125, QTextBlockFormat::ProportionalHeight);
        bf.setLeftMargin(0);
        bf.setBackground(Qt::NoBrush);
        cf.setFontFamilies({QStringLiteral("Inter")});
        cf.setFontPointSize(13);
        cf.setFontWeight(QFont::DemiBold);
        cf.setFontItalic(false);
        cf.setForeground(fg);
        break;
    case ParagraphStyle::Quote:
        bf.setHeadingLevel(0);
        bf.setTopMargin(8);
        bf.setBottomMargin(8);
        bf.setLeftMargin(22);
        bf.setRightMargin(12);
        bf.setLineHeight(130, QTextBlockFormat::ProportionalHeight);
        bf.setBackground(paperTheme == PaperTheme::Light ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#1C2431")));
        cf.setFontFamilies({QStringLiteral("Inter")});
        cf.setFontPointSize(11);
        cf.setFontWeight(QFont::Normal);
        cf.setFontItalic(true);
        cf.setForeground(muted);
        break;
    case ParagraphStyle::Code:
        bf.setHeadingLevel(0);
        bf.setTopMargin(6);
        bf.setBottomMargin(6);
        bf.setLeftMargin(12);
        bf.setRightMargin(12);
        bf.setLineHeight(120, QTextBlockFormat::ProportionalHeight);
        bf.setBackground(paperTheme == PaperTheme::Light ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#0E131B")));
        cf.setFontFamilies({QStringLiteral("JetBrains Mono")});
        cf.setFontPointSize(10);
        cf.setFontWeight(QFont::Normal);
        cf.setFontItalic(false);
        cf.setForeground(paperTheme == PaperTheme::Light ? QColor(QStringLiteral("#0F172A")) : QColor(QStringLiteral("#93C5FD")));
        break;
    case ParagraphStyle::Normal:
    default:
        bf.setHeadingLevel(0);
        bf.setTopMargin(0);
        bf.setBottomMargin(6);
        bf.setLeftMargin(0);
        bf.setRightMargin(0);
        bf.setLineHeight(128, QTextBlockFormat::ProportionalHeight);
        bf.setBackground(Qt::NoBrush);
        cf.setFontFamilies({QStringLiteral("Inter")});
        cf.setFontPointSize(11);
        cf.setFontWeight(QFont::Normal);
        cf.setFontItalic(false);
        cf.setForeground(fg);
        break;
    }

    QTextCursor work = cursor;
    const int startPos = cursor.hasSelection() ? cursor.selectionStart() : cursor.block().position();
    const int endPos = cursor.hasSelection() ? cursor.selectionEnd() : (cursor.block().position() + cursor.block().length() - 1);

    QTextBlock b = cursor.document()->findBlock(startPos);
    const int endBlockNum = cursor.document()->findBlock(endPos).blockNumber();
    while (b.isValid() && b.blockNumber() <= endBlockNum) {
        work.setPosition(b.position());
        work.mergeBlockFormat(bf);
        work.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        work.mergeCharFormat(cf);
        work.setBlockCharFormat(cf);
        b = b.next();
    }

    cursor.setBlockCharFormat(cf);
    cursor.setCharFormat(cf);
    cursor.endEditBlock();
}

ParagraphStyle detectParagraphStyle(const QTextCursor &cursor) {
    const QTextBlockFormat bf = cursor.blockFormat();
    const int lvl = bf.headingLevel();
    if (lvl == 1) return ParagraphStyle::Heading1;
    if (lvl == 2) return ParagraphStyle::Heading2;
    if (lvl == 3) return ParagraphStyle::Heading3;
    const QString fam = cursor.charFormat().fontFamilies().toStringList().value(0).toLower();
    if (fam.contains(QStringLiteral("mono")) || fam.contains(QStringLiteral("courier")))
        return ParagraphStyle::Code;
    if (bf.leftMargin() >= 18.0 && cursor.charFormat().fontItalic())
        return ParagraphStyle::Quote;
    return ParagraphStyle::Normal;
}

QString formatPageNumberLabel(int page, int totalPages) {
    if (currentLang() == Lang::RO) {
        return QStringLiteral("Pagina %1 din %2").arg(page).arg(totalPages);
    }
    return QStringLiteral("Page %1 of %2").arg(page).arg(totalPages);
}

QString expandHeaderFooter(const QString &tpl, int page, int totalPages, const QString &docTitle) {
    QString out = tpl;
    out.replace(QStringLiteral("{page}"), QString::number(page));
    out.replace(QStringLiteral("{pages}"), QString::number(totalPages));
    out.replace(QStringLiteral("{date}"), QDate::currentDate().toString(QStringLiteral("dd.MM.yyyy")));
    out.replace(QStringLiteral("{title}"), docTitle);
    return out;
}

void rethemeDocumentColors(QTextDocument *doc, PaperTheme fromTheme, PaperTheme toTheme) {
    if (!doc || fromTheme == toTheme)
        return;

    const QColor oldText = paperTextColor(fromTheme);
    const QColor newText = paperTextColor(toTheme);
    const QColor oldH1 = (fromTheme == PaperTheme::Light) ? QColor(QStringLiteral("#0F172A")) : QColor(QStringLiteral("#F1F5F9"));
    const QColor newH1 = (toTheme == PaperTheme::Light) ? QColor(QStringLiteral("#0F172A")) : QColor(QStringLiteral("#F1F5F9"));
    const QColor oldH2 = (fromTheme == PaperTheme::Light) ? QColor(QStringLiteral("#1E3A8A")) : QColor(QStringLiteral("#7FB0FF"));
    const QColor newH2 = (toTheme == PaperTheme::Light) ? QColor(QStringLiteral("#1E3A8A")) : QColor(QStringLiteral("#7FB0FF"));
    const QColor oldMuted = paperMutedColor(fromTheme);
    const QColor newMuted = paperMutedColor(toTheme);
    const QColor oldQuoteBg = (fromTheme == PaperTheme::Light) ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#1C2431"));
    const QColor newQuoteBg = (toTheme == PaperTheme::Light) ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#1C2431"));
    const QColor oldCodeBg = (fromTheme == PaperTheme::Light) ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#0E131B"));
    const QColor newCodeBg = (toTheme == PaperTheme::Light) ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#0E131B"));

    QTextCursor c(doc);
    c.beginEditBlock();
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const QTextBlockFormat bf = b.blockFormat();
        if (bf.hasProperty(QTextFormat::BackgroundBrush)) {
            const QColor bg = bf.background().color();
            if (bg == oldQuoteBg) {
                QTextBlockFormat nbf = bf;
                nbf.setBackground(newQuoteBg);
                QTextCursor bc(b);
                bc.setBlockFormat(nbf);
            } else if (bg == oldCodeBg) {
                QTextBlockFormat nbf = bf;
                nbf.setBackground(newCodeBg);
                QTextCursor bc(b);
                bc.setBlockFormat(nbf);
            }
        }
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) continue;
            QTextCharFormat cf = frag.charFormat();
            const QColor fg = cf.foreground().color();
            QColor mapped;
            if (fg == oldText || fg == Qt::black) mapped = newText;
            else if (fg == oldH1) mapped = newH1;
            else if (fg == oldH2) mapped = newH2;
            else if (fg == oldMuted) mapped = newMuted;
            if (mapped.isValid()) {
                QTextCursor fc(doc);
                fc.setPosition(frag.position());
                fc.setPosition(frag.position() + frag.length(), QTextCursor::KeepAnchor);
                QTextCharFormat patch;
                patch.setForeground(mapped);
                fc.mergeCharFormat(patch);
            }
        }
    }
    c.endEditBlock();
}

} // namespace omaword
