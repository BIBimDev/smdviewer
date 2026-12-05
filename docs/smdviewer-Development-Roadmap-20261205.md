# smdviewer — Revised development roadmap

**Repository:** `BIBimDev/smdviewer`\
**Revision:** 20261205\
**Purpose:** Mass reinforcement processing of precast concrete elements, using an independent engineering geometry model.\
**Status:** Owner-agreed direction consolidated in the GEO-VIS-PARAM-INT01 candidate. Integration review and authorization remain pending.

## 1. Milestone sequence

| Milestone | Objective | Status / gate |
| --- | --- | --- |
| GEO-00 | Native C++20 SMD parsing, JSON bridge, WASM | Accepted and closed |
| GEO-01 | Validated planar OCCT face conversion | Accepted and closed |
| GEO-02 | Closed shell and validated connected physical solid | Accepted and closed |
| GEO-03 | Principal recognition and Boolean decomposition | Accepted and closed |
| GEO-Visualiser | Optional native inspection | Accepted and closed |
| GEO-Export | Native JSON/BREP geometry persistence | Accepted and closed; historical Windows/MSVC qualification remains outstanding |
| GEO-04 | Dependency-free parameter contract and rectangular principal | Accepted and closed |
| GEO-05 | Individually qualified rectangular additions and reductions; explicit conservative reduction authorization | Accepted and closed |
| [GEO-06](GEO-06.md) | Complete parameter-only regeneration and independent qualification | Accepted and closed, PR #29 |
| [GEO-VIS-PARAM](GEO-VIS-PARAM.md) | Parametric visualisation and informed authorization (D01–D17) | R01 and Linux operator acceptance complete. Supplementary Windows technical qualification passed over RDP. Linux AC-49 is owner-accepted as PARTIAL. Integration review, separate authorization and formal closure remain pending. |
| **GEO-07** | **Exact constructive subdivision of connected Boolean residuals into supported non-overlapping rectangular constituents** | Next engineering milestone; direction accepted; detailed architecture and implementation authorization pending |
| **GEO-08** | **Exact additions with a continuous underside Schmiege and production coverage assessment** | Direction restored and narrowed by owner clarification; detailed architecture and implementation authorization pending |
| GEO-IFC | Parametric BIM exchange | Deferred until GEO-07 and GEO-08 are qualified and the coverage/family-scope decisions are settled; separate architecture and implementation agreement required |
| REINF | Independent native parametric reinforcement processing | Downstream; consumes qualified internal engineering model; not dependent on IFC runtime or output |
| Later engineering stages | Structural design and workshop-drawing generation | Future; separate requirements and qualification |

## 2. Revised engineering policy

- Current qualified code supports constant rectangular extrusions. Planned GEO-08 extends additions only to constant width, horizontal top and a single straight underside from attachment to vertical free outer face, with physical `h0 >= h1` (positive free-end height proposed for initial scope). `h0 = h1` is the ordinary rectangular limit. No horizontal toe or land, kink, intermediate transition or compound underside. Preserve canonical +X/+Y axes; canonical endpoint heights may occur in either order.
- Until GEO-08 is qualified, genuine Schmiegen remain unsupported. Thereafter, reject all additions outside the narrowly accepted family. No approximation of additions, and no stair-step approximation masquerading as exact subdivision.
- Prefer exact subdivision over conservative approximation. Preserve original Boolean residuals as evidence and retain parent/child correspondence.
- Existing individually authorized conservative reductions remain available under GEO-05/GEO-06. Preview is not authorization; geometric approval is not structural approval. No automatic use for mass reinforcement is established.
- Practical production target: >95% correct case coverage, with explicit rejection of unsupported cases. Measure coverage on an agreed representative corpus, rather than extrapolating from current regression specimens. Exact coverage, conservative qualifications and future reinforcement eligibility are separate metrics.

## 3. Engineering data flow

```text
Source SMD
    |
GEO-00/01/02: parse, topology, validated S
    |
GEO-03: S, B, connected Boolean A[], R[]
    |                         \
    |                          GEO-Export / original inspection
    |
GEO-07: exact qualified constructive subdivision
    |
GEO-04/05 + GEO-08: exact rectangular and restricted variable-height addition parameters
    |
GEO-06: complete parameter-only regeneration + qualification
    |
Qualified internal engineering model
    |                 |                      |
GEO-Visualiser     GEO-IFC (deferred)     REINF (future)
    |                 |                      |
Inspection         External IFC-SPF      Native reinforcement
```

GEO-08 extends the existing native engineering model with the restricted exact addition family and assesses production coverage; it does not introduce a separate CAD framework or a new mandatory external runtime dependency. Further geometry families may be considered only if measured practical need justifies them. The browser viewer and native visualiser remain research/inspection tools, not engineering systems of record.

## 4. Near-term work sequence

### Gate A — Close GEO-VIS-PARAM

R01 supervisory source review and Linux operator acceptance are complete. The owner accepted the documented Linux AC-49 predecessor failures as an explicit limitation. The submitted Windows x64/MSVC evidence records 25/25 criteria, 247/247 CTests and actual desktop OpenGL suites over RDP. Physical-console testing and separate Windows operator acceptance remain unestablished. Complete independent review of the INT01 candidate, obtain separate merge authorization, then verify integration and synchronization. [GEO-VIS-PARAM technical record](GEO-VIS-PARAM.md)

### Gate B — GEO-07 architecture and implementation

Establish the exact constructive subdivision contract, decision rules for multiple partitions, parent-child correspondence, qualification methods, interfaces and acceptance criteria. Investigate stepped-head geometry and determine whether the intended rectangular subdivision is feasible without altering original material. Preserve predecessor scope and tests. Implement only after agreement; run primary Linux, independent review and supplementary Windows qualification, then integrate and close.

### Gate C — GEO-08 exact Schmiege family and coverage

Agree the restricted addition parameter contract, physical root/free-end heights versus canonical endpoints, constant top datum, exact construction and independent qualification. Verify actual specimen geometry and qualify Linux/Windows implementations. Preserve all GEO-06 admissibility, regeneration and authorization policies. Agree representative population and denominator; measure exact complete qualification and explicit rejection outcomes. Assess whether the combined rectangular and single-underside family reaches the >95% target. Further extensions require measured justification and separate authorization.

### Gate D — Downstream readiness

Only after the preceding engineering decisions are settled, discuss GEO-IFC entity mapping, representation and interoperability. Retain IFC4 ADD2 TC1 and IFC-SPF as the accepted direction, with no assumption of MVD compliance. Preserve separation from the internal parameter contract. REINF remains an independent stream; IFC is an external interface, not a dependency of native reinforcement processing. Establish reinforcement eligibility and engineering design checks in their own assignments.

## 5. Governance and permanent records

Continue using [AGENTS.md](../AGENTS.md), milestone references in `docs/`, GitHub as source of truth and the established owner/ChatGPT/Codex review sequence. Preserve the accepted geometry, coordinate and numerical contracts. No changes to code or repository are authorized by the roadmap alone.

Live GitHub connector access was unavailable during preparation of the original roadmap. GEO-VIS-PARAM-INT01 subsequently reverified integrated GEO-06 at `469931fe8afe34e50e53a73c0654093cab6b66d3` and the published GEO-VIS-PARAM implementation at `0bcd299ea8ab1df34ad11e94fbaa6e9668afcb28`. The Windows qualification reports the same implementation commit. Subsequent assignments must verify their actual refs and source.

The [companion GEO-07/08 engineering scope](GEO-07-08-Engineering-Scope-20261205.md) contains the geometric rationale, subdivision obligations, restricted Schmiege family and coverage proposal.
