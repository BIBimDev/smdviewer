#pragma once
#include "parametric_model.hpp"
#include <QDialog>

namespace inspector {
class AuthorizationDialog final : public QDialog {
public:
    AuthorizationDialog(const Document&, AuthorizationProposal, const QString& specimenPath, QWidget* parent);
private:
    void preview();
    const Document& document_;
    AuthorizationProposal proposal_;
};
} // namespace inspector
