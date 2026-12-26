#include "doc_dialogs.hpp"
#include "i18n.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace omaword {

namespace {
void styleColorBtn(QPushButton *btn, const QColor &c) {
    btn->setText(c.name().toUpper());
    btn->setStyleSheet(QStringLiteral("background-color: %1; color: %2; border: 1px solid #3A4658; border-radius: 3px; padding: 3px 8px;")
                           .arg(c.name(), c.lightness() > 140 ? QStringLiteral("#0B0E13") : QStringLiteral("#E6ECF5")));
}
} // namespace

// ---------- InsertTableDialog ----------

InsertTableDialog::InsertTableDialog(PaperTheme paperTheme, QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(i18n("Inserează tabel", "Insert Table"));
    setMinimumWidth(340);

    m_borderColor = (paperTheme == PaperTheme::Light) ? QColor(QStringLiteral("#94A3B8")) : QColor(QStringLiteral("#334155"));
    m_headerBgColor = (paperTheme == PaperTheme::Light) ? QColor(QStringLiteral("#DBEAFE")) : QColor(QStringLiteral("#1E3A5F"));

    auto *lay = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    form->setSpacing(8);

    m_rows = new QSpinBox(this);
    m_rows->setRange(1, 50);
    m_rows->setValue(4);
    m_cols = new QSpinBox(this);
    m_cols->setRange(1, 20);
    m_cols->setValue(3);
    m_padding = new QSpinBox(this);
    m_padding->setRange(2, 24);
    m_padding->setValue(7);
    m_padding->setSuffix(QStringLiteral(" px"));

    m_headerRow = new QCheckBox(i18n("Stilizează primul rând ca antet", "Style first row as header"), this);
    m_headerRow->setChecked(true);

    m_borderBtn = new QPushButton(this);
    styleColorBtn(m_borderBtn, m_borderColor);
    connect(m_borderBtn, &QPushButton::clicked, this, [this]() {
        const QColor c = QColorDialog::getColor(m_borderColor, this, i18n("Culoare bordură", "Border color"));
        if (c.isValid()) {
            m_borderColor = c;
            styleColorBtn(m_borderBtn, c);
        }
    });

    m_headerBgBtn = new QPushButton(this);
    styleColorBtn(m_headerBgBtn, m_headerBgColor);
    connect(m_headerBgBtn, &QPushButton::clicked, this, [this]() {
        const QColor c = QColorDialog::getColor(m_headerBgColor, this, i18n("Fundal antet", "Header background"));
        if (c.isValid()) {
            m_headerBgColor = c;
            styleColorBtn(m_headerBgBtn, c);
        }
    });

    form->addRow(i18n("Rânduri:", "Rows:"), m_rows);
    form->addRow(i18n("Coloane:", "Columns:"), m_cols);
    form->addRow(i18n("Spațiere celulă:", "Cell padding:"), m_padding);
    form->addRow(i18n("Bordură:", "Border:"), m_borderBtn);
    form->addRow(i18n("Fundal antet:", "Header fill:"), m_headerBgBtn);
    lay->addLayout(form);
    lay->addWidget(m_headerRow);

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancelBtn = new QPushButton(i18n("Anulează", "Cancel"), this);
    auto *okBtn = new QPushButton(i18n("Inserează", "Insert"), this);
    okBtn->setObjectName(QStringLiteral("accentBtn"));
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
    btns->addWidget(cancelBtn);
    btns->addWidget(okBtn);
    lay->addLayout(btns);
}

TableOptions InsertTableDialog::options() const {
    TableOptions o;
    o.rows = m_rows->value();
    o.columns = m_cols->value();
    o.cellPadding = m_padding->value();
    o.styleHeaderRow = m_headerRow->isChecked();
    o.borderColor = m_borderColor;
    o.headerBgColor = m_headerBgColor;
    return o;
}

// ---------- InsertImageDialog ----------

InsertImageDialog::InsertImageDialog(int pageContentWidthPx,
                                     const QString &initialPath,
                                     int initialWidth,
                                     int initialHeight,
                                     QWidget *parent)
    : QDialog(parent), m_pageContentWidth(std::max(120, pageContentWidthPx)) {
    const bool resizeOnly = !initialPath.isEmpty() && initialWidth > 0;
    setWindowTitle(resizeOnly ? i18n("Redimensionează imaginea", "Resize Image")
                              : i18n("Inserează imagine", "Insert Image"));
    setMinimumWidth(420);

    auto *lay = new QVBoxLayout(this);

    auto *pathRow = new QHBoxLayout();
    m_pathEdit = new QLineEdit(initialPath, this);
    m_pathEdit->setPlaceholderText(i18n("Alege o imagine (PNG, JPG, WebP, SVG)...", "Choose an image (PNG, JPG, WebP, SVG)..."));
    auto *browseBtn = new QPushButton(i18n("Răsfoiește...", "Browse..."), this);
    connect(browseBtn, &QPushButton::clicked, this, &InsertImageDialog::browseImage);
    pathRow->addWidget(m_pathEdit, 1);
    pathRow->addWidget(browseBtn);
    lay->addLayout(pathRow);

    m_preview = new QLabel(i18n("Nicio imagine selectată", "No image selected"), this);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumHeight(140);
    m_preview->setStyleSheet(QStringLiteral("background:#161C26; border:1px dashed #222B38; border-radius:4px; color:#8B97A8;"));
    lay->addWidget(m_preview);

    auto *form = new QFormLayout();
    m_usePercent = new QCheckBox(i18n("Lățime în procente din pagină (%)", "Width as % of page"), this);
    m_keepAspect = new QCheckBox(i18n("Păstrează proporțiile", "Preserve aspect ratio"), this);
    m_keepAspect->setChecked(true);

    m_widthSpin = new QSpinBox(this);
    m_widthSpin->setRange(24, 2400);
    m_widthSpin->setSuffix(QStringLiteral(" px"));
    m_widthSpin->setValue(initialWidth > 0 ? initialWidth : std::min(460, m_pageContentWidth));

    m_heightSpin = new QSpinBox(this);
    m_heightSpin->setRange(24, 2400);
    m_heightSpin->setSuffix(QStringLiteral(" px"));
    m_heightSpin->setValue(initialHeight > 0 ? initialHeight : 280);

    m_percentSpin = new QSpinBox(this);
    m_percentSpin->setRange(10, 100);
    m_percentSpin->setSuffix(QStringLiteral(" %"));
    m_percentSpin->setValue(75);
    m_percentSpin->setEnabled(false);

    form->addRow(i18n("Lățime:", "Width:"), m_widthSpin);
    form->addRow(i18n("Înălțime:", "Height:"), m_heightSpin);
    form->addRow(i18n("Procent pagină:", "Page width %:"), m_percentSpin);
    lay->addLayout(form);
    lay->addWidget(m_keepAspect);
    lay->addWidget(m_usePercent);

    connect(m_widthSpin, qOverload<int>(&QSpinBox::valueChanged), this, &InsertImageDialog::onWidthChanged);
    connect(m_heightSpin, qOverload<int>(&QSpinBox::valueChanged), this, &InsertImageDialog::onHeightChanged);
    connect(m_percentSpin, qOverload<int>(&QSpinBox::valueChanged), this, &InsertImageDialog::onPercentChanged);
    connect(m_usePercent, &QCheckBox::toggled, this, &InsertImageDialog::onModeToggled);

    if (!initialPath.isEmpty()) {
        loadPreview(initialPath);
        if (initialWidth > 0 && initialHeight > 0) {
            m_updating = true;
            m_aspectRatio = static_cast<double>(initialWidth) / std::max(1, initialHeight);
            m_widthSpin->setValue(initialWidth);
            m_heightSpin->setValue(initialHeight);
            m_updating = false;
        }
    }

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancelBtn = new QPushButton(i18n("Anulează", "Cancel"), this);
    auto *okBtn = new QPushButton(resizeOnly ? i18n("Aplică", "Apply") : i18n("Inserează", "Insert"), this);
    okBtn->setObjectName(QStringLiteral("accentBtn"));
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
    btns->addWidget(cancelBtn);
    btns->addWidget(okBtn);
    lay->addLayout(btns);
}

void InsertImageDialog::browseImage() {
    const QString path = QFileDialog::getOpenFileName(
        this,
        i18n("Selectează imaginea", "Select Image"),
        QString(),
        i18n("Imagini (*.png *.jpg *.jpeg *.webp *.bmp *.svg);;Toate fișierele (*)",
             "Images (*.png *.jpg *.jpeg *.webp *.bmp *.svg);;All files (*)"));
    if (path.isEmpty()) return;
    m_pathEdit->setText(path);
    loadPreview(path);
}

void InsertImageDialog::loadPreview(const QString &path) {
    QImage img(path);
    if (img.isNull()) {
        m_preview->setText(i18n("Nu s-a putut încărca imaginea", "Could not load image"));
        return;
    }
    m_image = img;
    m_aspectRatio = static_cast<double>(img.width()) / std::max(1, img.height());
    const QPixmap pm = QPixmap::fromImage(img).scaled(360, 140, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    m_preview->setPixmap(pm);

    m_updating = true;
    const int targetW = std::min(img.width(), static_cast<int>(m_pageContentWidth * 0.85));
    m_widthSpin->setValue(std::max(24, targetW));
    m_heightSpin->setValue(std::max(24, static_cast<int>(std::round(targetW / m_aspectRatio))));
    m_updating = false;
}

void InsertImageDialog::onWidthChanged(int w) {
    if (m_updating || !m_keepAspect->isChecked() || m_aspectRatio <= 0.0) return;
    m_updating = true;
    m_heightSpin->setValue(std::max(24, static_cast<int>(std::round(w / m_aspectRatio))));
    m_updating = false;
}

void InsertImageDialog::onHeightChanged(int h) {
    if (m_updating || !m_keepAspect->isChecked() || m_aspectRatio <= 0.0) return;
    m_updating = true;
    m_widthSpin->setValue(std::max(24, static_cast<int>(std::round(h * m_aspectRatio))));
    m_updating = false;
}

void InsertImageDialog::onPercentChanged(int pct) {
    if (m_updating || !m_usePercent->isChecked()) return;
    m_updating = true;
    const int w = std::max(24, (m_pageContentWidth * pct) / 100);
    m_widthSpin->setValue(w);
    if (m_keepAspect->isChecked() && m_aspectRatio > 0.0) {
        m_heightSpin->setValue(std::max(24, static_cast<int>(std::round(w / m_aspectRatio))));
    }
    m_updating = false;
}

void InsertImageDialog::onModeToggled() {
    const bool pct = m_usePercent->isChecked();
    m_percentSpin->setEnabled(pct);
    m_widthSpin->setEnabled(!pct);
    if (pct) onPercentChanged(m_percentSpin->value());
}

ImageOptions InsertImageDialog::options() const {
    ImageOptions o;
    o.filePath = m_pathEdit->text().trimmed();
    o.widthPx = m_widthSpin->value();
    o.heightPx = m_heightSpin->value();
    o.keepAspect = m_keepAspect->isChecked();
    o.usePercent = m_usePercent->isChecked();
    o.percentWidth = m_percentSpin->value();
    o.loadedImage = m_image;
    return o;
}

// ---------- HeaderFooterDialog ----------

HeaderFooterDialog::HeaderFooterDialog(const DocumentMeta &meta, QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(i18n("Antet și subsol", "Header & Footer"));
    setMinimumWidth(440);

    auto *lay = new QVBoxLayout(this);
    auto *hint = new QLabel(
        i18n("Variabile disponibile: {page} = pagina curentă, {pages} = total pagini, {date} = data, {title} = titlu.",
             "Placeholders: {page} = current page, {pages} = total pages, {date} = date, {title} = title."),
        this);
    hint->setObjectName(QStringLiteral("mutedLabel"));
    hint->setWordWrap(true);
    lay->addWidget(hint);

    m_showHeader = new QCheckBox(i18n("Afișează antetul", "Show header"), this);
    m_showHeader->setChecked(meta.showHeader || !meta.headerText.isEmpty());
    m_headerEdit = new QLineEdit(meta.headerText, this);
    m_headerEdit->setPlaceholderText(i18n("Ex: Raport intern · {date}", "e.g. Internal Report · {date}"));

    m_showFooter = new QCheckBox(i18n("Afișează subsolul", "Show footer"), this);
    m_showFooter->setChecked(meta.showFooter || !meta.footerText.isEmpty());
    m_footerEdit = new QLineEdit(meta.footerText, this);
    m_footerEdit->setPlaceholderText(i18n("Ex: Confidențial · Pagina {page} din {pages}",
                                          "e.g. Confidential · Page {page} of {pages}"));

    m_showPageNums = new QCheckBox(i18n("Numerotare pagini (Pagina X din Y)", "Page numbering (Page X of Y)"), this);
    m_showPageNums->setChecked(meta.showPageNumbers);

    lay->addWidget(m_showHeader);
    lay->addWidget(m_headerEdit);
    lay->addSpacing(6);
    lay->addWidget(m_showFooter);
    lay->addWidget(m_footerEdit);
    lay->addWidget(m_showPageNums);

    m_previewLabel = new QLabel(this);
    m_previewLabel->setWordWrap(true);
    m_previewLabel->setStyleSheet(QStringLiteral("background:#161C26; border:1px solid #222B38; border-radius:4px; padding:8px; color:#C5CFDD;"));
    lay->addWidget(m_previewLabel);

    connect(m_showHeader, &QCheckBox::toggled, this, &HeaderFooterDialog::updatePreview);
    connect(m_showFooter, &QCheckBox::toggled, this, &HeaderFooterDialog::updatePreview);
    connect(m_showPageNums, &QCheckBox::toggled, this, &HeaderFooterDialog::updatePreview);
    connect(m_headerEdit, &QLineEdit::textChanged, this, &HeaderFooterDialog::updatePreview);
    connect(m_footerEdit, &QLineEdit::textChanged, this, &HeaderFooterDialog::updatePreview);
    updatePreview();

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancelBtn = new QPushButton(i18n("Anulează", "Cancel"), this);
    auto *okBtn = new QPushButton(i18n("Salvează", "Save"), this);
    okBtn->setObjectName(QStringLiteral("accentBtn"));
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
    btns->addWidget(cancelBtn);
    btns->addWidget(okBtn);
    lay->addLayout(btns);
}

void HeaderFooterDialog::updatePreview() {
    QStringList lines;
    if (m_showHeader->isChecked() && !m_headerEdit->text().trimmed().isEmpty()) {
        lines << i18n("Antet: ", "Header: ") + expandHeaderFooter(m_headerEdit->text(), 1, 3, QStringLiteral("Document"));
    }
    if (m_showFooter->isChecked() && !m_footerEdit->text().trimmed().isEmpty()) {
        lines << i18n("Subsol: ", "Footer: ") + expandHeaderFooter(m_footerEdit->text(), 1, 3, QStringLiteral("Document"));
    } else if (m_showPageNums->isChecked()) {
        lines << i18n("Subsol: ", "Footer: ") + formatPageNumberLabel(1, 3);
    }
    m_previewLabel->setText(lines.isEmpty()
                                ? i18n("Previzualizare: fără antet/subsol.", "Preview: no header/footer.")
                                : lines.join(QLatin1Char('\n')));
}

DocumentMeta HeaderFooterDialog::updatedMeta(const DocumentMeta &base) const {
    DocumentMeta m = base;
    m.showHeader = m_showHeader->isChecked();
    m.showFooter = m_showFooter->isChecked();
    m.showPageNumbers = m_showPageNums->isChecked();
    m.headerText = m_headerEdit->text().trimmed();
    m.footerText = m_footerEdit->text().trimmed();
    return m;
}

// ---------- LocalWriterDialog ----------

LocalWriterDialog::LocalWriterDialog(QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(i18n("Scrie o scrisoare / cerere / articol (AI Local)", "Write Letter / Request / Article (Local AI)"));
    setMinimumWidth(460);

    auto *lay = new QVBoxLayout(this);
    auto *badge = new QLabel(i18n("100% offline · Șabloane structurate fără cloud", "100% offline · Structured templates, no cloud"), this);
    badge->setObjectName(QStringLiteral("offlineBadge"));
    badge->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    lay->addWidget(badge);

    auto *form = new QFormLayout();
    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItem(templateTypeLabel(DocTemplateType::CerereOficiala), static_cast<int>(DocTemplateType::CerereOficiala));
    m_typeCombo->addItem(templateTypeLabel(DocTemplateType::ScrisoareIntentie), static_cast<int>(DocTemplateType::ScrisoareIntentie));
    m_typeCombo->addItem(templateTypeLabel(DocTemplateType::EmailProfesional), static_cast<int>(DocTemplateType::EmailProfesional));
    m_typeCombo->addItem(templateTypeLabel(DocTemplateType::Articol), static_cast<int>(DocTemplateType::Articol));
    m_typeCombo->addItem(templateTypeLabel(DocTemplateType::RaportExecutiv), static_cast<int>(DocTemplateType::RaportExecutiv));
    m_typeCombo->addItem(templateTypeLabel(DocTemplateType::ProcesVerbal), static_cast<int>(DocTemplateType::ProcesVerbal));

    m_topicEdit = new QLineEdit(this);
    m_topicEdit->setPlaceholderText(i18n("Ex: Aprobarea proiectului Q1 / Cerere concediu...", "e.g. Q1 project approval / Leave request..."));
    m_recipientEdit = new QLineEdit(this);
    m_recipientEdit->setPlaceholderText(i18n("Ex: Domnule Director / Echipa de conducere", "e.g. Director / Management team"));
    m_senderEdit = new QLineEdit(this);
    m_senderEdit->setPlaceholderText(i18n("Ex: Andrei Popescu", "e.g. Alex Smith"));

    m_pointsEdit = new QPlainTextEdit(this);
    m_pointsEdit->setObjectName(QStringLiteral("plainBox"));
    m_pointsEdit->setPlaceholderText(i18n("Câte o idee cheie pe linie (opțional)...", "One key point per line (optional)..."));
    m_pointsEdit->setMaximumHeight(110);

    form->addRow(i18n("Tip document:", "Document type:"), m_typeCombo);
    form->addRow(i18n("Subiect / Titlu:", "Topic / Title:"), m_topicEdit);
    form->addRow(i18n("Destinatar:", "Recipient:"), m_recipientEdit);
    form->addRow(i18n("Expeditor / Autor:", "Sender / Author:"), m_senderEdit);
    form->addRow(i18n("Idei cheie:", "Key points:"), m_pointsEdit);
    lay->addLayout(form);

    m_roCheck = new QCheckBox(i18n("Generează în limba română", "Generate in Romanian"), this);
    m_roCheck->setChecked(currentLang() == Lang::RO);
    m_replaceCheck = new QCheckBox(i18n("Înlocuiește conținutul curent (altfel inserează la cursor)", "Replace current content (otherwise insert at cursor)"), this);
    m_replaceCheck->setChecked(false);
    lay->addWidget(m_roCheck);
    lay->addWidget(m_replaceCheck);

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancelBtn = new QPushButton(i18n("Anulează", "Cancel"), this);
    auto *okBtn = new QPushButton(i18n("Generează document", "Generate Document"), this);
    okBtn->setObjectName(QStringLiteral("accentBtn"));
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
    btns->addWidget(cancelBtn);
    btns->addWidget(okBtn);
    lay->addLayout(btns);
}

TemplateRequest LocalWriterDialog::request() const {
    TemplateRequest r;
    r.type = static_cast<DocTemplateType>(m_typeCombo->currentData().toInt());
    r.topic = m_topicEdit->text();
    r.recipient = m_recipientEdit->text();
    r.sender = m_senderEdit->text();
    r.keyPoints = m_pointsEdit->toPlainText();
    r.useRomanian = m_roCheck->isChecked();
    return r;
}

bool LocalWriterDialog::replaceDocument() const {
    return m_replaceCheck->isChecked();
}

// ---------- AiCorrectionDialog ----------

AiCorrectionDialog::AiCorrectionDialog(const CorrectionResult &res, QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(i18n("Corectează & îmbunătățește textul", "Proofread & Improve Text"));
    setMinimumSize(540, 420);

    auto *lay = new QVBoxLayout(this);
    auto *sumTitle = new QLabel(
        i18n("Modificări identificate (%1):", "Detected improvements (%1):").arg(res.totalFixes), this);
    sumTitle->setStyleSheet(QStringLiteral("font-weight:700; color:#E6ECF5;"));
    lay->addWidget(sumTitle);

    auto *list = new QListWidget(this);
    list->setMaximumHeight(110);
    list->setStyleSheet(QStringLiteral("background:#161C26; border:1px solid #222B38; border-radius:4px; color:#C5CFDD;"));
    for (const QString &ch : res.changes) {
        list->addItem(QStringLiteral("• ") + ch);
    }
    lay->addWidget(list);

    auto *prevLbl = new QLabel(i18n("Previzualizare text corectat:", "Corrected text preview:"), this);
    prevLbl->setObjectName(QStringLiteral("mutedLabel"));
    lay->addWidget(prevLbl);

    auto *preview = new QPlainTextEdit(res.correctedText, this);
    preview->setObjectName(QStringLiteral("plainBox"));
    preview->setReadOnly(true);
    lay->addWidget(preview, 1);

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancelBtn = new QPushButton(i18n("Anulează", "Cancel"), this);
    auto *applyBtn = new QPushButton(i18n("Aplică în document", "Apply to Document"), this);
    applyBtn->setObjectName(QStringLiteral("accentBtn"));
    applyBtn->setEnabled(res.totalFixes > 0);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(applyBtn, &QPushButton::clicked, this, &QDialog::accept);
    btns->addWidget(cancelBtn);
    btns->addWidget(applyBtn);
    lay->addLayout(btns);
}

// ---------- AiSummaryDialog ----------

AiSummaryDialog::AiSummaryDialog(const SummaryResult &res, QWidget *parent)
    : QDialog(parent), m_res(res) {
    setWindowTitle(i18n("Rezumat document (AI Local)", "Document Summary (Local AI)"));
    setMinimumSize(500, 360);

    auto *lay = new QVBoxLayout(this);
    auto *meta = new QLabel(
        i18n("Compresie extractivă locală: %1 → %2 cuvinte", "Local extractive compression: %1 → %2 words")
            .arg(res.originalWords)
            .arg(res.summaryWords),
        this);
    meta->setObjectName(QStringLiteral("offlineBadge"));
    meta->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    lay->addWidget(meta);

    auto *box = new QPlainTextEdit(this);
    box->setObjectName(QStringLiteral("plainBox"));
    box->setReadOnly(true);
    QStringList lines;
    for (const QString &b : res.keyBullets) {
        lines << QStringLiteral("• ") + b;
    }
    box->setPlainText(lines.join(QStringLiteral("\n\n")));
    lay->addWidget(box, 1);

    auto *btns = new QHBoxLayout();
    auto *copyBtn = new QPushButton(i18n("Copiază", "Copy"), this);
    connect(copyBtn, &QPushButton::clicked, this, [box]() {
        QApplication::clipboard()->setText(box->toPlainText());
    });
    auto *insertBtn = new QPushButton(i18n("Inserează la final", "Insert at End"), this);
    auto *closeBtn = new QPushButton(i18n("Închide", "Close"), this);
    closeBtn->setObjectName(QStringLiteral("accentBtn"));
    connect(insertBtn, &QPushButton::clicked, this, [this]() {
        m_insertRequested = true;
        accept();
    });
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    btns->addWidget(copyBtn);
    btns->addWidget(insertBtn);
    btns->addStretch();
    btns->addWidget(closeBtn);
    lay->addLayout(btns);
}

QString AiSummaryDialog::summaryHtml() const {
    QString html = QStringLiteral("<h2>%1</h2><ul>").arg(i18n("Rezumat executiv", "Executive Summary"));
    for (const QString &b : m_res.keyBullets) {
        QString esc = b;
        esc.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
        esc.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
        esc.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
        html += QStringLiteral("<li>%1</li>").arg(esc);
    }
    html += QStringLiteral("</ul>");
    return html;
}

} // namespace omaword
