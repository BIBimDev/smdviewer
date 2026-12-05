#include "parametric_model.hpp"
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <Standard_Failure.hxx>
#include <gp.hxx>
#include <gp_Vec.hxx>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace inspector {
namespace {
using namespace smd_parametric;

const char* roleName(ConstructiveRole role) {
    switch(role) {
    case ConstructiveRole::Principal: return "Principal";
    case ConstructiveRole::Addition: return "Addition";
    case ConstructiveRole::Reduction: return "Reduction (missing material)";
    }
    throw std::logic_error("Unknown constructive role");
}
std::string coordinates(double x,double y,double z) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10)
        << '(' << x << ", " << y << ", " << z << ')';
    return out.str();
}
template<class Point>
std::string coordinates(const Point& p) { return coordinates(p.X(),p.Y(),p.Z()); }

TopoDS_Shape profile(const GeneratingSection& section) {
    BRepBuilderAPI_MakePolygon loop;
    for(const auto& point:section.corners) loop.Add(point);
    loop.Close();
    return BRepBuilderAPI_MakeFace(loop.Wire()).Shape();
}
TopoDS_Shape arrow(const GeneratingSection& section) {
    const double length=section.centre.Distance(section.tip);
    // Only the size of the open arrowhead is adjustable. The shaft and all
    // four wings meet at the actual parameter-defined endpoint.
    const double headLength=std::min(length*0.26,100.0);
    const auto base=section.tip.Translated(gp_Vec(section.w)*-headLength);
    TopoDS_Compound shape;
    BRep_Builder builder;
    builder.MakeCompound(shape);
    builder.Add(shape,BRepBuilderAPI_MakeEdge(section.centre,section.tip).Edge());
    for(const auto& side:{section.u,section.v}) {
        for(const double sign:{-1.0,1.0}) {
            const auto end=base.Translated(gp_Vec(side)*(sign*headLength*0.45));
            builder.Add(shape,BRepBuilderAPI_MakeEdge(end,section.tip).Edge());
        }
    }
    return shape;
}
TopoDS_Shape privateCopy(const TopoDS_Shape& solid) {
    return BRepBuilderAPI_Copy(solid,true,false).Shape();
}
void equivalence(std::ostream& out,const char* title,const smd_geometry::ReconstructionVerification& evidence) {
    out << title << '\n'
        << "  Directed residual solids: " << evidence.sourceMinusReconstructedSolids
        << " / " << evidence.reconstructedMinusSourceSolids << '\n'
        << "  Full bounded-face coverage: " << evidence.sourceFacesCovered
        << " ↔ " << evidence.reconstructedFacesCovered << '\n'
        << "  Volume difference: " << evidence.volumeDifferenceMm3 << " mm³\n";
}
void admissibility(std::ostream& out,const char* title,const CollectionAdmissibility& evidence) {
    out << title << ": " << evidence.disjointPairs << " disjoint pairs, "
        << evidence.containedReductions << " contained reductions\n";
}
}

std::string constituentName(ConstituentId id) {
    if(id.role==ConstructiveRole::Principal) return "Bp";
    return std::string(id.role==ConstructiveRole::Addition?"Ap,":"Rp,")+std::to_string(id.parameterIndex+1);
}
std::string referenceName(FeatureReference ref) {
    if(ref.role==ConstructiveRole::Principal) return "B";
    return std::string(ref.role==ConstructiveRole::Addition?"A[":"R[")+std::to_string(ref.index)+']';
}
GeneratingSection generatingSection(const RectangularPrismInstance& principal,const RectangularFeatureInstance* feature) {
    gp_Pnt centre(principal.origin.xMm,principal.origin.yMm,principal.origin.zMm);
    gp_Dir u(1,0,0),v(0,1,0),w(0,0,1);
    if(feature) {
        centre.Translate(gp_Vec(feature->start.xMm,feature->start.yMm,feature->start.zMm));
        switch(feature->axis) {
        case ExtrusionAxis::X: u=gp::DY();v=gp::DZ();w=gp::DX();break;
        case ExtrusionAxis::Y: u=gp::DX();v=gp_Dir(0,0,-1);w=gp::DY();break;
        case ExtrusionAxis::Z: throw std::logic_error("Unexpected +Z feature axis");
        }
    }
    const auto& type=feature?feature->type:principal.type;
    const double length=feature?feature->lengthMm:principal.lengthMm;
    const auto hu=gp_Vec(u)*(type.bxMm/2), hv=gp_Vec(v)*(type.byMm/2);
    return {centre,u,v,w,{centre.Translated(-hu-hv),centre.Translated(hu-hv),
                          centre.Translated(hu+hv),centre.Translated(-hu+hv)},
            centre.Translated(gp_Vec(w)*length)};
}
const char* qualityName(ConversionQuality quality) {
    switch(quality) {
    case ConversionQuality::NotConverted: return "NOT CONVERTED";
    case ConversionQuality::Converting: return "CONVERTING";
    case ConversionQuality::Exact: return "EXACT";
    case ConversionQuality::AuthorizationRequired: return "AUTHORIZATION REQUIRED";
    case ConversionQuality::Conservative: return "CONSERVATIVE";
    case ConversionQuality::Failed: return "FAILED";
    }
    throw std::logic_error("Unknown conversion quality");
}
ConversionQuality ConversionResult::quality() const {
    if(!authorizationRequests.empty()) return ConversionQuality::AuthorizationRequired;
    if(!presentation) return diagnostic.empty()?ConversionQuality::NotConverted:ConversionQuality::Failed;
    return presentation->qualification.conservative?ConversionQuality::Conservative:ConversionQuality::Exact;
}
double AuthorizationProposal::reductionIncreasePercent() const {
    return 100*(evidence.residualVolumeMm3/evidence.originalVolumeMm3);
}
namespace {
ConversionResult convertWithAuthorizations(const Document& document,std::string_view basename,
                                        std::span<const std::size_t> authorizedReductions) {
    const char* stage="Translate constituents";
    try {
        const FeatureInputs inputs{document.decomposition.extensions,document.decomposition.reductions,authorizedReductions};
        auto translated=translateParametricElement(basename,document.candidate,inputs);
        if(!translated.element || !translated.envelopeOverlaps.empty()) {
            std::string diagnostic=stage;
            for(const auto& d:translated.failures) diagnostic+="\n"+referenceName(d.reference)+": "+d.message;
            for(const auto& overlap:translated.envelopeOverlaps)
                diagnostic+="\n"+referenceName(overlap.first)+" / "+referenceName(overlap.second)+
                    ": overlapping envelopes ("+std::to_string(overlap.commonVolumeMm3)+" mm³)";
            return {std::nullopt,std::move(translated.failures),std::move(diagnostic)};
        }
        const auto& model=*translated.element;
        std::vector<FeatureReference> additions,reductions;
        for(const auto& report:translated.additions) additions.push_back(report.reference);
        for(const auto& report:translated.reductions) reductions.push_back(report.reference);
        stage="Regenerate complete element";
        auto regenerated=regenerateParametricElement(model);
        stage="Qualify complete element";
        auto qualified=qualifyParametricElement(model,{document.source.solid,document.candidate,inputs,additions,reductions},regenerated);
        stage="Prepare qualified constituents";
        std::vector<ParametricConstituent> constituents;
        constituents.push_back({{ConstructiveRole::Principal},std::nullopt,generatingSection(model.principal),
                                regenerateRectangularPrism(model.principal)});
        const auto append=[&](const auto& features,const auto& references,ConstructiveRole role) {
            for(std::size_t i=0;i<features.size();++i)
                constituents.push_back({{role,i},references.at(i),generatingSection(model.principal,&features[i]),
                                        regenerateRectangularFeature(features[i],model.principal)});
        };
        append(model.additions,additions,ConstructiveRole::Addition);
        append(model.reductions,reductions,ConstructiveRole::Reduction);
        return {QualifiedPresentation{document.identity,std::move(translated),std::move(qualified),
                                      std::move(constituents),std::move(regenerated)}, {}, {}};
    } catch(const ElementError& e) {
        std::string diagnostic=std::string(stage)+" → "+std::string(e.stage())+": "+e.what();
        if(e.first()) diagnostic+="\n"+referenceName(*e.first());
        if(e.second()) diagnostic+=" / "+referenceName(*e.second());
        return {std::nullopt,{},std::move(diagnostic)};
    } catch(const Standard_Failure& e) {
        return {std::nullopt,{},std::string(stage)+": "+e.what()};
    } catch(const std::exception& e) {
        return {std::nullopt,{},std::string(stage)+": "+e.what()};
    }
}
} // namespace

ConversionResult convertForPresentation(const Document& document,std::string_view basename,
                                        std::span<const std::size_t> authorizedReductions) {
    auto result=convertWithAuthorizations(document,basename,authorizedReductions);
    if(result.featureFailures.empty() || !std::ranges::all_of(result.featureFailures,[](const auto& failure) {
        return failure.reference.role==ConstructiveRole::Reduction &&
               failure.failure==FeatureFailure::MissingAuthorization;
    })) return result;

    // Test the entire collection with a local hypothetical authorization set.
    // The full result stays here. Only per-reference request evidence leaves
    // this path, and none of these indices are granted to the active document.
    std::vector<std::size_t> hypothetical(authorizedReductions.begin(),authorizedReductions.end());
    for(const auto& failure:result.featureFailures) hypothetical.push_back(failure.reference.index);
    auto assessment=convertWithAuthorizations(document,basename,hypothetical);
    if(!assessment.presentation) {
        result.diagnostic+="\n\nConservative assessment failed:\n"+assessment.diagnostic;
        for(auto& failure:assessment.featureFailures) result.featureFailures.push_back(std::move(failure));
        return result;
    }
    const auto& model=*assessment.presentation;
    const auto& conservative=model.qualification.conservative;
    std::vector<AuthorizationProposal> requests;
    for(const auto& failure:result.featureFailures) {
        const auto index=failure.reference.index;
        const auto part=std::ranges::find_if(model.constituents,[index](const auto& part) {
            return part.reference && part.reference->role==ConstructiveRole::Reduction &&
                   part.reference->index==index;
        });
        if(conservative && part!=model.constituents.end()) {
            auto omission=std::ranges::find_if(conservative->individualOmissions,[index](const auto& omission) {
                return omission.reference.role==ConstructiveRole::Reduction && omission.reference.index==index;
            });
            if(omission!=conservative->individualOmissions.end() && !omission->solids.empty() &&
               omission->solids.size()==omission->evidence.residuals.size()) {
                requests.push_back({document.identity,omission->reference,
                    model.translation.element->reductions.at(part->id.parameterIndex),
                    omission->evidence,part->solid,omission->solids});
                continue;
            }
        }
        result.diagnostic+="\nConservative assessment did not return complete omission evidence for "+
                           referenceName(failure.reference)+'.';
        return result;
    }
    result.authorizationRequests=std::move(requests);
    return result;
}

ParametricDisplay prepareAuthorizationPreview(const Document& document,const AuthorizationProposal& proposal) {
    if(document.identity!=proposal.documentIdentity || proposal.reference.role!=ConstructiveRole::Reduction)
        throw std::invalid_argument("Authorization preview belongs to another specimen or reference.");
    ParametricDisplay display;
    const auto add=[&](ParametricGraphic kind,const TopoDS_Solid& solid,
                       std::optional<ParametricDisplay::OmissionIdentity> omission={}) {
        auto shape=privateCopy(solid);
        BRepBndLib::AddOptimal(shape,display.foreground,false,false);
        display.objects.push_back({kind,std::nullopt,std::move(shape),{}, {},omission});
    };
    add(ParametricGraphic::PreviewOriginal,document.decomposition.reductions.at(proposal.reference.index).solid);
    add(ParametricGraphic::PreviewEnvelope,proposal.envelope);
    for(std::size_t i=0;i<proposal.omissions.size();++i)
        add(ParametricGraphic::Omission,proposal.omissions[i].solid,
            ParametricDisplay::OmissionIdentity{proposal.reference,i});
    return display;
}
bool ParametricVisibility::includes(ConstructiveRole role) const {
    switch(role) {
    case ConstructiveRole::Principal: return principal;
    case ConstructiveRole::Addition: return additions;
    case ConstructiveRole::Reduction: return reductions;
    }
    return false;
}
ParametricDisplay prepareParametricDisplay(const QualifiedPresentation& model,ParametricMode mode,
                                           const ParametricVisibility& show,std::optional<ConstituentId> isolation) {
    ParametricDisplay result;
    const auto add=[&](ParametricGraphic graphic,std::optional<ConstituentId> id,TopoDS_Shape shape,
                       std::optional<ParametricDisplay::OmissionIdentity> omission=std::nullopt) {
        if(graphic!=ParametricGraphic::Vector) BRepBndLib::AddOptimal(shape,result.foreground,false,false);
        result.objects.push_back({graphic,id,std::move(shape),{}, {},omission});
    };
    if(mode==ParametricMode::Original) return result;
    if(mode==ParametricMode::Regenerated) {
        add(ParametricGraphic::Regenerated,std::nullopt,privateCopy(model.regenerated));
    } else {
        for(const auto& part:model.constituents) {
            if(!show.includes(part.id.role) || (isolation && *isolation!=part.id)) continue;
            if(show.bodies) add(ParametricGraphic::Body,part.id,privateCopy(part.solid));
            if(show.profiles) add(ParametricGraphic::Profile,part.id,profile(part.section));
            if(show.vectors) {
                result.foreground.Add(part.section.centre);
                result.foreground.Add(part.section.tip);
                add(ParametricGraphic::Vector,part.id,arrow(part.section));
            }
            if(show.labels)
                result.objects.push_back({ParametricGraphic::Label,part.id,{},constituentName(part.id),part.section.tip,std::nullopt});
        }
    }
    if(!show.omission || !model.qualification.conservative) return result;
    const auto& evidence=*model.qualification.conservative;
    if(mode==ParametricMode::Regenerated || !isolation) {
        std::optional<ConstituentId> id;
        if(evidence.individualOmissions.size()==1) {
            const auto ref=evidence.individualOmissions.front().reference;
            for(const auto& part:model.constituents)
                if(part.reference && part.reference->role==ref.role && part.reference->index==ref.index) id=part.id;
        }
        for(std::size_t i=0;i<evidence.wholeOmission.size();++i)
            add(ParametricGraphic::Omission,id,privateCopy(evidence.wholeOmission[i].solid),
                ParametricDisplay::OmissionIdentity{std::nullopt,i});
    } else if(isolation && isolation->role==ConstructiveRole::Reduction) {
        const auto ref=model.qualification.reductions.at(isolation->parameterIndex).reference;
        for(const auto& omission:evidence.individualOmissions) {
            if(omission.reference.index!=ref.index) continue;
            for(std::size_t i=0;i<omission.solids.size();++i)
                add(ParametricGraphic::Omission,isolation,privateCopy(omission.solids[i].solid),
                    ParametricDisplay::OmissionIdentity{omission.reference,i});
        }
    }
    return result;
}
std::string describeConstituent(const QualifiedPresentation& model,const ParametricConstituent& part) {
    const auto& element=*model.translation.element;
    const auto& principal=element.principal;
    const auto id=part.id;
    const auto* feature=id.role==ConstructiveRole::Principal?nullptr:
        &(id.role==ConstructiveRole::Addition?element.additions:element.reductions).at(id.parameterIndex);
    const auto& dimensions=feature?feature->type:principal.type;
    const double length=feature?feature->lengthMm:principal.lengthMm;
    const bool conservative=feature && feature->fidelity==GeometricFidelity::ConservativeReduction;
    const char* axis=!feature?"+Z":(feature->axis==ExtrusionAxis::X?"+X":"+Y");
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10)
        << constituentName(id) << " — " << roleName(id.role) << '\n'
        << "RectangularPrism · " << (conservative?"Conservative":"Exact") << '\n'
        << "Original reference: " << (part.reference?referenceName(*part.reference):"B") << '\n'
        << "Profile bu × bv: " << dimensions.bxMm << " × " << dimensions.byMm << " mm\n"
        << "Area: " << crossSectionAreaMm2(dimensions) << " mm²\n"
        << "Source-local start: " << coordinates(part.section.centre) << " mm\n";
    if(feature) out << "Principal-relative start: "
        << coordinates(feature->start.xMm,feature->start.yMm,feature->start.zMm) << " mm\n";
    out << "U: " << coordinates(part.section.u) << "  V: " << coordinates(part.section.v)
        << "  W: " << coordinates(part.section.w) << '\n'
        << "Direction: " << axis << '\n'
        << "Vector: " << coordinates(gp_Vec(part.section.w)*length) << " mm\n"
        << "Length: " << length << " mm\n"
        << "Analytical volume: " << (feature?volumeMm3(*feature):volumeMm3(principal)) << " mm³\n";
    if(conservative) {
        const auto& evidence=*model.qualification.reductions.at(id.parameterIndex).conservative;
        out << std::setprecision(12) << "Original reduction: " << evidence.originalVolumeMm3 << " mm³\n"
            << "Envelope: " << evidence.envelopeVolumeMm3 << " mm³\n"
            << "Omission: " << evidence.residualVolumeMm3 << " mm³\n";
        for(std::size_t i=0;i<evidence.residuals.size();++i) {
            const auto& residual=evidence.residuals[i];
            out << "Omission " << i+1 << ": " << residual.volumeMm3 << " mm³";
            if(residual.minusULateralOffsetMm) out << " · −U lateral " << *residual.minusULateralOffsetMm << " mm";
            if(residual.plusULateralOffsetMm) out << " · +U lateral " << *residual.plusULateralOffsetMm << " mm";
            out << '\n';
        }
    }
    return out.str();
}
std::string describeQualification(const QualifiedPresentation& model) {
    const auto& q=model.qualification;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(12)
        << "RectangularPrism · "
        << (model.translation.element->classification==EngineeringClassification::Column?"Column":"Unclassified") << '\n'
        << (q.conservative?"CONSERVATIVE":"EXACT") << " · One valid connected physical solid\n"
        << "Analytical volume: " << q.analyticalVolumeMm3 << " mm³\n"
        << "Regenerated Sp: " << q.regeneratedVolumeMm3 << " mm³\n"
        << "Original S: " << q.referenceVolumeMm3 << " mm³\n"
        << "Analytical/measured difference: " << std::abs(q.analyticalVolumeMm3-q.regeneratedVolumeMm3) << " mm³\n";
    equivalence(out,q.conservative?"Idealized Sh / regenerated Sp":"Original S / regenerated Sp",q.targetEquivalence);
    equivalence(out,"Independent parameter regeneration St / Sp",q.parameterEquivalence);
    equivalence(out,"Original reference reconstruction",q.referenceReconstruction);
    admissibility(out,"Original constituents",q.referenceAdmissibility);
    admissibility(out,"Regenerated constituents",q.regeneratedAdmissibility);
    if(q.conservative) {
        const auto& c=*q.conservative;
        admissibility(out,"Idealized constituents",c.admissibility);
        out << "Idealized Sh: " << c.idealizedVolumeMm3 << " mm³\n"
            << "Sh outside S: " << c.idealizedMinusSourceSolids << " solids\n"
            << "Whole omission: " << c.omittedVolumeMm3 << " mm³ ("
            << c.omittedVolumeMm3/q.referenceVolumeMm3*100 << "% of S), "
            << c.wholeOmission.size() << " solids\n"
            << "Whole / individual omission directed residuals: " << c.wholeMinusIndividualOmissionsSolids
            << " / " << c.individualMinusWholeOmissionsSolids << " solids\n";
        for(const auto& omission:c.individualOmissions)
            out << referenceName(omission.reference) << ": " << omission.evidence.residualVolumeMm3
                << " mm³ in " << omission.solids.size() << " omission solids\n";
    }
    return out.str();
}
} // namespace inspector
