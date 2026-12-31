#pragma once

#include "model.hpp"
#include <QDialog>

namespace omamotion {

class CompSettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit CompSettingsDialog(const CompSettings &current, QWidget *parent = nullptr);
    CompSettings resultSettings() const { return m_result; }

private:
    CompSettings m_result;
};

} // namespace omamotion
