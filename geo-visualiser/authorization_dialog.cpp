#include "authorization_dialog.hpp"
#include "viewport.hpp"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace inspector {
namespace {
QString evidenceText(const AuthorizationProposal& proposal,bool fullPrecision) {
    const QLocale locale(QLocale::English,QLocale::UnitedStates);
    const auto number=[&](double value,int decimals=0) {
        if(fullPrecision) return QString::number(value,'g',17);
        if(decimals) return locale.toString(value,'f',decimals);
        // Group large dimensions and volumes. Retain significant figures for
        // small values and make the exact displayed input available on demand.
        return locale.toString(value,'g',12);
    };
    const auto& p=proposal.parameters;
    const auto& e=proposal.evidence;
    const auto axis=p.axis==smd_parametric::ExtrusionAxis::X?"+X":"+Y";
    QString text=QString(
        "Original reduction volume    %1 mm³\n"
        "Proposed profile             %2 × %3 mm\n"
        "Proposed extrusion           %4 · %5 mm\n"
        "Proposed envelope volume     %6 mm³\n"
        "Additional concrete omitted  %7 mm³\n"
        "Increase relative to Ri      %8 %\n"
        "Individual omission bodies   %9\n")
        .arg(number(e.originalVolumeMm3),number(p.type.bxMm),number(p.type.byMm),QString::fromLatin1(axis),
             number(p.lengthMm),number(e.envelopeVolumeMm3),number(e.residualVolumeMm3),
             number(proposal.reductionIncreasePercent(),3),locale.toString(qulonglong(e.residuals.size())));
    for(std::size_t i=0;i<e.residuals.size();++i) {
        const auto& piece=e.residuals[i];
        text+=QString("  %1 · %2 mm³").arg(i+1).arg(number(piece.volumeMm3));
        if(piece.minusULateralOffsetMm) text+=" · −U max "+number(*piece.minusULateralOffsetMm)+" mm";
        if(piece.plusULateralOffsetMm) text+=" · +U max "+number(*piece.plusULateralOffsetMm)+" mm";
        text+='\n';
    }
    return text;
}
}
AuthorizationDialog::AuthorizationDialog(const Document& document,AuthorizationProposal proposal,
                                         const QString& specimenPath,QWidget* parent)
    : QDialog(parent),document_(document),proposal_(std::move(proposal)) {
    setObjectName("conservativeAuthorization");
    setWindowTitle("Conservative reduction authorization");
    auto* layout=new QVBoxLayout(this);
    auto* title=new QLabel(QFileInfo(specimenPath).fileName()+"  ·  "+QString::fromStdString(referenceName(proposal_.reference)));
    title->setObjectName("authorizationReference");
    title->setTextFormat(Qt::PlainText);
    title->setToolTip(specimenPath);
    title->setWordWrap(true);
    layout->addWidget(title);
    auto* notice=new QLabel("The rectangular envelope removes additional concrete from the physical element. "
                            "Authorization applies to this reduction in the current specimen. "
                            "Structural and manufacturing approval remain separate.");
    notice->setWordWrap(true);
    layout->addWidget(notice);

    auto* evidence=new QPlainTextEdit(evidenceText(proposal_,false));
    evidence->setObjectName("authorizationEvidence");
    evidence->setReadOnly(true);
    evidence->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    evidence->setMinimumHeight(225);
    layout->addWidget(evidence);
    auto* precision=new QCheckBox("Full precision");
    precision->setObjectName("authorizationPrecision");
    layout->addWidget(precision);
    connect(precision,&QCheckBox::toggled,this,[this,evidence](bool full) {
        evidence->setPlainText(evidenceText(proposal_,full));
    });

    auto* buttons=new QDialogButtonBox;
    auto* previewButton=buttons->addButton("Preview geometry",QDialogButtonBox::ActionRole);
    auto* declineButton=buttons->addButton("Decline",QDialogButtonBox::RejectRole);
    auto* authorizeButton=buttons->addButton("Authorize",QDialogButtonBox::AcceptRole);
    previewButton->setObjectName("previewAuthorization");
    declineButton->setObjectName("declineAuthorization");
    authorizeButton->setObjectName("confirmAuthorization");
    authorizeButton->setAutoDefault(false);
    declineButton->setDefault(true);
    connect(previewButton,&QPushButton::clicked,this,&AuthorizationDialog::preview);
    connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    layout->addWidget(buttons);
    resize(650,390);
}
void AuthorizationDialog::preview() {
    QDialog dialog(this);
    dialog.setObjectName("authorizationPreview");
    dialog.setWindowTitle("PREVIEW — NOT AUTHORIZED");
    connect(this,&QDialog::finished,&dialog,&QDialog::reject);
    auto* layout=new QVBoxLayout(&dialog);
    auto* title=new QLabel("PREVIEW — NOT AUTHORIZED  ·  "+QString::fromStdString(referenceName(proposal_.reference)));
    title->setObjectName("authorizationPreviewTitle");
    title->setStyleSheet("font-weight: 700; padding: 6px; background:#ffe8ba; color:#593605;");
    layout->addWidget(title);
    auto* status=new QLabel;
    status->setObjectName("authorizationPreviewError");
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    status->hide();
    layout->addWidget(status);

    ParametricDisplay scene;
    try {
        scene=prepareAuthorizationPreview(document_,proposal_);
    } catch(const std::exception& e) {
        status->setText("Preview unavailable: "+QString::fromUtf8(e.what()));
        status->show();
    }
    auto viewport=std::make_unique<Viewport>();
    viewport->setObjectName("authorizationPreviewViewport");
    auto* legend=new QHBoxLayout;
    layout->addLayout(legend);
    const auto checkbox=[&](const char* label,const char* name) {
        auto* box=new QCheckBox(label);
        box->setObjectName(name);
        box->setChecked(true);
        legend->addWidget(box);
        return box;
    };
    auto* original=checkbox("Ri · cyan outline","previewOriginal");
    auto* envelope=checkbox("Rh · transparent envelope","previewEnvelope");
    auto* omission=checkbox("Oi · amber omission","previewOmission");
    const auto display=[&] {
        auto visible=scene;
        std::erase_if(visible.objects,[&](const auto& object) {
            switch(object.graphic) {
            case ParametricGraphic::PreviewOriginal: return !original->isChecked();
            case ParametricGraphic::PreviewEnvelope: return !envelope->isChecked();
            default: return !omission->isChecked();
            }
        });
        viewport->showLayers(nullptr,-1,std::move(visible),ParametricMode::Original,false,{});
    };
    for(auto* box:{original,envelope,omission}) connect(box,&QCheckBox::toggled,&dialog,[&] { display(); });
    viewport->failed=[&](const std::string& error) {
        status->setText("Preview unavailable: "+QString::fromStdString(error));
        status->show();
    };
    display();
    layout->addWidget(viewport.get(),1);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->button(QDialogButtonBox::Close)->setObjectName("closeAuthorizationPreview");
    auto* fit=buttons->addButton("Fit",QDialogButtonBox::ActionRole);
    connect(fit,&QPushButton::clicked,viewport.get(),&Viewport::fit);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    layout->addWidget(buttons);
    dialog.resize(785,720);
    if(scene.objects.empty()) {
        viewport->hide();
        for(auto* box:{original,envelope,omission}) box->setEnabled(false);
        fit->setEnabled(false);
    }
    dialog.exec();
}
} // namespace inspector
