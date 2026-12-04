#pragma once

#include "smd_parametric/classification.hpp"
#include "smd_parametric/rectangular_prism.hpp"

#include <vector>

namespace smd_parametric {
enum class ExtrusionAxis { X, Y, Z };
enum class GeometricFidelity { Exact, ConservativeReduction };

struct PrincipalRelativeTranslation {
    double xMm;
    double yMm;
    double zMm;
};

// Family-local (U,V,W) is (+Y,+Z,+X) for X and (+X,-Z,+Y) for Y.
// The principal uses (+X,+Y,+Z). All extrusions have positive sense.
// bxMm and byMm are the ordered, centred U and V profile dimensions.
struct RectangularFeatureInstance {
    RectangularPrismType type;
    double lengthMm;
    PrincipalRelativeTranslation start;
    ExtrusionAxis axis;
    GeometricFidelity fidelity;
};

struct ParametricElement {
    EngineeringClassification classification;
    RectangularPrismInstance principal;
    std::vector<RectangularFeatureInstance> additions, reductions;
};

// Validate the relative extents, analytical quantities, axis and fidelity.
// Invalid values throw std::runtime_error.
void validate(const RectangularFeatureInstance&);
double volumeMm3(const RectangularFeatureInstance&);

// Analytical B + A - R volume, conditional on geometric admissibility.
// Validates the geometry parameters and collection roles. Throws on invalid
// parameters or a nonpositive/nonfinite complete-element volume.
double volumeMm3(const ParametricElement&);
} // namespace smd_parametric
