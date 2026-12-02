# IEC 60601-1-8:2006 §4–§5 — General requirements; identification, marking and documents

Clause numbers and headings in this directory were checked against the standard's table of
contents; what each clause requires was not. See [`README.md`](README.md#authorized-source-verification).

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

## §5 ME equipment identification, marking and documents
<!-- pointer: Marking and accompanying documents describe the device's alarm behaviour, which only the manufacturer knows; MduX provides no mechanism at this level. -->

The clause concerns what the manufacturer tells the operator about the alarm system: how it is
marked on the equipment, and what the accompanying documents say. It has two sub-clauses, covered
below.

## §5.1 Indicator lights and controls
<!-- pointer: Marking of physical indicator lights and controls is the device's; on-screen equivalents would be drawn by E1's planned components, not provided today. -->

This sub-clause is understood to concern how the indicator lights and controls of an alarm system
are marked, and so what an operator can rely on a marking to mean.

MduX provides no mechanism for marking a physical light or control. For an on-screen alarm signal
or an on-screen acknowledge or pause control, the equivalent labelling would be part of the
presentation E1 plans, and is **planned under #388**, not present. Whether a drawn element is held
to a requirement written for an indicator light is the manufacturer's judgement.

## §5.2 Accompanying documents
<!-- pointer: The documents describe the device's alarm behaviour; MduX provides no mechanism, and E1's documentation would describe the component, never the device. -->

This sub-clause is understood to concern what the instructions for use and the technical
description must say about priorities, signals, inactivation, limits and presets.

MduX provides no mechanism, and none is planned. The accompanying documents describe the device's
alarm behaviour, which only the manufacturer knows. When E1 lands, MduX's own documentation would
describe what the alarm components draw and which events they emit — an input the manufacturer may
draw on when writing those documents, and not a substitute for any part of them.
