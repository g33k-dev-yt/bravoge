#pragma once

#include <QDialog>

namespace bravoge {

/// About box. Carries the exact product line and states plainly what this
/// version can and cannot do.
class AboutDialog : public QDialog {
    Q_OBJECT

public:
    explicit AboutDialog(QWidget *parent = nullptr);
};

} // namespace bravoge
