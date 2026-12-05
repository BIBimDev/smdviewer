#pragma once

#include "smd_geometry/boolean_decomposition.hpp"

#include <array>
#include <compare>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace smd_geometry {

struct RectangularSubdivisionOptions {
    std::size_t maxElementaryCells = 512;
    std::size_t maxPotentialBoxes = 50000;
    std::size_t maxSearchNodes = 250000;
};

enum class RectangularSubdivisionOutcome {
    AlreadyRectangular,
    ExactSubdivision,
    UnsupportedGeometry,
    InvalidInput,
    NumericalInconclusive,
    ResourceLimit,
    QualificationFailure,
    KernelFailure
};

class RectangularSubdivisionError : public std::runtime_error {
public:
    RectangularSubdivisionError(RectangularSubdivisionOutcome outcome, const std::string& message)
        : std::runtime_error(message), outcome_(outcome) {}
    RectangularSubdivisionOutcome outcome() const noexcept { return outcome_; }
private:
    RectangularSubdivisionOutcome outcome_;
};

struct RectangularBoundsMm {
    std::array<double, 3> minimum, maximum; // X, Y, Z in source-local axes.
    auto operator<=>(const RectangularBoundsMm&) const = default;
};

struct RectangularChild {
    TopoDS_Solid solid;
    RectangularBoundsMm bounds;
};

struct RectangularChildEvidence {
    double measuredVolumeMm3 = 0, analyticalVolumeMm3 = 0;
    ReconstructionVerification boxEquivalence;
};

struct RectangularPartitionEvidence {
    // One report per input child, in input order. Each child is contained in
    // the parent and every child pair has zero common solid material.
    std::vector<RectangularChildEvidence> children;
    std::size_t containedChildren = 0, disjointPairs = 0;
    double parentVolumeMm3 = 0, unionVolumeMm3 = 0;
    double analyticalChildSumMm3 = 0, measuredChildSumMm3 = 0;
    ReconstructionVerification parentUnionEquivalence;
};

struct RectangularSubdivisionStatistics {
    std::size_t elementaryCells = 0, occupiedCells = 0, emptyCells = 0;
    std::size_t potentialBoxes = 0, examinedBoxes = 0, admissibleBoxes = 0;
    std::size_t searchNodes = 0, selectedChildren = 0;
    bool minimumEstablished = false, tieResolved = false;
};

struct QualifiedRectangularPartition {
    // Lexicographically ordered by (xmin, ymin, zmin, xmax, ymax, zmax).
    std::vector<RectangularChild> children;
    RectangularPartitionEvidence evidence;
};

struct RectangularSubdivisionResult {
    RectangularSubdivisionOutcome outcome = RectangularSubdivisionOutcome::InvalidInput;
    std::array<std::vector<double>, 3> boundaryCoordinatesMm; // Counts are the vector sizes.
    RectangularSubdivisionStatistics statistics;
    std::string diagnostic;
    std::optional<QualifiedRectangularPartition> partition; // Engaged only on success.
};

// Independently checks a proposed partition of a valid source-local parent,
// with no dependence on an occupancy grid or search result. Throws
// RectangularSubdivisionError if any check fails. Preserves all inputs.
RectangularPartitionEvidence qualifyRectangularPartition(
    const TopoDS_Solid& parent, std::span<const RectangularChild> children);

// Proves the minimum within the actual boundary-coordinate grid and
// independently qualifies the selected partition. Preserves the parent.
RectangularSubdivisionResult subdivideRectilinearSolid(
    const TopoDS_Solid& parent, const RectangularSubdivisionOptions& options = {});

} // namespace smd_geometry
