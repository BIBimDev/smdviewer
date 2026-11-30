# GEO-04 — Implementation and local verification

## Review state

Task GEO-04 was implemented on `codex/geo-04-parametric-principal-body`.
The starting baseline, fetched `origin/main` and current committed HEAD are
all `8156330d240152180751adad5efca77a9fc64a2d`. The 2026-11-28 verification
started with the GEO-04 implementation already present on the task branch.
It audited those changes and reproduced the build and test matrix from fresh
directories. The implementation and review evidence are working-tree changes.
Git shows four tracked files modified and the new `libparametric/` tree
untracked. Before-and-after SHA-256 checks confirm the
pre-existing untracked `.vscode/settings.json` and
`docs/GEO-EXPORT-LEDGER.md` retain their original bytes. Independent review
and project-owner integration authorization are pending.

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
HEAD reported zero changes in the parser, viewer sources, WASM tools, fixtures,
recognition, persistence and existing assertions. [Public interfaces](README.md)

## Build and test results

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
  after deliberate rejection. Fixture files were verified against HEAD.

## Reproduction commands

Native Release commands from the repository root. Use empty build directories.
The existing JSON dependency was provisioned locally from the named Ubuntu
package. CMake used the supplied package paths.

```bash
git fetch origin main
git rev-parse HEAD FETCH_HEAD origin/main
git status --porcelain=v1 --untracked-files=all

task=$(mktemp -d /tmp/smd-geo04-review.XXXXXX)
(mkdir "$task/baseline" && git archive HEAD | tar -x -C "$task/baseline")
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
run_native A "$PWD" OFF OFF OFF 4
run_native B "$PWD" OFF ON OFF 6
run_native C "$PWD" ON OFF OFF 4
run_native D "$PWD" ON ON OFF 6
run_native E "$PWD" OFF ON ON 6
run_native F "$PWD" ON ON ON 6

ninja -C "$task/C" -t commands smd-parametric-tests
ninja -C "$task/C" -t deps
ldd "$task/A/libsmd/smd-extract"
ldd "$task/C/libsmd/smd-extract"
ldd "$task/C/libparametric/smd-parametric-tests"
LD_LIBRARY_PATH="$occt/lib" ldd "$task/D/libparametric/smd-parametric-geometry-tests"
rg 'COL_.*inputs preserved' "$task"/{D,F}/Testing/Temporary/LastTest.log
diff -qr "$task/baseline/public/samples" public/samples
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
run_viewer_smoke E "$PWD/public/samples" 116
run_viewer_smoke F "$PWD/public/samples" 117
```

For WASM, G used an isolated copy of the source and the locked installed npm
dependencies. Both source copies started from `git archive HEAD`. The root
CMake configuration under test was copied over the archive for G. Generated
assets were written to the copies.

```bash
repo=$PWD
mkdir "$task/baseline-wasm" "$task/wasm"
git archive HEAD | tar -x -C "$task/baseline-wasm"
git archive HEAD | tar -x -C "$task/wasm"
cp CMakeLists.txt "$task/wasm/"
ln -s "$PWD/node_modules" "$task/baseline-wasm/node_modules"
ln -s "$PWD/node_modules" "$task/wasm/node_modules"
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
# Expected nonzero exit and GEO-04 native-toolchain diagnostic
emcmake cmake -S . -B build/reject-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release -DSMD_BUILD_PARAMETRIC=ON
for asset in smd-parser.mjs smd-parser.wasm; do
    cmp "$task/baseline-wasm/public/wasm/$asset" "public/wasm/$asset"
    cmp "public/wasm/$asset" "build/root-wasm/libsmd/$asset"
done
cmp "$task/baseline-wasm/public/wasm/build.json" public/wasm/build.json
npm run test:wasm -- "$task/A/libsmd/smd-extract"
npm run test:wasm-build
npm run build -- --base=/smd-test/

mkdir "$task/npm-dependencies"
cp -a --reflink=auto "$repo/node_modules/." "$task/npm-dependencies/"
unlink "$task/wasm/node_modules"
mv "$task/npm-dependencies" "$task/wasm/node_modules"
```

Start the three local-only servers from `$task/wasm` in separate terminals,
then run the Firefox harness from the repository root. The browser run used
a private copy of `node_modules` in `$task/wasm` to keep Vite's caches
outside the checkout. The original fixture paths were visible to Firefox Snap.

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
