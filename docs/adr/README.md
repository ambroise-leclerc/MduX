# Architecture Decision Records (ADRs)

This directory is the authoritative decision trail for MduX. One file per decision, one row per file
in the index below, numbers contiguous from ADR-001.

## ADR Index

| ADR | Title | Status | Date |
|-----|-------|--------|------|
| [ADR-001](ADR-001-multiplatform-graphics-framework.md) | Multiplatform low-level graphics framework selection | Accepted; platform scope superseded by ADR-013 | 2025-07-15 |
| [ADR-002](ADR-002-testing-framework-selection.md) | Testing framework selection (Catch2) | **Superseded by ADR-009** | 2026-08-03 |
| [ADR-003](ADR-003-compiler-modernization.md) | Compiler modernization for C++23 modules | Accepted; macOS toolchain scope superseded by ADR-013 | 2025-07-26 |
| [ADR-004](ADR-004-trust-zones-in-cpp.md) | Trust zones in C++ | Accepted | 2026-07-26 |
| [ADR-005](ADR-005-error-handling-and-exceptions-policy.md) | Error handling and exceptions policy | Accepted | 2026-07-26 |
| [ADR-006](ADR-006-no-reproduction-of-normative-standard-text.md) | No reproduction of normative standard text | Accepted | 2026-07-26 |
| [ADR-007](ADR-007-evidence-pipeline-doctrine.md) | Evidence pipeline doctrine | Accepted | 2026-07-27 |
| [ADR-008](ADR-008-zero-soup-ml-inference.md) | Zero-SOUP ML inference | Accepted | 2026-08-03 |
| [ADR-009](ADR-009-in-repository-test-framework.md) | In-repository test framework, and SpecLab for BDD | Accepted | 2026-08-03 |
| [ADR-010](ADR-010-no-on-device-text-shaping.md) | No on-device text shaping | Accepted; decision 5 amendment proposed by ADR-028 | 2026-08-06 |
| [ADR-011](ADR-011-deterministic-medui-compile-boundary.md) | The deterministic `.medui` compile boundary | Accepted | 2026-08-11 |
| [ADR-012](ADR-012-compiled-screen-artifacts.md) | What a compiled screen emits, and which parts are committed | Accepted | 2026-08-11 |
| [ADR-013](ADR-013-verified-apple-silicon-macos-toolchain.md) | Verified Apple Silicon macOS toolchain | Accepted | 2026-08-23 |
| [ADR-014](ADR-014-rendered-truth-verification.md) | What rendered-truth verification checks, and what it cannot | Accepted | 2026-08-31 |
| [ADR-015](ADR-015-versioned-sibling-observations.md) | Versioned sibling observations | Accepted | 2026-09-07 |
| [ADR-016](ADR-016-locally-versioned-observation-profiles.md) | Locally versioned observation profiles for rendered checks | Accepted (verifier-area domain review open) | 2026-09-09 |
| [ADR-017](ADR-017-sibling-conformance-gate-status.md) | Sibling conformance gate status and PAR-REQ dispositions | Accepted | 2026-09-08 |
| [ADR-018](ADR-018-bounded-input-and-update-order.md) | Bounded input, application update order and action policy | Accepted | 2026-09-08 |
| [ADR-019](ADR-019-windowed-presentation-and-input-adapter.md) | The windowed presentation and input adapter | Accepted | 2026-09-09 |
| [ADR-020](ADR-020-bounded-interaction-scenarios-and-replay.md) | Bounded interaction scenarios and their replay | Accepted | 2026-09-09 |
| [ADR-021](ADR-021-dynamic-scenario-capture-evidence.md) | Dynamic scenario-capture evidence and its CI gate | **Proposed** (verifier-area domain review) | 2026-09-10 |
| [ADR-022](ADR-022-streaming-viewport-data-and-composition-contract.md) | Streaming viewport data and composition contract | **Proposed** (maintainer acceptance, domain review) | 2026-09-12 |
| [ADR-023](ADR-023-medui-host-editing-api-and-round-trip-source-contract.md) | MedUI host editing API and round-trip source contract | **Proposed** (maintainer acceptance) | 2026-09-13 |
| [ADR-024](ADR-024-local-native-preview-service.md) | Local native preview service | **Proposed** (preview-fidelity review) | 2026-09-13 |
| [ADR-025](ADR-025-medui-studio-editing-and-reviewable-change-proposals.md) | MedUI Studio editing and reviewable change proposals | **Proposed** (maintainer acceptance, domain review) | 2026-09-14 |
| [ADR-026](ADR-026-component-admission-criteria.md) | Component admission criteria | **Proposed** (maintainer acceptance) | 2026-11-26 |
| [ADR-027](ADR-027-dictionary-extension-and-local-extensions.md) | Dictionary extension, dictionary versioning and local extensions | **Proposed** (maintainer acceptance) | 2026-11-29 |
| [ADR-028](ADR-028-script-support-shaping-in-the-baker.md) | Script support: shaping moves into the baker, implemented in this repository | **Proposed** (maintainer acceptance) | 2026-11-29 |
| [ADR-029](ADR-029-draw-primitives-by-tessellation.md) | Draw primitives by tessellation, with gradients and shadows left out | **Proposed** (maintainer acceptance) | 2026-11-30 |

Every number from 001 to 029 appears exactly once. A superseded decision keeps its number and its
file — the trail is only useful if the abandoned turns are still visible.

## What is not here

`ADR-002-implementation-plan.md` was retired by issue #108. It was an integration schedule for
Catch2, not an independent decision, and it shared ADR-002's number — which is what made this index
non-contiguous. Its disposition is recorded in
[`docs/governance/superseded-documents.md`](../governance/superseded-documents.md); `git log
--follow --diff-filter=D` recovers it in full.

It was not renumbered into a new decision. Doing so would have given an implementation schedule for
abandoned work the standing of an architectural decision.

## Format

Each ADR follows the same shape, from [`template.md`](template.md):

- **Title** and a status of `Proposed`, `Accepted`, `Deprecated`, or `Superseded by ADR-NNN`
- **Context** — the situation that forced a decision
- **Medical Device Considerations** — IEC 62304 lifecycle implications, risk-management
  consequences, and traceability requirements
- **Decision** — what was chosen, in enough detail to be argued with
- **Alternatives Considered** — what was rejected and why, so a rejected option is not silently
  re-proposed
- **Consequences** — positive, negative-and-accepted, and risks introduced with their mitigations
- **Implementation Notes**, **References**, **Approval**

The *Alternatives Considered* and *negative consequences* sections are the load-bearing ones. A
decision record that lists only benefits documents an advertisement rather than a decision.

## Writing a new ADR

1. Copy [`template.md`](template.md).
2. Take the next free number from the index above — currently **ADR-029**.
3. Name the file `ADR-NNN-short-description.md`, lowercase and hyphenated.
4. Add a row to the index in this file. An ADR that is not indexed does not exist.
5. If it supersedes an earlier decision, set that ADR's status to `Superseded by ADR-NNN`, link
   forward from it, and link back from the new one. Do not delete the superseded file.

## Scope limits

No ADR in this repository establishes certification, validation, production readiness, or
regulatory compliance. These records document engineering decisions and the reasoning behind them;
see [`docs/regulatory-compliance.md`](../regulatory-compliance.md) for what this project does and
does not claim, and [ADR-006](ADR-006-no-reproduction-of-normative-standard-text.md) for the rule
that keeps normative standard text out of the tree.
