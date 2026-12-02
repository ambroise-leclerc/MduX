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
| §1 | [Scope, object and related standards](01-scope-and-terms.md#1-scope-object-and-related-standards) | MduX can at most present visual alarm signals and carry acknowledge/pause intent, both planned under #388 (E1) and absent today; the rest of the alarm chain is the device's. | — |
| §2 | [Normative references](01-scope-and-terms.md#2-normative-references) | Read alongside the general standard it is collateral to, and with docs/iec62366/ and docs/iso14971/ for the processes alarm design sits inside; no MduX mechanism. | — |
| §3 | [Terms and definitions](01-scope-and-terms.md#3-terms-and-definitions) | Defines no terms of its own; names the alarm concepts this corpus uses and where in MduX each would land, all planned under #388 or not provided. | — |
| — | [Relationship to IEC 62366-1 and ISO 14971](01-scope-and-terms.md#relationship-to-iec-62366-1-and-iso-14971) | Maps alarm design onto the usability and risk processes already in the corpus, linking docs/iec62366/ and docs/iso14971/ rather than restating them. | — |
| §4 | [General requirements](02-general-requirements-and-documents.md#4-general-requirements) | Device-level obligations to run alarm design inside the manufacturer's usability and risk processes; MduX has no mechanism and runs neither process for a device. | — |
| §5 | [ME equipment identification, marking and documents](02-general-requirements-and-documents.md#5-me-equipment-identification-marking-and-documents) | Marking and accompanying documents describe the device's alarm behaviour, which only the manufacturer knows; MduX provides no mechanism at this level. | — |
| §5.1 | [Indicator lights and controls](02-general-requirements-and-documents.md#51-indicator-lights-and-controls) | Marking of physical indicator lights and controls is the device's; on-screen equivalents would be drawn by E1's planned components, not provided today. | — |
| §5.2 | [Accompanying documents](02-general-requirements-and-documents.md#52-accompanying-documents) | The documents describe the device's alarm behaviour; MduX provides no mechanism, and E1's documentation would describe the component, never the device. | — |
| §6.1 | [Alarm condition](03-alarm-systems.md#61-alarm-condition) | Planned under #388 (E1) as a closed priority set the .medui compiler checks; determining a condition and assigning its priority stay with the manufacturer. Not provided today. | — |
| §6.2 | [Disclosures for intelligent alarm system](03-alarm-systems.md#62-disclosures-for-intelligent-alarm-system) | Not provided: an intelligent alarm system is device logic, and what must be disclosed about it is the manufacturer's to document; MduX has no such logic. | — |
| §6.3 | [Generation of alarm signals](03-alarm-systems.md#63-generation-of-alarm-signals) | Visual signals are planned under #388 (E1), coded by colour, shape and text together with defined flashing; auditory signals are not provided and not planned. | — |
| §6.4 | [Disclosure of delays](03-alarm-systems.md#64-disclosure-of-delays) | Not provided: the delays between an alarm condition and its signal are measured and disclosed by the device's manufacturer, since only the whole pipeline can be measured. | — |
| §6.5 | [Alarm presets](03-alarm-systems.md#65-alarm-presets) | Not provided: storing, selecting and restoring alarm presets is device behaviour, and clinical defaults remain the manufacturer's. | — |
| §6.6 | [Alarm limit](03-alarm-systems.md#66-alarm-limit) | Not provided by E1; a paired limit editor is proposed separately under #388 as E6, and limit values and their clinical defaults remain the manufacturer's. | — |
| §6.7 | [Alarm system security](03-alarm-systems.md#67-alarm-system-security) | Not provided: restricting who may change alarm settings is a device access-control policy with no MduX mechanism; the security process it belongs to is in docs/iec81001/. | — |
| §6.8 | [Alarm signal inactivation states](03-alarm-systems.md#68-alarm-signal-inactivation-states) | Planned under #388 (E1): acknowledge and audio pause become closed events delivered to the host, which owns the alarm state they change. Not provided today. | — |
| §6.9 | [Alarm reset](03-alarm-systems.md#69-alarm-reset) | Not provided and not yet named by E1, which lists acknowledge and audio pause only; whether a reset event is carried is an open E1 decision. | — |
| §6.10 | [Non-latching and latching alarm signals](03-alarm-systems.md#610-non-latching-and-latching-alarm-signals) | Not provided: whether a signal latches is device state; E1 would draw whichever state the host reports and never infer it. | — |
| §6.11 | [Distributed alarm system and distributed information systems about alarm conditions](03-alarm-systems.md#611-distributed-alarm-system-and-distributed-information-systems-about-alarm-conditions) | Not provided: alarms delivered to remote equipment or networks are a device and system concern; MduX has no network code. | — |
| §6.12 | [Alarm condition system logging](03-alarm-systems.md#612-alarm-condition-system-logging) | Not provided: a record of alarm conditions and operator responses is a device record; E1's planned events would be inputs the host can log, not a log. | — |
| §6.13 | [Alarm system functions](03-alarm-systems.md#613-alarm-system-functions) | Not provided: the clause describes the alarm system as a whole, of which MduX could at most be the on-screen part, planned under #388 and absent today. | — |
