#include "parametric_panel.hpp"
#include "appearance_settings.hpp"
#include "authorization_dialog.hpp"
#include "window.hpp"
#include <QApplication>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace inspector {
namespace {
class BusyCursor {
public:
    BusyCursor() { QApplication::setOverrideCursor(Qt::WaitCursor); }
    ~BusyCursor() { QApplication::restoreOverrideCursor(); }
};
}
ParametricPanel::ParametricPanel(Window& window,QVBoxLayout& layout) : window_(window) {
    auto* bar=new QHBoxLayout;
    layout.insertLayout(1,bar);
    convert_=new QPushButton("Parametrise");
    convert_->setObjectName("parametrise");
    bar->addWidget(convert_);
    connect(convert_,&QPushButton::clicked,this,[this] { convert(true); });
    quality_=new QLabel;
    quality_->setObjectName("parametricQuality");
    quality_->setTextFormat(Qt::PlainText);
    bar->addWidget(quality_);

    const auto combo=[&](const char* caption,const char* name) {
        auto* widget=new QComboBox;
        widget->setObjectName(name);
        widget->setToolTip(caption);
        auto* label=new QLabel(caption);
        label->setBuddy(widget);
        bar->addWidget(label);
        bar->addWidget(widget);
        return widget;
    };
    mode_=combo("Layers","parametricMode");
    mode_->addItems({"Original","Combined","Parametric","Regenerated"});
    mode_->setItemData(1,"Original representation with parametric outlines and overlays",Qt::ToolTipRole);
    mode_->setItemData(3,"Complete qualified physical solid Sp",Qt::ToolTipRole);
    isolate_=combo("Constituent","parametricIsolation");
    pickTarget_=combo("Selection target","parametricPickTarget");
    pickTarget_->addItems({"Original","Parametric"});

    auto* visible=new QToolButton;
    visible->setText("Visibility");
    visible->setObjectName("parametricVisibility");
    visible->setPopupMode(QToolButton::InstantPopup);
    auto* menu=new QMenu(visible);
    visible->setMenu(menu);
    const auto toggle=[&](const char* title,const char* name,bool ParametricVisibility::*field) {
        auto* action=menu->addAction(title);
        action->setObjectName(name);
        action->setCheckable(true);
        action->setChecked(visibility_.*field);
        connect(action,&QAction::toggled,this,[this,field](bool checked) {
            visibility_.*field=checked;
            refreshViewport();
        });
        return action;
    };
    toggle("Principal","visiblePrincipal",&ParametricVisibility::principal);
    toggle("Additions","visibleAdditions",&ParametricVisibility::additions);
    toggle("Reductions","visibleReductions",&ParametricVisibility::reductions);
    menu->addSeparator();
    toggle("Constituent bodies","visibleBodies",&ParametricVisibility::bodies);
    toggle("Extrusion profiles","visibleProfiles",&ParametricVisibility::profiles);
    toggle("Extrusion vectors","visibleVectors",&ParametricVisibility::vectors);
    toggle("Labels","visibleLabels",&ParametricVisibility::labels);
    omission_=toggle("Omission","visibleOmission",&ParametricVisibility::omission);
    bar->addWidget(visible);
    bar->addStretch();
    dock_=new QDockWidget("Engineering Parameters",&window_);
    dock_->setObjectName("engineeringParameters");
    auto* content=new QWidget;
    auto* dockLayout=new QVBoxLayout(content);
    tree_=new QTreeWidget;
    tree_->setObjectName("parametricTree");
    tree_->setHeaderLabel("Parametric Element");
    dockLayout->addWidget(tree_,1);
    details_=new QPlainTextEdit;
    details_->setObjectName("parametricDetails");
    details_->setReadOnly(true);
    details_->setMinimumWidth(285);
    dockLayout->addWidget(details_,2);
    auto* label=new QLabel("Current original reduction");
    reduction_=new QComboBox;
    reduction_->setObjectName("originalReduction");
    label->setBuddy(reduction_);
    dockLayout->addWidget(label);
    dockLayout->addWidget(reduction_);
    auto* buttons=new QHBoxLayout;
    inspect_=new QPushButton("Inspect R");
    inspect_->setObjectName("inspectReduction");
    authorize_=new QPushButton;
    authorize_->setObjectName("authorizeReduction");
    buttons->addWidget(inspect_);
    buttons->addWidget(authorize_);
    dockLayout->addLayout(buttons);
    dock_->setWidget(content);
    window_.addDockWidget(Qt::RightDockWidgetArea,dock_);
    dock_->hide();
    auto* panel=new QToolButton;
    panel->setText("Engineering Parameters");
    panel->setObjectName("parametricPanelButton");
    panel->setCheckable(true);
    bar->addWidget(panel);
    connect(panel,&QToolButton::toggled,dock_,&QDockWidget::setVisible);
    connect(dock_,&QDockWidget::visibilityChanged,this,[panel](bool shown) {
        const QSignalBlocker block(panel);
        panel->setChecked(shown);
    });

    connect(mode_,&QComboBox::currentIndexChanged,this,[this] { updateControls();refreshViewport(); });
    connect(isolate_,&QComboBox::currentIndexChanged,this,[this] { refreshViewport(); });
    connect(pickTarget_,&QComboBox::currentIndexChanged,this,[this](int index) {
        updateControls();
        window_.select("",true);
        window_.viewport_->setParametricPickTarget(index==1);
    });
    connect(tree_,&QTreeWidget::currentItemChanged,this,[this](QTreeWidgetItem* item) {
        const auto row=item?std::find(rows_.begin(),rows_.end(),item):rows_.end();
        select(row==rows_.end()?std::nullopt:std::optional(model()->constituents.at(row-rows_.begin()).id),false);
    });
    connect(reduction_,&QComboBox::currentIndexChanged,this,[this] { updateControls(); });
    connect(inspect_,&QPushButton::clicked,this,&ParametricPanel::inspectReduction);
    connect(authorize_,&QPushButton::clicked,this,&ParametricPanel::changeAuthorization);
    window_.viewport_->parametricSelectionChanged=[this](auto id) { select(id,true); };
    window_.viewport_->parametricTooltip=[this](auto id) { return tooltip(id); };
    applyPreference();
    reset();
}
const QualifiedPresentation* ParametricPanel::model() const {
    if(result_.presentation && window_.document_ && result_.presentation->documentIdentity==window_.document_->identity)
        return &*result_.presentation;
    return nullptr;
}
ParametricMode ParametricPanel::mode() const {
    return model()?static_cast<ParametricMode>(mode_->currentIndex()):ParametricMode::Original;
}
void ParametricPanel::applyPreference() {
    automatic_=parametriseOnLoad(window_.preferences_);
    convert_->setVisible(!automatic_);
}
void ParametricPanel::reset() {
    basename_.clear();
    authorizedReductions_.clear();
    if(auto* request=openRequest_.data()) {
        openRequest_.clear();
        request->reject();
    }
    result_={};
    {
        QSignalBlocker block(mode_), reductionBlock(reduction_), omissionBlock(omission_);
        mode_->setCurrentIndex(0);
        reduction_->clear();
        omission_->setChecked(false);
        visibility_.omission=false;
    }
    showQuality(ConversionQuality::NotConverted);
    rebuildTree();
}
void ParametricPanel::loaded(const std::filesystem::path& basename) {
    basename_=basename;
    const auto& reductions=window_.document_->decomposition.reductions;
    {
        QSignalBlocker block(reduction_);
        for(std::size_t i=0;i<reductions.size();++i)
            reduction_->addItem(QString::fromStdString(referenceName({ConstructiveRole::Reduction,i})));
    }
    updateControls();
    if(automatic_) convert(true);
}
void ParametricPanel::showQuality(ConversionQuality state) {
    quality_->setText(QString::fromLatin1(qualityName(state)));
    const char* style="font-weight: 700; padding: 4px 8px; border-radius: 4px;";
    QString colors;
    switch(state) {
    case ConversionQuality::Exact: colors="background:#d7f3df;color:#14522b;";break;
    case ConversionQuality::AuthorizationRequired:
    case ConversionQuality::Conservative: colors="background:#ffe8ba;color:#593605;";break;
    case ConversionQuality::Failed: colors="background:#f9dbd9;color:#741c15;";break;
    default: break;
    }
    quality_->setStyleSheet(QString::fromLatin1(style)+colors);
    quality_->setToolTip(QString::fromStdString(result_.diagnostic));
}
void ParametricPanel::convert(bool offerRequest) {
    if(!window_.document_ || converting_ || openRequest_) return;
    const auto previousMode=mode();
    converting_=true;
    result_={};
    showQuality(ConversionQuality::Converting);
    rebuildTree();
    refreshViewport();
    dock_->show();
    {
        const BusyCursor busy;
        quality_->repaint();
        result_=convertForPresentation(*window_.document_,pathText(basename_),authorizedReductions_);
    }
    converting_=false;
    {
        const QSignalBlocker block(mode_);
        mode_->setCurrentIndex(static_cast<int>(model()?
            (previousMode==ParametricMode::Original?ParametricMode::Parametric:previousMode):ParametricMode::Original));
    }
    if(!result_.authorizationRequests.empty() && !requestFor(reduction_->currentIndex()))
        reduction_->setCurrentIndex(static_cast<int>(result_.authorizationRequests.front().reference.index));
    showQuality(result_.quality());
    rebuildTree();
    refreshViewport();
    if(model()) window_.viewport_->fit();
    if(offerRequest && requestFor(reduction_->currentIndex())) changeAuthorization();
}
void ParametricPanel::rebuildTree() {
    QSignalBlocker treeBlock(tree_), isolateBlock(isolate_);
    selected_.reset();
    rows_.clear();
    tree_->clear();
    isolate_->clear();
    isolate_->addItem("All");
    if(const auto* data=model()) {
        const auto& element=*data->translation.element;
        auto* root=new QTreeWidgetItem(tree_,{"Parametric Element"});
        new QTreeWidgetItem(root,{element.classification==smd_parametric::EngineeringClassification::Column?
                                  "Classification · Column":"Classification · Unclassified"});
        new QTreeWidgetItem(root,{"Family · RectangularPrism"});
        new QTreeWidgetItem(root,{QString::fromLatin1(qualityName(result_.quality()))});
        auto* principal=new QTreeWidgetItem(root,{"Bp · Principal"});
        auto* additions=new QTreeWidgetItem(root,{"Ap[] · Additions"});
        auto* reductions=new QTreeWidgetItem(root,{"Rp[] · Reductions"});
        auto* complete=new QTreeWidgetItem(root,{"Complete Element"});
        for(const auto& part:data->constituents) {
            auto* row=principal;
            const auto label=QString::fromStdString(constituentName(part.id));
            if(part.id.role!=ConstructiveRole::Principal) {
                auto* parent=part.id.role==ConstructiveRole::Addition?additions:reductions;
                row=new QTreeWidgetItem(parent,{label+" · "+QString::fromStdString(referenceName(*part.reference))});
            }
            rows_.push_back(row);
            isolate_->addItem(label);
        }
        tree_->expandAll();
        tree_->setCurrentItem(complete);
        details_->setPlainText(QString::fromStdString(describeQualification(*data)));
    } else {
        auto message=result_.diagnostic;
        if(!result_.authorizationRequests.empty())
            message+="\n\nSelect the original reduction and choose Review request… to inspect its evidence.";
        if(message.empty()) message=converting_?"Running GEO-04/05/06 qualification…":"Load a specimen and use Parametrise to see the engineering model.";
        details_->setPlainText(QString::fromStdString(message));
    }
    updateControls();
}
void ParametricPanel::updateControls() {
    const bool qualified=model()!=nullptr;
    const auto current=mode();
    convert_->setEnabled(!basename_.empty() && !converting_);
    mode_->setEnabled(qualified);
    isolate_->setEnabled(qualified && (current==ParametricMode::Combined || current==ParametricMode::Parametric));
    pickTarget_->setEnabled(qualified && current==ParametricMode::Combined);
    {
        QSignalBlocker block(pickTarget_);
        if(current!=ParametricMode::Combined)
            pickTarget_->setCurrentIndex(current==ParametricMode::Original?0:1);
    }
    omission_->setEnabled(qualified && model()->qualification.conservative.has_value());
    // Original choices stay available in Combined even if the geometry coincides.
    const bool original=current==ParametricMode::Combined || current==ParametricMode::Original;
    window_.representation_->setEnabled(original);
    window_.component_->setEnabled(original && !window_.display_.components.empty());
    const bool inspectOriginal=original && pickTarget_->currentIndex()==0;
    window_.pick_->setEnabled(inspectOriginal);
    window_.tree_->setEnabled(inspectOriginal);
    const int reduction=reduction_->currentIndex();
    inspect_->setEnabled(reduction>=0 && !converting_);
    const bool authorized=reduction>=0 && std::ranges::find(authorizedReductions_,std::size_t(reduction))!=authorizedReductions_.end();
    const bool available=requestFor(reduction)!=nullptr;
    authorize_->setEnabled(!converting_ && (authorized || available));
    authorize_->setText(authorized?"Withdraw":"Review request…");
    authorize_->setToolTip(authorized?"Withdraw approval for the selected original reduction.":
                          "Review available conservative evidence for the selected original reduction.");
}
void ParametricPanel::refreshViewport() {
    if(!window_.document_) return;
    updateControls();
    auto current=mode();
    ParametricDisplay display;
    if(const auto* data=model()) {
        const int isolated=isolate_->currentIndex()-1;
        const auto id=isolated>=0?std::optional(data->constituents.at(isolated).id):std::nullopt;
        try {
            display=prepareParametricDisplay(*data,current,visibility_,id);
        } catch(const std::exception& e) {
            result_={std::nullopt,{},std::string("Prepare presentation: ")+e.what()};
        }
        if(!model()) {
            current=ParametricMode::Original;
            {
                const QSignalBlocker block(mode_);
                mode_->setCurrentIndex(0);
            }
            showQuality(result_.quality());
            rebuildTree();
        }
    }
    const bool original=current==ParametricMode::Original || current==ParametricMode::Combined;
    window_.viewport_->showLayers(original?&window_.display_:nullptr,window_.component_->currentIndex()-1,
                                  std::move(display),current,pickTarget_->currentIndex()==1,selected_);
    if(original && !window_.selected_.empty()) window_.viewport_->select(window_.selected_);
}
void ParametricPanel::select(std::optional<ConstituentId> id,bool fromViewport) {
    const auto* data=model();
    if(!data) return;
    if(id && !window_.selected_.empty()) window_.select("",true);
    selected_=id;
    window_.viewport_->setParametricSelection(id);
    for(std::size_t i=0;id && i<data->constituents.size();++i) {
        if(data->constituents[i].id!=*id) continue;
        if(fromViewport) {
            QSignalBlocker block(tree_);
            tree_->setCurrentItem(rows_.at(i));
            tree_->scrollToItem(rows_.at(i));
        }
        details_->setPlainText(QString::fromStdString(describeConstituent(*data,data->constituents[i])));
        return;
    }
    if(fromViewport) {
        QSignalBlocker block(tree_);
        tree_->setCurrentItem(nullptr);
    }
    details_->setPlainText(QString::fromStdString(describeQualification(*data)));
}
void ParametricPanel::clearSelection() {
    if(selected_) select(std::nullopt,true);
}
QString ParametricPanel::tooltip(ConstituentId id) const {
    if(const auto* data=model())
        for(const auto& part:data->constituents)
            if(part.id==id) return QString::fromStdString(describeConstituent(*data,part));
    return {};
}
void ParametricPanel::inspectReduction() {
    const int index=reduction_->currentIndex();
    if(!window_.document_ || index<0) return;
    mode_->setCurrentIndex(static_cast<int>(ParametricMode::Original));
    window_.representation_->setCurrentIndex(static_cast<int>(Representation::Reductions));
    window_.component_->setCurrentIndex(index+1);
    window_.viewport_->fit();
}
const AuthorizationProposal* ParametricPanel::requestFor(int reductionIndex) const {
    if(reductionIndex<0 || !window_.document_) return nullptr;
    for(const auto& proposal:result_.authorizationRequests)
        if(proposal.reference.index==static_cast<std::size_t>(reductionIndex) &&
           proposal.documentIdentity==window_.document_->identity) return &proposal;
    return nullptr;
}
void ParametricPanel::changeAuthorization() {
    const auto doc=window_.document_;
    const int index=reduction_->currentIndex();
    if(!doc || index<0 || converting_ || openRequest_) return;
    const auto ref=static_cast<std::size_t>(index);
    const auto found=std::ranges::find(authorizedReductions_,ref);
    if(found!=authorizedReductions_.end()) {
        authorizedReductions_.erase(found);
        convert(false);
        return;
    }
    const auto* proposal=requestFor(index);
    if(!proposal) return;
    AuthorizationDialog request(*doc,*proposal,window_.activePath_,&window_);
    openRequest_=&request;
    const auto decision=request.exec();
    if(openRequest_==&request) openRequest_.clear();
    if(decision!=QDialog::Accepted || doc!=window_.document_) return;
    authorizedReductions_.push_back(ref);
    convert(false);
}
} // namespace inspector
