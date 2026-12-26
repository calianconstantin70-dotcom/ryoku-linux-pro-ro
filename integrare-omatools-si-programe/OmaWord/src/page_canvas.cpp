#include "page_canvas.hpp"
#include "doc_io.hpp"
#include "i18n.hpp"

#include <QBuffer>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextImageFormat>
#include <QTextTable>
#include <QTextTableCell>
#include <QTextTableFormat>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace omaword {

PageCanvas::PageCanvas(SpellChecker *checker, QWidget *parent)
    : QTextEdit(parent), m_checker(checker) {
    setAcceptDrops(true);
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTabStopDistance(36.0);
    setAutoFormatting(QTextEdit::AutoNone);

    QFont baseFont(QStringLiteral("Inter"), 11);
    setFont(baseFont);
    document()->setDefaultFont(baseFont);
    document()->setDocumentMargin(44.0);

    m_highlighter = new SpellHighlighter(document(), m_checker);
    applyPaperStyleSheet();
}

void PageCanvas::applyPaperStyleSheet() {
    const QColor bg = paperBackgroundColor(m_paperTheme);
    const QColor fg = paperTextColor(m_paperTheme);
    const QString selBg = (m_paperTheme == PaperTheme::Light) ? QStringLiteral("#BFDBFE") : QStringLiteral("#2D4F82");
    const QString selFg = fg.name();

    setStyleSheet(QStringLiteral(
        "QTextEdit {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: none;"
        "  selection-background-color: %3;"
        "  selection-color: %4;"
        "}")
        .arg(bg.name(), fg.name(), selBg, selFg));
}

void PageCanvas::setPaperTheme(PaperTheme theme) {
    if (m_paperTheme == theme) return;
    const PaperTheme old = m_paperTheme;
    m_paperTheme = theme;
    applyPaperStyleSheet();
    rethemeDocumentColors(document(), old, theme);
}

void PageCanvas::setZoomPercent(int percent) {
    const int clamped = std::clamp(percent, 50, 250);
    if (clamped == m_zoomPercent) return;
    const int delta = clamped - m_zoomPercent;
    m_zoomPercent = clamped;
    const double factor = 1.0 + (delta / 100.0);
    Q_UNUSED(factor);
    document()->setDocumentMargin(44.0 * (clamped / 100.0));
}

void PageCanvas::setDocumentMeta(const DocumentMeta &meta) {
    m_meta = meta;
}

int PageCanvas::contentWidthPx() const {
    return std::max(200, static_cast<int>(m_basePageWidth - 2.0 * 44.0));
}

void PageCanvas::insertImageFromPath(const QString &path, int widthPx, int heightPx) {
    QImage img(path);
    if (img.isNull()) return;

    // Embed as base64 PNG/JPEG so HTML saves cleanly with zero broken external links
    QByteArray ba;
    QBuffer buf(&ba);
    buf.open(QIODevice::WriteOnly);
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("jpg") || ext == QStringLiteral("jpeg")) {
        img.save(&buf, "JPEG", 90);
    } else {
        img.save(&buf, "PNG");
    }
    const QString mime = (ext == QStringLiteral("jpg") || ext == QStringLiteral("jpeg"))
        ? QStringLiteral("image/jpeg") : QStringLiteral("image/png");
    const QString dataUri = QStringLiteral("data:%1;base64,%2").arg(mime, QString::fromLatin1(ba.toBase64()));

    int w = widthPx > 0 ? widthPx : std::min(img.width(), static_cast<int>(contentWidthPx() * 0.85));
    int h = heightPx > 0 ? heightPx : std::max(24, static_cast<int>(std::round(w * (static_cast<double>(img.height()) / std::max(1, img.width())))));

    QTextImageFormat imgFmt;
    imgFmt.setName(dataUri);
    imgFmt.setWidth(w);
    imgFmt.setHeight(h);
    imgFmt.setProperty(QTextFormat::ImageAltText, QFileInfo(path).fileName());

    QTextCursor c = textCursor();
    c.insertImage(imgFmt);
    setTextCursor(c);
}

bool PageCanvas::hasImageAtCursor(QString *outName, int *outW, int *outH) const {
    auto extractFrom = [&](const QTextCursor &cur) -> bool {
        const QTextCharFormat cf = cur.charFormat();
        if (!cf.isImageFormat()) return false;
        const QTextImageFormat imf = cf.toImageFormat();
        if (outName) *outName = imf.name();
        if (outW) *outW = static_cast<int>(std::round(imf.width()));
        if (outH) *outH = static_cast<int>(std::round(imf.height()));
        return true;
    };

    QTextCursor c = textCursor();
    if (c.hasSelection() && extractFrom(c))
        return true;

    const int pos = c.position();
    if (pos < document()->characterCount() - 1) {
        QTextCursor cr(document());
        cr.setPosition(pos);
        cr.setPosition(pos + 1, QTextCursor::KeepAnchor);
        if (extractFrom(cr)) return true;
    }
    if (pos > 0) {
        QTextCursor cl(document());
        cl.setPosition(pos - 1);
        cl.setPosition(pos, QTextCursor::KeepAnchor);
        if (extractFrom(cl)) return true;
    }
    return false;
}

bool PageCanvas::resizeImageAtCursor(int newWidthPx, int newHeightPx) {
    QTextCursor target(document());
    QTextCursor c = textCursor();
    bool found = false;

    if (c.hasSelection() && c.charFormat().isImageFormat()) {
        target.setPosition(c.selectionStart());
        target.setPosition(c.selectionEnd(), QTextCursor::KeepAnchor);
        found = true;
    } else {
        const int pos = c.position();
        if (pos < document()->characterCount() - 1) {
            target.setPosition(pos);
            target.setPosition(pos + 1, QTextCursor::KeepAnchor);
            if (target.charFormat().isImageFormat()) found = true;
        }
        if (!found && pos > 0) {
            target.setPosition(pos - 1);
            target.setPosition(pos, QTextCursor::KeepAnchor);
            if (target.charFormat().isImageFormat()) found = true;
        }
    }

    if (!found) return false;
    QTextImageFormat imf = target.charFormat().toImageFormat();
    imf.setWidth(newWidthPx);
    imf.setHeight(newHeightPx);
    target.beginEditBlock();
    target.mergeCharFormat(imf);
    target.endEditBlock();
    target.setPosition(target.selectionEnd());
    setTextCursor(target);
    return true;
}

void PageCanvas::insertStyledTable(int rows, int cols, bool headerRow, int paddingPx,
                                   const QColor &borderColor, const QColor &headerBgColor) {
    if (rows < 1 || cols < 1) return;
    QTextCursor c = textCursor();
    c.beginEditBlock();

    QTextTableFormat tf;
    tf.setCellPadding(paddingPx);
    tf.setCellSpacing(0);
    tf.setBorder(0.8);
    tf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
    tf.setBorderBrush(borderColor);
    tf.setWidth(QTextLength(QTextLength::PercentageLength, 100));

    QTextTable *tbl = c.insertTable(rows, cols, tf);
    const QColor fg = paperTextColor(m_paperTheme);
    for (int r = 0; r < rows; ++r) {
        for (int col = 0; col < cols; ++col) {
            QTextTableCell cell = tbl->cellAt(r, col);
            QTextCharFormat cellFmt = cell.format();
            if (headerRow && r == 0) {
                cellFmt.setBackground(headerBgColor);
                cellFmt.setFontWeight(QFont::Bold);
                cellFmt.setForeground(headerBgColor.lightness() > 140 ? QColor(QStringLiteral("#0F172A")) : QColor(QStringLiteral("#F8FAFC")));
            } else {
                cellFmt.setForeground(fg);
            }
            cell.setFormat(cellFmt);

            QTextCursor cc = cell.firstCursorPosition();
            QTextCharFormat txtFmt;
            txtFmt.setFontFamilies({QStringLiteral("Inter")});
            txtFmt.setFontPointSize(10.5);
            if (headerRow && r == 0) {
                txtFmt.setFontWeight(QFont::Bold);
                txtFmt.setForeground(headerBgColor.lightness() > 140 ? QColor(QStringLiteral("#0F172A")) : QColor(QStringLiteral("#F8FAFC")));
                cc.insertText(i18n("Coloană %1", "Column %1").arg(col + 1), txtFmt);
            } else {
                txtFmt.setForeground(fg);
                cc.insertText(QStringLiteral("—"), txtFmt);
            }
        }
    }
    c.endEditBlock();
}

void PageCanvas::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls() || event->mimeData()->hasImage()) {
        event->acceptProposedAction();
        return;
    }
    QTextEdit::dragEnterEvent(event);
}

void PageCanvas::dragMoveEvent(QDragMoveEvent *event) {
    if (event->mimeData()->hasUrls() || event->mimeData()->hasImage()) {
        event->acceptProposedAction();
        return;
    }
    QTextEdit::dragMoveEvent(event);
}

void PageCanvas::dropEvent(QDropEvent *event) {
    if (event->mimeData()->hasUrls()) {
        for (const QUrl &u : event->mimeData()->urls()) {
            const QString path = u.toLocalFile();
            if (path.isEmpty()) continue;
            const QString ext = QFileInfo(path).suffix().toLower();
            if (ext == QStringLiteral("png") || ext == QStringLiteral("jpg") ||
                ext == QStringLiteral("jpeg") || ext == QStringLiteral("webp") ||
                ext == QStringLiteral("bmp") || ext == QStringLiteral("svg")) {
                setTextCursor(cursorForPosition(event->position().toPoint()));
                insertImageFromPath(path);
                event->acceptProposedAction();
                return;
            }
            if (detectFormatFromPath(path) != DocFormat::Unknown) {
                emit fileDropped(path);
                event->acceptProposedAction();
                return;
            }
        }
    }
    QTextEdit::dropEvent(event);
}

void PageCanvas::wheelEvent(QWheelEvent *event) {
    // Let outer scroll area handle scrolling naturally
    event->ignore();
}

void PageCanvas::contextMenuEvent(QContextMenuEvent *event) {
    QMenu *menu = createStandardContextMenu(event->pos());
    QTextCursor cur = cursorForPosition(event->pos());
    cur.select(QTextCursor::WordUnderCursor);
    const QString word = cur.selectedText().trimmed();

    QAction *firstAction = menu->actions().value(0);

    // 1. Sugestii ortografie și diacritice
    if (m_checker && m_checker->isEnabled() && word.size() >= 2) {
        const bool isRo = m_highlighter ? m_highlighter->isRomanianMode() : true;
        const auto issues = m_checker->checkText(word, isRo);
        const QStringList suggs = m_checker->suggestionsForWord(word, isRo);
        if (!issues.isEmpty() || !suggs.isEmpty()) {
            QAction *hdr = new QAction(
                !issues.isEmpty() ? (currentLang() == Lang::RO ? issues.first().reasonRo : issues.first().reasonEn)
                                  : i18n("Sugestii ortografie", "Spelling suggestions"),
                menu);
            hdr->setEnabled(false);
            menu->insertAction(firstAction, hdr);

            for (const QString &s : suggs) {
                QAction *act = new QAction(QStringLiteral("→ ") + s, menu);
                connect(act, &QAction::triggered, this, [this, cur, s]() {
                    QTextCursor edit = cur;
                    edit.insertText(s);
                    setTextCursor(edit);
                });
                menu->insertAction(firstAction, act);
            }

            QAction *addDict = new QAction(i18n("Adaugă „%1” în dicționar", "Add \"%1\" to dictionary").arg(word), menu);
            connect(addDict, &QAction::triggered, this, [this, word]() {
                m_checker->addUserWord(word);
                if (m_highlighter) m_highlighter->rehighlight();
                emit spellDictionaryUpdated();
            });
            menu->insertAction(firstAction, addDict);
            menu->insertSeparator(firstAction);
        }
    }

    // 2. Acțiuni tabel dacă cursorul este în interiorul unui tabel
    QTextCursor tblCur = cursorForPosition(event->pos());
    if (QTextTable *tbl = tblCur.currentTable()) {
        const QTextTableCell cell = tbl->cellAt(tblCur);
        const int row = cell.row();
        const int col = cell.column();

        menu->addSeparator();
        QMenu *tMenu = menu->addMenu(i18n("Tabel", "Table"));
        tMenu->addAction(i18n("Adaugă rând sub", "Insert row below"), this, [tbl, row]() {
            tbl->insertRows(row + 1, 1);
        });
        tMenu->addAction(i18n("Adaugă rând deasupra", "Insert row above"), this, [tbl, row]() {
            tbl->insertRows(row, 1);
        });
        tMenu->addAction(i18n("Șterge rând", "Delete row"), this, [tbl, row]() {
            if (tbl->rows() > 1) tbl->removeRows(row, 1);
        });
        tMenu->addSeparator();
        tMenu->addAction(i18n("Adaugă coloană la dreapta", "Insert column right"), this, [tbl, col]() {
            tbl->insertColumns(col + 1, 1);
        });
        tMenu->addAction(i18n("Șterge coloană", "Delete column"), this, [tbl, col]() {
            if (tbl->columns() > 1) tbl->removeColumns(col, 1);
        });
    }

    // 3. Redimensionare imagine
    if (hasImageAtCursor()) {
        menu->addSeparator();
        menu->addAction(i18n("Redimensionează imaginea...", "Resize image..."), this, [this]() {
            emit imageResizeRequested();
        });
    }

    menu->exec(event->globalPos());
    delete menu;
}

// ---------- PageCanvasHost ----------

PageCanvasHost::PageCanvasHost(SpellChecker *checker, QWidget *parent)
    : QWidget(parent) {
    setObjectName(QStringLiteral("canvasSurround"));

    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 36);
    outer->setAlignment(Qt::AlignHCenter | Qt::AlignTop);

    m_pageFrame = new QFrame(this);
    m_pageFrame->setObjectName(QStringLiteral("paperSheet"));
    auto *shadow = new QGraphicsDropShadowEffect(m_pageFrame);
    shadow->setBlurRadius(28);
    shadow->setOffset(0, 8);
    shadow->setColor(QColor(0, 0, 0, 140));
    m_pageFrame->setGraphicsEffect(shadow);

    auto *pageLay = new QVBoxLayout(m_pageFrame);
    pageLay->setContentsMargins(0, 0, 0, 0);
    pageLay->setSpacing(0);

    m_headerLabel = new QLabel(m_pageFrame);
    m_headerLabel->setContentsMargins(44, 14, 44, 6);
    m_headerLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_headerRule = new QFrame(m_pageFrame);
    m_headerRule->setFixedHeight(1);

    m_editor = new PageCanvas(checker, m_pageFrame);

    m_footerRule = new QFrame(m_pageFrame);
    m_footerRule->setFixedHeight(1);
    m_footerLabel = new QLabel(m_pageFrame);
    m_footerLabel->setContentsMargins(44, 6, 44, 14);
    m_footerLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    pageLay->addWidget(m_headerLabel);
    pageLay->addWidget(m_headerRule);
    pageLay->addWidget(m_editor, 1);
    pageLay->addWidget(m_footerRule);
    pageLay->addWidget(m_footerLabel);

    outer->addWidget(m_pageFrame, 0, Qt::AlignHCenter | Qt::AlignTop);

    connect(m_editor->document(), &QTextDocument::contentsChanged, this, &PageCanvasHost::refreshFrame);
    setPaperTheme(PaperTheme::Light);
    refreshFrame();
}

void PageCanvasHost::setPaperTheme(PaperTheme theme) {
    m_paperTheme = theme;
    m_editor->setPaperTheme(theme);
    refreshFrame();
}

void PageCanvasHost::setZoomPercent(int percent) {
    m_zoomPercent = std::clamp(percent, 50, 250);
    m_editor->setZoomPercent(m_zoomPercent);
    refreshFrame();
}

void PageCanvasHost::setDocumentMeta(const DocumentMeta &meta) {
    m_meta = meta;
    m_editor->setDocumentMeta(meta);
    refreshFrame();
}

void PageCanvasHost::refreshFrame() {
    const int pageW = static_cast<int>(std::round(760.0 * (m_zoomPercent / 100.0)));
    const int minPageH = static_cast<int>(std::round(1040.0 * (m_zoomPercent / 100.0)));
    const int marginX = static_cast<int>(std::round(44.0 * (m_zoomPercent / 100.0)));

    m_pageFrame->setFixedWidth(pageW);
    m_editor->document()->setTextWidth(pageW);

    const QColor bg = paperBackgroundColor(m_paperTheme);
    const QColor border = paperBorderColor(m_paperTheme);
    const QColor muted = paperMutedColor(m_paperTheme);

    m_pageFrame->setStyleSheet(QStringLiteral(
        "QFrame#paperSheet { background-color: %1; border: 1px solid %2; border-radius: 3px; }")
        .arg(bg.name(), border.name()));

    const QString ruleStyle = QStringLiteral("background-color: %1; margin: 0 %2px;").arg(border.name()).arg(marginX);
    m_headerRule->setStyleSheet(ruleStyle);
    m_footerRule->setStyleSheet(ruleStyle);

    const QString hfStyle = QStringLiteral("color: %1; font-size: 10.5px; background: transparent;").arg(muted.name());
    m_headerLabel->setStyleSheet(hfStyle);
    m_footerLabel->setStyleSheet(hfStyle);
    m_headerLabel->setContentsMargins(marginX, 12, marginX, 6);
    m_footerLabel->setContentsMargins(marginX, 6, marginX, 12);

    const DocumentStats st = computeStats(m_editor->document());
    const bool showHdr = (m_meta.showHeader || !m_meta.headerText.trimmed().isEmpty()) && !m_meta.headerText.trimmed().isEmpty();
    m_headerLabel->setVisible(showHdr);
    m_headerRule->setVisible(showHdr);
    if (showHdr) {
        m_headerLabel->setText(expandHeaderFooter(m_meta.headerText, 1, std::max(1, st.pages), m_meta.title));
    }

    QString fTxt = expandHeaderFooter(m_meta.footerText, 1, std::max(1, st.pages), m_meta.title);
    const QString pgNum = formatPageNumberLabel(1, std::max(1, st.pages));
    const bool showFtr = m_meta.showFooter || !fTxt.isEmpty() || m_meta.showPageNumbers;
    m_footerLabel->setVisible(showFtr);
    m_footerRule->setVisible(showFtr);
    if (showFtr) {
        if (!fTxt.isEmpty() && m_meta.showPageNumbers && !m_meta.footerText.contains(QStringLiteral("{page}"))) {
            m_footerLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            m_footerLabel->setText(fTxt + QStringLiteral("    ·    ") + pgNum);
        } else if (!fTxt.isEmpty()) {
            m_footerLabel->setAlignment(Qt::AlignCenter | Qt::AlignVCenter);
            m_footerLabel->setText(fTxt);
        } else {
            m_footerLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_footerLabel->setText(pgNum);
        }
    }

    const qreal docH = m_editor->document()->size().height();
    const int hfH = (showHdr ? 34 : 0) + (showFtr ? 34 : 0);
    const int targetEditorH = std::max(minPageH - hfH, static_cast<int>(std::ceil(docH)) + 64);
    m_editor->setFixedHeight(targetEditorH);
    m_pageFrame->setMinimumHeight(targetEditorH + hfH);
}

} // namespace omaword
