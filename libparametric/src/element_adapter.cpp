#include "smd_parametric/element_adapter.hpp"
#include "occt_detail.hpp"
#include "rectangular_prism_detail.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace smd_parametric {
namespace {
namespace geom = smd_geometry;
using Role = ConstructiveRole;
using Failure = ElementFailure;
using Material = std::vector<geom::SolidResidual>;
constexpr FeatureReference principalRef{Role::Principal, 0};

std::string label(FeatureReference reference) {
    switch (reference.role) {
        case Role::Principal: return "principal";
        case Role::Addition: return "addition[" + std::to_string(reference.index) + "]";
        case Role::Reduction: return "reduction[" + std::to_string(reference.index) + "]";
    }
    return "invalid role[" + std::to_string(reference.index) + "]";
}

Failure featureFailure(FeatureFailure failure) {
    switch (failure) {
        case FeatureFailure::MissingAuthorization:
        case FeatureFailure::InvalidAuthorization: return Failure::Authorization;
        case FeatureFailure::FailedContainment: return Failure::Containment;
        case FeatureFailure::KernelFailure: return Failure::KernelFailure;
        case FeatureFailure::InvalidInput: return Failure::InvalidInput;
        default: return Failure::Equivalence;
    }
}

template<class Operation>
auto checked(std::string_view stage, std::optional<FeatureReference> first,
             std::optional<FeatureReference> second, Operation operation) {
    try {
        return operation();
    } catch (const ElementError&) {
        throw;
    } catch (const FeatureError& error) {
        throw ElementError(stage, featureFailure(error.failure()), error.what(),
                           error.reference() ? error.reference() : first, second);
    } catch (const geom::SolidComparisonError& error) {
        using Kind = geom::SolidComparisonFailure;
        auto kind = Failure::KernelFailure;
        if (error.kind() == Kind::InvalidSolid) kind = Failure::InvalidSolid;
        if (error.kind() == Kind::GeometricMismatch) kind = Failure::Equivalence;
        throw ElementError(stage, kind, error.what(), first, second);
    } catch (const std::runtime_error& error) {
        throw ElementError(stage, Failure::InvalidInput, error.what(), first, second);
    }
}

struct Body {
    FeatureReference reference;
    geom::SolidResidual material;
    std::array<double, 6> order;
};

double measureVolume(std::string_view stage, const TopoDS_Solid& solid,
                     std::optional<FeatureReference> reference = {}) {
    if (solid.IsNull()) throw ElementError(stage, Failure::InvalidSolid, "null solid", reference);
    return checked(stage, reference, {}, [&] { return geom::validatedSolidVolumeMm3(solid); });
}

Body measureBody(std::string_view stage, FeatureReference reference, const TopoDS_Solid& solid) {
    const auto volume = measureVolume(stage, solid, reference);
    return checked(stage, reference, {}, [&] {
        const auto [lo, hi] = detail::measureFeatureBounds(solid);
        // All bounds share the same source origin. The lexicographic ordering
        // is the GEO-05 ordering, with no extra rounding of either operand.
        return Body{reference, {solid, volume}, detail::boundsOrder(lo, hi)};
    });
}

struct Decomposition {
    Body principal;
    std::vector<Body> additions, reductions;
};

std::vector<Body> regenerateFeatures(std::span<const RectangularFeatureInstance> features,
                                     Role role, const RectangularPrismInstance& principal) {
    std::vector<Body> result;
    for (std::size_t i = 0; i < features.size(); ++i) {
        const FeatureReference reference{role, i};
        const auto solid = checked("feature-parameters", reference, {}, [&] {
            (void)detail::roleVolumeMm3(features[i], role, principal.origin);
            return regenerateRectangularFeature(features[i], principal);
        });
        result.push_back(measureBody("regenerated-constituent", reference, solid));
    }
    return result;
}

Decomposition regenerateDecomposition(const ParametricElement& element) {
    const auto principal = checked("principal-parameters", principalRef, {}, [&] {
        return regenerateRectangularPrism(element.principal);
    });
    return {measureBody("regenerated-constituent", principalRef, principal),
            regenerateFeatures(element.additions, Role::Addition, element.principal),
            regenerateFeatures(element.reductions, Role::Reduction, element.principal)};
}

std::vector<Body> referenceBodies(std::span<const geom::BooleanSolid> solids, Role role) {
    std::vector<Body> result;
    for (std::size_t i = 0; i < solids.size(); ++i) {
        result.push_back(measureBody("reference-constituent", {role, i}, solids[i].solid));
    }
    return result;
}

void requireDisjoint(std::string_view stage, const Body& a, const Body& b) {
    const auto common = checked(stage, a.reference, b.reference, [&] {
        return geom::commonSolidMaterial(a.material.solid, b.material.solid);
    });
    if (!common.empty()) {
        throw ElementError(stage, Failure::Overlap, "prohibited common solid material", a.reference, b.reference);
    }
}

CollectionAdmissibility checkAdmissibility(const Decomposition& parts, std::string_view stage) {
    CollectionAdmissibility result;
    for (std::size_t i = 0; i < parts.additions.size(); ++i) {
        const auto& addition = parts.additions[i];
        requireDisjoint(stage, addition, parts.principal);
        ++result.disjointPairs;
        for (std::size_t j = 0; j < i; ++j) {
            requireDisjoint(stage, parts.additions[j], addition);
            ++result.disjointPairs;
        }
        for (const auto& reduction : parts.reductions) {
            requireDisjoint(stage, addition, reduction);
            ++result.disjointPairs;
        }
    }
    for (std::size_t i = 0; i < parts.reductions.size(); ++i) {
        const auto& reduction = parts.reductions[i];
        const auto outside = checked(stage, reduction.reference, principalRef, [&] {
            return geom::directedSolidDifference(reduction.material.solid, parts.principal.material.solid);
        });
        if (!outside.empty()) {
            throw ElementError(stage, Failure::Containment, "reduction extends outside principal",
                               reduction.reference, principalRef);
        }
        ++result.containedReductions;
        for (std::size_t j = 0; j < i; ++j) {
            requireDisjoint(stage, parts.reductions[j], reduction);
            ++result.disjointPairs;
        }
    }
    return result;
}

std::vector<const Body*> assemblyOrder(const std::vector<Body>& parts) {
    std::vector<const Body*> order;
    for (const auto& part : parts) order.push_back(&part);
    std::ranges::sort(order, {}, [](const Body* part) { return part->order; });
    return order;
}

geom::SolidResidual assemble(const Decomposition& parts, std::string_view stage) {
    Material material{parts.principal.material};
    for (const Body* reduction : assemblyOrder(parts.reductions)) {
        material = checked(stage, reduction->reference, {}, [&] {
            return geom::cutSolidMaterial(material, reduction->material.solid);
        });
    }
    for (const Body* addition : assemblyOrder(parts.additions)) {
        material = checked(stage, addition->reference, {}, [&] {
            return geom::fuseSolidMaterial(material, addition->material.solid);
        });
    }
    if (material.size() != 1) {
        throw ElementError(stage, Failure::InvalidSolid, "expected one connected final solid, got " +
                           std::to_string(material.size()));
    }
    return std::move(material.front());
}

void compareVolume(std::string_view stage, double actual, double expected,
                   std::optional<FeatureReference> feature = {}) {
    if (!std::isfinite(actual) || !std::isfinite(expected) ||
        std::abs(actual - expected) > geom::reconstructionVolumeToleranceMm3) {
        throw ElementError(stage, Failure::Volume, "volumes are nonfinite or differ by more than 1 mm^3", feature);
    }
}

struct RegeneratedElement {
    geom::SolidResidual material;
    double analyticalVolume;
    CollectionAdmissibility admissibility;
};

RegeneratedElement assembleRegenerated(const ParametricElement& element, const Decomposition& parts) {
    const auto admissibility = checkAdmissibility(parts, "regenerated-admissibility");
    auto material = assemble(parts, "regenerated-assembly");
    const auto analyticalVolume = checked("analytical-volume", {}, {}, [&] { return volumeMm3(element); });
    compareVolume("regenerated-volume", material.volumeMm3, analyticalVolume);
    return {std::move(material), analyticalVolume, admissibility};
}

void checkCorrespondence(std::span<const FeatureReference> mapping, Role role,
                         std::size_t parameterCount, std::size_t referenceCount) {
    constexpr auto stage = "correspondence";
    if (mapping.size() != parameterCount || parameterCount != referenceCount) {
        throw ElementError(stage, Failure::Correspondence, "expected a complete one-to-one role mapping",
                           FeatureReference{role, 0});
    }
    std::vector<bool> used(referenceCount);
    for (std::size_t i = 0; i < mapping.size(); ++i) {
        const auto reference = mapping[i];
        if (reference.role != role || reference.index >= referenceCount || used[reference.index]) {
            throw ElementError(stage, Failure::Correspondence, "wrong role, out-of-range or repeated reference",
                               FeatureReference{role, i}, reference);
        }
        used[reference.index] = true;
    }
}

void qualifyFeatures(const ElementReferenceInputs& references,
                     std::span<const FeatureReference> mapping,
                     std::span<const RectangularFeatureInstance> parameters,
                     const std::vector<Body>& regenerated, std::vector<Body>& idealized,
                     std::vector<FeatureQualification>& reports,
                     std::vector<IndividualOmission>& omissions) {
    for (std::size_t i = 0; i < mapping.size(); ++i) {
        const auto reference = mapping[i];
        auto qualified = checked("constituent-qualification", reference, {}, [&] {
            return detail::qualifyFeatureGeometry(references.principal, references.features, reference,
                                                 parameters[i], regenerated[i].material.solid);
        });
        if (qualified.report.conservative) {
            idealized[reference.index] = measureBody("idealized-constituent", reference, qualified.conservative.envelope);
            omissions.push_back({reference, *qualified.report.conservative, std::move(qualified.conservative.omissions)});
        }
        reports.push_back(std::move(qualified.report));
    }
}

double materialVolume(std::span<const geom::SolidResidual> material) {
    long double total = 0;
    for (const auto& part : material) total += part.volumeMm3;
    return static_cast<double>(total);
}

// Compare regularized material independently of how OCCT split the solids.
std::size_t remainingSolids(const Material& from, const Material& subtract) {
    std::size_t remaining = 0;
    for (const auto& part : from) {
        Material pieces{part};
        for (const auto& tool : subtract) {
            if (pieces.empty()) break;
            pieces = geom::cutSolidMaterial(pieces, tool.solid);
        }
        remaining += pieces.size();
    }
    return remaining;
}

void qualifyOmission(const TopoDS_Solid& source, double sourceVolume, const geom::SolidResidual& idealized,
                     ConservativeElementQualification& report) {
    constexpr auto stage = "omission";
    report.idealizedVolumeMm3 = idealized.volumeMm3;
    report.idealizedMinusSourceSolids = checked("idealized-containment", {}, {}, [&] {
        return geom::directedSolidDifference(idealized.solid, source).size();
    });
    if (report.idealizedMinusSourceSolids != 0) {
        throw ElementError("idealized-containment", Failure::Containment, "idealized material extends outside S");
    }
    report.wholeOmission = checked(stage, {}, {}, [&] {
        return geom::directedSolidDifference(source, idealized.solid);
    });
    report.omittedVolumeMm3 = materialVolume(report.wholeOmission);
    Material individuals;
    for (const auto& omission : report.individualOmissions) {
        const auto& evidence = omission.evidence;
        compareVolume(stage, materialVolume(omission.solids), evidence.envelopeVolumeMm3 - evidence.originalVolumeMm3,
                      omission.reference);
        individuals.insert(individuals.end(), omission.solids.begin(), omission.solids.end());
    }
    // Each Oi is produced by a cut from Hi. Disjoint Hi therefore establish
    // disjoint Oi, even if the whole-element cut uses different subdivisions.
    compareVolume(stage, report.omittedVolumeMm3, materialVolume(individuals));
    compareVolume(stage, report.omittedVolumeMm3, sourceVolume - idealized.volumeMm3);
    report.wholeMinusIndividualOmissionsSolids = checked(stage, {}, {}, [&] {
        return remainingSolids(report.wholeOmission, individuals);
    });
    report.individualMinusWholeOmissionsSolids = checked(stage, {}, {}, [&] {
        return remainingSolids(individuals, report.wholeOmission);
    });
    if (report.wholeMinusIndividualOmissionsSolids || report.individualMinusWholeOmissionsSolids) {
        throw ElementError(stage, Failure::Equivalence, "whole and individual omissions differ in solid material");
    }
}

geom::ReconstructionVerification verify(std::string_view stage, const TopoDS_Solid& target,
                                        const TopoDS_Solid& actual) {
    return checked(stage, {}, {}, [&] { return geom::verifySolidEquivalence(target, actual); });
}
} // namespace

ElementError::ElementError(std::string_view stage, ElementFailure failure, const std::string& message,
                           std::optional<FeatureReference> first, std::optional<FeatureReference> second)
    : std::runtime_error("GEO-06 [" + std::string(stage) + "]" + (first ? " " + label(*first) : "") +
                         (second ? " / " + label(*second) : "") + ": " + message),
      stage_(stage), failure_(failure), first_(first), second_(second) {}

TopoDS_Solid regenerateParametricElement(const ParametricElement& element) {
    return assembleRegenerated(element, regenerateDecomposition(element)).material.solid;
}

ElementQualification qualifyParametricElement(const ParametricElement& element,
                                              const ElementReferenceInputs& references,
                                              const TopoDS_Solid& regenerated) {
    checkCorrespondence(references.additions, Role::Addition, element.additions.size(), references.features.additions.size());
    checkCorrespondence(references.reductions, Role::Reduction, element.reductions.size(), references.features.reductions.size());
    checked("authorization", {}, {}, [&] { detail::validateFeatureAuthorizations(references.features); });

    ElementQualification report{};
    report.referenceVolumeMm3 = measureVolume("source", references.solid);
    report.regeneratedVolumeMm3 = measureVolume("supplied-regeneration", regenerated);

    const auto regeneratedParts = regenerateDecomposition(element);
    report.principal = checked("principal-qualification", principalRef, {}, [&] {
        (void)recoverRectangularPrism(references.principal);
        return qualifyRectangularPrism(element.principal, references.principal.solid, regeneratedParts.principal.material.solid);
    });
    const Decomposition referenceParts{measureBody("reference-constituent", principalRef, references.principal.solid),
        referenceBodies(references.features.additions, Role::Addition),
        referenceBodies(references.features.reductions, Role::Reduction)};
    report.referenceAdmissibility = checkAdmissibility(referenceParts, "reference-admissibility");

    auto idealizedParts = referenceParts;
    ConservativeElementQualification conservative;
    qualifyFeatures(references, references.additions, element.additions, regeneratedParts.additions,
                    idealizedParts.additions, report.additions, conservative.individualOmissions);
    qualifyFeatures(references, references.reductions, element.reductions, regeneratedParts.reductions,
                    idealizedParts.reductions, report.reductions, conservative.individualOmissions);

    TopoDS_Solid target = references.solid;
    if (!conservative.individualOmissions.empty()) {
        conservative.admissibility = checkAdmissibility(idealizedParts, "idealized-admissibility");
        const auto idealized = assemble(idealizedParts, "idealized-assembly");
        qualifyOmission(references.solid, report.referenceVolumeMm3, idealized, conservative);
        target = idealized.solid;
        report.fidelity = GeometricFidelity::ConservativeReduction;
        report.conservative = std::move(conservative);
    }

    const auto fresh = assembleRegenerated(element, regeneratedParts);
    report.analyticalVolumeMm3 = fresh.analyticalVolume;
    report.regeneratedAdmissibility = fresh.admissibility;
    report.targetEquivalence = verify("target-equivalence", target, regenerated);
    report.parameterEquivalence = verify("parameter-equivalence", fresh.material.solid, regenerated);
    compareVolume("supplied-regeneration-volume", report.regeneratedVolumeMm3, report.analyticalVolumeMm3);
    const auto reconstructed = assemble(referenceParts, "reference-assembly");
    report.referenceReconstruction = verify("reference-reconstruction", references.solid, reconstructed.solid);
    return report;
}
} // namespace smd_parametric
