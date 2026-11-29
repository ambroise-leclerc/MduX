# IEC 60601-1-8:2006 §6 — Alarm systems

The clause epic #388's E1 (`AlarmBanner` and `AlarmList`) is to be designed against, and the one
that most needs a boundary drawn through it: most of it describes the device's alarm logic, and a
smaller part describes what the operator sees and does.

Clause numbers in this directory are top-level only and not yet verified against an authorized
copy; see [`README.md`](README.md#authorized-source-verification). The sections below are
therefore divided **by subject, not by sub-clause**. Each names a subject the standard is known to
address, says who owns it, and indexes as `§6`. None asserts a sub-clause number, and the order
is this corpus's reading order — the operator-facing subjects first — not necessarily the
standard's.

Every section answers the same question: does MduX provide a mechanism for this subject? The only
answers available today are **planned under #388** and **not provided**. There is no alarm
mechanism in this tree.

## Alarm condition priority
<!-- pointer: Planned under #388 (E1) as a closed priority set the .medui compiler checks; assigning a priority to a condition stays with the manufacturer. Not provided today. -->

The standard is understood to classify alarm conditions into a small, fixed set of priorities by
how quickly the operator must respond and how severe the potential harm is, and to tie each
priority to a distinct presentation.

Two halves, two owners. **Assigning** a priority to a given condition is a risk-management
judgement about the device, made by the manufacturer under [`../iso14971/`](../iso14971/); MduX has
no basis for it and will not attempt it. **Representing** a priority is a presentation concern,
and that is what E1 plans: a closed priority set the `.medui` compiler checks, so that a screen
naming a priority outside the set is refused at build time rather than drawn in some default style.
This is planned under #388 and not provided today.

## Visual alarm signals
<!-- pointer: Planned under #388 (E1): priority coded by colour, shape and text together, with defined flashing and a layering rule that nothing covers an alarm. Not provided today. -->

The standard is understood to require that the visual signal distinguish priorities in more than
one way and be perceivable by an operator at the intended position, with flashing behaviour that
differs by priority.

This is the subject E1 exists for, and the one MduX is best placed to address, because every
property in it is a property of a drawn frame. E1 plans:

- priority coded by **colour, shape and text together**, so that no single channel — colour in
  particular, for an operator with a colour-vision deficiency — carries the priority alone;
- a **defined flashing behaviour**, driven by the deterministic, tick-driven animation epic #388
  proposes as A9, so that a flash is reproducible in scenario replay rather than dependent on frame
  timing;
- a **layering rule that nothing may cover an alarm**, which #388 also writes into its dialog
  proposal (D2).

Whether those properties hold on a given screen would then be checkable the way the eleven
existing components are, through compiled budgets and rendered-pixel verification. All of this is
**planned under #388**. None of it is provided today, and no existing component should be read as
an alarm signal — a red `StatusIndicator` is not one.

What remains with the manufacturer even once E1 exists: whether the signal is perceivable at the
device's real viewing distance, angle and ambient light, which depends on the display, its mounting
and its environment.

## Alarm signal inactivation states
<!-- pointer: Planned under #388 (E1): acknowledge and audio pause become closed events delivered to the host, which owns the alarm state they change. Not provided today. -->

The standard is understood to define how an operator may suspend or acknowledge an alarm signal —
for one signal or all of them, for a bounded time or until the condition changes — and to require
that the inactivated state be visible.

E1 plans to carry the operator's **intent** and nothing more: acknowledge and audio pause become
closed system events, from a set the compiler fixes, delivered to the host the way
`resolvePress()` already delivers a press on a `Button` or `CriticalButton` as an action from a
closed set. The host owns the alarm state those events change, the timers that end a pause, and
the decision whether an inactivation is permitted at all. MduX would draw the inactivated state the
host reports back; it would never infer it.

This is **planned under #388** and not provided today. The press-resolution mechanism referred to
above exists, but nothing connects it to an alarm yet.

## Auditory alarm signals
<!-- pointer: Not provided and not planned: epic #388 lists audio as an explicit non-goal, so sound generation is the host's; E1 only emits the events that request it. -->

The standard is understood to give auditory alarm signals detailed treatment — distinguishable
patterns per priority, and bounds on their characteristics.

MduX provides no mechanism for this subject, and none is planned: epic #388 lists audio as an
explicit non-goal, and sound generation belongs to the host. The planned E1 boundary is that a
pause or acknowledge event reaches the host, and the host changes what it plays.

## Alarm limits and presets
<!-- pointer: Not provided by E1; a paired limit editor is proposed separately under #388 as E6, and clinical defaults remain the manufacturer's. -->

The standard is understood to cover how alarm limits are set and shown, and how sets of presets
are stored, selected and restored.

MduX provides no mechanism for this subject. Epic #388 proposes a paired low/high limit editor as
E6, separate from E1, and it would present and constrain the operator's entry of a limit, not
decide it. Default limit values, which preset applies to which patient population, and what
happens to presets across a power loss are clinical and device decisions that remain with the
manufacturer.

## Alarm condition detection and delays
<!-- pointer: Not provided: detecting an alarm condition and bounding the delay before its signal are device responsibilities with no MduX mechanism. -->

The standard is understood to address how alarm conditions are determined, and the delays between
a condition arising, being recognised, and being signalled.

MduX provides no mechanism for this subject. It does not observe the patient or the equipment, and
whether a condition exists is something it would only ever be told. The latency from that moment to
a frame on screen is partly MduX's — recording a frame is bounded and allocation-free — but the
end-to-end delay the standard cares about runs through acquisition, processing and the display
pipeline, and only the device can measure or bound it.

## Distributed alarm systems
<!-- pointer: Not provided: alarms delivered to remote equipment or networks are a device and system concern with no MduX mechanism. -->

The standard is understood to cover alarm systems spread across more than one piece of equipment,
where a signal is generated or repeated somewhere other than where the condition was detected,
including what happens when that link fails.

MduX provides no mechanism for this subject, and none is planned. It has no network code, and
whether a remote display shows an alarm is a system architecture question for the manufacturer.
A remote display built with MduX would receive the alarm state from its host like any other.

## Alarm system logging and security
<!-- pointer: Not provided: recording alarm events and protecting alarm settings from unauthorised change are device responsibilities with no MduX mechanism. -->

The standard is understood to address recording alarm conditions and operator responses to them,
and restricting who may change alarm settings.

MduX provides no mechanism for either. A log of alarm events is a device record, and access control
over settings is a device policy; [`../iec81001/`](../iec81001/) covers the security process the
latter belongs to. E1's planned events would be inputs the host can log, not a log.
