#include "smd_parametric/feature_adapter.hpp"
#include "smd_parametric/element_adapter.hpp"
#include "smd_geometry/solid_comparison.hpp"
#include "smd/parser.hpp"

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <numeric>
#include <optional>
#include <sstream>

namespace {
namespace g = smd_geometry;
using namespace smd_parametric;
using Axis = ExtrusionAxis;
using Role = ConstructiveRole;
using Failure = FeatureFailure;
using Fidelity = GeometricFidelity;

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

void close(double actual, double expected, double tolerance = 1e-7) {
    if (!(std::abs(actual - expected) <= tolerance)) {
        std::ostringstream message;
        message.precision(17);
        message << "measured " << actual << ", expected " << expected << " within " << tolerance;
        throw std::runtime_error(message.str());
    }
}

void point(const SourceLocalTranslation& actual, double x, double y, double z) {
    close(actual.xMm, x);
    close(actual.yMm, y);
    close(actual.zMm, z);
}

PrismBoundsMm measuredBounds(const TopoDS_Shape& shape) {
    Bnd_Box bounds;
    BRepBndLib::AddOptimal(shape, bounds, false, false);
    require(!bounds.IsVoid() && !bounds.IsOpen(), "test requires finite closed bounds");
    PrismBoundsMm result{};
    auto& [lo, hi] = result;
    bounds.Get(lo.xMm, lo.yMm, lo.zMm, hi.xMm, hi.yMm, hi.zMm);
    return result;
}

TopoDS_Solid box(double x, double y, double z, double dx, double dy, double dz) {
    return BRepPrimAPI_MakeBox(gp_Pnt(x, y, z), dx, dy, dz).Solid();
}

const g::PrincipalPrismCandidate& base() {
    static const g::PrincipalPrismCandidate candidate{box(-10, -20, 0, 20, 40, 100),
        {-10, -20, 0}, {10, 20, 100}, {20, 40, 100}, 73};
    return candidate;
}

TopoDS_Solid singleSolid(const TopoDS_Shape& shape) {
    TopExp_Explorer solids(shape, TopAbs_SOLID);
    require(solids.More(), "expected solid");
    const auto solid = TopoDS::Solid(solids.Current());
    solids.Next();
    require(!solids.More(), "expected one solid");
    return solid;
}

TopoDS_Solid prism(std::initializer_list<gp_Pnt> points, const gp_Vec& length) {
    BRepBuilderAPI_MakePolygon polygon;
    for (const auto& vertex : points) polygon.Add(vertex);
    polygon.Close();
    BRepBuilderAPI_MakeFace face(polygon.Wire());
    return singleSolid(BRepPrimAPI_MakePrism(face.Face(), length).Shape());
}

TopoDS_Solid taperedPocket() {
    return prism({{-3, -20, 35}, {3, -20, 35}, {5, -20, 40}, {-5, -20, 40}}, {0, 10, 0});
}

g::BooleanSolid constituent(TopoDS_Solid solid) {
    // Stale metadata must not supply any geometry measurement.
    return {std::move(solid), -123, {}};
}

std::string snapshot(const TopoDS_Shape& shape) {
    if (shape.IsNull()) return {};
    std::ostringstream out;
    BRepTools::Write(shape, out, true, true, TopTools_FormatVersion_VERSION_3);
    return out.str();
}

std::string read(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    require(input.good(), "cannot read fixture");
    return {std::istreambuf_iterator<char>(input), {}};
}

void printedFailure(const FeatureDiagnostic& diagnostic) {
    const char role = diagnostic.reference.role == Role::Addition ? 'A' :
                      diagnostic.reference.role == Role::Reduction ? 'R' : 'B';
    std::cout << role << '[' << diagnostic.reference.index << "] " << diagnostic.message << '\n';
}

void failed(const ElementTranslation& result, Failure kind, Role role, std::size_t referenceIndex) {
    require(!result.element, "failure must withhold complete model");
    for (const auto& failure : result.failures) printedFailure(failure);
    require(std::ranges::any_of(result.failures, [&](const auto& diagnostic) {
        return diagnostic.failure == kind && diagnostic.reference.role == role &&
               diagnostic.reference.index == referenceIndex;
    }), "expected qualified failure reason, role and reference index");
}

template<class Operation>
void rejects(Failure expected, Operation operation, std::string_view detail = {}) {
    try {
        operation();
    } catch (const FeatureError& error) {
        std::cout << "expected rejection " << error.what() << '\n';
        require(error.failure() == expected && std::string_view(error.what()).find(detail) != detail.npos,
                "unexpected feature error");
        return;
    }
    throw std::runtime_error("expected feature rejection");
}

void equivalenceEvidence(const FeatureQualification& report) {
    for (const auto& verification : {report.referenceEquivalence, report.parameterEquivalence}) {
        require(verification.sourceMinusReconstructedSolids == 0 &&
                verification.reconstructedMinusSourceSolids == 0 &&
                verification.sourceFacesCovered >= 6 && verification.reconstructedFacesCovered >= 6,
                "expected both geometric comparisons with complete bounded-face coverage");
    }
}

void attachments() {
    const auto check = [](const TopoDS_Solid& solid, Axis axis, SweepSideEvidence sides) {
        const std::array additions{constituent(solid)};
        const auto result = translateParametricElement("ST-synthetic.smd", base(), {additions, {}});
        for (const auto& failure : result.failures) printedFailure(failure);
        require(result.element && result.element->additions.size() == 1, "one attached addition required");
        require(result.element->classification == EngineeringClassification::Column, "element classification");
        require(result.element->additions.front().axis == axis, "wrong attachment axis");
        const auto& evidence = result.additions.front().sides;
        require(evidence.minusX == sides.minusX && evidence.plusX == sides.plusX &&
                evidence.minusY == sides.minusY && evidence.plusY == sides.plusY, "wrong signed attachment");
        equivalenceEvidence(result.additions.front());
        return result.element->additions.front();
    };
    const auto plusX = check(box(10, -3.25, 13.25, 3.125, 8.75, 7.125), Axis::X, {.plusX = true});
    close(plusX.type.bxMm, 8.75);
    close(plusX.type.byMm, 7.125);
    close(plusX.lengthMm, 3.125);
    close(plusX.start.xMm, 10);
    close(plusX.start.yMm, 1.125);
    close(plusX.start.zMm, 16.8125);
    const auto minusX = check(box(-13, -3, 13, 3, 8, 7), Axis::X, {.minusX = true});
    close(minusX.start.xMm, -13);
    check(box(-4, 20, 13, 8, 3, 7), Axis::Y, {.plusY = true});
    const auto minusY = check(box(-4, -23, 13, 8, 3, 7), Axis::Y, {.minusY = true});
    close(minusY.start.yMm, -23);
    close(minusY.type.bxMm, 8);
    close(minusY.type.byMm, 7);
    check(box(10, 18, 13, 3, 8, 7), Axis::X, {.plusX = true});

    BRepAlgoAPI_Fuse fuse(box(10, -5, 13, 3, 5, 7), box(10, 0, 13, 3, 4, 7));
    require(fuse.IsDone() && !fuse.HasWarnings(), "synthetic split box fuse");
    const auto split = singleSolid(fuse.Shape());
    int faces = 0;
    for (TopExp_Explorer it(split, TopAbs_FACE); it.More(); it.Next()) ++faces;
    require(faces > 6, "test requires actually subdivided box boundaries");
    check(split, Axis::X, {.plusX = true});

    // B can also contain equivalent splits on the same geometric sweep side.
    BRepAlgoAPI_Fuse splitPrincipal(box(-10, -20, 0, 20, 40, 50), box(-10, -20, 50, 20, 40, 50));
    require(splitPrincipal.IsDone() && !splitPrincipal.HasWarnings(), "synthetic split B fuse");
    auto dividedBase = base();
    dividedBase.solid = singleSolid(splitPrincipal.Shape());
    const std::array attachedToBoth{constituent(box(10, -3, 45, 3, 8, 10))};
    const auto divided = translateParametricElement("", dividedBase, {attachedToBoth, {}});
    require(divided.element && divided.additions.front().sides.plusX, "splits of B must group as a single side");

    for (const auto& solid : {
             box(10, 20, 100, 3, 8, 7), // point
             box(10, 20, 13, 3, 8, 7),  // edge
             box(-4, -3, 100, 8, 6, 7), // cap
             box(11, 0, 13, 3, 8, 7),   // absent
         }) {
        const std::array additions{constituent(solid)};
        failed(translateParametricElement("", base(), {additions, {}}), Failure::UnresolvedAttachment, Role::Addition, 0);
    }
    const std::array intersecting{constituent(box(9, 0, 13, 3, 8, 7))};
    failed(translateParametricElement("", base(), {intersecting, {}}), Failure::FailedContainment, Role::Addition, 0);
}

void nearContact() {
    const double side = measuredBounds(base().solid).maximum.xMm;
    const double tolerance = std::max(g::distanceToleranceMm, g::booleanToleranceMm);
    for (const double scale : {0.99, 1.0, 1.01, 10.0}) {
        const std::array additions{constituent(box(side + scale * tolerance, -3, 13, 3, 8, 7))};
        const double gap = measuredBounds(additions.front().solid).minimum.xMm - side;
        require(gap > 0 && (scale != 10.0 || gap > tolerance), "test requires a positive measured gap");
        const auto result = translateParametricElement("", base(), {additions, {}});
        std::cout << "near-contact gap " << std::setprecision(17) << gap << std::setprecision(6) << " mm: ";
        if (result.element) {
            std::cout << "qualified within tolerance" << '\n';
            require(gap <= g::distanceToleranceMm && gap <= g::booleanToleranceMm,
                    "separation above the established tolerance must not produce attachment evidence");
            require(result.failures.empty() && result.additions.size() == 1 &&
                    result.element->additions.size() == 1 && result.element->additions.front().axis == Axis::X,
                    "near-contact qualification must report one canonical X addition");
            const auto& report = result.additions.front();
            require(report.reference.role == Role::Addition && report.reference.index == 0 && report.sides.plusX &&
                    !report.sides.minusX && !report.sides.minusY && !report.sides.plusY,
                    "qualified near contact must describe only the +X side of the supplied addition");
            equivalenceEvidence(report);
            continue;
        }

        require(result.additions.empty() && result.failures.size() == 1,
                "failed near contact must withhold the model and qualified attachment evidence");
        const auto& diagnostic = result.failures.front();
        require(diagnostic.reference.role == Role::Addition && diagnostic.reference.index == 0,
                "near-contact diagnostic must identify the supplied addition");
        if (scale != 10.0 && diagnostic.failure == Failure::KernelFailure) {
            std::cout << "kernel failure or inconclusive operation ";
        } else {
            require(diagnostic.failure == Failure::UnresolvedAttachment,
                    "expected geometric rejection for missing longitudinal attachment");
            std::cout << "geometric rejection ";
        }
        printedFailure(diagnostic);
    }
}

void offsetPlacement() {
    const g::PrincipalPrismCandidate offset{box(19.125, -40.75, 100.25, 20, 40, 100),
        {19.125, -40.75, 100.25}, {39.125, -0.75, 200.25}, {20, 40, 100}, 7};
    const std::array additions{constituent(box(39.125, -15.125, 105.75, 3.125, 2.375, 4.25)),
                               constituent(box(25.25, -45.75, 105.75, 2.375, 5, 4.25))};
    const auto result = translateParametricElement("", offset, {additions, {}});
    require(result.element && result.element->additions.size() == 2, "offset principal translation");
    point(result.element->principal.origin, 29.125, -20.75, 100.25);
    for (std::size_t i = 0; i < result.additions.size(); ++i) {
        const auto& model = result.element->additions[i];
        close(model.type.bxMm, 2.375);
        close(model.type.byMm, 4.25);
        close(model.start.zMm, 7.625);
        auto regenerated = regenerateRectangularFeature(model, result.element->principal);
        g::verifySolidEquivalence(additions[result.additions[i].reference.index].solid, regenerated);
        if (model.axis == Axis::X) {
            close(model.start.xMm, 10);
            close(model.start.yMm, 6.8125);
            close(model.lengthMm, 3.125);
        } else {
            close(model.start.xMm, -2.6875);
            close(model.start.yMm, -25);
            close(model.lengthMm, 5);
        }
    }
}

void reductionAxes() {
    struct Case {
        TopoDS_Solid solid;
        Axis axis;
        SweepSideEvidence sides;
    };
    const std::array cases{
        Case{box(5, -3, 13, 5, 8, 7), Axis::X, {.plusX = true}},
        Case{box(-4, 16, 13, 8, 4, 7), Axis::Y, {.plusY = true}},
        Case{box(-10, -3, 13, 20, 8, 7), Axis::X, {.minusX = true, .plusX = true}},
        Case{box(-4, -20, 13, 8, 40, 7), Axis::Y, {.minusY = true, .plusY = true}},
        Case{box(5, 15, 13, 5, 5, 7), Axis::X, {.plusX = true, .plusY = true}},
        Case{box(5, 12, 13, 5, 8, 7), Axis::X, {.plusX = true, .plusY = true}},
        Case{box(-4, -3, 93, 8, 6, 7), Axis::X, {}},
        Case{box(-4, -3, 30, 8, 6, 7), Axis::X, {}}
    };
    for (const auto& [solid, axis, sides] : cases) {
        const std::array reductions{constituent(solid)};
        const std::array<std::size_t, 1> authorization{0};
        const auto result = translateParametricElement("", base(), {{}, reductions, authorization});
        require(result.element && result.element->reductions.size() == 1, "expected exact reduction");
        const auto& model = result.element->reductions.front();
        require(model.axis == axis && model.fidelity == Fidelity::Exact, "canonical reduction axis or exact-first rule");
        const auto& report = result.reductions.front();
        require(report.sides.minusX == sides.minusX && report.sides.plusX == sides.plusX &&
                report.sides.minusY == sides.minusY && report.sides.plusY == sides.plusY, "wrong opening evidence");
        require(!report.conservative, "exact box must remain exact even if authorized");
        equivalenceEvidence(report);
    }
}

void exactControls() {
    const auto original = box(5, 12, 13, 5, 8, 7);
    const std::array reductions{constituent(original)};
    const std::array<std::size_t, 1> authorized{0};
    const FeatureInputs inputs{{}, reductions, authorized};
    const FeatureReference ref{Role::Reduction, 0};
    const auto result = translateParametricElement("", base(), inputs);
    require(result.element.has_value(), "expected exact starting box");
    const auto canonical = result.element->reductions.front();
    const auto& principal = result.element->principal;
    const auto generated = regenerateRectangularFeature(canonical, principal);
    const auto before = snapshot(original), suppliedBefore = snapshot(generated);
    const auto principalBefore = snapshot(base().solid);
    require(!generated.IsSame(original), "regeneration must be fresh");
    equivalenceEvidence(qualifyRectangularFeature(base(), inputs, ref, canonical, generated));

    auto wrong = canonical;
    wrong.type.byMm += 1;
    rejects(Failure::FailedEquivalence, [&] { qualifyRectangularFeature(base(), inputs, ref, wrong, generated); },
            "verify-residuals");
    wrong = canonical;
    wrong.start.zMm += 1;
    rejects(Failure::FailedEquivalence, [&] { qualifyRectangularFeature(base(), inputs, ref, wrong, generated); },
            "verify-residuals");
    const RectangularFeatureInstance wrongAxis{{5, 7}, 8, {7.5, 12, 16.5}, Axis::Y, Fidelity::Exact};
    const auto equivalentWrong = regenerateRectangularFeature(wrongAxis, principal);
    g::verifySolidEquivalence(original, equivalentWrong);
    rejects(Failure::NoncanonicalMetadata, [&] { qualifyRectangularFeature(base(), inputs, ref, wrongAxis, equivalentWrong); });
    wrong = canonical;
    wrong.fidelity = Fidelity::ConservativeReduction;
    rejects(Failure::NoncanonicalMetadata, [&] { qualifyRectangularFeature(base(), inputs, ref, wrong, generated); });
    const auto shifted = box(4, 12, 13, 5, 8, 7);
    close(g::validatedSolidVolumeMm3(shifted), g::validatedSolidVolumeMm3(original));
    rejects(Failure::FailedEquivalence, [&] { qualifyRectangularFeature(base(), inputs, ref, canonical, shifted); },
            "verify-residuals");

    BRepAlgoAPI_Cut cut(original, box(9.875, 14, 15, 1, 2, 2));
    require(cut.IsDone() && !cut.HasWarnings(), "synthetic notch");
    const auto notched = singleSolid(cut.Shape());
    close(g::validatedSolidVolumeMm3(original) - g::validatedSolidVolumeMm3(notched), 0.5);
    g::verifySolidEquivalence(notched, notched);
    rejects(Failure::FailedEquivalence, [&] { qualifyRectangularFeature(base(), inputs, ref, canonical, notched); },
            "verify-residuals");
    const std::array notchedRefs{constituent(notched)};
    rejects(Failure::MissingAuthorization,
            [&] { qualifyRectangularFeature(base(), {{}, notchedRefs}, ref, canonical, notched); });
    rejects(Failure::NoncanonicalMetadata,
            [&] { qualifyRectangularFeature(base(), {{}, notchedRefs, authorized}, ref, canonical, notched); });
    wrong = canonical;
    wrong.fidelity = Fidelity::ConservativeReduction;
    // Both containment cuts pass for the two identical notched solids. The
    // independent measured envelope must nevertheless reject the impostor.
    rejects(Failure::FailedEquivalence,
            [&] { qualifyRectangularFeature(base(), {{}, notchedRefs, authorized}, ref, wrong, notched); },
            "verify-residuals");
    require(snapshot(original) == before && snapshot(generated) == suppliedBefore &&
            snapshot(base().solid) == principalBefore, "qualifier mutated caller solids");
}

void conservativeControls() {
    const std::array reductions{constituent(taperedPocket())};
    const std::array<std::size_t, 1> authorized{0};
    const FeatureInputs inputs{{}, reductions, authorized};
    const FeatureReference ref{Role::Reduction, 0};
    const auto result = translateParametricElement("", base(), inputs);
    for (const auto& failure : result.failures) printedFailure(failure);
    require(result.element && result.reductions.front().conservative, "expected conservative pocket");
    const auto& model = result.element->reductions.front();
    require(model.axis == Axis::Y && model.fidelity == Fidelity::ConservativeReduction, "conservative fidelity and axis");
    const auto& principal = result.element->principal;
    auto wrong = model;
    wrong.type.bxMm -= 1;
    auto regenerated = regenerateRectangularFeature(wrong, principal);
    rejects(Failure::FailedContainment, [&] { qualifyRectangularFeature(base(), inputs, ref, wrong, regenerated); },
            "outside the regenerated envelope");
    wrong = model;
    wrong.start.yMm -= 1;
    wrong.lengthMm += 1;
    regenerated = regenerateRectangularFeature(wrong, principal);
    rejects(Failure::FailedContainment, [&] { qualifyRectangularFeature(base(), inputs, ref, wrong, regenerated); },
            "envelope extends outside the principal");
    wrong = model;
    wrong.type.bxMm += 1;
    regenerated = regenerateRectangularFeature(wrong, principal);
    rejects(Failure::FailedEquivalence, [&] { qualifyRectangularFeature(base(), inputs, ref, wrong, regenerated); },
            "verify-residuals");
    regenerated = regenerateRectangularFeature(model, principal);
    rejects(Failure::MissingAuthorization, [&] { qualifyRectangularFeature(base(), {{}, reductions}, ref, model, regenerated); });
    wrong = model;
    wrong.start.zMm += 0.25;
    rejects(Failure::FailedEquivalence, [&] { qualifyRectangularFeature(base(), inputs, ref, wrong, regenerated); },
            "verify-residuals");
    const std::array outside{constituent(box(8, 0, 30, 3, 3, 4))};
    failed(translateParametricElement("", base(), {{}, outside, authorized}), Failure::FailedContainment, Role::Reduction, 0);
    const std::array oblique{constituent(prism({{10, 0, 25}, {15, 0, 25}, {10, 0, 30}}, {0, 6, 0}))};
    failed(translateParametricElement("", base(), {oblique, reductions, authorized}), Failure::UnsupportedFamily, Role::Addition, 0);
}

void correspondence() {
    const auto empty = translateParametricElement("beam.smd", base(), {});
    require(empty.element && empty.element->classification == EngineeringClassification::Unclassified &&
            empty.element->additions.empty() && empty.element->reductions.empty(), "empty collections");
    const std::array additions{constituent(box(-13, -3, 35, 3, 8, 7)), constituent(box(-4, 20, 13, 8, 3, 7)),
        constituent(box(-15, -13, 35, 5, 8, 7)), constituent(box(10, -3.00000001, 35, 3, 8, 7))};
    const std::array reductions{constituent(box(-4, 16, 53, 8, 4, 7)), constituent(box(5, -3, 13, 5, 8, 7))};
    const FeatureInputs input{additions, reductions};
    const auto result = translateParametricElement("", base(), input);
    require(result.element && result.element->additions.size() == 4 && result.element->reductions.size() == 2,
            "multiple features in each role");
    const std::array<std::size_t, 4> additionOrder{1, 2, 3, 0};
    for (std::size_t i = 0; i < additionOrder.size(); ++i) {
        require(result.additions[i].reference.role == Role::Addition &&
                result.additions[i].reference.index == additionOrder[i], "strict unrounded order");
        const auto solid = regenerateRectangularFeature(result.element->additions[i], result.element->principal);
        g::verifySolidEquivalence(additions[additionOrder[i]].solid, solid);
    }
    require(result.reductions[0].reference.index == 1 && result.reductions[1].reference.index == 0,
            "reduction correspondence");
    const std::array duplicates{additions[0], constituent(box(-13, -3, 35, 3, 8, 7))};
    failed(translateParametricElement("", base(), {duplicates, reductions}), Failure::DuplicateRepresentation, Role::Addition, 1);

    // Disjoint triangles with partially overlapping envelopes.
    const std::array wedges{
        constituent(prism({{-7, -9, 55}, {1, -9, 55}, {-7, -1, 55}}, {0, 0, 4})),
        constituent(prism({{-5, 1, 55}, {3, -7, 55}, {3, 1, 55}}, {0, 0, 4}))
    };
    require(g::commonSolidMaterial(wedges[0].solid, wedges[1].solid).empty(), "original wedges must be disjoint");
    const std::array<std::size_t, 2> both{0, 1};
    const auto overlap = translateParametricElement("", base(), {{}, wedges, both});
    require(overlap.element && overlap.envelopeOverlaps.size() == 1, "overlap is reported without changing the feature model");
    const auto& pair = overlap.envelopeOverlaps.front();
    require(pair.first.index == 0 && pair.second.index == 1, "overlap correspondence");
    close(pair.commonVolumeMm3, 144);
    const auto partial = translateParametricElement("", base(), {{}, wedges, std::span{both}.first(1)});
    failed(partial, Failure::MissingAuthorization, Role::Reduction, 1);
    require(partial.reductions.size() == 1 && partial.reductions[0].reference.index == 0,
            "successful diagnostics available without a partial model");
}

void invalidInputs() {
    const g::BooleanSolid empty{};
    const std::array reductions{constituent(taperedPocket()), empty};
    const std::array<std::size_t, 1> range{2}, valid{1}, alias{0};
    const std::array<std::size_t, 2> duplicate{0, 0};
    failed(translateParametricElement("", base(), {{}, reductions, range}), Failure::InvalidAuthorization, Role::Reduction, 2);
    failed(translateParametricElement("", base(), {{}, reductions, duplicate}), Failure::InvalidAuthorization, Role::Reduction, 0);
    const std::array aliases{reductions[0], reductions[0]};
    failed(translateParametricElement("", base(), {{}, aliases, alias}), Failure::InvalidAuthorization, Role::Reduction, 0);
    failed(translateParametricElement("", base(), {{}, reductions, valid}), Failure::InvalidInput, Role::Reduction, 1);
    const auto misplacedCandidate = g::PrincipalPrismCandidate{base().solid, {-11, -20, 0}, {9, 20, 100}, {20, 40, 100}, 73};
    failed(translateParametricElement("", misplacedCandidate, {}), Failure::InvalidInput, Role::Principal, 0);
    auto reversed = taperedPocket();
    reversed.Reverse();
    const std::array invalid{constituent(reversed)};
    failed(translateParametricElement("", base(), {{}, invalid, alias}), Failure::InvalidInput, Role::Reduction, 0);
    const auto principal = recoverRectangularPrism(base());
    const RectangularFeatureInstance tiny{{2, 2}, 1e-8, {0, 0, 40}, Axis::X, Fidelity::Exact};
    rejects(Failure::KernelFailure, [&] { regenerateRectangularFeature(tiny, principal); });
    auto distantPrincipal = principal;
    distantPrincipal.origin.xMm = 1e20;
    distantPrincipal.type.bxMm = 1e10;
    rejects(Failure::InvalidInput, [&] { regenerateRectangularFeature({{2, 2}, 1, {0, 0, 40}, Axis::X, Fidelity::Exact}, distantPrincipal); });
}

// Source-local bounds from GEO-05-INVESTIGATION.md. These identify the
// expected geometry independently of the current OCCT traversal order.
constexpr PrismBoundsMm s6Reduction{{-110, -250, 9380}, {110, 50, 10235}};
constexpr PrismBoundsMm steppedHeadReduction{{-225, -225, 13050}, {225, 225, 13789.950230535907}};

std::span<const PrismBoundsMm> unsupportedAdditionBounds(std::string_view filename) {
    static constexpr PrismBoundsMm pocketHeadCut[]{
        {{-700, -350, 4185}, {-350, 170, 4985}}
    };
    static constexpr PrismBoundsMm craneCorbels[]{
        {{-650, -350, 4185}, {-300, 170, 4985}},
        {{300, -350, 4185}, {650, 170, 4985}}
    };
    static constexpr PrismBoundsMm variableCorbels[]{
        {{-700, -350, 4185}, {-350, 150, 4985}},
        {{350, -350, 3415}, {700, 150, 4215}}
    };
    static constexpr PrismBoundsMm wideHead[]{
        {{-400, -300, 4085}, {-300, 300, 4685}},
        {{300, -300, 4085}, {400, 300, 4685}}
    };
    if (filename == "COL_1-POCKET_1-SIDECUT-HEAD_2-SIDES-VARIABLECORBEL.smd") return pocketHeadCut;
    if (filename == "COL_SINGLESIDE-CUT-HEAD_2-SIDES-CRANECORBEL.smd") return craneCorbels;
    if (filename == "COL_SINGLESIDE-CUT-HEAD_3-SIDES-VARIABLECORBEL.smd") return variableCorbels;
    if (filename == "COL_PLAIN_WIDE-HEAD.smd") return wideHead;
    throw std::runtime_error("missing unsupported-addition inventory for " + std::string(filename));
}

bool samePoint(const SourceLocalTranslation& a, const SourceLocalTranslation& b) {
    return std::abs(a.xMm - b.xMm) <= g::distanceToleranceMm &&
           std::abs(a.yMm - b.yMm) <= g::distanceToleranceMm &&
           std::abs(a.zMm - b.zMm) <= g::distanceToleranceMm;
}

std::vector<std::size_t> inventoryReferences(std::span<const g::BooleanSolid> inputs,
                                             std::span<const PrismBoundsMm> inventory) {
    std::vector<PrismBoundsMm> measured;
    for (const auto& input : inputs) measured.push_back(measuredBounds(input.solid));
    std::vector<std::size_t> references;
    for (const auto& expected : inventory) {
        std::optional<std::size_t> match;
        for (std::size_t i = 0; i < measured.size(); ++i) {
            if (samePoint(measured[i].minimum, expected.minimum) &&
                samePoint(measured[i].maximum, expected.maximum)) {
                require(!match, "inventory bounds match multiple current inputs");
                match = i;
            }
        }
        require(match.has_value(), "no current input matches the inventory bounds");
        require(std::ranges::find(references, *match) == references.end(),
                "inventory entries must match distinct current inputs");
        references.push_back(*match);
    }
    return references;
}

void verifySpecimenRejections(const ElementTranslation& result, const FeatureInputs& input,
                              const g::PrincipalPrismCandidate& principal, Role rejectedRole,
                              Failure reason, std::span<const PrismBoundsMm> rejectedBounds) {
    const auto rejected = inventoryReferences(
        rejectedRole == Role::Addition ? input.additions : input.reductions, rejectedBounds);
    require(!result.element, "failure must withhold complete model");
    for (const auto& diagnostic : result.failures) printedFailure(diagnostic);
    require(result.failures.size() == rejected.size(), "wrong number of specimen rejections");
    for (const auto reference : rejected) {
        require(std::ranges::count_if(result.failures, [&](const auto& diagnostic) {
            return diagnostic.failure == reason && diagnostic.reference.role == rejectedRole &&
                   diagnostic.reference.index == reference;
        }) == 1, "expected exactly one rejection with the reason, role and current input matched by inventory bounds");
    }

    const auto& lo = principal.minimumLocalMm;
    const auto& hi = principal.maximumLocalMm;
    const auto verifySuccesses = [&](Role role, auto references, const auto& reports) {
        const auto excluded = role == rejectedRole ? std::span<const std::size_t>{rejected} : std::span<const std::size_t>{};
        require(reports.size() == references.size() - excluded.size(), "wrong number of successful constituents");
        std::vector<bool> reported(references.size(), false);
        for (const auto& report : reports) {
            const auto index = report.reference.index;
            require(report.reference.role == role && index < references.size() &&
                    std::ranges::find(excluded, index) == excluded.end() && !reported[index],
                    "report must identify a distinct, successful current input");
            reported[index] = true;
            const auto bounds = measuredBounds(references[index].solid);
            const auto checkRelative = [&](const auto& actual, const auto& source) {
                point(actual, source.xMm - std::midpoint(lo.x, hi.x),
                      source.yMm - std::midpoint(lo.y, hi.y), source.zMm - lo.z);
            };
            checkRelative(report.principalRelativeBounds.minimum, bounds.minimum);
            checkRelative(report.principalRelativeBounds.maximum, bounds.maximum);
            require(!report.conservative, "successful constituents in rejected specimens must be exact");
            equivalenceEvidence(report);
        }
    };
    verifySuccesses(Role::Addition, input.additions, result.additions);
    verifySuccesses(Role::Reduction, input.reductions, result.reductions);
}

void verifyS6OmissionGeometry(std::span<const g::SolidResidual> residuals) {
    require(residuals.size() == 2, "S6 independent residual count");
    const std::array expected{
        prism({{-110, -250, 9380}, {-90, -250, 9380}, {-110, -250, 10235}}, {0, 300, 0}),
        prism({{110, -250, 9380}, {90, -250, 9380}, {110, -250, 10235}}, {0, 300, 0})
    };
    for (const auto& wedge : expected) {
        const auto present = std::ranges::find_if(residuals, [&](const auto& residual) {
            return g::directedSolidDifference(residual.solid, wedge).empty();
        });
        require(present != residuals.end(), "missing independent S6 triangular prism");
        g::verifySolidEquivalence(present->solid, wedge);
        close(present->volumeMm3, 2565000, 1e-5);
    }
}

void verifyS6(const ElementTranslation& result, const g::PrincipalPrismCandidate& principal,
              const FeatureInputs& input, std::size_t authorizedIndex) {
    const auto& feature = result.element->reductions.front();
    require(feature.axis == Axis::Y && feature.fidelity == Fidelity::ConservativeReduction, "S6 Y and conservative");
    close(feature.type.bxMm, 220);
    close(feature.type.byMm, 855);
    close(feature.lengthMm, 300);
    close(feature.start.xMm, 0);
    close(feature.start.yMm, -250);
    close(feature.start.zMm, 11107.5);
    const auto& report = result.reductions.front();
    require(report.reference.role == Role::Reduction && report.reference.index == authorizedIndex,
            "S6 report must identify the explicitly authorized current reduction");
    require(report.sides.minusY && !report.sides.plusY && !report.sides.minusX && !report.sides.plusX,
            "S6 opening must come from original R");
    require(report.conservative.has_value(), "S6 conservative report");
    const auto& ideal = *report.conservative;
    close(ideal.originalVolumeMm3, 51300000, 1e-5);
    close(ideal.envelopeVolumeMm3, 56430000, 1e-5);
    close(ideal.residualVolumeMm3, 5130000, 1e-5);
    require(ideal.residuals.size() == 2, "S6 two residual solids");
    auto sorted = ideal.residuals;
    std::ranges::sort(sorted, {}, [](const auto& residual) { return residual.sourceBounds.minimum.xMm; });
    point(sorted[0].sourceBounds.minimum, -110, -250, 9380);
    point(sorted[0].sourceBounds.maximum, -90, 50, 10235);
    point(sorted[1].sourceBounds.minimum, 90, -250, 9380);
    point(sorted[1].sourceBounds.maximum, 110, 50, 10235);
    require(sorted[0].minusULateralOffsetMm && !sorted[0].plusULateralOffsetMm &&
            sorted[1].plusULateralOffsetMm && !sorted[1].minusULateralOffsetMm, "S6 signed U offsets");
    close(*sorted[0].minusULateralOffsetMm, 20);
    close(*sorted[1].plusULateralOffsetMm, 20);
    for (const auto& residual : sorted) close(residual.volumeMm3, 2565000, 1e-5);

    const auto regenerated = regenerateRectangularFeature(feature, result.element->principal);
    const auto& original = input.reductions[authorizedIndex].solid;
    require(g::directedSolidDifference(original, regenerated).empty() &&
            g::directedSolidDifference(regenerated, principal.solid).empty(), "S6 independent containment");
    const auto residuals = g::directedSolidDifference(regenerated, original);
    verifyS6OmissionGeometry(residuals);
    std::cout << "S6 original 51300000, envelope 56430000, residual 5130000 mm^3 in two 2565000 mm^3 triangular prisms, 20 mm per side\n";
}

void verifyWholeSpecimen(const ElementTranslation& translation, const TopoDS_Solid& source,
                         const g::PrincipalPrismCandidate& principal, const FeatureInputs& input) {
    const auto& model = *translation.element;
    std::vector<FeatureReference> additions, reductions;
    for (const auto& report : translation.additions) additions.push_back(report.reference);
    for (const auto& report : translation.reductions) reductions.push_back(report.reference);
    const auto regenerated = regenerateParametricElement(model);
    const auto before = snapshot(regenerated);
    const auto report = qualifyParametricElement(model, {source, principal, input, additions, reductions}, regenerated);
    require(snapshot(regenerated) == before, "whole qualification modified Sp");
    require(report.additions.size() == additions.size() && report.reductions.size() == reductions.size(),
            "whole qualification correspondence incomplete");
    for (const auto* comparison : {&report.referenceReconstruction, &report.targetEquivalence,
                                   &report.parameterEquivalence}) {
        require(comparison->sourceMinusReconstructedSolids == 0 && comparison->reconstructedMinusSourceSolids == 0 &&
                comparison->sourceFacesCovered >= 6 && comparison->reconstructedFacesCovered >= 6,
                "whole equivalence evidence incomplete");
    }
    close(report.analyticalVolumeMm3, report.regeneratedVolumeMm3, g::reconstructionVolumeToleranceMm3);
    std::cout << std::setprecision(17) << "GEO-06 S=" << report.referenceVolumeMm3
              << " Sp=" << report.regeneratedVolumeMm3 << " analytical=" << report.analyticalVolumeMm3
              << " target/Sp covered faces " << report.targetEquivalence.sourceFacesCovered << '/'
              << report.targetEquivalence.reconstructedFacesCovered << " St/Sp covered faces "
              << report.parameterEquivalence.sourceFacesCovered << '/' << report.parameterEquivalence.reconstructedFacesCovered
              << '\n';
    if (input.authorizedConservativeReductions.empty()) {
        require(report.fidelity == Fidelity::Exact && !report.conservative, "expected exact whole element");
        return;
    }
    require(report.fidelity == Fidelity::ConservativeReduction && report.conservative, "expected S6 whole conservative fidelity");
    const auto& conservative = *report.conservative;
    require(conservative.idealizedMinusSourceSolids == 0 &&
            conservative.wholeMinusIndividualOmissionsSolids == 0 &&
            conservative.individualMinusWholeOmissionsSolids == 0, "S6 whole containment and omission correspondence");
    close(conservative.omittedVolumeMm3, 5130000, 1e-5);
    require(conservative.individualOmissions.size() == 1, "S6 one authorized omission record");
    const auto& omission = conservative.individualOmissions.front();
    require(omission.reference.role == Role::Reduction && omission.reference.index == input.authorizedConservativeReductions.front(),
            "S6 omission identifies current reduction");
    close(omission.evidence.originalVolumeMm3, 51300000, 1e-5);
    close(omission.evidence.envelopeVolumeMm3, 56430000, 1e-5);
    close(omission.evidence.residualVolumeMm3, 5130000, 1e-5);
    verifyS6OmissionGeometry(omission.solids);
    verifyS6OmissionGeometry(conservative.wholeOmission);
    std::vector<double> offsets;
    for (const auto& piece : omission.evidence.residuals) {
        if (piece.minusULateralOffsetMm) offsets.push_back(*piece.minusULateralOffsetMm);
        if (piece.plusULateralOffsetMm) offsets.push_back(*piece.plusULateralOffsetMm);
    }
    require(offsets.size() == 2, "S6 omission offsets");
    for (const auto offset : offsets) close(offset, 20);
    std::cout << "GEO-06 Sh=" << conservative.idealizedVolumeMm3 << " omission="
              << conservative.omittedVolumeMm3 << " mm^3\n";
}

void specimen(const std::filesystem::path& path, std::string_view expectation,
              std::size_t expectedAdditions, std::size_t expectedReductions, bool whole = false) {
    const auto bytes = read(path);
    const auto parsed = smd::parseSmd10125(bytes);
    const auto& brep = parsed.geometry.brep;
    const auto source = g::buildSolid(g::assembleShell(brep, g::convertFaces(brep)));
    const auto sourceBefore = snapshot(source.solid);
    const auto principal = g::buildPrincipalPrismCandidate(source, brep);
    const auto principalBefore = snapshot(principal.solid);
    const auto decomposition = g::decomposeBoolean(source, principal);
    require(decomposition.extensions.size() == expectedAdditions &&
            decomposition.reductions.size() == expectedReductions, "reference constituent counts");
    const auto inspect = [](const auto& parts) {
        std::vector<std::string> result;
        for (const auto& part : parts) {
            std::ostringstream out;
            out.precision(17);
            out << part.volumeMm3 << snapshot(part.solid);
            for (const auto& face : part.faces) {
                out << snapshot(face.face);
                for (const auto& ancestor : face.ancestors) {
                    out << static_cast<int>(ancestor.origin) << ':'
                        << ancestor.sourceFaceOrdinal.value_or(std::numeric_limits<std::size_t>::max()) << ':'
                        << static_cast<int>(ancestor.change) << '\n';
                }
            }
            result.push_back(out.str());
        }
        return result;
    };
    const auto aBefore = inspect(decomposition.extensions), rBefore = inspect(decomposition.reductions);
    const auto filename = path.filename().string();
    std::vector<std::size_t> authorization;
    if (expectation == "conservative") {
        authorization = inventoryReferences(decomposition.reductions, {&s6Reduction, 1});
    }
    const FeatureInputs input{decomposition.extensions, decomposition.reductions, authorization};
    const auto result = translateParametricElement(filename, principal, input);
    std::cout << filename << " A=" << input.additions.size() << " R=" << input.reductions.size()
              << " qualified A=" << result.additions.size() << " R=" << result.reductions.size() << '\n';
    if (expectation == "conservative" || expectation == "exact" || expectation == "exact-nonnominal") {
        for (const auto& failure : result.failures) printedFailure(failure);
        require(result.element && result.element->classification == EngineeringClassification::Column, "specimen did not translate");
        require(result.additions.size() == input.additions.size() && result.reductions.size() == input.reductions.size(),
                "complete specimen coverage");
        for (const auto& report : result.additions) {
            equivalenceEvidence(report);
            require(!report.conservative, "all additions exact");
        }
        for (const auto& report : result.reductions) {
            equivalenceEvidence(report);
            require(report.conservative.has_value() == (expectation == "conservative"), "unexpected fidelity");
        }
        if (expectation == "conservative") verifyS6(result, principal, input, authorization.front());
        if (expectation == "exact-nonnominal") {
            require(std::ranges::any_of(result.element->additions, [](const auto& feature) {
                return feature.axis == Axis::Y && std::abs(feature.lengthMm - 480.000055) <= 1e-9;
            }), "four-side specimen must preserve its nonnominal length");
        }
        if (whole) verifyWholeSpecimen(result, source.solid, principal, input);
    } else if (expectation == "authorization") {
        const auto& expected = filename == "COL_SINGLE-POCKET_DOUBLE-CORBEL.smd" ? s6Reduction : steppedHeadReduction;
        verifySpecimenRejections(result, input, principal, Role::Reduction, Failure::MissingAuthorization, {&expected, 1});
    } else if (expectation == "unsupported") {
        const auto expected = unsupportedAdditionBounds(filename);
        verifySpecimenRejections(result, input, principal, Role::Addition, Failure::UnsupportedFamily, expected);

        auto additions = decomposition.extensions;
        auto reductions = decomposition.reductions;
        std::ranges::reverse(additions);
        std::ranges::reverse(reductions);
        const FeatureInputs reversed{additions, reductions};
        std::cout << "reversed constituent collections" << '\n';
        const auto reversedResult = translateParametricElement(filename, principal, reversed);
        verifySpecimenRejections(reversedResult, reversed, principal, Role::Addition, Failure::UnsupportedFamily, expected);
    } else {
        throw std::runtime_error("unknown specimen expectation");
    }
    require(snapshot(source.solid) == sourceBefore && snapshot(principal.solid) == principalBefore &&
            inspect(decomposition.extensions) == aBefore && inspect(decomposition.reductions) == rBefore &&
            read(path) == bytes, "source and constituent snapshots or fixture bytes changed");
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 5) specimen(argv[1], argv[2], std::stoul(argv[3]), std::stoul(argv[4]));
        else if (argc == 6 && std::string_view(argv[5]) == "whole") {
            specimen(argv[1], argv[2], std::stoul(argv[3]), std::stoul(argv[4]), true);
        }
        else if (argc == 2) {
            const std::string_view name = argv[1];
            if (name == "attachments") { attachments(); nearContact(); offsetPlacement(); }
            else if (name == "reduction-axes") reductionAxes();
            else if (name == "exact-controls") exactControls();
            else if (name == "conservative-controls") conservativeControls();
            else if (name == "correspondence") correspondence();
            else if (name == "invalid-inputs") invalidInputs();
            else throw std::runtime_error("unknown test group");
        } else throw std::runtime_error("expected named test group or specimen invocation");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
