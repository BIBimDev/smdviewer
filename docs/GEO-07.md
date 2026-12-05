# GEO-07A — Exact rectangular constructive subdivision

GEO-07A implements and qualifies the independent native geometry core on
Linux. The task branch is `codex/geo-07a-exact-subdivision`. The starting
`main` commit was `83291e125c39f1ba590f3174206459a275a1a3a3` with tree
`81b927a50fc39703fa1a1818eebabb96c07e339a`. The local branch,
`origin/main` and live GitHub `main` agreed before the isolated worktree
was created. Independent supervisory review and supplementary Windows
qualification are pending. [PR #30 integration baseline](https://github.com/BIBimDev/smdviewer/pull/30)

## Investigation and architectural decisions

The owner accepted GEO-07-INV01. On the unchanged stepped-head specimen
the native GEO-00 through GEO-03 pipeline produced six additions and one
connected reduction. INV01 independently qualified two manually specified
partitions, P2 and P3. Both translated and regenerated exactly through the
existing GEO-05 and GEO-06 APIs against original `S`. The investigation
proved the two-box minimum unique for the measured rectilinear set. The
previous envelope contained an additional 52,848,009.221436299 mm³ of
reduction material. The investigation used an independent geometric
envelope comparison without a GEO-05-D12 authorization.

The reviewed archive is `GEO-07-INV01-review-20261205.tar.gz`, SHA-256
`eee5e2417bb20095e22b46c5ab0f0a5e436a4bf55253f272941d4319946ade06`.
It contains the investigation report, probe and qualification logs.
The GEO-07A specimen test now computes the partition from geometry.
[Engineering scope](GEO-07-08-Engineering-Scope-20261205.md)

| Decision | Owner-accepted principle |
| --- | --- |
| D01 | Preserve the authoritative GEO-03 residuals. Subdivision produces derived solids. |
| D02 | Require valid positive-volume rectangular children inside the parent, disjoint interiors, and independently establish exact union equivalence. |
| D03 | Give direct rectangular interpretation precedence. Distinguish unsupported, invalid, numerical and kernel outcomes. Engineering orchestration follows in GEO-07B. |

| Decision | Restricted GEO-07A implementation |
| --- | --- |
| D04 | Validate a connected, outward solid with axis-normal planar faces and straight, axis-aligned boundary edges. Permit exterior face splits on the same plane. |
| D05 | Use the exact sorted coordinates of the actual boundary planes for the nonuniform grid. |
| D06 | Prove minimum child count over every occupied rectangular box in this grid, including non-maximal boxes. |
| D07 | Among equally minimal covers choose the lexicographically least sorted sequence of `(xmin, ymin, zmin, xmax, ymax, zmax)`. Return children in that order. |
| D08 | Bound cells, potential boxes and visited search nodes through deterministic options. |
| D09 | Separate occupancy and candidate enumeration, exact cover and OCCT partition qualification. |
| D10 | Keep the core in `libgeometry` with the existing native modeling dependencies. |

## Native API and numerical policy

[rectangular_subdivision.hpp](../libgeometry/include/smd_geometry/rectangular_subdivision.hpp)
provides two operations in `smd_geometry`.

| Operation | Contract |
| --- | --- |
| `subdivideRectilinearSolid(parent, options)` | Returns a typed outcome, diagnostic for rejection, three sorted coordinate vectors and search statistics. `partition` is present only for `AlreadyRectangular` or `ExactSubdivision` after independent qualification. |
| `qualifyRectangularPartition(parent, children)` | Checks actual child solids and declared bounds in input order, independently of any subdivision call. Returns child and union evidence or throws `RectangularSubdivisionError` with a typed outcome. A manually chosen interior split may be supplied for qualification. |

Failure outcomes are `UnsupportedGeometry`, `InvalidInput`,
`NumericalInconclusive`, `ResourceLimit`, `QualificationFailure` and
`KernelFailure`. A completed search can establish its combinatorial
minimum before a subsequent geometric check fails. Only the engaged
`partition` carries accepted children. Evidence includes individual
analytical and measured child volumes, box equivalence, containment and
disjointness counts, analytical and measured child totals, measured parent
and union volumes, both directed residual counts and bounded-face coverage
for the parent and union.

Coordinates are source-local millimetres. Recorded STRAKON, element and
project transforms remain unapplied. Axis direction, the transverse
coordinates of line vertices and the normal coordinates of face vertices
must agree with the analytic boundary planes and lines. Edge trims are
checked against their finite longitudinal vertex range at the fixed
`1e-7 mm` linear tolerance. Coplanar splits contribute their existing
plane coordinate once. Exact equal coordinates, including the two signs of
zero, are the same coordinate. Close distinct coordinates keep their
values. Non-axis-aligned edges or nonplanar faces, including curved and
inclined geometry, are outside the supported domain.

Each consecutive interval requires a representable midpoint that is more
than `1e-7 mm` from both bounds. ON, UNKNOWN and any other state besides
IN and OUT reject classification as inconclusive. Box construction verifies
that OCCT preserved the exact declared coordinates. An arithmetic loss of a
declared bound or inconsistent line or plane coordinates can therefore
produce `NumericalInconclusive` even for an otherwise valid solid. Enclosed
orthogonal voids can qualify when the grid, search and OCCT comparisons
succeed. Parent classification uses a deep copy. Shared volume validation,
Boolean and equivalence operations independently copy their operands.

The linear and Boolean tolerances are `1e-7 mm`. The `1 mm³` absolute
comparison applies to volume agreement. Detected residual solids and
positive-volume overlaps fail independently of volume. There is no
healing, snapping, rounding, geometrical fitting or tolerance retry.

## Algorithm and minimum proof

1. Validate and inspect the parent. For `nx`, `ny`, `nz` consecutive
   intervals, the elementary grid contains `nx × ny × nz` open cells.
   Every supported bounded face lies in a grid plane. Each cell interior
   is connected and disjoint from the boundary, so its material state is
   constant. Classify one strict midpoint using OCCT and count IN and OUT.
2. For each axis use every ordered lower–upper pair from its sorted
   boundary coordinates. The product of the three pair counts gives the
   potential box count. Enumerate all boxes in bounds order. A box is
   admissible precisely when all cells it spans are occupied. A one-cell
   grid has one possible cover and goes directly to geometric
   qualification.
3. Index candidate boxes by the occupied cells they cover. At each search
   node choose an uncovered cell. The fixed order starts with lower initial
   incidence counts and breaks equal counts by grid order. Branch over
   every candidate containing that cell and disjoint from the current
   cover. Every exact cover extending the current selection must cover this
   cell exactly once, so these branches exhaust the feasible completions.
4. If `r` cells remain and the largest candidate covers `m` cells, at
   least `ceil(r/m)` further boxes are necessary. Prune when the selected
   count plus this lower bound exceeds the current best count. Equality
   remains searchable. At each feasible leaf compare sorted candidate IDs,
   which follow bounds order, and retain the earliest equal minimum.
   The tie indicator records multiple covers at the final minimum. The
   minimum is established **only within the supported boundary-coordinate
   grid**.

The options default to 512 elementary cells, 50,000 potential boxes
and 250,000 search nodes. The cell and box products are checked before
grid allocation and candidate enumeration. The limits cap sampling,
enumeration and search work separately and are inclusive. Every entered
search node counts once, including leaves and pruned nodes. Exhaustion
returns `ResourceLimit` and withholds any incumbent. A direct rectangle
uses grid and candidate limits and consumes zero search nodes.

For `N` elementary cells and `P` potential boxes, the enumeration
examines at most `P × N` cell memberships. Candidate and search incidence
storage is proportional to admissible memberships. Exact cover has
exponential worst-case search and uses at most `N` nested choices.
Qualification performs a quadratic number of pair checks in the returned
child count, with kernel cost depending on the geometry. The default
limits are initial engineering budgets. Host timing is outside the
termination policy.

## Independent geometric qualification

- Validate the parent and each child with `validatedSolidVolumeMm3()`.
  Measure each child's plane bounds and confirm they match its declaration.
  Compare its analytical and measured volume and use
  `verifySolidEquivalence()` against a fresh bound-defined box.
- Test exact interval intersection for the declared and measured box bounds,
  including intersections thinner than Boolean fuzz. For each remaining
  pair, require empty `commonSolidMaterial()`. Check that distinct
  parent and child planes admit reliable interior clearance before
  union equivalence so near-coincident gaps remain explicit.
- Require empty `directedSolidDifference(child, parent)` for each child.
  Use `fuseSolidMaterial()` over the full collection and require a single
  valid connected resulting solid. Independently qualify that union against
  the parent with `verifySolidEquivalence()`, including both directed
  cuts and coverage of the bounded external faces in both directions.
  Compare the measured parent, measured union and analytical and measured
  child sums. Internal partition faces are excluded from parent coverage.

## Stepped-head specimen

The unchanged `COL_STEPPED-HEAD_3-SIDES_DOUBLE-CORBEL.smd` has Git blob
`bccd01c441c53f188bb2178bbdd0d6db1eea8195` and SHA-256
`1c7d57995ee6dc9ac581d09a5c3e04f3acf36f786632f2509a2198ec973f7f5d`.
The original parent `R[0]` measured 96,991,912.462084949 mm³. The
algorithm returned the following exact coordinate collections.

| Axis | Coordinates in mm |
| --- | --- |
| X | −225, −25, 225 |
| Y | −225, 25, 225 |
| Z | 13050, 13515, 13789.950230535907 |

The 2 × 2 × 2 grid had five occupied and three empty cells.
The enumerator examined all 27 potential boxes and retained 11 admissible
boxes. The search visited 20 nodes and established a unique two-child minimum
within this grid.

| Child | Minimum (X, Y, Z) | Maximum (X, Y, Z) | Analytical volume (mm³) | Measured volume (mm³) |
| --- | --- | --- | ---: | ---: |
| 1 | (−225, −225, 13050) | (225, 25, 13789.950230535907) | 83244400.935289577 | 83244400.935289577 |
| 2 | (−25, 25, 13515) | (225, 225, 13789.950230535907) | 13747511.526795371 | 13747511.526795371 |

Each child passed containment and its independent box comparison with zero
directed residual solids and 6/6 covered faces in each direction. The sole
pair was disjoint in solid material. The connected union measured
96,991,912.462084934 mm³, with zero directed residual solids on both sides
and full bounded-face coverage of 9/9 parent and 11/11 union faces.

The regression-only compatibility test supplied the two generated reductions
with empty face-history vectors, all six original additions and an empty
authorization span. GEO-05 produced the complete exact model. Parameter-only
GEO-06 regeneration measured 2,899,098,009.2214365 mm³. Independent GEO-06
qualification against original `S` returned Exact, with 0/0 residuals,
34/34 source faces and 46/46 regenerated faces covered, and 0 mm³ additional
concrete omission. Original `S`, `B`, additions and reduction passed
before/after B-rep preservation checks.
[GEO-05](GEO-05.md), [GEO-06](GEO-06.md)

## Synthetic qualification

| Case | Result |
| --- | --- |
| A | Direct rectangular interpretation with one child and zero search nodes. |
| B | Coplanar exterior face splits recognized as a single box and qualified bidirectionally. |
| C | Both two-box L-shaped alternatives qualified. The algorithm proved the minimum and selected the lexicographically first sequence. |
| D | Three-dimensional stepped solid qualified with three children. |
| E | Three shared-face children independently qualified. Parent and child B-rep snapshots and topology flags agreed. |
| F | Reordered topology yielded the same coordinates, minimum, tie decision, child order and search count. |
| G | Translated nonnominal source-local coordinates and placements preserved. |
| H | Orthogonal enclosed void qualified with six children. The 27-cell grid retained exactly one empty cell. |
| I | Continuous inclined underside rejected. |
| J | Curved cylindrical boundary rejected. |
| K | Null, reversed and empty parent solids rejected. |
| L | Grid, candidate and search limits withheld the partition. Exact budget succeeded and repeated exhaustion stopped at the same count. |
| M | Two distinct, near-coincident planes retained and classification reported numerical inconclusiveness. |
| N | Material gap and sub-fuzz inconclusive gap rejected. |
| O | Additional material rejected. |
| P | Equal-volume shifted material rejected. |
| Q | Positive overlap below 1 mm³ rejected, including a separate sub-fuzz analytical intersection. |
| R | Mismatched declared bounds, nonrectangular child, null child and empty partition rejected. |

## Linux reproduction and scope

The qualification host was Kubuntu x86-64 on Ubuntu 26.04.1,
Linux 7.0.0-44-generic, GCC 15.2.0 in C++20 mode, glibc 2.43,
libstdc++6 16-20260322-1ubuntu1, CMake/CTest 4.2.3, Ninja 1.13.2,
Python 3.14.4, nlohmann/json 3.11.3, Qt 6.10.2 and shared Release modeling
and visualisation OCCT **8.0.1 exactly**, without a development suffix.
The OCCT build has TBB and FreeType disabled. The builds used existing
installations.

Run in the isolated task checkout with a fresh output directory and the
installed OCCT prefix.

```bash
sourceDir="$PWD"
output=$(mktemp -d /tmp/geo07a-linux.XXXXXX)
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
    cmake -S "$sourceDir" -B "$output/$mode" -G Ninja -DCMAKE_CXX_COMPILER=/usr/bin/g++ \
        -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DSMD_BUILD_GEOMETRY="$geometry" \
        -DSMD_BUILD_PARAMETRIC="$parametric" -DSMD_BUILD_GEO_VISUALISER="$viewer" "${kernel[@]}"
    cmake --build "$output/$mode" --parallel 6
    env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir "$output/$mode" --output-on-failure -j 4
done

ctest --test-dir "$output/D" -R '^geo07a-(stepped-head|parametric-compatibility)$' -V
```

| Release configuration | Predecessor CTests | GEO-07A CTests | Total |
| --- | ---: | ---: | ---: |
| A · Parser only | 2 | 0 | 2/2 |
| B · Dependency-free parametric | 3 | 0 | 3/3 |
| C · Headless geometry | 21 | 19 | 40/40 |
| D · Complete headless parametric | 96 | 20 | 116/116 |
| E · Geometry-only visualiser | 24 | 19 | 43/43 |
| F · Parametric visualiser | 101 | 20 | 121/121 |
| **All configurations** | **247** | **78** | **325/325** |

The predecessor CTest names match the GEO-VIS-PARAM-INT01 registries in
all six configurations. CMake caches, Ninja target lists and `ldd`
confirmed that A and B exclude OCCT and A–D exclude Qt, OpenGL, X11 and
the OCCT visualization libraries. Only C–F build the subdivision core
and geometry tests. Only D and F build the GEO-05/06 compatibility test.
The four native configure controls in
[GEO-VIS-PARAM reproduction](GEO-VIS-PARAM.md#build-and-operational-commands)
rejected the visualiser without geometry, OCCT, Qt 6 or X11.

The existing standalone WASM build passed with installed Emscripten 4.0.20,
Node 22.22.1 and npm 9.2.0, using a writable SDK cache and existing locked
Node dependencies. The commands `npm run build:wasm`,
`npm run test:wasm -- "$output/A/libsmd/smd-extract"`, and
`npm run test:wasm-build` passed all 105 ABI checks and both Vite guards.
Both root CMake requests for native modules under Emscripten rejected
with their expected diagnostics. Automated visualiser CTests were run
headless. Operator testing is outside this qualification.

GEO-07B will establish the parent-to-child and child-to-parameter interfaces
and processing policy, including direct GEO-05 precedence and individually
authorized conservative reductions. GEO-07C remains a separate assignment.
Supplementary Windows qualification follows independent review of the
Linux candidate. Linux AC-49 retains its owner-accepted PARTIAL
disposition. Production population coverage remains unmeasured.
