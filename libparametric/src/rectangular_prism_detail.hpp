#pragma once

#include "smd_parametric/features.hpp"

namespace smd_parametric::detail {
struct PrismBounds {
    SourceLocalTranslation minimum, maximum;
};

// Given finite parameters, computes the bounds for validation and placement.
PrismBounds placedBounds(const RectangularPrismInstance&);
struct PlacedFeature {
    struct Placement { SourceLocalTranslation start, minimum, maximum; } placement;
    SourceLocalTranslation dimensions;
};

PlacedFeature placeFeature(const RectangularFeatureInstance&, const SourceLocalTranslation& origin);
void validateFeaturePlacement(const PlacedFeature&);
double roleVolumeMm3(const RectangularFeatureInstance&, ConstructiveRole, const SourceLocalTranslation& origin);
} // namespace smd_parametric::detail
