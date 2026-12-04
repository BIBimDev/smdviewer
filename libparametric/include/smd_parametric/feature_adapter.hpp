#pragma once

#include "smd_parametric/features.hpp"
#include "smd_parametric/occt_adapter.hpp"

#include <optional>
#include <span>
#include <stdexcept>
#include <string>

namespace smd_parametric {
struct FeatureReference {
    ConstructiveRole role;
    std::size_t index;  // Zero-based in the supplied role collection, for this call only.
};

struct FeatureInputs {
    std::span<const smd_geometry::BooleanSolid> additions, reductions;
    // Exact-only when empty. Each index authorizes the corresponding reduction
    // in this input only. A repeated, ambiguous or out-of-range index is invalid.
    std::span<const std::size_t> authorizedConservativeReductions{};
};

enum class FeatureFailure {
    UnsupportedFamily,
    MissingAuthorization,
    InvalidAuthorization,
    UnresolvedAttachment,
    NoncanonicalMetadata,
    FailedEquivalence,
    FailedContainment,
    InvalidInput,
    KernelFailure,
    DuplicateRepresentation
};

struct FeatureDiagnostic {
    FeatureReference reference;
    FeatureFailure failure;
    std::string message;
};

// Individual operations throw this error for rejected input or qualification.
class FeatureError : public std::runtime_error {
public:
    FeatureError(FeatureFailure failure, const std::string& message,
                 std::optional<FeatureReference> reference = std::nullopt)
        : std::runtime_error(message), failure_(failure), reference_(reference) {}
    FeatureFailure failure() const noexcept { return failure_; }
    std::optional<FeatureReference> reference() const noexcept { return reference_; }
private:
    FeatureFailure failure_;
    std::optional<FeatureReference> reference_;
};

// Positive-area correspondence with the four bounded longitudinal sides.
struct SweepSideEvidence {
    bool minusX = false, plusX = false, minusY = false, plusY = false;
};

struct ReductionResidual {
    double volumeMm3;
    PrismBoundsMm sourceBounds;
    // Maximum inward U extent from the indicated envelope side, when the
    // residual spans the full V and W axes and touches only that U side.
    std::optional<double> minusULateralOffsetMm, plusULateralOffsetMm;
};

struct ConservativeReductionReport {
    double originalVolumeMm3, envelopeVolumeMm3, residualVolumeMm3;
    std::vector<ReductionResidual> residuals; // One entry per valid residual solid.
};

struct FeatureQualification {
    FeatureReference reference;
    SweepSideEvidence sides;
    PrismBoundsMm principalRelativeBounds; // Unrounded measured bounds in B axes.
    smd_geometry::ReconstructionVerification referenceEquivalence, parameterEquivalence;
    // For conservative reductions referenceEquivalence compares Rh to the
    // supplied regeneration. This report separately accounts for Rh minus R.
    std::optional<ConservativeReductionReport> conservative;
};

struct EnvelopeOverlap {
    FeatureReference first, second;
    double commonVolumeMm3;
};

struct ElementTranslation {
    std::optional<ParametricElement> element;
    // Successful feature reports, ordered within each role as in the model.
    std::vector<FeatureQualification> additions, reductions;
    std::vector<FeatureDiagnostic> failures;
    // Pairwise intersection of reduction representations where at least one
    // is conservative. This is diagnostic, with no whole-element assembly.
    std::vector<EnvelopeOverlap> envelopeOverlaps;
};

TopoDS_Solid regenerateRectangularFeature(const RectangularFeatureInstance&,
                                         const RectangularPrismInstance& principal);

// Independently establishes canonical metadata and checks a supplied solid
// against its reference (or measured D12 envelope) and a fresh parameter box.
FeatureQualification qualifyRectangularFeature(const smd_geometry::PrincipalPrismCandidate& principal,
                                               const FeatureInputs&, FeatureReference,
                                               const RectangularFeatureInstance&,
                                               const TopoDS_Solid& regenerated);

// Consumes the existing GEO-03A candidate and current GEO-03B collections.
// Source-local geometry is preserved. Any failure withholds the entire model.
ElementTranslation translateParametricElement(std::string_view basename,
                                               const smd_geometry::PrincipalPrismCandidate&,
                                               const FeatureInputs&);
} // namespace smd_parametric
