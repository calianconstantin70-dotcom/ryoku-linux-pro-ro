#include "comp_settings_dialog.hpp"
#include "i18n.hpp"
#include "theme.hpp"

#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace omamotion {

CompSettingsDialog::CompSettingsDialog(const CompSettings &current, QWidget *parent)
    : QDialog(parent), m_result(current) {
    setWindowTitle(tr("Setări Compoziție — OmaMotion Pro", "Composition Settings — OmaMotion Pro"));
    setStyleSheet(omaMotionStyleSheet());
    resize(420, 310);

    auto *lay = new QVBoxLayout(this);
    lay->setSpacing(10);

    auto *title = new QLabel(tr("Configurare Compoziție Studio", "Studio Composition Setup"));
    title->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700; color: #E7EDF7;"));
    lay->addWidget(title);

    auto *form = new QFormLayout;
    form->setSpacing(8);

    auto *nameEdit = new QLineEdit(current.name);
    auto *preset = new QComboBox;
    preset->addItem(tr("Full HD 16:9 (1920×1080)", "Full HD 16:9 (1920×1080)"), QSize(1920, 1080));
    preset->addItem(tr("4K Ultra HD 16:9 (3840×2160)", "4K Ultra HD 16:9 (3840×2160)"), QSize(3840, 2160));
    preset->addItem(tr("Shorts / Reels 9:16 (1080×1920)", "Shorts / Reels 9:16 (1080×1920)"), QSize(1080, 1920));
    preset->addItem(tr("Pătrat 1:1 (1080×1080)", "Square 1:1 (1080×1080)"), QSize(1080, 1080));

    auto *wSpin = new QSpinBox;
    wSpin->setRange(128, 7680);
    wSpin->setValue(current.width);

    auto *hSpin = new QSpinBox;
    hSpin->setRange(128, 4320);
    hSpin->setValue(current.height);

    auto *fpsSpin = new QSpinBox;
    fpsSpin->setRange(12, 120);
    fpsSpin->setValue(current.fps);

    auto *durSpin = new QDoubleSpinBox;
    durSpin->setRange(1.0, 600.0);
    durSpin->setSingleStep(1.0);
    durSpin->setDecimals(1);
    durSpin->setValue(current.duration);

    auto *bgBtn = new QPushButton(m_result.backgroundColor.name());
    bgBtn->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid #3A4658;").arg(m_result.backgroundColor.name()));
    connect(bgBtn, &QPushButton::clicked, this, [this, bgBtn]() {
        const QColor c = QColorDialog::getColor(m_result.backgroundColor, this, tr("Culoare Fundal", "Background Color"));
        if (c.isValid()) {
            m_result.backgroundColor = c;
            bgBtn->setText(c.name());
            bgBtn->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid #3A4658;").arg(c.name()));
        }
    });
    connect(preset, &QComboBox::currentIndexChanged, this, [preset, wSpin, hSpin]() {
        const QSize sz = preset->currentData().toSize();
        wSpin->setValue(sz.width());
        hSpin->setValue(sz.height());
    });

    form->addRow(tr("Nume:", "Name:"), nameEdit);
    form->addRow(tr("Preset:", "Preset:"), preset);
    form->addRow(tr("Lățime (px):", "Width (px):"), wSpin);
    form->addRow(tr("Înălțime (px):", "Height (px):"), hSpin);
    form->addRow(QStringLiteral("FPS:"), fpsSpin);
    form->addRow(tr("Durată (s):", "Duration (s):"), durSpin);
    form->addRow(tr("Fundal:", "Background:"), bgBtn);
    lay->addLayout(form);

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, this, [this, nameEdit, wSpin, hSpin, fpsSpin, durSpin]() {
        m_result.name = nameEdit->text().trimmed();
        m_result.width = wSpin->value();
        m_result.height = hSpin->value();
        m_result.fps = fpsSpin->value();
        m_result.duration = durSpin->value();
        accept();
    });
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(bb);
}

} // namespace omamotion
