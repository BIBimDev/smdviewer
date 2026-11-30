# GEO-04 — Parametric rectangular principal body: accepted technical record

## Status, purpose and scope

GEO-04 is technically accepted and integrated into `main` by merge commit
`62a38af6314646a3d22b55f9467a70f2ef0a77c8` on 2026-11-30. It establishes
the first internal parametric engineering family for the validated GEO-03A
principal body B. The original SMD B-rep remains authoritative source evidence;
parameter recovery and regeneration are derived processing. This document
consolidates the architectural contract, accepted implementation, independent
review, executed qualification and outstanding limitations. [PR #24](https://github.com/BIBimDev/smdviewer/pull/24)
accepted the architecture and roadmap; [PR #25](https://github.com/BIBimDev/smdviewer/pull/25)
implemented and integrated GEO-04. [Operational library API](../libparametric/README.md).
The retired working report remains [immutable at the reviewed commit](https://github.com/BIBimDev/smdviewer/blob/dbf52667d847db759df6ced312110576e973c332/libparametric/VERIFICATION.md).

GEO-04 handles only an axis-aligned `RectangularPrism` principal body in raw
source-local millimetres. It consumes the accepted GEO-03A candidate; it does
not recognize an independent arbitrary solid or parameterize additions A[] or
reductions R[]. Its qualification target is B, not the full physical solid S.

## Evidence categories and qualification boundary

| Category | What this record establishes | Source |
| --- | --- | --- |
| Architectural requirement | D01–D10 define the approved GEO-04 boundary and canonical family model. | PR #24 and the accepted governance baseline |
| Implementation choice | P01–P09 identify the reviewed API, dependency structure and test approach. | PR #25 and reviewed commit `dbf52667` |
| Verified behaviour | Specimen and synthetic tests measure B/Bp geometry, reject negative controls and preserve inputs. | Executed Linux and Windows Release runs below |
| Independent review | R01 exposed a false acceptance; R02 corrected evidence provenance. Both were closed after corrective verification. | PR #25 review follow-up |
| Remaining limitation | Unsupported families, features, placements and platforms are not inferred from passing fixtures. | Known limitations below |

The six specimens are accepted qualification examples for this restricted family,
not a specification for arbitrary STRAKON files. The parser and GEO-01/02/03
pipeline validate source geometry before parameter recovery. B is a derived
principal body with source correspondence; Bp is independently regenerated
from recovered numeric parameters; Bt is freshly built during qualification
to check the supplied result against the parameter-defined family. The
remaining A[] and R[] bodies are counted in fixture tests but are not
parametrically interpreted by GEO-04. Neither the extracted B nor a matching
Bp establishes original construction history, nominal product type, mould
sequence or project-global placement.

The principal-body result can feed later engineering modules without making
IFC, reinforcement or either viewer a runtime dependency of the parameter
contract. Later family recognition must establish its own evidence and
numerical policy, and must verify the family-defined shape independently of
mutual reference/result equivalence. This principle follows from R01; it does
not define a GEO-05 algorithm or authorize that milestone.

## Accepted architectural decisions D01–D10

| Decision | Accepted requirement |
| --- | --- |
| D01 | Keep geometric family, constructive role and engineering classification separate. Families can be reused across roles; future nonrectangular families, including corbels with an inclined underside (*Schmiege*), are permitted without being implemented here. |
| D02 | Implement only `RectangularPrism` in GEO-04. |
| D03 | Use a section-centred canonical origin, +Z extrusion and source-aligned identity orientation; retain translation to raw source-local coordinates. |
| D04 | Recover from GEO-03A `PrincipalPrismCandidate`; preserve `ExportBodies`, JSON/BREP and the existing recognition rule. Recognition from independent solids is deferred. |
| D05 | Use strongly typed, dependency-free C++20 parameter values, independent of OCCT, SMD, IFC and presentation technology. |
| D06 | Preserve actual recovered dimensions without nominal rounding. Defer consolidation, catalogue matching and persistent type administration. |
| D07 | Provide an optional independent `libparametric` module with a dependency-free contract and OCCT adapter; preserve existing interfaces and default builds. |
| D08 | Regenerate B from parameters alone and qualify against reference B by validity, placement, volume, empty directed solid residuals and complete bidirectional bounded-face coverage while preserving inputs. R01 established the additional parameter-defined check. |
| D09 | Project-owner-confirmed initial filename tokens `COL` and `ST` identify columns. Keep classification separate from geometry; other names are unclassified and suffixes do not establish feature counts. |
| D10 | Store cross-sectional `bx` and `by` on the type; store length and placement on the instance, with the type held by value. |

## Accepted implementation decisions P01–P09

| Decision | Accepted implementation choice |
| --- | --- |
| P01 | Use namespace `smd_parametric` and strongly typed parameter structures. |
| P02 | Provide separate `smd-parametric` and `smd-parametric-occt` targets. |
| P03 | Build the parameter contract without OCCT. |
| P04 | Expose narrow reusable `verifySolidEquivalence()` and `validatedSolidVolumeMm3()` helpers in `libgeometry`. |
| P05 | Match complete initial basename tokens `COL` or `ST` and `.smd` extension with ASCII case-insensitive matching. |
| P06 | Provide dependency-free validation and analytical area and volume functions. |
| P07 | Use the established `1e-7 mm` absolute linear tolerance for metadata, dimensions and placement. |
| P08 | Test individual parameter mutations and reject different geometry even when volumes and bounds match. |
| P09 | Run the seven-configuration native/WASM regression matrix recorded below. |

## Engineering contract, coordinates and classification

`GeometricFamily`, `ConstructiveRole` and `EngineeringClassification` are
independent scoped enums. GEO-04 implements `RectangularPrism`, provides roles
`Principal`, `Addition` and `Reduction` for the internal contract, and classifies
recognized filenames as `Column`; the latter two roles do not imply implemented
feature interpretation. `RectangularPrismType` owns the actual `bxMm` and
`byMm` values. `RectangularPrismInstance` owns that type by value, `lengthMm`
and `SourceLocalTranslation origin`. No nominal rounding or shared type catalogue
is used. `validate()` rejects zero, negative, nonfinite, overflowed, underflowed
or unrepresentable geometry. `crossSectionAreaMm2()` and `volumeMm3()` compute
`bx × by` and `bx × by × L` from the values.

The canonical domain is `−bx/2 ≤ x ≤ bx/2`, `−by/2 ≤ y ≤ by/2`, `0 ≤ z ≤ L`.
The origin is the centre of the starting XY section; source-local coordinates
are canonical coordinates plus the origin. GEO-04 orientation is identity,
aligned with raw source-local axes and extruded in +Z. Recovery uses the GEO-03A
candidate's `bx`, `by` and `L` without rounding, the XY interval midpoints
(`std::midpoint`) and minimum Z. Recorded STRAKON transformations, element
placement and project/global placement are not applied.

`classifyFilename()` operates on a basename independently of geometry. It
accepts `.smd` and a complete initial stem token `COL` or `ST`, matching ASCII
case-insensitively. The token ends at `_`, `-` or the end of the stem. Other
names, paths, ASCII control characters and portable-filename forbidden
characters return `Unclassified`. The remainder of the name is not interpreted.

## Modules and public interfaces

The optional `smd-parametric` C++20 target contains only the typed contract and
standard-library dependencies. `smd-parametric-occt` requires `smd-parametric`
and `smd-geometry`; the latter uses the native SMD parser, OCCT 8.0.1 exactly
and nlohmann_json for existing persistence. The adapter has no viewer, Qt,
OpenGL, DOM or IFC dependency. The default parser-only and standalone WASM paths
remain independent. `SMD_BUILD_PARAMETRIC` defaults to `OFF`; the root native
build explicitly rejects parametric processing with Emscripten.

Public headers are `libparametric/include/smd_parametric/rectangular_prism.hpp`,
`classification.hpp` and `occt_adapter.hpp`. The first exposes the typed
values plus `validate()`, `crossSectionAreaMm2()` and `volumeMm3()`. The second
exposes `classifyFilename()`. The adapter exposes
`recoverRectangularPrism(const PrincipalPrismCandidate&)`,
`regenerateRectangularPrism(const RectangularPrismInstance&)` and
`qualifyRectangularPrism(parameters, referenceB, suppliedBp)`. Its report
contains B and Bp measured bounds and volumes, analytical volume, signed
volume difference, directed residual counts and both bounded-face coverage
counts. `libgeometry` exposes `verifySolidEquivalence()` and
`validatedSolidVolumeMm3()` as reusable deep-copy validation helpers. The
accepted `ExportBodies` and JSON/BREP interfaces were not changed.

## Recovery, regeneration and geometric qualification

Recovery validates the candidate metadata against its connected physical
solid, including bounds, spans, dimensions and analytical volume. The returned
numeric parameters outlive the candidate. Regeneration constructs an independent
OCCT box from those parameters and validates the resulting connected solid.
Repeated regeneration does not share topology, surfaces or curves with B.

Let B be the GEO-03A reference principal body, Bp the caller-supplied regenerated
body and Bt a freshly constructed body from the parameters alone. Successful
qualification establishes both `B ≡ Bp` and `Bp ≡ Bt`. The second comparison
rejects a mutually equivalent B/Bp pair that violates the parameter-defined
family. Mutual geometric equivalence alone is insufficient for later feature
families too; their detailed GEO-05 implementation remains undecided.

For both comparisons, the GEO-03B verifier validates connected solids on deep
copies, compares volumes, rejects any detected positive-volume directed solid
residual in either direction, and requires complete bounded-face coverage in
both directions. Equivalent split-face representations are accepted: a split
cap passed with seven faces on either supplied operand against six faces on
the other. B and Bp bounds are measured with `BRepBndLib::AddOptimal()` without
triangulation or shape-tolerance inflation. Metadata, dimensions and placement
are checked separately against the parameters.

The approved absolute linear and Boolean tolerances are both `1e-7 mm`; the
absolute volume comparison tolerance is `1 mm³`. The volume tolerance is not
a residual-discard threshold: every detected positive-volume residual fails,
including the tested `0.05 mm³` residuals. Invalid, inconsistent or unsupported
inputs fail explicitly. The API reports stages such as `[parameters]`,
`[candidate-metadata]`, `[regeneration]`, `[qualification]`,
`[parameter-qualification]`, `[placement]`, `[dimensions]` and `[volume]`.

## Development and acceptance history

The accepted architectural baseline was `8156330d240152180751adad5efca77a9fc64a2d`
([PR #24](https://github.com/BIBimDev/smdviewer/pull/24)). The original GEO-04
implementation was `6987c1099bd854e0e38a9b4f7b475be9904e8678`; the
corrected, independently reviewed and qualified head was
`dbf52667d847db759df6ced312110576e973c332`. Normal merge commit
`62a38af6314646a3d22b55f9467a70f2ef0a77c8` has parents
`8156330d240152180751adad5efca77a9fc64a2d` and
`dbf52667d847db759df6ced312110576e973c332`. The merged tree is identical
to the reviewed implementation tree `6c7902329656f92f88abec1db11f441be82085f8`.
Independent supervisory review accepted D01–D10, P01–P09 and AC-01–AC-20;
R01 and R02 were closed. The project owner accepted the added qualification
runtime and waived manual desktop operator verification for this milestone.

On 2026-11-28, the implementation existed as local changes on
`codex/geo-04-parametric-principal-body`; a fresh A–G matrix was executed.
Untracked `.vscode/settings.json` and `docs/GEO-EXPORT-LEDGER.md` retained their
original bytes. The original implementation was committed on 2026-11-30 and
fresh C and D repeats passed at submission. The R01/R02 corrective commit
followed, then fresh C, D and F and targeted reproduction checks. The original
Firefox and Xvfb runs belong to the 2026-11-28 matrix; they were not repeated
during the corrective verification. Windows/x64 verification followed the
reviewed head, and PR #25 was integrated after explicit owner acceptance.

| Reviewed files | Implementation |
| --- | --- |
| Root `CMakeLists.txt` | Opt-in `SMD_BUILD_PARAMETRIC` and Emscripten rejection |
| `libgeometry/CMakeLists.txt` | Shared imported OCCT targets for optional adapter/viewer; exact version checks |
| `libgeometry/include/smd_geometry/boolean_decomposition.hpp` and `src/boolean_decomposition.cpp` | Deep-copy equivalence and connected-volume helpers |
| `libparametric/CMakeLists.txt` | Two static targets and nine GEO-04 CTests, adapter conditional on geometry |
| `libparametric/include/smd_parametric/` and `src/` | Typed contract, classification, shared placement arithmetic and OCCT adapter |
| `libparametric/tests/` | Contract, fixture, mutation, negative-control and preservation tests |
| `libparametric/README.md` and historical `VERIFICATION.md` | Operational API and original verification evidence |

## 2026-11-28 build and test results

| Tool or platform | Actual version |
| --- | --- |
| System | Kubuntu 26.04.1 LTS x86-64, Linux 7.0.0-44-generic, glibc 2.43 |
| Native compiler | GCC 15.2.0-16ubuntu1, C++20, Release, extensions off for GEO-04 |
| Build and test | CMake/CTest 4.2.3, Ninja 1.13.2, Python 3.14.4, Git 2.53.0 |
| Kernel | Shared OCCT 8.0.1 exactly, Release, empty development suffix, visualization enabled, TBB off, source `b8f597c677811d1f9f4d8a97f5ae2825c0353a42` |
| Optional native dependencies | Qt 6.10.2, nlohmann/json 3.11.3 |
| Desktop smoke | Xvfb and Qt xcb, Mesa 26.0.8 llvmpipe, LLVM 21.1.8, OpenGL 4.5 |
| WASM and browser | Emscripten 4.0.20 `6913738ec5371a88c4af5a80db0ab42bad3de681`, SDK Node 24.19.0, test Node 22.22.1, npm 9.2.0, Vite 7.3.7, Firefox 161.0, geckodriver 0.37.1 |

| Configuration | Parametric | Geometry | Visualiser | Starting baseline | GEO-04 working tree |
| --- | --- | --- | --- | --- | --- |
| A · default parser | OFF | OFF | OFF | 2/2 CTests | 2/2 CTests |
| B · headless geometry | OFF | ON | OFF | 21/21 CTests | 21/21 CTests |
| C · dependency-free parametric | ON | OFF | OFF | — | 3/3 CTests |
| D · headless parametric | ON | ON | OFF | — | 30/30 CTests |
| E · native viewer | OFF | ON | ON | 24/24 CTests | 24/24 CTests |
| F · combined viewer and parametric | ON | ON | ON | — | 33/33 CTests |
| G · WASM | OFF | OFF | OFF | SDK build, 105 WASM checks and 2 build guards passed | Both WASM builds, 105 WASM checks, 2 build guards, Vite production build and both Firefox harness runs passed |

The six native GEO-04 configurations A–F passed 113/113 CTest executions
across the original matrix. Fresh corrective C/D/F repeats confirmed the
corrected implementation and are not added to that aggregate. Many named
tests appear in multiple configurations, so 113 is not a unique test-case count.

All native CTests ran with `DISPLAY` and `WAYLAND_DISPLAY` unset.
Package-debug output, caches and compile databases for A and C show zero
OCCT, Qt or nlohmann/json discovery or include paths. In C, Ninja's
dependency listing for `libparametric/` objects contains no SMD, OCCT, Qt or
JSON headers. The `smd-parametric-tests` link line contains only its test
object and `libsmd-parametric.a`, and `ldd` reports standard runtime libraries.
In D, `ldd` reports OCCT modeling toolkits and standard runtime libraries
with no Qt, OpenGL or OCCT visualization dependency.
Release compilation completed without project compiler warnings.

In G, the generated standalone `smd-parser.mjs`, `smd-parser.wasm` and
manifest are byte-identical to their baseline counterparts. The root
Emscripten entry point produces byte-identical JS and WASM with parametric
disabled and rejects parametric enabled with the specific GEO-04 diagnostic.
Root package tracing and cache inspection show zero geometry, viewer or JSON
package discovery. Firefox passed both local development and `/smd-test/`
production-preview runs of the existing browser harness.

At Qt scale 2, the baseline, E and F passed the full automated Xvfb render
and export UI suites. Each run used a private temp directory to keep the
test's fixed screenshot names isolated. Earlier scale-1 testing reproduced
the documented llvmpipe origin-arrow pixel assertion. The production web build completed
with Vite's bundle-size warning for the 555.84 kB JavaScript chunk.
[GEO-Export viewer limitations](GEO-EXPORT.md#10-known-limitations)

## Specimen results

Both D and F ran the parser, faces, shell, physical solid S and GEO-03A
candidate stages before recovery, independent regeneration and qualification.
Each CTest also ran GEO-03 Boolean decomposition and checked the expected
addition and reduction counts. All six specimens classify as **Column** in
engineering terms and **RectangularPrism** for the principal body.

The table uses raw source-local millimetres and `max_digits10` for recovered
values. The independently measured B and Bp bounds were identical at the
reported precision, so both sets of bounds appear in the same column.

| Specimen | bx, by, L | Canonical origin | Measured B and Bp bounds (min → max) | A/R |
| --- | --- | --- | --- | --- |
| `COL_PLAIN.smd` | 750, 650, 6000 | (-375, -325, 0) | (-750, -650, 0) → (0, 0, 6000) | 0/0 |
| `COL_SINGLE-POCKET.smd` | 750, 650, 6000 | (0, 0, -1000) | (-375, -325, -1000) → (375, 325, 5000) | 0/1 |
| `COL_PLAIN_SINGLE-CORBEL.smd` | 500, 600, 12289.999999501579 | (0, 0, -2649.9999995015792) | (-250, -300, -2649.9999995015792) → (250, 300, 9640) | 1/0 |
| `COL_PLAIN_HALF-CORBEL.smd` | 500, 500, 12709.999999501579 | (0, 0, -2649.9999995015792) | (-250, -250, -2649.9999995015792) → (250, 250, 10060) | 1/0 |
| `COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd` | 500, 500, 12649.999999501579 | (0, 0, -2649.9999995015792) | (-250, -250, -2649.9999995015792) → (250, 250, 10000) | 1/1 |
| `COL_SINGLE-POCKET_DOUBLE-CORBEL.smd` | 500, 500, 11535 | (0, 0, -1300) | (-250, -250, -1300) → (250, 250, 10235) | 2/1 |

| Specimen | Analytical, B, Bp volumes (mm³) | Bp − B (mm³) | Residual counts B∖Bp / Bp∖B | B / Bp face coverage | Preservation | Result |
| --- | --- | ---: | --- | --- | --- | --- |
| `COL_PLAIN.smd` | 2925000000, 2925000000, 2925000000 | 0 | 0 / 0 | 6/6 / 6/6 | PASS | PASS |
| `COL_SINGLE-POCKET.smd` | 2925000000, 2925000000, 2925000000 | 0 | 0 / 0 | 6/6 / 6/6 | PASS | PASS |
| `COL_PLAIN_SINGLE-CORBEL.smd` | 3686999999.8504734, 3686999999.8504734, 3686999999.8504734 | 0 | 0 / 0 | 6/6 / 6/6 | PASS | PASS |
| `COL_PLAIN_HALF-CORBEL.smd` | 3177499999.8753948, 3177499999.8753939, 3177499999.8753939 | 0 | 0 / 0 | 6/6 / 6/6 | PASS | PASS |
| `COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd` | 3162499999.8753948, 3162499999.8753943, 3162499999.8753943 | 0 | 0 / 0 | 6/6 / 6/6 | PASS | PASS |
| `COL_SINGLE-POCKET_DOUBLE-CORBEL.smd` | 2883750000, 2883750000, 2883750000 | 0 | 0 / 0 | 6/6 / 6/6 | PASS | PASS |

## Synthetic and preservation evidence

- `parametric-contract` passed non-square and non-nominal inputs, analytical
  quantities, signed translations, by-value types and classification. It
  rejected zero, negative and non-finite values, numerical overflow and
  underflow, and collapsed or unrepresentable extents.
- `parametric-geometry-independence` recovered a `7.3 × 4.75 × 13.625 mm`
  prism with canonical origin `(-9.2, 4.25, -7.25)` before the original
  candidate went out of scope. It independently changed `bx`, `by`, `L` and
  the three origin coordinates. Each case met separate numerical expectations
  for placement, dimensions, area, analytical volume, measured bounds and
  measured volume. Each failed equivalence against an independently retained
  reference of the original geometry. Repeated regeneration shared zero
  topology, surfaces or curves. A split-cap reference passed full directed
  coverage with 7/7 and 6/6 faces.
- `parametric-geometry-negative-controls` rejected null and invalid bodies,
  disconnected material, non-increasing and non-finite metadata, incorrect
  bounds and dimensions, a numerically inconsistent midpoint, and an OCCT
  box width below the kernel support limit. It distinguished volume,
  placement and dimension errors. The general verifier independently
  rejected two valid, differently notched solids. Each had volume `992 mm³`
  and bounds `(0, 0, 0) → (20, 10, 5)`. Independent OCCT cuts confirmed
  `0.05 mm³` of residual material in each direction for the `0.001 mm` X
  translation. The displacement exceeded the linear Boolean tolerance. The
  general verifier rejected both residuals.
- Each specimen test compared parsed source records with numeric snapshots,
  source-to-kernel correspondence, candidate metadata, parameter values
  and before/after BREP snapshots of S, B and Bp. The OCCT snapshots include
  shape and geometric identity, location transforms, orientations, exact
  tolerances and serialized geometry. The synthetic checks exercised a
  nonidentity stored reference location and triangulations with normals in
  successful recovery and qualification, and checked operand preservation
  after deliberate rejection. Fixture bytes were verified against the accepted
  baseline.

## Historical Linux reproduction commands

The commands below reproduce the original 2026-11-28 and corrective verification
procedures in the documented Linux environment. Run them from a checkout of
`dbf52667d847db759df6ced312110576e973c332` to reproduce the accepted
implementation; the baseline archive remains pinned to
`8156330d240152180751adad5efca77a9fc64a2d`. The original submitted
implementation is `6987c1099bd854e0e38a9b4f7b475be9904e8678`. The JSON
dependency is provisioned locally from the same Ubuntu package used in those runs.
The commands preserve their historical variable names and paths.

```bash
git fetch origin main
baseline_sha=8156330d240152180751adad5efca77a9fc64a2d
git rev-parse "$baseline_sha" origin/main HEAD
git status --porcelain=v1 --untracked-files=all

repo=$PWD
task=$(mktemp -d /tmp/smd-geo04-review.XXXXXX)
(set -o pipefail && mkdir "$task/baseline" && git archive "$baseline_sha" | tar -x -C "$task/baseline")
(cd "$task" && apt download nlohmann-json3-dev=3.12.0.really.3.12.0.really.3.11.3-3build1)
(cd "$task" && sha256sum -c <(printf '%s  %s\n' \
    d074e6107bef659ccfa169cb1d9e2e0daa9bcecfea84ce13c45812ff9cd58e9d \
    nlohmann-json3-dev_*_all.deb))
dpkg-deb -x "$task"/nlohmann-json3-dev_*_all.deb "$task/json"
occt=/home/dhu/.local/opt/occt-8.0.1-visual
json="$task/json/usr/share/cmake/nlohmann_json"

run_native() (
    local name=$1 source=$2 parametric=$3 geometry=$4 viewer=$5 jobs=$6
    local package_args=() parametric_args=()
    if [[ $geometry == ON ]]; then
        export LD_LIBRARY_PATH="$occt/lib"
        package_args=(-DOpenCASCADE_DIR="$occt/lib/cmake/opencascade" -Dnlohmann_json_DIR="$json")
    fi
    if [[ $name != baseline-* ]]; then
        parametric_args=(-DSMD_BUILD_PARAMETRIC="$parametric")
    fi
    cmake -S "$source" -B "$task/$name" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        "${parametric_args[@]}" -DSMD_BUILD_GEOMETRY="$geometry" \
        -DSMD_BUILD_GEO_VISUALISER="$viewer" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        --debug-find-pkg=OpenCASCADE,Qt6,nlohmann_json "${package_args[@]}" &&
    cmake --build "$task/$name" --parallel "$jobs" &&
    env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir "$task/$name" --output-on-failure
)

run_native baseline-A "$task/baseline" OFF OFF OFF 4
run_native baseline-B "$task/baseline" OFF ON OFF 5
run_native baseline-E "$task/baseline" OFF ON ON 6
run_native A "$repo" OFF OFF OFF 4
run_native B "$repo" OFF ON OFF 6
run_native C "$repo" ON OFF OFF 4
run_native D "$repo" ON ON OFF 6
run_native E "$repo" OFF ON ON 6
run_native F "$repo" ON ON ON 6

ninja -C "$task/C" -t commands smd-parametric-tests
ninja -C "$task/C" -t deps
ldd "$task/A/libsmd/smd-extract"
ldd "$task/C/libsmd/smd-extract"
ldd "$task/C/libparametric/smd-parametric-tests"
LD_LIBRARY_PATH="$occt/lib" ldd "$task/D/libparametric/smd-parametric-geometry-tests"
rg 'COL_.*inputs preserved' "$task"/{D,F}/Testing/Temporary/LastTest.log
diff -qr "$task/baseline/public/samples" "$repo/public/samples"
git diff --check
```

Desktop smoke commands, after exporting `LD_LIBRARY_PATH="$occt/lib"`.

```bash
run_viewer_smoke() {
    mkdir -p "$task/$1.viewer-tmp"
    env -u WAYLAND_DISPLAY TMPDIR="$task/$1.viewer-tmp" LP_NUM_THREADS=4 \
        QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=2 LIBGL_ALWAYS_SOFTWARE=1 \
        xvfb-run -a --server-num="$3" -s '-screen 0 2560x2000x24' bash -e -c '
        glxinfo -B
        "$1/geo-visualiser/smd-inspector-tests" "$2" --export "$1/libgeometry/smd-export-qualification-tests"
        "$1/geo-visualiser/smd-inspector-tests" "$2" --render
    ' _ "$task/$1" "$2"
}
run_viewer_smoke baseline-E "$task/baseline/public/samples" 115
run_viewer_smoke E "$repo/public/samples" 116
run_viewer_smoke F "$repo/public/samples" 117
```

For WASM, both source copies start from the accepted baseline archive. Overlay
the current root `CMakeLists.txt` in the implementation copy. It is the GEO-04
change exercised by the root WASM build and the parametric-enabled guard. The
standalone WASM sources, scripts and fixtures come from the unchanged baseline.
Use the variables from the native commands. Provision the locked dependencies
with `npm ci` in the repository root if `node_modules` is absent. Each WASM copy
gets its own dependencies and generated assets, including Vite's cache.

```bash
mkdir "$task/baseline-wasm" "$task/wasm"
(set -o pipefail && git archive "$baseline_sha" | tar -x -C "$task/baseline-wasm")
(set -o pipefail && git archive "$baseline_sha" | tar -x -C "$task/wasm")
cp "$repo/CMakeLists.txt" "$task/wasm/"
cp -a --reflink=auto "$repo/node_modules" "$task/baseline-wasm/node_modules"
cp -a --reflink=auto "$repo/node_modules" "$task/wasm/node_modules"
source /home/dhu/Tools/emsdk/emsdk_env.sh
export EM_CACHE="$task/emscripten-cache"
emcc --version
cd "$task/baseline-wasm"
npm run build:wasm
npm run test:wasm -- "$task/baseline-A/libsmd/smd-extract"
npm run test:wasm-build
cd "$task/wasm"
npm run build:wasm
emcmake cmake -S . -B build/root-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DSMD_BUILD_PARAMETRIC=OFF -DSMD_BUILD_GEOMETRY=OFF -DSMD_BUILD_GEO_VISUALISER=OFF \
    --debug-find-pkg=OpenCASCADE,Qt6,nlohmann_json
cmake --build build/root-wasm --target smd-wasm --parallel 3
# Require a nonzero exit and the GEO-04 native-toolchain diagnostic.
if emcmake cmake -S . -B build/reject-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DSMD_BUILD_PARAMETRIC=ON > "$task/reject-wasm.log" 2>&1; then
    printf '%s\n' 'Parametric-enabled Emscripten configure unexpectedly passed' >&2
    exit 1
fi
rg -F 'GEO-04 requires a native toolchain' "$task/reject-wasm.log"
for asset in smd-parser.mjs smd-parser.wasm; do
    cmp "$task/baseline-wasm/public/wasm/$asset" "public/wasm/$asset"
    cmp "public/wasm/$asset" "build/root-wasm/libsmd/$asset"
done
cmp "$task/baseline-wasm/public/wasm/build.json" public/wasm/build.json
npm run test:wasm -- "$task/A/libsmd/smd-extract"
npm run test:wasm-build
npm run build -- --base=/smd-test/
cd "$repo"
```

Start each server command in a separate terminal with `$task/wasm` as its
working directory. Run the Firefox harness in the original shell, where
`repo` and `task` are set. The original fixture paths were visible to Firefox Snap.

```bash
geckodriver --host 127.0.0.1 --port 4445 --log warn
node node_modules/vite/bin/vite.js --host 127.0.0.1 --port 5174 --strictPort
node node_modules/vite/bin/vite.js preview --host 127.0.0.1 --port 4174 --strictPort --base=/smd-test/

cd "$repo"
mkdir -p "$task/firefox/dev" "$task/firefox/preview"
python3 tests/firefox-wasm.py --url http://127.0.0.1:5174/ \
    --extract "$task/A/libsmd/smd-extract" --screenshots "$task/firefox/dev"
python3 tests/firefox-wasm.py --url http://127.0.0.1:4174/smd-test/ \
    --extract "$task/A/libsmd/smd-extract" --screenshots "$task/firefox/preview"
```

## Accepted AC-01 through AC-20

Independent review and project-owner technical acceptance confirmed all twenty
criteria using the evidence summarized below. These are historical executed
checks, not tests rerun by this documentation-only closure.

| Criterion | Assessment | Evidence |
| --- | --- | --- |
| AC-01 | PASS | C++20 contract builds and tests without third-party headers or libraries in C. |
| AC-02 | PASS | Three independent scoped enum types and separate filename function. |
| AC-03 | PASS | Type owns `bx` and `by`. Instance owns its type value, length and origin. Value tests pass. |
| AC-04 | PASS | Recovery consumes `PrincipalPrismCandidate`. All six cases run GEO-03A in the existing pipeline. |
| AC-05 | PASS | Specimen tests compare recovered dimensions exactly with candidate values. Non-nominal synthetic dimensions pass. |
| AC-06 | PASS | XY midpoint, minimum Z and translated canonical extents pass specimen and independent synthetic checks. |
| AC-07 | PASS | Parameters survive candidate destruction. Regeneration builds fresh topology and surfaces. |
| AC-08 | PASS | Six individually named qualification CTests pass in D and F. |
| AC-09 | PASS | Contract, independence, split-face and negative controls pass. |
| AC-10 | PASS | Both residual counts are zero for every positive qualification. |
| AC-11 | PASS | Every bounded face is covered in both directions, including the 7-face versus 6-face synthetic check. |
| AC-12 | PASS | Analytical and measured volumes comply with the `1 mm³` policy. Direct cuts verify rejection of `0.05 mm³` residuals. |
| AC-13 | PASS | Each of the six individual parameter mutations controls the expected measured geometry. |
| AC-14 | PASS | Source snapshots, correspondence, BREP data, tolerances, locations, triangulations and parameter values passed preservation checks. |
| AC-15 | PASS | Approved tokens and extension, mixed ASCII case and malformed inputs were exercised. |
| AC-16 | PASS | A–G build matrix, dependency inspection and explicit Emscripten rejection. |
| AC-17 | PASS | Baseline and implementation CTest counts, WASM regression suites, browser harness and viewer regressions under the documented setup. |
| AC-18 | PASS | Native CTests retain prior coverage of public geometry, parser and JSON/BREP contracts. |
| AC-19 | PASS | Public usage, specimen metrics, tested configurations, commands and limitations are recorded here and in the README. |
| AC-20 | PASS | Scope is limited to the GEO-04 family, adapter, shared validation and verification entry points, tests and documentation. |

## PR #25 review follow-up

On 2026-11-30, the local task branch and the open PR head were verified at
`6987c1099bd854e0e38a9b4f7b475be9904e8678` before applying the local fixes.

### R01 parameter-defined qualification

The negative control cut a 0.5 mm cube from the same upper edge of each of
two independently constructed `20 × 10 × 5 mm` prisms with canonical origin
`(10, 5, 0)`. Both notched solids passed connected-solid validation, retained
bounds `(0, 0, 0) → (20, 10, 5)` and measured `999.875 mm³`. Independent cuts
measured `0.125 mm³` of missing material for each. The two notched solids
passed mutual equivalence and each failed equivalence against an independently
constructed full prism. With the new test compiled against the reviewed
production source, `qualifyRectangularPrism()` accepted the pair. CTest
exited 8 because the expected rejection did not occur.

Qualification now retains the B–Bp equivalence and measurement checks, then
constructs Bt from the parameters and compares Bp with Bt using the existing
GEO-03B verifier. The new control fails geometrically at
`[parameter-qualification]` with the underlying `[verify-residuals]` diagnostic.
Before-and-after snapshots of both solids and the parameter values matched on
rejection. A split cap passed with seven bounded faces on either supplied
operand. The public qualification result continues to describe B and Bp.

To reproduce the original failure, use the package paths and variables from
the native commands above. Copy just the new test source over the reviewed
archive so the production code under test comes from the reviewed commit.

```bash
mkdir "$task/reviewed"
(set -o pipefail && git archive 6987c1099bd854e0e38a9b4f7b475be9904e8678 | tar -x -C "$task/reviewed")
cp "$repo/libparametric/tests/parametric_geometry_tests.cpp" "$task/reviewed/libparametric/tests/"
export LD_LIBRARY_PATH="$occt/lib"
cmake -S "$task/reviewed" -B "$task/repro" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DSMD_BUILD_PARAMETRIC=ON -DSMD_BUILD_GEOMETRY=ON -DSMD_BUILD_GEO_VISUALISER=OFF \
    -DOpenCASCADE_DIR="$occt/lib/cmake/opencascade" -Dnlohmann_json_DIR="$json"
cmake --build "$task/repro" --target smd-parametric-geometry-tests --parallel 6
env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir "$task/repro" \
    -R '^parametric-geometry-negative-controls$' --output-on-failure
```

### R02 reproduction record

The initial working report mixed historical and later verification context.
The correction pinned the architectural baseline to
`8156330d240152180751adad5efca77a9fc64a2d`, separated the original
2026-11-28 A–G matrix from the 2026-11-30 corrective C/D/F runs, and reran
the pinned parser and WASM build/guard commands. The original Firefox and Xvfb
results remain historical and were not claimed as newly executed.

### Fresh verification of the local fixes

Use a new `task` directory and run the native setup through the definition of
`run_native`. These Release configurations used GCC 15.2 and OCCT 8.0.1 and
ran their full CTest suites with display variables unset.

```bash
run_native C "$repo" ON OFF OFF 3
run_native D "$repo" ON ON OFF 4
run_native F "$repo" ON ON ON 4
rg 'COL_.*inputs preserved|parameter-qualification|split cap' "$task"/{D,F}/Testing/Temporary/LastTest.log
```

C passed 3/3, D passed 30/30 and F passed 33/33. D and F both passed the six
specimen qualifications, the parameter-independence and preservation checks,
the established negative controls and the new notch test. Every specimen
retained matching B and Bp bounds and volumes, zero directed solid residuals,
6/6 bounded faces covered in both directions and the original A/R counts.
The specimen records from D and F were identical. All 15 tracked fixture files
matched the accepted baseline and reviewed Git blobs byte for byte.

The pinned reproduction commands also passed the baseline and implementation
A builds (2/2 CTests each), both standalone WASM builds, the root WASM build
and the parametric-enabled rejection. The recorded byte comparisons, both
105-check WASM runs, both two-check build guard runs and the Vite production
build passed. Vite repeated the 555.84 kB chunk warning. The Firefox and Xvfb
results above are from the original 2026-11-28 verification.

### Qualification runtime

A temporary Release harness linked the reviewed and corrected configuration
D libraries into separate executables. It prepared B, Bp and parameters for
each of the six specimens before timing only `qualifyRectangularPrism()`.
For each version it ran four process batches with two warm-up calls and
20 timed calls per specimen per batch, alternating the order of the two
versions across batch pairs. The 480 timed calls per version gave pooled
medians of 19.944 ms before and 42.166 ms after the fix. The additional
check cost 22.222 ms per call at the pooled median (+111.4%). The increase
in individual specimen medians ranged from 21.066 to 23.282 ms. The project
owner accepted this computational cost; no optimization requirement was added.

## Windows/x64 MSVC qualification — 2026-11-30

This evidence was [recorded on PR #25](https://github.com/BIBimDev/smdviewer/pull/25#issuecomment-7271572949).

Tested reviewed head `dbf52667d847db759df6ced312110576e973c332` in the clean, detached `C:\smdviewer-geo04-verify` worktree. No tracked source files were modified.

Environment: Windows 11 Pro 26H2 (build 26300.9974), x64, Intel Core i9-11900K; Visual Studio 2022 Community 17.14.45, MSVC 19.44.35230.0 HostX64/x64, C++20, Release `/MD`; CMake 4.4.4, Visual Studio 17 2022 x64 generator, MSBuild 17.14.60; Python 3.14.6; OCCT 8.0.1 exactly, shared Release x64; nlohmann_json 3.11.2. The OCCT installation was `C:\smdviewer\build\geo-visualiser-deps\occt-install`; JSON headers were `C:\Source\Repos\Beam\json\include`.

| Fresh Release configuration | CTests |
| --- | ---: |
| A — parser only | 2/2 |
| B — headless geometry | 21/21 |
| C — dependency-free parametric | 3/3 |
| D — headless parametric | 30/30 |
| **Aggregate** | **56/56** |

Focused verbose GEO-04 repeat: **9/9**. All six accepted STRAKON specimens passed. Each had identical measured B and Bp bounds, zero Bp−B volume difference, zero directed residual solids in both directions, complete bounded-face coverage (6/6 each way), and preserved inputs. Dimensions and bounds below are raw source-local mm; volumes are mm³, reported at the test's `max_digits10` precision.

| Specimen | bx, by, L | Origin | Measured B and Bp bounds (min → max) | Analytical / B / Bp volume |
| --- | --- | --- | --- | --- |
| `COL_PLAIN.smd` | 750, 650, 6000 | (−375, −325, 0) | (−750, −650, 0) → (0, 0, 6000) | 2925000000 / 2925000000 / 2925000000 |
| `COL_SINGLE-POCKET.smd` | 750, 650, 6000 | (0, 0, −1000) | (−375, −325, −1000) → (375, 325, 5000) | 2925000000 / 2925000000 / 2925000000 |
| `COL_PLAIN_SINGLE-CORBEL.smd` | 500, 600, 12289.999999501579 | (0, 0, −2649.9999995015792) | (−250, −300, −2649.9999995015792) → (250, 300, 9640) | 3686999999.8504734 / 3686999999.8504734 / 3686999999.8504734 |
| `COL_PLAIN_HALF-CORBEL.smd` | 500, 500, 12709.999999501579 | (0, 0, −2649.9999995015792) | (−250, −250, −2649.9999995015792) → (250, 250, 10060) | 3177499999.8753948 / 3177499999.8753939 / 3177499999.8753939 |
| `COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd` | 500, 500, 12649.999999501579 | (0, 0, −2649.9999995015792) | (−250, −250, −2649.9999995015792) → (250, 250, 10000) | 3162499999.8753948 / 3162499999.8753943 / 3162499999.8753943 |
| `COL_SINGLE-POCKET_DOUBLE-CORBEL.smd` | 500, 500, 11535 | (0, 0, −1300) | (−250, −250, −1300) → (250, 250, 10235) | 2883750000 / 2883750000 / 2883750000 |

The focused tests passed contract validation; six independent parameter mutations; independent geometry ownership; equal-volume/equal-bounds negative controls; rejection of 0.05 mm³ residuals in each direction; R01 rejection of matching 0.125 mm³ notches; split-face equivalence in both operand arrangements; and input-preservation checks. The approved 1e-7 mm linear/Boolean tolerance and 1 mm³ absolute volume comparison were unchanged; positive residuals below 1 mm³ were rejected.

A and C showed zero OCCT, Qt, or nlohmann_json discovery/cache entries. The C contract test executable linked only standard Windows/MSVC runtime DLLs. D used OCCT modeling DLLs and no Qt/OpenGL DLL. The four project builds had no compiler or linker warnings.

The first B/D configure attempts encountered an incomplete OCCT build-tree package and an old JSON package referencing a deleted `D:` path. Successful runs selected the existing OCCT *install* package and generated a temporary CMake package configuration from the existing JSON 3.11.2 headers. No dependency was installed system-wide and no repository source changed.

Exact successful PowerShell reproduction commands (fresh directories outside the tracked tree):

```powershell
$root = 'C:\TEMP\smd-geo04-msvc-verify-20261130'
$src = 'C:\smdviewer-geo04-verify'
$occt = 'C:\smdviewer\build\geo-visualiser-deps\occt-install\cmake'
cmake -S 'C:\Source\Repos\Beam\json' -B "$root\json-package" -G 'Visual Studio 17 2022' -A x64 '-DJSON_BuildTests=OFF' '-DCMAKE_POLICY_VERSION_MINIMUM=3.5'
cmake -S $src -B "$root\A" -G 'Visual Studio 17 2022' -A x64 -DSMD_BUILD_PARAMETRIC=OFF -DSMD_BUILD_GEOMETRY=OFF -DSMD_BUILD_GEO_VISUALISER=OFF -DCMAKE_FIND_DEBUG_MODE=ON
cmake -S $src -B "$root\B" -G 'Visual Studio 17 2022' -A x64 -DSMD_BUILD_PARAMETRIC=OFF -DSMD_BUILD_GEOMETRY=ON -DSMD_BUILD_GEO_VISUALISER=OFF "-DOpenCASCADE_DIR=$occt" "-Dnlohmann_json_DIR=$root\json-package"
cmake -S $src -B "$root\C" -G 'Visual Studio 17 2022' -A x64 -DSMD_BUILD_PARAMETRIC=ON -DSMD_BUILD_GEOMETRY=OFF -DSMD_BUILD_GEO_VISUALISER=OFF -DCMAKE_FIND_DEBUG_MODE=ON
cmake -S $src -B "$root\D" -G 'Visual Studio 17 2022' -A x64 -DSMD_BUILD_PARAMETRIC=ON -DSMD_BUILD_GEOMETRY=ON -DSMD_BUILD_GEO_VISUALISER=OFF "-DOpenCASCADE_DIR=$occt" "-Dnlohmann_json_DIR=$root\json-package"
cmake --build "$root\A" --config Release --parallel 8
cmake --build "$root\B" --config Release --parallel 8
cmake --build "$root\C" --config Release --parallel 8
cmake --build "$root\D" --config Release --parallel 8
ctest --test-dir "$root\A" -C Release --output-on-failure
$env:PATH = "C:\smdviewer\build\geo-visualiser-deps\occt-install\win64\vc14\bin;$env:PATH"
ctest --test-dir "$root\B" -C Release --output-on-failure
ctest --test-dir "$root\C" -C Release --output-on-failure
ctest --test-dir "$root\D" -C Release --output-on-failure
ctest --test-dir "$root\D" -C Release -R '^parametric-' -V --output-on-failure
```

Unverified in this Windows run: Windows/ARM64, Windows viewer, manual desktop operator check (waived for GEO-04). Linux viewer and WASM acceptance come from the independent supervisory review, not this workstation run.

## Known limitations and deferred work

- `RectangularPrism` is the sole implemented geometric family; the principal
  body B is the only parametrically interpreted constructive constituent.
- GEO-04 requires source-local identity orientation and +Z extrusion. Arbitrary
  orientation recognition, independently supplied solid recognition and general
  STRAKON geometry support are not established.
- Parametric interpretation of A[] and R[], haunched corbels and tapered
  pockets, and complete parametric reconstruction of S are deferred.
- Nominal rounding, type consolidation, persistent family/type administration
  and parametric persistence are not implemented. IFC generation, Revit
  integration and reinforcement remain outside GEO-04.
- Windows/ARM64 and Windows viewer builds are unverified for GEO-04. Manual
  desktop operator verification was explicitly waived for this milestone.
- Preceding milestones retain their own outstanding checks. In particular,
  this GEO-04 Windows run does not close the separate GEO-Export Windows viewer
  or physical-console requirements; see [GEO-Export limitations](GEO-EXPORT.md#10-known-limitations).

GEO-05 is the next planned milestone. Its requirements, family definitions,
feature recognition, placements, numerical policy and acceptance criteria
require separate agreement. This record does not authorize GEO-05 work.
