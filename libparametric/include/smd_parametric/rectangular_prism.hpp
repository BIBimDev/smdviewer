#pragma once

namespace smd_parametric {
enum class GeometricFamily { RectangularPrism };
enum class ConstructiveRole { Principal, Addition, Reduction };

struct SourceLocalTranslation {
    double xMm;
    double yMm;
    double zMm;
};

struct RectangularPrismType {
    double bxMm;
    double byMm;
};

// The origin is the centre of the starting XY section, with extrusion along
// source-local +Z. The canonical coordinates use the same orientation.
struct RectangularPrismInstance {
    RectangularPrismType type;
    double lengthMm;
    SourceLocalTranslation origin;
};

// Engineering quantities and validation throw std::runtime_error on invalid
// dimensions, placement or unrepresentable results.
void validate(const RectangularPrismType&);
void validate(const RectangularPrismInstance&);
double crossSectionAreaMm2(const RectangularPrismType&);
double volumeMm3(const RectangularPrismInstance&);
} // namespace smd_parametric
