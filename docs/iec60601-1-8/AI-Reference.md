# IEC 60601-1-8:2006 — per-clause index

One row per clause section in this corpus: the clause, a one-sentence pointer to what
MduX does or does not provide for it, and a deep link to the heading that covers it.
Generated from the headings, `Justification` objects and pointer comments already
present in the modules — not hand-transcribed, so it cannot drift from the prose it
indexes without the source changing too.

Regenerate after editing any file in this directory:

```
python3 tools/docs-lint/generate_ai_reference.py docs/iec60601-1-8
```

A clause shown as `—` is one this corpus deliberately does not number — see
[`README.md`](README.md). It is not a gap in the index.

| Clause | Covers | Pointer | Justification(s) |
|---|---|---|---|
| §1 | [Scope](01-scope-and-terms.md#1-scope) | MduX can at most present visual alarm signals and carry acknowledge/pause intent, both planned under #388 (E1) and absent today; the rest of the alarm chain is the device's. | — |
| §2 | [Normative references](01-scope-and-terms.md#2-normative-references) | Read alongside the general standard it is collateral to, and with docs/iec62366/ and docs/iso14971/ for the processes alarm design sits inside; no MduX mechanism. | — |
| §3 | [Terms and definitions](01-scope-and-terms.md#3-terms-and-definitions) | Defines no terms of its own; names the alarm concepts this corpus uses and where in MduX each would land, all planned under #388 or not provided. | — |
| — | [Relationship to IEC 62366-1 and ISO 14971](01-scope-and-terms.md#relationship-to-iec-62366-1-and-iso-14971) | Maps alarm design onto the usability and risk processes already in the corpus, linking docs/iec62366/ and docs/iso14971/ rather than restating them. | — |
| §4 | [General requirements](02-general-requirements-and-documents.md#4-general-requirements) | Device-level obligations to run alarm design inside the manufacturer's usability and risk processes; MduX has no mechanism and runs neither process for a device. | — |
| §5 | [Identification, marking and documents](02-general-requirements-and-documents.md#5-identification-marking-and-documents) | Marking and the accompanying documents describe the device's alarm behaviour; MduX provides no mechanism, and E1's documentation will describe the component, never the device. | — |
| §6 | [Alarm condition priority](03-alarm-systems.md#alarm-condition-priority) | Planned under #388 (E1) as a closed priority set the .medui compiler checks; assigning a priority to a condition stays with the manufacturer. Not provided today. | — |
| §6 | [Visual alarm signals](03-alarm-systems.md#visual-alarm-signals) | Planned under #388 (E1): priority coded by colour, shape and text together, with defined flashing and a layering rule that nothing covers an alarm. Not provided today. | — |
| §6 | [Alarm signal inactivation states](03-alarm-systems.md#alarm-signal-inactivation-states) | Planned under #388 (E1): acknowledge and audio pause become closed events delivered to the host, which owns the alarm state they change. Not provided today. | — |
| §6 | [Auditory alarm signals](03-alarm-systems.md#auditory-alarm-signals) | Not provided and not planned: epic #388 lists audio as an explicit non-goal, so sound generation is the host's; E1 only emits the events that request it. | — |
| §6 | [Alarm limits and presets](03-alarm-systems.md#alarm-limits-and-presets) | Not provided by E1; a paired limit editor is proposed separately under #388 as E6, and clinical defaults remain the manufacturer's. | — |
| §6 | [Alarm condition detection and delays](03-alarm-systems.md#alarm-condition-detection-and-delays) | Not provided: detecting an alarm condition and bounding the delay before its signal are device responsibilities with no MduX mechanism. | — |
| §6 | [Distributed alarm systems](03-alarm-systems.md#distributed-alarm-systems) | Not provided: alarms delivered to remote equipment or networks are a device and system concern with no MduX mechanism. | — |
| §6 | [Alarm system logging and security](03-alarm-systems.md#alarm-system-logging-and-security) | Not provided: recording alarm events and protecting alarm settings from unauthorised change are device responsibilities with no MduX mechanism. | — |
