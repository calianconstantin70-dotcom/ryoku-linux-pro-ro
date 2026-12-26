#pragma once

#include "doc_model.hpp"

#include <QString>
#include <QTextDocument>

namespace omaword {

enum class DocFormat {
    Unknown,
    PlainText,
    Markdown,
    Html,
    Docx,
    Odt,
    Pdf
};

DocFormat detectFormatFromPath(const QString &path);
QString fileOpenFilter();
QString fileSaveFilter();

struct IoResult {
    bool ok = false;
    QString errorMessage;
};

IoResult loadDocumentFromFile(const QString &path, QTextDocument *doc, DocumentMeta &meta, PaperTheme paperTheme = PaperTheme::Light);
IoResult saveDocumentToFile(const QString &path, const QTextDocument *doc, const DocumentMeta &meta);
IoResult exportDocumentToPdf(const QString &path, const QTextDocument *doc, const DocumentMeta &meta);

// Native OOXML (.docx) helpers (exposed for unit testing)
IoResult saveDocxNative(const QString &path, const QTextDocument *doc, const DocumentMeta &meta);
IoResult loadDocxNative(const QString &path, QTextDocument *doc, DocumentMeta &meta, PaperTheme paperTheme = PaperTheme::Light);

// HTML with embedded header/footer metadata helpers
QString serializeDocumentToRichHtml(const QTextDocument *doc, const DocumentMeta &meta);
void parseRichHtmlMeta(const QString &html, DocumentMeta &meta);

} // namespace omaword
