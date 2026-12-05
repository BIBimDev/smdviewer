#include "smd_parametric/features.hpp"
#include "rectangular_prism_detail.hpp"

#include <cmath>
#include <stdexcept>

namespace smd_parametric {
detail::PlacedFeature detail::placeFeature(const RectangularFeatureInstance& feature,
                                           const SourceLocalTranslation& origin) {
    const auto& [u, v] = feature.type;
    const auto& [x, y, z] = feature.start;
    const auto length = feature.lengthMm;
    const SourceLocalTranslation start{origin.xMm + x, origin.yMm + y, origin.zMm + z};
    const double halfU = u / 2;
    const double halfV = v / 2;
    switch (feature.axis) {
        case ExtrusionAxis::X:
            return {{start, {start.xMm, start.yMm - halfU, start.zMm - halfV},
                     {start.xMm + length, start.yMm + halfU, start.zMm + halfV}}, {length, u, v}};
        case ExtrusionAxis::Y:
            return {{start, {start.xMm - halfU, start.yMm, start.zMm - halfV},
                     {start.xMm + halfU, start.yMm + length, start.zMm + halfV}}, {u, length, v}};
        default:
            throw std::runtime_error("GEO-05 feature axis must be X or Y");
    }
}

void detail::validateFeaturePlacement(const PlacedFeature& placed) {
    const auto& [start, minimum, maximum] = placed.placement;
    const double widths[]{maximum.xMm - minimum.xMm, maximum.yMm - minimum.yMm, maximum.zMm - minimum.zMm};
    if (!std::isfinite(start.xMm) || !std::isfinite(start.yMm) || !std::isfinite(start.zMm)) {
        throw std::runtime_error("GEO-05 feature start must be finite");
    }
    for (const double width : widths) {
        if (!std::isfinite(width) || width <= 0) {
            throw std::runtime_error("GEO-05 feature extents must be finite and strictly increasing");
        }
    }
}

double volumeMm3(const RectangularFeatureInstance& feature) {
    if (feature.fidelity != GeometricFidelity::Exact &&
        feature.fidelity != GeometricFidelity::ConservativeReduction) {
        throw std::runtime_error("GEO-05 invalid feature fidelity");
    }
    const double volume = crossSectionAreaMm2(feature.type) * feature.lengthMm;
    if (!std::isfinite(volume) || volume <= 0) {
        throw std::runtime_error("GEO-05 feature length and analytical volume must be finite and positive");
    }
    detail::validateFeaturePlacement(detail::placeFeature(feature, {0, 0, 0}));
    return volume;
}

void validate(const RectangularFeatureInstance& feature) {
    (void)volumeMm3(feature);
}

double detail::roleVolumeMm3(const RectangularFeatureInstance& feature, ConstructiveRole role,
                             const SourceLocalTranslation& origin) {
    const double volume = volumeMm3(feature);
    if (role == ConstructiveRole::Addition && feature.fidelity != GeometricFidelity::Exact) {
        throw std::runtime_error("GEO-06 additions require exact fidelity");
    }
    validateFeaturePlacement(placeFeature(feature, origin));
    return volume;
}

double volumeMm3(const ParametricElement& element) {
    long double remaining = volumeMm3(element.principal);
    for (const auto& reduction : element.reductions) {
        remaining -= detail::roleVolumeMm3(reduction, ConstructiveRole::Reduction, element.principal.origin);
    }
    for (const auto& addition : element.additions) {
        remaining += detail::roleVolumeMm3(addition, ConstructiveRole::Addition, element.principal.origin);
    }
    const double total = static_cast<double>(remaining);
    if (!std::isfinite(total) || total <= 0) {
        throw std::runtime_error("GEO-06 complete analytical volume must be finite and positive");
    }
    return total;
}
} // namespace smd_parametric
