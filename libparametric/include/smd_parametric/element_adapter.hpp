#pragma once

#include "smd_parametric/feature_adapter.hpp"
#include "smd_geometry/solid_comparison.hpp"

namespace smd_parametric {
struct ElementReferenceInputs {
    const TopoDS_Solid& solid;
    const smd_geometry::PrincipalPrismCandidate& principal;
    FeatureInputs features;
    // One entry per parameter vector position, indexing the original role
    // collection. Use the reference fields returned by GEO-05 translation.
    std::span<const FeatureReference> additions{}, reductions{};
};

enum class ElementFailure {
    InvalidInput,
    InvalidSolid,
    Correspondence,
    Authorization,
    Overlap,
    Containment,
    Equivalence,
    Volume,
    KernelFailure
};

class ElementError : public std::runtime_error {
public:
    ElementError(std::string_view stage, ElementFailure, const std::string& message,
                 std::optional<FeatureReference> first = {}, std::optional<FeatureReference> second = {});
    std::string_view stage() const noexcept { return stage_; }
    ElementFailure failure() const noexcept { return failure_; }
    std::optional<FeatureReference> first() const noexcept { return first_; }
    std::optional<FeatureReference> second() const noexcept { return second_; }
private:
    std::string stage_;
    ElementFailure failure_;
    std::optional<FeatureReference> first_, second_;
};

struct CollectionAdmissibility {
    std::size_t disjointPairs = 0, containedReductions = 0;
};

struct IndividualOmission {
    FeatureReference reference;
    ConservativeReductionReport evidence;
    std::vector<smd_geometry::SolidResidual> solids;
};

struct ConservativeElementQualification {
    CollectionAdmissibility admissibility;
    double idealizedVolumeMm3 = 0, omittedVolumeMm3 = 0;
    std::size_t idealizedMinusSourceSolids = 0;
    std::size_t wholeMinusIndividualOmissionsSolids = 0, individualMinusWholeOmissionsSolids = 0;
    std::vector<IndividualOmission> individualOmissions;
    std::vector<smd_geometry::SolidResidual> wholeOmission;
};

struct ElementQualification {
    GeometricFidelity fidelity = GeometricFidelity::Exact;
    double analyticalVolumeMm3 = 0, referenceVolumeMm3 = 0, regeneratedVolumeMm3 = 0;
    RectangularPrismQualification principal;
    // In parameter input order. Conservative reports evidence D12 revalidation.
    std::vector<FeatureQualification> additions, reductions;
    CollectionAdmissibility referenceAdmissibility, regeneratedAdmissibility;
    smd_geometry::ReconstructionVerification referenceReconstruction;
    // targetEquivalence compares S (exact) or Sh (conservative) with Sp.
    smd_geometry::ReconstructionVerification targetEquivalence, parameterEquivalence;
    std::optional<ConservativeElementQualification> conservative;
};

// Pure parameter regeneration in raw source-local mm. Throws ElementError on
// inadmissible input, failed assembly, or a result other than one valid solid.
// Fidelity flags alone convey no reference fidelity or D12 authorization.
TopoDS_Solid regenerateParametricElement(const ParametricElement&);

// Independently qualifies the supplied Sp and reference decomposition,
// including every mapped constituent and the current D12 authorizations.
// Throws ElementError on failure. Every caller-owned input is preserved.
ElementQualification qualifyParametricElement(const ParametricElement&,
                                              const ElementReferenceInputs&,
                                              const TopoDS_Solid& regenerated);
} // namespace smd_parametric
