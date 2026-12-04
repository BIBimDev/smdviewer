# GEO-05 investigation and Linux handover

GEO-05-INV01, GEO-05-INV01-ADD01 and GEO-05-HO01 established the Windows
geometric evidence for a rectangular-prism-only GEO-05. The original six
specimens have five exact additions, two exact reductions and one expressly
authorized conservative reduction. The five additional specimens include two
geometrically eligible for complete exact translation. Production implementation
requires a separate assignment and approval.

[Investigation probe source](geo-05-investigation/inventory.cpp) ·
[Standalone build](geo-05-investigation/CMakeLists.txt)

## Verified baselines and environment

| Investigation | Repository baseline | Verified scope |
| --- | --- | --- |
| GEO-05-INV01, 2026-11-30 | Local and live remote `main` at `cc02efb949ea28dc1a432e3f57a396fab7a2eeae` | Original six and two exploratory specimens, exact geometry, synthetic controls, native build isolation and WASM |
| GEO-05-INV01-ADD01, 2026-12-01 | Local `cc02efb949ea28dc1a432e3f57a396fab7a2eeae`, live remote `2892271892ceea37897a2838f8b530aff080bb3b`, then both at the latter SHA following owner-authorized `git merge --ff-only` | Ten incoming commits, five SMD additions and one byte-identical rename. Net production source diff was empty. S6 D12 and additional specimens investigated. |
| GEO-05-HO01, 2026-12-01 | Local and live remote `main` at `2892271892ceea37897a2838f8b530aff080bb3b` before branching | Replayed Windows checks. Added the record and the standalone investigation probe on `docs/geo-05-investigation`. |

The repository is `BIBimDev/smdviewer`. Windows used `C:\smdviewer`,
Windows 11 Pro 26H2 x64 build `26300.9974`, Visual Studio 2022 Build Tools
17.14.45, MSVC `19.44.35230.0` HostX64/x64 (v143), Windows SDK
`10.0.26100.0` and C++20 Release `/MD`. PowerShell was 7.7.0, CMake and
CTest `3.31.6-msvc6`, MSBuild 17.14.60 and the native CTest Python 3.14.6.
OCCT was **8.0.1 exactly**, shared Release x64. The geometry persistence
build also used nlohmann/json 3.11.2. The verifier ran headlessly. The
tracked working tree was initially clean, the existing
`.vscode/settings.json` was preserved, and all registered historical
worktrees were retained. The checked-in SMD fixtures used LF.

## Accepted architecture D01–D12

These decisions apply to this investigation. The proposals later in this record
require separate review.

| Decision | Accepted scope |
| --- | --- |
| D01 | Keep geometric families distinct from engineering semantics. GEO-05 concerns geometry. |
| D02 | Express feature placements in the canonical axes of `B`. For columns the centre of the foot section is the origin and +Z points toward the head. |
| D03 | Classify the element using the established GEO-04 filename-prefix contract. Individual feature engineering classification and suffix interpretation are outside scope. |
| D04 | Fail complete translation when any constituent lacks a qualified exact or expressly authorized conservative representation. Individual diagnostic results may be recorded. |
| D05 | Use the actual GEO-03 Boolean contributions as reference geometry. D12 permits an explicitly authorized envelope derived from a reduction. Preserve each original constituent and its geometry without subdivision or inferred construction history. |
| D06 | Extrude principal body `B` along +Z from the column foot using GEO-04. |
| D07 | Feature extrusion axes are transverse axes X or Y. An addition’s axis is normal to its bounded longitudinal attachment face on `B`. A reduction can admit multiple axes. Keep axis and sense distinct. |
| D08 | Reuse the same geometric family contract and construction algorithm across constructive roles. |
| D09 | Reinforcement is a separate engineering process informed by the structural report. Geometry supplies an input to that process. |
| D10 | `RectangularPrism` is the only output family. Additions require exact orthogonally aligned rectangular geometry. D12 permits approved nonrectangular reduction inputs with qualified rectangular output. |
| D11 | Equivalent parameterizations are admissible. Select X before Y where neither axis has geometric precedence. The selection is a canonical convention. |
| D12 | Permit expressly authorized rectangular idealizations of reductions only. Preserve `R`, require `R ⊆ Rh ⊆ B`, and measure and report the full intentional `Rh \ R` residual. Distinguish exact and idealized results. The S6 authorization covers the S6 reduction. |

The original SMD B-rep remains authoritative. The accepted native path
`parseSmd10125()` → `convertFaces()` → `assembleShell()` → `buildSolid()`
yields validated `S`. `buildPrincipalPrismCandidate()` supplies `B`,
`decomposeBoolean()` returns the actual individual `A[]` and `R[]`, and
`recoverRectangularPrism()`, `regenerateRectangularPrism()` and
`qualifyRectangularPrism()` qualify `B`. For the unions of the individual
constituents, `A = S \ B`, `R = B \ S` and `S = (B \ R) ∪ A`. Additions
share no positive volume with `B`, reductions are subsets of `B`, and
shared boundary geometry is allowed. `ExportBodies` continues to carry
the existing geometry persistence contract. See [GEO-03B](GEO-03B.md),
[GEO-Export](GEO-EXPORT.md) and [GEO-04](GEO-04.md).

## Windows specimen findings

A feature index identifies its zero-based entry in this run’s GEO-03 role
collection. Source-local and principal-relative coordinates are in mm.
The latter subtract the canonical origin of `B`. Recorded STRAKON,
element and project transforms were unapplied. V/E/F counts unique OCCT
vertices, edges and bounded faces. Numeric tables retain the printed
double precision. The box volume column gives the analytical product of
the candidate spans, including for nonrectangular inputs.

### Original six

All six ran through the native pipeline. Their principal regenerations
had zero directed solid residuals and `6/6` bounded faces covered in each
direction. The accepted GEO-03 counts were six principals, five additions
and three reductions. INV01 found seven exact feature bodies. INV01-ADD01
qualified S6’s eighth body through D12 as documented below.

| ID | Specimen | Source-local min → max of `B` | Principal origin | `bx, by, L` | A / R |
| --- | --- | --- | --- | --- | --- |
| S1 | `COL_PLAIN.smd` | `(-750,-650,0)` → `(0,0,6000)` | `(-375,-325,0)` | `(750,650,6000)` | 0 / 0 |
| S2 | `COL_SINGLE-POCKET.smd` | `(-375,-325,-1000)` → `(375,325,5000)` | `(0,0,-1000)` | `(750,650,6000)` | 0 / 1 |
| S3 | `COL_PLAIN_SINGLE-CORBEL.smd` | `(-250,-300,-2649.9999995015792)` → `(250,300,9640)` | `(0,0,-2649.9999995015792)` | `(500,600,12289.999999501579)` | 1 / 0 |
| S4 | `COL_PLAIN_HALF-CORBEL.smd` | `(-250,-250,-2649.9999995015792)` → `(250,250,10060)` | `(0,0,-2649.9999995015792)` | `(500,500,12709.999999501579)` | 1 / 0 |
| S5 | `COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd` | `(-250,-250,-2649.9999995015792)` → `(250,250,10000)` | `(0,0,-2649.9999995015792)` | `(500,500,12649.999999501579)` | 1 / 1 |
| S6 | `COL_SINGLE-POCKET_DOUBLE-CORBEL.smd` | `(-250,-250,-1300)` → `(250,250,10235)` | `(0,0,-1300)` | `(500,500,11535)` | 2 / 1 |

| Reference | Source-local min → max | B-relative min → max | `ΔX, ΔY, ΔZ` | V/E/F | Measured / candidate box volume, mm³ |
| --- | --- | --- | --- | --- | --- |
| S2 `R[0]` | `(75,-125,4500)` → `(375,75,5000)` | `(75,-125,5500)` → `(375,75,6000)` | `(300,200,500)` | 8/12/6 | 30000000 / 30000000 |
| S3 `A[0]` | `(-250,-605,7780)` → `(250,-300,8230)` | `(-250,-605,10429.999999501579)` → `(250,-300,10879.999999501579)` | `(500,305,450)` | 8/12/6 | 68625000 / 68625000 |
| S4 `A[0]` | `(49.999999999998181,250,3740.0000000000014)` → `(250,500,4040.0000000000023)` | `(49.999999999998181,250,6389.9999995015805)` → `(250,500,6689.9999995015814)` | `(200.00000000000182,250,300.00000000000091)` | 8/12/6 | 15000000.000000136 / 15000000.000000181 |
| S5 `A[0]` | `(50,-500,3740.0000000000023)` → `(250,-250,4040.0000000000023)` | `(50,-500,6389.9999995015814)` → `(250,-250,6689.9999995015814)` | `(200,250,300)` | 8/12/6 | 15000000 / 15000000 |
| S5 `R[0]` | `(-250,-110.00000000000003,9255)` → `(10.000000000549335,110.00000000000003,10000)` | `(-250,-110.00000000000003,11904.999999501579)` → `(10.000000000549335,110.00000000000003,12649.999999501579)` | `(260.00000000054933,220.00000000000006,745)` | 8/12/6 | 42614000.00009004 / 42614000.000090048 |
| S6 `A[0]` | `(250,-250,4780)` → `(550,250,5130)` | `(250,-250,6080)` → `(550,250,6430)` | `(300,500,350)` | 8/12/6 | 52500000 / 52500000 |
| S6 `A[1]` | `(-550,-250,4780)` → `(-250,250,5130)` | `(-550,-250,6080)` → `(-250,250,6430)` | `(300,500,350)` | 8/12/6 | 52500000 / 52500000 |
| S6 `R[0]` | `(-110,-250,9380)` → `(110,50,10235)` | `(-110,-250,10680)` → `(110,50,11535)` | `(220,300,855)` | 8/12/6 | 51300000.00000003 / 56430000 |

| Reference | B correspondence, source plane coordinate and area in mm² | Axis, ordered profile, length and B-relative start | Result |
| --- | --- | --- | --- |
| S2 `R[0]` | `+X=375` (99999.999999999971)<br>`+Z=5000` (60000) | `+X`, `(200,500)`, `300`, `(75,-25,5750)` | Exact |
| S3 `A[0]` | `-Y=-300` (224999.99999999997) | `+Y`, `(500,450)`, `305`, `(0,-605,10654.999999501579)` | Exact |
| S4 `A[0]` | `+Y=250` (60000.000000000546) | `+Y`, `(200.00000000000182,300.00000000000091)`, `250`, `(149.99999999999909,250,6539.9999995015805)` | Exact |
| S5 `A[0]` | `-Y=-250` (60000) | `+Y`, `(200,300)`, `250`, `(150,-500,6539.9999995015814)` | Exact |
| S5 `R[0]` | `-X=-250` (163900)<br>`+Z=10000` (57200.000000120854) | `+X`, `(220.00000000000006,745)`, `260.00000000054933`, `(-250,0,12277.499999501579)` | Exact |
| S6 `A[0]` | `+X=250` (175000) | `+X`, `(500,350)`, `300`, `(250,0,6255)` | Exact |
| S6 `A[1]` | `-X=-250` (175000) | `+X`, `(500,350)`, `300`, `(-550,0,6255)` | Exact |
| S6 `R[0]` | `-Y=-250` (170999.99999999997)<br>`+Z=10235` (65999.999999999985) | D12 `+Y`, `(220,855)`, `300`, `(0,-250,11107.5)` | D12 conservative |

### Additional and exploratory specimens

All five added specimens, the renamed E1 and the earlier E2 completed
GEO-00 through GEO-04 in the executed Windows runs. All `B` regenerations
had `6/6` bounded-face coverage in each direction and zero directed solid
residuals. The net `R100` rename from
`COL_3-SIDES_DOUBLE-CORBEL_STEPPED-HEAD.smd` to E1 used the same blob
`bccd01c441c53f188bb2178bbdd0d6db1eea8195`.

GEO-05-INT01 filename note. N1 is now
`COL_1-POCKET_1-SIDECUT-HEAD_2-SIDES-VARIABLECORBEL.smd`.
Both names identify Git blob `b48e779241f7dbc8561d8db6013604c0005c7899`.
The table retains the filename used in the original investigation.

| ID | Specimen | Source-local min → max of `B` | Principal origin | `bx, by, L` | A / R |
| --- | --- | --- | --- | --- | --- |
| N1 | `COL_1-POCKET_1-SIDECUT-HEAD_2SIDES-VARIABLECORBEL.smd` | `(-350,-350,-1600)` → `(350,350,14115)` | `(0,0,-1600)` | `(700,700,15715)` | 2 / 2 |
| N2 | `COL_4-SIDES_VARIABLECORBEL.smd` | `(-300,-300,-1900)` → `(300,300,18950)` | `(0,0,-1900)` | `(600,600,20850)` | 9 / 0 |
| N3 | `COL_SINGLEPOCKET_2-SIDES-VARIABLECORBEL.smd` | `(-350,-350,-1600)` → `(350,350,13900)` | `(0,0,-1600)` | `(700,700,15500)` | 2 / 1 |
| N4 | `COL_SINGLESIDE-CUT-HEAD_2-SIDES-CRANECORBEL.smd` | `(-300,-350,-2800)` → `(300,350,13900)` | `(0,0,-2800)` | `(600,700,16700)` | 2 / 1 |
| N5 | `COL_SINGLESIDE-CUT-HEAD_3-SIDES-VARIABLECORBEL.smd` | `(-350,-350,-1600)` → `(350,350,14120)` | `(0,0,-1600)` | `(700,700,15720)` | 3 / 1 |
| E1 | `COL_STEPPED-HEAD_3-SIDES_DOUBLE-CORBEL.smd` | `(-225,-225,-250)` → `(225,225,13789.950230535907)` | `(0,0,-250)` | `(450,450,14039.950230535907)` | 6 / 1 |
| E2 | `COL_PLAIN_WIDE-HEAD.smd` | `(-300,-300,-1600)` → `(300,300,4685)` | `(0,0,-1600)` | `(600,600,6285)` | 2 / 0 |

| ID | Exact additions | Unsupported additions | Exact reductions | Other reductions | Complete GEO-05 geometric eligibility |
| --- | --- | --- | --- | --- | --- |
| N1 | `A[0]` | `A[1]` | `R[0–1]` | — | Fails on an inclined addition |
| N2 | `A[0–8]` | — | — | — | Eligible for exact translation |
| N3 | `A[0–1]` | — | `R[0]` | — | Eligible for exact translation |
| N4 | — | `A[0–1]` | `R[0]` | — | Fails on two inclined additions |
| N5 | `A[0]` | `A[1–2]` | `R[0]` | — | Fails on two inclined additions |
| E1 | `A[0–5]` | — | — | `R[0]`, geometrically conservative envelope | Engineering suitability and authorization open. Complete translation fails under current authorization. |
| E2 | — | `A[0–1]` | — | — | Fails on two inclined additions |

The five added specimens contributed 13 exact and five unsupported
additions, and five exact reductions. Including E1, the addendum’s
`additional` mode has 24 exact constituents and six nonrectangular
constituents. E2 was investigated in INV01 and replayed at closure.

| Reference | Source-local min → max | B-relative min → max | `ΔX, ΔY, ΔZ` | V/E/F | Measured / candidate box volume, mm³ |
| --- | --- | --- | --- | --- | --- |
| N1 `A[0]` | `(-350,350,5400)` → `(-50,600,5749.9999999999991)` | `(-350,350,7000)` → `(-50,600,7349.9999999999991)` | `(300,250,349.99999999999909)` | 8/12/6 | 26249999.999999933 / 26249999.999999933 |
| N1 `A[1]` | `(-700,-350,4185)` → `(-350,170,4985)` | `(-700,-350,5785)` → `(-350,170,6585)` | `(350,520,800)` | 8/12/6 | 118300000.00000004 / 145600000 |
| N1 `R[0]` | `(-350,-110,13515)` → `(-80,110,14115)` | `(-350,-110,15115)` → `(-80,110,15715)` | `(270,220,600)` | 8/12/6 | 35640000 / 35640000 |
| N1 `R[1]` | `(90,-190,12280)` → `(350,350,14115)` | `(90,-190,13880)` → `(350,350,15715)` | `(260,540,1835)` | 8/12/6 | 257634000 / 257634000 |
| N2 `A[0]` | `(-300,-450,14274.9988748251)` → `(300,-300,14424.9988748251)` | `(-300,-450,16174.9988748251)` → `(300,-300,16324.9988748251)` | `(600,150,150)` | 8/12/6 | 13499999.999999972 / 13500000 |
| N2 `A[1]` | `(300,-300,13365)` → `(600,300,13915)` | `(300,-300,15265)` → `(600,300,15815)` | `(300,600,550)` | 9/13/6 | 98999999.999999985 / 99000000 |
| N2 `A[2]` | `(-300,300,14274.9988748251)` → `(80,450,14424.9988748251)` | `(-300,300,16174.9988748251)` → `(80,450,16324.9988748251)` | `(380,150,150)` | 8/12/6 | 8550000 / 8550000 |
| N2 `A[3]` | `(-600,-300,13364.999999999998)` → `(-300,300,13915)` | `(-600,-300,15264.999999999998)` → `(-300,300,15815)` | `(300,600,550.00000000000182)` | 8/12/6 | 99000000.00000006 / 99000000.000000328 |
| N2 `A[4]` | `(-700,-300,7440)` → `(-300,300,8140)` | `(-700,-300,9340)` → `(-300,300,10040)` | `(400,600,700)` | 8/12/6 | 168000000 / 168000000 |
| N2 `A[5]` | `(-300,300,5569.9988748250898)` → `(300,780.00005499999679,6019.9988748250898)` | `(-300,300,7469.9988748250898)` → `(300,780.00005499999679,7919.9988748250898)` | `(600,480.00005499999679,450)` | 8/12/6 | 129600014.84999914 / 129600014.84999913 |
| N2 `A[6]` | `(300,-300,7439.9999999999982)` → `(700,300,8140)` | `(300,-300,9339.9999999999982)` → `(700,300,10040)` | `(400,600,700.00000000000182)` | 8/12/6 | 168000000.00000009 / 168000000.00000045 |
| N2 `A[7]` | `(100,300,13355)` → `(300,600,13755)` | `(100,300,15255)` → `(300,600,15655)` | `(200,300,400)` | 9/13/6 | 24000000 / 24000000 |
| N2 `A[8]` | `(-300,-780,5569.9988748250898)` → `(300,-300,6019.9988748250898)` | `(-300,-780,7469.9988748250898)` → `(300,-300,7919.9988748250898)` | `(600,480,450)` | 8/12/6 | 129600000 / 129600000 |
| N3 `A[0]` | `(-700,-150,3885)` → `(-350,350,4685)` | `(-700,-150,5485)` → `(-350,350,6285)` | `(350,500,800)` | 8/12/6 | 140000000 / 140000000 |
| N3 `A[1]` | `(350,-350,6100)` → `(510,350,6300)` | `(350,-350,7700)` → `(510,350,7900)` | `(160,700,200)` | 8/12/6 | 22399999.999999981 / 22400000 |
| N3 `R[0]` | `(-350,-100,12440)` → `(-50,100,13900)` | `(-350,-100,14040)` → `(-50,100,15500)` | `(300,200,1460)` | 8/12/6 | 87600000 / 87600000 |
| N4 `A[0]` | `(-650,-350,4185)` → `(-300,170,4985)` | `(-650,-350,6985)` → `(-300,170,7785)` | `(350,520,800)` | 8/12/6 | 118299999.99999994 / 145600000 |
| N4 `A[1]` | `(300,-350,4185)` → `(650,170,4985)` | `(300,-350,6985)` → `(650,170,7785)` | `(350,520,800)` | 8/12/6 | 118299999.99999997 / 145600000 |
| N4 `R[0]` | `(-300,-110,12290)` → `(300,350,13900)` | `(-300,-110,15090)` → `(300,350,16700)` | `(600,460,1610)` | 8/12/6 | 444360000 / 444360000 |
| N5 `A[0]` | `(100,350,4700)` → `(350,600,5390)` | `(100,350,6300)` → `(350,600,6990)` | `(250,250,690)` | 8/12/6 | 43125000 / 43125000 |
| N5 `A[1]` | `(-700,-350,4185)` → `(-350,150,4985)` | `(-700,-350,5785)` → `(-350,150,6585)` | `(350,500,800)` | 8/12/6 | 113749999.99999981 / 140000000 |
| N5 `A[2]` | `(350,-350,3415)` → `(700,150,4215)` | `(350,-350,5015)` → `(700,150,5815)` | `(350,500,800)` | 8/12/6 | 113749999.99999981 / 140000000 |
| N5 `R[0]` | `(-350,-350,12280)` → `(350,-90,14120)` | `(-350,-350,13880)` → `(350,-90,15720)` | `(700,260,1840)` | 8/12/6 | 334879999.99999994 / 334880000 |
| E1 `A[0]` | `(-425,-225,9075)` → `(-225,225,9275)` | `(-425,-225,9325)` → `(-225,225,9525)` | `(200,450,200)` | 9/13/6 | 18000000 / 18000000 |
| E1 `A[1]` | `(-425,-225,5075)` → `(-225,225,5275)` | `(-425,-225,5325)` → `(-225,225,5525)` | `(200,450,200)` | 9/13/6 | 18000000 / 18000000 |
| E1 `A[2]` | `(225,-225,5225)` → `(425,225,5425)` | `(225,-225,5475)` → `(425,225,5675)` | `(200,450,200)` | 9/13/6 | 18000000 / 18000000 |
| E1 `A[3]` | `(225,-225,9225)` → `(425,225,9425)` | `(225,-225,9475)` → `(425,225,9675)` | `(200,450,200)` | 9/13/6 | 18000000 / 18000000 |
| E1 `A[4]` | `(-225,-525,8970)` → `(225,-225,9270)` | `(-225,-525,9220)` → `(225,-225,9520)` | `(450,300,300)` | 10/14/6 | 40500000 / 40500000 |
| E1 `A[5]` | `(-225,-525,4970)` → `(225,-225,5270)` | `(-225,-525,5220)` → `(225,-225,5520)` | `(450,300,300)` | 10/14/6 | 40500000 / 40500000 |
| E1 `R[0]` | `(-225,-225,13050)` → `(225,225,13789.950230535907)` | `(-225,-225,13300)` → `(225,225,14039.950230535907)` | `(450,450,739.95023053590739)` | 14/21/9 | 96991912.462084949 / 149839921.68352124 |
| E2 `A[0]` | `(-400,-300,4084.9999999999995)` → `(-300,300,4685)` | `(-400,-300,5685)` → `(-300,300,6285)` | `(100,600,600.00000000000045)` | 8/12/6 | 33000000 / 36000000.00000003 |
| E2 `A[1]` | `(300,-300,4084.9999999999995)` → `(400,300,4685)` | `(300,-300,5685)` → `(400,300,6285)` | `(100,600,600.00000000000045)` | 8/12/6 | 32999999.999999996 / 36000000.00000003 |

| Reference | B correspondence, source plane coordinate and area in mm² | Axis, ordered profile, length and B-relative start | Result |
| --- | --- | --- | --- |
| N1 `A[0]` | `+Y=350` (104999.99999999972) | `+Y`, `(300,349.99999999999909)`, `250`, `(-200,350,7175)` | Exact |
| N1 `A[1]` | `-X=-350` (416000) | — | Unsupported |
| N1 `R[0]` | `-X=-350` (132000)<br>`+Z=14115` (59400) | `+X`, `(220,600)`, `270`, `(-350,0,15415)` | Exact |
| N1 `R[1]` | `+X=350` (990899.99999999988)<br>`+Y=350` (477099.99999999994)<br>`+Z=14115` (140399.99999999997) | `+X`, `(540,1835)`, `260`, `(90,80,14797.5)` | Exact |
| N2 `A[0]` | `-Y=-300` (89999.999999999462) | `+Y`, `(600,150)`, `150`, `(0,-450,16249.9988748251)` | Exact |
| N2 `A[1]` | `+X=300` (330000) | `+X`, `(600,550)`, `300`, `(300,0,15540)` | Exact |
| N2 `A[2]` | `+Y=300` (57000) | `+Y`, `(380,150)`, `150`, `(-110,300,16249.9988748251)` | Exact |
| N2 `A[3]` | `-X=-300` (330000.00000000058) | `+X`, `(600,550.00000000000182)`, `300`, `(-600,0,15540)` | Exact |
| N2 `A[4]` | `-X=-300` (420000) | `+X`, `(600,700)`, `400`, `(-700,0,9690)` | Exact |
| N2 `A[5]` | `+Y=300` (269999.99999999994) | `+Y`, `(600,450)`, `480.00005499999679`, `(0,300,7694.9988748250898)` | Exact |
| N2 `A[6]` | `+X=300` (420000.00000000058) | `+X`, `(600,700.00000000000182)`, `400`, `(300,0,9690)` | Exact |
| N2 `A[7]` | `+Y=300` (80000) | `+Y`, `(200,400)`, `300`, `(200,300,15455)` | Exact |
| N2 `A[8]` | `-Y=-300` (269999.99999999994) | `+Y`, `(600,450)`, `480`, `(0,-780,7694.9988748250898)` | Exact |
| N3 `A[0]` | `-X=-350` (400000) | `+X`, `(500,800)`, `350`, `(-700,100,5885)` | Exact |
| N3 `A[1]` | `+X=350` (139999.99999999968) | `+X`, `(700,200)`, `160`, `(350,0,7800)` | Exact |
| N3 `R[0]` | `-X=-350` (292000.00000000006)<br>`+Z=13900` (60000) | `+X`, `(200,1460)`, `300`, `(-350,0,14770)` | Exact |
| N4 `A[0]` | `-X=-300` (416000) | — | Unsupported |
| N4 `A[1]` | `+X=300` (416000) | — | Unsupported |
| N4 `R[0]` | `-X=-300` (740600)<br>`+X=300` (740600)<br>`+Y=350` (966000)<br>`+Z=13900` (276000) | `+X`, `(460,1610)`, `600`, `(-300,120,15895)` | Exact |
| N5 `A[0]` | `+Y=350` (172500) | `+Y`, `(250,690)`, `250`, `(225,350,6645)` | Exact |
| N5 `A[1]` | `-X=-350` (400000) | — | Unsupported |
| N5 `A[2]` | `+X=350` (400000) | — | Unsupported |
| N5 `R[0]` | `-X=-350` (478400)<br>`+X=350` (478400)<br>`-Y=-350` (1288000)<br>`+Z=14120` (182000) | `+X`, `(260,1840)`, `700`, `(-350,-220,14800)` | Exact |
| E1 `A[0]` | `-X=-225` (90000) | `+X`, `(450,200)`, `200`, `(-425,0,9425)` | Exact |
| E1 `A[1]` | `-X=-225` (90000) | `+X`, `(450,200)`, `200`, `(-425,0,5425)` | Exact |
| E1 `A[2]` | `+X=225` (90000) | `+X`, `(450,200)`, `200`, `(225,0,5575)` | Exact |
| E1 `A[3]` | `+X=225` (90000) | `+X`, `(450,200)`, `200`, `(225,0,9575)` | Exact |
| E1 `A[4]` | `-Y=-225` (135000) | `+Y`, `(450,300)`, `300`, `(0,-525,9370)` | Exact |
| E1 `A[5]` | `-Y=-225` (135000) | `+Y`, `(450,300)`, `300`, `(0,-525,5370)` | Exact |
| E1 `R[0]` | `-X=-225` (184987.55763397689)<br>`+X=225` (239977.60374115838)<br>`-Y=-225` (332977.60374115838)<br>`+Y=225` (68737.557633976845)<br>`+Z=13789.950230535907` (162499.99999999997) | — | Envelope candidate only |
| E2 `A[0]` | `-X=-300` (360000) | — | Unsupported |
| E2 `A[1]` | `+X=300` (360000) | — | Unsupported |

N1 supplies two exact reductions in one element. Its nonsquare corner
`R[1]` has X and Y openings, as do N4 and N5’s exact head reductions
(openings on both X sides and one Y side). X was selected under D11.
N2 retained its measured non-nominal `480.00005499999679 mm` extrusion
and qualified split-edge box boundaries.

The five unsupported N1/N4/N5 additions have an inclined underside with
outward normal approximately `(±0.65079137345597, 0, -0.75925660236530)`.
Each independent bounding box included one extra solid residual. E2’s
two additions likewise included one extra solid each in the comparison.
Their inclinations are approximately 45 degrees and each measured
approximately `33,000,000 mm³` against its `36,000,000 mm³` box.
D12 gives no addition approval. E1’s stepped reduction also failed exact
box comparison. Its orthogonal envelope satisfied both directed
containments, leaving one stepped residual of `52,848,009.221436299 mm³`,
about 54.49% of the measured `96,991,912.462084949 mm³` original reduction.
The residual bounds were `(-225,25,13050) → (225,225,13789.950230535907)`.
This is evidence of geometric containment. Engineering suitability and
authorization for E1 remain outstanding.

## Exact qualification, axes and placement

The probe measures bounds with `BRepBndLib::AddOptimal()`, with triangulation
and shape-tolerance inflation disabled. It checks unique topology, supporting
planes and straight edges, using the exterior plane groups for an orthogonal
box. It measures each solid using `validatedSolidVolumeMm3()`, independently
constructs a bounds-defined box, and uses `verifySolidEquivalence()` for
both directed solid residuals and full bidirectional bounded-face coverage.
It then verifies an independent box constructed from the proposed axis,
section dimensions, length and principal-relative start. All exact
constituents listed above passed these checks. Split boundaries can have
different topology counts while covering the same bounded faces. The
matching-notch control had equal matching inputs and an approximately
`0.5 mm³` loss to the fresh parameter-only box, which independently failed
`[verify-residuals]`.

Retain `1e-7 mm` absolute linear and Boolean tolerances and `1 mm³` absolute
volume comparison. A positive-volume residual fails exact qualification
regardless of its volume. D12 handles intentional residuals explicitly by
containment and measurement. The bounded-face contact probe takes common
face pieces using the existing Boolean tolerance and counts only positive
area by sweep side. Edge-only contact provides no positive area. Any new
area threshold or near-degenerate contact policy requires review.

The four signed sweep attachments were observed in the original six and
confirmed synthetically. For an addition a single bounded attachment side
supplies the transverse axis. For a reduction one opening axis gives
precedence, including when both opposite faces of the same axis are open.
A transverse axis gets no precedence from a Z cap. Both X and Y produced
equivalent boxes for the square and nonsquare synthetic corner cuts, and
D11 chose X regardless of side length or opening area. The proposal to
apply the same tie-break for cap-only and enclosed rectangular reductions
was exercised synthetically and remains open for review. Synthetic
edge-only and cap-only additions yielded no transverse attachment.
The partial sweep attachment produced `14 mm²` and selected X.

**Proposed convention.** Use the right-handed frames `(U,V,W)` below.
The starting section centre lies on the minimum coordinate along `W`.
Place the ordered profile on `U,V` and extrude a positive length.
Attaching to a negative sweep side puts the attachment at the end under
this convention, and a positive side puts it at the start. The profile’s
canonical spans are centred on its origin and `W` runs from 0 to `L`.
The recorded placement is the source-local start minus the origin of `B`.

| Extrusion | `(U,V,W)` | Ordered profile dimensions | Length |
| --- | --- | --- | --- |
| X | `(+Y,+Z,+X)` | `(ΔY, ΔZ)` | `ΔX` |
| Y | `(+X,-Z,+Y)` | `(ΔX, ΔZ)` | `ΔY` |
| Z | `(+X,+Y,+Z)` | `(ΔX, ΔY)` | `ΔZ` |

## S6 D12 conservative qualification

The S6 reference reduction is a Y-extruded trapezoidal prism. It has
`180 mm` lower width, `220 mm` upper width, `855 mm` height and `300 mm`
extrusion length. Its two inclined outward normals are approximately
`(±0.9997265237702253, 0, -0.0233854157607070)`. The longitudinal opening
is `−Y` and the second opening is through the top cap. Both `R` and its
independently built `Rh` have source extrema
`(-110,-250,9380) → (110,50,10235)`. The proposed `+Y` parameters are
profile `(220,855)`, length `300`, source start `(0,-250,9807.5)` and
B-relative start `(0,-250,11107.5)`.

| Check | Measured Windows result |
| --- | --- |
| Valid `R` | `51,300,000.00000003 mm³`, analytical `51,300,000 mm³` |
| Valid `Rh` | `56,430,000 mm³` |
| `R \ Rh` | Empty, 0 solids and 0 volume |
| `Rh \ B` | Empty, 0 solids and 0 volume |
| `Rh \ R` | 2 valid triangular prisms, total `5,129,999.9999999981 mm³`, analytical `5,130,000 mm³` |
| Fresh parameter-only regeneration | Exact equivalence to `Rh`, zero directed residuals, `6/6` face coverage both ways. Both containment cuts also passed against the regenerated solid. |

The residuals have `6/9/5` vertices/edges/faces each, with bounds
`(-110,-250,9380) → (-90,50,10235)` and
`(90,-250,9380) → (110,50,10235)`. Each measured
`2,564,999.9999999991 mm³` and independently matched a triangular prism
with `5/5` boundary coverage each way, using the analytical
`½ × 20 × 855 × 300 = 2,565,000 mm³`. The extra excluded concrete is
`20 mm` thick on each lateral side at the bottom and tapers linearly to
zero at the top. The successful family is the exact rectangular
regeneration of `Rh`. The deliberate difference to `R` is the reported
`Rh \ R`, and the reference remains intact.

The `1 mm` undersized-X control stayed inside `B` and left one
`R \ Rh` solid of `6,412.5000000108193 mm³`. The `1 mm` overheight
control contained `R` and left one `Rh \ B` solid of `66,000 mm³`.
Both fail D12. The recorded `20 mm` is an S6 result and establishes no
general engineering threshold.

## Proposed implementation P01–P12

Caller authorization and achieved fidelity are different facts. The
caller supplies the authorization for a specific input reduction and
intended use. A successful result records the fidelity actually achieved.
For future candidates, begin with individually authorized, single
transverse trapezoidal reductions with a clear bounded sweep-opening axis.
Review changed opening geometry and the location and magnitude of omitted
concrete, then require the same measured directed checks. This candidate
class and any bounds on engineering use remain proposals.

| Proposal | Recommended scope |
| --- | --- |
| P01 | Keep one dependency-free C++20 rectangular-prism parameter family. Reuse ordered profile widths by value and add a typed principal-relative feature instance. Give a successful constituent an `Exact` or `ConservativeReduction` fidelity value. Keep caller authorization separate and keep all original B-reps outside the parameter structures. |
| P02 | Use a discrete X/Y/Z axis type, Z for the existing principal and X/Y for features. Positive sense is part of the proposed convention. Keep signed interface evidence in diagnostics. |
| P03 | Use the frames and starting-section centre described above. Measure an authorized idealized start on the independently measured envelope. |
| P04 | Store the feature origin relative to canonical `B`. Compose the translation once and validate finite representable dimensions and placement. |
| P05 | Attempt exact recognition first. Check planar exterior boundary, straight edges and independent family compliance. Permit the envelope path for a conclusively examined, explicitly authorized nonrectangular reduction. Fail invalid or inconclusive kernel results. |
| P06 | Compare bounded common faces of actual feature and principal boundary and group by side. A single positive-area addition attachment supplies its normal axis. For idealized reductions, derive axis evidence from `R` before envelope construction changes the opening footprint. Use D11 for equivalent axes. |
| P07 | Share one source-local rectangular solid construction path across `B`, exact features and envelopes. Preserve the GEO-04 public entry points. |
| P08 | For exact results compare reference and supplied solid, then compare the supplied solid with a fresh parameter-only box. For a D12 result compare the regenerated solid exactly to an independently measured `Rh`, verify `R ⊆ Rh ⊆ B` and measure `Rh \ R`. Validate canonical metadata independently of geometric equivalence. |
| P09 | Keep role and run-local decomposition index for traceability. Propose deterministic ordering within each role by unrounded principal-relative bounds `(minZ,minY,minX,maxZ,maxY,maxX)`. Diagnose indistinguishable duplicate boxes. For idealizations record source, envelope and residual volumes, counts, residual bounds and lateral deviation where meaningful. No persistent identity or file format is required. |
| P10 | Publish a complete model only when every constituent is qualified exact or qualified under explicit D12 authorization. Distinguish unsupported geometry, missing authorization, failed qualification, unresolved axis metadata and infrastructure failure. |
| P11 | Keep the parameter contract in `smd-parametric` and OCCT work in `smd-parametric-occt`. Reuse the established validation and Boolean machinery via a directed-difference adapter as needed. Preserve `ExportBodies`, GEO-03, GEO-04 and viewer interfaces. |
| P12 | Deliver a single independently testable GEO-05 milestone. Run focused contract, adapter, full translation and build-isolation checks on GCC/Kubuntu and MSVC/Windows x64 with OCCT 8.0.1. |

### Proposed implementation acceptance criteria

1. Qualify the principal and constituents of all six original specimens.
   S1–S5 return exact models. S6 returns two exact additions and one
   explicitly marked conservative reduction with the measured dimensions,
   placement, Y axis, both empty containment cuts and two explained
   residual solids. Preserve evidence and inputs on success and failure.
2. Cover empty collections, multiple additions and reductions, opposite and
   partial attachment, both transverse axes, single and opposite openings,
   square and nonsquare corner reductions and X-before-Y canonicalization.
   Include non-nominal geometry, split bounded faces, repeatable
   correspondence and ordering, and the no-sweep reduction rule if approved.
3. Reject unsupported nonrectangular and oblique additions, unauthorized
   envelopes, nonconservative envelopes and envelopes exceeding `B`. Reject
   wrong dimensions, placement and axis metadata, equal-volume geometric
   discrepancies, matching-notch impostors and every unexplained
   positive-volume residual, including below `1 mm³`. Fail the element on
   any unqualified constituent. Retain exact qualification for every body
   marked exact.
4. Preserve parser-only, standalone WASM, native geometry and dependency-free
   parametric builds and the GEO-04 regression results. Review any expansion
   of the specimen acceptance set separately.

### Downstream qualification and decisions still open

For GEO-06, an exact result must reconstruct and qualify against `S`.
Where authorized idealizations are present, independently form the intended
`Sh = (B \ union(Rh[])) ∪ A`, with exact reductions included at their
original geometry. Qualify the generated idealized concrete against that
reference and test that `Sh \ S` is empty. Account for omitted material
`S \ Sh` using the difference of the unions of idealized and actual
reductions. Envelopes can overlap, so summing individual residual volumes
can double-count omitted concrete. Exact and idealized whole-element
qualification require different outcome labels.

Supervisory and owner review still cover P01–P12, the proposed positive-sense
starting-section convention, the no-sweep reduction rule, the production
authorization interface, and any additional approximation or specimen
eligibility. Neither the exploratory envelopes nor the old file names
supply authorization. GEO-06, GEO-IFC, REINF, new geometric families and
engineering feature classification remain outside this assignment. The
primary Kubuntu replay and any subsequent implementation qualification
remain outstanding.

## Executed verification

### Earlier Windows evidence

INV01 configured and built four fresh Windows x64 Release configurations.
Parser-only passed **2/2** CTests, the independent parametric contract
**3/3**, geometry-only **21/21**, and the combined geometry and parametric
configuration **30/30**. Parser and contract caches had no OCCT,
nlohmann/json or Qt package entries. The independent `libsmd/` WASM build
used Emscripten 4.0.20 and SDK Node 24.19.0. It passed eight Windows
native/WASM JSON comparisons and two malformed-input ABI controls. The
root configure with parametric enabled under Emscripten exited `1` with
the expected native-toolchain diagnostic. These checks were not repeated
in HO01.

ADD01 repeated the combined native build and **30/30** CTests after the
authorized baseline update and ran `s6`, `additional` and `synthetic`
with exit `0`. The S6 direction controls, independent residual wedges
and exact-to-envelope regeneration passed. All specimen SHA-256 values
matched before and after that run.

### HO01 Windows repeat using retained builds

The commands below ran in PowerShell from `C:\smdviewer`. The earlier
INV01 binary expects the old E1 basename. The scratch copy for that mode
used the current E1 bytes under the historical name, and the copy and
fixture SHA-256 values were checked before and after replay.

```powershell
$ho = 'C:/TEMP/smd-geo05-ho01-20261201'
$original = 'C:/TEMP/smd-geo05-inv01-20261130'
$add = 'C:/TEMP/smd-geo05-inv01-add01-20261201'
$samples = 'C:/smdviewer/public/samples/Columns'
$stage = "$ho/original-inputs"
$ctest = 'C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe'
$env:PATH = "C:/smdviewer/build/geo-visualiser-deps/occt-install/win64/vc14/bin;$env:PATH"
New-Item -ItemType Directory -Path $stage -Force | Out-Null
$fixtures = @(
    'COL_PLAIN.smd',
    'COL_SINGLE-POCKET.smd',
    'COL_PLAIN_SINGLE-CORBEL.smd',
    'COL_PLAIN_HALF-CORBEL.smd',
    'COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd',
    'COL_SINGLE-POCKET_DOUBLE-CORBEL.smd',
    'COL_PLAIN_WIDE-HEAD.smd'
)
foreach ($name in $fixtures) { Copy-Item -LiteralPath "$samples/$name" -Destination "$stage/$name" }
$renamed = 'COL_STEPPED-HEAD_3-SIDES_DOUBLE-CORBEL.smd'
$alias = 'COL_3-SIDES_DOUBLE-CORBEL_STEPPED-HEAD.smd'
Copy-Item -LiteralPath "$samples/$renamed" -Destination "$stage/$alias"

& $ctest --test-dir "$add/native" -C Release --output-on-failure --output-log "$ho/ctest-repeat.log"
& "$original/native/Release/inv01.exe" $stage | Set-Content -LiteralPath "$ho/original-repeat.log" -Encoding utf8NoBOM
foreach ($mode in 's6','additional','synthetic') {
    & "$add/native/Release/inv01.exe" $samples $mode | Set-Content -LiteralPath "$ho/$mode-repeat.log" -Encoding utf8NoBOM
}
```

| HO01 replay | Exit | Result |
| --- | --- | --- |
| Combined native CTest | 0 | 30/30 passed, including existing GEO-03/04, parser and geometry/export checks. |
| Original probe | 0 | Six original and two exploratory pipelines completed, four expected box rejections. |
| Addendum `s6` | 0 | Authorized D12 result, both directed containment controls, two independent wedge matches and exact regeneration to `Rh`. |
| Addendum `additional` | 0 | Six pipelines completed, 24 exact constituents, five unsupported additions and one geometrically conservative-only reduction. |
| Addendum `synthetic` | 0 | Attachment/opening/axis controls completed. Matching-notch equivalence alone passed, while the fresh box failed with a `0.49999999999994316 mm³` residual. |

All four diagnostic output files matched the corresponding preceding
investigation outputs byte for byte. The probes reported preserved
boundary snapshots and flags for the supplied geometry. External fixture
copies and repository specimen hashes were unchanged.

### HO01 standalone probe build and run

The handover copy uses the same measurements as ADD01. It accepts the
current E1 basename and has distinct modes for the original six, S6,
additional specimens including E1, E2 and synthetic controls. The wrapper
is separate from the root build and registers zero CTests. It links the
existing targets, retains their OCCT requirement and adds no production
dependency.

```powershell
$ho = 'C:/TEMP/smd-geo05-ho01-20261201'
$occt = 'C:/smdviewer/build/geo-visualiser-deps/occt-install'
$json = 'C:/TEMP/smd-geo04-msvc-verify-20261130/json-package'
$bin = 'C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin'
$cmake = "$bin/cmake.exe"
$samples = 'C:/smdviewer/public/samples/Columns'
$env:PATH = "$occt/win64/vc14/bin;$env:PATH"

& $cmake -S docs/geo-05-investigation -B "$ho/portable" -G 'Visual Studio 17 2022' -A x64 "-DOpenCASCADE_DIR=$occt/cmake" "-Dnlohmann_json_DIR=$json"
& $cmake --build "$ho/portable" --config Release --target geo05-inventory --parallel 8
$exe = "$ho/portable/Release/geo05-inventory.exe"
foreach ($mode in 'original','s6','additional','wide-head','synthetic') {
    & $exe $samples $mode | Set-Content -LiteralPath "$ho/portable-$mode.log" -Encoding utf8NoBOM
}
& $exe "$ho/missing-fixtures" wide-head | Set-Content -LiteralPath "$ho/portable-missing-fixture.log" -Encoding utf8NoBOM
& "$bin/ctest.exe" --test-dir "$ho/portable" -C Release -N
```

The standalone configure and build returned exit `0`, as did all five
probe modes. The missing-fixture control returned exit `1` with a
GEO-00 open-input diagnostic. The standalone CTest listing returned
exit `0` and listed zero tests. The S6, additional and synthetic outputs
matched the retained outputs by SHA-256. The first five original
specimen blocks matched exactly, and the E2 block and S6 cross-mode
block matched after trimming the enclosing blank lines. An initial
comparison script used a lone LF to extract the S6 block and returned
exit `1` on the Windows log boundary. Comparing the extracted blocks
with boundary whitespace trimmed resolved the script check. All probe
commands had already completed with exit `0`. The specimen SHA-256
values matched the ADD01 snapshot.

## Kubuntu handover and reproduction

Start from the reviewed PR head. In a Kubuntu clone, fetch the branch,
verify its SHA against the PR head reported at handover and use a fresh
worktree. Keep build and diagnostic output outside the checkout. Use an
existing GCC/C++20 environment, CMake 3.20+, Ninja, Python 3.9+, nlohmann/json
3.11+ and OCCT **8.0.1 exactly** with the modeling toolkits installed.
Use the matching compiler, architecture, runtime and Release libraries.
See [libgeometry](../libgeometry/README.md) and
[libparametric](../libparametric/README.md) for the accepted dependencies.
The commands below are for the pending Kubuntu replay.

```bash
git fetch origin
git rev-parse origin/docs/geo-05-investigation
git worktree add --detach ../smdviewer-geo05-investigation origin/docs/geo-05-investigation
cd ../smdviewer-geo05-investigation

# Set these to the installed package and library directories on Kubuntu.
export OCCT_CMAKE_DIR=/path/to/occt-8.0.1/lib/cmake/opencascade
export OCCT_LIBRARY_DIR=/path/to/occt-8.0.1/lib
export NLOHMANN_JSON_CMAKE_DIR=/path/to/nlohmann_json/cmake
export LD_LIBRARY_PATH="$OCCT_LIBRARY_DIR"

out=$(mktemp -d /tmp/smd-geo05-investigation.XXXXXX)
samples="$PWD/public/samples/Columns"

cmake -S . -B "$out/native" -G Ninja \
    -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release \
    -DSMD_BUILD_GEOMETRY=ON -DSMD_BUILD_PARAMETRIC=ON -DSMD_BUILD_GEO_VISUALISER=OFF \
    -DOpenCASCADE_DIR="$OCCT_CMAKE_DIR" -Dnlohmann_json_DIR="$NLOHMANN_JSON_CMAKE_DIR"
cmake --build "$out/native" --parallel
ctest --test-dir "$out/native" --output-on-failure

cmake -S docs/geo-05-investigation -B "$out/inventory" -G Ninja \
    -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release \
    -DOpenCASCADE_DIR="$OCCT_CMAKE_DIR" -Dnlohmann_json_DIR="$NLOHMANN_JSON_CMAKE_DIR"
cmake --build "$out/inventory" --target geo05-inventory --parallel

for mode in original s6 additional wide-head synthetic; do
    "$out/inventory/geo05-inventory" "$samples" "$mode" > "$out/$mode.log" || exit "$?"
done
```

The Linux loader path replaces the Windows OCCT DLL directory. Ninja
Release uses `CMAKE_BUILD_TYPE` and locates the probe directly in its
build directory. The repository probe contains no Windows paths,
requires no prior `C:\TEMP` build, and reads the current fixture names
directly. On a distro-provided nlohmann/json CMake package, use its actual
configuration directory or let CMake find it through the default prefix.

Compare the pipeline completions, exact qualifications, directed residual
counts, face coverage and the measured S6 values with this record. Use
the accepted numerical tolerances for geometric comparisons. The Windows
printed last bits and traversal indices are run-local. After the replay,
resolve the open proposals with the supervisory reviewer and request the
focused GEO-05 implementation assignment.
