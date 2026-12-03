# Dictionary-extension proposal (epic #388, child A2)

Drafted for [#395](https://github.com/ambroise-leclerc/MduX/issues/395) on 29 November 2026 against
MduX `develop` at `6cade91` and the MedUI contract pinned in
[`medui-conformance.toml`](../../../medui-conformance.toml): `0.3.0-rc.1`,
[`9a57f64`](https://github.com/Compliatory/MedUI/tree/9a57f6462b6f8dbdf1f0b8b4519674f1c6235dbb).
The decision this directory implements is [ADR-027](../../adr/ADR-027-dictionary-extension-and-local-extensions.md).

**Status: drafts, not filed upstream.** Every record here is a proposal to
[Compliatory/MedUI](https://github.com/Compliatory/MedUI). None is an accepted MedUI decision, no
name below is an existing API in either implementation, and nothing here is a conformance claim.
A draft carries a local identifier (`A2-DRAFT-…`) and receives a `MEDUI-DEC-NNN` number, and its
diagnostics receive `MEDUI-E###` codes, only when the contract allocates them on filing
(ADR-027 D1). This proposal establishes no certification, conformity or production-readiness
claim.

## The records

| Record | Scope | Contract release |
|---|---|---|
| [A2-DRAFT-V](A2-DRAFT-V-dictionary-versioning.md) | Dictionary versioning, the `local_extensions` manifest key, reserved unknown names | R1 |
| [A2-DRAFT-B1 … B6](A2-DRAFT-B-controls.md) | Controls: choice, range, list selection, button families, text entry, date and time | R4, R6, R9 |
| [A2-DRAFT-C1 … C6](A2-DRAFT-C-display.md) | Display and data: text, icons, scalar indicators, charts, tables, machine-readable marks | R3, R4, R5, R6 |
| [A2-DRAFT-D1 … D5](A2-DRAFT-D-containers.md) | Containers and navigation: grouping, dialogs, menus, guided flows, notices | R7, R8 |
| [A2-DRAFT-E1 … E14](A2-DRAFT-E-clinical.md) | Clinical components and the cross-cutting E3 and E14 rules | R2, R5, R6, R8-R11 |

Each family record states, in this order: the grammar entries, the field domains it introduces, the
closed named values it introduces, its diagnostics, and the conformance cases a consumer claiming
the affected capability or profile must pass. Workstreams A, F, G and H are not drafted here: where
they change the contract (A4-A9, F5, F9-F11, G1-G4) the child that designs the change drafts its own
record, and the sequencing table below says which release carries it.

## Conventions every family record inherits

These are stated once so that a family record lists only what is particular to it. Each is itself
part of the proposal.

1. **Common fields.** Every component has `id` (Identifier), `width` and `height` (Size), all
   required, and `position` (Point), optional — exactly as every component at the pin does.
   `MEDUI-E054` applies to a positioned node without fixed dimensions.
2. **A control that writes device state requires `requirement`.** Every component that sets a value
   through `source` (any B or E control, as opposed to a navigation-only control) has `requirement`
   as a *required* field, so its absence is `MEDUI-E012`, not a new code. A navigation-only control
   may carry it optionally, as `Button` does.
3. **Bindings are names, never callables.** `source` and every `*_source` field is a String naming a
   host binding, exactly as for `Button` and `NumericDisplay`. What crosses it is normalised by the
   `MEDUI-PROFILE-BINDING` rules of the release that defines the component.
4. **Text is keyed.** Every displayed string is `t("KEY")` or a list of them, so `MEDUI-E017`,
   `MEDUI-E031`, `MEDUI-E032` and `MEDUI-E050` apply unchanged. A dynamic value is a
   build-measured pattern (`template`), never free text.
5. **Closed sets are pinned both ways.** Every named set a record introduces gets one positive case
   per member and one `unknown-<field>` rejection with `MEDUI-E034`, as MEDUI-DEC-006 requires; a
   value of the wrong kind is `MEDUI-E033`.
6. **Refuse, never degrade.** A bound value outside its documented domain, an index outside its
   closed list, a non-finite number or an ordering violation (low above high) is a rejection vector
   in `MEDUI-PROFILE-BINDING`, never a clamp. The one exception is display saturation of a finite
   continuous sample against a display range, under the conditions of
   [ADR-026](../../adr/ADR-026-component-admission-criteria.md) AC-05, and a record that relies on
   it says so.
7. **Every component is observable.** Each record names the `MEDUI-PROFILE-PRESENTATION` variants
   (face and label rectangles per state of the R2 vocabulary), the `MEDUI-PROFILE-INTERACTION`
   vectors for an actionable component, and the `MEDUI-PROFILE-BINDING` vectors for a bound one.
   The rendered profiles (`RENDERED`, `PIXELS`) need no per-component rule: they apply to every
   drawn node.

### Shared domains and diagnostics, introduced by the first release that needs them

| Domain | Form | First needed | Resolution |
|---|---|---|---|
| `Integer` | a signed decimal integer | R4 | literal |
| `Decimal` | a decimal literal with a fixed number of fraction digits, e.g. `12.5` | R4 | literal; the fraction digits are part of the value |
| `UnitRef` | `unit("ID")` | R4 | resolved against the implementation's baked unit table; unknown is `MEDUI-E035` |
| `IconRef`, `IconRefList` | `icon("ID")`, or a non-empty list of them | R4 | resolved against a baked symbol package (C2); unknown is `MEDUI-E035` |
| `Duration` | `N ms`, `N s`, `N min` or `N h`, with `N` a positive integer | R4 | literal |
| `NodeRef` | an Identifier naming another node of the same screen | R6 | resolved after the node set is known |
| `StringList` | a non-empty list of quoted strings | R5 | literal |
| `ScreenRef`, `ScreenRefList` | `screen("ID")`, or a non-empty list | R7 | resolved against the A7 navigation graph |
| `Date` | `YYYY-MM-DD`, a valid proleptic Gregorian date | R9 | literal |

| New diagnostic (by condition; code allocated on filing) | Capability | First needed |
|---|---|---|
| **range-inconsistent** — `min` not below `max`, a `step` that is not positive or does not divide the range, mismatched fraction digits, a soft limit outside its hard limit, a date range out of order | semantics | R4 |
| **list-length-mismatch** — a list whose length a sibling field or the component fixes (two `states` on a `Switch`, one colour per series) has another length | semantics | R4 |
| **duplicate-list-member** — the same key, identifier or region named twice in one list | semantics | R4 |
| **conditional-field-missing** — a field another field's value makes required is absent (`hold` under `HoldToConfirm`) | semantics | R4 |
| **declared-bound-exceeds-limit** — a count (`max_points`, `max_rows`, `channels`) above the limit the implementation declares | layout | R5 |
| **reference-kind-mismatch** — a `NodeRef` naming no node, or a node of a kind the field does not accept | semantics | R6 |

## Sequencing table

Every child of epic #388, the contract release it needs, and what that release must carry before the
child's first consumer lands. `R0` is the release already pinned. `R1`-`R12` are proposed minor
releases in order; their version numbers are the contract's to assign, so they are named here by
position, not by number. A child needing `R0` needs no contract change and is not blocked by A2.

| Child | Needs | What the release carries for it |
|---|---|---|
| A1 #390 | R0 | nothing: admission criteria are an MduX decision |
| A2 #395 | R1 | A2-DRAFT-V: dictionary versioning, `local_extensions`, reserved unknown names |
| A3 #397 | R0 | nothing: draw primitives are below the dictionary; a component exposes them through A4 tokens |
| A4 #398 | R2 | theme token kinds (typography, spacing, radius, stroke width) and the closed theme set; drafted by A4 |
| A5 #399 | R2 | the interaction-state and data-quality vocabularies, as PRESENTATION variants and BINDING members; drafted by A5 |
| A6 #400 | R3 | nested containers, a grid, an overlay layer, alignment and logical `start`/`end`; [A2-DRAFT-A6](A2-DRAFT-A6-layout.md), which keeps `MEDUI-E015` for a Row under a Row; retiring it is left to A2-DRAFT-V |
| A7 | R7 | several screens per product, the closed navigation graph, modal layers, paging; drafted by A7 |
| A8 | R7 | compiled focus order and non-pointer activation, as INTERACTION vectors; drafted by A8 |
| A9 | R8 | fixed-step animation, the closed easing set, reduced motion; drafted by A9 |
| B1 | R4 | A2-DRAFT-B1 (reusing the `orientation` set C1 introduces in R3) |
| B2 | R4 | A2-DRAFT-B2 |
| B3 | R6 | A2-DRAFT-B3 (needs R3's overlay layer for `Dropdown`) |
| B4 | R4 | A2-DRAFT-B4 (with C2, which `IconButton` needs) |
| B5 | R9 | A2-DRAFT-B5, after F10's templates and F11's decision on which scripts admit entry |
| B6 | R9 | A2-DRAFT-B6, with F10's extended clock and date formats |
| C1 | R3 | A2-DRAFT-C1, with F9's line-count budgets |
| C2 | R4 | A2-DRAFT-C2 |
| C3 | R5 | A2-DRAFT-C3 |
| C4 | R6 | A2-DRAFT-C4 |
| C5 | R6 | A2-DRAFT-C5 |
| C6 | R6 | A2-DRAFT-C6 (static payloads only; an on-device encoder is a separate decision) |
| D1 | R7 | A2-DRAFT-D1 |
| D2 | R8 | A2-DRAFT-D2 |
| D3 | R7 | A2-DRAFT-D3 |
| D4 | R8 | A2-DRAFT-D4 |
| D5 | R8 | A2-DRAFT-D5 |
| E1 | R11 | A2-DRAFT-E1, after R7's layers and R8's animation; IEC 60601-1-8 is a design input through `docs/iec60601-1-8/` (#389) |
| E2 | R5 | A2-DRAFT-E2 |
| E3 | R2 | A2-DRAFT-E3: the data-quality presentation rule, carried with A5's vocabulary |
| E4 | R10 | A2-DRAFT-E4 |
| E5 | R9 | A2-DRAFT-E5, with F10's unit-bearing templates |
| E6 | R9 | A2-DRAFT-E6 |
| E7 | R10 | A2-DRAFT-E7 |
| E8 | R6 | A2-DRAFT-E8, with C4 |
| E9 | R5 | A2-DRAFT-E9 |
| E10 | R5 | A2-DRAFT-E10 (needs C2 from R4) |
| E11 | R5 | A2-DRAFT-E11 |
| E12 | R8 | A2-DRAFT-E12, after R7's layers |
| E13 | R10 | A2-DRAFT-E13 |
| E14 | R10 | A2-DRAFT-E14 |
| F1 #396 | R0 | nothing: shaping stays in the baker; what a locale approval requires is an MduX record |
| F2 #401, F3, F4, F6, F7, F8 | R0 | nothing: baker, font and fallback work below the dictionary |
| F5 | R12 | per-direction layout variants and the never-mirror rule; drafted by F5 |
| F9 #402 | R3 | height and line-count text budgets, the explicit `overflow` policy; drafted by F9 |
| F10 | R9 | locale-aware numeric templates, the extended clock and date format sets, unit-bearing templates; drafted by F10 |
| F11 | R12 | which scripts admit governed entry; drafted by F11 after its ADR |
| F12, F13, F14 | R0 | nothing: runtime locale selection, translation workflow and locale verification are implementation work |
| G1-G4 | R2 | contrast, colour-redundancy, touch-target and legibility diagnostics, reading R2's tokens; drafted by G |
| H1, H3, H4 | R0 | nothing |
| H2 | R0, then each | claiming the `BINDING`, `INTERACTION`, `PRESENTATION` and `PIXELS` vectors R0 already carries for the present eleven components (ADR-027 D5), then each later release's vectors for its family |
| H5 #389 | R0 | nothing: the corpus is MduX documentation, delivered |

The releases, by content:

| Release | Content | Children |
|---|---|---|
| R1 | Dictionary versioning | A2 |
| R2 | Appearance foundations: tokens, themes, states, data quality, accessibility diagnostics | A4, A5, E3, G1-G4 |
| R3 | Layout and multi-line text | A6, F9, C1 |
| R4 | Controls I and iconography | B1, B2, B4, C2 |
| R5 | Display I and clinical readouts | C3, E2, E9, E10, E11 |
| R6 | Selection and data | B3, C4, C5, C6, E8 |
| R7 | Navigation and focus | A7, A8, D1, D3 |
| R8 | Modal layers, flows and animation | A9, D2, D4, D5, E12 |
| R9 | Locale-aware values and entry | F10, B5, B6, E5, E6 |
| R10 | Clinical actions, regions and roles | E4, E7, E13, E14 |
| R11 | Alarm presentation | E1 |
| R12 | Direction and script entry | F5, F11 |

The order follows the epic's own delivery order, with two departures recorded here because each is a
dependency the epic text implies: F10's contract half is pulled forward to R9 because B5, B6 and E5
cannot be specified without locale-aware templates and units, and C2 is pulled forward to R4 because
`IconButton` draws an icon. A release may carry less than its row if a family is not ready; it may
not carry a family before the release its dependencies are in.

## How a draft is filed

1. The child next in the table refreshes its draft against the code and the contract as they then
   stand, and files it upstream as a decision-record pull request with its cases.
2. The contract allocates the `MEDUI-DEC` number and the `MEDUI-E` codes; the draft here is updated to
   name them and link the upstream record, and is then frozen.
3. MduX and TrustSC each pass the candidate commit for every capability and profile they claim
   (`governance/versioning.md` at the pin), and MduX re-pins.
4. The child's components enter the dictionary as pinned entries. A child that cannot wait labels
   its entries local extensions under [ADR-027](../../adr/ADR-027-dictionary-extension-and-local-extensions.md) D3
   and promotes them at the re-pin.
