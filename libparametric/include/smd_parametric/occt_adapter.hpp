#pragma once

#include "smd_parametric/rectangular_prism.hpp"
#include "smd_geometry/boolean_decomposition.hpp"

#include <cstddef>

namespace smd_parametric {
struct PrismBoundsMm {
    SourceLocalTranslation minimum, maximum;
};

struct PrismSolidMeasurement {
    PrismBoundsMm bounds;
    double volumeMm3;
    std::size_t boundedFaces;
};

struct RectangularPrismQualification {
    double analyticalVolumeMm3;
    PrismSolidMeasurement reference, regenerated;
    smd_geometry::ReconstructionVerification equivalence;
};

// Checks candidate metadata and reference measurements. Independent geometric
// qualification requires qualifyRectangularPrism().
RectangularPrismInstance recoverRectangularPrism(const smd_geometry::PrincipalPrismCandidate&);

// Builds a fresh valid solid in raw source-local millimetres.
TopoDS_Solid regenerateRectangularPrism(const RectangularPrismInstance&);

// Checks equivalence of the reference principal body and the regenerated
// solid, then checks the regenerated solid against a fresh parameter-only
// prism. The report describes the two supplied solids. Inputs are preserved.
// Throws std::runtime_error if any check fails.
RectangularPrismQualification qualifyRectangularPrism(const RectangularPrismInstance&,
                                                      const TopoDS_Solid& reference,
                                                      const TopoDS_Solid& regenerated);
} // namespace smd_parametric
