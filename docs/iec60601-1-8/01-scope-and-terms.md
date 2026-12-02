# IEC 60601-1-8:2006 §1–§3 — Scope, normative references, terms and definitions

Clause numbers and headings in this directory were checked against the standard's table of
contents; what each clause requires was not. See [`README.md`](README.md#authorized-source-verification).

## §1 Scope, object and related standards
<!-- pointer: MduX can at most present visual alarm signals and carry acknowledge/pause intent, both planned under #388 (E1) and absent today; the rest of the alarm chain is the device's. -->

IEC 60601-1-8 is a collateral standard to the general safety standard for medical electrical
equipment: it applies wherever such equipment, or a system built from it, has an alarm system. Its
subject is the alarm system as a whole — how a condition that needs an operator's attention is
classified, announced, and handled once announced — and it is written for the manufacturer of the
equipment, not for a supplier of one of its parts.

MduX is such a part. It is a library a manufacturer builds a user interface with, and the only
portion of an alarm system it could contribute is the on-screen one: drawing the visual alarm
signal and turning an operator's acknowledge or pause gesture into an event the host acts on. Both
are **planned** under epic #388 (E1), and **neither exists today**. Detection, priority assignment,
sound, limits, distribution and logging remain with the device whatever MduX later provides.

## §2 Normative references
<!-- pointer: Read alongside the general standard it is collateral to, and with docs/iec62366/ and docs/iso14971/ for the processes alarm design sits inside; no MduX mechanism. -->

As a collateral standard, IEC 60601-1-8 is read together with the general standard for medical
electrical equipment, whose structure and terms it extends. The general standard is not part of
this corpus and is not in the closed set of cited identifiers; adding it would be a separate
decision.

Of the standards this project does cite, two bear directly on alarm design: the usability
engineering process in [`../iec62366/`](../iec62366/) and the risk management process in
[`../iso14971/`](../iso14971/). How each relates is set out under the next heading but one. No
MduX mechanism corresponds to this clause.

## §3 Terms and definitions
<!-- pointer: Defines no terms of its own; names the alarm concepts this corpus uses and where in MduX each would land, all planned under #388 or not provided. -->

Definitions are not restated here. The concepts below recur across this directory as plain-English
category names, not as quoted definitions, and the right-hand column records where in MduX each
would become concrete — which, today, is nowhere.

| Concept | Where MduX would make it concrete |
|---|---|
| Alarm condition — the state that warrants an alarm | Not provided. Determined by the device; MduX would only be told it exists |
| Alarm priority — how urgent a condition is | Planned under #388 (E1) as a closed priority set the compiler checks, not a free-form value |
| Visual alarm signal — what the operator sees | Planned under #388 (E1): colour, shape and text coded by priority, with defined flashing |
| Auditory alarm signal — what the operator hears | Not provided. Audio is an explicit non-goal of epic #388 |
| Alarm signal inactivation — acknowledge, pause, silence | Planned under #388 (E1) as closed system events delivered to the host; the host owns the state they change |
| Alarm limit and alarm preset | Not provided by E1. A paired limit editor is proposed separately as E6 |
| Distributed alarm system | Not provided |

## Relationship to IEC 62366-1 and ISO 14971
<!-- pointer: Maps alarm design onto the usability and risk processes already in the corpus, linking docs/iec62366/ and docs/iso14971/ rather than restating them. -->

An alarm system sits where two processes this corpus already covers meet. Its presentation is a
user-interface design subject, so it is specified, designed and evaluated under the usability
engineering process. Its existence is a risk control, so whether it is needed, and whether it
works, is decided under the risk management process. This standard adds the alarm-specific
content to both; it does not replace either.

| Alarm activity | Process it belongs to | Where the corpus covers that process |
|---|---|---|
| Deciding that a hazardous situation needs an alarm at all | Risk control option analysis | [`../iso14971/04-risk-evaluation-and-control.md`](../iso14971/04-risk-evaluation-and-control.md) |
| Assigning a priority to an alarm condition | Risk estimation feeding risk control | [`../iso14971/03-risk-analysis.md`](../iso14971/03-risk-analysis.md) |
| Specifying how an alarm looks, and where it sits on screen | User interface specification | [`../iec62366/03-usability-engineering-process.md`](../iec62366/03-usability-engineering-process.md) |
| Checking that operators notice and correctly respond to it | Formative and summative evaluation | [`../iec62366/03-usability-engineering-process.md`](../iec62366/03-usability-engineering-process.md) |
| Judging that the alarm reduced the risk it was meant to | Verification of risk control effectiveness | [`../iso14971/04-risk-evaluation-and-control.md`](../iso14971/04-risk-evaluation-and-control.md) |
| Telling the user how alarms behave | Information for safety, carried by the accompanying documents | [`../iec62366/02-principles.md`](../iec62366/02-principles.md) |

MduX's part in every row is the same: it can, once E1 lands, make the on-screen half of an alarm
specifiable and checkable at build time. Every judgement in the middle column remains the
manufacturer's.
