#include "layer_list_widget.hpp"
#include "i18n.hpp"

#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

namespace omamotion {

namespace {

QIcon iconForLayerType(LayerType t) {
    switch (t) {
    case LayerType::Text:   return QIcon(QStringLiteral(":/icons/tool_text.svg"));
    case LayerType::Shape:  return QIcon(QStringLiteral(":/icons/tool_shape.svg"));
    case LayerType::Image:  return QIcon(QStringLiteral(":/icons/tool_image.svg"));
    case LayerType::Video:  return QIcon(QStringLiteral(":/icons/tool_video.svg"));
    case LayerType::Audio:  return QIcon(QStringLiteral(":/icons/tool_audio.svg"));
    case LayerType::Effect: return QIcon(QStringLiteral(":/icons/tool_fx.svg"));
    }
    return QIcon(QStringLiteral(":/icons/icon_layers.svg"));
}

QToolButton *makeMiniIconBtn(const QString &iconPath, const QString &tip) {
    auto *b = new QToolButton;
    b->setIcon(QIcon(iconPath));
    b->setIconSize(QSize(12, 12));
    b->setFixedSize(19, 20);
    b->setToolTip(tip);
    b->setStyleSheet(QStringLiteral("QToolButton { padding: 1px; border-radius: 3px; }"));
    return b;
}

} // namespace

LayerListWidget::LayerListWidget(QWidget *parent) : QWidget(parent) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Header
    auto *hdr = new QWidget;
    hdr->setStyleSheet(QStringLiteral("background-color: #171E2A; border-bottom: 1px solid #293241;"));
    auto *hdrLay = new QHBoxLayout(hdr);
    hdrLay->setContentsMargins(8, 4, 6, 4);
    hdrLay->setSpacing(4);
    auto *hdrIcon = new QLabel;
    hdrIcon->setPixmap(QIcon(QStringLiteral(":/icons/icon_layers.svg")).pixmap(13, 13));
    m_headerLbl = new QLabel(tr("STRATURI", "LAYERS"));
    m_headerLbl->setStyleSheet(QStringLiteral("font-size: 10px; font-weight: 700; color: #A7B1C1; letter-spacing: 0.6px;"));
    hdrLay->addWidget(hdrIcon);
    hdrLay->addWidget(m_headerLbl);
    hdrLay->addStretch(1);

    auto *addBtn = makeMiniIconBtn(QStringLiteral(":/icons/icon_add.svg"), tr("Adaugă strat Text", "Add Text layer"));
    auto *dupBtn = makeMiniIconBtn(QStringLiteral(":/icons/icon_duplicate.svg"), tr("Duplică strat", "Duplicate layer"));
    auto *upBtn = makeMiniIconBtn(QStringLiteral(":/icons/icon_up.svg"), tr("Mută sus", "Move up"));
    auto *dnBtn = makeMiniIconBtn(QStringLiteral(":/icons/icon_down.svg"), tr("Mută jos", "Move down"));
    auto *delBtn = makeMiniIconBtn(QStringLiteral(":/icons/icon_trash.svg"), tr("Șterge strat", "Delete layer"));

    hdrLay->addWidget(addBtn);
    hdrLay->addWidget(dupBtn);
    hdrLay->addWidget(upBtn);
    hdrLay->addWidget(dnBtn);
    hdrLay->addWidget(delBtn);
    root->addWidget(hdr);

    // Scrollable compact list
    m_list = new QListWidget;
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setStyleSheet(QStringLiteral(
        "QListWidget { background-color: #111722; border: none; outline: none; }"
        "QListWidget::item { border-bottom: 1px solid #1C2533; padding: 0px; margin: 0px; }"
        "QListWidget::item:selected { background-color: #1B2738; }"
    ));
    root->addWidget(m_list, 1);

    connect(addBtn, &QToolButton::clicked, this, [this]() { emit addRequested(LayerType::Text); });
    connect(dupBtn, &QToolButton::clicked, this, &LayerListWidget::duplicateRequested);
    connect(upBtn, &QToolButton::clicked, this, [this]() { emit reorderRequested(-1); });
    connect(dnBtn, &QToolButton::clicked, this, [this]() { emit reorderRequested(1); });
    connect(delBtn, &QToolButton::clicked, this, &LayerListWidget::deleteRequested);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_rebuilding || row < 0 || !m_project || row >= m_project->layers.size()) return;
        const QString id = m_project->layers[row].id;
        m_selectedId = id;
        emit layerSelected(id);
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (!item || !m_project) return;
        const QString id = item->data(Qt::UserRole).toString();
        const Layer *l = m_project->findLayer(id);
        if (!l) return;
        bool ok = false;
        const QString newName = QInputDialog::getText(this,
                                                      tr("Redenumește strat", "Rename layer"),
                                                      tr("Nume nou:", "New name:"),
                                                      QLineEdit::Normal, l->name, &ok).trimmed();
        if (ok && !newName.isEmpty() && newName != l->name) {
            emit renameRequested(id, newName);
        }
    });
}

void LayerListWidget::setProject(const MotionProject *project) {
    m_project = project;
    refresh();
}

void LayerListWidget::setSelectedLayerId(const QString &id) {
    m_selectedId = id;
    refresh();
}

void LayerListWidget::retranslate() {
    if (m_headerLbl && m_project) {
        m_headerLbl->setText(tr("STRATURI (%1)", "LAYERS (%1)").arg(m_project->layers.size()));
    }
    refresh();
}

void LayerListWidget::refresh() {
    if (!m_list) return;
    m_rebuilding = true;
    m_list->clear();
    if (!m_project) {
        m_rebuilding = false;
        return;
    }

    if (m_headerLbl) {
        m_headerLbl->setText(tr("STRATURI (%1)", "LAYERS (%1)").arg(m_project->layers.size()));
    }

    int selRow = -1;
    for (int i = 0; i < m_project->layers.size(); ++i) {
        const Layer &l = m_project->layers[i];
        const bool isSel = (l.id == m_selectedId);
        if (isSel) selRow = i;

        auto *item = new QListWidgetItem(m_list);
        item->setData(Qt::UserRole, l.id);
        item->setSizeHint(QSize(0, 32));

        auto *row = new QWidget;
        row->setStyleSheet(isSel ? QStringLiteral("background-color: #1B2738;")
                                 : QStringLiteral("background-color: transparent;"));
        auto *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 3, 0);
        rl->setSpacing(3);

        auto *stripe = new QWidget;
        stripe->setFixedWidth(3);
        stripe->setStyleSheet(QStringLiteral("background-color: %1;").arg(l.labelColor.name()));
        rl->addWidget(stripe);

        auto *typeIco = new QLabel;
        typeIco->setPixmap(iconForLayerType(l.type).pixmap(14, 14));
        typeIco->setFixedWidth(18);
        typeIco->setAlignment(Qt::AlignCenter);
        rl->addWidget(typeIco);

        const int fxCount = l.effectsSnapshot().activeCount();
        const int availNameW = fxCount > 0 ? 112 : 148;
        auto *nameLbl = new QLabel(fontMetrics().elidedText(l.name, Qt::ElideRight, availNameW));
        nameLbl->setToolTip(l.name);
        nameLbl->setStyleSheet(QStringLiteral("font-size: 11px; color: %1; font-weight: %2;")
                                   .arg(l.visible ? (isSel ? "#FFFFFF" : "#E7EDF7") : "#64748B")
                                   .arg(isSel ? "600" : "400"));
        nameLbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        rl->addWidget(nameLbl, 1);

        if (fxCount > 0) {
            auto *fxBadge = new QLabel(QStringLiteral("FX·%1").arg(fxCount));
            fxBadge->setStyleSheet(QStringLiteral(
                "font-size: 9px; font-weight: 700; color: #C4B5FD; "
                "background-color: rgba(139,92,246,0.22); border: 1px solid #8B5CF6; "
                "border-radius: 3px; padding: 0px 3px;"));
            rl->addWidget(fxBadge);
        }

        const QString lid = l.id;
        auto *eyeBtn = makeMiniIconBtn(l.visible ? QStringLiteral(":/icons/icon_eye.svg")
                                                 : QStringLiteral(":/icons/icon_eye_off.svg"),
                                       tr("Vizibilitate", "Visibility"));
        auto *lockBtn = makeMiniIconBtn(l.locked ? QStringLiteral(":/icons/icon_lock.svg")
                                                 : QStringLiteral(":/icons/icon_unlock.svg"),
                                        tr("Blochează", "Lock"));
        auto *soloBtn = makeMiniIconBtn(l.solo ? QStringLiteral(":/icons/icon_solo.svg")
                                               : QStringLiteral(":/icons/icon_solo_off.svg"),
                                        QStringLiteral("Solo"));

        connect(eyeBtn, &QToolButton::clicked, this, [this, lid]() { emit flagToggled(lid, LayerFlag::Visible); });
        connect(lockBtn, &QToolButton::clicked, this, [this, lid]() { emit flagToggled(lid, LayerFlag::Locked); });
        connect(soloBtn, &QToolButton::clicked, this, [this, lid]() { emit flagToggled(lid, LayerFlag::Solo); });

        rl->addWidget(eyeBtn);
        rl->addWidget(lockBtn);
        rl->addWidget(soloBtn);

        m_list->setItemWidget(item, row);
    }

    if (selRow >= 0) m_list->setCurrentRow(selRow);
    m_rebuilding = false;
}

} // namespace omamotion
