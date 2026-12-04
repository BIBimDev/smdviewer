#pragma once

#include "smd_parametric/feature_adapter.hpp"
#include "smd_geometry/solid_comparison.hpp"

#include <array>

namespace smd_parametric::detail {
// Construct from a source-local minimum and the XYZ spans.
TopoDS_Solid makeRectangularSolid(const SourceLocalTranslation& minimum,
                                 const SourceLocalTranslation& dimensions);

// The GEO-05 lexicographic ordering within each role.
inline auto boundsOrder(const SourceLocalTranslation& lo, const SourceLocalTranslation& hi) {
    return std::array{lo.zMm, lo.yMm, lo.xMm, hi.zMm, hi.yMm, hi.xMm};
}

struct ConservativeGeometry {
    TopoDS_Solid envelope;
    std::vector<smd_geometry::SolidResidual> omissions;
};

struct QualifiedFeatureGeometry {
    FeatureQualification report;
    ConservativeGeometry conservative;
};

PrismBoundsMm measureFeatureBounds(const TopoDS_Shape&);
void validateFeatureAuthorizations(const FeatureInputs&);
QualifiedFeatureGeometry qualifyFeatureGeometry(const smd_geometry::PrincipalPrismCandidate&,
                                                const FeatureInputs&, FeatureReference,
                                                const RectangularFeatureInstance&, const TopoDS_Solid&);
}
