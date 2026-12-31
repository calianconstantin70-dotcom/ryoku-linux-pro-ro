#pragma once

#include "model.hpp"

#include <QLabel>
#include <QListWidget>
#include <QWidget>

namespace omamotion {

/**
 * Widget compact de stivă de straturi (OmaTools Dark Studio).
 * - Bandă cromatică + icon SVG tip strat + nume editabil + badge efecte active
 * - Butoane SVG fine pentru Vizibil / Blocat / Solo
 * - Bare compacte jos pentru Adaugă / Duplică / Sus / Jos / Șterge
 */
class LayerListWidget : public QWidget {
    Q_OBJECT
public:
    explicit LayerListWidget(QWidget *parent = nullptr);

    void setProject(const MotionProject *project);
    void setSelectedLayerId(const QString &id);
    void refresh();
    void retranslate();

signals:
    void layerSelected(const QString &id);
    void flagToggled(const QString &id, LayerFlag flag);
    void renameRequested(const QString &id, const QString &newName);
    void addRequested(LayerType type);
    void duplicateRequested();
    void deleteRequested();
    void reorderRequested(int delta);

private:
    const MotionProject *m_project = nullptr;
    QString m_selectedId;
    QListWidget *m_list = nullptr;
    QLabel *m_headerLbl = nullptr;
    bool m_rebuilding = false;
};

} // namespace omamotion
