#include "parametric_test_support.hpp"
#include "smd_geometry/export.hpp"
#include <QTemporaryDir>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRep_Tool.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <algorithm>
#include <iostream>

using namespace inspector;
using namespace inspector::parametric_test;
using namespace smd_parametric;
namespace {
const auto principalId=ConstituentId{ConstructiveRole::Principal};
void checkSection(const GeneratingSection& section,const gp_Pnt& start,const gp_Pnt& tip,
                  const std::array<gp_Pnt,4>& corners) {
    point(section.centre,start,"profile start with principal origin applied once");
    point(section.tip,tip,"full-length vector endpoint");
    for(std::size_t i=0;i<corners.size();++i) point(section.corners[i],corners[i],"ordered profile corner");
    require(section.u.Crossed(section.v).IsEqual(section.w,1e-12),"section uses a right-handed frame");
}
void checkDrawnSection(const ParametricDisplay& display,const GeneratingSection& section,ConstituentId id,
                       double expectedArea) {
    const ParametricDisplay::Object* profile=nullptr;
    const ParametricDisplay::Object* vector=nullptr;
    for(const auto& graphic:display.objects) {
        require(graphic.id==id,"every isolated graphic retains constituent identity");
        if(graphic.graphic==ParametricGraphic::Profile) profile=&graphic;
        if(graphic.graphic==ParametricGraphic::Vector) vector=&graphic;
    }
    require(profile && vector,"isolated profile and vector");
    require(profile->shape.ShapeType()==TopAbs_FACE,"filled generating section");
    GProp_GProps area;
    BRepGProp::SurfaceProperties(profile->shape,area);
    close(area.Mass(),expectedArea,"actual profile area");
    int wings=0,shafts=0;
    for(TopExp_Explorer edges(vector->shape,TopAbs_EDGE);edges.More();edges.Next()) {
        TopoDS_Vertex first,last;
        TopExp::Vertices(TopoDS::Edge(edges.Current()),first,last);
        point(BRep_Tool::Pnt(last),section.tip,"shaft and decorative wing terminate at full endpoint");
        if(BRep_Tool::Pnt(first).Distance(section.centre)<1e-7) ++shafts;
        else ++wings;
    }
    require(shafts==1 && wings==4,"arrow has one complete shaft and four wings");
}
void frames() {
    const RectangularPrismInstance p{{8.5,5.25},301.125,{10.25,-20.5,30.75}};
    checkSection(generatingSection(p),{10.25,-20.5,30.75},{10.25,-20.5,331.875},
                 {{{6,-23.125,30.75},{14.5,-23.125,30.75},{14.5,-17.875,30.75},{6,-17.875,30.75}}});
    QualifiedPresentation synthetic;
    synthetic.constituents.push_back({principalId,{},generatingSection(p),regenerateRectangularPrism(p)});
    checkDrawnSection(prepareParametricDisplay(synthetic,ParametricMode::Parametric,{},principalId),
                      synthetic.constituents.front().section,principalId,44.625);
    ParametricVisibility shaftOnly;
    shaftOnly.bodies=false;
    shaftOnly.profiles=false;
    const auto shaft=prepareParametricDisplay(synthetic,ParametricMode::Parametric,shaftOnly,principalId);
    point(shaft.foreground.CornerMin(),{10.25,-20.5,30.75},"fit excludes decorative arrow wings and labels");
    point(shaft.foreground.CornerMax(),{10.25,-20.5,331.875},"fit retains complete vector extent");
    for(auto role:{ConstructiveRole::Addition,ConstructiveRole::Reduction}) {
        for(auto axis:{ExtrusionAxis::X,ExtrusionAxis::Y}) {
            const RectangularFeatureInstance f{{4.5,2.75},6.125,{2.375,-3.25,40.125},axis,GeometricFidelity::Exact};
            const auto section=generatingSection(p,&f);
            if(axis==ExtrusionAxis::X) {
                checkSection(section,{12.625,-23.75,70.875},{18.75,-23.75,70.875},
                             {{{12.625,-26,69.5},{12.625,-21.5,69.5},{12.625,-21.5,72.25},{12.625,-26,72.25}}});
            } else {
                checkSection(section,{12.625,-23.75,70.875},{12.625,-17.625,70.875},
                             {{{10.375,-23.75,72.25},{14.875,-23.75,72.25},{14.875,-23.75,69.5},{10.375,-23.75,69.5}}});
            }
            const auto id=ConstituentId{role,0};
            synthetic.constituents.resize(1);
            synthetic.constituents.push_back({id,FeatureReference{role,3},section,regenerateRectangularFeature(f,p)});
            checkDrawnSection(prepareParametricDisplay(synthetic,ParametricMode::Parametric,{},id),section,id,12.375);
        }
    }
}
TopoDS_Solid triangle(std::array<gp_Pnt,3> points) {
    BRepBuilderAPI_MakePolygon wire;
    for(const auto& point:points) wire.Add(point);
    wire.Close();
    return TopoDS::Solid(BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(wire.Wire()).Face(),gp_Vec(0,300,0)).Shape());
}
void checkS6(const QualifiedPresentation& model) {
    const auto& c=*model.qualification.conservative;
    require(c.individualOmissions.size()==1 && c.individualOmissions[0].reference.index==0,"S6 independent R[0] correspondence");
    close(c.omittedVolumeMm3,5'130'000,"S6 whole omission",1e-5);
    ParametricVisibility visibility;
    visibility.omission=true;
    visibility.reductions=false;
    const auto overlay=prepareParametricDisplay(model,ParametricMode::Combined,visibility,{});
    require(std::ranges::count_if(overlay.objects,[](const auto& item) {
        return item.graphic==ParametricGraphic::Omission;
    })==2,"omission visibility independent of reduction operands");
    visibility.reductions=true;
    const auto regenerated=prepareParametricDisplay(model,ParametricMode::Regenerated,visibility,{});
    require(regenerated.objects.size()==3,"Sp plus two whole omission solids");
    const auto isolated=prepareParametricDisplay(model,ParametricMode::Parametric,visibility,ConstituentId{ConstructiveRole::Reduction});
    require(isolated.objects.size()==6,"Rp,1 graphics plus two individual omission solids");
    const std::array expected{
        triangle({{{-110,-250,9380},{-90,-250,9380},{-110,-250,10235}}}),
        triangle({{{110,-250,9380},{90,-250,9380},{110,-250,10235}}})};
    for(const auto& display:{&regenerated,&isolated}) {
        std::array<bool,2> found{};
        for(const auto& graphic:display->objects) {
            if(graphic.graphic!=ParametricGraphic::Omission) continue;
            require(graphic.id==ConstituentId{ConstructiveRole::Reduction},"omission identifies Rp,1");
            require(graphic.omission && graphic.omission->solidIndex<2 &&
                    graphic.omission->reference.has_value()==(display==&isolated),
                    "whole and individual omission graphics preserve their qualification identities");
            bool matched=false;
            for(std::size_t i=0;i<expected.size();++i) {
                if(found[i]) continue;
                try {
                    smd_geometry::verifySolidEquivalence(expected[i],TopoDS::Solid(graphic.shape));
                } catch(const std::runtime_error&) { continue; }
                found[i]=matched=true;
                break;
            }
            require(matched,"each displayed S6 omission matches one independently constructed triangle prism");
        }
        require(found[0] && found[1],"both S6 triangular prism omissions are displayed");
    }
    const auto info=describeConstituent(model,model.constituents.back());
    require(info.find("220 × 855 mm")!=std::string::npos && info.find("(0, 300, 0)")!=std::string::npos &&
            info.find("Original reference: R[0]")!=std::string::npos && info.find("lateral 20")!=std::string::npos,"S6 parameter and evidence tooltip");
}
struct Specimen {
    const char* file;
    std::size_t additions,reductions;
    ConversionQuality quality;
    bool authorize=false;
    FeatureFailure expectedFailure=FeatureFailure::UnsupportedFamily;
};
constexpr auto exact=ConversionQuality::Exact;
constexpr auto failed=ConversionQuality::Failed;
constexpr Specimen registry[]{
    {plain,0,0,exact},
    {pocket,0,1,exact},
    {"COL_PLAIN_SINGLE-CORBEL.smd",1,0,exact},
    {"COL_PLAIN_HALF-CORBEL.smd",1,0,exact},
    {combined,1,1,exact},
    {fourSides,9,0,exact},
    {"COL_SINGLEPOCKET_2-SIDES-VARIABLECORBEL.smd",2,1,exact},
    {s6,2,1,failed,false,FeatureFailure::MissingAuthorization},
    {s6,2,1,ConversionQuality::Conservative,true},
    {"COL_1-POCKET_1-SIDECUT-HEAD_2-SIDES-VARIABLECORBEL.smd",2,2,failed},
    {"COL_SINGLESIDE-CUT-HEAD_2-SIDES-CRANECORBEL.smd",2,1,failed},
    {"COL_SINGLESIDE-CUT-HEAD_3-SIDES-VARIABLECORBEL.smd",3,1,failed},
    {"COL_STEPPED-HEAD_3-SIDES_DOUBLE-CORBEL.smd",6,1,failed,false,FeatureFailure::MissingAuthorization},
    {"COL_PLAIN_WIDE-HEAD.smd",2,0,failed},
};
void specimen(const Specimen& spec,const fs::path& directory) {
    const auto file=directory/spec.file;
    const auto bytes=fileBytes(file);
    const auto document=loadDocument(file);
    require(document->decomposition.extensions.size()==spec.additions && document->decomposition.reductions.size()==spec.reductions,
            "original constituent counts");
    const auto before=geometryBytes(*document);
    const std::array<std::size_t,1> authorization{0};
    const auto start=std::chrono::steady_clock::now();
    const auto result=convertForPresentation(*document,pathText(file.filename()),
        spec.authorize?std::span<const std::size_t>(authorization):std::span<const std::size_t>{});
    const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    require(result.quality()==spec.quality, "expected "+std::string(qualityName(spec.quality))+" "+result.diagnostic);
    if(spec.quality==failed) {
        require(!result.presentation && std::ranges::any_of(result.featureFailures,[&](const auto& d) {
            return d.failure==spec.expectedFailure;
        }),"translation diagnostic and complete model withheld: "+result.diagnostic);
    } else {
        const auto& model=*result.presentation;
        const auto& parameters=*model.translation.element;
        require(parameters.classification==EngineeringClassification::Column && model.documentIdentity==document->identity,
                "actual basename classification and document correspondence");
        require(parameters.additions.size()==spec.additions && parameters.reductions.size()==spec.reductions &&
                model.constituents.size()==1+spec.additions+spec.reductions,"qualified constituent counts");
        const auto& quality=model.qualification;
        const auto& lo=document->candidate.minimumLocalMm;
        const auto& hi=document->candidate.maximumLocalMm;
        const auto& principal=model.constituents.front();
        require(principal.id==principalId && !principal.reference,"principal corresponds to B");
        point(principal.section.centre,{(lo.x+hi.x)/2,(lo.y+hi.y)/2,lo.z},"candidate origin");
        close(parameters.principal.type.bxMm,hi.x-lo.x,"candidate width");
        close(parameters.principal.type.byMm,hi.y-lo.y,"candidate height");
        close(parameters.principal.lengthMm,hi.z-lo.z,"candidate length");
        std::vector<bool> seenAdd(spec.additions),seenRed(spec.reductions);
        for(const auto& part:std::span(model.constituents).subspan(1)) {
            const bool add=part.id.role==ConstructiveRole::Addition;
            const auto i=part.id.parameterIndex;
            const auto& ref=*part.reference;
            const auto& report=(add?quality.additions:quality.reductions).at(i);
            auto& seen=add?seenAdd:seenRed;
            require(ref.role==part.id.role && ref.index==report.reference.index && !seen.at(ref.index),"one-to-one indexed correspondence");
            seen[ref.index]=true;
            if(!report.conservative) {
                const auto& source=(add?document->decomposition.extensions:document->decomposition.reductions).at(ref.index);
                smd_geometry::verifySolidEquivalence(source.solid,part.solid);
            }
        }
        if(spec.file==std::string_view(fourSides)) {
            require(std::ranges::any_of(parameters.additions,[](const auto& part) {
                return part.axis==ExtrusionAxis::Y && part.lengthMm>480.00005 && part.lengthMm<480.00006;
            }),"retain measured non-nominal length");
        }
        require(quality.targetEquivalence.sourceMinusReconstructedSolids==0 &&
                quality.targetEquivalence.reconstructedMinusSourceSolids==0 &&
                quality.parameterEquivalence.sourceFacesCovered>0 &&
                quality.parameterEquivalence.reconstructedFacesCovered>0,"whole-element qualification evidence");

        const auto evidence=geometryBytes(model);
        const ParametricVisibility all;
        require(prepareParametricDisplay(model,ParametricMode::Original,all,{}).objects.empty(),"original mode has no parametric objects");
        const auto assembled=prepareParametricDisplay(model,ParametricMode::Regenerated,all,{});
        require(assembled.objects.size()==1 && assembled.objects[0].graphic==ParametricGraphic::Regenerated &&
                !assembled.objects[0].shape.IsPartner(model.regenerated),"regenerated mode owns a private Sp copy only");
        for(const auto mode:{ParametricMode::Combined,ParametricMode::Parametric}) {
            const auto operands=prepareParametricDisplay(model,mode,all,{});
            require(operands.objects.size()==4*model.constituents.size(),"four independently selectable presentation kinds");
            auto hidden=all;
            hidden.additions=false;
            hidden.reductions=false;
            hidden.bodies=false;
            hidden.labels=false;
            checkDrawnSection(prepareParametricDisplay(model,mode,hidden,{}),principal.section,
                              principalId,parameters.principal.type.bxMm*parameters.principal.type.byMm);
            const auto isolated=prepareParametricDisplay(model,mode,all,model.constituents.back().id);
            require(isolated.objects.size()==4 && std::ranges::all_of(isolated.objects,[&](const auto& graphic) {
                return graphic.id==model.constituents.back().id;
            }),"isolation covers every presentation kind");
        }
        if(spec.authorize) checkS6(model);
        require(geometryBytes(model)==evidence,"qualified geometry unchanged during presentation preparation");
        QTemporaryDir output;
        require(output.isValid(),"isolated export test destination");
        const fs::path exportPath=fs::path(output.path().toStdU16String())/"original.json";
        exportDocument(*document,exportPath);
        const auto exported=smd_geometry::importBrep(exportPath);
        require(exported.A.size()==spec.additions && exported.R.size()==spec.reductions,"export carries only original B/A/R");
        smd_geometry::verifySolidEquivalence(document->source.solid,exported.S);
        if(spec.authorize) {
            close(smd_geometry::validatedSolidVolumeMm3(exported.S),quality.referenceVolumeMm3,"export remains S in conservative case");
            require(std::abs(quality.referenceVolumeMm3-quality.regeneratedVolumeMm3)>1,"S6 distinguishes S from Sp");
        }
    }
    require(fileBytes(file)==bytes && geometryBytes(*document)==before,"source fixture and engineering solids unchanged");
    std::cout<<spec.file<<" | "<<qualityName(result.quality())<<" | "<<elapsed<<" s\n";
}
}
int main(int argc,char** argv) {
    try {
        require(argc==2,"usage: smd-inspector-parametric-adapter-tests <Columns>");
        frames();
        for(const auto& spec:registry) {
            try { specimen(spec,argv[1]); }
            catch(const std::exception& e) { throw std::runtime_error(std::string(spec.file)+": "+e.what()); }
        }
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
