# IEC 60601-1-8:2006 — alarm systems, clause structure checked against the table of contents

New content, following the same convention as [`docs/iec81001/`](../iec81001/) and
[`docs/iec62366/`](../iec62366/): [`docs/governance/citation-convention.md`](../governance/citation-convention.md)'s
citation-key format, original prose only, and a pointer per clause that says either which MduX
mechanism applies or that none does.

This is the sixth standard in the corpus, added under issue #389 (workstream H5 of epic #388) on
the maintainer's decision of 26 November 2026. It exists so that a requirement for the alarm
components epic #388 proposes (E1: `AlarmBanner` and `AlarmList`) has a design input to cite. It
is a design input and nothing else: nothing here establishes conformity with the standard,
certification, or production readiness.

## The identifier, and which text it names

The citation key is **`IEC 60601-1-8:2006`**, the base edition. It names the standard **as
amended**: IEC 60601-1-8:2006 with Amendment 1:2012 and Amendment 2:2020, which together are
understood to be published as the consolidated edition 2.2. Every clause this directory cites is
meant as a clause of that amended text.

Two other spellings were considered and rejected:

| Candidate | Why not |
|---|---|
| `IEC 60601-1-8:2006+AMD1:2012+AMD2:2020` | The citation-key grammar every checker shares — `<Standard>:<year> §<clause> <title>` — has no place for a `+` amendment suffix. Admitting one would change `mdux-docs-lint`, three JSON Schemas and the C++ `Justification` validator for one standard, and make every citation key three times longer than the clause it names. |
| `IEC 60601-1-8:2020` | No document carries that designation. An amendment year is not an edition year, and a key that names a publication nobody can order is worse than one that is incomplete. |

The base-edition key follows the convention the rest of the corpus already relies on:
`IEC 62304:2006` is cited the same way although it, too, has been amended. The amendment status is
recorded here, once, rather than in every key — and if a future edition renumbers the clauses,
the identifier changes rather than silently meaning a different text.

## Authorized-source verification

Clause numbers and headings were checked against the table of contents of a publicly available
preview of the consolidated edition. **Requirement-level text was not checked.** The maintainer
confirmed on 2026-12-02 that this evidence suffices for #389's review criterion; that confirmation
covers clause numbers and headings only.

| | |
|---|---|
| **Standard** | IEC 60601-1-8 Edition 2.2, 2020-07, consolidated version: IEC 60601-1-8:2006-10 + AMD1:2012-11 + AMD2:2020-07 CSV(en), ISBN 978-2-8322-8720-0 |
| **Scope of review** | Every clause number and heading this directory asserts — §1–§6, and the sub-clauses §5.1–§5.2 and §6.1–§6.13 — against the standard's own table of contents. Not checked: the text under any heading |
| **Verified** | 2026-12-02 |
| **Source** | A free 21-page preview PDF published by a standards reseller, containing the consolidated edition's table of contents. Not committed, not quoted — see [ADR-006](../adr/ADR-006-no-reproduction-of-normative-standard-text.md) |
| **Maintainer confirmation** | 2026-12-02, for clause numbers and headings only; recorded in the pull request that closes #389 |

The check settled three things this corpus had held as assumptions:

1. **The edition.** The preview is edition 2.2, the consolidation of the 2006 base edition with
   both amendments, which is the text the identifier above stands for.
2. **The top-level structure.** §1 scope, object and related standards; §2 normative references; §3
   terms and definitions; §4 general requirements; §5 ME equipment identification, marking and
   documents; §6 alarm systems. Informative and normative annexes follow, which this corpus does
   not cite.
3. **The shape of §6.** It has thirteen sub-clauses. The first draft of this corpus divided §6 by
   subject because it could not number them, and the subjects it chose did not line up: it merged
   *alarm system security* with *alarm condition system logging*, which are separate clauses, and
   it had no home for *disclosures for intelligent alarm system*, *alarm reset*, *non-latching and
   latching alarm signals* or *alarm system functions*. [`03-alarm-systems.md`](03-alarm-systems.md)
   now has one section per sub-clause.

### What is still not asserted

What any clause requires. This corpus states clause numbers, headings and what MduX does or does
not provide against them; where it describes a clause's subject it says "understood to", because
it did not read the text. No sub-clause deeper than those listed is cited, and the
informative annexes are not cited at all. It reproduces no normative text and paraphrases none
closely, so it is not a substitute for the standard and cannot be read as one.

When a maintainer has confirmed the review, replace the last row of the table with the reviewer's
record in the form [`docs/iec81001/README.md`](../iec81001/README.md#authorized-source-verification)
uses, and drop "understood to" from any section the full text was read for.

## What this is, and is not

IEC 60601-1-8 is the collateral standard for alarm systems in medical electrical equipment and
systems. It covers the whole alarm chain: deciding that an alarm condition exists, assigning it a
priority, generating the visual and auditory signals that announce it, letting the operator
acknowledge or silence it, and the presets, limits, delays, logging and distribution that surround
all of that.

MduX is a UI library. Of that chain it can, at most, address one part: **presenting** visual alarm
signals on a screen, and **delivering the operator's acknowledge or pause intent** to the host
application as closed events. Everything else belongs to the device and its manufacturer:

| Part of the alarm chain | Owner |
|---|---|
| Alarm-condition detection, and the delays between a condition and its signal | The device |
| Priority assignment for a given condition | The manufacturer's risk management |
| Visual alarm-signal presentation | **Planned** for MduX under epic #388 (E1); not provided today |
| Auditory alarm signals | The host — epic #388 lists audio as an explicit non-goal |
| Acknowledge and pause as operator inputs | **Planned** for MduX under E1, as closed events the host acts on; not provided today |
| Alarm limits and their clinical defaults | The manufacturer; a paired limit editor is proposed separately as E6 |
| Distributed alarm systems | The device and its network; no MduX mechanism |
| Alarm logging | The device; no MduX mechanism |

**Until E1 lands there is no alarm mechanism in this tree.** Every pointer in this directory
therefore says either "planned under #388" or "not provided", and none may be read as describing
code that exists. A sentence that names a type, a component or a check as present is a defect in
this corpus, and should be reported as one.

## Relationship to IEC 62366-1 and ISO 14971

Alarm presentation is a usability-engineering subject, and an alarm is a risk control. This corpus
links the two directories that already cover those processes instead of restating them; see
[`01-scope-and-terms.md`](01-scope-and-terms.md#relationship-to-iec-62366-1-and-iso-14971) for the
per-activity mapping.

- [`docs/iec62366/`](../iec62366/) — the usability engineering process an alarm's presentation is
  designed and evaluated under.
- [`docs/iso14971/`](../iso14971/) — the risk management process in which an alarm is one risk
  control among others, and in which its effectiveness is judged.

## Structure

| File | Clause(s) | Covers |
|---|---|---|
| [`01-scope-and-terms.md`](01-scope-and-terms.md) | §1–§3 | Scope, object and related standards; normative references; terms; relationship to IEC 62366-1 and ISO 14971 |
| [`02-general-requirements-and-documents.md`](02-general-requirements-and-documents.md) | §4–§5 | General requirements; ME equipment identification, marking and documents (§5.1, §5.2) |
| [`03-alarm-systems.md`](03-alarm-systems.md) | §6 | Alarm systems, §6.1 to §6.13 — the clause E1 is designed against |

## Schemas

None yet, and the omission is a decision rather than a gap. The record shape this corpus would
introduce — an alarm condition, with its priority, its signals and its inactivation behaviour — is
the governance type E1 will define, and [`AGENTS.md`](../../AGENTS.md) § 6 requires canonical types
to land before their consumers rather than beside them on a parallel guess. A schema written here
first would either constrain E1's type before E1 has designed it, or drift from it once E1 does,
and `tools/docs-lint/check_schema_type_drift.py` can only check a schema against a type that
exists. E1 adds `schemas/alarm-condition.schema.json` together with the type it is field-aligned
with.

## Index

[`AI-Reference.md`](AI-Reference.md) is the per-clause index, generated mechanically from this
directory's own headings by `tools/docs-lint/generate_ai_reference.py`; `AI-Reference.json` is the
same rows in machine-readable form, validated against
[`../governance/schemas/clause-index.schema.json`](../governance/schemas/clause-index.schema.json).

One row shows `—` in the clause column, deliberately: it indexes the relationship to IEC 62366-1
and ISO 14971, which is a relationship between standards rather than a clause of this one.

No normative text is reproduced or closely paraphrased here, so this corpus is not a substitute
for the standard and cannot be read as one.
