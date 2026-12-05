# GEO-VIS-PARAM — Native parametric geometry visualisation

GEO-VIS-PARAM extends the native GEO-Visualiser with read-only inspection of
the qualified GEO-04/05/06 model. The starting commit was
`469931fe8afe34e50e53a73c0654093cab6b66d3`, tree
`04f62d32e487b3c8220c816e54903e4877325dc5`. Both the local commit and live
GitHub `main` were checked. This record covers implementation, qualification
and administrative consolidation on `codex/geo-vis-param`. The project
owner accepted D01–D17, R01 and the documented Linux AC-49 limitation.
Formal closure remains subject to [the integration gate](#formal-integration-gate).
[GEO-06 engineering contract](GEO-06.md)

## Accepted decisions

| Decision | Requirement |
| --- | --- |
| D01 | Extend the existing native Qt/OCCT GEO-Visualiser. |
| D02 | Preserve the existing presentation and inspection facilities. |
| D03 | Use the GEO-04/05/06 APIs for engineering processing. |
| D04 | Provide an explicit Parametrise operation, with automatic triggering governed by D16. |
| D05 | Keep the original and parametric presentation layers independently controllable. |
| D06 | Display the constructive operands and the regenerated physical solid separately. |
| D07 | Draw the actual generating rectangle and full-length extrusion vector for each operand. |
| D08 | Provide independent visibility and constituent isolation. |
| D09 | Provide a read-only, interactive Engineering Parameters panel. |
| D10 | Provide constituent tooltips and synchronize viewport and panel selection. |
| D11 | Report the actual GEO-06 qualification results. |
| D12 | Require explicit authorization for each current conservative reduction reference. |
| D13 | Display qualified intentional omission geometry. |
| D14 | Preserve the authoritative geometry and engineering parameters. |
| D15 | Preserve the existing headless, geometry-only, browser and standalone WASM configurations. |
| D16 | Persist Parametrise on Load, factory OFF. ON hides the manual button, calls the same conversion on successful load, and still requires explicit per-reduction authorization. |
| D17 | Present evidence and a geometric preview for an eligible individual conservative reduction before requesting authorization. Explicit approval reruns complete GEO-06 qualification with the actual grants. |

## Operator workflow

1. Open an SMD specimen and select **Parametrise**. The second toolbar row
   shows **NOT CONVERTED**, **CONVERTING**, **EXACT**,
   **AUTHORIZATION REQUIRED**, **CONSERVATIVE** or **FAILED** for the current document and authorizations. The Engineering
   Parameters dock opens on an attempt. Click **Complete Element** for the
   qualification report or a constituent row for its parameters.
2. Use **Layers → Original** for the existing representation. **Combined**
   shows that same original alongside parametric wire outlines, profiles,
   vectors and labels. **Parametric** shows the constructive operands,
   with a neutral principal prism, green additions and red reductions.
   **Regenerated** displays the complete physical solid `Sp`. Red
   reductions identify material removed during regeneration.
3. Use **Visibility** to control Principal, Additions, Reductions,
   Constituent bodies, Extrusion profiles, Extrusion vectors, Labels and
   qualified Omission independently. For a section-and-vector view, turn
   off Constituent bodies. Choose a constituent in the second row and use
   **Fit** to inspect it. The first row retains original representation
   and original component isolation. In Combined, use **Selection target**
   to pick either original entities or parametric constituents when the
   objects coincide. With Parametric as the target, hover over a prism,
   profile or arrow to inspect its engineering values.
4. For `COL_SINGLE-POCKET_DOUBLE-CORBEL.smd`, the initial attempt opens an
   individual request for `R[0]`. Read the dimensions, measured volumes and
   increase relative to the original reduction. Use **Full precision** to
   examine the unrounded input values. **Preview geometry** opens an
   independent viewport with switches for the cyan original outline, the
   transparent proposed envelope and the amber omission bodies. Close it to
   return to the request. **Decline** or close the request to continue
   inspecting the original specimen. **Review request…** reopens the request
   for the selected eligible reduction. **Inspect R** still shows that
   original reduction in the regular viewport. **Authorize** records only
   the displayed reference and immediately reruns qualification in either
   mode. **Withdraw** clears the approved display and reassesses. After
   qualification, use **Omission** and isolate `Rp,1` to inspect the
   individual omission bodies.
5. Set **Menu → Settings → Parametrise on Load** and accept the dialog to
   make conversion automatic on the next successful open. The manual
   button follows the setting immediately. **Default values** resets the
   checkbox to OFF. Cancel keeps the opening preference. File → Export
   continues to export the original `S/B/A/R` payload in every layer mode.

## Implementation and evidence

`parametric_model` constructs current `FeatureInputs` from the immutable
inspector document and the current explicitly authorized reduction indices.
It passes the actual loaded basename to `translateParametricElement()`.
Successful translation provides the parameter vectors and their original
`FeatureReference` mappings. The adapter then calls
`regenerateParametricElement()` and `qualifyParametricElement()`.
Only after complete qualification does it prepare `Bp`, `Ap[]` and
`Rp[]` with the established prism and feature regenerators. The retained
engineering evidence is the existing translation and qualification report
with the qualified solids. A failure reports the processing stage, actual
diagnostic and applicable original references. It leaves the current
original geometry and export available.

A constituent display identity comprises the role and parameter-vector
position. Human-visible numbering starts at one. The original reference
role and zero-based position come from the API, so `Ap,1` can correspond
to `A[1]`. Original entities keep the inspector's existing topology and
ancestry mappings. Each display object maps to a session constituent or
whole-element presentation role. The overall omission uses the qualified
whole collection. Isolating a reduction uses its qualified individual
collection, including its original reference and solid ordinals. Whole and
individual omissions are never drawn together. Where the whole collection
has several associated reductions, isolate a reduction to inspect its
individual omission geometry.

The generating profile uses the four corners
`c ± (bu/2) U ± (bv/2) V` in order. The arrow runs from `c` to
`c + L W`. Both use unmodified parameters. The arrowhead has graphical
wings meeting at the actual endpoint. The profile's filled area and
boundary, the arrow and the label share the constituent identity. The
label uses Qt glyph outlines anchored in the OCCT display, including on
an OCCT build without FreeType. Fit uses the profile and body extents and the
actual vector endpoints, with decorative arrow wings and labels excluded.
Neither profile nor label has original
source-face correspondence.

| Extrusion | Local U | Local V | Local W | Source-local section centre |
| --- | --- | --- | --- | --- |
| Principal | +X | +Y | +Z | Principal origin |
| +X feature | +Y | +Z | +X | Principal origin plus feature start |
| +Y feature | +X | −Z | +Y | Principal origin plus feature start |

Combined uses a depth-independent parametric wire overlay to show
coincident operands. The viewer does not offset any engineering geometry.
The viewport adds presentation-only AIS objects to the existing selection
and camera system. Only the selected layer receives picking owners in
Combined. Hidden graphics have no active owners. The tooltip is delayed
and dismissed on viewport exit, navigation, or a change in the displayed
objects. Numerical text shows the parameter precision, with measured
qualification volumes formatted for readability. The panel reports role,
family, fidelity, dimensions, area, frame, start, vector, length, volume
and correspondence. Its whole-element view reports reconstruction, directed
residuals, bounded-face coverage, admissibility, connectedness and volume
agreement. Conservative reports additionally show `Sh` equivalence and
containment, whole and individual omission evidence, percentage of `S`
and available lateral measurements.

The panel owns the conversion lifecycle. Manual and automatic triggers
share one synchronous function, with a busy cursor and a converting status.
The previous successful result is cleared before a new attempt. A successful
load clears the preceding model, selection, tooltip and all authorizations
even for the same file. Failed Open preserves the active original and
qualifications. Under D17 an authorization change invalidates the whole
result and retries immediately in either mode. The preference is stored in QSettings under
`parametric/v1/parametriseOnLoad` and applied only after dialog acceptance.
Authorizations are scoped to the single immutable loaded document and are
never persisted.

Rendering uses private shape copies, including `Sp` and omissions.
Profile, label, arrow and highlight graphics are absent from engineering
collections and original GEO-Export. Geometry stays in raw source-local
millimetres with recorded STRAKON, element and project transforms
unapplied. The engineering policies remain 1e-7 mm linear and Boolean
tolerance and 1 mm³ absolute volume comparison. No engineering approval
threshold is derived from the omission percentage. Conservative
qualification establishes geometric fidelity and quantified omission.
Structural and manufacturing approval are outside this milestone.

## Build and operational commands

GCC 15.2.0 (Ubuntu 15.2.0-16ubuntu1), C++20, CMake/CTest 4.2.3,
Ninja 1.13.2, Python 3.14.4, Qt 6.10.2, nlohmann/json 3.11.3 and OCCT
8.0.1 shared Release x86-64 were used. The host was Kubuntu on Ubuntu
26.04.1, Linux 7.0.0-44-generic, glibc 2.43-2ubuntu2.7 and libstdc++6
16-20260322-1ubuntu1. The local OCCT install has TBB and FreeType disabled.
Desktop qualification used Qt's xcb backend on XWayland 24.1.10 and
direct OpenGL 4.6, NVIDIA 580.196.07 on a GeForce RTX 3080 Ti.

The root declares `smd-parametric-occt` before the visualiser. Only the
visualiser links that target when both options are enabled. There is no
additional build option. When parametric processing is disabled the
visualiser omits all parametric controls and the optional preference.

Run from the task checkout. Set `output` to a fresh directory outside tracked
paths. The checked-out application has absolute sample and default export
paths, so it can be launched from any working directory.

```bash
sourceDir="$PWD"
output=/home/dhu/Projects/smdviewer/build/geo-vis-param-qualification
occt=/home/dhu/.local/opt/occt-8.0.1-visual
export LD_LIBRARY_PATH="$occt/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

for mode in A B C D E F; do
    case "$mode" in
        A) geometry=OFF; parametric=OFF; viewer=OFF ;;
        B) geometry=OFF; parametric=ON;  viewer=OFF ;;
        C) geometry=ON;  parametric=OFF; viewer=OFF ;;
        D) geometry=ON;  parametric=ON;  viewer=OFF ;;
        E) geometry=ON;  parametric=OFF; viewer=ON ;;
        F) geometry=ON;  parametric=ON;  viewer=ON ;;
    esac
    kernel=()
    if [[ "$geometry" == ON ]]; then
        kernel=(-DOpenCASCADE_DIR="$occt/lib/cmake/opencascade")
    fi
    cmake -S "$sourceDir" -B "$output/$mode" -G Ninja -DCMAKE_CXX_COMPILER=g++ \
        -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DSMD_BUILD_GEOMETRY="$geometry" \
        -DSMD_BUILD_PARAMETRIC="$parametric" -DSMD_BUILD_GEO_VISUALISER="$viewer" "${kernel[@]}"
    cmake --build "$output/$mode" --parallel 5
    env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir "$output/$mode" --output-on-failure -j 4
done

QT_QPA_PLATFORM=xcb "$output/F/geo-visualiser/geo-visualiser"
```

Require configure failures for the visualiser without geometry, OCCT,
Qt 6 and Linux X11. These are independent fresh negative controls.

```bash
cmake -S "$sourceDir" -B "$output/guard-geometry" -G Ninja -DSMD_BUILD_GEO_VISUALISER=ON
for dependency in OpenCASCADE Qt6 X11; do
    cmake -S "$sourceDir" -B "$output/guard-$dependency" -G Ninja \
        -DSMD_BUILD_GEOMETRY=ON -DSMD_BUILD_GEO_VISUALISER=ON \
        -DOpenCASCADE_DIR="$occt/lib/cmake/opencascade" \
        "-DCMAKE_DISABLE_FIND_PACKAGE_$dependency=ON"
done
```

Run the actual desktop suite from a supported XWayland or X11 session.
The parametric runner saves raw OCCT framebuffers and full window captures
with the corresponding rendered viewport. It isolates QSettings before
creating any window. The settings capture comes directly from the dialog.
All captures use the public sample corpus.

```bash
samples="$sourceDir/public/samples"
QT_QPA_PLATFORM=xcb "$output/F/geo-visualiser/smd-inspector-parametric-ui-tests" \
    "$samples" "$output/captures"

for config in E F; do
    inspector="$output/$config/geo-visualiser/smd-inspector-tests"
    for mode in render camera display open; do
        QT_QPA_PLATFORM=xcb "$inspector" "$samples" "--$mode"
    done
    QT_QPA_PLATFORM=xcb "$inspector" "$samples" --export \
        "$output/$config/libgeometry/smd-export-qualification-tests"
done
```

For standalone WASM, provision the locked Node dependencies and use the
installed Emscripten 4.0.20 SDK with a writable cache.

```bash
source /home/dhu/Tools/emsdk/emsdk_env.sh
export EM_CACHE="$output/emscripten-cache"
npm run build:wasm
npm run test:wasm -- "$output/A/libsmd/smd-extract"
npm run test:wasm-build

# Both native-only requests must fail at the root with Emscripten.
for mode in GEOMETRY PARAMETRIC; do
    emcmake cmake -S "$sourceDir" -B "$output/guard-wasm-$mode" "-DSMD_BUILD_$mode=ON"
done
```

## Primary Linux results

| Release configuration | CTests |
| --- | ---: |
| A · Parser only | 2/2 |
| B · Dependency-free parametric | 3/3 |
| C · Headless geometry | 21/21 |
| D · Complete headless parametric | 96/96 |
| E · Geometry-only visualiser | 24/24 |
| F · Parametric visualiser | 101/101 |

The CMake caches and dynamic linkage for headless A–D expose no Qt,
OpenGL, X11 or OCCT visualisation dependency. The four configure controls
failed with the expected diagnostics. The WASM build passed on Emscripten
4.0.20, Node 22.22.1 and npm 9.2.0. All 105 ABI checks and two Vite build
guards passed. Both root Emscripten requests for native modules failed with
their expected diagnostics. Browser production source and sample fixture
bytes match the starting tree.

The adapter test covers P01–P16, P19–P21, P24–P25 and P27–P28.
It checks profile corners and extrusion tips from independent
coordinates in all three frames, measured profile area, actual arrow
edges, identity and geometry preservation, and original export
re-import. The offscreen Qt application-state suite covers S01–S19,
P19–P23 and failed Open with a previously qualified conservative model.
The geometry-only application and settings tests check S20. The desktop
suite adds P12–P18, P19–P24 and P26 using actual selection owners, hover and
pixel assertions, plus the representative captures. The predecessor
desktop runner also exercised original view-cube directions, navigation,
topological picking, settings, Open and Export.

The new xcb/OpenGL suite passed at the active desktop's 1.5× pixel ratio.
The predecessor desktop gate is partial (AC-49). Desktop Export passed in
both viewer builds. The geometry-only Display and Open runners passed in
an earlier native run, then later runs of both builds and of the untouched
GEO-06 baseline hit the same drawable-exposure and file-dialog assertions.
At 1.5×, the original Camera/Render path also stopped at
`scale bar matches known projected distance`. At 1×
(`QT_SCALE_FACTOR=0.6666666666666666` on this 1.5× session), the camera
suite passed the scale-bar check and stopped at
`retreated B end boundary stays inside viewport`. Separate builds of the
exact starting commit reproduced both camera assertions. The
supplementary Xvfb display and Open runs also encountered renderer or
focus assertions. No predecessor camera or navigation assertions were
relaxed. Native logs, baseline comparisons and captures are in the
qualification directory above.

| GEO-06 registry case | A/R | Viewer adapter outcome |
| --- | ---: | --- |
| plain | 0/0 | Exact |
| pocket | 0/1 | Exact |
| corbel | 1/0 | Exact |
| half-corbel | 1/0 | Exact |
| pocket-corbel | 1/1 | Exact |
| four-sides | 9/0 | Exact, with the non-nominal +Y length of approximately 480.000055 mm |
| pocket-two-sides | 2/1 | Exact |
| S6, exact-only | 2/1 | Missing authorization for `R[0]`, shown as Authorization Required under D17 |
| S6, individually authorized | 2/1 | Conservative |
| pocket-head-cut | 2/2 | Rejected, unsupported addition |
| crane-corbels | 2/1 | Rejected, unsupported additions |
| head-cut-variable | 3/1 | Rejected, unsupported additions |
| stepped-head | 6/1 | Missing authorization for stepped reduction, shown as Authorization Required under D17 |
| wide-head | 2/0 | Rejected, unsupported additions |

The seven exact runs and authorized S6 checked presentation constituent
counts and reference correspondence. For S6 the exact-reference reduction
was 51,300,000 mm³ and the envelope was 56,430,000 mm³. The actual whole
and individual omission displays each contained two separately checked
2,565,000 mm³ triangular prisms, totaling 5,130,000 mm³ with 20 mm
lateral omission per side. The original whole-element volume was
2,937,450,000 mm³ and the regenerated volume was 2,932,320,000 mm³.
The omission was approximately 0.174641% of the original volume.
Withdrawal and reopening the same file cleared the authorization. The extra corner-pocket head-cut specimen remains
outside the authorized matrix. Observed standalone conversion times
were approximately 0.15–3.45 s for the exact positives and 1.04 s for
authorized S6 on this host.

| Capture | Recorded view |
| --- | --- |
| C01 | Original plain principal. |
| C02 | Principal prism, generating profile and full vector. |
| C03 | Profile and vector with constituent bodies off, plus a selected view. |
| C04 | Combined original principal and coincident parametric overlay. |
| C05 | Qualified principal, addition and reduction. |
| C06 | Isolated addition selected in the tree. |
| C07 | Regenerated physical solid. |
| C08 | S6 regenerated with omissions and detail of the isolated omission bodies. |
| C09 | Conservative reduction parameters and qualification status. |
| C10 | Parametrise on Load checkbox in the Settings dialogue. |
| C11 | Original D01–D16 capture of the exact-only S6 failure. Under D17 use R02-01 for the authorization-required status. |

## Acceptance matrix

This matrix records the primary Linux implementation handover and its
predecessor limitations. At that handover, independent source review,
manual operator acceptance and supplementary Windows qualification were
still pending. Initial colours, transparency, arrowhead sizing and
control placement were open to operator feedback. The
[consolidated acceptance record](#independent-review-and-accepted-qualification)
records the subsequent disposition.

| AC | Result and evidence |
| --- | --- |
| 01 | Pass. Live GitHub main, exact commit/tree, worktrees, compiler, OCCT, Qt and desktop verified. |
| 02 | Pass. Existing native inspector hosts the read-only presentation. |
| 03 | Pass. Translation, regeneration, qualification and constituent solid creation call existing APIs. |
| 04 | Pass. Manual button exercised in both Qt suites. |
| 05 | Pass. Result withheld for translation/qualification failure. |
| 06 | Pass. Original representation and predecessor controls exercised. |
| 07 | Pass. C04 and coincident-layer selection. |
| 08 | Pass. C02/C03/C05 and viewport object assertions. |
| 09 | Pass. C07 and single `Sp` foreground assertion. |
| 10 | Pass. Each role's switch exercised independently. |
| 11 | Pass. Body, profile, vector and label visibility exercised independently. |
| 12 | Pass. C06 and S6 reduction isolation with individual omissions. |
| 13 | Pass. Independent +Z corners, area and C02/C03. |
| 14 | Pass. Independent +X/+Y corners and area for additions and reductions. |
| 15 | Pass. True origin, tip and wing endpoint assertions. |
| 16 | Pass. Right-handed frames, nonzero principal origin and once-applied feature translation. |
| 17 | Pass. Non-nominal synthetic values and four-sides +Y extrusion retained. |
| 18 | Pass. Read-only dock and C09. |
| 19 | Pass. Parameter-derived text checks and actual viewport hover. |
| 20 | Pass. Tree to visible graphics and graphics to tree. |
| 21 | Pass. Explicit original selection target and existing topology modes. |
| 22 | Pass. Combined uses separate original and parametric picking identities at the same point. |
| 23 | Pass. Exact report, residuals and bounded-face coverage checked. |
| 24 | Pass. S6 whole and individual qualification evidence. |
| 25 | Pass. Exact-only S6 with original rendered, Open and Export preserved. |
| 26 | Pass. Current original R inspectable before explicit confirmation. |
| 27 | Pass. Automatic exact-only S6 withholds qualified presentation until individual authorization. |
| 28 | Pass. Withdrawal invalidates the model in either mode. |
| 29 | Pass. Actual qualified S6 whole and isolated omission meshes rendered. |
| 30 | Pass. Missing preference defaults OFF. |
| 31 | Pass. Accepted preference changes update button visibility. |
| 32 | Pass. Successful new and startup loads trigger automatic conversion. |
| 33 | Pass. Both paths call the same panel conversion and adapter. |
| 34 | Pass. Independent QSettings reload, new window and accepted defaults. |
| 35 | Pass. Cancel from both opening states preserves preference and model. |
| 36 | Pass. New and same-file loads clear model and authorization. |
| 37 | Pass. Failed Open retains original, conservative model and authorization. |
| 38 | Pass. New original survives failed automatic conversion. |
| 39 | Pass. Original and qualified BREP snapshots preserved through preparation and OpenGL rendering. |
| 40 | Pass. Original export re-import and GEO-Export regressions, including conservative S vs Sp control. |
| 41 | Pass. Six Release configurations qualified with actual CTest counts. |
| 42 | Pass. Headless CMake discovery and linkage checked. |
| 43 | Pass. Geometry-only CTests and desktop control checks. |
| 44 | Pass. Browser source unchanged and standalone WASM checks passed. |
| 45 | Pass. Seven exact specimens reproduced by the viewer adapter. |
| 46 | Pass. Authorized S6, two independent omission prism checks and amber framebuffer evidence. |
| 47 | Pass. Unauthorized S6 and all five predecessor rejections reproduced. |
| 48 | Pass. Adapter, Qt lifecycle, geometry-only absence and new desktop controls. |
| 49 | Partial. Native CTests, new xcb/OpenGL suite and both desktop Export runs passed. Existing camera, drawable-exposure and file-dialog assertions reproduced on the unchanged baseline, as detailed above. |
| 50 | Pass. Reproduction and operator workflow documented, actual frames recorded. |

## R02 — Informed conservative authorization

R02 started from development commit
`8d6bffc49c8429e8eaa5945ee7350c5e47f98422` on `codex/geo-vis-param`.
The engineering libraries and external contracts are unchanged.

The adapter classifies the actual translation result using
`FeatureFailure::MissingAuthorization`. When all reported feature failures
are missing reduction approvals, it constructs a separate temporary
`FeatureInputs` authorization vector containing the real approvals and the
pending references. It runs the existing translation, regeneration and
complete qualification APIs on that vector. This assesses the collection,
including envelope overlap and other GEO-06 admissibility checks. For each
pending original `FeatureReference`, it retains the referenced parameters,
`ConservativeReductionReport`, regenerated envelope and individual omission
solids. The complete diagnostic model and its whole-element qualification
remain local to the call. Fatal diagnostics withhold proposals and retain
the failed stage and references.

The request shows dimensions and volumes from that evidence. The increase
is `100 × V(Oi) / V(Ri)`, relative to the original reduction. It has a
different denominator from the qualified whole-element omission reported
after approval. S6 proposes a 220 × 855 mm profile extruded 300 mm in +Y.
The original reduction is 51,300,000 mm³ and the envelope is 56,430,000 mm³.
The increase is 10.000%, or 5,130,000 mm³ in two triangular prisms of
2,565,000 mm³ each. The maximum lateral omission is 20 mm on each side.

The preview uses private copies of the actual original solid, regenerated
envelope and returned omission solids in a separate viewport. Its banner
reads **PREVIEW — NOT AUTHORIZED**. It has independent layer visibility
and does not affect the original camera, picking owners or export.
A successful document change closes the request and preview and clears
grants. Decline retains the pending state and requires operator action
to reopen. After approval or withdrawal, complete qualification runs
against the new set of actual grants. Any remaining requests can be
reviewed individually in the dock.

### R02 Linux qualification and captures

The Release checks reused the toolchain above and the D, E and F
configurations from the reproduction loop, using
`/home/dhu/Projects/smdviewer/build/geo-vis-param-r02-qualification`
as `output`. The headless parametric, geometry-only visualiser and
extended visualiser suites passed 96/96, 24/24 and 101/101 CTests respectively.
The two extended visualiser suites also exercise S6 and the predecessor
registry, disjoint and overlapping synthetic envelopes, mixed fatal
diagnostics, unavailable offscreen rendering and successful document
replacement while the authorization dialog and preview are open.

Use the same xcb desktop runner with the R02 output directory to reproduce
these captures. The actual OpenGL captures include visible cyan original
and amber omission pixels. The desktop checks compare the pre- and
post-preview original export payload byte-for-byte and verify camera
and original solid preservation. The existing xcb desktop Export regression
passed in both visualiser builds.

| Capture | Running application |
| --- | --- |
| `R02-01-authorization-required.png` | Amber status and usable original geometry after decline. |
| `R02-02-authorization-request.png` | S6 request with measured dimensions, volumes, percentage and lateral evidence. |
| `R02-03-unauthorized-preview.png` | Live original, transparent envelope and amber omission geometry. |
| `R02-04-authorized-conservative.png` | Regenerated solid with actual conservative qualification and omission display. |

Launch the R02 build using the xcb command above with the R02 output path.
The original AC-49 predecessor desktop limitations remained open after
the R02 implementation replay. Subsequent acceptance and Windows evidence
are recorded below.

| R02 AC | Evidence |
| --- | --- |
| 01 | Pass. Amber Authorization Required on typed missing approvals. |
| 02 | Pass. Actual current specimen and original `R[0]` in the request. |
| 03 | Pass. Library-derived 220 × 855 mm, +Y, 300 mm. |
| 04 | Pass. Original, envelope and additional omission volumes in mm³. |
| 05 | Pass. 10.000% increase relative to the original reduction. |
| 06 | Pass. Two bodies, individual volumes and both lateral offsets. |
| 07 | Pass. Private original, envelope and two independently checked triangular prisms. |
| 08 | Pass. Separate xcb viewport and visible “PREVIEW — NOT AUTHORIZED” banner. |
| 09 | Pass. Preview, close and Decline preserve empty grants and usable original. |
| 10 | Pass. Explicit approval runs the same complete qualification and requires success for Conservative. |
| 11 | Pass. Automatic load and manual Parametrise present the same evidence. |
| 12 | Pass. Real document replacement closes open dialogs, discards pending previews and clears grants. |
| 13 | Pass. Mixed missing/fatal and overlapping synthetic collections withhold requests and keep diagnostics. |
| 14 | Pass. Geometry snapshots, original export bytes and engineering library identity preserved. |
| 15 | Pass. Applicable automated suites and real R02 rendering passed. AC-49 predecessor desktop limitations are recorded above. |

## Independent review and accepted qualification

| Qualified implementation | Identity |
| --- | --- |
| Branch | `codex/geo-vis-param` |
| Commit | `0bcd299ea8ab1df34ad11e94fbaa6e9668afcb28` |
| Tree | `92925b67fb8a340d82bea901d695dcd57db01edb` |

- **R01 supervisory source review.** The independent source review was
  completed and accepted by the project owner. D01–D17 are accepted.
  [Qualified implementation](https://github.com/BIBimDev/smdviewer/commit/0bcd299ea8ab1df34ad11e94fbaa6e9668afcb28)
- **Primary Linux implementation and operator acceptance.** Both are
  complete. The implementation and R02 records above preserve the automated
  and actual desktop evidence. Operator acceptance is recorded separately
  from those automated runs.
- **Linux AC-49.** The project owner explicitly accepted the documented
  PARTIAL result for closure. The scale-bar projection, camera retreat and
  viewport framing, drawable exposure and file-dialog assertions remain
  as recorded in [Primary Linux results](#primary-linux-results). The
  predecessor failures were reproduced on the unchanged GEO-06 baseline.
  The acceptance applies to this milestone and carries no general waiver
  for future visualiser regressions.
- **Supplementary Windows technical qualification.** The submitted
  Windows x64/MSVC report for the qualified implementation records
  25/25 acceptance criteria, 247/247 CTests and a pass in actual desktop
  OpenGL over RDP. Physical-console testing and separate Windows operator
  acceptance remain unestablished. INT01 carries forward the submitted
  Windows results through verified non-documentation tree identity.

## INT01 integration qualification

The 2026-12-05 replay used the clean development worktree at the qualified
implementation. Local and live refs matched the expected GEO-06 integration
baseline and GEO-VIS-PARAM implementation before work began. The development
branch was two commits ahead and zero behind. [GEO-06 integration PR](https://github.com/BIBimDev/smdviewer/pull/29)

The replay used Kubuntu x86-64 on Ubuntu 26.04.1, kernel 7.0.0-44-generic,
GCC 15.2.0 in C++20 mode, CMake/CTest 4.2.3, Ninja 1.13.2, Python 3.14.4,
OCCT 8.0.1 exactly (shared Release), Qt 6.10.2 and nlohmann/json 3.11.3.
It used the Release configure, build and CTest commands in
[Build and operational commands](#build-and-operational-commands), with
fresh directories for each configuration. The source was
`build/geo-vis-param-src` and the output was
`build/geo-vis-param-int01.Y8V6RX` under the primary checkout.

| Release configuration | INT01 CTests |
| --- | ---: |
| A · Parser only | 2/2 |
| B · Dependency-free parametric | 3/3 |
| C · Headless geometry | 21/21 |
| D · Complete headless parametric | 96/96 |
| E · Geometry-only visualiser | 24/24 |
| F · Parametric visualiser | 101/101 |
| **Total** | **247/247** |

The F suite includes `inspector-parametric-adapter` and
`inspector-parametric-lifecycle`. A–D CMake caches and dynamic linkage
confirmed headless isolation from Qt, OpenGL, X11 and OCCT visualization.
A and B also showed no OCCT or nlohmann/json dependency. All four native
negative configure controls rejected with the expected diagnostics.

The parametric desktop runner and the existing E and F `--export`
runners passed on the active xcb/XWayland display with direct NVIDIA
OpenGL 4.6 (RTX 3080 Ti, driver 580.196.07). The parametric runner
saved framebuffer and window captures. The established predecessor
Camera/Render, Display and Open paths behind AC-49 were outside this
targeted replay. Their earlier evidence and PARTIAL disposition remain
recorded in [Primary Linux results](#primary-linux-results).

Only documentation differs from the qualified implementation. All
non-documentation paths, including native sources, CMake files, tests,
specimens, browser production and standalone WASM files, retain their
qualified bytes and Git modes. The standalone WASM build, 105 ABI checks
and two Vite build guards remain prior evidence carried forward by
identity. INT01 replayed the native matrix and targeted Linux desktop
suites. The submitted Windows results remain separate qualification
evidence.

## Formal integration gate

Closure requires independent supervisory review of the exact INT01
candidate, explicit project-owner merge authorization, successful
integration and verification of the synchronized `main` refs. The owner
acceptance of Linux AC-49 as PARTIAL remains part of the closure record.
GEO-07 and GEO-08 require separate architecture and implementation
assignments. [Development roadmap](smdviewer-Development-Roadmap-20261205.md),
[GEO-07/08 engineering scope](GEO-07-08-Engineering-Scope-20261205.md)
