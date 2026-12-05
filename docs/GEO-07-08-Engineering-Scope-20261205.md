# GEO-07 / GEO-08 — Revised engineering scope

**Project:** `BIBimDev/smdviewer`\
**Revision:** 20261205\
**Status:** Project-owner direction recorded; detailed architecture and implementation assignments remain to be agreed.\
**Reference:** [Integrated GEO-06 baseline](GEO-06.md) `469931fe8afe34e50e53a73c0654093cab6b66d3`, reverified during GEO-VIS-PARAM-INT01.

## 1. Engineering objective

The system is primarily intended for mass reinforcement processing of precast concrete elements, not universal CAD reconstruction. Prefer a small, reliable set of engineering geometry families to general geometric expressiveness. The target is more than 95% of cases within a representative, agreed production population, with explicit rejection of unsupported or inconclusive geometry. This is a coverage objective, not a measured achievement, not a tolerance and not permission to approximate unsupported additions.

## 2. Revised geometric restriction — constant width, single straight underside

The project owner clarified on 20261205 that the intended family includes ordinary rectangular additions and additions with an underside Schmiege. The previous constant-height-only restriction is superseded for the planned GEO-08 scope. Existing qualified code remains unchanged until a separately authorized implementation is accepted.

Let `s` measure distance from the attachment face at the principal body towards the free outer face. Let `b` be constant width, `L` the positive extrusion range, `h0` the attachment height and `h1` the free-end height. The physical restriction is `h0 >= h1`. For the initial family, propose `h1 > 0` to retain a genuine vertical outer face; zero-height wedges require separate agreement.

```text
0 <= s <= L
b(s) = b > 0
h0 >= h1 > 0
h(s) = h0 - (h0 - h1) * s / L
A(s) = b * h(s)
V = b * L * (h0 + h1) / 2
alpha = atan((h0 - h1) / L)
```

The upper elevation is constant. All cross-sections normal to the physical extrusion axis are rectangular. The lower elevation varies linearly over the **entire** range. For `h0 > h1`, a single planar inclined underside meets the vertical free-end face directly. No horizontal toe, horizontal root land, kink, second inclination, intermediate step or additional transition is permitted. For `h0 = h1`, the family reduces to the established constant rectangular prism. A separate Schmiege length is neither required nor authorized. One additional independent height is sufficient relative to a constant rectangular feature, subject to the existing placement representation.

| Geometry | Initial planned scope |
| --- | --- |
| Principal B | Existing constant rectangular extrusion along +Z |
| Ordinary additions | Existing constant rectangular family |
| Schmiegen | Exact constant-width, horizontal-top additions with one continuous planar underside |
| Reductions | Existing exact rectangular family; existing separately authorized conservative path unchanged |
| Inclined upper faces, width variation, compound undersides, curved geometry | Unsupported |

Retain raw source-local millimetres, the existing principal +Z and canonical feature +X/+Y axes and local frames. `h0` and `h1` refer to the physical attachment and free end, not the canonical start and end. For an addition on the negative side of B, the canonical positive extrusion runs from free end to attachment, so `h_start = h1`, `h_end = h0`. On the positive side the order is reversed. Do not impose `h_start >= h_end` on both sides. The constant upper elevation (or an equivalent unambiguous datum) determines the moving centre of each rectangular section; the extrusion vector remains horizontal and is not the inclined line joining section centres. The precise parameter contract and representation are to be agreed during GEO-08 architecture.

The family is a restricted variable-height rectangular sweep, not an ordinary constant-profile prism when the heights differ. Use exact parameter-only construction and independent geometric qualification; do not substitute a bounding or inscribed additive box, a staircase, or an approximate fit. Reject any unsupported or inconclusive addition and withhold the complete model. No new recognition tolerance, nominal rounding or approximation policy is introduced.

Schmiegen are additions only. The existing GEO-05-D12/GEO-06 conservative reduction policy survives as a separate explicitly authorized path, with informed preview and complete qualification. The default automated reinforcement eligibility policy should be exact-only until any use of conservative models has its own engineering acceptance rules. A conservative geometry qualification is not structural or reinforcement approval.

## 3. Observations motivating GEO-07 and GEO-08

| Specimen | Established observation | Consequence |
| --- | --- | --- |
| `COL_1-POCKET_1-SIDECUT-HEAD_2-SIDES-VARIABLECORBEL.smd` | Original GEO-03 representation displays two reductions (35.640 and 257.634 litres, rounded); translation reports `A[1]: addition boundary is not an orthogonal box`. Operator confirms a Schmiege. | Preserve the original geometry. The current family correctly rejects the addition; investigate exact support under GEO-08. The failure is not attributable to the two head reductions merely because they are displayed. |
| `COL_STEPPED-HEAD_3-SIDES_DOUBLE-CORBEL.smd` | A connected stepped reduction is represented by `R[0]`. The preview reports original volume 96,991,912.4621 mm³, envelope 149,839,921.684 mm³ and additional omission 52,848,009.2214 mm³ (54.487% of original reduction), with a reported +U maximum of 200 mm. | Do not use this encompassing envelope as the engineering interpretation for reinforcement. Investigate exact subdivision into rectangular constituents. The number, dimensions and preferred partition require actual geometric verification. |
| `COL_PLAIN_WIDE-HEAD.smd` and `COL_SINGLESIDE-CUT-HEAD_2-SIDES-CRANECORBEL.smd` | Screenshots motivate examination of inclined additions and widened heads. | Investigate as GEO-08 candidates; retain negative outcomes until their actual geometry satisfies the new family and complete qualification succeeds. |

These observations come from the operator's screenshots and findings, not a fresh source-level or numerical analysis of the specimens.

## 4. GEO-07 — Exact constructive subdivision

**Direction accepted.** Detailed partitioning policy and interfaces remain open.

### 4.1 Separate connectivity from engineering identity

Preserve the original validated solid `S`, principal `B`, and original GEO-03 Boolean residual collections `A[]` and `R[]`. A connected residual is evidence of material connectivity, not necessarily a single engineering feature. Introduce a derived constructive subdivision before parameter extraction, with an explicit parent-to-child mapping. Existing GEO-03 geometry and native export remain authoritative within their original contracts.

For a residual `C_i` (addition or reduction), seek a supported exact partition:

```text
C_i ≡ union_j C_ij
V(C_ij ∩ C_ik) = 0, j ≠ k
V(C_i) = sum_j V(C_ij)
```

Every child retains its parent's constructive role, source-local placement and recorded parent identity. Child references are distinct from original Boolean residual indices. Shared boundaries are permitted, subject to valid geometry. An artificial partition face is not an original source face.

### 4.2 Qualification obligations

- Verify every child is a valid positive-volume supported solid; preserve parent geometry.
- Establish child containment within the parent and pairwise absence of positive-volume intersection.
- Establish exact parent/union equivalence through empty directed solid residuals and complete bidirectional bounded-face coverage, with analytical/measured volume agreement. Compare the external boundary of the assembled union, not internal subdivision faces.
- Retain the existing GEO-06 admissibility and complete-element regeneration/qualification; preserve all previously accepted numerical policies (`1e-7 mm` linear/Boolean; `1 mm³` absolute volume comparison, never a residual-discard threshold).
- Do not infer a unique original construction history. Multiple valid rectangular partitions may exist. Select a deterministic engineering-useful partition using an explicitly agreed policy; do not invent a reinforcement-specific ranking in advance.
- Preserve full-precision dimensions and inputs; do not heal, snap or approximate through stair-step discretization.
- If an exact, admissible subdivision cannot be established, reject or enter the separately authorized conservative reduction path only where applicable. No fallback for unsupported additions.

### 4.3 Processing order

1. Attempt exact direct interpretation of each original constituent.
2. Where necessary, attempt exact constructive subdivision into the supported family. GEO-07 initially targets constant rectangular children; GEO-08 adds the narrowly restricted Schmiege family to exact interpretation.
3. Qualify the subdivision, then translate its child constituents using the existing engineering processing path.
4. Consider the established individual conservative reduction policy only when exact interpretation is unavailable and the caller explicitly requests/authorizes it; no automatic approval.
5. Require complete GEO-06 qualification or withhold the complete model.

The current correspondence contract must be deliberately adapted to the intermediate qualified child collection; original-to-child lineage and child-to-parameter bijection must both remain verifiable. Do not casually reinterpret existing indices or change existing export contracts.

### 4.4 Initial acceptance objectives (for subsequent detailed specification)

- Investigate the stepped-head specimen and establish an exact rectangular reduction subdivision if feasible. The operator's two-box interpretation is an initial hypothesis, not a guaranteed decomposition.
- Verify deterministic outcomes under input order changes; reject ambiguous/unsupported partitions unless a policy resolves them.
- Preserve all existing exact and negative specimen outcomes except explicitly agreed new supported cases; retain S6 authorization and omission controls. Do not approximate a genuine Schmiege by rectangular subdivision; its exact interpretation belongs to GEO-08.
- Demonstrate that an exact subdivision is preferred over an oversized conservative envelope.
- Add synthetic tests for shared-face rectangular children, alternative partitions, gaps, overlaps, mismatched union geometry and nonrectangular constituents.
- Qualify native Linux and Windows builds; use the existing visualiser to inspect subdivision and qualification evidence as a downstream consumer. Any required UI change is separately scoped.

## 5. GEO-08 — Exact additions with continuous underside Schmiege and coverage assessment

The project-owner clarification restores the original narrow tapered-addition development direction, now explicitly restricted to a single straight lower edge from attachment to free outer face. GEO-08 follows GEO-07. Detailed architecture and implementation authorization remain pending. Do not reopen GEO-06 or weaken its qualification contract.

### 5.0 Family qualification objectives

- Inspect actual source geometry of the inclined-corbel and wide-head specimens; establish the supported family from face planes, measured dimensions, attachment and containment evidence, not from filenames or screenshots alone.
- Recover the exact physical root/free-end heights, constant width, extrusion length and placement. Verify horizontal top, vertical sides and outer/attachment faces, and a single planar lower face with no intervening horizontal or inclined segments. Coplanar topological subdivisions alone do not imply a change of geometry.
- Build the exact addition from parameters alone; independently compare with the original addition and a freshly generated parameter reference. Preserve the accepted bidirectional residual, bounded-face and volume checks, admissibility and complete-element qualification.
- Test constant-height limit, +X/+Y features on both principal sides, nonzero origins and non-nominal dimensions. Reject reversed physical taper, multi-segment underside, toe/land, inclined top, varying width, unsupported reductions and all inconclusive geometry. Keep zero-height wedges out of the initial proposal.
- Reuse existing rectangular instances where possible; agree any representation changes before coding. Extend downstream presentation, analytical volume and regeneration only as necessary. No generic polygon/loft framework, approximation or new dependency is implied.
- Requalify all existing accepted specimens, explicitly identify newly supported cases and retain unrelated failures and existing conservative authorization controls. Qualify on Linux and Windows before integration.

### 5.1 Measure practical coverage

Agree a representative, authorized production corpus and the unit of assessment before counting. Prefer one result per physical element, not one result per constituent. Preserve the population definition, sample selection, source identities, test revision and all outcome categories.

Report separately:

- Exact, complete, independently qualified elements.
- Explicitly authorized conservative geometric qualifications (not counted as exact).
- Unsupported geometry, including Schmiegen outside the restricted family.
- Other failures or inconclusive qualification.
- Missing/unusable source inputs, with their treatment in the denominator stated explicitly.

Define exact coverage as `100 × N_exact / N_in_scope`, where `N_in_scope` is the agreed representative population including unsupported/inconclusive cases. Report excluded inputs separately; no silent removal to improve coverage. The existing small regression corpus cannot establish the production coverage rate. A coverage estimate from a sample is not proof of a population guarantee.

The project objective is >95% correct handling of the agreed cases, with explicit safe rejection of the remainder. Recommend tracking exact complete geometry coverage separately from any future reinforcement-ready coverage; the latter requires reinforcement-specific validation that has not yet been implemented.

### 5.2 Decision gate

After GEO-07 and GEO-08, measure the practical coverage of the combined rectangular and single-underside family. If adequate, proceed to downstream architectural discussion without further family expansion. If inadequate, quantify leading rejection categories and decide separately whether additional exact geometry is justified. Do not weaken qualification to reach the target. The >95% objective is a coverage target, not permission for 5% incorrect accepted geometry.

## 6. Downstream boundary

GEO-IFC implementation is deferred until the engineering geometry contract and constructive subdivision are sufficiently stable and the GEO-08 family and coverage gate has been assessed. Preserve the already accepted IFC4 ADD2 TC1 / IFC-SPF direction; the entity mapping and implementation technology remain open. REINF consumes the internal qualified parameter model, not IFC or presentation geometry. An accepted IFC export is not a prerequisite of the native reinforcement model.

## 7. Governance and verification boundary

GEO-VIS-PARAM R01 and Linux operator acceptance are complete. The submitted Windows qualification passed all 25 criteria over RDP, and the owner accepted Linux AC-49 as PARTIAL. Independent review of the integration candidate, separate merge authorization and formal closure remain pending. The GEO-06 contract continues to apply. This scope record authorizes no implementation, source change, merge or waiver. [GEO-VIS-PARAM technical record](GEO-VIS-PARAM.md)

Live GitHub access was unavailable during preparation of the original scope. GEO-VIS-PARAM-INT01 subsequently verified the live refs and reconciled the [development roadmap](smdviewer-Development-Roadmap-20261205.md) with [AGENTS.md](../AGENTS.md). Verify the actual refs and applicable instructions for each subsequent assignment.
