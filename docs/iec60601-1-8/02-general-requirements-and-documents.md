# IEC 60601-1-8:2006 §4–§5 — General requirements; identification, marking and documents

Clause numbers in this directory are top-level only and not yet verified against an authorized
copy; see [`README.md`](README.md#authorized-source-verification) for what that restricts.

## §4 General requirements
<!-- pointer: Device-level obligations to run alarm design inside the manufacturer's usability and risk processes; MduX has no mechanism and runs neither process for a device. -->

The general requirements are understood to tie alarm-system design back into the manufacturer's
existing processes rather than to set up a new one: the alarm system is designed with usability
engineering applied to it, and its features are justified by the device's risk management. Both
processes are covered elsewhere in this corpus, in [`../iec62366/`](../iec62366/) and
[`../iso14971/`](../iso14971/).

MduX provides no mechanism for this clause. The library does carry hazard categories of its own —
[`../iso14971/03-risk-analysis.md`](../iso14971/03-risk-analysis.md) records the trust-zone and
exception-boundary ones and how MduX forecloses them — but it has no intended use, no operators
and no clinical context, which are what an alarm system's usability and risk analysis are
performed against. It therefore cannot run either process on a device's behalf; that remains the
manufacturer's responsibility. What it can do, once
epic #388's E1 lands, is make the on-screen part of the alarm design a compiled, budgeted and
verified artifact that the manufacturer's usability file and risk file can point at as evidence.
That is **planned**, not present.

## §5 Identification, marking and documents
<!-- pointer: Marking and the accompanying documents describe the device's alarm behaviour; MduX provides no mechanism, and E1's documentation will describe the component, never the device. -->

This clause concerns what the manufacturer tells the operator about the alarm system: how it is
marked on the equipment, and what the instructions for use and technical description say about
priorities, signals, inactivation, limits and presets.

MduX provides no mechanism for this clause, and none is planned. The accompanying documents
describe the device's alarm behaviour, which only the manufacturer knows. When E1 lands, MduX's
own documentation will describe what the alarm components draw and which events they emit — an
input the manufacturer may draw on when writing those documents, and not a substitute for any part
of them.
