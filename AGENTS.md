# AGENTS.md — BIBimDev/smdviewer

## 1. Purpose and governance

Develop an independent, predominantly headless engineering system for precast concrete elements: STRAKON/DICAD geometry extraction, geometric processing, parametric interpretation, BIM exchange, reinforcement, structural design and workshop-drawing generation.

The browser viewer and native GEO-Visualiser are research and inspection tools, not the engineering system of record. These instructions govern the repository and its subdirectories unless superseded by a deliberately introduced, more specific `AGENTS.md`.

Authoritative repository: `BIBimDev/smdviewer`; integration branch: `main`.

### Working principles

1. **Inspect the actual baseline.** Before proposing or making code changes, inspect the applicable instructions, relevant source, current branch, commit SHA and working-tree status. Fetch/check the remote when currency matters. A dated report is not proof of the current state.
2. **Require an agreed task.** Discuss requirements and acceptance criteria before implementation. Use small, independently testable milestones. No source changes, commits, pushes, merges or rebases without explicit authorization for the specific task.
3. **Protect team work.** Preserve existing changes. Work on a task branch and submit a reviewable pull request. Never force-push, alter another contributor's branch or merge without authorization.
4. **Separate evidence from interpretation.** The SMD format is reverse-engineered from limited specimens, not an authoritative DICAD specification. Distinguish established requirements, sample-verified findings, inferences, proposals and unknowns. Reject unsupported inputs explicitly; do not invent semantics.
5. **Preserve source evidence.** Original SMD B-rep geometry is authoritative. Retain vertex coordinates and order, ordered face loops, flags, names, plane equations, block tags, source identities and recorded transformations. Derived geometry, feature interpretations and parameterizations never replace that evidence.
6. **Keep coordinate systems explicit.** Distinguish raw source-local geometry, recorded B-rep transformations, element placement and project/global placement. Do not infer project-global semantics from `verticesWorld` or silently compose transformations. Specify units, tolerances and numerical policies.
7. **Maintain module boundaries.** Prefer native C++20 for engineering components. Keep processing independent of STRAKON at downstream interfaces, IFC, Qt, OpenGL, Three.js, DOM and viewer state where these are not essential to the component's purpose. Preserve accepted interfaces and both viewers unless separately authorized to change them.
8. **Test before claiming success.** Run focused tests and relevant regression builds; report exact commands and outcomes. Include malformed input and negative controls. Never claim unexecuted platform, application or operator verification.
9. **Respect confidentiality.** Do not publish proprietary `.kon` files, drawings, credentials, internal project information or additional specimens without permission. Generated engineering exports belong outside the public browser asset tree; do not submit confidential geometry to external validation services without authorization.

## 2. Accepted baseline and architectural contracts

The accepted GEO-05 integration and GEO-06-INT01 starting baseline is `main` at `523e9d215bbc85f9ad3770fe7a2a8cc10f411695`, tree `5bbfaab865088f0b99a0de440d99cd946274e2e6`. [GEO-05, PR #28](https://github.com/BIBimDev/smdviewer/pull/28)

GEO-06 is accepted and closed. PR #29 integrated it into `main` at `469931fe8afe34e50e53a73c0654093cab6b66d3`, tree `04f62d32e487b3c8220c816e54903e4877325dc5`. The independently reviewed and Linux- and Windows-qualified GEO-06 implementation is `1f98aded416e04c8343734f41905d73c18de3f2a`, tree `63253c1c0ce7010ea962b58f3296ee01aeaceefa`. [GEO-06 technical record](docs/GEO-06.md), [PR #29](https://github.com/BIBimDev/smdviewer/pull/29)

The historical GEO-04 integration baseline verified on 20261130 was `62a38af6314646a3d22b55f9467a70f2ef0a77c8`, with reviewed implementation tree `6c7902329656f92f88abec1db11f441be82085f8`. Check the live repository and working tree for each assignment. [GEO-04, PR #25](https://github.com/BIBimDev/smdviewer/pull/25)

The following milestones are accepted and closed. Historical implementation details, test results and limitations reside in their referenced documents and Git history, not in this governance file.

| Milestone | Accepted scope | Reference |
| --- | --- | --- |
| GEO-00 | Native C++20 SMD parser, native JSON bridge and WASM integration | [libsmd/README.md](libsmd/README.md), [INT01](docs/GEO-00-INT01.md), [INT02](docs/GEO-00-INT02.md) |
| GEO-01 | Validated planar OCCT faces with source correspondence | [GEO-01B](docs/GEO-01B.md), [GEO-01C](docs/GEO-01C.md) |
| GEO-02 | Closed shell and validated connected physical solid | [GEO-02B](docs/GEO-02B.md), [GEO-02C](docs/GEO-02C.md) |
| GEO-03 | Principal prism, Boolean differences and qualified reconstruction | [GEO-03A](docs/GEO-03A.md), [GEO-03B](docs/GEO-03B.md), [GEO-03C](docs/GEO-03C.md) |
| GEO-Visualiser | Optional native read-only geometry inspector | [GEO-VISUALISER.md](docs/GEO-VISUALISER.md) |
| GEO-Export | Native JSON/BREP persistence, headless CLI and viewer export | [GEO-EXPORT.md](docs/GEO-EXPORT.md) |
| GEO-04 | Typed Family.Type contract, column classification and qualified rectangular principal body B | [GEO-04.md](docs/GEO-04.md), [libparametric/README.md](libparametric/README.md) |
| GEO-05 | Individually qualified rectangular additions and reductions, including authorized conservative reduction envelopes | [GEO-05.md](docs/GEO-05.md) |
| GEO-06 | Complete parametric regeneration and qualification against `S` or qualified `Sh` | [GEO-06.md](docs/GEO-06.md) |

### Source and operational geometry

- `libsmd/` is the authoritative production SMD parser, also compiled to WASM for the browser. The original TypeScript parser is a regression oracle, not a production fallback. Parser JSON v1 is diagnostic interchange, not a lossless source archive.
- `libgeometry/` uses native OCCT topology and geometry, not a parallel half-edge model. The accepted build requires OCCT **8.0.1 exactly**. Changes to this baseline require explicit agreement and qualification.
- The accepted initial source scope is planar polygonal faces with straight edges and one connected physical solid per supported dataset. General STRAKON input, assemblies, curved source geometry and arbitrary construction histories are not established capabilities.
- Preserve source-to-kernel correspondence and distinguish source, derived and generated faces. OCCT traversal ordinals are not persistent source identifiers. No silent healing, snapping, topology simplification or tolerance relaxation.
- All accepted geometry is expressed in raw source-local millimetres, with recorded STRAKON, element and project transforms unapplied. Feature-local and future project placements must be defined explicitly.

These provisions consolidate the enduring GEO-01-D01 through GEO-01-D10 architectural decisions; their original record remains in Git history.

### Constructive decomposition (GEO-03)

| Symbol | Meaning |
| --- | --- |
| `S` | Validated complete physical element solid |
| `B` | Derived principal constant-cross-section prism |
| `A[]` | Individual additions |
| `R[]` | Individual reductions |

```text
A = S \ B
R = B \ S
S = (B \ R) ∪ A

Here A and R denote the unions of their respective body collections.
```

The accepted principal-prism recognition rule is restricted to a source-local +Z extrusion with a rectangular XY section. Neither the decomposition nor a successful reconstruction establishes the original construction history, unique family interpretation, mould design or manufacturing sequence.

Use the established `1e-7 mm` Boolean/classification tolerance and `1 mm³` absolute reconstruction-volume comparison for the qualified GEO-03/GEO-Export scope. Volume agreement alone is insufficient: require empty directed solid residuals and complete bidirectional bounded-face coverage. Do not discard positive-volume residuals or enlarge tolerances silently. Any new operation must have an explicitly agreed numerical policy.

### Native persistence and inspection

- Preserve `smd_geometry::ExportBodies` (`S`, `B`, `A[]`, `R[]`) and the existing `exportBrep()` / `importBrep()` interface.
- GEO-Export uses one version-1 JSON file per element containing OCCT ASCII BREP `VERSION_3` solids, without cached presentation meshes or normals. It preserves processed geometry, not the complete original source evidence or its provenance.
- Exporters and downstream engineering modules must remain independent of viewer selections and display geometry. Existing viewers remain functional; native session tags are transient annotations.
- The operational default export directory is repository-root `exports/`, excluded from ordinary Git staging and the browser production asset tree. This is not a filesystem security boundary. Libraries receive explicit destinations; preserve existing output files on failure.

See [GEO-EXPORT.md](docs/GEO-EXPORT.md) and [libgeometry/README.md](libgeometry/README.md) for the qualified specimens, API, build instructions and outstanding platform limitations. GEO-Export Windows/MSVC qualification remains outstanding at this baseline. Additional specimens in the repository are not automatically qualified.

## 3. Accepted development roadmap — revised 20261205

The next engineering objective is a qualified parametric model for dependable mass reinforcement processing of precast elements.

Use consecutive short GEO milestone identifiers for the next geometric stages. GEO-IFC and REINF are distinct downstream development streams.

| Milestone | Objective | Status |
| --- | --- | --- |
| GEO-04 | Family.Type contract, column classification and rectangular principal body `B` | Accepted and closed after administrative integration |
| GEO-05 | Individually qualified rectangular additions `A[]` and reductions `R[]`, including authorized conservative reduction envelopes | Accepted and closed after integration of PR #28 |
| GEO-06 | Complete parametric regeneration and qualification against `S` or a qualified `Sh` | Accepted and closed after integration of PR #29 |
| GEO-VIS-PARAM | Native parametric inspection and informed conservative authorization | D01–D17, R01 and Linux operator acceptance complete. Supplementary Windows x64/MSVC qualification passed over RDP. The owner accepted Linux AC-49 as PARTIAL. Candidate review, separate merge authorization and formal closure are pending. |
| GEO-07 | Exact constructive subdivision of connected Boolean residuals into qualified rectangular engineering constituents | Next engineering milestone after GEO-VIS-PARAM closure. Detailed architecture and implementation authorization pending. |
| GEO-08 | Exact additions with continuous underside Schmiege and representative production coverage assessment | Detailed architecture and implementation authorization pending |
| GEO-IFC | Parametric IFC exchange | Deferred until GEO-07 and GEO-08 are qualified and the engineering model, family scope and coverage decisions are settled. Requires separate architecture and implementation authorization. |
| REINF | Independent headless parametric reinforcement modules | Future independent downstream development stream |
| Later engineering stages | Structural design and workshop-drawing generation | Future work with separate requirements and qualification |

Permanent records are maintained in [GEO-04.md](docs/GEO-04.md), [GEO-05.md](docs/GEO-05.md), [GEO-06.md](docs/GEO-06.md) and [GEO-VIS-PARAM.md](docs/GEO-VIS-PARAM.md). The [development roadmap](docs/smdviewer-Development-Roadmap-20261205.md) and [GEO-07/08 engineering scope](docs/GEO-07-08-Engineering-Scope-20261205.md) guide subsequent architecture discussions.

### GEO-04 — accepted architectural decisions (20261127)

GEO-04 establishes the internal parametric engineering contract and its first qualified geometric family. It consumes the accepted GEO-03A result; it does not replace or extend the existing recognition rule.

| Decision | Accepted requirement |
| --- | --- |
| GEO-04-D01 | Separate geometric family, constructive role (principal/addition/reduction) and engineering classification. Reuse geometry families across roles. Permit future nonrectangular families, including corbels with an inclined underside (*Schmiege*), without implementing them now. |
| GEO-04-D02 | Implement only `RectangularPrism` in GEO-04. |
| GEO-04-D03 | Use section-centred canonical coordinates: origin at the centre of the starting section; longitudinal axis +Z; source-aligned orientation for GEO-04. Preserve the translation to source-local coordinates. |
| GEO-04-D04 | Extract parameters from the existing `PrincipalPrismCandidate`; do not duplicate principal-prism recognition. Do not change `ExportBodies` or its JSON/BREP contract. Recognition from independently supplied solids is deferred. |
| GEO-04-D05 | Use strongly typed, dependency-free C++20 parameter structures, independent of OCCT, SMD parsing, IFC and presentation technology. |
| GEO-04-D06 | Preserve recovered dimensions without nominal rounding. Defer automatic type consolidation, nominal catalogue matching and persistent type administration. |
| GEO-04-D07 | Establish an independent `libparametric/` module with a dependency-free parameter contract and an OCCT-dependent adapter for extraction, regeneration and qualification. Preserve existing module interfaces and make the new build optional. |
| GEO-04-D08 | Regenerate `B` from parameters alone; independently qualify the regenerated solid against the accepted reference `B`, including validity, placement, volume, empty directed solid residuals and complete bidirectional bounded-face coverage. Preserve inputs. |
| GEO-04-D09 | The project-owner-confirmed filename prefixes `COL` (Column) and `ST` (Stütze) identify columns. Keep filename-based engineering classification separate from geometric recognition; unrecognized names remain unclassified. Do not infer feature counts or other semantics from the remaining filename. |
| GEO-04-D10 | Cross-sectional dimensions are type parameters; extrusion length and placement are instance parameters. |

For `RectangularPrism`, the canonical domain in millimetres is `-bx/2 <= x <= bx/2`, `-by/2 <= y <= by/2`, `0 <= z <= L`. The type defines `bx, by`; the instance defines `L` and the canonical origin in source-local coordinates. The initial orientation is identity. Recover the origin from the XY midpoint and minimum Z of the GEO-03A candidate; do not apply recorded STRAKON transformations. Preserve non-nominal dimensions and offsets.

Store type parameters by value initially. No central family/type catalogue, deduplication, persistence scheme or Revit integration is required or authorized in GEO-04. A future, separate import-mapping module shall assign the appropriate internal Family.Type from the existing Revit family; its mapping rules, interface and technology remain deferred.

GEO-04 qualification targets reference `B`, not complete solid `S`. Let `Bp` be the supplied regenerated body and `Bt` a freshly constructed body from parameters alone. Successful qualification establishes both `B ≡ Bp` and `Bp ≡ Bt`; mutual B/Bp equivalence alone does not prove compliance with the parameter-defined family (R01). Preserve the established `1e-7 mm` linear/Boolean tolerance, `1 mm³` absolute volume comparison, empty directed solid residuals, complete bidirectional bounded-face coverage and input preservation. The volume tolerance is not a residual-discard threshold: every detected positive-volume residual fails. See [docs/GEO-04.md](docs/GEO-04.md) for the accepted API, diagnostics, tests and limitations.

### GEO-05 — parametric feature processing

- GEO-05 D01–D12 and P01–P12 define the accepted architecture for translating the actual GEO-03 constituents into one collection-level parameter model. Features use X or Y extrusion in the canonical axes of B. The adapter retains role and input-collection correspondence, and each exact constituent independently qualifies against its reference.
- Additions require exact rectangular geometry and one bounded longitudinal sweep-side attachment. Nonrectangular reductions require explicit caller authorization against the individual current reference. Establish `R ⊆ Rh ⊆ B`, quantify `Rh ∖ R` and preserve `R`. A failure on any constituent withholds the complete model.

### GEO-06 — complete parametric regeneration and qualification

- **D01–D04.** Use the existing dependency-free C++20 `ParametricElement`. Regenerate complete geometry from parameters alone, applying reductions before additions in deterministic constituent order. Keep regeneration separate from reference qualification.
- **D05–D09.** For exact elements require `Sp ≡ S`. Independently require `Sp ≡ St`, where `St` is freshly regenerated from parameters. For conservative elements construct `Sh` independently from original `B`, original additions, original exact reductions and independently measured authorized envelopes. Require `Sp ≡ Sh` and `Sh ⊆ S`. Verify constituent correspondence and individual current GEO-05 D12 authorization independently. Equivalence requires empty directed solid residuals and complete bidirectional bounded-face coverage.
- **D10–D11.** Require disjoint solid material among partial bodies in the original, regenerated and idealized collections, including exact reductions and conservative envelopes. Additions may share boundaries with `B` but must have zero common solid material with it. Reductions must remain contained in `B`. Shared boundaries are permitted subject to valid topology. Require exactly one valid connected final solid. Valid empty or multi-solid intermediate material and auxiliary omission collections are permitted.
- **D12.** Preserve caller-owned inputs, raw source-local millimetres, the principal +Z and feature +X/+Y axes, and the existing feature-local frames. Leave recorded STRAKON, element and project transformations unapplied. Keep the `1e-7 mm` linear and Boolean tolerances and the `1 mm³` absolute volume comparison. Every detected prohibited positive-volume overlap or unexplained residual fails. For admissible constituents, verify the analytical volume `V(Bp) + ΣV(Ap_i) − ΣV(Rp_j)`. Independently establish `Oi = Rh_i ∖ Ri` and `O = S ∖ Sh` and verify their volume and material correspondence in both directions. The disjoint envelopes make the individual omission volumes additive.
- **D13–D15.** Reuse the existing native infrastructure and dependencies. Withhold qualification when any mandatory check fails or is inconclusive. Additional families, IFC and reinforcement are separate work.

The constructive unions describe material assembly. The GEO-06 admissibility checks apply to every partial body before assembly, including when `Sh = (B ∖ ⋃ H_i) ∪ A`, with `H_i = Rh_i` for authorized conservative reductions and `H_i = Ri` for exact reductions. The original SMD B-rep remains authoritative. Parameter-only regeneration establishes geometry from the supplied model. Source fidelity and conservative authorization require independent qualification. [GEO-06 decisions and qualification record](docs/GEO-06.md)

### Practical engineering geometry scope

Preserve the authoritative original SMD B-rep, the qualified GEO-03 Boolean residuals, any derived constructive children and the qualified engineering parameters as distinct stages with verifiable correspondence. The current qualified families use constant rectangular extrusions. Apply this priority as new exact capabilities are qualified:

1. Attempt exact direct interpretation.
2. Where needed, attempt and independently qualify exact constructive subdivision.
3. Parameterize qualified children exactly and retain their correspondence.
4. Where exact interpretation is unavailable for a reduction, use the existing conservative path only with explicit individual authorization under GEO-05-D12 and GEO-06.
5. Explicitly reject unsupported or inconclusive geometry and withhold the complete model. Unsupported additions have no approximation path.

Keep complete GEO-06 qualification mandatory. Preview does not grant authorization. Conservative geometric qualification does not establish structural approval or reinforcement eligibility. The production coverage target is greater than 95% of an agreed representative population. Define the denominator, report exclusions explicitly and measure exact complete-element coverage, authorized conservative qualifications and future reinforcement eligibility separately. Current regression specimens do not establish production coverage. Retain the established geometric qualification requirements at any observed coverage.

### GEO-07 — exact constructive subdivision

Keep GEO-03 parent residuals intact and retain explicit parent-to-child lineage and child-to-parameter bijection. Every child must be a valid, positive-volume supported solid with its parent's constructive role and source-local placement. Require containment in the parent and zero positive-volume overlap, with shared boundaries permitted subject to valid topology. Independently qualify the assembled union against the parent using empty directed solid residuals, complete bidirectional bounded-face coverage of the external boundary and analytical/measured volume agreement. Preserve full precision, the `1e-7 mm` linear and Boolean tolerances and the `1 mm³` absolute volume comparison. That comparison is no residual-discard or overlap threshold. Agree a deterministic partition policy and correspondence interfaces before implementation. A qualified partition does not establish a unique original construction history.

### GEO-08 — exact additions with continuous underside Schmiege

The planned addition family has constant width, constant upper elevation and one continuous straight underside meeting the vertical free outer face directly. Physical attachment height `h0` and free-end height `h1` satisfy `h0 >= h1`, with positive `h1` proposed for the initial scope. Equal heights retain the rectangular family. Exclude horizontal toe, root land, intermediate transition, compound underside and variable width. Preserve the existing canonical +X/+Y axes and placements. Physical attachment/free-end heights map to canonical start/end in either order, depending on attachment side.

Agree the exact parameter contract, placement, independent recognition, parameter-only regeneration and qualification in GEO-08 architecture. Until qualification, genuine inclined additions remain unsupported. Reductions retain their existing family and individually authorized conservative path. Measure representative coverage of the combined family before deciding whether further exact families are justified.

### GEO-IFC — external parametric BIM exchange

- **GEO-IFC-D01 accepted:** IFC4 ADD2 TC1, STEP physical file format (IFC-SPF). Other schemas are deferred. Do not claim MVD compliance without qualification.
- Export the parametric principal body and identifiable additive/subtractive features, preserving their parameters, type/occurrence relationships and placements. B-rep and tessellated production representations or fallbacks are excluded from this development objective.
- Investigate parameterized profiles, swept solids, type assignment, additive/subtractive IFC feature relationships and constructive Boolean alternatives. Their precise mapping and receiving-application support remain open. Derived bodies must not be counted as separate physical precast elements or as duplicate material.
- Preserve source-local millimetres; no unverified project placements, material properties or manufacturing semantics. The semantic context, spatial scaffold and GUID policy require detailed agreement.
- Keep IFC serialization separate from parametric recognition and native JSON/BREP persistence. Investigate an IfcOpenShell entity-only build versus a restricted native writer; no technology has been selected. Do not compromise the accepted OCCT baseline to accommodate an IFC dependency.
- Qualify schema, entity semantics, parameters, feature relationships and independent geometric reconstruction. Test actual interoperability with selected applications; rendering alone is insufficient.

### REINF — independent engineering processing

Develop our own headless parametric reinforcement modules consuming the internal qualified engineering model. IFC is an intermediate development deliverable and a useful external interface, **not** a required input, internal data format or runtime dependency of reinforcement processing. Visualiser presentation is also independent of native reinforcement processing. Third-party reinforcement generation is not a GEO-IFC acceptance requirement. Reinforcement rules, engineering design criteria and their qualification are separate future tasks.

```text
Source SMD -> GEO-00/01/02 -> S -> GEO-03 -> S, B, original A[], R[]
                                                     |
              +---------------------+----------------+------------------+
              |                     |                                   |
       Original inspection     GEO-Export              Exact direct interpretation or
                                 JSON/BREP              qualified subdivision (GEO-07)
                                                                        |
                                             GEO-04/05 + GEO-08 parameterization
                                             Individual conservative reductions
                                             only with explicit authorization
                                                                        |
                                             GEO-06 regeneration and qualification
                                                                        |
                                                   Qualified internal engineering model
                                                    /                 |                \
                                          GEO-VIS-PARAM       GEO-IFC (deferred)     REINF
                                             Inspection           IFC-SPF         Reinforcement
```

Native geometry persistence, inspection and the two downstream engineering streams remain independently usable within their respective accepted contracts.

## 4. Development, build and verification procedure

- Discuss requirements -> agree architecture and acceptance criteria -> issue a focused Codex assignment -> implement and test -> independently review -> authorize integration -> close the milestone.
- Record architectural decisions explicitly. For multi-milestone work, maintain an agreed working ledger and consolidate the permanent acceptance record in `docs/` at closure. Do not reopen completed stages implicitly.
- Primary environment: Kubuntu/Linux, GCC, C++20 and OCCT 8.0.1. Windows/MSVC is a supplementary target. Pin actual dependency versions, architecture, compiler, runtime and build configuration for each task. Qt is needed only for native viewer work.
- Preserve the default parser-only build and independent WASM path; native geometry and viewer builds remain opt-in. Optional parametric and future IFC dependencies must not leak into builds where the corresponding modules are disabled. No implicit dependency downloads.
- Use focused CTests and relevant fresh build configurations; preserve existing assertions and reference fixture bytes (including LF line endings). Distinguish test counts, automated smoke tests and manual operator acceptance. Document outstanding checks rather than claiming them complete.
- For browser viewer changes, run `npm ci` and `npm run build` in addition to relevant regressions. Do not mix generated-file housekeeping or unrelated repository changes into engineering tasks.
- Consult the milestone references for detailed commands, specimen lists, regression evidence and limitations; avoid maintaining duplicate historical test matrices here.

## 5. Response header, numbering and RIC convention

For substantive conversational responses by an assistant or coding agent, use:

```text
N // YYYY.MM.DD - HH:MM // RIC NN% (IST)
```

- `N`: consecutive answer number within the current conversation; restart at 1 in a new conversation.
- Timestamp: actual local date and time in Asia/Kolkata, 24-hour format; do not invent a time if it cannot be determined.
- `RIC`: Remaining Intellectual Capacity, a subjective estimate of context continuity, not a measured resource counter, token quota or probability of correctness.
- Below an estimated 25%, include **“Cognitive Sanity Warning: RIC below 25%. Further branching is unsafe.”** and propose a concise handover into a fresh conversation.
- The header does not apply to code, program output, commit messages, PR titles, tests, generated files or other artifacts unless explicitly requested.

## 6. Task closure report

At the end of each authorized task, report the task identifier, branch and commit, files changed, build/test commands and results, verified behavior, limitations and unresolved questions, and decisions requiring team review. Stop at the agreed boundary. No silent scope expansion.
