#include "smd_parametric/occt_adapter.hpp"
#include "rectangular_prism_detail.hpp"
#include "occt_detail.hpp"
#include "smd_geometry/solid_comparison.hpp"

#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <NCollection_IndexedMap.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <gp_Pnt.hxx>

#include <cmath>
#include <numeric>
#include <stdexcept>
#include <string>

namespace smd_parametric {
namespace {
using Failure = smd_geometry::SolidComparisonFailure;
[[noreturn]] void fail(const char* stage, const std::string& reason,
                       Failure kind = Failure::GeometricMismatch) {
    throw smd_geometry::SolidComparisonError(kind, std::string("GEO-04 [") + stage + "]: " + reason);
}

[[noreturn]] void failOcct(const char* stage, const Standard_Failure& error) {
    std::string reason = error.ExceptionType();
    if (const char* message = error.what(); message && *message) reason += std::string(": ") + message;
    fail(stage, reason, Failure::KernelFailure);
}

bool finite(const SourceLocalTranslation& point) {
    return std::isfinite(point.xMm) && std::isfinite(point.yMm) && std::isfinite(point.zMm);
}

SourceLocalTranslation spans(const PrismBoundsMm& bounds) {
    const auto& [lo, hi] = bounds;
    return {hi.xMm - lo.xMm, hi.yMm - lo.yMm, hi.zMm - lo.zMm};
}

void checkBounds(const PrismBoundsMm& bounds, const char* stage) {
    const auto width = spans(bounds);
    if (!finite(bounds.minimum) || !finite(bounds.maximum) || !finite(width) ||
        width.xMm <= 0 || width.yMm <= 0 || width.zMm <= 0) {
        fail(stage, "expected finite, strictly increasing bounds with finite spans");
    }
}

void compareTriples(const SourceLocalTranslation& actual, const SourceLocalTranslation& expected,
                    const char* stage, const std::string& what) {
    constexpr double tolerance = smd_geometry::distanceToleranceMm;
    if (std::abs(actual.xMm - expected.xMm) > tolerance ||
        std::abs(actual.yMm - expected.yMm) > tolerance ||
        std::abs(actual.zMm - expected.zMm) > tolerance) {
        fail(stage, what + " differ by more than 1e-7 mm");
    }
}

void compareBounds(const PrismBoundsMm& actual, const PrismBoundsMm& expected,
                   const char* stage, const std::string& what) {
    compareTriples(actual.minimum, expected.minimum, stage, what + " minimum bounds");
    compareTriples(actual.maximum, expected.maximum, stage, what + " maximum bounds");
}

PrismBoundsMm parameterBounds(const RectangularPrismInstance& prism) {
    const auto [minimum, maximum] = detail::placedBounds(prism);
    return {minimum, maximum};
}

SourceLocalTranslation parameterDimensions(const RectangularPrismInstance& prism) {
    return {prism.type.bxMm, prism.type.byMm, prism.lengthMm};
}

void compareVolume(double measured, double analytical, const char* what) {
    if (!std::isfinite(measured) || measured <= 0 ||
        std::abs(measured - analytical) > smd_geometry::reconstructionVolumeToleranceMm3) {
        fail("volume", std::string(what) + " volume is invalid or differs from analytical volume by more than 1 mm^3");
    }
}

PrismSolidMeasurement measure(const TopoDS_Solid& solid, const char* stage) {
    if (solid.IsNull()) fail(stage, "null solid", Failure::InvalidSolid);
    try {
        BRepBuilderAPI_Copy copy(solid, true, false);
        if (!copy.IsDone() || copy.Shape().IsNull()) fail(stage, "deep copy failed", Failure::KernelFailure);
        const auto& working = copy.Shape();
        Bnd_Box box;
        BRepBndLib::AddOptimal(working, box, false, false);
        if (box.IsVoid() || box.IsOpen()) fail(stage, "solid has void or open bounds", Failure::KernelFailure);
        PrismSolidMeasurement result{};
        auto& [lo, hi] = result.bounds;
        box.Get(lo.xMm, lo.yMm, lo.zMm, hi.xMm, hi.yMm, hi.zMm);
        checkBounds(result.bounds, stage);

        GProp_GProps properties;
        BRepGProp::VolumeProperties(working, properties, true, false, false);
        result.volumeMm3 = properties.Mass();
        NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> faces;
        TopExp::MapShapes(working, TopAbs_FACE, faces);
        result.boundedFaces = static_cast<std::size_t>(faces.Extent());
        return result;
    } catch (const Standard_Failure& error) {
        failOcct(stage, error);
    }
}

void validateSolid(const TopoDS_Solid& solid, const char* stage) {
    try {
        (void)smd_geometry::validatedSolidVolumeMm3(solid);
    } catch (const smd_geometry::SolidComparisonError& error) {
        fail(stage, error.what(), error.kind());
    }
}

void checkMeasurement(const RectangularPrismInstance& prism, const PrismSolidMeasurement& solid,
                      double analyticalVolume, const char* what) {
    compareBounds(solid.bounds, parameterBounds(prism), "placement", what);
    compareTriples(spans(solid.bounds), parameterDimensions(prism), "dimensions",
                   std::string(what) + " dimensions");
    compareVolume(solid.volumeMm3, analyticalVolume, what);
}

smd_geometry::ReconstructionVerification verify(const TopoDS_Solid& reference,
                                               const TopoDS_Solid& regenerated,
                                               const char* stage) {
    try {
        return smd_geometry::verifySolidEquivalence(reference, regenerated);
    } catch (const smd_geometry::SolidComparisonError& error) {
        fail(stage, error.what(), error.kind());
    }
}
} // namespace

TopoDS_Solid detail::makeRectangularSolid(const SourceLocalTranslation& minimum,
                                         const SourceLocalTranslation& dimensions) {
    const auto& [x, y, z] = minimum;
    const auto& [dx, dy, dz] = dimensions;
    BRepPrimAPI_MakeBox builder(gp_Pnt(x, y, z), dx, dy, dz);
    const TopoDS_Solid solid = builder.Solid();
    if (!builder.IsDone() || solid.IsNull()) {
        throw smd_geometry::SolidComparisonError(Failure::KernelFailure, "box construction failed");
    }
    return solid;
}

RectangularPrismInstance recoverRectangularPrism(const smd_geometry::PrincipalPrismCandidate& candidate) {
    constexpr auto stage = "candidate-metadata";
    const auto& [xMin, yMin, zMin] = candidate.minimumLocalMm;
    const auto& [xMax, yMax, zMax] = candidate.maximumLocalMm;
    const auto& [bx, by, length] = candidate.dimensionsMm;
    const PrismBoundsMm recorded{{xMin, yMin, zMin}, {xMax, yMax, zMax}};
    checkBounds(recorded, stage);
    const RectangularPrismInstance prism{{bx, by}, length,
        {std::midpoint(xMin, xMax), std::midpoint(yMin, yMax), zMin}};
    const double analyticalVolume = volumeMm3(prism);
    compareTriples(parameterDimensions(prism), spans(recorded), stage, "recorded dimensions and spans");
    compareBounds(parameterBounds(prism), recorded, stage, "reconstructed and recorded");

    validateSolid(candidate.solid, "reference-validation");
    const auto actual = measure(candidate.solid, "reference-validation");
    compareBounds(actual.bounds, recorded, stage, "actual and recorded");
    checkMeasurement(prism, actual, analyticalVolume, "reference");
    return prism;
}

TopoDS_Solid regenerateRectangularPrism(const RectangularPrismInstance& prism) {
    const double analyticalVolume = volumeMm3(prism);
    constexpr auto stage = "regeneration";
    try {
        const auto solid = [&] {
            try {
                return detail::makeRectangularSolid(detail::placedBounds(prism).minimum, parameterDimensions(prism));
            } catch (const smd_geometry::SolidComparisonError& error) {
                fail(stage, error.what(), error.kind());
            }
        }();
        validateSolid(solid, stage);
        checkMeasurement(prism, measure(solid, stage), analyticalVolume, "regenerated");
        return solid;
    } catch (const Standard_Failure& error) {
        failOcct(stage, error);
    }
}

RectangularPrismQualification qualifyRectangularPrism(const RectangularPrismInstance& prism,
                                                      const TopoDS_Solid& reference,
                                                      const TopoDS_Solid& regenerated) {
    const double analyticalVolume = volumeMm3(prism);
    const auto equivalence = verify(reference, regenerated, "qualification");
    const auto b = measure(reference, "reference-validation");
    const auto bp = measure(regenerated, "regenerated-validation");
    checkMeasurement(prism, b, analyticalVolume, "reference");
    checkMeasurement(prism, bp, analyticalVolume, "regenerated");
    compareBounds(bp.bounds, b.bounds, "placement", "reference and regenerated");
    compareTriples(spans(bp.bounds), spans(b.bounds), "dimensions", "reference and regenerated dimensions");

    const auto parameterBody = regenerateRectangularPrism(prism);
    verify(parameterBody, regenerated, "parameter-qualification");
    return {analyticalVolume, b, bp, equivalence};
}
} // namespace smd_parametric
