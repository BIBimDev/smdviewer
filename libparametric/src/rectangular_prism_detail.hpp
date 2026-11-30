#pragma once

#include "smd_parametric/rectangular_prism.hpp"

namespace smd_parametric::detail {
struct PrismBounds {
    SourceLocalTranslation minimum, maximum;
};

// Given finite parameters, computes the bounds for validation and placement.
PrismBounds placedBounds(const RectangularPrismInstance&);
} // namespace smd_parametric::detail
