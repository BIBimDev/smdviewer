#include "smd_parametric/feature_adapter.hpp"
#include "occt_detail.hpp"
#include "rectangular_prism_detail.hpp"
#include "smd_geometry/solid_comparison.hpp"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <NCollection_IndexedMap.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <TopoDS.hxx>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <utility>

namespace smd_parametric {
namespace {
namespace geom = smd_geometry;
using Failure = FeatureFailure;
using Axis = ExtrusionAxis;
using Role = ConstructiveRole;
using ShapeMap = NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher>;
using Triple = std::array<double, 3>;
using SolidList = std::vector<geom::SolidResidual>;
constexpr double linearTolerance = geom::distanceToleranceMm;
constexpr double volumeTolerance = geom::reconstructionVolumeToleranceMm3;

[[noreturn]] void fail(Failure failure, const std::string& message) {
    throw FeatureError(failure, message);
}

template<class Operation>
auto featureOperation(Operation operation) {
    try {
        return operation();
    } catch (const FeatureError&) {
        throw;
    } catch (const geom::SolidComparisonError& error) {
        switch (error.kind()) {
            case geom::SolidComparisonFailure::InvalidSolid: fail(Failure::InvalidInput, error.what());
            case geom::SolidComparisonFailure::GeometricMismatch: fail(Failure::FailedEquivalence, error.what());
            case geom::SolidComparisonFailure::KernelFailure: fail(Failure::KernelFailure, error.what());
        }
        throw;
    } catch (const Standard_Failure& error) {
        std::string message = error.ExceptionType();
        if (const char* detail = error.what(); detail && *detail) message += std::string(": ") + detail;
        fail(Failure::KernelFailure, message);
    } catch (const std::runtime_error& error) {
        fail(Failure::KernelFailure, error.what());
    }
}

Triple xyz(const SourceLocalTranslation& v) {
    return {v.xMm, v.yMm, v.zMm};
}

SourceLocalTranslation subtract(const SourceLocalTranslation& a, const SourceLocalTranslation& b) {
    return {a.xMm - b.xMm, a.yMm - b.yMm, a.zMm - b.zMm};
}

bool near(double a, double b) {
    return std::abs(a - b) <= linearTolerance;
}

bool near(const SourceLocalTranslation& a, const SourceLocalTranslation& b) {
    return near(a.xMm, b.xMm) && near(a.yMm, b.yMm) && near(a.zMm, b.zMm);
}

ShapeMap subshapes(const TopoDS_Shape& shape, TopAbs_ShapeEnum type) {
    ShapeMap result;
    TopExp::MapShapes(shape, type, result);
    return result;
}

PrismBoundsMm measureBounds(const TopoDS_Shape& shape) {
    Bnd_Box box;
    BRepBndLib::AddOptimal(shape, box, false, false);
    if (box.IsVoid() || box.IsOpen()) fail(Failure::KernelFailure, "void or open OCCT bounds");
    PrismBoundsMm bounds;
    auto& [lo, hi] = bounds;
    box.Get(lo.xMm, lo.yMm, lo.zMm, hi.xMm, hi.yMm, hi.zMm);
    for (const auto value : {lo, hi}) {
        for (const double coordinate : xyz(value)) {
            if (!std::isfinite(coordinate)) fail(Failure::KernelFailure, "non-finite OCCT bounds");
        }
    }
    return bounds;
}

SourceLocalTranslation dimensions(const PrismBoundsMm& bounds) {
    const auto spans = subtract(bounds.maximum, bounds.minimum);
    for (const double span : xyz(spans)) {
        if (!std::isfinite(span) || span <= 0) fail(Failure::InvalidInput, "invalid solid bounds");
    }
    return spans;
}

double validateInputSolid(const TopoDS_Solid& solid) {
    if (solid.IsNull()) fail(Failure::InvalidInput, "null input solid");
    return geom::validatedSolidVolumeMm3(solid);
}

double validateGeneratedSolid(const TopoDS_Solid& solid) {
    try {
        return geom::validatedSolidVolumeMm3(solid);
    } catch (const geom::SolidComparisonError& error) {
        fail(Failure::KernelFailure, std::string("invalid generated solid: ") + error.what());
    }
}

bool onSlab(const PrismBoundsMm& bounds, std::size_t axis, double coordinate) {
    return near(xyz(bounds.minimum)[axis], coordinate) && near(xyz(bounds.maximum)[axis], coordinate);
}

struct PlanarFace {
    TopoDS_Face face;
    PrismBoundsMm bounds;
    std::size_t normalAxis;
    bool positiveNormal;
};

std::optional<PlanarFace> planarFace(const TopoDS_Face& face) {
    const BRepAdaptor_Surface surface(face, true);
    if (surface.GetType() != GeomAbs_Plane) return std::nullopt;
    auto normal = surface.Plane().Axis().Direction();
    if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
    const Triple direction{normal.X(), normal.Y(), normal.Z()};
    const auto largest = std::ranges::max_element(direction, {}, [](double n) { return std::abs(n); });
    return PlanarFace{face, measureBounds(face), static_cast<std::size_t>(largest - direction.begin()), *largest > 0};
}

struct Side {
    std::size_t axis;
    bool positive;
};

std::size_t sideIndex(Side side) {
    return 2 * side.axis + static_cast<std::size_t>(side.positive);
}

std::optional<Side> exteriorSide(const PlanarFace& face, const PrismBoundsMm& bounds) {
    const auto axis = face.normalAxis;
    const auto coordinate = xyz(face.positiveNormal ? bounds.maximum : bounds.minimum)[axis];
    if (!onSlab(face.bounds, axis, coordinate)) return std::nullopt;
    return Side{axis, face.positiveNormal};
}

struct Boundary {
    std::vector<PlanarFace> planes;
    bool rectangular;
};

Boundary inspectBoundary(const TopoDS_Solid& solid, const PrismBoundsMm& bounds) {
    Boundary result{{}, true};
    std::array<bool, 6> covered{};
    for (const auto& face : subshapes(solid, TopAbs_FACE)) {
        const auto plane = planarFace(TopoDS::Face(face));
        if (plane) {
            result.planes.push_back(*plane);
            const auto side = exteriorSide(*plane, bounds);
            if (side) {
                covered[sideIndex(*side)] = true;
                continue;
            }
        }
        result.rectangular = false;
    }
    for (const auto& edge : subshapes(solid, TopAbs_EDGE)) {
        if (BRepAdaptor_Curve(TopoDS::Edge(edge)).GetType() != GeomAbs_Line) result.rectangular = false;
    }
    result.rectangular &= std::ranges::all_of(covered, [](bool value) { return value; });
    return result;
}

struct Principal {
    RectangularPrismInstance parameters;
    TopoDS_Solid solid;
    std::array<std::vector<PlanarFace>, 4> sides;
};

Principal qualifyPrincipal(const geom::PrincipalPrismCandidate& candidate) {
    if (candidate.solid.IsNull()) fail(Failure::InvalidInput, "null principal input");
    RectangularPrismInstance parameters;
    try {
        parameters = recoverRectangularPrism(candidate);
    } catch (const geom::SolidComparisonError& error) {
        if (error.kind() == geom::SolidComparisonFailure::KernelFailure) throw;
        fail(Failure::InvalidInput, error.what());
    } catch (const std::runtime_error& error) {
        fail(Failure::InvalidInput, error.what());
    }
    const auto regenerated = regenerateRectangularPrism(parameters);
    qualifyRectangularPrism(parameters, candidate.solid, regenerated);

    const auto bounds = measureBounds(candidate.solid);
    Principal result{parameters, candidate.solid, {}};
    for (const auto& face : subshapes(candidate.solid, TopAbs_FACE)) {
        const auto plane = planarFace(TopoDS::Face(face));
        if (!plane) fail(Failure::FailedEquivalence, "principal has a nonplanar boundary");
        const auto side = exteriorSide(*plane, bounds);
        if (!side) fail(Failure::FailedEquivalence, "principal has a nonexterior boundary");
        if (side->axis != 2) result.sides[sideIndex(*side)].push_back(*plane);
    }
    if (std::ranges::any_of(result.sides, [](const auto& side) { return side.empty(); })) {
        fail(Failure::FailedEquivalence, "principal longitudinal boundary is incomplete");
    }
    return result;
}

SweepSideEvidence sweepEvidence(const Boundary& feature, const Principal& principal) {
    std::array<bool, 4> found{};
    for (std::size_t side = 0; side < found.size(); ++side) {
        const std::size_t axis = side / 2;
        for (const auto& principalFace : principal.sides[side]) {
            const auto coordinate = xyz(principalFace.bounds.minimum)[axis];
            for (const auto& face : feature.planes) {
                if (face.normalAxis == axis && onSlab(face.bounds, axis, coordinate)) {
                    found[side] |= geom::hasPositiveCommonFaceArea(face.face, principalFace.face);
                }
            }
        }
    }
    return {found[0], found[1], found[2], found[3]};
}

Axis canonicalAxis(Role role, const SweepSideEvidence& sides) {
    if (role == Role::Addition && sides.minusX + sides.plusX + sides.minusY + sides.plusY != 1) {
        fail(Failure::UnresolvedAttachment, "addition requires positive-area contact with exactly one longitudinal side");
    }
    return !sides.minusX && !sides.plusX && (sides.minusY || sides.plusY) ? Axis::Y : Axis::X;
}

RectangularFeatureInstance recoverFeature(const PrismBoundsMm& bounds, const SourceLocalTranslation& origin,
                                          Axis axis, GeometricFidelity fidelity) {
    const auto [dx, dy, dz] = dimensions(bounds);
    const auto& [lo, hi] = bounds;
    const auto z = std::midpoint(lo.zMm, hi.zMm);
    if (axis == Axis::X) {
        return {{dy, dz}, dx, {lo.xMm - origin.xMm, std::midpoint(lo.yMm, hi.yMm) - origin.yMm,
                             z - origin.zMm}, axis, fidelity};
    }
    return {{dx, dz}, dy, {std::midpoint(lo.xMm, hi.xMm) - origin.xMm, lo.yMm - origin.yMm,
                         z - origin.zMm}, axis, fidelity};
}

detail::PlacedFeature validatePlacement(const RectangularFeatureInstance& feature,
                                        const RectangularPrismInstance& principal) {
    try {
        validate(feature);
        validate(principal);
        auto placed = detail::placeFeature(feature, principal.origin);
        detail::validateFeaturePlacement(placed);
        return placed;
    } catch (const std::runtime_error& error) {
        fail(Failure::InvalidInput, error.what());
    }
}

void checkFeatureMeasurement(const RectangularFeatureInstance& feature, const detail::PlacedFeature& placed,
                             const TopoDS_Solid& measured, double measuredVolume) {
    const auto actual = measureBounds(measured);
    if (!near(actual.minimum, placed.placement.minimum) || !near(actual.maximum, placed.placement.maximum) ||
        !near(dimensions(actual), placed.dimensions) || std::abs(measuredVolume - volumeMm3(feature)) > volumeTolerance) {
        fail(Failure::FailedEquivalence, "solid disagrees with the parameter bounds, dimensions or analytical volume");
    }
}

TopoDS_Solid buildFeature(const RectangularFeatureInstance& feature, const RectangularPrismInstance& principal) {
    const auto placed = validatePlacement(feature, principal);
    auto result = detail::makeRectangularSolid(placed.placement.minimum, placed.dimensions);
    checkFeatureMeasurement(feature, placed, result, validateGeneratedSolid(result));
    return result;
}

void requireEmpty(const SolidList& residual, const char* message) {
    if (!residual.empty()) fail(Failure::FailedContainment, message);
}

template<class Comparison>
void checkContainment(Comparison comparison, const char* message) {
    try {
        requireEmpty(comparison(), message);
    } catch (const geom::SolidComparisonError& error) {
        if (error.kind() == geom::SolidComparisonFailure::GeometricMismatch) {
            fail(Failure::FailedContainment, std::string(message) + ": " + error.what());
        }
        throw;
    }
}

void checkInside(const TopoDS_Solid& inner, const TopoDS_Solid& outer, const char* message) {
    checkContainment([&] { return geom::directedSolidDifference(inner, outer); }, message);
}

struct AnalyzedFeature {
    RectangularFeatureInstance parameters;
    FeatureQualification report;
    PrismBoundsMm bounds;
    double originalVolume;
};

AnalyzedFeature analyze(const Principal& principal, const TopoDS_Solid& original,
                        FeatureReference reference, bool authorized) {
    const double originalVolume = validateInputSolid(original);
    const auto bounds = measureBounds(original);
    dimensions(bounds);
    const auto boundary = inspectBoundary(original, bounds);
    if (reference.role == Role::Addition) {
        if (!boundary.rectangular) fail(Failure::UnsupportedFamily, "addition boundary is not an orthogonal box");
        checkContainment([&] { return geom::commonSolidMaterial(original, principal.solid); },
                         "addition intersects the principal with positive volume");
    } else {
        checkInside(original, principal.solid, "reference reduction extends outside the principal");
        if (!boundary.rectangular && !authorized) {
            fail(Failure::MissingAuthorization, "nonrectangular reduction requires individual envelope authorization");
        }
    }
    FeatureQualification report{};
    report.reference = reference;
    report.sides = sweepEvidence(boundary, principal);
    const auto axis = canonicalAxis(reference.role, report.sides);
    const auto fidelity = boundary.rectangular ? GeometricFidelity::Exact : GeometricFidelity::ConservativeReduction;
    const auto& origin = principal.parameters.origin;
    const auto parameters = recoverFeature(bounds, origin, axis, fidelity);
    report.principalRelativeBounds = {subtract(bounds.minimum, origin), subtract(bounds.maximum, origin)};
    dimensions(report.principalRelativeBounds);
    return {parameters, std::move(report), bounds, originalVolume};
}

TopoDS_Solid makeEnvelope(const Principal& principal, const TopoDS_Solid& original, const PrismBoundsMm& bounds) {
    auto envelope = detail::makeRectangularSolid(bounds.minimum, dimensions(bounds));
    validateGeneratedSolid(envelope);
    checkInside(original, envelope, "reference reduction extends outside the measured envelope");
    checkInside(envelope, principal.solid, "measured envelope extends outside the principal");
    return envelope;
}

double totalVolume(const SolidList& solids) {
    double total = 0;
    for (const auto& solid : solids) total += solid.volumeMm3;
    if (!std::isfinite(total)) fail(Failure::KernelFailure, "non-finite sum of Boolean solid volumes");
    return total;
}

ReductionResidual describeResidual(const geom::SolidResidual& solid, const PrismBoundsMm& envelope, Axis axis) {
    ReductionResidual result{solid.volumeMm3, measureBounds(solid.solid), {}, {}};
    const auto min = xyz(result.sourceBounds.minimum), max = xyz(result.sourceBounds.maximum);
    const auto lo = xyz(envelope.minimum), hi = xyz(envelope.maximum);
    const std::size_t w = axis == Axis::X ? 0 : 1;
    const std::size_t u = 1 - w;
    if (near(min[w], lo[w]) && near(max[w], hi[w]) && near(min[2], lo[2]) && near(max[2], hi[2])) {
        const bool minus = near(min[u], lo[u]), plus = near(max[u], hi[u]);
        if (minus && !plus) result.minusULateralOffsetMm = max[u] - lo[u];
        if (plus && !minus) result.plusULateralOffsetMm = hi[u] - min[u];
    }
    return result;
}

detail::ConservativeGeometry qualifyAnalyzed(AnalyzedFeature& analysis, const Principal& principal,
                                             const TopoDS_Solid& original,
                                             const RectangularFeatureInstance& proposed,
                                             const TopoDS_Solid& regenerated) {
    const auto placed = validatePlacement(proposed, principal.parameters);
    if (proposed.axis != analysis.parameters.axis || proposed.fidelity != analysis.parameters.fidelity) {
        fail(Failure::NoncanonicalMetadata, "axis or fidelity differs from canonical reference evidence");
    }
    const auto suppliedVolume = validateInputSolid(regenerated);
    TopoDS_Solid envelope;
    const bool conservative = proposed.fidelity == GeometricFidelity::ConservativeReduction;
    if (conservative) {
        envelope = makeEnvelope(principal, original, analysis.bounds);
        checkInside(original, regenerated, "reference reduction extends outside the regenerated envelope");
        checkInside(regenerated, principal.solid, "regenerated envelope extends outside the principal");
    }
    const auto& target = conservative ? envelope : original;
    analysis.report.referenceEquivalence = geom::verifySolidEquivalence(target, regenerated);
    const auto parameterBody = buildFeature(proposed, principal.parameters);
    analysis.report.parameterEquivalence = geom::verifySolidEquivalence(regenerated, parameterBody);
    checkFeatureMeasurement(proposed, placed, regenerated, suppliedVolume);
    const auto targetVolume = conservative ? validateGeneratedSolid(envelope) : analysis.originalVolume;
    checkFeatureMeasurement(proposed, placed, target, targetVolume);
    if (conservative) {
        auto residual = geom::directedSolidDifference(envelope, original);
        const auto residualVolume = totalVolume(residual);
        if (residual.empty() || std::abs((targetVolume - analysis.originalVolume) - residualVolume) > volumeTolerance) {
            fail(Failure::FailedEquivalence, "intentional envelope residual fails volume accounting");
        }
        ConservativeReductionReport report{analysis.originalVolume, targetVolume, residualVolume, {}};
        for (const auto& solid : residual) report.residuals.push_back(describeResidual(solid, analysis.bounds, proposed.axis));
        analysis.report.conservative = std::move(report);
        return {std::move(envelope), std::move(residual)};
    }
    return {};
}

std::optional<FeatureDiagnostic> validateAuthorization(const FeatureInputs& inputs, std::vector<bool>& authorized) {
    authorized.resize(inputs.reductions.size());
    for (const auto index : inputs.authorizedConservativeReductions) {
        const FeatureReference reference{Role::Reduction, index};
        if (index >= inputs.reductions.size() || authorized[index]) {
            return FeatureDiagnostic{reference, Failure::InvalidAuthorization,
                                     "out-of-range or repeated reduction authorization index"};
        }
        const auto& solid = inputs.reductions[index].solid;
        if (!solid.IsNull() && std::ranges::count_if(inputs.reductions, [&](const auto& candidate) {
                return solid.IsSame(candidate.solid);
            }) != 1) {
            return FeatureDiagnostic{reference, Failure::InvalidAuthorization,
                                     "authorized reduction reference aliases another input"};
        }
        authorized[index] = true;
    }
    return std::nullopt;
}

struct QualifiedFeature {
    RectangularFeatureInstance parameters;
    FeatureQualification report;
    TopoDS_Solid regenerated;
};

auto boundsKey(const QualifiedFeature& feature) {
    const auto& [lo, hi] = feature.report.principalRelativeBounds;
    return detail::boundsOrder(lo, hi);
}

std::vector<QualifiedFeature> translateFeatures(const Principal& principal, Role role,
                                                std::span<const geom::BooleanSolid> inputs,
                                                const std::vector<bool>& authorized,
                                                std::vector<FeatureDiagnostic>& failures) {
    std::vector<QualifiedFeature> qualified;
    for (std::size_t index = 0; index < inputs.size(); ++index) {
        const FeatureReference reference{role, index};
        try {
            qualified.push_back(featureOperation([&] {
                const auto& solid = inputs[index].solid;
                auto analysis = analyze(principal, solid, reference, role == Role::Reduction && authorized[index]);
                auto regenerated = buildFeature(analysis.parameters, principal.parameters);
                qualifyAnalyzed(analysis, principal, solid, analysis.parameters, regenerated);
                return QualifiedFeature{analysis.parameters, std::move(analysis.report), std::move(regenerated)};
            }));
        } catch (const FeatureError& error) {
            failures.push_back({reference, error.failure(), error.what()});
        }
    }
    std::ranges::stable_sort(qualified, {}, boundsKey);
    for (std::size_t index = 1; index < qualified.size(); ++index) {
        if (boundsKey(qualified[index - 1]) == boundsKey(qualified[index])) {
            const auto other = qualified[index - 1].report.reference.index;
            failures.push_back({qualified[index].report.reference, Failure::DuplicateRepresentation,
                                "duplicate box representation of input " + std::to_string(other)});
        }
    }
    return qualified;
}

void reportOverlaps(const std::vector<QualifiedFeature>& reductions, ElementTranslation& result) {
    for (std::size_t i = 0; i < reductions.size(); ++i) {
        for (std::size_t j = i + 1; j < reductions.size(); ++j) {
            const auto& a = reductions[i];
            const auto& b = reductions[j];
            if (!a.report.conservative && !b.report.conservative) continue;
            try {
                featureOperation([&] {
                    const auto common = geom::commonSolidMaterial(a.regenerated, b.regenerated);
                    if (!common.empty()) {
                        result.envelopeOverlaps.push_back({a.report.reference, b.report.reference, totalVolume(common)});
                    }
                });
            } catch (const FeatureError& error) {
                result.failures.push_back({a.report.reference, error.failure(), "overlap with reduction " +
                    std::to_string(b.report.reference.index) + ": " + error.what()});
            }
        }
    }
}

void publish(std::vector<QualifiedFeature>& input, std::vector<RectangularFeatureInstance>& parameters,
             std::vector<FeatureQualification>& reports) {
    for (auto& feature : input) {
        parameters.push_back(feature.parameters);
        reports.push_back(std::move(feature.report));
    }
}
} // namespace

TopoDS_Solid regenerateRectangularFeature(const RectangularFeatureInstance& feature,
                                         const RectangularPrismInstance& principal) {
    return featureOperation([&] { return buildFeature(feature, principal); });
}

PrismBoundsMm detail::measureFeatureBounds(const TopoDS_Shape& shape) {
    return featureOperation([&] { return measureBounds(shape); });
}

void detail::validateFeatureAuthorizations(const FeatureInputs& inputs) {
    std::vector<bool> authorized;
    if (const auto error = validateAuthorization(inputs, authorized)) {
        throw FeatureError(error->failure, error->message, error->reference);
    }
}

detail::QualifiedFeatureGeometry detail::qualifyFeatureGeometry(
    const geom::PrincipalPrismCandidate& candidate, const FeatureInputs& inputs, FeatureReference reference,
    const RectangularFeatureInstance& parameters, const TopoDS_Solid& regenerated) {
    try {
        return featureOperation([&] {
            std::vector<bool> authorized;
            if (const auto error = validateAuthorization(inputs, authorized)) {
                throw FeatureError(error->failure, error->message, error->reference);
            }
            if (reference.role != Role::Addition && reference.role != Role::Reduction) {
                fail(Failure::InvalidInput, "expected addition or reduction reference");
            }
            const auto parts = reference.role == Role::Addition ? inputs.additions : inputs.reductions;
            if (reference.index >= parts.size()) fail(Failure::InvalidInput, "feature reference out of range");
            const auto principal = [&] {
                try {
                    return featureOperation([&] { return qualifyPrincipal(candidate); });
                } catch (const FeatureError& error) {
                    throw FeatureError(error.failure(), error.what(), FeatureReference{Role::Principal, 0});
                }
            }();
            const auto& solid = parts[reference.index].solid;
            auto analysis = analyze(principal, solid, reference, reference.role == Role::Reduction && authorized[reference.index]);
            auto conservative = qualifyAnalyzed(analysis, principal, solid, parameters, regenerated);
            return QualifiedFeatureGeometry{std::move(analysis.report), std::move(conservative)};
        });
    } catch (const FeatureError& error) {
        if (error.reference()) throw;
        throw FeatureError(error.failure(), error.what(), reference);
    }
}

FeatureQualification qualifyRectangularFeature(const geom::PrincipalPrismCandidate& candidate,
                                               const FeatureInputs& inputs, FeatureReference reference,
                                               const RectangularFeatureInstance& parameters,
                                               const TopoDS_Solid& regenerated) {
    return detail::qualifyFeatureGeometry(candidate, inputs, reference, parameters, regenerated).report;
}

ElementTranslation translateParametricElement(std::string_view basename, const geom::PrincipalPrismCandidate& candidate,
                                               const FeatureInputs& inputs) {
    ElementTranslation result;
    std::vector<bool> authorized;
    if (auto error = validateAuthorization(inputs, authorized)) {
        result.failures.push_back(std::move(*error));
        return result;
    }
    Principal principal;
    try {
        principal = featureOperation([&] { return qualifyPrincipal(candidate); });
    } catch (const FeatureError& error) {
        result.failures.push_back({{Role::Principal, 0}, error.failure(), error.what()});
        return result;
    }
    auto additions = translateFeatures(principal, Role::Addition, inputs.additions, authorized, result.failures);
    auto reductions = translateFeatures(principal, Role::Reduction, inputs.reductions, authorized, result.failures);
    reportOverlaps(reductions, result);
    ParametricElement model{classifyFilename(basename), principal.parameters, {}, {}};
    publish(additions, model.additions, result.additions);
    publish(reductions, model.reductions, result.reductions);
    if (result.failures.empty()) result.element = std::move(model);
    return result;
}
} // namespace smd_parametric
