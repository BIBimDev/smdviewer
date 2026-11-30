# GEO-04 — RectangularPrism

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

## Qualification scope

Use the accepted GEO-03A pipeline and its principal body B. The implementation
covers one geometric family, identity orientation and the six specimens in the
accepted record. Feature inference, parameter persistence and type
catalogues are deferred. GEO-04 has passed supplementary Windows/x64 MSVC
qualification as well as the accepted Linux native, viewer and WASM checks.
Windows/ARM64 and Windows viewer builds remain unverified for GEO-04; manual
desktop operator verification was waived. See the permanent technical and
acceptance record, including exact specimen measurements and reproduction
commands: [GEO-04 accepted record](../docs/GEO-04.md).
