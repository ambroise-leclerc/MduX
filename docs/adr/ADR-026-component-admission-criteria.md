# ADR-026: Component admission criteria

## Status
Proposed (maintainer acceptance)

## Context

The `.medui` dictionary holds eleven components. Each was admitted by its own issue, and each issue
had to rediscover what "done" meant: #261 had to decide what a button's face is before a button
could be drawn, and #258 and #260 each had to amend [ADR-010](ADR-010-no-on-device-text-shaping.md)
decision 4 before a live value could reach pixels. Those were the right decisions taken at the right
time, but they were taken per component, so the eleven entries do not hold the same set of
properties and nothing records which entry holds which.

Epic #388 proposes to grow the dictionary roughly sixfold, across controls, data display,
containers, clinical components and four tiers of international text. At that size the per-issue
approach stops being affordable. A dictionary whose entries hold different guarantees is worse than
a small one, because a product team reads the dictionary as a single promise: a screen built from
it is bounded, allocation-free, verified per locale and traceable. An entry that silently lacks one
of those is a gap nobody was told about.

Two properties of the present state make the question concrete rather than abstract:

- **The draw budget is declared, not derived.** A screen recipe states `maxVertices`, `maxIndices`
  and `maxCommands`, and `DrawList` fails closed against them at run time. No compiler diagnostic
  compares a screen's content with its budget, because no component states what it costs. Epic #388
  adds components whose cost is a function of their fields (a chart's point count, a table's row
  count), where a declared ceiling nobody can check against the source stops being honest.
- **Interaction and data-quality states have no appearance.** `mdux.medui.screen` says so in its
  own module comment: no pressed, focused or disabled state exists, because no artifact names one
  and no golden pins one. A bound value has no stale or invalid presentation either.

## Medical Device Considerations

- **IEC 62304 software architecture and unit verification.** A component is a software unit with a
  governed runtime half and a host-compiler half. Stating once what every such unit must supply
  makes unit acceptance a checklist a reviewer can run, instead of a judgement re-made per issue.
- **ISO 14971.** Several criteria below are risk controls in the form of a build-time refusal: a
  screen that cannot fit its budget, a control with no requirement, a state told apart by colour
  alone. Admitting a component without them would move the control from the build to review.
- **IEC 62366-1.** Interaction states, data-quality states and international-text behaviour are
  what an operator perceives. Making them admission criteria means the user-interface
  specification of a device built on MduX can cite compiled, verified behaviour.
- **Traceability.** Every actionable component resolves to a closed action and a requirement; the
  criteria make that a property of the dictionary rather than of two of its entries.
- This record defines an engineering bar. It establishes no certification, validation or
  production-readiness claim, and meeting every criterion does not make a product conformant to any
  standard.

## Decision

**A component is *admitted* only when it meets all twelve criteria below. A component may be present
in the dictionary before that, as *provisional*, only if it meets the four floor criteria, and it
is recorded as provisional until the rest are met. The state of every entry is recorded in
[`docs/medui/component-inventory.json`](../medui/component-inventory.json).**

Admission and presence are deliberately two things, because conflating them forces one of two bad
outcomes: either nothing can be merged until every cross-cutting foundation exists, or "admitted"
quietly comes to mean "merged".

- **The floor: AC-01, AC-02, AC-04 and AC-05.** These are the properties a product cannot be
  protected from by knowing they are missing — an unlabelled contract status, an open grammar, a
  draw path that allocates or degrades, an unbounded binding. A component that falls short of any
  of them does not enter the dictionary in any status. They are never `partial`.
- **Provisional.** The floor is met and at least one other criterion is `partial` or `unmet`, each
  naming the epic child that closes it. A provisional component is usable and is held to everything
  it does claim, but it is no part of a completeness claim: epic #388 does not close, and no
  workstream is reported complete, while one of its components is provisional.
- **Admitted.** Every criterion is `met` or `not-applicable`.

Each criterion has an identifier, because the inventory and later issues cite it.

`not-applicable` is a statement about the component, not a way to set a criterion aside, and it is
available for four criteria only — the ones whose subject a component may simply lack:

- AC-05, for a component that draws no value supplied at run time;
- AC-06, for a component that takes neither focus nor input;
- AC-07, for a component that is neither actionable nor bound, so has no state to show;
- AC-08, for a container that draws nothing.

Every such entry states its reason in the inventory, in words a reviewer can check against the
component (a `Label` draws a build-time text key and binds nothing). The other eight criteria are
universal: a contract status, a closed grammar, a declared cost, a governed draw path, a direction
behaviour, tests, tooling and lifecycle records are owed by every entry of the dictionary, so for
them the only statuses are `met`, `partial` and `unmet`. Three of the four floor criteria are
universal. The fourth, AC-05, may not apply, but then nothing is bound and there is nothing left
unbounded; a component with a binding can never record it so without the reason being false on its
face.

### AC-01 Contract status

The entry — its name, fields, field domains and named values — is present in the MedUI release
pinned by `medui-conformance.toml`, or it is explicitly labelled a local extension there and in
`docs/parity/`. A local extension is never part of a conformance claim
([ADR-015](ADR-015-versioned-sibling-observations.md), [ADR-017](ADR-017-sibling-conformance-gate-status.md)).
How it is labelled, in which three places, and how it is promoted is the rule of
[ADR-027](ADR-027-dictionary-extension-and-local-extensions.md) D3, which this criterion reads.

### AC-02 Closed grammar and governed schema

The entry's field set is closed, every field has a domain, and every enumerated value belongs to a
closed named set. It is emitted by `mdux-meduic --grammar` from the compiler's own tables, with
accepting and rejecting examples. Its compiled form is a spec type in `mdux.medui.schema` whose
validation refuses every malformed instance by a named error, so a screen assembled by hand at run
time meets the same checks a compiled one did. Each new diagnostic has a stable code and an
`--explain` entry.

**A construct the compiler resolves entirely is the one stated exception to the compiled-form
clause.** `Row` is the present case: the layout solver turns it into its children's absolute
rectangles and, when it declares a background, one synthetic `Panel` node, and no node of kind
`Row` reaches the artifact — in MduX and in its sibling alike, as `docs/parity/behavior-matrix.md`
records. There is then no compiled form whose fields could be validated, and a screen built by hand
at run time cannot contain one. For such a construct AC-02 requires instead that:

- the grammar half holds in full — closed field set, domains, diagnostics, examples;
- everything it resolves into is itself a governed, validated node, so nothing it produced reaches
  a device unchecked;
- the inventory entry says what it resolves into.

The exception is narrow on purpose. It covers a construct that leaves *nothing* of its own kind
behind; a container that survives into the artifact in any form — because it clips, scrolls, takes
focus or is switched at run time — has a compiled form and meets the clause as written. What the
exception costs is recorded where it is paid: such a construct cannot be named by a golden (AC-08).

### AC-03 Declared worst-case cost

The component states its worst-case vertices, indices and commands as a function of its compiled
fields alone — never of run-time data — through one implementation shared by the compiler and the
runtime (ADR-008 decision 1's doctrine, as ADR-010 decision 4 already applies it to pen
arithmetic). The compiler sums the costs of a screen's nodes and refuses a screen whose declared
budget cannot hold them.

### AC-04 Governed draw path

The component is drawn by governed code recording into a `DrawList`: allocation-free, `noexcept`,
all-or-nothing per node, and refusing rather than truncating, substituting or clamping silently.
Its appearance when nothing is bound is defined and drawn, or its absence is a stated decision.

### AC-05 Bounded binding

A component showing run-time data receives it through a slot type over caller-owned storage, with
every size bounded by a named constant. Validation is in two phases, because a binding is made once
and the data behind it is not:

- **At creation, everything that cannot change afterwards.** That the slot names a node of the
  right kind on *this* screen, that it carries the storage it needs, and any property of the slot
  itself that is fixed for the binding's life. The binding type is obtainable only through its
  `create()`, so an unchecked binding cannot be constructed.
- **On every frame, everything the producer may change between frames.** A ring's length, a grid's
  shape, a value's range, a state's index. A check made once on data that is written again
  afterwards proves nothing about the frame that draws it, so these are checked afresh before each
  use, and a violation refuses the frame by a named error — never clamped, truncated or wrapped.

What decides the phase is who can still write the storage, not what kind of fact it is. A binding
that keeps a *view* of slots the caller goes on owning has proved nothing lasting about them: the
node or stream a slot names is as writable as the value beside it. Everything `create()` checked
about such a slot is therefore in the second phase as well, and is checked again on every frame,
by the same function — so a slot renamed after creation refuses the frame instead of leaving its
node drawn as though nothing had been offered. The first phase holds only what the binding keeps
by value, and a baked package it authenticated by digest: that storage is the build's, not the
producer's, and rehashing it on every frame would cost time linear in its size.

Running the checks again is necessary and not sufficient. A slot renamed to *another* node or
stream of the right kind on the same screen passes every one of them, and the value is then drawn
under the wrong component — the failure this criterion most exists to prevent, and the one that
looks most like a working screen. So **the target of a slot is fixed for the life of its
binding**: the binding keeps, by value, a digest of the names its slots carried at creation, in
slot order, and a frame whose slots no longer produce it is refused by a named error
(`SlotRetargeted`). Order is part of the identity, because two slots that exchange names draw each
value in the other's box. A caller that means to join a slot elsewhere makes a new binding, which
is where a join is proved. What a slot *carries* — its value, state, text, storage and style —
stays free to change between frames, and is what the second phase checks.

The range checked is the one the value's type *documents*, not the one its representation happens
to hold. A value that fits its storage, or its digit slots, and lies outside its documented domain
is a violation like any other: an hour of 99 fits two slots and reads as a time. Where values are
only valid together — a day against its month and year — the combination is part of the domain.
A component may not meet this criterion by leaving such a check to its caller; a bound it does not
enforce is a bound it does not have.

**One convention is admitted beside refusal, and only for one kind of value: display saturation of
a continuous sample.** A component that plots a continuous measurement against a *display range*
the caller supplies — a waveform's vertical scale, a colour ramp's domain — may draw a finite
sample outside that range at the rail it overshot. This is what `mdux.medui.trace` and
`mdux.medui.viewport` do, and the reason is theirs: an excursion past the display range is a real
reading, and refusing the frame would blank a monitor at the moment its waveform matters most. A
display range is a choice of scale, not a statement of which values are valid, so a sample beyond
it has violated nothing.

The convention is bounded on every side, and a component relying on it meets each condition:

- it applies to the *magnitude* of a finite sample against a display range, and to nothing else —
  a length, a count, an index, a shape, a character and a caret are refused as stated above;
- a non-finite sample is refused, not saturated: a NaN or an infinity is not a reading at any rail;
- the display range itself is validated, and an empty, inverted or non-finite one is refused;
- the mapping is total and deterministic, so no sample can place a primitive outside the node;
- the component's interface documents the convention where the range is declared;
- it is never available to a discrete or enumerated value, nor to a value shown as digits — a
  number that does not fit its pattern is refused, because a saturated digit string is a wrong
  number that reads as a right one.

What the convention does not settle is whether an operator can *tell* a saturated sample from a
legitimate one at the rail. That is the out-of-range data-quality state, and it belongs to AC-07,
where a component saturating without marking it is recorded as owing that appearance.

A check that could be made at creation and is instead left to the first frame is a shortfall; a
per-frame check of mutable data is the criterion being met, not deferred. Where the same property
is checked in both phases, the creation check is for the diagnostic and the per-frame check is the
one that protects the frame.

Nothing about the number or sequence of primitives drawn is a function of the bound value beyond
what AC-03 already bounded.

### AC-06 Interaction

An actionable component defines its hit region, resolves a press to itself and to a member of a
closed action set, and carries a `requirement:` when the action changes device state. It takes a
place in the screen's compiled focus order and defines arm, activate and cancel behaviour under
[ADR-018](ADR-018-bounded-input-and-update-order.md) clause 4, for pointer and for non-pointer
operation alike.

### AC-07 Interaction and data-quality states

The component has a compiled appearance for each state that applies to it — enabled, disabled,
focused, pressed, selected, invalid — and, if it shows a bound value, for each data-quality state:
valid, stale, invalid, out of range. No two states are distinguishable by colour alone, and a
non-valid data state cannot be mistaken for a reading.

### AC-08 Rendered verification

The component states which rendered checks can be discharged on it and in which states, and
provides at least one golden-annotated instance in a committed screen. For content a scenario
drives, it states the weakest honest claim a host check can make. A container is not exempt: one
that draws a face of its own — a background, a border — must be nameable by a golden like any other
drawn node, and only a container that draws nothing is `not-applicable`
([ADR-014](ADR-014-rendered-truth-verification.md), [ADR-021](ADR-021-dynamic-scenario-capture-evidence.md)).

### AC-09 International text

Every string the component shows comes from a text key or a build-measured pattern, and its box is
checked against every approved locale. The component declares its behaviour under a right-to-left
layout direction — mirrored, or never mirrored with the reason — and uses logical start and end
edges rather than left and right. A component that shows locale-dependent values (numbers, dates,
units) takes their form from a per-locale, build-measured template.

*Build-measured* is a statement about what is drawn, not about what was compiled: the pattern the
runtime draws is the one the compiler measured, and something the runtime can check ties the two.
A pattern supplied at run time and checked only for length and fit is measured again, which keeps
it inside its box, and is not thereby the measured pattern — it can show other decimals or another
unit beside the same digits. That is a shortfall of this criterion in its own right, separate from
locale coverage, and closing either does not close the other.

### AC-10 Tests

Unit tests of the schema, the draw path and each refusal; a `noheap` test; a pixel test under the
software rasteriser; a scenario step if the component is interactive; and conformance cases
upstream when AC-01 is met by the shared contract.

These are five elements and `met` means all five, each shown by a path the inventory names. Three
readings are closed off, because each has been made:

- a pixel test that paints the node's reserved field is not a pixel test of the component; the
  element is met when the pixels compared are the bound content — the digits, the waveform;
- a `noheap` case covers the components its screen carries, and no others;
- upstream cases count when this repository *runs* them. A profile whose vectors name the
  component and which `medui-conformance.toml` does not claim is a recorded shortfall, not an
  absence of cases.

### AC-11 Authoring and tooling

The component is documented in the `medui-authoring` skill, appears in `docs/medui/grammar.json`,
survives the canonical serializer's round trip ([ADR-023](ADR-023-medui-host-editing-api-and-round-trip-source-contract.md)),
is offered by the Studio editor, has a preview fixture, and has an instance in the component
gallery (epic #388, H1) in every state, theme and approved locale.

### AC-12 Lifecycle records

The requirements the component satisfies and the hazards its failure modes relate to are recorded
in `software_development_file/` before it is admitted, registered prospectively rather than
reconstructed.

### The inventory

`docs/medui/component-inventory.json` lists every component epic #388 names, with one of four
statuses:

- `admitted` or `provisional` — in the dictionary today, as defined above. Either carries a status
  per criterion (`met`, `partial`, `unmet`, `not-applicable`); every `partial` or `unmet` names the
  epic child that closes it, every `met` names a repository path as evidence, and every
  `not-applicable` names its reason.
- `proposed` — named by the epic, not in the dictionary. Carries its workstream and nothing else,
  since asserting criteria for a component nobody has designed would be fiction.
- `declined` — considered and closed with a recorded reason.

`tools/docs-lint/check_component_inventory.py` gates it: the `admitted` and `provisional` entries
together must equal the component set in `docs/medui/grammar.json`; every criterion identifier must
be one this record defines; every evidence path must exist; a floor criterion must not be `partial` or
`unmet`; `not-applicable` is refused on a universal criterion and refused without a reason on the
others; an `admitted` entry must have no shortfall and a `provisional` one at least one.
The file therefore cannot disagree with the compiler about what exists, cannot claim a criterion on
the strength of a file that is not there, and cannot call a component admitted while it records
something owed on it, and cannot reach `admitted` by declaring criteria inapplicable. What it still
cannot do is judge a reason: that a stated reason is true of the component is a reviewed claim, like
every `met`.

### The existing eleven are audited, not grandfathered

The inventory records the eleven present components against all twelve criteria as they stand. All
eleven meet the floor — `Row` under AC-02's stated exception, and the six bound components under
AC-05's two phases, each entry naming which checks fall in which — none meets all twelve, so all eleven are `provisional`. The shortfalls are systematic rather than per-component, and each belongs to a
child of epic #388:

- **AC-03 is unmet for every component**: no cost function exists and no diagnostic compares a
  screen with its budget.
- **AC-07 is unmet for every actionable or bound component**: no interaction or data-quality state
  has an appearance. `StatusIndicator` additionally tells its states apart by tint alone until a
  locale is bound.
- **AC-06 is partial for the three actionable components**: a press resolves, but no focus order
  exists, so non-pointer operation is not possible.
- **AC-08 is met by one component.** Only `CriticalButton` has a golden-annotated instance in a
  committed screen with both checks discharged. `NumericDisplay` and `SignalTrace` have one that
  pins bounds and tint but not the value. The other seven drawn components can be named by a golden
  and no committed screen does so. `Row` cannot be: its background is drawn as a synthetic node
  the golden stage skips, and a `Row` carries neither `requirement:` nor `position:`.
- **AC-10 is partial throughout.** No component has all five elements. The pinned corpus carries
  binding, interaction, presentation and pixel profile vectors naming every component, and this
  repository claims and runs only the compiler phases and the rendered and evidence profiles.
  Beyond that, `Row`, `Image` and `VulkanViewport` have no `noheap` case, and `NumericDisplay`,
  `Clock` and `SignalTrace` have no pixel test that compares their bound content.
- **AC-09 is partial throughout**: text is key-based and budget-checked across locales, but no
  component declares a direction behaviour, and layout speaks only of absolute coordinates.
  `NumericDisplay` owes a second thing: the pattern it draws is supplied by the host at run time
  and is not tied to the template the compiler measured, so a different pattern that fits the box
  is drawn. Its entry names both shortfalls and both children that close them.
- **AC-11 is partial throughout**: there is no component gallery.
- **AC-12 is partial throughout**: requirement and hazard records exist for the behaviours the
  parity programme registered, not per component.

A criterion is not weakened to make an existing component pass. The components remain in the
dictionary as provisional — removing working, verified entries would serve nobody — and the
inventory is the record of what is still owed on each.

## Alternatives Considered

**A. Keep deciding per component.** Rejected: it is what produced the present unevenness, and its
cost grows with every entry. It also leaves the cross-cutting properties — cost, states, direction —
with no owner, since no single component's issue is the place to design them.

**B. A prose checklist in the authoring skill.** Rejected: a checklist nothing checks is a
convention, and the same reasoning that moved the tool manifest and the grammar into generated,
gated files applies. The inventory is deliberately a file a linter reads.

**C. Generate the inventory entirely from source.** Rejected for now. Which criteria a component
meets is partly a judgement (does a golden exist *in every state*), and a generator would have to
either guess or encode the judgement in annotations spread through the tree. The chosen form gates
the mechanical half — existence, identifiers, evidence paths — and leaves the judgement in one
reviewed file. As criteria gain mechanical checks (AC-03's cost function, AC-11's gallery), those
columns can move to generation.

**F. Admission only when all twelve are met, with no provisional status.** The simplest rule, and
rejected because of its order of events: AC-03, AC-07 and AC-11 each wait on a foundation that does
not exist yet, so no component could be merged until all of them had landed, and each foundation
would be designed without a single consumer to test it against. The floor keeps what that rule was
protecting — the properties that must never be absent — and the provisional status keeps the rest
visible instead of blocking.

**G. Admission conditional on any shortfall, with no floor.** Rejected: it would let a component
with an allocating draw path into the dictionary provided the inventory said so, and a governed
runtime property is not something a JSON file can stand in for.

**D. Grandfather the eleven as compliant by definition.** Rejected: it would define the bar as
"whatever exists", and the first new component would be held to a standard its predecessors visibly
do not meet.

**E. Fewer, broader criteria.** Considered. Twelve is the number of distinct things that have each,
at least once, been missing from an otherwise finished component; merging them would hide exactly
the gaps this record exists to show.

## Consequences

### Positive
- "Is this component finished" has an answer that does not depend on who is asked.
- Cross-cutting work in epic #388 — the cost model, states, focus, layout direction — has a stated
  consumer: the criterion it makes satisfiable.
- The gap between the present dictionary and the intended one is a committed, reviewable file.

### Negative
- Admitting a component costs more than it did. That is the intent, and it is also real schedule.
- The inventory is a hand-maintained file for its judgement half, and can be wrong where the linter
  cannot see.

### Risks
- **The criteria become a formality ticked without evidence.** Mitigation: every non-evident `met`
  carries a path the linter resolves, and a `met` with nothing behind it is a review finding.
- **A criterion proves unachievable for a legitimate component.** Mitigation: the criterion is
  amended here, by a recorded decision, for every component at once — not waived for one.
- **The foundations the criteria presuppose (A3–A9 of epic #388) slip, blocking all admissions.**
  Mitigation: the provisional status exists for exactly this. A component meeting the floor merges
  as provisional with each shortfall naming the child that closes it; it is never recorded as
  admitted, and the linter refuses an `admitted` entry carrying a shortfall.
- **Provisional becomes permanent.** Mitigation: the epic's completion is defined against it, and
  the inventory makes the count a number anyone can read.

## Implementation Notes

- This record changes no runtime, no schema and no committed artifact under `generated/`.
- AC-01 reads the local-extension rule of [ADR-027](ADR-027-dictionary-extension-and-local-extensions.md)
  D3 (epic #388 child A2): an entry the pinned release does not define is labelled a local extension
  in `medui-conformance.toml`, `docs/parity/requirements.md` and the inventory, and
  `check_component_inventory.py` refuses any disagreement among the three. The drafted upstream
  records and the release each child needs are in `docs/parity/dictionary-extension/`.
- AC-03's shared cost function is new governed code and needs its own design before the first
  component whose cost depends on a field.

## References
- Epic #388, child #390.
- [ADR-007](ADR-007-evidence-pipeline-doctrine.md), [ADR-008](ADR-008-zero-soup-ml-inference.md),
  [ADR-010](ADR-010-no-on-device-text-shaping.md), [ADR-011](ADR-011-deterministic-medui-compile-boundary.md),
  [ADR-012](ADR-012-compiled-screen-artifacts.md), [ADR-014](ADR-014-rendered-truth-verification.md),
  [ADR-018](ADR-018-bounded-input-and-update-order.md), [ADR-021](ADR-021-dynamic-scenario-capture-evidence.md).
- [`docs/medui/grammar.json`](../medui/grammar.json), [`docs/medui/component-inventory.json`](../medui/component-inventory.json).

## Approval
- **Decision Date**: 2026-11-26
- **Approved By**: pending maintainer acceptance
- **Review Date**: when the first component is admitted under these criteria
