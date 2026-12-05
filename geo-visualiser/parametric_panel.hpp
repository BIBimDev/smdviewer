#pragma once
#include "parametric_model.hpp"
#include <QObject>
#include <QPointer>
#include <QString>

class QAction;
class QComboBox;
class QDockWidget;
class QDialog;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;

namespace inspector {
class Window;

class ParametricPanel : public QObject {
public:
    ParametricPanel(Window&,QVBoxLayout&);
    void reset();
    void loaded(const std::filesystem::path& basename);
    void applyPreference();
    void refreshViewport();
    void clearSelection();
private:
    friend struct ParametricWindowProbe;
    const QualifiedPresentation* model() const;
    ParametricMode mode() const;
    void convert(bool offerRequest);
    const AuthorizationProposal* requestFor(int reductionIndex) const;
    void showQuality(ConversionQuality);
    void rebuildTree();
    void select(std::optional<ConstituentId>,bool fromViewport);
    void updateControls();
    void inspectReduction();
    void changeAuthorization();
    QString tooltip(ConstituentId) const;

    Window& window_;
    ConversionResult result_;
    std::filesystem::path basename_;
    std::vector<std::size_t> authorizedReductions_;
    ParametricVisibility visibility_;
    bool automatic_=false, converting_=false;
    QPointer<QDialog> openRequest_;
    std::optional<ConstituentId> selected_;
    std::vector<QTreeWidgetItem*> rows_;
    QDockWidget* dock_;
    QTreeWidget* tree_;
    QPlainTextEdit* details_;
    QLabel* quality_;
    QComboBox *mode_, *pickTarget_, *isolate_, *reduction_;
    QPushButton *convert_, *authorize_, *inspect_;
    QAction* omission_;
};
} // namespace inspector
