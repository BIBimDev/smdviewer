#include "smd_parametric/element_adapter.hpp"

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
namespace g = smd_geometry;
using namespace smd_parametric;
using Role = ConstructiveRole;
using Axis = ExtrusionAxis;
using Fidelity = GeometricFidelity;
using Failure = ElementFailure;
using Parts = std::vector<g::BooleanSolid>;

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

void close(double actual, double expected, double tolerance = 1e-7) {
    if (!(std::abs(actual - expected) <= tolerance)) {
        throw std::runtime_error("measured " + std::to_string(actual) + ", expected " + std::to_string(expected));
    }
}

TopoDS_Solid box(double x, double y, double z, double dx, double dy, double dz) {
    return BRepPrimAPI_MakeBox(gp_Pnt(x, y, z), dx, dy, dz).Solid();
}

TopoDS_Solid soleSolid(const TopoDS_Shape& shape) {
    TopExp_Explorer solids(shape, TopAbs_SOLID);
    require(solids.More(), "independent construction yielded no solid");
    const auto result = TopoDS::Solid(solids.Current());
    solids.Next();
    require(!solids.More(), "independent construction yielded more than one solid");
    return result;
}

TopoDS_Solid prism(std::initializer_list<gp_Pnt> vertices, const gp_Vec& extrusion) {
    BRepBuilderAPI_MakePolygon polygon;
    for (const auto& vertex : vertices) polygon.Add(vertex);
    polygon.Close();
    require(polygon.IsDone(), "independent closed polygon");
    BRepBuilderAPI_MakeFace face(polygon.Wire());
    require(face.IsDone(), "independent prism face");
    BRepPrimAPI_MakePrism builder(face.Face(), extrusion);
    return soleSolid(builder.Shape());
}

template<class Boolean>
TopoDS_Shape independentBoolean(const TopoDS_Shape& a, const TopoDS_Shape& b) {
    Boolean op;
    NCollection_List<TopoDS_Shape> arguments, tools;
    arguments.Append(a);
    tools.Append(b);
    op.SetArguments(arguments);
    op.SetTools(tools);
    op.SetNonDestructive(true);
    op.SetRunParallel(false);
    op.SetFuzzyValue(g::booleanToleranceMm);
    op.Build();
    require(op.IsDone() && !op.HasWarnings() && !op.HasErrors(), "independent test Boolean failed");
    return op.Shape();
}

TopoDS_Solid cut(const TopoDS_Shape& a, const TopoDS_Solid& b) {
    return soleSolid(independentBoolean<BRepAlgoAPI_Cut>(a, b));
}

TopoDS_Solid fuse(const TopoDS_Shape& a, const TopoDS_Solid& b) {
    return soleSolid(independentBoolean<BRepAlgoAPI_Fuse>(a, b));
}

g::BooleanSolid part(const TopoDS_Solid& shape) {
    return {shape, g::validatedSolidVolumeMm3(shape), {}};
}

g::PrincipalPrismCandidate base() {
    return {box(0, 0, 0, 20, 30, 60), {0, 0, 0}, {20, 30, 60}, {20, 30, 60}, 0};
}

ParametricElement bare() {
    return {EngineeringClassification::Column, {{20, 30}, 60, {10, 15, 0}}, {}, {}};
}

// Bounds are supplied as independent XYZ test dimensions. Construct the
// corresponding X- or Y-sweep parameter values relative to the fixed test B.
RectangularFeatureInstance feature(double x, double y, double z, double dx, double dy, double dz,
                                   Axis axis = Axis::X, Fidelity fidelity = Fidelity::Exact) {
    if (axis == Axis::Y) return {{dx, dz}, dy, {x + dx / 2 - 10, y - 15, z + dz / 2}, axis, fidelity};
    return {{dy, dz}, dx, {x - 10, y + dy / 2 - 15, z + dz / 2}, axis, fidelity};
}

std::vector<FeatureReference> mapping(const std::vector<FeatureQualification>& reports) {
    std::vector<FeatureReference> result;
    for (const auto& report : reports) result.push_back(report.reference);
    return result;
}

void evidence(const g::ReconstructionVerification& report) {
    require(report.sourceMinusReconstructedSolids == 0 && report.reconstructedMinusSourceSolids == 0 &&
            report.sourceFacesCovered >= 6 && report.reconstructedFacesCovered >= 6, "expected full equivalence evidence");
}

ElementQualification check(const g::PrincipalPrismCandidate& b, const TopoDS_Solid& source,
                           const FeatureInputs& inputs, const TopoDS_Solid& expected, double expectedVolume) {
    const auto translated = translateParametricElement("COL_test.smd", b, inputs);
    if (!translated.element && !translated.failures.empty()) throw std::runtime_error(translated.failures.front().message);
    require(translated.element.has_value(), "GEO-05 synthetic translation");
    const auto am = mapping(translated.additions), rm = mapping(translated.reductions);
    const auto& model = *translated.element;
    const auto sp = regenerateParametricElement(model);
    g::verifySolidEquivalence(expected, sp);
    const auto result = qualifyParametricElement(model, {source, b, inputs, am, rm}, sp);
    evidence(result.referenceReconstruction);
    evidence(result.parameterEquivalence);
    evidence(result.targetEquivalence);
    close(result.analyticalVolumeMm3, expectedVolume);
    close(result.regeneratedVolumeMm3, expectedVolume);
    close(volumeMm3(model), expectedVolume);
    require(result.referenceAdmissibility.containedReductions == inputs.reductions.size() &&
            result.regeneratedAdmissibility.containedReductions == inputs.reductions.size(), "containment counters");
    return result;
}

template<class Operation>
void rejects(Failure failure, std::string_view stage, Operation operation, bool pair = false) {
    try {
        operation();
    } catch (const ElementError& error) {
        std::cout << error.what() << '\n';
        require(error.failure() == failure && error.stage() == stage, "unexpected failure category or stage");
        if (pair) require(error.first().has_value() && error.second().has_value(), "both overlap operands identified");
        return;
    }
    throw std::runtime_error("expected GEO-06 rejection");
}

void exact(std::string_view scenario) {
    const auto b = base();
    auto source = box(0, 0, 0, 20, 30, 60);
    Parts a, r;
    double expectedVolume = 20 * 30 * 60;
    if (scenario == "T03" || scenario == "T04") {
        r.push_back(part(box(0, 9, 30, 6, 5, 8)));
        source = cut(source, r.front().solid);
        expectedVolume -= 6 * 5 * 8;
    }
    if (scenario == "T02" || scenario == "T04") {
        a.push_back(part(box(20, 5, 12, 4, 6, 7)));
        source = fuse(source, a.front().solid);
        expectedVolume += 4 * 6 * 7;
    }
    const auto result = check(b, source, {a, r}, source, expectedVolume);
    require(result.fidelity == Fidelity::Exact && !result.conservative, "expected exact qualification");
}

TopoDS_Solid tapered(double x) {
    return prism({{x + 1, 0, 40}, {x + 7, 0, 40}, {x + 8, 0, 45}, {x, 0, 45}}, {0, 6, 0});
}

void conservative(std::string_view scenario) {
    const auto b = base();
    Parts r{part(tapered(2))};
    auto source = cut(b.solid, r.front().solid);
    auto idealized = cut(b.solid, box(2, 0, 40, 8, 6, 5));
    std::vector<std::size_t> authorization{0};
    double expectedVolume = 36000 - 240;
    if (scenario == "T05" || scenario == "T11") {
        r.push_back(part(tapered(11)));
        source = cut(source, r.back().solid);
        idealized = cut(idealized, box(11, 0, 40, 8, 6, 5));
        authorization.push_back(1);
        expectedVolume -= 240;
    } else {
        r.push_back(part(box(14, 0, 40, 4, 7, 5)));
        source = cut(source, r.back().solid);
        idealized = cut(idealized, r.back().solid);
        expectedVolume -= 140;
    }
    const auto result = check(b, source, {{}, r, authorization}, idealized, expectedVolume);
    require(result.fidelity == Fidelity::ConservativeReduction && result.conservative, "conservative report");
    const auto& report = *result.conservative;
    require(report.individualOmissions.size() == authorization.size() &&
            report.wholeOmission.size() == 2 * authorization.size() &&
            report.idealizedMinusSourceSolids == 0 && report.wholeMinusIndividualOmissionsSolids == 0 &&
            report.individualMinusWholeOmissionsSolids == 0, "complete omission evidence");
    close(report.idealizedVolumeMm3, expectedVolume);
    close(report.omittedVolumeMm3, 30.0 * authorization.size());
    close(result.referenceVolumeMm3, expectedVolume + report.omittedVolumeMm3);
    for (const auto& omission : report.individualOmissions) {
        require(omission.solids.size() == 2, "two wedges from each reference");
        close(omission.evidence.originalVolumeMm3, 210);
        close(omission.evidence.envelopeVolumeMm3, 240);
        close(omission.evidence.residualVolumeMm3, 30);
        const double x = omission.reference.index == 0 ? 2 : 11;
        const std::array wedges{
            prism({{x, 0, 40}, {x + 1, 0, 40}, {x, 0, 45}}, {0, 6, 0}),
            prism({{x + 8, 0, 40}, {x + 7, 0, 40}, {x + 8, 0, 45}}, {0, 6, 0})
        };
        for (const auto& wedge : wedges) {
            for (const auto* collection : {&omission.solids, &report.wholeOmission}) {
                const auto match = std::ranges::find_if(*collection, [&](const auto& solid) {
                    return g::directedSolidDifference(solid.solid, wedge).empty();
                });
                require(match != collection->end(), "missing independently specified wedge");
                g::verifySolidEquivalence(wedge, match->solid);
                close(match->volumeMm3, 15);
            }
        }
    }

    if (scenario == "T11") {
        // Adjacent envelopes meet at x=10. Their opposite-side omissions
        // share a full face. The complete cut can return a single joined
        // wedge pair while the independent omissions retain separate solids.
        Parts adjacent{part(tapered(2)), part(tapered(10))};
        const auto original = cut(cut(b.solid, adjacent[0].solid), adjacent[1].solid);
        const auto target = cut(b.solid, box(2, 0, 40, 16, 6, 5));
        const auto joined = check(b, original, {{}, adjacent, authorization}, target, 35520);
        require(joined.conservative->wholeOmission.size() == 3 &&
                joined.conservative->individualOmissions[0].solids.size() == 2 &&
                joined.conservative->individualOmissions[1].solids.size() == 2 &&
                joined.conservative->wholeMinusIndividualOmissionsSolids == 0 &&
                joined.conservative->individualMinusWholeOmissionsSolids == 0,
                "different subdivisions of the same omitted material");
        close(joined.conservative->omittedVolumeMm3, 60);
    }
}

void contacts() {
    const auto b = base();
    const Parts a{part(box(20, 5, 12, 4, 6, 7)), part(box(20, 11, 12, 4, 6, 7))};
    const Parts r{part(box(15, 7, 15, 5, 2, 2)), part(box(15, 7, 17, 5, 2, 2))};
    const auto source = fuse(cut(b.solid, box(15, 7, 15, 5, 2, 4)), box(20, 5, 12, 4, 12, 7));
    const auto report = check(b, source, {a, r}, source, 36000 + 336 - 40);
    require(report.referenceAdmissibility.disjointPairs == 8 && report.regeneratedAdmissibility.disjointPairs == 8,
            "A/A, R/R and A/R face contact accepted");
    require(report.targetEquivalence.sourceFacesCovered != report.targetEquivalence.reconstructedFacesCovered,
            "equivalent subdivided faces exercised");

    const Parts bridge{part(box(20, 5, 22, 4, 6, 13))};
    const Parts slab{part(box(0, 0, 26, 20, 30, 4))};
    const auto divided = independentBoolean<BRepAlgoAPI_Cut>(b.solid, slab[0].solid);
    TopExp_Explorer dividedSolids(divided, TopAbs_SOLID);
    require(dividedSolids.More(), "first intermediate solid");
    dividedSolids.Next();
    require(dividedSolids.More(), "second intermediate solid");
    const auto rejoined = fuse(divided, bridge[0].solid);
    check(b, rejoined, {bridge, slab}, rejoined, 36000 - 2400 + 312);

    auto emptied = bare();
    emptied.reductions = {feature(0, 0, 0, 20, 30, 60)};
    emptied.additions = {feature(20, 5, 22, 4, 6, 13)};
    g::verifySolidEquivalence(bridge[0].solid, regenerateParametricElement(emptied));
}

void permutations() {
    const auto b = base();
    const Parts a{part(box(20, 5, 12, 4, 6, 7)), part(box(20, 11, 12, 4, 6, 7))};
    const Parts r{part(box(0, 9, 30, 6, 5, 8)), part(box(0, 12, 42, 5, 5, 5))};
    const auto source = fuse(cut(cut(b.solid, r[0].solid), r[1].solid), box(20, 5, 12, 4, 12, 7));
    const auto translated = translateParametricElement("COL_test.smd", b, {a, r});
    require(translated.element.has_value(), "initial permutation translates");
    auto model = *translated.element;
    const auto first = regenerateParametricElement(model);
    auto am = mapping(translated.additions), rm = mapping(translated.reductions);
    std::ranges::reverse(model.additions);
    std::ranges::reverse(model.reductions);
    std::ranges::reverse(am);
    std::ranges::reverse(rm);
    const auto second = regenerateParametricElement(model);
    g::verifySolidEquivalence(source, second);
    g::verifySolidEquivalence(first, second);
    std::ostringstream original, reversed;
    BRepTools::Write(first, original);
    BRepTools::Write(second, reversed);
    require(original.str() == reversed.str(), "geometric ordering is deterministic under permutations");
    const Parts reversedReferences{r.rbegin(), r.rend()};
    for (auto& reference : rm) reference.index = r.size() - 1 - reference.index;
    const auto result = qualifyParametricElement(model, {source, b, {a, reversedReferences}, am, rm}, second);
    require(result.additions[0].reference.index == am[0].index && result.reductions[0].reference.index == rm[0].index,
            "reports preserve original references in parameter order");
}

void offsets() {
    const g::PrincipalPrismCandidate b{box(6.125, -31.25, 11.75, 20.5, 30.25, 60.625),
        {6.125, -31.25, 11.75}, {26.625, -1, 72.375}, {20.5, 30.25, 60.625}, 0};
    const Parts a{part(box(14.375, -1, 27.5, 7.5, 4.125, 6.75))};
    const Parts r{part(box(6.125, -23.125, 48.875, 6.375, 4.5, 8.125))};
    const auto source = fuse(cut(b.solid, r[0].solid), a[0].solid);
    check(b, source, {a, r}, source, 20.5 * 30.25 * 60.625 + 7.5 * 4.125 * 6.75 - 6.375 * 4.5 * 8.125);
}

void arithmetic() {
    auto model = bare();
    model.additions = {feature(20, 5, 12, 4, 6, 7), feature(0, 30, 8, 8, 5, 4, Axis::Y)};
    model.reductions = {feature(0, 9, 30, 6, 5, 8), feature(11, 0, 40, 8, 6, 5, Axis::Y)};
    const auto b = base();
    const auto common = cut(cut(b.solid, box(0, 9, 30, 6, 5, 8)), box(11, 0, 40, 8, 6, 5));
    const auto expected = fuse(fuse(common, box(20, 5, 12, 4, 6, 7)), box(0, 30, 8, 8, 5, 4));
    const double analytical = 36000 + 168 + 160 - 240 - 240;
    const auto regenerated = regenerateParametricElement(model);
    close(volumeMm3(model), analytical);
    close(g::validatedSolidVolumeMm3(regenerated), analytical);
    g::verifySolidEquivalence(expected, regenerated);
}

void overlapping(std::string_view scenario) {
    auto model = bare();
    const bool addition = scenario == "T12" || scenario == "T21";
    const auto b = base();
    Parts a, r;
    if (addition) {
        const double y = scenario == "T21" ? 10.99 : 10;
        model.additions = {feature(20, 5, 12, 4, 6, 7), feature(20, y, 12, 4, 6, 7)};
        a = {part(box(20, 5, 12, 4, 6, 7)), part(box(20, y, 12, 4, 6, 7))};
        if (scenario == "T21") {
            const auto overlap = g::commonSolidMaterial(a[0].solid, a[1].solid);
            require(overlap.size() == 1, "sub-mm3 overlap detected independently");
            close(overlap[0].volumeMm3, 0.28);
        }
    } else {
        model.reductions = {feature(0, 9, 30, 6, 5, 8), feature(0, 12, 32, 6, 5, 8)};
        r = {part(box(0, 9, 30, 6, 5, 8)), part(box(0, 12, 32, 6, 5, 8))};
        if (scenario == "T17") {
            model.reductions[1] = feature(1, 10, 31, 2, 2, 2);
            r[1] = part(box(1, 10, 31, 2, 2, 2));
            require(g::directedSolidDifference(r[1].solid, r[0].solid).empty(), "complete partial-body containment");
        } else if (scenario == "T18") {
            model.reductions[1] = model.reductions[0];
            r[1] = part(box(0, 9, 30, 6, 5, 8));
            g::verifySolidEquivalence(r[0].solid, r[1].solid);
        }
    }
    rejects(Failure::Overlap, "regenerated-admissibility", [&] { regenerateParametricElement(model); }, true);
    const std::array am{FeatureReference{Role::Addition, 0}, FeatureReference{Role::Addition, 1}};
    const std::array rm{FeatureReference{Role::Reduction, 0}, FeatureReference{Role::Reduction, 1}};
    rejects(Failure::Overlap, "reference-admissibility", [&] {
        qualifyParametricElement(model, {b.solid, b, {a, r}, std::span{am}.first(a.size()),
            std::span{rm}.first(r.size())}, b.solid);
    }, true);
}

void envelopeOverlap(std::string_view scenario) {
    const auto b = base();
    Parts r{part(prism({{2, 2, 10}, {10, 2, 10}, {2, 10, 10}}, {0, 0, 5}))};
    std::vector<std::size_t> authorized{0};
    if (scenario == "T15") {
        r.push_back(part(box(7, 7, 10, 2, 2, 5)));
    } else {
        r.push_back(part(prism({{12, 12, 10}, {12, 4, 10}, {4, 12, 10}}, {0, 0, 5})));
        authorized.push_back(1);
    }
    if (scenario == "T16") {
        r.push_back(part(prism({{3, 10, 10}, {10, 3, 10}, {7, 8, 10}}, {0, 0, 5})));
        authorized.push_back(2);
    }
    auto source = b.solid;
    for (const auto& reduction : r) source = cut(source, reduction.solid);
    const FeatureInputs inputs{{}, r, authorized};
    const auto translated = translateParametricElement("COL_test.smd", b, inputs);
    require(translated.element && translated.envelopeOverlaps.size() == (scenario == "T16" ? 3 : 1),
            "GEO-05 qualifies individual bodies and diagnoses every envelope overlap");
    const auto& model = *translated.element;
    rejects(Failure::Overlap, "regenerated-admissibility", [&] { regenerateParametricElement(model); }, true);
    const auto rm = mapping(translated.reductions);
    rejects(Failure::Overlap, "idealized-admissibility", [&] {
        qualifyParametricElement(model, {source, b, inputs, {}, rm}, source);
    }, true);
}

void principalViolation(std::string_view scenario) {
    const auto b = base();
    auto model = bare();
    Parts a, r;
    std::vector<FeatureReference> am, rm;
    const bool penetration = scenario == "T19";
    if (penetration) {
        model.additions = {feature(19, 5, 12, 4, 6, 7)};
        a = {part(box(19, 5, 12, 4, 6, 7))};
        am = {{Role::Addition, 0}};
    } else {
        model.reductions = {feature(-1, 9, 30, 6, 5, 8)};
        r = {part(box(-1, 9, 30, 6, 5, 8))};
        rm = {{Role::Reduction, 0}};
    }
    const auto failure = penetration ? Failure::Overlap : Failure::Containment;
    rejects(failure, "regenerated-admissibility", [&] { regenerateParametricElement(model); }, true);
    rejects(failure, "reference-admissibility", [&] {
        qualifyParametricElement(model, {b.solid, b, {a, r}, am, rm}, b.solid);
    }, true);
}

void mismatches(std::string_view scenario) {
    const auto b = base();
    const auto model = bare();
    if (scenario == "T22") {
        const auto shifted = box(0.125, 0, 0, 20, 30, 60);
        close(g::validatedSolidVolumeMm3(shifted), g::validatedSolidVolumeMm3(b.solid));
        rejects(Failure::Equivalence, "target-equivalence", [&] {
            qualifyParametricElement(model, {b.solid, b, {}}, shifted);
        });
    } else if (scenario == "T23") {
        const auto cutter = box(-0.5, 10, 10, 1, 1, 0.25);
        const auto source = cut(b.solid, cutter);
        const auto impostor = cut(box(0, 0, 0, 20, 30, 60), cutter);
        evidence(g::verifySolidEquivalence(source, impostor));
        rejects(Failure::Equivalence, "parameter-equivalence", [&] {
            qualifyParametricElement(model, {source, b, {}}, impostor);
        });
        const auto intended = box(0, 0, 0, 20, 30, 60);
        rejects(Failure::Equivalence, "target-equivalence", [&] {
            qualifyParametricElement(model, {source, b, {}}, intended);
        });
    } else {
        const auto notched = cut(b.solid, box(19.5, 10, 10, 1, 0.5, 0.2));
        const auto residual = g::directedSolidDifference(b.solid, notched);
        require(residual.size() == 1, "small residual independently detected");
        close(residual[0].volumeMm3, 0.05);
        rejects(Failure::Equivalence, "target-equivalence", [&] {
            qualifyParametricElement(model, {b.solid, b, {}}, notched);
        });
    }
}

void incorrectMapping() {
    const auto b = base();
    auto model = bare();
    model.additions = {feature(20, 5, 12, 4, 6, 7), feature(20, 6, 22, 4, 6, 7)};
    const Parts a{part(box(20, 5, 12, 4, 6, 7)), part(box(20, 6, 22, 4, 6, 7))};
    const auto expected = fuse(fuse(b.solid, a[0].solid), a[1].solid);
    const std::array duplicates{FeatureReference{Role::Addition, 0}, FeatureReference{Role::Addition, 0}};
    const std::array outOfRange{FeatureReference{Role::Addition, 0}, FeatureReference{Role::Addition, 2}};
    const std::array wrongRole{FeatureReference{Role::Addition, 0}, FeatureReference{Role::Reduction, 1}};
    for (const auto map : {std::span<const FeatureReference>{}, std::span<const FeatureReference>{duplicates},
                           std::span<const FeatureReference>{outOfRange}, std::span<const FeatureReference>{wrongRole}}) {
        rejects(Failure::Correspondence, "correspondence", [&] {
            qualifyParametricElement(model, {expected, b, {a, {}}, map}, expected);
        });
    }
    const std::array incorrect{FeatureReference{Role::Addition, 1}, FeatureReference{Role::Addition, 0}};
    rejects(Failure::Equivalence, "constituent-qualification", [&] {
        qualifyParametricElement(model, {expected, b, {a, {}}, incorrect}, expected);
    });

    // A reference decomposition can be wrong even if all constituents are
    // admissible and the well-formed Sp is correct relative to Sh. Replacing
    // the true reduction with an alternative shape inside the same envelope
    // changes the original S and must withhold successful qualification.
    const Parts r{part(tapered(2))};
    const auto source = cut(b.solid, r[0].solid);
    const auto target = cut(b.solid, box(2, 0, 40, 8, 6, 5));
    const Parts different{part(prism({{4, 0, 40}, {8, 0, 40}, {10, 0, 45}, {2, 0, 45}}, {0, 6, 0}))};
    const std::array<std::size_t, 1> authorized{0};
    const std::array rm{FeatureReference{Role::Reduction, 0}};
    model = bare();
    model.reductions = {feature(2, 0, 40, 8, 6, 5, Axis::Y, Fidelity::ConservativeReduction)};
    rejects(Failure::Volume, "omission", [&] {
        qualifyParametricElement(model, {source, b, {{}, different, authorized}, {}, rm}, target);
    });
    const Parts equalVolume{part(prism({{2.5, 0, 40}, {8.5, 0, 40}, {10, 0, 45}, {2, 0, 45}}, {0, 6, 0}))};
    close(equalVolume[0].volumeMm3, r[0].volumeMm3);
    rejects(Failure::Equivalence, "omission", [&] {
        qualifyParametricElement(model, {source, b, {{}, equalVolume, authorized}, {}, rm}, target);
    });
}

void invalidAuthorization() {
    const auto b = base();
    const Parts r{part(tapered(2))};
    auto model = bare();
    model.reductions = {feature(2, 0, 40, 8, 6, 5, Axis::Y, Fidelity::ConservativeReduction)};
    const auto source = cut(b.solid, r[0].solid);
    const auto idealized = cut(b.solid, box(2, 0, 40, 8, 6, 5));
    const std::array rm{FeatureReference{Role::Reduction, 0}};
    g::verifySolidEquivalence(idealized, regenerateParametricElement(model));
    rejects(Failure::Authorization, "constituent-qualification", [&] {
        qualifyParametricElement(model, {source, b, {{}, r}, {}, rm}, idealized);
    });
    const std::array<std::size_t, 1> outOfRange{1};
    const std::array<std::size_t, 2> duplicate{0, 0};
    for (const auto authorization : {std::span<const std::size_t>{outOfRange}, std::span<const std::size_t>{duplicate}}) {
        rejects(Failure::Authorization, "authorization", [&] {
            qualifyParametricElement(model, {source, b, {{}, r, authorization}, {}, rm}, idealized);
        });
    }
}

void finalSolids(std::string_view scenario) {
    const auto b = base();
    auto model = bare();
    if (scenario == "T26") {
        model.additions = {feature(22, 5, 12, 4, 6, 7)};
        rejects(Failure::InvalidSolid, "regenerated-assembly", [&] { regenerateParametricElement(model); });
        model = bare();
        model.reductions = {feature(0, 0, 26, 20, 30, 4)};
        rejects(Failure::InvalidSolid, "regenerated-assembly", [&] { regenerateParametricElement(model); });
    } else if (scenario == "T27") {
        const Parts r{part(prism({{0, 0, 25}, {20, 0, 25}, {10, 30, 25}}, {0, 0, 5}))};
        const auto source = cut(b.solid, r[0].solid);
        const std::array<std::size_t, 1> authorization{0};
        const FeatureInputs inputs{{}, r, authorization};
        const auto translated = translateParametricElement("COL_test.smd", b, inputs);
        require(translated.element && translated.reductions[0].conservative, "individually qualified severing envelope");
        const auto rm = mapping(translated.reductions);
        rejects(Failure::InvalidSolid, "idealized-assembly", [&] {
            qualifyParametricElement(*translated.element, {source, b, inputs, {}, rm}, source);
        });
        rejects(Failure::InvalidSolid, "regenerated-assembly", [&] {
            regenerateParametricElement(*translated.element);
        });
    } else {
        const TopoDS_Solid null;
        auto inverted = b.solid;
        inverted.Reverse();
        rejects(Failure::InvalidSolid, "supplied-regeneration", [&] {
            qualifyParametricElement(model, {b.solid, b, {}}, null);
        });
        rejects(Failure::InvalidSolid, "supplied-regeneration", [&] {
            qualifyParametricElement(model, {b.solid, b, {}}, inverted);
        });
        model.reductions = {feature(0, 0, 0, 20, 30, 60)};
        rejects(Failure::InvalidSolid, "regenerated-assembly", [&] { regenerateParametricElement(model); });
    }
}

void invalidParameters() {
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const auto invalid = [](ParametricElement model, std::string_view stage) {
        rejects(Failure::InvalidInput, stage, [&] { regenerateParametricElement(model); });
        try {
            (void)volumeMm3(model);
        } catch (const std::runtime_error&) {
            return;
        }
        throw std::runtime_error("analytical volume accepted invalid parameters");
    };
    auto model = bare();
    model.principal.type.bxMm = nan;
    invalid(model, "principal-parameters");
    model = bare();
    model.reductions = {feature(0, 9, 30, 6, 5, 8)};
    for (const auto length : {-1.0, 0.0, inf, nan}) {
        model.reductions[0].lengthMm = length;
        invalid(model, "feature-parameters");
    }
    model.reductions[0].lengthMm = 6;
    model.reductions[0].axis = Axis::Z;
    invalid(model, "feature-parameters");
    model.reductions[0].axis = Axis::X;
    model.reductions[0].fidelity = static_cast<Fidelity>(42);
    invalid(model, "feature-parameters");
    model = bare();
    model.additions = {feature(20, 5, 12, 4, 6, 7, Axis::X, Fidelity::ConservativeReduction)};
    invalid(model, "feature-parameters");
    model.additions[0].fidelity = Fidelity::Exact;
    model.additions[0].start.xMm = inf;
    invalid(model, "feature-parameters");
}

void shapeSnapshot(const TopoDS_Shape& shape, std::ostringstream& out) {
    out << static_cast<const void*>(shape.TShape().get()) << ' ' << shape.Orientation() << ' ' << shape.Free() <<
        shape.Modified() << shape.Checked() << shape.Orientable() << shape.Closed() << shape.Infinite() << shape.Convex();
    for (TopoDS_Iterator children(shape); children.More(); children.Next()) shapeSnapshot(children.Value(), out);
}

std::string snapshot(const TopoDS_Shape& shape) {
    std::ostringstream out;
    shapeSnapshot(shape, out);
    BRepTools::Write(shape, out, true, true, TopTools_FormatVersion_VERSION_3);
    return out.str();
}

std::vector<std::uint64_t> snapshot(const ParametricElement& model) {
    std::vector<std::uint64_t> result;
    const auto number = [&](double value) { result.push_back(std::bit_cast<std::uint64_t>(value)); };
    result.push_back(static_cast<std::uint64_t>(model.classification));
    const auto& p = model.principal;
    for (double value : {p.type.bxMm, p.type.byMm, p.lengthMm, p.origin.xMm, p.origin.yMm, p.origin.zMm}) number(value);
    for (const auto* collection : {&model.additions, &model.reductions}) {
        result.push_back(collection->size());
        for (const auto& f : *collection) {
            for (double value : {f.type.bxMm, f.type.byMm, f.lengthMm, f.start.xMm, f.start.yMm, f.start.zMm}) number(value);
            result.push_back(static_cast<std::uint64_t>(f.axis));
            result.push_back(static_cast<std::uint64_t>(f.fidelity));
        }
    }
    return result;
}

void preservation(bool success) {
    const auto b = base();
    const Parts a{part(box(20, 5, 12, 4, 6, 7))};
    const Parts r{part(tapered(2))};
    const std::array<std::size_t, 1> authorization{0};
    const std::array am{FeatureReference{Role::Addition, 0}}, rm{FeatureReference{Role::Reduction, 0}};
    const auto source = fuse(cut(b.solid, r[0].solid), a[0].solid);
    auto model = bare();
    model.additions = {feature(20, 5, 12, 4, 6, 7)};
    model.reductions = {feature(2, 0, 40, 8, 6, 5, Axis::Y, Fidelity::ConservativeReduction)};
    const auto beforeModel = snapshot(model);
    const auto before = std::array{snapshot(b.solid), snapshot(source), snapshot(a[0].solid), snapshot(r[0].solid)};
    const auto sp = regenerateParametricElement(model);
    const auto& supplied = success ? sp : source;
    const auto beforeSupplied = snapshot(supplied);
    const ElementReferenceInputs refs{source, b, {a, r, authorization}, am, rm};
    if (success) {
        const auto report = qualifyParametricElement(model, refs, supplied);
        require(report.conservative.has_value(), "preservation exercises conservative qualification");
        g::verifySolidEquivalence(sp, fuse(cut(b.solid, box(2, 0, 40, 8, 6, 5)), a[0].solid));
    } else {
        rejects(Failure::Equivalence, "target-equivalence", [&] { qualifyParametricElement(model, refs, supplied); });
        auto invalid = model;
        invalid.additions.push_back(invalid.additions[0]);
        const auto beforeInvalid = snapshot(invalid);
        rejects(Failure::Overlap, "regenerated-admissibility", [&] { regenerateParametricElement(invalid); }, true);
        require(snapshot(invalid) == beforeInvalid, "failed regeneration changed parameters");
    }
    require(before == std::array{snapshot(b.solid), snapshot(source), snapshot(a[0].solid), snapshot(r[0].solid)} &&
            snapshot(model) == beforeModel && beforeSupplied == snapshot(supplied),
            "geometry identities, flags, BREP or parameter bits changed");
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2, "provide a GEO-06 control identifier");
        const std::string_view scenario = argv[1];
        if (scenario >= "T01" && scenario <= "T04") exact(scenario);
        else if (scenario == "T05" || scenario == "T06" || scenario == "T11") conservative(scenario);
        else if (scenario == "T07") contacts();
        else if (scenario == "T08") permutations();
        else if (scenario == "T09") offsets();
        else if (scenario == "T10") arithmetic();
        else if (scenario == "T12" || scenario == "T13" || scenario == "T17" || scenario == "T18" || scenario == "T21") {
            overlapping(scenario);
        } else if (scenario >= "T14" && scenario <= "T16") envelopeOverlap(scenario);
        else if (scenario == "T19" || scenario == "T20") principalViolation(scenario);
        else if (scenario == "T22" || scenario == "T23" || scenario == "T29") mismatches(scenario);
        else if (scenario == "T24") incorrectMapping();
        else if (scenario == "T25") invalidAuthorization();
        else if (scenario >= "T26" && scenario <= "T28") finalSolids(scenario);
        else if (scenario == "T30") invalidParameters();
        else if (scenario == "T31" || scenario == "T32") preservation(scenario == "T31");
        else throw std::runtime_error("unknown GEO-06 control");
        std::cout << scenario << " passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
