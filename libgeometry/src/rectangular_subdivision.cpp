#include "smd_geometry/rectangular_subdivision.hpp"

#include "smd_geometry/solid_comparison.hpp"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRep_Tool.hxx>
#include <NCollection_IndexedMap.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopTools_ShapeMapHasher.hxx>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>
#include <utility>

namespace smd_geometry {
namespace {
using Outcome = RectangularSubdivisionOutcome;
using Coordinates = std::array<std::vector<double>, 3>;
using Index3 = std::array<std::size_t, 3>;
constexpr auto linearTolerance = distanceToleranceMm;

[[noreturn]] void fail(Outcome outcome, const std::string& message) {
    throw RectangularSubdivisionError(outcome, "GEO-07A " + message);
}

std::array<double, 3> xyz(const gp_Pnt& point) {
    return {point.X(), point.Y(), point.Z()};
}

std::size_t sourceAxis(const gp_Dir& direction, const char* geometry) {
    const std::array components{direction.X(), direction.Y(), direction.Z()};
    const auto axial = std::ranges::max_element(components, {}, [](double value) { return std::abs(value); });
    if (std::abs(*axial) != 1.0 || std::ranges::count(components, 0.0) != 2)
        fail(Outcome::UnsupportedGeometry, std::string(geometry) + " is inclined to the source axes");
    return static_cast<std::size_t>(axial - components.begin());
}

void inspectEdge(const TopoDS_Edge& edge) {
    if (BRep_Tool::Degenerated(edge))
        fail(Outcome::UnsupportedGeometry, "boundary contains a degenerate edge");
    const BRepAdaptor_Curve curve(edge);
    if (curve.GetType() != GeomAbs_Line)
        fail(Outcome::UnsupportedGeometry, "boundary edge is not a straight line");
    const auto line = curve.Line();
    const auto axis = sourceAxis(line.Direction(), "boundary edge");
    TopoDS_Vertex first, last;
    TopExp::Vertices(edge, first, last);
    if (first.IsNull() || last.IsNull())
        fail(Outcome::UnsupportedGeometry, "boundary edge has missing endpoints");

    const auto start = xyz(BRep_Tool::Pnt(first)), end = xyz(BRep_Tool::Pnt(last));
    const auto support = xyz(line.Location());
    for (std::size_t i = 0; i < 3; ++i) {
        if (!std::isfinite(start[i]) || !std::isfinite(end[i]) || !std::isfinite(support[i]))
            fail(Outcome::NumericalInconclusive, "non-finite edge geometry");
        if (i != axis && (start[i] != support[i] || end[i] != support[i]))
            fail(Outcome::NumericalInconclusive, "edge vertices disagree with the axis-aligned line");
    }

    const double firstParameter = curve.FirstParameter(), lastParameter = curve.LastParameter();
    if (!std::isfinite(firstParameter) || !std::isfinite(lastParameter) || firstParameter >= lastParameter)
        fail(Outcome::NumericalInconclusive, "edge has an unusable parameter interval");
    const double lo = std::min(start[axis], end[axis]), hi = std::max(start[axis], end[axis]);
    const auto a = xyz(curve.Value(firstParameter)), b = xyz(curve.Value(lastParameter));
    if (lo == hi || !std::isfinite(a[axis]) || !std::isfinite(b[axis]) ||
        std::abs(std::min(a[axis], b[axis]) - lo) > linearTolerance ||
        std::abs(std::max(a[axis], b[axis]) - hi) > linearTolerance)
        fail(Outcome::NumericalInconclusive, "edge trim disagrees with vertex bounds");
}

Coordinates boundaryCoordinates(const TopoDS_Solid& solid) {
    std::array<std::set<double>, 3> planes;
    NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> faces, edges;
    TopExp::MapShapes(solid, TopAbs_FACE, faces);
    TopExp::MapShapes(solid, TopAbs_EDGE, edges);
    for (int i = 1; i <= faces.Extent(); ++i) {
        const auto face = TopoDS::Face(faces(i));
        const BRepAdaptor_Surface surface(face, true);
        if (surface.GetType() != GeomAbs_Plane)
            fail(Outcome::UnsupportedGeometry, "boundary face is not planar");
        const auto plane = surface.Plane();
        const auto axis = sourceAxis(plane.Axis().Direction(), "boundary face");
        const double coordinate = xyz(plane.Location())[axis];
        if (!std::isfinite(coordinate))
            fail(Outcome::NumericalInconclusive, "non-finite boundary plane coordinate");
        TopExp_Explorer vertex(face, TopAbs_VERTEX);
        if (!vertex.More())
            fail(Outcome::UnsupportedGeometry, "boundary face has no vertices");
        for (; vertex.More(); vertex.Next()) {
            if (xyz(BRep_Tool::Pnt(TopoDS::Vertex(vertex.Current())))[axis] != coordinate)
                fail(Outcome::NumericalInconclusive, "face vertices disagree with the axis-normal plane");
        }
        // A split face contributes the same plane coordinate. Canonicalize
        // the sign of zero, which represents the same geometric coordinate.
        planes[axis].insert(coordinate == 0.0 ? 0.0 : coordinate);
    }
    for (int i = 1; i <= edges.Extent(); ++i)
        inspectEdge(TopoDS::Edge(edges(i)));

    Coordinates result;
    for (std::size_t axis = 0; axis < result.size(); ++axis) {
        if (planes[axis].size() < 2)
            fail(Outcome::NumericalInconclusive, "fewer than two distinct boundary planes on an axis");
        result[axis].assign(planes[axis].begin(), planes[axis].end());
    }
    return result;
}

double intervalMidpoint(double lo, double hi) {
    const double midpoint = std::midpoint(lo, hi);
    if (!std::isfinite(hi - lo) || !(midpoint - lo > linearTolerance && hi - midpoint > linearTolerance))
        fail(Outcome::NumericalInconclusive, "distinct boundary coordinates leave no reliable interior midpoint");
    return midpoint;
}

Coordinates cellMidpoints(const Coordinates& coordinates) {
    Coordinates midpoints;
    for (std::size_t axis = 0; axis < coordinates.size(); ++axis) {
        const auto& values = coordinates[axis];
        for (std::size_t i = 1; i < values.size(); ++i)
            midpoints[axis].push_back(intervalMidpoint(values[i - 1], values[i]));
    }
    return midpoints;
}

std::size_t checkedProduct(std::size_t a, std::size_t b, const char* label) {
    if (b && a > std::numeric_limits<std::size_t>::max() / b)
        fail(Outcome::ResourceLimit, std::string(label) + " count overflows");
    return a * b;
}

std::size_t chooseTwo(std::size_t n) {
    // Divide the even factor before multiplication.
    return n % 2 ? checkedProduct(n, (n - 1) / 2, "potential box")
                 : checkedProduct(n / 2, n - 1, "potential box");
}

struct Grid {
    Index3 dimensions;
    std::vector<bool> occupied;
    std::size_t index(std::size_t x, std::size_t y, std::size_t z) const {
        return (x * dimensions[1] + y) * dimensions[2] + z;
    }
};

Grid classifyGrid(const TopoDS_Solid& parent, RectangularSubdivisionResult& result,
                  const RectangularSubdivisionOptions& options) {
    const auto& coordinates = result.boundaryCoordinatesMm;
    auto& stats = result.statistics;
    Grid grid{};
    stats.elementaryCells = 1;
    stats.potentialBoxes = 1;
    for (std::size_t i = 0; i < 3; ++i) {
        grid.dimensions[i] = coordinates[i].size() - 1;
        stats.elementaryCells = checkedProduct(stats.elementaryCells, grid.dimensions[i], "elementary grid");
        stats.potentialBoxes = checkedProduct(stats.potentialBoxes, chooseTwo(coordinates[i].size()), "potential box");
    }
    if (stats.elementaryCells > options.maxElementaryCells)
        fail(Outcome::ResourceLimit, "elementary grid cell limit exceeded");
    if (stats.potentialBoxes > options.maxPotentialBoxes)
        fail(Outcome::ResourceLimit, "potential box limit exceeded");

    const auto midpoints = cellMidpoints(coordinates);
    grid.occupied.reserve(stats.elementaryCells);
    BRepBuilderAPI_Copy copy(parent, true, false);
    if (!copy.IsDone() || copy.Shape().IsNull())
        fail(Outcome::KernelFailure, "cannot copy parent for cell classification");
    BRepClass3d_SolidClassifier classifier(copy.Shape());
    // Every bounded face lies in a grid plane. Each open cell is connected
    // and disjoint from the boundary, so the material state is constant there.
    for (double x : midpoints[0])
        for (double y : midpoints[1])
            for (double z : midpoints[2]) {
                classifier.Perform(gp_Pnt(x, y, z), linearTolerance);
                switch (classifier.State()) {
                    case TopAbs_IN: grid.occupied.push_back(true); ++stats.occupiedCells; break;
                    case TopAbs_OUT: grid.occupied.push_back(false); ++stats.emptyCells; break;
                    default: fail(Outcome::NumericalInconclusive, "grid midpoint classified neither IN nor OUT");
                }
            }
    if (!stats.occupiedCells)
        fail(Outcome::NumericalInconclusive, "positive-volume parent has no occupied elementary cell");
    return grid;
}

struct Candidate {
    RectangularBoundsMm bounds;
    std::vector<std::size_t> cells;
};

RectangularBoundsMm boxBounds(const Coordinates& coordinates, const Index3& lo, const Index3& hi) {
    return {{coordinates[0][lo[0]], coordinates[1][lo[1]], coordinates[2][lo[2]]},
            {coordinates[0][hi[0]], coordinates[1][hi[1]], coordinates[2][hi[2]]}};
}

std::vector<std::size_t> occupiedCells(const Grid& grid, const Index3& lo, const Index3& hi) {
    std::vector<std::size_t> cells;
    for (auto x = lo[0]; x < hi[0]; ++x)
        for (auto y = lo[1]; y < hi[1]; ++y)
            for (auto z = lo[2]; z < hi[2]; ++z) {
                const auto cell = grid.index(x, y, z);
                if (!grid.occupied[cell]) return {};
                cells.push_back(cell);
            }
    return cells;
}

std::vector<Candidate> enumerateCandidates(const Grid& grid, RectangularSubdivisionResult& result) {
    auto& stats = result.statistics;
    const auto [nx, ny, nz] = grid.dimensions;
    std::vector<Candidate> candidates;
    // Loop order is the public bounds order, including non-maximal boxes.
    for (std::size_t xmin = 0; xmin < nx; ++xmin)
        for (std::size_t ymin = 0; ymin < ny; ++ymin)
            for (std::size_t zmin = 0; zmin < nz; ++zmin)
                for (auto xmax = xmin + 1; xmax <= nx; ++xmax)
                    for (auto ymax = ymin + 1; ymax <= ny; ++ymax)
                        for (auto zmax = zmin + 1; zmax <= nz; ++zmax) {
                            ++stats.examinedBoxes;
                            const Index3 lo{xmin, ymin, zmin}, hi{xmax, ymax, zmax};
                            auto cells = occupiedCells(grid, lo, hi);
                            if (!cells.empty())
                                candidates.push_back({boxBounds(result.boundaryCoordinatesMm, lo, hi), std::move(cells)});
                        }
    stats.admissibleBoxes = candidates.size();
    return candidates;
}

class ExactCover {
public:
    ExactCover(const std::vector<Candidate>& candidates, const Grid& grid,
               RectangularSubdivisionStatistics& statistics, std::size_t nodeLimit)
        : candidates_(candidates), stats_(statistics), nodeLimit_(nodeLimit),
          incident_(grid.occupied.size()), covered_(grid.occupied.size()) {
        for (std::size_t id = 0; id < candidates.size(); ++id) {
            maxCellsPerBox_ = std::max(maxCellsPerBox_, candidates[id].cells.size());
            for (const auto cell : candidates[id].cells) incident_[cell].push_back(id);
        }
        for (std::size_t cell = 0; cell < grid.occupied.size(); ++cell)
            if (grid.occupied[cell]) material_.push_back(cell);
        // Fixed order from the initial incidence counts. This is independent
        // of OCCT traversal and starts with cells that have fewer choices.
        std::ranges::stable_sort(material_, {}, [&](auto cell) { return incident_[cell].size(); });
    }

    std::vector<std::size_t> solve() {
        visit(material_.size());
        if (best_.empty())
            fail(Outcome::NumericalInconclusive, "occupied cells have no cover, including singleton candidates");
        stats_.minimumEstablished = true;
        stats_.selectedChildren = best_.size();
        stats_.tieResolved = tied_;
        return std::move(best_);
    }

private:
    void visit(std::size_t remaining) {
        if (stats_.searchNodes == nodeLimit_)
            fail(Outcome::ResourceLimit, "exact-cover search node limit reached before proving the minimum");
        ++stats_.searchNodes;
        if (remaining == 0) {
            auto ordered = chosen_;
            std::ranges::sort(ordered);
            if (best_.empty() || ordered.size() < best_.size()) {
                best_ = std::move(ordered);
                tied_ = false;
            } else if (ordered.size() == best_.size() && ordered != best_) {
                tied_ = true;
                if (ordered < best_) best_ = std::move(ordered);
            }
            return;
        }
        const auto lowerBound = 1 + (remaining - 1) / maxCellsPerBox_;
        // Explore equality so lexicographically earlier minima remain reachable.
        if (!best_.empty() && chosen_.size() + lowerBound > best_.size()) return;

        const auto anchor = *std::ranges::find_if(material_, [&](auto cell) { return !covered_[cell]; });
        for (const auto id : incident_[anchor]) {
            const auto& cells = candidates_[id].cells;
            if (std::ranges::any_of(cells, [&](auto cell) { return covered_[cell]; })) continue;
            for (const auto cell : cells) covered_[cell] = true;
            chosen_.push_back(id);
            visit(remaining - cells.size());
            chosen_.pop_back();
            for (const auto cell : cells) covered_[cell] = false;
        }
    }

    const std::vector<Candidate>& candidates_;
    RectangularSubdivisionStatistics& stats_;
    std::size_t nodeLimit_, maxCellsPerBox_ = 0;
    std::vector<std::vector<std::size_t>> incident_;
    std::vector<bool> covered_;
    std::vector<std::size_t> material_, chosen_, best_;
    bool tied_ = false;
};

double checkedVolume(const TopoDS_Solid& solid, Outcome invalid, const std::string& label) {
    if (solid.IsNull()) fail(invalid, label + " is null");
    try {
        return validatedSolidVolumeMm3(solid);
    } catch (const SolidComparisonError& error) {
        if (error.kind() == SolidComparisonFailure::InvalidSolid)
            fail(invalid, label + ": " + error.what());
        throw;
    }
}

void checkVolumeAgreement(double first, double second, const char* label) {
    if (!std::isfinite(first) || !std::isfinite(second) ||
        std::abs(first - second) > reconstructionVolumeToleranceMm3)
        fail(Outcome::QualificationFailure, std::string(label) + ": volume disagreement");
}

double analyticalVolume(const RectangularBoundsMm& bounds) {
    double volume = 1;
    for (std::size_t i = 0; i < 3; ++i) {
        const auto width = bounds.maximum[i] - bounds.minimum[i];
        if (!std::isfinite(width) || width <= 0)
            fail(Outcome::QualificationFailure, "declared child bounds must have finite positive spans");
        volume *= width;
    }
    if (!std::isfinite(volume) || volume <= 0)
        fail(Outcome::NumericalInconclusive, "child volume is not representable");
    return volume;
}

bool matchesBoxBounds(const Coordinates& coordinates, const RectangularBoundsMm& bounds) {
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const auto& values = coordinates[axis];
        if (values.size() != 2 || values.front() != bounds.minimum[axis] || values.back() != bounds.maximum[axis])
            return false;
    }
    return true;
}

TopoDS_Solid makeBox(const RectangularBoundsMm& bounds) {
    const auto& [lo, hi] = bounds;
    BRepPrimAPI_MakeBox box(gp_Pnt(lo[0], lo[1], lo[2]), gp_Pnt(hi[0], hi[1], hi[2]));
    auto solid = box.Solid();
    if (!box.IsDone() || solid.IsNull()) fail(Outcome::KernelFailure, "OCCT box construction failed");
    // OCCT uses extents internally. Catch arithmetic drift before accepting
    // any generated bounds as the full-precision grid coordinates.
    if (!matchesBoxBounds(boundaryCoordinates(solid), bounds))
        fail(Outcome::NumericalInconclusive, "OCCT box construction changed a declared boundary coordinate");
    return solid;
}

bool boundsOverlap(const RectangularBoundsMm& left, const RectangularBoundsMm& right) {
    for (std::size_t axis = 0; axis < 3; ++axis)
        if (std::max(left.minimum[axis], right.minimum[axis]) >=
            std::min(left.maximum[axis], right.maximum[axis])) return false;
    return true;
}

RectangularPartitionEvidence checkPartition(const TopoDS_Solid& parent, std::span<const RectangularChild> children) {
    RectangularPartitionEvidence report;
    report.parentVolumeMm3 = checkedVolume(parent, Outcome::InvalidInput, "parent");
    if (children.empty()) fail(Outcome::QualificationFailure, "empty child collection");
    auto planeCoordinates = boundaryCoordinates(parent);
    for (std::size_t i = 0; i < children.size(); ++i) {
        const auto& child = children[i];
        const std::string label = "child " + std::to_string(i);
        const double measured = checkedVolume(child.solid, Outcome::QualificationFailure, label);
        const double analytical = analyticalVolume(child.bounds);
        Coordinates coordinates;
        try {
            coordinates = boundaryCoordinates(child.solid);
        } catch (const RectangularSubdivisionError& error) {
            if (error.outcome() == Outcome::UnsupportedGeometry)
                fail(Outcome::QualificationFailure, label + ": " + error.what());
            throw;
        }
        if (!matchesBoxBounds(coordinates, child.bounds))
            fail(Outcome::QualificationFailure, label + " boundary planes do not match its declared box bounds");
        for (std::size_t axis = 0; axis < 3; ++axis)
            planeCoordinates[axis].insert(planeCoordinates[axis].end(),
                                          {child.bounds.minimum[axis], child.bounds.maximum[axis]});
        const auto reference = makeBox(child.bounds);
        checkVolumeAgreement(measured, analytical, "child");
        report.children.push_back({measured, analytical, verifySolidEquivalence(reference, child.solid)});
        report.measuredChildSumMm3 += measured;
        report.analyticalChildSumMm3 += analytical;
    }

    // The exact interval test also detects overlaps thinner than Boolean fuzz.
    for (std::size_t i = 0; i < children.size(); ++i)
        for (std::size_t j = 0; j < i; ++j) {
            if (boundsOverlap(children[i].bounds, children[j].bounds) ||
                !commonSolidMaterial(children[i].solid, children[j].solid).empty())
                fail(Outcome::QualificationFailure, "children " + std::to_string(j) + " and " +
                     std::to_string(i) + " have positive-volume overlap");
            ++report.disjointPairs;
        }

    // An independently supplied split may use intermediate planes. Reject
    // distinct near-coincident planes before fuzzy Booleans could hide a gap.
    for (auto& axis : planeCoordinates) {
        std::ranges::sort(axis);
        const auto duplicates = std::ranges::unique(axis);
        axis.erase(duplicates.begin(), duplicates.end());
        for (std::size_t i = 1; i < axis.size(); ++i)
            (void)intervalMidpoint(axis[i - 1], axis[i]);
    }

    std::vector<SolidResidual> material;
    for (std::size_t i = 0; i < children.size(); ++i) {
        const auto& child = children[i];
        if (!directedSolidDifference(child.solid, parent).empty())
            fail(Outcome::QualificationFailure, "child " + std::to_string(i) + " contains material outside the parent");
        ++report.containedChildren;
        material = fuseSolidMaterial(material, child.solid);
    }
    if (material.size() != 1)
        fail(Outcome::QualificationFailure, "fused partition is not one connected solid");
    report.unionVolumeMm3 = material.front().volumeMm3;
    report.parentUnionEquivalence = verifySolidEquivalence(parent, material.front().solid);
    checkVolumeAgreement(report.measuredChildSumMm3, report.analyticalChildSumMm3, "child totals");
    checkVolumeAgreement(report.unionVolumeMm3, report.measuredChildSumMm3, "fused union vs. measured children");
    checkVolumeAgreement(report.unionVolumeMm3, report.analyticalChildSumMm3, "fused union vs. analytical children");
    checkVolumeAgreement(report.parentVolumeMm3, report.analyticalChildSumMm3, "parent");
    return report;
}

std::string kernelDiagnostic(const Standard_Failure& error) {
    std::string message = error.ExceptionType();
    if (const char* detail = error.what(); detail && *detail) message += std::string(": ") + detail;
    return message;
}

} // namespace

RectangularPartitionEvidence qualifyRectangularPartition(const TopoDS_Solid& parent,
                                                          std::span<const RectangularChild> children) {
    try {
        return checkPartition(parent, children);
    } catch (const SolidComparisonError& error) {
        fail(error.kind() == SolidComparisonFailure::KernelFailure ? Outcome::KernelFailure
                                                                   : Outcome::QualificationFailure,
             error.what());
    } catch (const Standard_Failure& error) {
        fail(Outcome::KernelFailure, kernelDiagnostic(error));
    }
}

RectangularSubdivisionResult subdivideRectilinearSolid(const TopoDS_Solid& parent,
                                                        const RectangularSubdivisionOptions& options) {
    RectangularSubdivisionResult result;
    try {
        (void)checkedVolume(parent, Outcome::InvalidInput, "parent");
        result.boundaryCoordinatesMm = boundaryCoordinates(parent);
        const auto grid = classifyGrid(parent, result, options);
        const auto candidates = enumerateCandidates(grid, result);
        auto& stats = result.statistics;
        std::vector<std::size_t> selected;
        const bool rectangular = stats.elementaryCells == 1;
        if (rectangular) {
            selected = {0};
            // A nonempty occupied grid with one cell has one possible cover.
            stats.minimumEstablished = true;
            stats.selectedChildren = 1;
        } else {
            selected = ExactCover(candidates, grid, stats, options.maxSearchNodes).solve();
        }
        std::vector<RectangularChild> children;
        for (const auto id : selected)
            children.push_back({makeBox(candidates[id].bounds), candidates[id].bounds});
        auto evidence = qualifyRectangularPartition(parent, children);
        result.partition = QualifiedRectangularPartition{std::move(children), std::move(evidence)};
        result.outcome = rectangular ? Outcome::AlreadyRectangular : Outcome::ExactSubdivision;
    } catch (const RectangularSubdivisionError& error) {
        result.outcome = error.outcome();
        result.diagnostic = error.what();
    } catch (const SolidComparisonError& error) {
        result.outcome = Outcome::KernelFailure;
        result.diagnostic = error.what();
    } catch (const Standard_Failure& error) {
        result.outcome = Outcome::KernelFailure;
        result.diagnostic = kernelDiagnostic(error);
    }
    return result;
}

} // namespace smd_geometry
