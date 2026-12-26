#pragma once

#include "doc_model.hpp"
#include "spellcheck.hpp"

#include <QTextEdit>

class QFrame;
class QLabel;

namespace omaword {

class PageCanvas : public QTextEdit {
    Q_OBJECT
public:
    explicit PageCanvas(SpellChecker *checker, QWidget *parent = nullptr);

    PaperTheme paperTheme() const { return m_paperTheme; }
    void setPaperTheme(PaperTheme theme);

    void setZoomPercent(int percent);
    int zoomPercent() const { return m_zoomPercent; }

    void setDocumentMeta(const DocumentMeta &meta);
    const DocumentMeta &documentMeta() const { return m_meta; }

    SpellHighlighter *spellHighlighter() const { return m_highlighter; }
    int contentWidthPx() const;

    void insertImageFromPath(const QString &path, int widthPx = 0, int heightPx = 0);
    bool resizeImageAtCursor(int newWidthPx, int newHeightPx);
    bool hasImageAtCursor(QString *outName = nullptr, int *outW = nullptr, int *outH = nullptr) const;
    void insertStyledTable(int rows, int cols, bool headerRow, int paddingPx,
                           const QColor &borderColor, const QColor &headerBgColor);

signals:
    void fileDropped(const QString &path);
    void spellDictionaryUpdated();
    void imageResizeRequested();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void applyPaperStyleSheet();
    void refreshHeaderFooterOverlays();

    SpellChecker *m_checker = nullptr;
    SpellHighlighter *m_highlighter = nullptr;
    PaperTheme m_paperTheme = PaperTheme::Light;
    int m_zoomPercent = 100;
    DocumentMeta m_meta;
    qreal m_basePageWidth = 760.0;
};

class PageCanvasHost : public QWidget {
    Q_OBJECT
public:
    explicit PageCanvasHost(SpellChecker *checker, QWidget *parent = nullptr);

    PageCanvas *editor() const { return m_editor; }
    void refreshFrame();
    void setPaperTheme(PaperTheme theme);
    void setZoomPercent(int percent);
    void setDocumentMeta(const DocumentMeta &meta);

private:
    PageCanvas *m_editor = nullptr;
    QFrame *m_pageFrame = nullptr;
    QLabel *m_headerLabel = nullptr;
    QLabel *m_footerLabel = nullptr;
    QFrame *m_headerRule = nullptr;
    QFrame *m_footerRule = nullptr;
    PaperTheme m_paperTheme = PaperTheme::Light;
    int m_zoomPercent = 100;
    DocumentMeta m_meta;
};

} // namespace omaword
