#include "smd_geometry/rectangular_subdivision.hpp"

#include "smd/parser.hpp"
#include "smd_geometry/solid_comparison.hpp"

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string_view>

namespace {
namespace g = smd_geometry;
using Outcome = g::RectangularSubdivisionOutcome;
using Bounds = g::RectangularBoundsMm;
using Child = g::RectangularChild;
constexpr Bounds whole{{0, 0, 0}, {20, 20, 10}};

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

Child box(const Bounds& bounds) {
    const auto& [lo, hi] = bounds;
    return {BRepPrimAPI_MakeBox(gp_Pnt(lo[0], lo[1], lo[2]),
                               gp_Pnt(hi[0], hi[1], hi[2])).Solid(), bounds};
}

TopoDS_Solid prism(std::initializer_list<gp_Pnt> perimeter, const gp_Vec& axis) {
    BRepBuilderAPI_MakePolygon polygon;
    for (const auto& point : perimeter) polygon.Add(point);
    polygon.Close();
    require(polygon.IsDone(), "closed test polygon");
    BRepBuilderAPI_MakeFace face(polygon.Wire());
    require(face.IsDone(), "valid test face");
    return TopoDS::Solid(BRepPrimAPI_MakePrism(face.Face(), axis).Shape());
}

TopoDS_Solid lShape() {
    return prism({{0,0,0}, {20,0,0}, {20,10,0}, {10,10,0}, {10,20,0}, {0,20,0}}, {0,0,10});
}

TopoDS_Solid fused(std::span<const Child> children) {
    std::vector<g::SolidResidual> material;
    for (const auto& child : children) material = g::fuseSolidMaterial(material, child.solid);
    require(material.size() == 1, "expected a single test solid");
    return material.front().solid;
}

void appendFlags(std::ostream& stream, const TopoDS_Shape& shape) {
    stream << shape.TShape().get() << ' ' << shape.Orientation() << ' '
           << shape.Free() << shape.Locked() << shape.Modified() << shape.Checked()
           << shape.Orientable() << shape.Closed() << shape.Infinite() << shape.Convex() << '\n';
    for (TopoDS_Iterator child(shape); child.More(); child.Next()) appendFlags(stream, child.Value());
}

std::string snapshot(const TopoDS_Shape& shape, bool withTopologyFlags = true) {
    std::ostringstream stream;
    BRepTools::Write(shape, stream);
    if (withTopologyFlags) appendFlags(stream, shape);
    return stream.str();
}

std::size_t faceCount(const TopoDS_Shape& shape) {
    std::size_t count = 0;
    for (TopExp_Explorer face(shape, TopAbs_FACE); face.More(); face.Next()) ++count;
    return count;
}

TopoDS_Solid reverseFaceOrder(const TopoDS_Solid& parent) {
    BRep_Builder builder;
    TopoDS_Solid reordered;
    builder.MakeSolid(reordered);
    for (TopoDS_Iterator shell(parent); shell.More(); shell.Next()) {
        std::vector<TopoDS_Shape> faces;
        for (TopoDS_Iterator face(shell.Value()); face.More(); face.Next()) faces.push_back(face.Value());
        TopoDS_Shell replacement;
        builder.MakeShell(replacement);
        for (auto i = faces.rbegin(); i != faces.rend(); ++i) builder.Add(replacement, *i);
        replacement.Closed(true);
        builder.Add(reordered, replacement);
    }
    return reordered;
}

void checkVerified(const g::ReconstructionVerification& evidence, std::size_t parentFaces) {
    require(evidence.sourceMinusReconstructedSolids == 0 && evidence.reconstructedMinusSourceSolids == 0 &&
            evidence.sourceFacesCovered == parentFaces && evidence.reconstructedFacesCovered >= 6 &&
            std::abs(evidence.volumeDifferenceMm3) <= 1, "directed residuals and bounded face coverage");
}

g::RectangularSubdivisionResult accepted(const TopoDS_Solid& parent, Outcome expected, std::size_t count) {
    const auto before = snapshot(parent);
    const auto result = g::subdivideRectilinearSolid(parent);
    require(result.outcome == expected && result.partition.has_value(), "subdivision failed: " + result.diagnostic);
    require(snapshot(parent) == before, "parent B-rep changed");
    const auto& partition = *result.partition;
    const auto& stats = result.statistics;
    require(stats.minimumEstablished && stats.selectedChildren == count, "minimum proof");
    require(stats.admissibleBoxes >= count && stats.examinedBoxes == stats.potentialBoxes, "candidate enumeration");
    require(stats.elementaryCells == stats.occupiedCells + stats.emptyCells, "complete occupancy");
    require(partition.children.size() == count && partition.evidence.children.size() == count &&
            partition.evidence.containedChildren == count && partition.evidence.disjointPairs == count * (count - 1) / 2,
            "qualified child count and admissibility");
    require(std::ranges::is_sorted(partition.children, {}, &Child::bounds), "lexicographic child order");
    checkVerified(partition.evidence.parentUnionEquivalence, faceCount(parent));
    for (const auto& child : partition.evidence.children) {
        require(child.analyticalVolumeMm3 > 0 && std::abs(child.measuredVolumeMm3 - child.analyticalVolumeMm3) <= 1,
                "child volumes");
        checkVerified(child.boxEquivalence, 6);
    }
    return result;
}

void rejected(const TopoDS_Solid& parent, Outcome expected, const g::RectangularSubdivisionOptions& options = {},
              std::string_view diagnostic = {}) {
    const auto result = g::subdivideRectilinearSolid(parent, options);
    require(result.outcome == expected && !result.partition && !result.statistics.minimumEstablished &&
            !result.diagnostic.empty() && result.diagnostic.find(diagnostic) != std::string::npos,
            "unexpected rejection: " + result.diagnostic);
    std::cout << result.diagnostic << '\n';
}

void rejectsPartition(const TopoDS_Solid& parent, std::span<const Child> children,
                      std::string_view diagnostic = {}, Outcome outcome = Outcome::QualificationFailure) {
    try {
        (void)g::qualifyRectangularPartition(parent, children);
    } catch (const g::RectangularSubdivisionError& error) {
        require(error.outcome() == outcome && std::string_view(error.what()).find(diagnostic) != std::string_view::npos,
                "unexpected qualification rejection: " + std::string(error.what()));
        std::cout << error.what() << '\n';
        return;
    }
    throw std::runtime_error("incorrect partition accepted");
}

void rectangular() {
    const auto result = accepted(box(whole).solid, Outcome::AlreadyRectangular, 1);
    require(result.partition->children.front().bounds == whole, "exact rectangular bounds");
    require(result.statistics.searchNodes == 0 && !result.statistics.tieResolved, "direct rectangle skips search");
}

void splitRectangle() {
    const std::array parts{box({{0,0,0},{10,20,10}}), box({{10,0,0},{20,20,10}})};
    const auto parent = fused(parts);
    require(faceCount(parent) > 6, "retained coplanar face divisions");
    const auto result = accepted(parent, Outcome::AlreadyRectangular, 1);
    require(result.partition->children.front().bounds == whole && result.statistics.potentialBoxes == 1,
            "coplanar splits introduce no grid planes");
    const std::array originalAsChild{Child{parent, whole}};
    checkVerified(g::qualifyRectangularPartition(parent, originalAsChild).children.front().boxEquivalence, 6);
}

void lShaped() {
    const auto parent = lShape();
    const auto result = accepted(parent, Outcome::ExactSubdivision, 2);
    const auto& children = result.partition->children;
    require(result.statistics.tieResolved && result.statistics.admissibleBoxes == 5 &&
            result.statistics.potentialBoxes == 9, "two equal minima and all five admissible boxes");
    require(children[0].bounds == Bounds{{0,0,0},{10,20,10}} &&
            children[1].bounds == Bounds{{10,0,0},{20,10,10}}, "lexicographically first minimum");
    const std::array alternative{box({{0,0,0},{20,10,10}}), box({{0,10,0},{10,20,10}})};
    require(g::qualifyRectangularPartition(parent, alternative).children.size() == 2, "other minimum independently qualified");
}

void stepped() {
    const std::array parts{box({{0,0,0},{20,20,10}}), box({{0,0,10},{20,10,20}}),
                           box({{0,0,20},{10,10,30}})};
    const auto result = accepted(fused(parts), Outcome::ExactSubdivision, 3);
    require(result.statistics.elementaryCells == 12 && result.statistics.occupiedCells == 7 &&
            result.statistics.emptyCells == 5, "3D stepped occupancy");
}

void sharedFaces() {
    const auto parent = box(whole).solid;
    const std::array parts{box({{0,0,0},{10,20,10}}), box({{10,0,0},{20,10,10}}),
                           box({{10,10,0},{20,20,10}})};
    const auto before = snapshot(parent);
    const std::array childSnapshots{snapshot(parts[0].solid), snapshot(parts[1].solid), snapshot(parts[2].solid)};
    const auto report = g::qualifyRectangularPartition(parent, parts);
    require(report.containedChildren == 3 && report.disjointPairs == 3, "three shared-face pairs");
    checkVerified(report.parentUnionEquivalence, 6);
    require(snapshot(parent) == before, "independent qualification mutated parent");
    for (std::size_t i = 0; i < parts.size(); ++i)
        require(snapshot(parts[i].solid) == childSnapshots[i], "independent qualification mutated child");
}

void topologyOrder() {
    const auto parent = lShape();
    const auto reordered = reverseFaceOrder(parent);
    require(snapshot(parent, false) != snapshot(reordered, false), "different serialized topology order");
    const auto first = accepted(parent, Outcome::ExactSubdivision, 2);
    const auto second = accepted(reordered, Outcome::ExactSubdivision, 2);
    require(first.boundaryCoordinatesMm == second.boundaryCoordinatesMm &&
            first.statistics.searchNodes == second.statistics.searchNodes &&
            first.statistics.tieResolved == second.statistics.tieResolved &&
            std::ranges::equal(first.partition->children, second.partition->children, {}, &Child::bounds, &Child::bounds),
            "consistent selection and search under topology reordering");
}

void translated() {
    const auto parent = prism({{128.125,-64.375,32.625}, {148.375,-64.375,32.625}, {148.375,-54.25,32.625},
                               {138.25,-54.25,32.625}, {138.25,-44.125,32.625}, {128.125,-44.125,32.625}},
                              {0,0,10.125});
    const auto result = accepted(parent, Outcome::ExactSubdivision, 2);
    require(result.partition->children[0].bounds == Bounds{{128.125,-64.375,32.625},{138.25,-44.125,42.75}} &&
            result.partition->children[1].bounds == Bounds{{138.25,-64.375,32.625},{148.375,-54.25,42.75}},
            "source-local non-nominal coordinates");
}

void enclosedVoid() {
    const auto outer = box({{0,0,0},{30,30,30}}).solid;
    const auto voidBox = box({{10,10,10},{20,20,20}}).solid;
    const auto material = g::directedSolidDifference(outer, voidBox);
    require(material.size() == 1, "connected parent with cavity");
    const auto result = accepted(material.front().solid, Outcome::ExactSubdivision, 6);
    require(result.statistics.elementaryCells == 27 && result.statistics.occupiedCells == 26 &&
            result.statistics.emptyCells == 1 && result.statistics.tieResolved, "cavity occupancy and minimum ties");
}

void inclined() {
    const auto parent = prism({{0,0,0}, {20,0,5}, {20,0,10}, {0,0,10}}, {0,10,0});
    rejected(parent, Outcome::UnsupportedGeometry, {}, "inclined");
}

void curved() {
    rejected(BRepPrimAPI_MakeCylinder(10, 20).Solid(), Outcome::UnsupportedGeometry, {}, "planar");
}

void invalid() {
    rejected({}, Outcome::InvalidInput, {}, "null");
    auto insideOut = box(whole).solid;
    insideOut.Reverse();
    rejected(insideOut, Outcome::InvalidInput);
    TopoDS_Solid empty;
    BRep_Builder{}.MakeSolid(empty);
    rejected(empty, Outcome::InvalidInput);
}

void resourceLimits() {
    const auto parent = lShape();
    rejected(parent, Outcome::ResourceLimit, {3,50000,250000}, "grid cell");
    rejected(parent, Outcome::ResourceLimit, {512,8,250000}, "potential box");
    const auto enough = accepted(parent, Outcome::ExactSubdivision, 2).statistics.searchNodes;
    const auto exactBudget = g::subdivideRectilinearSolid(parent, {4,9,enough});
    require(exactBudget.partition && exactBudget.statistics.searchNodes == enough, "inclusive resource limits");
    // Exhaust the search after it has reached a feasible leaf, just before
    // the full proof completes. The same input must hit the same limit.
    for (int attempt = 0; attempt < 2; ++attempt) {
        const auto exhausted = g::subdivideRectilinearSolid(parent, {512,50000,enough - 1});
        require(exhausted.outcome == Outcome::ResourceLimit && exhausted.statistics.searchNodes == enough - 1 &&
                !exhausted.statistics.minimumEstablished && !exhausted.partition, "incomplete proof withheld");
    }
}

void narrowIntervals() {
    // The near-coincident X planes occur on separated notches, so local
    // edges are long and the parent remains valid under the kernel policy.
    const auto parent = prism({{0,0,0}, {10,0,0}, {10,10,0}, {20,10,0}, {20,0,0}, {40,0,0},
                               {40,40,0}, {30,40,0}, {30,30,0}, {10.00000005,30,0},
                               {10.00000005,40,0}, {0,40,0}}, {0,0,10});
    require(g::validatedSolidVolumeMm3(parent) > 0, "valid parent with distinct close boundary planes");
    const auto result = g::subdivideRectilinearSolid(parent);
    require(result.outcome == Outcome::NumericalInconclusive && !result.partition &&
            std::ranges::find(result.boundaryCoordinatesMm[0], 10.0) != result.boundaryCoordinatesMm[0].end() &&
            std::ranges::find(result.boundaryCoordinatesMm[0], 10.00000005) != result.boundaryCoordinatesMm[0].end(),
            "distinct coordinates retained: " + result.diagnostic);
}

void gap() {
    const std::array parts{box({{0,0,0},{10,20,10}}), box({{10,0,0},{19.999,20,10}})};
    rejectsPartition(box(whole).solid, parts, "solid material remains");
    const std::array tinyGap{box({{0,0,0},{10,20,10}}), box({{10.00000001,0,0},{20,20,10}})};
    rejectsPartition(box(whole).solid, tinyGap, "no reliable interior midpoint", Outcome::NumericalInconclusive);
}

void extra() {
    const std::array parts{box({{0,0,0},{20.001,20,10}})};
    rejectsPartition(box(whole).solid, parts, "outside the parent");
}

void equalVolumeMismatch() {
    const auto parent = lShape();
    const std::array parts{box({{0,0,0},{10,20,10}}), box({{10,1,0},{20,11,10}})};
    const double total = g::validatedSolidVolumeMm3(parts[0].solid) + g::validatedSolidVolumeMm3(parts[1].solid);
    require(std::abs(total - g::validatedSolidVolumeMm3(parent)) < 1e-7, "equal-volume negative control");
    rejectsPartition(parent, parts, "outside the parent");
}

void overlap() {
    const std::array parts{box({{0,0,0},{10,20,10}}), box({{9.999,0,0},{20,20,10}})};
    const auto common = g::commonSolidMaterial(parts[0].solid, parts[1].solid);
    require(common.size() == 1 && common.front().volumeMm3 > 0 && common.front().volumeMm3 < 1,
            "kernel found positive overlap below 1 mm³");
    rejectsPartition(box(whole).solid, parts, "positive-volume overlap");
    const std::array thin{box({{0,0,0},{10,20,10}}), box({{9.99999999,0,0},{20,20,10}})};
    rejectsPartition(box(whole).solid, thin, "positive-volume overlap");
}

void wrongBounds() {
    const std::array wrong{Child{box(whole).solid, {{0,0,0},{20,19,10}}}};
    rejectsPartition(box(whole).solid, wrong, "declared box bounds");
    const std::array nonrectangular{Child{lShape(), whole}};
    rejectsPartition(box(whole).solid, nonrectangular, "declared box bounds");
    const std::array null{Child{{}, whole}};
    rejectsPartition(box(whole).solid, null, "child 0 is null");
    rejectsPartition(box(whole).solid, {}, "empty child");
}

void specimen(const char* filename) {
    std::ifstream input(filename, std::ios::binary);
    require(input.good(), "read stepped-head specimen");
    const std::string bytes{std::istreambuf_iterator<char>(input), {}};
    const auto parsed = smd::parseSmd10125(bytes).geometry.brep;
    const auto solid = g::buildSolid(g::assembleShell(parsed, g::convertFaces(parsed)));
    const auto principal = g::buildPrincipalPrismCandidate(solid, parsed);
    const auto original = g::decomposeBoolean(solid, principal);
    require(original.extensions.size() == 6 && original.reductions.size() == 1, "original GEO-03 decomposition");
    const auto result = accepted(original.reductions.front().solid, Outcome::ExactSubdivision, 2);
    constexpr double top = 13789.950230535907;
    const std::array<std::vector<double>, 3> coordinates{{{-225,-25,225}, {-225,25,225}, {13050,13515,top}}};
    require(result.boundaryCoordinatesMm == coordinates, "full-precision stepped-head grid");
    const auto& stats = result.statistics;
    require(stats.elementaryCells == 8 && stats.occupiedCells == 5 && stats.emptyCells == 3 &&
            stats.potentialBoxes == 27 && stats.admissibleBoxes == 11 && !stats.tieResolved,
            "stepped-head occupancy and unique minimum");
    const auto& partition = *result.partition;
    require(partition.children[0].bounds == Bounds{{-225,-225,13050},{225,25,top}} &&
            partition.children[1].bounds == Bounds{{-25,25,13515},{225,225,top}}, "automatically selected P2 bounds");
    const auto& evidence = partition.evidence;
    require(std::abs(evidence.parentVolumeMm3 - 96991912.462084949) < 1e-5, "measured stepped-head parent volume");
    std::cout << std::setprecision(17) << "Grid coordinates:";
    for (const auto& axis : result.boundaryCoordinatesMm) {
        std::cout << " [";
        for (const auto value : axis) std::cout << ' ' << value;
        std::cout << " ]";
    }
    std::cout << "\nCells (total/occupied/empty): " << stats.elementaryCells << '/' << stats.occupiedCells << '/' << stats.emptyCells
              << "\nBoxes (potential/examined/admissible): " << stats.potentialBoxes << '/' << stats.examinedBoxes << '/' << stats.admissibleBoxes
              << "\nSearch nodes: " << stats.searchNodes << ", minimum established: " << stats.minimumEstablished
              << ", tie resolved: " << stats.tieResolved
              << "\nParent / union volume: " << evidence.parentVolumeMm3 << " / " << evidence.unionVolumeMm3
              << "\nParent / union directed residual solids: " << evidence.parentUnionEquivalence.sourceMinusReconstructedSolids
              << " / " << evidence.parentUnionEquivalence.reconstructedMinusSourceSolids
              << "\nParent / union bounded faces covered: " << evidence.parentUnionEquivalence.sourceFacesCovered << " / "
              << evidence.parentUnionEquivalence.reconstructedFacesCovered << '\n';
    for (std::size_t i = 0; i < evidence.children.size(); ++i)
        std::cout << "Child " << i + 1 << " analytical / measured volume: " << evidence.children[i].analyticalVolumeMm3
                  << " / " << evidence.children[i].measuredVolumeMm3 << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string_view(argv[1]) == "specimen") {
            specimen(argv[2]);
        } else {
            const std::array cases{rectangular, splitRectangle, lShaped, stepped, sharedFaces, topologyOrder,
                                   translated, enclosedVoid, inclined, curved, invalid, resourceLimits,
                                   narrowIntervals, gap, extra, equalVolumeMismatch, overlap, wrongBounds};
            require(argc == 2 && std::string_view(argv[1]).size() == 1, "expected synthetic case A–R");
            const auto letter = argv[1][0];
            require(letter >= 'A' && letter <= 'R', "unknown synthetic case");
            cases[static_cast<std::size_t>(letter - 'A')]();
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
