# A2-DRAFT-V: Dictionary versioning and extension labelling

Status: **Draft, not filed.** Proposed to [Compliatory/MedUI](https://github.com/Compliatory/MedUI)
from MduX [#395](https://github.com/ambroise-leclerc/MduX/issues/395), against the contract at
[`9a57f64`](https://github.com/Compliatory/MedUI/tree/9a57f6462b6f8dbdf1f0b8b4519674f1c6235dbb)
(`0.3.0-rc.1`). Target release: **R1** in the [sequencing table](README.md#sequencing-table). The
`MEDUI-DEC` number is allocated on filing.

## Problem

`governance/versioning.md` defines what a minor and a patch release may change and how a consumer
pins a commit. It does not define the life of one dictionary *entry* — a component, a field, a field
domain, a member of a closed named set, or a diagnostic code — and two questions follow from that
gap once the dictionary grows:

- When a release adds an entry, what must a consumer pinned to an earlier release do when a screen
  uses it? "Unknown" is defined; "known to a newer contract" is not, and an implementation could
  reasonably accept, warn or ignore.
- How is an entry withdrawn? Nothing distinguishes a component being phased out from one that was
  never there, and nothing says whether its name may later be given to something else.

A third question is new: an implementation may accept an entry the contract has not yet accepted,
to prove a design before proposing it. At `0.3.0` the consumer manifest refuses unknown keys, so
such an entry cannot be declared where a harness would see it.

## Decision proposed

### 1. An entry's life: introduced, deprecated, retired

Every dictionary entry is in exactly one state, recorded in `spec/component-model.md` (and in the
machine-readable form of point 5):

| State | Meaning | Outcome for a conforming consumer |
|---|---|---|
| **introduced in X.Y** | defined from release X.Y onward | accepted with its defined semantics |
| **deprecated in X.Y** | still defined; scheduled for retirement | accepted with unchanged semantics; no outcome changes |
| **retired in X.Y** | no longer defined | refused exactly as a name that was never defined |

- **Introducing** an entry is a minor release. It carries the grammar row, every field domain and
  closed set it uses, every diagnostic it adds, and at least one positive and one negative case per
  mechanically testable rule (`AGENTS.md`), plus the profile vectors a claiming consumer must pass.
- **Deprecating** an entry changes no conformance outcome, so it may ship in a patch release. It
  names the replacement, if one exists, and the earliest release that may retire the entry.
- **Retiring** an entry is a minor release, and only after the entry has been deprecated in at least
  one earlier *published* release. Retirement repoints the entry's cases: its positive cases are
  removed and a rejection case asserts the code a never-defined name gets.
- **A name is never reused.** A retired component, field or member name is never given to a
  different entry, just as a `MEDUI-E` code is never given a new meaning. A retired diagnostic code
  stays listed as retired.

### 2. A consumer pinned to an older release

A consumer accepts exactly the dictionary of the commit it pins, plus the names it declares in
`local_extensions` (point 3) and nothing else. An entry introduced by a later release and not so
declared is, for that consumer, an unknown entry, and is refused with the code an unknown entry of
its kind gets:

| Entry introduced later | Refused with |
|---|---|
| component | `MEDUI-E011` unknown component |
| field | `MEDUI-E013` unknown field |
| member of a closed named set | `MEDUI-E034` named value outside its closed set |
| value of a domain the pinned field does not accept | `MEDUI-E033` wrong semantic kind |

It is never accepted because a newer contract defines it, never ignored, and never downgraded to a
warning. An entry the pinned release deprecates is accepted; an entry a later release retires is
still accepted by a consumer whose pin predates the retirement. For every name the contract defines,
and for every name it does not define that the consumer has not declared, the outcome is a function
of the pinned commit alone — so two consumers pinning the same commit agree on every screen that uses
no declared extension. A screen that uses one is outside that guarantee, which is what declaring it
says.

### 3. Implementation-local extensions

An implementation may accept an entry its pinned release does not define, provided it declares the
entry in its manifest. The manifest gains one optional key:

| Key | Required | Value |
|---|---|---|
| `local_extensions` | no | a non-empty, duplicate-free array of names the consumer accepts beyond its pin; omission declares none |

A string array rather than an array of tables, so a consumer whose TOML reader has none can carry it.
Declaring an entry there is a statement that the consumer's behaviour for it is **outside the
contract**: a harness runs every pinned case unchanged, counts nothing about a declared extension
towards any capability or profile, and reports the declared set beside the result. A name in
`local_extensions` that the pinned release *does* define is an error, so an extension cannot shadow
an accepted entry. A diagnostic such an entry needs uses an implementation-local code, never one in
the `MEDUI-E` namespace.

### 4. Reserved names for "unknown" cases

Every rejection case that relies on a name being unknown (`unknown-component`, `unknown-field`,
`unknown-*` members) draws it from a reserved prefix that no entry will ever be introduced under —
for example `Zz` — so that neither a later introduction nor a consumer's local extension can turn a
correct rejection into a spurious failure. The existing unknown-name cases are repointed to reserved
names in the same release.

### 5. A machine-readable dictionary

`spec/dictionary.json` lists every component, field, field domain, closed-set member and diagnostic
with its history: the release that introduced it, the release that deprecated it if any, and the
release that retired it if any. Keeping the whole history, not only the current state, is what lets
the validator check that a retired entry was deprecated in an earlier published release. It is generated from, or validated against, the tables
in `spec/component-model.md` and `spec/diagnostics.md` by `tools/validate.py`, so a consumer can
compare the dictionary its compiler accepts with the one it pins, mechanically, instead of reading
prose.

## Conformance cases

| Case | Kind | Expectation |
|---|---|---|
| `contracts/manifest-local-extensions-valid` | manifest schema | a manifest with a non-empty, duplicate-free `local_extensions` validates |
| `contracts/manifest-local-extensions-empty` | manifest schema | an empty array is rejected |
| `contracts/manifest-local-extensions-duplicate` | manifest schema | a repeated name is rejected |
| `semantics/unknown-component` (repointed) | rejection | a reserved-prefix component reports `MEDUI-E011` |
| `semantics/unknown-field` (repointed) | rejection | a reserved-prefix field reports `MEDUI-E013` |
| `semantics/unknown-*` members (repointed) | rejection | a reserved-prefix member reports `MEDUI-E034` |
| `dictionary/states` | repository validator | every entry in `spec/dictionary.json` has an introduction release; every retired entry records a deprecation release that is published and earlier than its retirement; no name appears twice |

A local extension that the pin defines cannot be detected by a schema case alone, because the
schema does not know the dictionary; the harness checks it against `spec/dictionary.json` at the
pinned commit.

## Consequences

- The first retirement this enables is `MEDUI-E015` (nested row), once nested containers land (R3).
- A consumer's accepted dictionary becomes comparable with its pin by diff rather than by reading.
- Nothing in this record changes an existing case's outcome except the repointing in point 4, which
  replaces one unknown name with another.

These mechanisms constrain what a screen and a manifest can express; they do not by themselves
establish the adequacy of a manufacturer's risk controls.
