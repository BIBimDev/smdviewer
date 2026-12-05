#pragma once

#include <TopoDS_Face.hxx>
#include <TopoDS_Solid.hxx>

#include <span>
#include <stdexcept>
#include <vector>

namespace smd_geometry {
// Typed failures from the shared solid validation and comparison machinery.
// Existing callers may continue to catch std::runtime_error.
enum class SolidComparisonFailure { InvalidSolid, GeometricMismatch, KernelFailure };

class SolidComparisonError : public std::runtime_error {
public:
    SolidComparisonError(SolidComparisonFailure kind, const std::string& message)
        : std::runtime_error(message), kind_(kind) {}
    SolidComparisonFailure kind() const noexcept { return kind_; }
private:
    SolidComparisonFailure kind_;
};

struct SolidResidual {
    TopoDS_Solid solid;
    double volumeMm3;
};

// Operands are previously validated source-local solids. Each operation takes
// independent deep copies, checks kernel status and validates every returned
// solid. A lower-dimensional solid result is a geometric mismatch.
std::vector<SolidResidual> directedSolidDifference(const TopoDS_Solid&, const TopoDS_Solid&);
std::vector<SolidResidual> commonSolidMaterial(const TopoDS_Solid&, const TopoDS_Solid&);

// Apply one Boolean to previously validated solid material. An empty left
// collection is permitted. Every returned solid is independently validated.
std::vector<SolidResidual> cutSolidMaterial(std::span<const SolidResidual> material, const TopoDS_Solid& tool);
std::vector<SolidResidual> fuseSolidMaterial(std::span<const SolidResidual> material, const TopoDS_Solid& addition);

// Common bounded face pieces established using the same Boolean policy.
// Lower-dimensional contact contributes no area.
bool hasPositiveCommonFaceArea(const TopoDS_Face&, const TopoDS_Face&);
} // namespace smd_geometry
