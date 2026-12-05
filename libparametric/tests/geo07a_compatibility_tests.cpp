#include "smd_parametric/element_adapter.hpp"

#include "smd/parser.hpp"
#include "smd_geometry/rectangular_subdivision.hpp"

#include <BRepTools.hxx>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>

namespace {
namespace g = smd_geometry;
namespace p = smd_parametric;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

std::string snapshot(const TopoDS_Shape& shape) {
    std::ostringstream stream;
    BRepTools::Write(shape, stream);
    return stream.str();
}

std::vector<p::FeatureReference> references(const std::vector<p::FeatureQualification>& reports) {
    std::vector<p::FeatureReference> result;
    for (const auto& report : reports) result.push_back(report.reference);
    return result;
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2, "expected stepped-head fixture");
        std::ifstream input(argv[1], std::ios::binary);
        require(input.good(), "read stepped-head fixture");
        const std::string bytes{std::istreambuf_iterator<char>(input), {}};
        const auto parsed = smd::parseSmd10125(bytes).geometry.brep;
        const auto source = g::buildSolid(g::assembleShell(parsed, g::convertFaces(parsed)));
        const auto principal = g::buildPrincipalPrismCandidate(source, parsed);
        const auto original = g::decomposeBoolean(source, principal);
        require(original.extensions.size() == 6 && original.reductions.size() == 1, "original decomposition");
        const auto& parent = original.reductions.front().solid;
        const auto sourceBefore = snapshot(source.solid);
        const auto principalBefore = snapshot(principal.solid);
        const auto parentBefore = snapshot(parent);
        std::vector<std::string> additionSnapshots;
        for (const auto& addition : original.extensions) additionSnapshots.push_back(snapshot(addition.solid));
        const auto subdivision = g::subdivideRectilinearSolid(parent);
        require(subdivision.outcome == g::RectangularSubdivisionOutcome::ExactSubdivision && subdivision.partition &&
                subdivision.partition->children.size() == 2, "qualified automatic P2: " + subdivision.diagnostic);

        // Regression-only role collection. Generated children have no source
        // face ancestry. Original GEO-03 residuals remain in the decomposition.
        std::vector<g::BooleanSolid> reductions;
        for (std::size_t i = 0; i < subdivision.partition->children.size(); ++i)
            reductions.push_back({subdivision.partition->children[i].solid,
                                  subdivision.partition->evidence.children[i].measuredVolumeMm3, {}});
        const p::FeatureInputs features{original.extensions, reductions, {}};
        const auto basename = std::filesystem::path(argv[1]).filename().string();
        const auto translation = p::translateParametricElement(basename, principal, features);
        require(translation.element.has_value() && translation.failures.empty(),
                translation.failures.empty() ? "missing exact-only GEO-05 model" : translation.failures.front().message);
        const auto& model = *translation.element;
        require(model.additions.size() == 6 && model.reductions.size() == 2, "six additions and two rectangular reductions");
        const auto additionRefs = references(translation.additions), reductionRefs = references(translation.reductions);
        const auto sp = p::regenerateParametricElement(model);
        const auto report = p::qualifyParametricElement(model, {source.solid, principal, features, additionRefs, reductionRefs}, sp);
        require(report.fidelity == p::GeometricFidelity::Exact && !report.conservative, "complete exact fidelity");
        require(report.additions.size() == 6 && report.reductions.size() == 2 &&
                report.referenceAdmissibility.containedReductions == 2 &&
                report.regeneratedAdmissibility.containedReductions == 2, "complete reference and regeneration evidence");
        const auto& target = report.targetEquivalence;
        require(target.sourceMinusReconstructedSolids == 0 && target.reconstructedMinusSourceSolids == 0 &&
                target.sourceFacesCovered == 34 && target.reconstructedFacesCovered >= 34,
                "full material and bounded-boundary equivalence against original S");
        require(g::directedSolidDifference(source.solid, sp).empty(), "zero additional omission");
        require(std::abs(report.regeneratedVolumeMm3 - 2899098009.221436) < 1e-4, "complete regenerated volume");
        require(snapshot(source.solid) == sourceBefore && snapshot(parent) == parentBefore &&
                snapshot(principal.solid) == principalBefore, "original S, B and parent preserved");
        for (std::size_t i = 0; i < additionSnapshots.size(); ++i)
            require(snapshot(original.extensions[i].solid) == additionSnapshots[i], "original addition preserved");
        std::cout << std::setprecision(17) << "Exact GEO-06 volume (source / regenerated): " << report.referenceVolumeMm3
                  << " / " << report.regeneratedVolumeMm3 << " mm³, additional omission: 0 mm³\n"
                  << "S / Sp bounded faces covered: " << target.sourceFacesCovered << " / "
                  << target.reconstructedFacesCovered << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
