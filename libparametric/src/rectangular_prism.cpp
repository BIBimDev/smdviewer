#include "rectangular_prism_detail.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace smd_parametric {
namespace {
[[noreturn]] void invalid(const char* reason) {
    throw std::runtime_error(std::string("GEO-04 [parameters]: ") + reason);
}

bool positiveFinite(double value) {
    return std::isfinite(value) && value > 0;
}

bool finite(const SourceLocalTranslation& p) {
    return std::isfinite(p.xMm) && std::isfinite(p.yMm) && std::isfinite(p.zMm);
}
} // namespace

detail::PrismBounds detail::placedBounds(const RectangularPrismInstance& prism) {
    const auto& [x, y, z] = prism.origin;
    const double halfX = prism.type.bxMm / 2;
    const double halfY = prism.type.byMm / 2;
    return {{x - halfX, y - halfY, z}, {x + halfX, y + halfY, z + prism.lengthMm}};
}

double crossSectionAreaMm2(const RectangularPrismType& type) {
    if (!positiveFinite(type.bxMm) || !positiveFinite(type.byMm)) {
        invalid("bx and by must be finite and positive");
    }
    const double area = type.bxMm * type.byMm;
    if (!positiveFinite(area)) invalid("section area must be finite and positive");
    return area;
}

double volumeMm3(const RectangularPrismInstance& prism) {
    const double area = crossSectionAreaMm2(prism.type);
    if (!positiveFinite(prism.lengthMm)) invalid("length must be finite and positive");
    if (!finite(prism.origin)) invalid("source-local origin must be finite");
    const double volume = area * prism.lengthMm;
    if (!positiveFinite(volume)) invalid("volume must be finite and positive");
    const auto [minimum, maximum] = detail::placedBounds(prism);
    if (!finite(minimum) || !finite(maximum) ||
        !positiveFinite(maximum.xMm - minimum.xMm) ||
        !positiveFinite(maximum.yMm - minimum.yMm) ||
        !positiveFinite(maximum.zMm - minimum.zMm)) {
        invalid("source-local coordinate extents are non-finite or collapsed");
    }
    return volume;
}

void validate(const RectangularPrismType& type) {
    (void)crossSectionAreaMm2(type);
}

void validate(const RectangularPrismInstance& prism) {
    (void)volumeMm3(prism);
}
} // namespace smd_parametric
