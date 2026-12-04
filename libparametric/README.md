# Native parametric geometry — RectangularPrism

The native parametric module recovers engineering parameters from the GEO-03A
principal body B and uses them to construct a new solid Bp. The original SMD
B-rep remains the source evidence. The initial family is an axis-aligned
rectangular prism with extrusion along raw source-local +Z.

## Parameter contract

The public headers are in the `smd_parametric` namespace.

| Concept | Contract |
| --- | --- |
| `GeometricFamily` | `RectangularPrism` |
| `ConstructiveRole` | `Principal`, `Addition`, `Reduction` |
| `EngineeringClassification` | `Unclassified`, `Column` |
| `RectangularPrismType` | Cross-sectional widths `bxMm` and `byMm` |
| `RectangularPrismInstance` | Type by value, `lengthMm`, and `SourceLocalTranslation origin` |

Family, constructive role and classification are independent. Each instance
owns its section dimensions. `validate()` checks the supplied type or instance.
`crossSectionAreaMm2()` returns `bx * by`, and `volumeMm3()` returns
`bx * by * L`. The functions check finite positive dimensions and analytical
results. Instance validation also requires a finite translation and finite,
strictly increasing reconstructed extents on every axis.

All lengths and coordinates are in millimetres. The canonical origin is the
centre of the starting section. Its orientation follows the raw source-local
axes.

```text
-bx/2 <= x <= bx/2
-by/2 <= y <= by/2
    0 <= z <= L
sourceLocal = canonical + origin
```

Recovery takes the section dimensions and length from the GEO-03A candidate.
It uses `std::midpoint()` on each XY interval and takes Z from the lower bound.
The original dimension values are retained. Recorded STRAKON transforms,
element placement and project placement remain unapplied.

`classifyFilename()` uses ASCII case-insensitive matching for the `.smd`
extension and the complete initial stem token `COL` or `ST`. The token ends at
an underscore, hyphen or the end of the stem. Both tokens identify `Column`.
The function expects a basename and returns `Unclassified` for other names,
paths, ASCII control characters and characters forbidden in portable filenames.
Non-ASCII bytes in the suffix are left as supplied. Classification runs
independently of geometry.

## Build and dependencies

```text
smd-parametric        -> C++20 standard library
smd-parametric-occt   -> smd-parametric
                     -> smd-geometry -> smd and OCCT modeling toolkits
                                     -> nlohmann_json (geometry persistence)
```

From the repository root, build the dependency-free contract and native parser.

```sh
cmake -S . -B /tmp/smd-parametric-contract -DCMAKE_BUILD_TYPE=Release \
  -DSMD_BUILD_PARAMETRIC=ON -DSMD_BUILD_GEOMETRY=OFF
cmake --build /tmp/smd-parametric-contract --parallel
ctest --test-dir /tmp/smd-parametric-contract --output-on-failure
```

To add the adapter, configure a separate directory with
`-DSMD_BUILD_PARAMETRIC=ON -DSMD_BUILD_GEOMETRY=ON`. Use the existing geometry
dependencies, including **OCCT 8.0.1 exactly**. The visualiser remains separately
opt-in with `SMD_BUILD_GEO_VISUALISER`. Parametric processing defaults to `OFF`
and requires a native toolchain. The standalone WASM parser builds from `libsmd/`.
[Geometry dependency and loader setup](../libgeometry/README.md)

## Recovery, generation and qualification

```cpp
#include <smd_parametric/classification.hpp>
#include <smd_parametric/occt_adapter.hpp>

// candidate is the result of GEO-03A from the validated GEO-02 pipeline.
const auto parameters = smd_parametric::recoverRectangularPrism(candidate);
const TopoDS_Solid regenerated = smd_parametric::regenerateRectangularPrism(parameters);
const auto report = smd_parametric::qualifyRectangularPrism(
    parameters, candidate.solid, regenerated);
const auto classification = smd_parametric::classifyFilename("COL_PLAIN.smd");
```

Recovery confirms the candidate's dimensions, bounds, connected validity and
analytical volume agreement. The instance retains only numeric parameters and
can outlive the candidate. Regeneration uses `BRepPrimAPI_MakeBox` and returns a
fresh, validated solid. Qualification compares the caller-supplied B and Bp,
checks their parameter-based measurements, and then compares Bp with a fresh
prism generated from the parameters alone. The second comparison is essential:
mutually equivalent B and Bp can both violate the parameter-defined family.
The report describes B and Bp and includes their measured bounds and volumes, the analytical volume, signed
volume difference, both directed residual counts, and covered and total
bounded-face counts in each direction.

Qualification uses `smd_geometry::verifySolidEquivalence()` and the existing
GEO-03B validation and comparison on independent deep copies. For B and Bp,
`BRepBndLib::AddOptimal()` measures bounds without triangulation and without
added shape-tolerance inflation. Metadata, dimensions and placement use
`1e-7 mm` absolute linear tolerance. The Boolean fuzz is `1e-7 mm`.
Analytical and measured volume comparisons use `1 mm³` absolute tolerance.
Every detected positive-volume residual fails, including one below `1 mm³`.
Unexpected lower-dimensional residuals and incomplete bounded-face coverage
also fail. Bounds and volume are measured after connected-solid checks.

On failure, the API throws `std::runtime_error` with the relevant GEO-04 stage.
`[parameters]` identifies invalid numeric values. `[candidate-metadata]`
identifies inconsistent bounds or dimensions. `[regeneration]` identifies
a failed kernel construction or validation. `[qualification]` identifies a
failure comparing B with Bp. `[parameter-qualification]` identifies a failure
comparing Bp with the parameter-generated prism. Both comparison stages retain
the underlying GEO-03B diagnostics. The adapter reports measurement failures
under `[placement]`, `[dimensions]` or `[volume]`.

## Feature collections (GEO-05)

GEO-05 adds `features.hpp` to the dependency-free contract. Each
`RectangularFeatureInstance` holds a `RectangularPrismType` by value,
extrusion length, starting-section centre relative to B, axis and fidelity.
Feature `bxMm` and `byMm` are the ordered U and V profile dimensions. The
right-handed frames (U, V, W) are (+Y, +Z, +X) for X and (+X, −Z, +Y) for Y.
The existing principal frame is (+X, +Y, +Z). The section centre is at the
minimum coordinate along the extrusion axis.

Use the OCCT adapter with the original GEO-03A candidate and GEO-03B
collections.

```cpp
#include <smd_parametric/feature_adapter.hpp>

const smd_parametric::FeatureInputs inputs{decomposition.extensions, decomposition.reductions};
const auto result = smd_parametric::translateParametricElement(basename, candidate, inputs);
if (result.element) {
    const auto& model = *result.element;
    for (const auto& feature : model.additions) {
        const auto solid = smd_parametric::regenerateRectangularFeature(feature, model.principal);
        // Use solid in source-local millimetres.
    }
}
```

An empty authorization span selects exact-only. Pass the zero-based indices of
individually authorized reductions as the third member of `FeatureInputs`.
An authorized nonrectangular reduction may qualify as a conservative rectangle
only if `R ⊆ Rh ⊆ B` and the regenerated envelope qualifies independently.
`FeatureQualification` carries input correspondence, sweep-side evidence and
the intentional residual report where applicable. A failed constituent
withholds the complete model. `qualifyRectangularFeature()` checks a caller's
supplied solid and canonical metadata against the original input. The result
keeps the parameter contract independent of OCCT.

## Complete element regeneration (GEO-06)

Link `smd-parametric-occt` and include `smd_parametric/element_adapter.hpp`.
The first call takes just a valid `ParametricElement`. It builds the
principal and features in source-local millimetres, checks admissibility,
then applies reductions followed by additions in geometric order. It returns
one valid connected solid. The dependency-free `volumeMm3(model)` computes
`V(B) + ΣV(A) − ΣV(R)`, conditional on the geometry passing admissibility.

```cpp
const auto& model = translation.element.value();
const auto regenerated = smd_parametric::regenerateParametricElement(model);

// Each entry maps a parameter vector position to the corresponding current
// GEO-03 input. Copy FeatureQualification::reference after GEO-05 translation.
std::vector<smd_parametric::FeatureReference> additions, reductions;
for (const auto& item : translation.additions) additions.push_back(item.reference);
for (const auto& item : translation.reductions) reductions.push_back(item.reference);
const smd_parametric::ElementReferenceInputs references{
    source.solid, candidate, inputs, additions, reductions};
const auto report = smd_parametric::qualifyParametricElement(model, references, regenerated);
```

Qualification rechecks the original and regenerated constituents, their
pairwise admissibility and the original decomposition's reconstruction of
`S`. It compares the supplied geometry with `S` or an independently
assembled idealized reference `Sh`, and with a fresh parameter-only solid
`St`. Each comparison requires empty directed residuals and complete
bounded-face coverage in both directions. The original references and
parameters remain caller-owned.

For conservative qualification, supply current per-reduction D12
authorization in `FeatureInputs`. Qualification checks containment of
`Sh` in `S` and compares whole-element omission with individual omission
solids in both directions, irrespective of subdivision. Shared boundaries are
permitted. Prohibited positive-volume overlap, incomplete correspondence,
inconclusive Booleans and empty or disconnected final results throw
`ElementError`. It exposes the stage, failure category and applicable
constituent references. A successful report contains the achieved fidelity
and its evidence. [GEO-06 technical record](../docs/GEO-06.md)

The Linux evidence applies to the documented specimens and controls. GEO-06
Windows x64/MSVC qualification is reserved for GEO-06-WIN01. Parameter
persistence and type catalogues remain separate work.
[GEO-04 accepted record](../docs/GEO-04.md) · [GEO-05 implementation and verification](../docs/GEO-05.md)
