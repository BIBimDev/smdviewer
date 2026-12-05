#include "viewport.hpp"
#include <Graphic3d_ArrayOfSegments.hxx>
#include <Graphic3d_Group.hxx>
#include <Graphic3d_TransformPers.hxx>
#include <Prs3d_Presentation.hxx>
#include <Select3D_SensitiveBox.hxx>
#include <SelectMgr_Selection.hxx>
#include <QFont>
#include <QPainterPath>
#include <Prs3d_Drawer.hxx>
#include <Prs3d_IsoAspect.hxx>
#include <Prs3d_LineAspect.hxx>
#include <QToolTip>

namespace inspector {
namespace {
// Use Qt glyph outlines so labels remain available with FreeType disabled in
// OCCT. Transform persistence anchors each label to its real extrusion tip.
class ConstituentLabel final : public AIS_InteractiveObject {
public:
    ConstituentLabel(const ParametricDisplay::Object& graphic,double ratio) {
        SetInfiniteState(true);
        SetTransformPersistence(new Graphic3d_TransformPers(Graphic3d_TMF_ZoomRotatePers,graphic.anchor));
        QFont font;
        font.setPixelSize(qRound(16*ratio));
        font.setBold(true);
        QPainterPath text;
        text.addText(QPointF(6*ratio,-5*ratio),font,QString::fromStdString(graphic.label));
        const auto extent=text.boundingRect();
        bounds_.Update(extent.left(),-extent.bottom(),0,extent.right(),-extent.top(),0);
        const auto polygons=text.toSubpathPolygons();
        int count=0;
        for(const auto& polygon:polygons) count+=2*(polygon.size()-1);
        strokes_=new Graphic3d_ArrayOfSegments(count);
        for(const auto& polygon:polygons)
            for(qsizetype i=1;i<polygon.size();++i) {
                strokes_->AddVertex(gp_Pnt(polygon[i-1].x(),-polygon[i-1].y(),0));
                strokes_->AddVertex(gp_Pnt(polygon[i].x(),-polygon[i].y(),0));
            }
    }
    void setAccent(const Quantity_Color& color) { color_=color;SetToUpdate(); }
    void Compute(const occ::handle<PrsMgr_PresentationManager>&,
                 const occ::handle<Prs3d_Presentation>& presentation,int) override {
        for(const bool halo:{true,false}) {
            auto group=presentation->NewGroup();
            const auto color=halo?Quantity_Color(0.08,0.10,0.14,Quantity_TOC_sRGB):color_;
            group->SetGroupPrimitivesAspect((new Prs3d_LineAspect(color,Aspect_TOL_SOLID,halo?3.0:1.1))->Aspect());
            group->AddPrimitiveArray(strokes_);
        }
    }
    void ComputeSelection(const occ::handle<SelectMgr_Selection>& selection,int) override {
        occ::handle<SelectMgr_EntityOwner> owner=new SelectMgr_EntityOwner(this);
        selection->Add(new Select3D_SensitiveBox(owner,bounds_));
    }
private:
    Quantity_Color color_=Quantity_NOC_WHITE;
    Bnd_Box bounds_;
    occ::handle<Graphic3d_ArrayOfSegments> strokes_;
};

Quantity_Color accent(const ParametricDisplay::Object& graphic) {
    if(graphic.graphic==ParametricGraphic::Omission) return {1.0,0.55,0.08,Quantity_TOC_sRGB};
    if(graphic.graphic==ParametricGraphic::PreviewOriginal) return {0.35,0.95,0.98,Quantity_TOC_sRGB};
    if(graphic.graphic==ParametricGraphic::PreviewEnvelope) return {0.56,0.68,0.91,Quantity_TOC_sRGB};
    if(!graphic.id) return {0.66,0.75,0.85,Quantity_TOC_sRGB};
    switch(graphic.id->role) {
    case ConstructiveRole::Principal: return {0.27,0.72,1.0,Quantity_TOC_sRGB};
    case ConstructiveRole::Addition: return {0.33,0.92,0.56,Quantity_TOC_sRGB};
    case ConstructiveRole::Reduction: return {1.0,0.39,0.43,Quantity_TOC_sRGB};
    }
    return Quantity_NOC_WHITE;
}
}
void Viewport::showLayers(const Display* original,int originalIsolation,ParametricDisplay display,
                          ParametricMode mode,bool pickParametric,std::optional<ConstituentId> selection) {
    dismissParametricTooltip();
    display_=original;
    isolated_=originalIsolation;
    parametricDisplay_=std::move(display);
    parametricMode_=mode;
    pickParametric_=pickParametric;
    parametricSelection_=selection;
    guard([&] { populate(false); });
}
void Viewport::populateParametric() {
    parametricObjects_.clear();
    parametricObjects_.reserve(parametricDisplay_.objects.size());
    for(std::size_t i=0;i<parametricDisplay_.objects.size();++i) {
        const auto& graphic=parametricDisplay_.objects[i];
        if(graphic.graphic==ParametricGraphic::Label) {
            occ::handle<ConstituentLabel> label=new ConstituentLabel(graphic,devicePixelRatioF());
            label->SetZLayer(parametricOverlay_);
            context_->Display(label,0,-1,false);
            context_->Load(label,-1);
            parametricObjects_.push_back({i,label});
        } else {
            occ::handle<AIS_Shape> shape=new AIS_Shape(graphic.shape);
            shape->Attributes()->SetIsoOnPlane(false);
            shape->Attributes()->SetUIsoAspect(new Prs3d_IsoAspect(Quantity_NOC_BLACK,Aspect_TOL_SOLID,1,0));
            shape->Attributes()->SetVIsoAspect(new Prs3d_IsoAspect(Quantity_NOC_BLACK,Aspect_TOL_SOLID,1,0));
            shape->Attributes()->SetFaceBoundaryDraw(true);
            if(graphic.graphic==ParametricGraphic::PreviewOriginal ||
               graphic.graphic==ParametricGraphic::Vector || graphic.graphic==ParametricGraphic::Profile ||
               (graphic.graphic==ParametricGraphic::Body && parametricMode_==ParametricMode::Combined))
                shape->SetZLayer(parametricOverlay_);
            context_->Display(shape,AIS_WireFrame,-1,false);
            if(graphic.id) context_->Load(shape,-1);
            parametricObjects_.push_back({i,shape});
        }
        styleParametric(parametricObjects_.back());
    }
}
void Viewport::styleParametric(const ParametricObject& object) {
    const auto& graphic=parametricDisplay_.objects[object.index];
    const bool selected=graphic.id && graphic.id==parametricSelection_;
    const auto color=selected?Quantity_Color(Quantity_NOC_YELLOW):accent(graphic);
    const auto shape=occ::down_cast<AIS_Shape>(object.ais);
    if(shape.IsNull()) {
        auto label=occ::down_cast<ConstituentLabel>(object.ais);
        label->setAccent(color);
        context_->Redisplay(label,false);
        return;
    }
    const bool profile=graphic.graphic==ParametricGraphic::Profile;
    const bool vector=graphic.graphic==ParametricGraphic::Vector;
    const bool body=graphic.graphic==ParametricGraphic::Body;
    const bool regenerated=graphic.graphic==ParametricGraphic::Regenerated;
    const bool wire=vector || graphic.graphic==ParametricGraphic::PreviewOriginal || (body && parametricMode_==ParametricMode::Combined) ||
                    ((body || regenerated) && style_==DisplayStyle::Wireframe);
    auto fill=accent(graphic);
    if(body && graphic.id->role==ConstructiveRole::Principal && !wire)
        fill=Quantity_Color(0.68,0.70,0.73,Quantity_TOC_sRGB);
    const occ::handle<Prs3d_LineAspect> line=new Prs3d_LineAspect(color,Aspect_TOL_SOLID,selected?4.0:vector?3.0:2.0);
    context_->SetColor(shape,fill,false);
    const auto& attributes=shape->Attributes();
    attributes->SetFaceBoundaryAspect(line);
    attributes->SetLineAspect(line);
    attributes->SetWireAspect(line);
    attributes->SetFreeBoundaryAspect(line);
    attributes->SetUnFreeBoundaryAspect(line);
    context_->SetDisplayMode(shape,wire?AIS_WireFrame:AIS_Shaded,false);
    double transparency=0.0;
    if(profile) transparency=0.35;
    else if(body) transparency=style_==DisplayStyle::Transparent?transparency_:0.65;
    else if(regenerated) transparency=style_==DisplayStyle::Transparent?transparency_:0.0;
    else if(graphic.graphic==ParametricGraphic::PreviewEnvelope) transparency=0.78;
    else if(graphic.graphic==ParametricGraphic::Omission) transparency=0.16;
    if(wire) transparency=0.0;
    context_->SetTransparency(shape,transparency,false);
    context_->Redisplay(shape,false);
}
void Viewport::activateParametric() {
    for(const auto& object:parametricObjects_) {
        context_->Deactivate(object.ais);
        const auto& graphic=parametricDisplay_.objects[object.index];
        if(pickParametric_ && graphic.id)
            context_->Activate(object.ais,0);
    }
}
std::optional<ConstituentId> Viewport::parametricOwner(const occ::handle<SelectMgr_EntityOwner>& owner) const {
    if(owner.IsNull()) return {};
    for(const auto& object:parametricObjects_)
        if(owner->Selectable()==object.ais) return parametricDisplay_.objects[object.index].id;
    return {};
}
void Viewport::setParametricSelection(std::optional<ConstituentId> id) {
    if(parametricSelection_==id) return;
    const auto previous=parametricSelection_;
    parametricSelection_=id;
    guard([&] {
        for(const auto& object:parametricObjects_) {
            const auto current=parametricDisplay_.objects[object.index].id;
            if(current && (current==id || current==previous)) styleParametric(object);
        }
        redraw();
    });
}
void Viewport::setParametricPickTarget(bool parametric) {
    if(pickParametric_==parametric) return;
    pickParametric_=parametric;
    dismissParametricTooltip();
    guard([&] { activate();redraw(); });
}
void Viewport::hoverParametric(const QPoint& global,bool overCube) {
    const auto id=!overCube && pickParametric_ && context_->HasDetected()?
        parametricOwner(context_->DetectedOwner()):std::nullopt;
    parametricHoverPoint_=global;
    if(id==hoveredConstituent_) return;
    dismissParametricTooltip();
    hoveredConstituent_=id;
    if(id) parametricHoverTimer_.start();
}
void Viewport::dismissParametricTooltip() {
    parametricHoverTimer_.stop();
    if(hoveredConstituent_) QToolTip::hideText();
    hoveredConstituent_.reset();
}
} // namespace inspector
