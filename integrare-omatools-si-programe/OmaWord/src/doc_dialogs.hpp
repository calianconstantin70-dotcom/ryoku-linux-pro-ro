#pragma once

#include "doc_model.hpp"
#include "local_writing_ai.hpp"

#include <QColor>
#include <QDialog>
#include <QImage>
#include <QString>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

namespace omaword {

struct TableOptions {
    int rows = 4;
    int columns = 3;
    bool styleHeaderRow = true;
    int cellPadding = 7;
    QColor borderColor = QColor(QStringLiteral("#475569"));
    QColor headerBgColor = QColor(QStringLiteral("#1E3A8A"));
};

class InsertTableDialog : public QDialog {
    Q_OBJECT
public:
    explicit InsertTableDialog(PaperTheme paperTheme, QWidget *parent = nullptr);
    TableOptions options() const;

private:
    QSpinBox *m_rows = nullptr;
    QSpinBox *m_cols = nullptr;
    QSpinBox *m_padding = nullptr;
    QCheckBox *m_headerRow = nullptr;
    QPushButton *m_borderBtn = nullptr;
    QPushButton *m_headerBgBtn = nullptr;
    QColor m_borderColor;
    QColor m_headerBgColor;
};

struct ImageOptions {
    QString filePath;
    int widthPx = 420;
    int heightPx = 280;
    bool keepAspect = true;
    bool usePercent = false;
    int percentWidth = 80;
    QImage loadedImage;
};

class InsertImageDialog : public QDialog {
    Q_OBJECT
public:
    explicit InsertImageDialog(int pageContentWidthPx = 620,
                               const QString &initialPath = {},
                               int initialWidth = 0,
                               int initialHeight = 0,
                               QWidget *parent = nullptr);
    ImageOptions options() const;

private slots:
    void browseImage();
    void onWidthChanged(int w);
    void onHeightChanged(int h);
    void onPercentChanged(int pct);
    void onModeToggled();

private:
    void loadPreview(const QString &path);
    int m_pageContentWidth = 620;
    double m_aspectRatio = 1.5;
    bool m_updating = false;
    QLineEdit *m_pathEdit = nullptr;
    QLabel *m_preview = nullptr;
    QCheckBox *m_keepAspect = nullptr;
    QCheckBox *m_usePercent = nullptr;
    QSpinBox *m_widthSpin = nullptr;
    QSpinBox *m_heightSpin = nullptr;
    QSpinBox *m_percentSpin = nullptr;
    QImage m_image;
};

class HeaderFooterDialog : public QDialog {
    Q_OBJECT
public:
    explicit HeaderFooterDialog(const DocumentMeta &meta, QWidget *parent = nullptr);
    DocumentMeta updatedMeta(const DocumentMeta &base) const;

private:
    void updatePreview();
    QCheckBox *m_showHeader = nullptr;
    QCheckBox *m_showFooter = nullptr;
    QCheckBox *m_showPageNums = nullptr;
    QLineEdit *m_headerEdit = nullptr;
    QLineEdit *m_footerEdit = nullptr;
    QLabel *m_previewLabel = nullptr;
};

class LocalWriterDialog : public QDialog {
    Q_OBJECT
public:
    explicit LocalWriterDialog(QWidget *parent = nullptr);
    TemplateRequest request() const;
    bool replaceDocument() const;

private:
    QComboBox *m_typeCombo = nullptr;
    QLineEdit *m_topicEdit = nullptr;
    QLineEdit *m_recipientEdit = nullptr;
    QLineEdit *m_senderEdit = nullptr;
    QPlainTextEdit *m_pointsEdit = nullptr;
    QCheckBox *m_roCheck = nullptr;
    QCheckBox *m_replaceCheck = nullptr;
};

class AiCorrectionDialog : public QDialog {
    Q_OBJECT
public:
    explicit AiCorrectionDialog(const CorrectionResult &res, QWidget *parent = nullptr);
};

class AiSummaryDialog : public QDialog {
    Q_OBJECT
public:
    explicit AiSummaryDialog(const SummaryResult &res, QWidget *parent = nullptr);
    bool shouldInsert() const { return m_insertRequested; }
    QString summaryHtml() const;

private:
    SummaryResult m_res;
    bool m_insertRequested = false;
};

} // namespace omaword
