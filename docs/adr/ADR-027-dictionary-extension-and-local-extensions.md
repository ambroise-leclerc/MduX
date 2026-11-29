# ADR-027: Dictionary extension, dictionary versioning and local extensions

## Status
Proposed (maintainer acceptance)

## Context

The `.medui` dictionary is contract-owned. A component, a field, a field domain, a member of a
closed named set or a diagnostic is defined by the shared MedUI contract and reaches MduX when
`medui-conformance.toml` is re-pinned to a release that carries it
([ADR-015](ADR-015-versioned-sibling-observations.md), [ADR-016](ADR-016-locally-versioned-observation-profiles.md),
[ADR-017](ADR-017-sibling-conformance-gate-status.md)). The pin today is `0.3.0-rc.1` at
`9a57f64`, and that release defines eleven components.

Epic #388 proposes about sixty more, across controls (workstream B), data display (C), containers
and navigation (D) and clinical components (E). Three gaps stand between that list and its first
implementation:

- **No sequenced proposal exists upstream.** Without one, each B-E child either waits on an ad-hoc
  contract change of its own, or lands a component the contract does not define.
- **The contract has no dictionary versioning.** `governance/versioning.md` at the pin says what a
  minor and a patch release may change, but not how one *entry* is added, deprecated or retired,
  nor what a consumer pinned to an older release must do with a name a newer release defines.
- **"Local extension" is used and undefined.** The epic's invariants and [ADR-026](ADR-026-component-admission-criteria.md)
  AC-01 both admit an entry "labelled a local extension", and nothing says where the label lives
  or what checks it. The consumer manifest cannot carry it as a key: at the pin an unknown key in
  `medui-conformance.toml` is an error, so that a misspelling fails rather than claims nothing.

`docs/medui/component-inventory.json` already records, against every present component, an AC-10
shortfall naming this child (A2).

## Medical Device Considerations

- **IEC 62304 configuration management and SOUP-like dependency control.** The dictionary is the
  interface between a screen's source and the compiler that governs it. Which version of that
  interface a build used must be identifiable, and an entry the pinned version does not define must
  be visible as such rather than inferred from a successful compile.
- **ISO 14971.** A local extension is accepted by one compiler and not by its sibling. If it were
  read as a conformance claim, a screen could be moved between implementations on the strength of a
  parity nobody tested — the failure ADR-015 exists to prevent. The labelling rule is a control on
  that misreading, enforced at lint time.
- **IEC 62366-1.** Nothing in this record changes what an operator perceives; it governs how the
  controls that will be perceived reach the dictionary.
- **Traceability.** Each future component traces to a draft decision record, a contract release and
  an epic child through the sequencing table, so the question "what contract does this control
  rely on" has a recorded answer before the control exists.
- This record decides and proposes. It changes no runtime, no schema and nothing under
  `generated/`, and it establishes no certification, conformity or production-readiness claim.

## Decision

### D1 — Contract first, through drafted decision records

Every dictionary change epic #388 needs is drafted as a MedUI decision record before the child that
consumes it starts. The drafts are committed under
[`docs/parity/dictionary-extension/`](../parity/dictionary-extension/README.md), one file per
workstream with one record per family, so one upstream release can carry one family. Each record
states the grammar entries, field domains, named values, diagnostics and the conformance cases a
consumer must pass.

A draft carries a local identifier (`A2-DRAFT-…`). It receives a `MEDUI-DEC-NNN` number only when it
is filed upstream, because the contract's own rule is that a decision identifier is never
renumbered or reused, and an identifier claimed from this repository would be one the contract had
not allocated. Diagnostics are drafted by condition, for the same reason: a `MEDUI-E###` code is
allocated upstream.

### D2 — Dictionary versioning is proposed upstream

The draft [A2-DRAFT-V](../parity/dictionary-extension/A2-DRAFT-V-dictionary-versioning.md) proposes
how an entry is introduced, deprecated and retired across contract releases, and what a consumer
pinned to an older release refuses: **every name its pin does not define, with the same code an
unknown name gets** — `MEDUI-E011`, `MEDUI-E013` or `MEDUI-E034` — never accepted on the strength of
a newer release and never ignored. MduX adopts that decision when a pinned release carries it; until
then the rule is already true of MduX, because the compiler accepts exactly the dictionary it was
built with.

### D3 — The local-extension rule

**An entry is a local extension when MduX accepts it and the release pinned by
`medui-conformance.toml` does not define it.** An entry is named in one of four forms:

| Entry | Form | Example |
|---|---|---|
| a component | its name | `Checkbox` |
| a field of a pinned component | `Component.field` | `Button.repeat` |
| a member of a pinned field's closed set | `Component.field=Member` | `CriticalButton.on_press=PauseAudio` |
| a diagnostic | its implementation-local code | `MDUX-X001` |

The last three exist because a family can extend a component the contract already defines — B4 adds
`repeat` to `Button`, B5 adds `mask` to `TextInput`, E1 extends `on_press` — and marking the whole
component local would misrepresent the part of it the contract does define. A local extension is
labelled in three places, and the three must agree:

1. **`medui-conformance.toml`**, by one comment line per entry under the fixed header that file
   carries:

   ```toml
   # local-extension: <Entry> <draft-id>
   ```

   A comment, because the pinned manifest refuses unknown keys. A2-DRAFT-V proposes an optional
   `local_extensions` key; once a pinned release defines it, the comment lines become that key in
   the same change as the re-pin.
2. **`docs/parity/requirements.md`**, by one row in the
   [Local dictionary extensions](../parity/requirements.md#local-dictionary-extensions) register:
   the entry, its draft record, its upstream state and the child that introduced it.
3. **`docs/medui/component-inventory.json`**: a component by its `contract` member, which is
   `"pinned"` or `"local-extension"`, naming its `proposal` and citing the two files above as AC-01
   evidence; any other entry by a row `{entry, proposal}` of the top-level `localEntries` list. The
   component owning such an entry stays `"pinned"`, and cites the register as AC-01 evidence too.

All three name the **same draft record**, and the register fills every one of its columns, so the
trace from an entry to the proposal it rests on cannot differ between the places a reader looks.

A local extension is **never part of a conformance claim**. `conformance_spec` runs only the cases
of the pinned commit; `docs/parity/behavior-matrix.md` lists a local extension as MduX-only, never
as a parity row; and any diagnostic it introduces carries a code in an implementation-local
namespace, `MDUX-X###`, never a `MEDUI-E###` code the contract has not allocated.

A local extension is **promoted** by the re-pin that defines it: the comment line and the register
row are removed, and in the inventory a component's `contract` becomes `"pinned"` (dropping its
`proposal`) while any other entry's `localEntries` row is removed; every implementation-local code is
mapped to its allocated contract code — all in the same change, so the three labels never disagree. If the contract accepts the entry in a different
shape, MduX takes the contract's shape at that re-pin; a local shape binds nobody upstream.

ADR-026 AC-01 reads this rule: AC-01 is `met` for a pinned entry by the pin, and for a local
extension only when all three labels are present and agree. `check_component_inventory.py` checks
that agreement mechanically, so a local extension that is unlabelled in any one place fails the
lint. The same lint refuses a local extension, or a component owning a local entry, recorded as
`admitted` (D4).

The labels would be decoration if an *unlabelled* addition could pass, so two checks close the rule
from the other side:

- **The compiler against the pin.** `medui_tools_spec`'s pinned-corpus scenario compares the
  implemented components, fields and their requiredness, closed named values and diagnostic codes
  with the pinned `spec/component-model.md` and `spec/diagnostics.md`, exactly, after setting aside
  the entries `medui-conformance.toml` labels. An unlabelled entry the pin does not define fails it,
  and so does a label on an entry the pin *does* define, so a local-extension claim cannot be made
  about the contract's own entries. That scenario reads the label lines itself, which is why their
  format is exact.
- **The labels against the compiler.** The inventory lint refuses a field, member or diagnostic
  label that `docs/medui/grammar.json` does not carry, so a label cannot outlive its entry.

### D4 — The sequencing table orders delivery

The [sequencing table](../parity/dictionary-extension/README.md#sequencing-table) maps every child
of epic #388 to the contract release it needs, or records that it needs none. A child that changes
the dictionary does not merge until a pinned release carries its family, or until it is labelled a
local extension under D3; it is not *admitted* (ADR-026) while it is a local extension, since
admission requires AC-10's upstream conformance cases.

### D5 — The present AC-10 shortfall moves to the child that implements it

The AC-10 shortfall the inventory assigned to A2 is that the pinned corpus carries `BINDING`,
`INTERACTION`, `PRESENTATION` and `PIXELS` profile vectors naming every present component, and MduX
claims and runs none of them. That is consumer work against a release MduX already pins; no contract
change closes it. The inventory now names H2 (tooling parity) for it, and the sequencing table
records it.

## Alternatives Considered

**A. File each component upstream when its child starts.** Rejected: it is the ad-hoc path the
issue describes. It also leaves the cross-cutting rules — versioning, the extension label, the
diagnostic namespace — to be decided by whichever component arrives first.

**B. Propose the whole dictionary as one upstream release.** Rejected: sixty components cannot be
reviewed, cased and passed by two implementations as one candidate, and a release blocked on its
slowest family would block every consumer.

**C. Label a local extension with a manifest key now.** Rejected: at the pin an unknown key is an
error, by design, and MduX would fail its own manifest validation. Proposing the key upstream
(A2-DRAFT-V) keeps the label machine-readable later without bending the contract now.

**D. Keep local extensions out of the dictionary entirely.** Considered. It would make every B-E
child wait for an upstream release, which is the right default and is what D4 asks for — but a
child that needs to prove a design before proposing it would then have nowhere to do so. The
label exists so that case is visible, not so it is common.

**E. Allocate `MEDUI-DEC` numbers and `MEDUI-E` codes from this repository.** Rejected: both are
contract identities that are never reused, and only the contract can promise that.

## Consequences

### Positive
- Every B-E child starts against a drafted contract record instead of designing its grammar alone.
- "Is this component part of the conformance claim" has a mechanical answer in three files that the
  lint keeps in agreement.
- A consumer pinned to an older release has a defined, testable behaviour for a newer name.

### Negative
- A component now costs a contract release, or a labelled local extension and later a promotion.
- Twelve proposed releases (R1-R12) are more upstream ceremony than one; the cost is deliberate.

### Risks
- **The drafts go stale before they are filed.** Mitigation: a draft is filed when its family is
  next in the sequencing table, and the child that files it updates the draft from the code as it
  then stands.
- **Local extensions accumulate and are never promoted.** Mitigation: an extension is never
  *admitted* (D4), so epic #388 cannot close while one remains; the register makes the count
  visible.
- **A local name collides with a name an upstream negative case uses as "unknown".** A2-DRAFT-V
  asks the contract to draw such names from a reserved set; until it does, adding a local extension
  checks the pinned cases for its name.

## Implementation Notes

- No runtime, schema or `generated/` change. `medui-conformance.toml` gains comments only.
- `docs/medui/component-inventory.json` gains a `contract` member per dictionary component, an empty
  `localEntries` list and a `rule` pointer on AC-01; `tools/docs-lint/check_component_inventory.py`
  checks D3's three labels.
- `tests/medui/SharedConformanceTests.cpp` extends its exact dictionary comparison with the pin from
  components and fields to closed named values (by component, field and member) and diagnostic
  codes, and reads D3's labels to set them aside and to refuse one on a pinned entry. That is test
  code; it changes no outcome today, because MduX accepts exactly the pinned set and labels nothing.
- When the first local extension lands, `mdux-meduic --grammar` should mark it in
  `docs/medui/grammar.json` too; that is a compiler change and belongs to that child.

## References
- Epic #388, child #395 (A2); #390 (A1, ADR-026).
- [ADR-015](ADR-015-versioned-sibling-observations.md), [ADR-016](ADR-016-locally-versioned-observation-profiles.md),
  [ADR-017](ADR-017-sibling-conformance-gate-status.md), [ADR-026](ADR-026-component-admission-criteria.md).
- MedUI at the pinned commit:
  [`governance/versioning.md`](https://github.com/Compliatory/MedUI/blob/9a57f6462b6f8dbdf1f0b8b4519674f1c6235dbb/governance/versioning.md),
  [`spec/component-model.md`](https://github.com/Compliatory/MedUI/blob/9a57f6462b6f8dbdf1f0b8b4519674f1c6235dbb/spec/component-model.md),
  [`decisions/`](https://github.com/Compliatory/MedUI/tree/9a57f6462b6f8dbdf1f0b8b4519674f1c6235dbb/decisions).

## Approval
- **Decision Date**: 2026-11-29
- **Approved By**: pending maintainer acceptance
- **Review Date**: when the first draft is filed upstream
