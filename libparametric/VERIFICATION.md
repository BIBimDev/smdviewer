# GEO-04 — Implementation and local verification

## Review state

Task GEO-04 was implemented on `codex/geo-04-parametric-principal-body`.
On 2026-11-28, the task branch and fetched `origin/main` both pointed to the
accepted baseline `8156330d240152180751adad5efca77a9fc64a2d`. The implementation
was already present as local changes to four tracked files and the untracked
`libparametric/` tree. The verification audited that working tree and ran the
A–G build and test matrix from fresh directories. SHA-256 checks before and
after verification confirmed that `.vscode/settings.json` and
`docs/GEO-EXPORT-LEDGER.md` retained their original untracked bytes.

On 2026-11-30, those verified files were committed as
`6987c1099bd854e0e38a9b4f7b475be9904e8678` and submitted for independent review.
Fresh Release repeats passed C (3/3) and D (30/30) at submission. The original
A–G results below record the 2026-11-28 runs. Evidence for the review follow-up
appears under [PR #25 review follow-up](#pr-25-review-follow-up). Project-owner
integration authorization is pending. [PR #25](https://github.com/BIBimDev/smdviewer/pull/25)

| Files | Implementation |
| --- | --- |
| Root `CMakeLists.txt` | Opt-in `SMD_BUILD_PARAMETRIC` and explicit Emscripten rejection |
| `libgeometry/CMakeLists.txt` | The optional adapter and viewer share the imported OCCT targets and exact version checks |
| `libgeometry/include/smd_geometry/boolean_decomposition.hpp` and `libgeometry/src/boolean_decomposition.cpp` | Deep-copy entry points `verifySolidEquivalence()` and `validatedSolidVolumeMm3()` reuse GEO-03B machinery |
| `libparametric/CMakeLists.txt` | Two static libraries and nine CTests, with the adapter and its tests conditional on geometry |
| `libparametric/include/smd_parametric/{rectangular_prism,classification}.hpp` and `libparametric/src/{rectangular_prism,classification}.cpp` | Typed values, validation, analytical quantities and basename classification |
| `libparametric/src/rectangular_prism_detail.hpp` | Shared private canonical-placement arithmetic |
| `libparametric/include/smd_parametric/occt_adapter.hpp` and `libparametric/src/occt_adapter.cpp` | `recoverRectangularPrism()`, `regenerateRectangularPrism()` and `qualifyRectangularPrism()` |
| `libparametric/tests/{parametric_tests,parametric_geometry_tests}.cpp` | Contract, fixture, geometric rejection, independence and preservation coverage |
| `libparametric/{README,VERIFICATION}.md` | Public usage and review evidence |

The contract target links only the standard runtime. The OCCT adapter links
the contract and `smd-geometry`, which uses the native parser and modeling
toolkits along with JSON for existing persistence. Git comparisons against
the accepted baseline reported zero changes in the parser, viewer sources, WASM
tools, fixtures, recognition, persistence and existing assertions. [Public interfaces](README.md)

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
[GEO-Export viewer limitations](../docs/GEO-EXPORT.md#10-known-limitations)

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

## Reproduction commands

Run the native Release commands from the root of the GEO-04 task branch.
The baseline builds use an archive of the accepted integration SHA. The
implementation builds use the current checkout, including any local review
fixes. To reproduce the original submitted implementation, use a checkout at
`6987c1099bd854e0e38a9b4f7b475be9904e8678`. The JSON dependency is provisioned
locally from the same Ubuntu package used in the original runs.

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

## Acceptance-criteria assessment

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
in individual specimen medians ranged from 21.066 to 23.282 ms.

## Limitations and decisions for review

Review the two narrowly scoped additions to the GEO-03B interface, the
malformed-basename policy and the adapter's measurement evidence. The helper
`validatedSolidVolumeMm3()` lets recovery and regeneration reuse connected
solid validation independently of the comparison. The private placement
header shares the same coordinate arithmetic between the contract and the
adapter. Malformed names include ASCII control characters and the portable
basename exclusions `<>:"/\|?*`.

Verification covers the six specified specimens and synthetic controls under
OCCT 8.0.1 and the approved tolerances. Windows/MSVC and manual desktop
operator qualification remain outstanding. The permanent acceptance record
is for the project-owner closure step after independent review.
