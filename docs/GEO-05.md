# GEO-05 — Qualified parametric additions and reductions

Implementation baseline `7d24cd6fd9c1652bebf0ab59c4826c0f334056da` on
`codex/geo-05-parametric-features`. The project owner authorized the D01–D12
architecture and P01–P12 implementation on 2026-12-01. The independent
supervisory source review accepted
`781536017b61b04a8b3db1132135c3a31f44a3ff`, the head used for primary
Linux verification and supplementary Windows qualification. AC-01 through
AC-35 passed on their required platforms. Formal GEO-05 closure follows
successful verification and integration of [PR #28](https://github.com/BIBimDev/smdviewer/pull/28).

GEO-05 consumes GEO-03A's principal candidate `B` and GEO-03B's constituent
collections `A[]` and `R[]`. The original SMD B-rep remains authoritative.
The derived model carries geometric parameters for each constituent and the
existing basename-based element classification. Original construction history,
manufacturing sequence, mould design and reinforcement are outside its scope.

## Accepted architecture

| Decision | Contract |
| --- | --- |
| D01 | Separate geometric family, constructive role and engineering classification. |
| D02 | Use the canonical axes and foot-centre origin of `B` for feature placement. |
| D03 | Keep the GEO-04 filename-prefix classification of elements. Feature semantics remain unspecified. |
| D04 | Require every constituent to qualify exactly or by individually authorized conservative reduction. |
| D05 | Use the original Boolean constituents intact, with run-local correspondence. |
| D06 | The principal extrudes from its foot along source-local +Z. |
| D07 | Features extrude along +X or +Y. An addition uses the normal axis of its sole sweep-side attachment. |
| D08 | Reuse the same rectangular family and construction across roles. |
| D09 | Keep reinforcement engineering downstream and independent. |
| D10 | `RectangularPrism` is the output family. Additions require exact qualification. |
| D11 | A sole transverse opening axis takes precedence for reductions. Both or neither select X. |
| D12 | An explicitly authorized conservative reduction requires `R ⊆ Rh ⊆ B`. Preserve `R`, measure `Rh ∖ R` and distinguish achieved fidelity. |

| Proposal | Implementation |
| --- | --- |
| P01 | Dependency-free rectangular feature and element structures with value-owned type and explicit fidelity. |
| P02 | Discrete X/Y/Z axis convention, with signed contact stored as diagnostic evidence. |
| P03 | Positive extrusion from the centre of the minimum-coordinate section. |
| P04 | Form principal-relative placement by subtraction and add the principal origin once for regeneration. |
| P05 | Check the reference boundary for the rectangular family first. Only demonstrated nonrectangular geometry can enter D12. |
| P06 | Intersect bounded faces and group positive-area correspondence by geometric sweep side. |
| P07 | Share the fresh source-local `BRepPrimAPI_MakeBox` construction across GEO-04, features and measured envelopes. |
| P08 | Check reference and supplied solid equivalence, independently check the supplied solid against the parameter box, and verify canonical axis metadata. |
| P09 | Sort each role by unrounded principal-relative bounds. Preserve input indices and diagnose duplicate boxes, omission and overlap. |
| P10 | Return a model only after principal and every constituent qualify. Report failures against the corresponding inputs. |
| P11 | Keep `smd-parametric` and `smd-parametric-occt` opt-in. Reuse GEO-03 solid validation and Boolean infrastructure. Preserve GEO-04 and `ExportBodies` interfaces. |
| P12 | Qualify the single implementation on Linux/GCC with OCCT 8.0.1 and repeat on Windows x64/MSVC after review. |

## Contracts and coordinates

The parameter header [features.hpp](../libparametric/include/smd_parametric/features.hpp)
defines `ExtrusionAxis`, `PrincipalRelativeTranslation`, `GeometricFidelity`,
`RectangularFeatureInstance` and `ParametricElement` in `smd_parametric`.
`RectangularFeatureInstance` holds `RectangularPrismType` by value, extrusion
length, start, axis and fidelity. In a feature, `bxMm` and `byMm` mean the
ordered family-local widths along U and V. The element contains classification,
the existing `RectangularPrismInstance` for B, and separate addition and
reduction vectors. `validate()` and `volumeMm3()` check dimensions,
positions, axis, fidelity, representable extents and analytical area and volume.
The existing GEO-04 names and principal contract retain their meanings.

All frames are right-handed. The domain in mm is
`-bu/2 ≤ u ≤ bu/2`, `-bv/2 ≤ v ≤ bv/2`, and `0 ≤ w ≤ L`.

| Axis | U | V | W | `bxMm`, `byMm`, `lengthMm` |
| --- | --- | --- | --- | --- |
| X | +Y | +Z | +X | ΔY, ΔZ, ΔX |
| Y | +X | −Z | +Y | ΔX, ΔZ, ΔY |
| Z (principal) | +X | +Y | +Z | ΔX, ΔY, ΔZ |

The feature start is the source-local centre of the minimum extrusion-coordinate
section minus the foot-centre origin of B. For regeneration, add that origin
once. Recorded STRAKON, element and project transforms remain unapplied.
Dimensions and ordering keys retain measured double precision.

The OCCT header [feature_adapter.hpp](../libparametric/include/smd_parametric/feature_adapter.hpp)
defines these entry points.

| Entry point | Result |
| --- | --- |
| `translateParametricElement(basename, candidate, inputs)` | `ElementTranslation` with an optional complete parameter model, successful constituent reports, typed failures and envelope overlaps. |
| `regenerateRectangularFeature(parameters, principal)` | A fresh valid source-local solid constructed from the two parameter objects. |
| `qualifyRectangularFeature(candidate, inputs, reference, parameters, regenerated)` | Independent qualification of a supplied regenerated solid and metadata. A rejection throws `FeatureError`. |

`FeatureInputs` borrows the two current spans of GEO-03B `BooleanSolid`
references and the authorized reduction indices. A missing or empty authorization
span selects exact-only. Repeat indices, out-of-range indices and aliased
authorized solids are rejected. The authorization applies only to that input
collection. Exact reductions retain exact fidelity when listed in the
authorization span. Successful reports carry the constructive role and zero-based
index into the original input span, measured bounds, signed sweep-side evidence
and both equivalence reports. The original reference remains available through
its supplied collection. No OCCT handles or persistent identifiers occur in the
parameter model.

The adapter distinguishes unsupported family, missing or invalid authorization,
unresolved attachment, noncanonical metadata, failed equivalence or containment,
invalid input, kernel failure and duplicate representation. Failures in complete
translation include the role and run-local index. Successful reports may survive
a failed call with an empty `element`. Each role uses a strict lexicographic
`(minZ, minY, minX, maxZ, maxY, maxX)` sort on finite principal-relative measured
bounds. Equal keys within a role fail as duplicate representations. Identical
measurements yield identical ordering. Cross-platform last-bit measurement
differences can affect ties.

## Qualification

1. Recover and qualify B through GEO-04. Retain its actual four bounded
   longitudinal sweep sides for contact tests, grouping splits by signed side.
2. Validate each actual constituent as a connected outward solid. Measure
   with `BRepBndLib::AddOptimal()` using neither triangulation nor added
   shape-tolerance inflation. Exact boundary recognition requires straight
   supporting edge curves and all six oriented planar exterior slab groups.
   Multiple bounded faces or edges on the same geometric side are supported.
3. For each addition require zero common solid material with B and one signed
   sweep-side contact. For each reduction require an empty directed difference
   against B. Test bounded common faces on each corresponding side and count
   any positive area. Point, edge and Z-cap contact supply no sweep evidence.
   Opposite openings on one axis collapse to that axis. Use X for both or
   neither transverse opening axis. Derive the axis from the original solid.
4. For an exact feature, independently verify reference `F ≡ Fp` and
   `Fp ≡ Ft` for supplied solid Fp and fresh parameter-only solid Ft. Validate
   all solids, check both directed residuals, full bidirectional bounded-face
   coverage, measured placement and dimensions and analytical volume. Check
   canonical axis and fidelity separately. A valid box can still carry wrong
   metadata.
5. For an explicitly authorized, conclusively nonrectangular reduction,
   construct the envelope Rh independently from the measured source bounds.
   Require empty `R ∖ Rh` and `Rh ∖ B`, then check both containments again on the
   supplied regenerated envelope. Qualify that supplied envelope both against
   Rh and against Ft. Measure every valid solid of `Rh ∖ R` and check the
   volume balance. Report the original, envelope and total intentional
   residual volumes, plus each residual's source-local bounds and volume.
   Where a residual has full V and W bounds and reaches only one lateral U
   side, report its maximum inward U span from that envelope side. This is a
   geometric measurement without a generic allowable offset.
6. Report positive-volume pairwise overlaps of reduction representations when
   at least one is conservative. Qualify each constituent independently.
   The overlap volume does not establish a total concrete omission.

`libgeometry` shares validated directed difference and common material with
the adapter via [solid_comparison.hpp](../libgeometry/include/smd_geometry/solid_comparison.hpp).
Boolean operations run on independent deep copies with non-destructive
operation, no parallelism and fixed `1e-7 mm` fuzz. Linear comparisons use
`1e-7 mm` and absolute analytical volume comparison uses `1 mm³`. Every detected
solid residual fails exact equivalence even when below `1 mm³`. Unexpected
lower-dimensional solid residuals, incomplete face coverage, OCCT warnings,
errors and inconclusive results fail the corresponding qualification. Only
conclusive family rejection opens the authorized D12 path. Source geometry is
used without healing, snapping, rounding or sliver removal.

## Specimen qualification

The 13 fixtures contain 40 reference constituents in total. The table records
the outcomes reproduced in Linux and in the accepted GEO-05-WIN01 run. The extra
unauthorized S6 invocation is a negative control on the same fixture. Rejected
constituents are identified by source-local inventory bounds. CTest prints
their corresponding current-input indices. The table uses the current N1
filename. The Windows run at the qualified head used its previous name for the
same blob, as recorded in the [historical investigation](GEO-05-INVESTIGATION.md#additional-and-exploratory-specimens).

| CTest suffix after `geo05-specimen-` | Specimen | A/R | Outcome |
| --- | --- | --: | --- |
| plain | `COL_PLAIN.smd` | 0/0 | Exact |
| pocket | `COL_SINGLE-POCKET.smd` | 0/1 | Exact |
| corbel | `COL_PLAIN_SINGLE-CORBEL.smd` | 1/0 | Exact |
| half-corbel | `COL_PLAIN_HALF-CORBEL.smd` | 1/0 | Exact |
| pocket-corbel | `COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd` | 1/1 | Exact |
| four-sides | `COL_4-SIDES_VARIABLECORBEL.smd` | 9/0 | Exact, including positive Y length about 480.000055 mm |
| pocket-two-sides | `COL_SINGLEPOCKET_2-SIDES-VARIABLECORBEL.smd` | 2/1 | Exact |
| s6-authorized | `COL_SINGLE-POCKET_DOUBLE-CORBEL.smd` | 2/1 | Two exact additions and one authorized conservative reduction |
| pocket-head-cut | `COL_1-POCKET_1-SIDECUT-HEAD_2-SIDES-VARIABLECORBEL.smd` | 2/2 | Unsupported negative-X inclined addition. Both reductions individually qualify. |
| crane-corbels | `COL_SINGLESIDE-CUT-HEAD_2-SIDES-CRANECORBEL.smd` | 2/1 | Unsupported inclined additions on both X sides |
| head-cut-variable | `COL_SINGLESIDE-CUT-HEAD_3-SIDES-VARIABLECORBEL.smd` | 3/1 | Unsupported inclined additions on both X sides |
| stepped-head | `COL_STEPPED-HEAD_3-SIDES_DOUBLE-CORBEL.smd` | 6/1 | Missing authorization for the stepped reduction. HO02 established geometric envelope eligibility. |
| wide-head | `COL_PLAIN_WIDE-HEAD.smd` | 2/0 | Unsupported inclined additions on both X sides |
| s6-unauthorized | `COL_SINGLE-POCKET_DOUBLE-CORBEL.smd` | 2/1 | Missing authorization for the tapered reduction |

S6 uses +Y, a 220 × 855 mm profile, 300 mm extrusion and a principal-relative
start of `(0, −250, 11107.5) mm`. The −Y opening is established on the original
R[0]. The reference and envelope volumes agree with 51,300,000 and 56,430,000
mm³ respectively. Both directed containments were empty. The intentional
5,130,000 mm³ residual comprises two wedges, each independently verified
against a 2,565,000 mm³ triangular prism, with 20 mm maximum inward offset
per lateral side. Source-local residual bounds in mm are
`(−110, −250, 9380) … (−90, 50, 10235)` and
`(90, −250, 9380) … (110, 50, 10235)`.

The real tests compare binary fixture bytes and OCCT VERSION_3 snapshots of
S, B and every reference constituent before and after translation. They also
compare constituent volumes, face correspondence and all ancestor fields.
The exact synthetic controls compare the reference, principal and caller-supplied
regenerated solids around successful and rejected qualification.

## Verification and reproduction

Primary environment `dhu-ws`, Kubuntu 26.04.1 LTS x86-64, GCC 15.2.0,
C++20, glibc 2.43, CMake/CTest 4.2.3, Ninja 1.13.2, Python 3.14.4,
OCCT 8.0.1 Release, and nlohmann/json 3.11.3. Native configurations used Release
and a disabled native visualiser. No dependencies were downloaded.

| Configuration | Result |
| --- | --- |
| Parser only | 2 discovered, 2 passed |
| Dependency-free parametric | 3 discovered, 3 passed |
| Geometry only | 21 discovered, 21 passed |
| Combined headless | 50 discovered, 50 passed |
| GEO-05 focused in combined | 20 passed, comprising 14 specimen invocations and 6 synthetic groups |
| Standalone WASM, Emscripten 4.0.20 | Build passed, 105 ABI checks and 2 build guards passed under Node 22.22.1 |

From the repository root, use fresh external directories.

```bash
task=$(mktemp -d /tmp/smd-geo05.XXXXXX)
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
    if [ "$geometry" = ON ]; then
        deps=(-DOpenCASCADE_DIR="$occt/lib/cmake/opencascade"
              -Dnlohmann_json_DIR=/usr/share/cmake/nlohmann_json)
    fi
    cmake -S . -B "$task/$config" -G Ninja -DCMAKE_CXX_COMPILER=g++ \
        -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
        -DSMD_BUILD_GEO_VISUALISER=OFF -DSMD_BUILD_GEOMETRY="$geometry" \
        -DSMD_BUILD_PARAMETRIC="$parametric" "${deps[@]}"
    cmake --build "$task/$config" --parallel 3
    ctest --test-dir "$task/$config" -N
    ctest --test-dir "$task/$config" --output-on-failure -j 4
done
ctest --test-dir "$task/combined" -R '^geo05-' -V -j 4
```

For standalone WASM, stage a clean source copy and provision its locked
`node_modules`. The run reused an installed lockfile-matched dependency tree
and the installed SDK. Run in that source copy with the same external `task`
directory and native parser executable.

```bash
source /home/dhu/Tools/emsdk/emsdk_env.sh
export EM_CACHE="$task/emscripten-cache"
emcc --version
npm run build:wasm
npm run test:wasm -- "$task/combined/libsmd/smd-extract"
npm run test:wasm-build
```

### Acceptance evidence

| AC | Qualification result |
| --- | --- |
| 01 | Pass. Feature and element contract builds with the C++20 standard library. |
| 02 | Pass. Existing GEO-04 interfaces and nine CTests retained. |
| 03 | Pass. Right-handed frame convention, offset X/Y checks and GEO-04 Z regression. |
| 04 | Pass. Offset principal, fractional widths and nonnominal specimen length retained. |
| 05 | Pass. Contract checks invalid axis, fidelity, quantities and extents. Adapter checks composed extents. |
| 06 | Pass. Exact boxes in both roles qualify with independent geometry checks. |
| 07 | Pass. Subdivided feature and principal sweep boundaries qualify. |
| 08 | Pass. All four signed addition attachments select the correct axis. |
| 09 | Pass. Partial contact qualifies. Point, edge, cap, absent and positive-volume intersection controls reject. |
| 10 | Pass. Single, opposite, corner, cap-only and enclosed openings select the expected axis. |
| 11 | Pass. Shared construction path and independent solids in GEO-04 and GEO-05 checks. |
| 12 | Pass. Reference versus supplied geometry checked with directed residuals and bounded coverage. |
| 13 | Pass. Supplied versus fresh parameter box checked independently. |
| 14 | Pass. Wrong dimensions, position, fidelity and a geometrically equivalent wrong axis reject. |
| 15 | Pass. Equal-volume shift, matching-notch and 0.5 mm³ residual controls reject. |
| 16 | Pass. Exact-only default, indexed authorization and exact-first behavior verified. |
| 17 | Pass. S6 parameters, Y axis and conservative fidelity verified. |
| 18 | Pass. Both S6 containments and independent triangular residual geometry verified. |
| 19 | Pass. Undersized, outside-B and oversized in-B but inconsistent envelopes reject. |
| 20 | Pass. Unauthorized reductions and nonrectangular additions reject. |
| 21 | Pass. Empty collections produce a complete principal-only model. |
| 22 | Pass. Multiple-addition and multiple-reduction synthetic translation. |
| 23 | Pass. Strict ordering across a sub-tolerance key difference preserves original references. |
| 24 | Pass. A failed constituent withholds the complete model and leaves successful diagnostics. |
| 25 | Pass. Typed unsupported, unauthorized, invalid-solid, failed equivalence and kernel construction controls. |
| 26 | Pass. Seven real fixtures translate exactly. |
| 27 | Pass. S6 qualifies with explicit authorization and fails without it. |
| 28 | Pass. All five named fixtures reject with the required reasons. |
| 29 | Pass. Pairwise envelope overlap, duplicates, invalid authorization and adverse geometry controls. |
| 30 | Pass. Reference geometry and metadata snapshots, binary fixture rereads and repository fixture hashes agree. |
| 31 | Pass. Existing GEO-03 and GEO-04 assertions run in combined configuration. |
| 32 | Pass. Fresh parser-only and contract builds, without OCCT, JSON or Qt discovery. |
| 33 | Pass. Fresh geometry-only and combined headless builds. |
| 34 | Pass. Standalone parser WASM build, 105 ABI checks and both build guards. |
| 35 | Pass. Primary Linux and accepted supplementary Windows x64/MSVC qualification with OCCT 8.0.1 exactly at `781536017b61b04a8b3db1132135c3a31f44a3ff`. |

### GEO-05-R01 review verification

The four specimens with unsupported additions match each rejected solid
uniquely to the investigation's source-local bounds within `1e-7 mm`.
The tests repeat translation with both constituent spans reversed and check
failure kind, role, current-input index, rejection count and the exact
successful reports for the remaining inputs. The same bounds method resolves
the stepped-head and S6 authorization diagnostics. S6's authorization is
passed only for the matched reduction in its current input span.

The attachment test uses X-separated boxes and measures the actual gap with
`BRepBndLib::AddOptimal()` without triangulation or tolerance inflation. On
Linux/GCC with OCCT 8.0.1, the measured gaps of approximately
`9.90e-8 mm` and `9.99999994e-8 mm` qualified with +X side evidence. The
second value is the double-precision result for the nominal `1e-7 mm` gap.
The measured gaps of approximately `1.01e-7 mm` and `1.00e-6 mm` returned
`UnresolvedAttachment`, with no qualified attachment report. The latter
control requires geometric rejection. Near-boundary cases report any
`KernelFailure` separately and require the model to be withheld in that case.
No kernel failures occurred in this run. Production geometry and its
tolerances were unchanged.

The combined Release build passed all 20 focused GEO-05 CTests and all 50
combined native CTests using the commands above. These corrections add no
CTest registrations. All 24 tracked fixture SHA-256 hashes matched before
and after verification.

### GEO-05-WIN01 supplementary Windows qualification

The project owner accepted GEO-05-WIN01 on 2026-12-02 at tested SHA
`781536017b61b04a8b3db1132135c3a31f44a3ff`. The environment was
Visual Studio 2022 Community 17.14.45, MSVC 19.44.35230.0 HostX64/x64,
C++20 and OCCT 8.0.1 exactly. The Windows evidence directory is
`C:\TEMP\smd-geo05-win01-20261202`.

| Configuration | Passed |
| --- | ---: |
| Parser only | 2/2 |
| Dependency-free parametric | 3/3 |
| Geometry only | 21/21 |
| Combined native | 50/50 |
| Focused GEO-05 | 20/20 |

The Windows replay reproduced all 13 outcomes in the specimen table. S6
without authorization withheld the model and reported the tapered reduction.
With authorization, both directed containment cuts were empty, establishing
`R ⊆ Rh ⊆ B`. The original and envelope volumes were 51,300,000 mm³ and
56,430,000 mm³. The intentional residual comprised the two verified
2,565,000 mm³ wedges with 20 mm maximum inward offset per side, as detailed
above. The R01 reversed-collection controls passed with current-input
correspondence, and the above-tolerance near-contact controls rejected the
attachments. All 24 tested fixture SHA-256 hashes matched before and after
qualification.

### GEO-05-INT01 integration

The task-branch merge commit `5cde18a3f0a011819404a2abbc239a59903bc8a3`
joins the qualified head `781536017b61b04a8b3db1132135c3a31f44a3ff` and
`main` at `281ae099842ee0809d9dbfce3255591065585757`. The intervening
`main` changes were the N1 rename, which retained blob
`b48e779241f7dbc8561d8db6013604c0005c7899`, and the addition of
`COL_CORNER-POCKET-HEAD-CUT_3-SIDES-VARIABLECORBEL.smd`. The new specimen
is outside the qualification matrix. Eligibility is unassessed and no
approximation authorization has been granted.

The integrated Linux Release build with GCC 15.2.0 and OCCT 8.0.1 passed
50/50 combined native CTests and 20/20 focused GEO-05 CTests. The verbose
replay confirmed that `geo05-specimen-pocket-head-cut` consumed the renamed
fixture and reproduced the R01 diagnostics. The rebuilt standalone probe
completed six pipelines in `additional` mode with 24 exact constituents,
five unsupported additions and one geometrically conservative-only reduction.
N1 reproduced the recorded principal dimensions and placement, one exact
+Y addition, one unsupported inclined -X addition and two exact +X reductions.

The tracked-tree comparison against the reviewed head found only the
specimen-reference corrections, documentation and the two fixture changes
from `main`. Production code, including the parser and WASM implementation,
matched the reviewed head. All 20 SMD specimens, four parser golden JSON
fixtures and the specimen nomenclature file matched the integrated `main`
tree byte for byte.

### HO02 predecessor evidence

The initial HO02 Linux configuration stopped because the installed JSON CMake
package was unavailable. The resumed run found nlohmann/json 3.11.3 under
`/usr/share/cmake/nlohmann_json` and used installed OCCT 8.0.1. It discovered
and passed 30/30 combined native tests and reproduced the investigative findings
for 13 specimens and 40 constituents against the Windows record. The evidence
is in the workstation's `smd-geo05-ho02-20261201.U7clo0/cmake-resumption.lBWwda`
state directory, including the configure logs, `ctest-native.log`,
`windows-comparison.log` and preservation hashes. The historical investigation
and [standalone probe](geo-05-investigation/inventory.cpp) remain preserved.
[Investigation record](GEO-05-INVESTIGATION.md)

## Limits and GEO-06 handover

The production scope is rectangular output and individually qualified
constituents from the accepted source-local pipeline. The adapter does not
infer feature semantics or assign identities beyond the supplied input. OCCT
rejects some analytically representable near-degenerate dimensions. Such
failures remain kernel failures without fallback. Overlap reporting is
pairwise and carries no engineering approval. Manual or viewer qualification
is outside this headless assignment.

For an exact element, GEO-06 must independently establish `Sp ≡ S`. For an
element with authorized conservative reductions, construct the independent
idealized reference `Sh = (B ∖ union(Rh[])) ∪ A`, with exact references for
the exact reductions. Establish `Sp ≡ Sh` and `Sh ⊆ S`. Measure omitted
concrete by differencing the union of idealized reductions and the union of
original reductions. Overlapping envelopes can double-count omission if
individual residual volumes are summed. Whole-element assembly and
qualification belong to GEO-06, the next milestone, and require separate
implementation authorization.
