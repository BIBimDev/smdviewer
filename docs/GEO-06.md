# GEO-06 — Complete parametric regeneration

Primary Linux implementation and qualification on 2026-12-05. The development
branch is `codex/geo-06-complete-regeneration`. The agreed starting commit was
`523e9d215bbc85f9ad3770fe7a2a8cc10f411695`, with tree
`5bbfaab865088f0b99a0de440d99cd946274e2e6`. GitHub reported live `main`
identical to the expected commit. The original checkout had a clean tracked
tree and two existing untracked entries, `.vscode/settings.json` and
`docs/GEO-EXPORT-LEDGER.md`. The sandbox mounted its Git metadata read-only,
so development used a clean independent checkout. [Integration baseline](https://github.com/BIBimDev/smdviewer/commit/523e9d215bbc85f9ad3770fe7a2a8cc10f411695)

The owner accepted D01–D15 on 2026-12-05. This record is for independent
supervisory source review and supplementary Windows qualification. Integration
and milestone closure require separate authorization.

## Accepted architecture

| Decision | Requirement |
| --- | --- |
| D01 | Consume the existing dependency-free `ParametricElement`. |
| D02 | Regenerate the complete physical geometry from parameters alone. |
| D03 | Subtract all reductions, then add all additions, in deterministic order. |
| D04 | Keep regeneration separate from reference-based qualification. |
| D05 | Require complete geometric equivalence of exact `Sp` and `S`. |
| D06 | Independently compare supplied `Sp` with fresh parameter-only `St`. |
| D07 | Build `Sh` from original `B`, original additions and exact reductions, and independently measured authorized envelopes. |
| D08 | Require `Sp ≡ Sh` and `Sh ⊆ S` for conservative elements. |
| D09 | Verify all constituent correspondence and current individual D12 authorization. Collection admissibility applies in every case. |
| D10 | Prohibit positive-volume overlap of partial bodies, addition penetration of the principal and reductions outside the principal. |
| D11 | Require one valid connected final solid. Permit valid multi-solid intermediate and omission material. |
| D12 | Preserve the accepted numerical policy and caller-owned inputs. Verify analytical and measured complete volumes and independently account for the disjoint individual omissions. |
| D13 | Reuse native Boolean and adapter infrastructure with the existing dependencies. |
| D14 | Withhold qualification when a mandatory check fails or is inconclusive. |
| D15 | Keep additional families, GEO-IFC and REINF outside GEO-06. |

The GEO-05 envelope-overlap diagnostics remain predecessor evidence. The
accepted GEO-06 D10 policy rejects those overlaps, including envelope–exact
overlap, regardless of D12 authorization. The original SMD B-rep remains the
authoritative evidence. [GEO-05 accepted contract](GEO-05.md)

## Interfaces and implementation

- `smd_parametric::volumeMm3(const ParametricElement&)` in
  `features.hpp` uses the existing constituent volume functions and checks
  finite representable placements and addition fidelity. It returns
  `V(Bp) + ΣV(Ap) − ΣV(Rp)` in mm³, conditional on geometric admissibility.
- `regenerateParametricElement(const ParametricElement&)` in
  `element_adapter.hpp` builds fresh constituents with the GEO-04/05
  regenerators. It checks pairwise admissibility and applies each cut, then
  each fuse. Each role is ordered by unrounded geometric bounds
  `(minZ,minY,minX,maxZ,maxY,maxX)` in the common axes. A valid empty
  or multi-solid intermediate can advance to the next operation. The final
  result must contain exactly one valid connected solid and independently
  agree with the analytical volume.
- `qualifyParametricElement(element, references, regenerated)` takes the
  original `S`, GEO-03A candidate, GEO-03B feature collections, D12
  authorization indices and one `FeatureReference` per parameter entry.
  It checks each role mapping as a bijection and qualifies the principal and
  every paired constituent with the existing GEO-04/05 adapters. A reference
  index identifies its position in the current original role collection.
  Internal ordering leaves those indices and caller vectors intact.
- Qualification independently checks the original and regenerated collections
  for admissibility. The original `B/A/R` assembly must reconstruct `S`.
  Exact qualification compares supplied `Sp` with `S` and fresh `St`.
  Conservative qualification reuses the independently measured and validated
  GEO-05 envelopes as `Hi` for authorized reductions and the unchanged
  originals as `Hi` for exact reductions. It checks admissibility of
  `B/A/H`, constructs `Sh`, verifies `Sh ⊆ S`, and compares supplied
  `Sp` with both `Sh` and `St`.
- The conservative report returns the individual solids from `Oi = Rh_i ∖ Ri`
  and whole solids from `O = S ∖ Sh`. It compares `V(Oi)` with
  `V(Rh_i) − V(Ri)`, and `V(O)` with both the sum of individual volumes
  and `V(S) − V(Sh)`. Each `Oi` lies in its own admissible envelope.
  Sequential directed cuts in both directions establish equality of
  regularized omission material across the two collections, including
  different valid solid subdivisions.
- `ElementQualification` records fidelity, the checked mapping and individual
  D12 evidence, admissibility check counts, analytical and measured volumes,
  geometric equivalence reports, conservative containment and omission.
  `ElementError` supplies the stage, failure category and applicable
  constituent indices. A prohibited overlap reports both operands.

GEO-04 and GEO-05 public interfaces retain their existing signatures.
The GEO-05 adapter internally hands through the envelope and omission geometry
it already validates. Two single-tool material operations share the existing
GEO-03B Boolean and solid validation code. The parametric contract continues
to use the C++20 standard library. OCCT processing lives in
`smd-parametric-occt`. [Module API and usage](../libparametric/README.md#complete-element-regeneration-geo-06)

## Numerical policy and coordinates

All geometry uses raw source-local millimetres. The principal extrudes along
+Z from its foot-section centre. The feature frames are (+Y,+Z,+X) and
(+X,−Z,+Y) in (U,V,W) order. Regeneration adds the foot origin once. The
recorded STRAKON transform, element placement and project placement remain
unapplied. Measured and nonnominal dimensions drive geometry directly.

Distance and Boolean fuzz are fixed at `1e-7 mm`. The `1 mm³` absolute
volume comparison applies to reported volume consistency. Every detected
prohibited overlap and unexplained solid residual fails regardless of volume.
Positive-volume and connected-solid checks apply to each returned material
solid. Booleans use independent deep copies, non-destructive execution,
fixed serial settings, checked kernel status and explicit result validation.
Warnings and inconclusive results fail. Each whole-solid equivalence checks
both directed cuts and complete bounded-face coverage in both directions.
Equivalent face subdivisions can yield different coverage counts.
[GEO-03B policy](GEO-03B.md#reconstruction-checks-and-tolerances)

## Real specimens

The GEO-05 registry provides the same 14 invocations with the same reference
counts and negative assertions. Each GEO-06 positive invocation also verifies
the complete geometry. Each negative invocation verifies GEO-05 rejection,
which withholds a model before whole-element regeneration.

| CTest suffix after `geo06-specimen-` | A/R | Observed outcome |
| --- | ---: | --- |
| plain | 0/0 | Exact |
| pocket | 0/1 | Exact |
| corbel | 1/0 | Exact |
| half-corbel | 1/0 | Exact |
| pocket-corbel | 1/1 | Exact |
| four-sides | 9/0 | Exact, retaining the approximately 480.000055 mm feature length |
| pocket-two-sides | 2/1 | Exact |
| s6-authorized | 2/1 | Authorized conservative |
| s6-unauthorized | 2/1 | Missing individual D12 authorization |
| pocket-head-cut | 2/2 | Unsupported inclined addition |
| crane-corbels | 2/1 | Unsupported inclined additions |
| head-cut-variable | 3/1 | Unsupported inclined additions |
| stepped-head | 6/1 | Missing individual D12 authorization |
| wide-head | 2/0 | Unsupported inclined additions |

The accepted specimen filenames and their source inventory appear in the
[GEO-05 specimen matrix](GEO-05.md#specimen-qualification). The additional
corner-pocket, head-cut specimen was outside the run. All eight whole-element
qualifications had empty directed residuals in target and parameter
comparisons and in the reconstruction of the original reference. The tests
also compared the original fixture bytes and BREP inputs before and after
processing.

### S6 omission

The original reference reduction measured 51,300,000 mm³ and its independently
constructed envelope measured 56,430,000 mm³. Both the individual and whole
omission measurements reproduced 5,130,000 mm³. Each collection contained
two 2,565,000 mm³ solids. The test independently built both expected triangular
prisms from their source-local coordinates, compared each measured solid
with its corresponding prism using full GEO-03B equivalence, and checked the
20 mm maximum inward omission per lateral side. `Sh ∖ S` and both directed
differences between the two omission representations were empty.
[GEO-05 independent S6 geometry](GEO-05-INVESTIGATION.md#s6-d12-conservative-qualification)

## Synthetic controls

The tests build reference boxes and polygonal prisms directly from independent
dimensions and compare against independently assembled expected geometry.
All controls passed. Negative tests assert the failure stage and category.

| Control | Observed outcome |
| --- | --- |
| T01 | Featureless principal qualified. |
| T02 | Additions-only element qualified. |
| T03 | Reductions-only element qualified. |
| T04 | Combined additions and reductions qualified. |
| T05 | Two disjoint authorized conservative reductions qualified. |
| T06 | Disjoint exact and conservative reductions qualified together. |
| T07 | Shared A/A, R/R and A/R boundaries qualified with unequal face subdivisions. One assembly rejoined two intermediate solids. A parameter-only case advanced through empty material to one solid. |
| T08 | Reordered parameter and reference collections qualified with explicit mapping. The two regeneration orders produced identical BREP output. |
| T09 | Fractional dimensions and nonzero source-local origin qualified. |
| T10 | Complete analytical and measured volumes matched independent arithmetic. |
| T11 | Independently built wedges verified omission geometry and volume. An adjacent-envelope case matched three whole solids to four individual solids. |
| T12 | Overlapping additions failed in regenerated and reference admissibility. |
| T13 | Overlapping exact reductions failed in regenerated and reference admissibility. |
| T14 | Overlapping conservative envelopes failed in regenerated and idealized admissibility. |
| T15 | A conservative envelope overlapping an exact reduction failed both checks. |
| T16 | Three overlapping envelopes failed both checks. |
| T17 | One partial body contained in another failed both reference and regenerated checks. |
| T18 | Duplicate partial bodies failed both reference and regenerated checks. |
| T19 | Addition penetration of the principal failed both checks. |
| T20 | A reduction extending outside the principal failed both checks. |
| T21 | An independently measured 0.28 mm³ addition overlap failed both checks. |
| T22 | An equal-volume displaced supplied solid failed target equivalence. |
| T23 | A mutually equivalent defective S/Sp pair failed the fresh parameter comparison. |
| T24 | Missing, duplicate, out-of-range, wrong-role and geometrically switched mappings failed. Changed reference reductions with mismatched omission volume and with equal-volume wrong omission geometry both failed. |
| T25 | Missing, duplicate and out-of-range D12 authorizations failed. |
| T26 | Disconnected results from a detached addition and a severing reduction failed. |
| T27 | An individually qualified envelope that severed the element failed idealized and regenerated assembly. |
| T28 | Empty material and null or inward-oriented supplied solids failed. |
| T29 | An independently measured 0.05 mm³ unexplained residual failed equivalence. |
| T30 | Bad dimensions, placements, axes and fidelity failed numerical or role validation. |
| T31 | Successful regeneration and conservative qualification preserved inputs. |
| T32 | Late qualification failure and overlap rejection preserved inputs. |

## Toolchain and reproduction

Kubuntu on Ubuntu 26.04.1 LTS, x86-64, Linux 7.0.0-44-generic.
GCC 15.2.0 (Ubuntu 15.2.0-16ubuntu1), `__cplusplus=202002L`,
glibc 2.43, libstdc++6 package 16-20260322-1ubuntu1, CMake/CTest 4.2.3,
Ninja 1.13.2 and Python 3.14.4. Native tests used Release configurations.
The installed kernel was exactly OCCT 8.0.1 shared Release x86-64, built
with GCC 15.2.0 and TBB disabled. The geometry build resolved nlohmann/json
3.11.3. Standalone WASM used Emscripten 4.0.20, Node 22.22.1 and npm 9.2.0.

From the source checkout, use fresh external native build directories.

```bash
task=$(mktemp -d /tmp/smd-geo06.XXXXXX)
occt=/home/dhu/.local/opt/occt-8.0.1-visual
export LD_LIBRARY_PATH="$occt/lib"
for config in parser contract geometry combined; do
    case "$config" in
        parser)   geometry=OFF; parametric=OFF ;;
        contract) geometry=OFF; parametric=ON ;;
        geometry) geometry=ON;  parametric=OFF ;;
        combined) geometry=ON;  parametric=ON ;;
    esac
    deps=()
    if [[ "$geometry" == ON ]]; then
        deps=(-DOpenCASCADE_DIR="$occt/lib/cmake/opencascade"
              -Dnlohmann_json_DIR=/usr/share/cmake/nlohmann_json)
    fi
    cmake -S . -B "$task/$config" -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release \
        -DBUILD_TESTING=ON -DSMD_BUILD_GEO_VISUALISER=OFF -DSMD_BUILD_GEOMETRY="$geometry" \
        -DSMD_BUILD_PARAMETRIC="$parametric" "${deps[@]}"
    cmake --build "$task/$config" --parallel 5
    ctest --test-dir "$task/$config" -N
    env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir "$task/$config" --output-on-failure -j 4
done
env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir "$task/combined" -R '^geo06-' -V -j 4
```

In a clean source checkout with the locked Node dependencies provisioned,
run the standalone WASM entry point. The qualification reused an existing
lockfile-matched `node_modules` and the installed SDK.

```bash
source /home/dhu/Tools/emsdk/emsdk_env.sh
export EM_CACHE="$task/emscripten-cache"
emcc --version
node --version
npm --version
/usr/bin/time -p npm run build:wasm
/usr/bin/time -p npm run test:wasm -- "$task/parser/libsmd/smd-extract"
/usr/bin/time -p npm run test:wasm-build
```

### Executed results

| Configuration or run | Result | CTest wall time at `-j 4` |
| --- | --- | ---: |
| Parser only | 2 discovered, 2 passed | 0.22 s |
| Dependency-free parametric | 3 discovered, 3 passed | 0.22 s |
| Geometry only | 21 discovered, 21 passed | 1.52 s |
| Combined headless | 96 discovered, 96 passed, including all 50 predecessor tests | 11.61 s |
| Focused GEO-06, verbose | 46 passed, 14 specimen invocations and 32 synthetic controls | 7.12 s |
| Standalone WASM | Build passed, 105 ABI checks and 2 build guards passed | — |

The standalone WASM build took 9.21 s with the warmed SDK cache, the ABI
suite took 2.66 s and the two build guards took 2.51 s. The sandbox initially
returned `EPERM` from Node's subprocess launch. The standalone build and both
suites subsequently succeeded in the development checkout using the approved
local tool execution. Native CTest logs are in `/tmp/smd-geo06-final` for this run.

| Positive specimen | Measured S (mm³) | Measured Sp (mm³) | Target / Sp covered faces | St / Sp covered faces |
| --- | ---: | ---: | ---: | ---: |
| plain | 2,925,000,000 | 2,925,000,000 | 6 / 6 | 6 / 6 |
| pocket | 2,895,000,000 | 2,895,000,000 | 10 / 10 | 10 / 10 |
| corbel | 3,755,624,999.8504744 | 3,755,624,999.8504739 | 10 / 12 | 12 / 12 |
| half-corbel | 3,192,499,999.8753948 | 3,192,499,999.8753948 | 10 / 11 | 11 / 11 |
| pocket-corbel | 3,134,885,999.8753047 | 3,134,885,999.8753047 | 14 / 15 | 15 / 15 |
| four-sides | 8,345,250,014.8499994 | 8,345,250,014.8500013 | 42 / 58 | 58 / 58 |
| pocket-two-sides | 7,669,800,000.000001 | 7,669,800,000 | 18 / 21 | 21 / 21 |
| s6-authorized | 2,937,450,000 | 2,932,320,000.000001 | 22 / 22 | 22 / 22 |

The largest absolute analytical-to-measured Sp difference in the eight
positive invocations was approximately `9.54e-7 mm³`. The largest
exact S-to-Sp difference was approximately `1.91e-6 mm³`. For S6 the
measured idealized volume was 2,932,320,000.000001 mm³ and the whole
omission measured 5,129,999.9999999981 mm³. These are double-precision
observations under the existing tolerances.

## Acceptance evidence

Pass denotes the primary Linux implementation evidence. Independent source
review and Windows qualification are separate from these results.

| Criterion | Primary Linux outcome |
| --- | --- |
| AC-01 | Pass. Live GitHub comparison, local commit/tree, tracked checkout and installed toolchain verified. |
| AC-02 | Pass. The contract builds and exercises complete-element arithmetic with no geometry dependencies. |
| AC-03 | Pass. Regeneration takes only `ParametricElement`; T01–T11 independently exercise the API. |
| AC-04 | Pass. T09 verifies offset and fractional geometry; the nonnominal real fixture and predecessor placement regressions pass. |
| AC-05 | Pass. T30 and the dependency-free contract reject invalid parameters and role fidelity. |
| AC-06 | Pass. T04, T05, T08 and the multi-feature specimens qualify complete collections. |
| AC-07 | Pass. T01, T02 and T03 cover empty role collections and T07 covers empty intermediate material. |
| AC-08 | Pass. T07 exercises subtract-before-add with intermediate disconnection and T08 shows deterministic ordering under permutations. |
| AC-09 | Pass. Independent original-reference checks pass for positive runs and reject T12–T13 and T17–T21. |
| AC-10 | Pass. Independent regenerated checks pass for positive runs and reject T12–T21. |
| AC-11 | Pass. Idealized checks pass for T05, T06, T11 and S6 and reject T14–T16. |
| AC-12 | Pass. T12–T19 and T21 reject detected prohibited overlap, including 0.28 mm³. |
| AC-13 | Pass. T17 and T18 reject full containment and duplicate partial bodies. |
| AC-14 | Pass. T07 qualifies shared A/A, R/R and A/R boundaries. |
| AC-15 | Pass. Positive assemblies return one valid connected solid. T26–T28 exercise final-solid rejection. |
| AC-16 | Pass. T10 and the specimen measurements verify analytical and kernel volumes. |
| AC-17 | Pass. Seven positive specimens qualify exactly against S. |
| AC-18 | Pass. Exact real and synthetic reports require zero directed solid residuals both ways. |
| AC-19 | Pass. Real and synthetic equivalence exercises complete bounded-face coverage, including unequal subdivisions. |
| AC-20 | Pass. Every positive whole report includes Sp/St equivalence with fresh St. |
| AC-21 | Pass. T23 establishes mutual input equivalence and rejection at the independent parameter comparison. |
| AC-22 | Pass. T08 preserves permuted correspondence; T24 rejects incomplete, repeated and inconsistent mappings. |
| AC-23 | Pass. T25 revalidates authorization, and unauthorized S6 fails translation. |
| AC-24 | Pass. The idealized assembly uses original B, A and exact R with separately measured GEO-05 envelopes. T05, T06, T11 and S6 verify its geometry. |
| AC-25 | Pass. T05, T06, T11 and S6 establish Sp/Sh equivalence. |
| AC-26 | Pass. The same conservative reports establish an empty Sh-minus-S cut. |
| AC-27 | Pass. T05, T06, T11 and S6 independently check individual and whole omission balances. |
| AC-28 | Pass. T11 proves correspondence across subdivision; T24 rejects equal-volume wrong omission material. |
| AC-29 | Pass. S6 whole and individual omission each match the two independent expected prisms and 20 mm lateral measurements. |
| AC-30 | Pass. S6 without authorization and all five predecessor negative specimens reject before regeneration. |
| AC-31 | Pass. T26–T28 reject disconnected, severed, empty, null and invalid final material. |
| AC-32 | Pass. T23 and T29 reject detected unexplained residuals below 1 mm³. |
| AC-33 | Pass. Negative controls assert the failure stage and category. Pair failures carry both operand references. Kernel errors and warnings propagate as failures through the shared Boolean policy. |
| AC-34 | Pass. T31–T32 preserve shape identity, flags, serialized geometry and parameter bits. Real specimens preserve fixture bytes and reference geometry. |
| AC-35 | Pass. The existing fixed fuzz and validation are reused without introducing numerical interventions or residual filtering. |
| AC-36 | Pass. All T01–T32 controls passed on the primary toolchain. |
| AC-37 | Pass. Parser-only, contract, geometry and combined CMake builds passed. Standalone WASM passed. Viewer and export interfaces are preserved. |
| AC-38 | Pass. All 50 applicable predecessor CTests passed in the combined build with the existing assertions. |
| AC-39 | Pass. Executed on Kubuntu x86-64 with GCC 15.2.0, C++20 and exactly OCCT 8.0.1. |
| AC-40 | Pass. The technical record, module documentation and reproduction commands are included on the development branch. |

## Review boundary

The report and output solids are in-memory derived data. D12 authorization
still belongs to the caller and applies to the current reference collection.
Qualification is restricted to the existing rectangular principal and
feature family and the explicit conservative reduction process. Shared
boundary contact is allowed subject to valid final topology. The OCCT
numerical model limits conclusions to geometry resolved by the existing
kernel policy. Windows x64/MSVC verification is reserved for GEO-06-WIN01
after independent source review. The assignment has no manual viewer
verification or additional specimen qualification.
