#pragma once
#include "model.hpp"
#include "smd_parametric/element_adapter.hpp"
#include <Bnd_Box.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <array>

namespace inspector {
using smd_parametric::ConstructiveRole;
using smd_parametric::FeatureReference;

// Separate from original entity IDs. The feature index here addresses the
// parameter vector. FeatureReference addresses the original GEO-03 collection.
struct ConstituentId {
    ConstructiveRole role;
    std::size_t parameterIndex = 0;
    bool operator==(const ConstituentId&) const = default;
};
std::string constituentName(ConstituentId);
std::string referenceName(FeatureReference);

struct GeneratingSection {
    gp_Pnt centre;
    gp_Dir u, v, w;
    std::array<gp_Pnt,4> corners;
    gp_Pnt tip;
};
GeneratingSection generatingSection(const smd_parametric::RectangularPrismInstance&,
                                    const smd_parametric::RectangularFeatureInstance* = nullptr);

struct ParametricConstituent {
    ConstituentId id;
    std::optional<FeatureReference> reference;
    GeneratingSection section;
    TopoDS_Solid solid;
};
struct QualifiedPresentation {
    std::string documentIdentity;
    smd_parametric::ElementTranslation translation;
    smd_parametric::ElementQualification qualification;
    std::vector<ParametricConstituent> constituents;
    TopoDS_Solid regenerated;
};

struct AuthorizationProposal {
    std::string documentIdentity;
    FeatureReference reference;
    smd_parametric::RectangularFeatureInstance parameters;
    smd_parametric::ConservativeReductionReport evidence;
    TopoDS_Solid envelope;
    std::vector<smd_geometry::SolidResidual> omissions;
    double reductionIncreasePercent() const;
};

enum class ConversionQuality { NotConverted, Converting, Exact, AuthorizationRequired, Conservative, Failed };
const char* qualityName(ConversionQuality);
struct ConversionResult {
    std::optional<QualifiedPresentation> presentation;
    std::vector<smd_parametric::FeatureDiagnostic> featureFailures;
    std::string diagnostic;
    std::vector<AuthorizationProposal> authorizationRequests{};
    ConversionQuality quality() const;
};
ConversionResult convertForPresentation(const Document&, std::string_view basename,
                                        std::span<const std::size_t> authorizedReductions);

enum class ParametricMode { Original, Combined, Parametric, Regenerated };
struct ParametricVisibility {
    bool principal = true, additions = true, reductions = true, bodies = true;
    bool profiles = true, vectors = true, omission = false, labels = true;
    bool includes(ConstructiveRole) const;
};
enum class ParametricGraphic { Body, Profile, Vector, Label, Regenerated, Omission, PreviewOriginal, PreviewEnvelope };
struct ParametricDisplay {
    struct OmissionIdentity {
        // Empty reference identifies a member of GEO-06's whole omission.
        std::optional<FeatureReference> reference;
        std::size_t solidIndex;
    };
    struct Object {
        ParametricGraphic graphic;
        std::optional<ConstituentId> id;
        TopoDS_Shape shape;
        std::string label;
        gp_Pnt anchor;
        std::optional<OmissionIdentity> omission;
    };
    std::vector<Object> objects;
    Bnd_Box foreground; // Engineering extents for camera fit, excluding arrow wings and labels.
};
ParametricDisplay prepareParametricDisplay(const QualifiedPresentation&, ParametricMode,
                                           const ParametricVisibility&, std::optional<ConstituentId> isolation);
ParametricDisplay prepareAuthorizationPreview(const Document&, const AuthorizationProposal&);
std::string describeConstituent(const QualifiedPresentation&, const ParametricConstituent&);
std::string describeQualification(const QualifiedPresentation&);
} // namespace inspector
