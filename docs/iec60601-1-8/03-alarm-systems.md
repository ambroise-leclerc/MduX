# IEC 60601-1-8:2006 §6 — Alarm systems

The clause epic #388's E1 (`AlarmBanner` and `AlarmList`) is to be designed against, and the one
that most needs a boundary drawn through it: most of it describes the device's alarm logic, and a
smaller part describes what the operator sees and does.

Section numbers and headings below were checked against the standard's table of contents; see
[`README.md`](README.md#authorized-source-verification). What each clause *requires* was not
checked, so the prose describes each subject in general terms and says who owns it.

Every section answers the same question: does MduX provide a mechanism for this clause? The only
answers available today are **planned under #388** and **not provided**. There is no alarm
mechanism in this tree.

## §6.1 Alarm condition
<!-- pointer: Planned under #388 (E1) as a closed priority set the .medui compiler checks; determining a condition and assigning its priority stay with the manufacturer. Not provided today. -->

This clause is understood to cover how an alarm condition is determined and how it is assigned
one of a small, fixed set of priorities, with the priority tied to how quickly the operator must
respond and how severe the potential harm is.

Two halves, two owners. **Determining** that a condition exists and **assigning** its priority are
risk-management judgements about the device, made by the manufacturer under
[`../iso14971/`](../iso14971/); MduX has no basis for them and will not attempt them.
**Representing** a priority is a presentation concern, and that is what E1 plans: a closed
priority set the `.medui` compiler checks, so that a screen naming a priority outside the set is
refused at build time rather than drawn in some default style. This is planned under #388 and not
provided today.

## §6.2 Disclosures for intelligent alarm system
<!-- pointer: Not provided: an intelligent alarm system is device logic, and what must be disclosed about it is the manufacturer's to document; MduX has no such logic. -->

This clause is understood to concern what a manufacturer must make known about an alarm system
that decides for itself whether a condition warrants an alarm, rather than comparing a value with
a limit.

MduX provides no mechanism. It contains no alarm logic of any kind, intelligent or otherwise, and
would receive the outcome of a device's decision as an input.

## §6.3 Generation of alarm signals
<!-- pointer: Visual signals are planned under #388 (E1), coded by colour, shape and text together with defined flashing; auditory signals are not provided and not planned. -->

The clause covers how alarm signals are produced. It contains both the visual and the auditory
side, and MduX's position differs sharply between them.

### Visual alarm signals

The standard is understood to require that the visual signal distinguish priorities in more than
one way and be perceivable by an operator at the intended position, with flashing behaviour that
differs by priority; its table of indicator-light characteristics is part of this clause.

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
and its environment, and whether a drawn element satisfies a requirement written for an indicator
light.

### Auditory alarm signals

The standard gives auditory signals detailed treatment — distinguishable patterns per priority,
and bounds on their characteristics. MduX provides no mechanism, and none is planned: epic #388
lists audio as an explicit non-goal, and sound generation belongs to the host. The planned E1
boundary is that a pause or acknowledge event reaches the host, and the host changes what it plays.

## §6.4 Disclosure of delays
<!-- pointer: Not provided: the delays between an alarm condition and its signal are measured and disclosed by the device's manufacturer, since only the whole pipeline can be measured. -->

This clause is understood to concern the delays between a condition arising, being recognised, and
being signalled, and the obligation to make them known.

MduX provides no mechanism. The latency from a device's decision to a frame on screen is partly
MduX's — recording a frame is bounded and allocation-free — but the end-to-end delay the clause
cares about runs through acquisition, processing and the display pipeline, and only the device
can measure or bound it.

## §6.5 Alarm presets
<!-- pointer: Not provided: storing, selecting and restoring alarm presets is device behaviour, and clinical defaults remain the manufacturer's. -->

This clause is understood to cover how sets of alarm settings are stored, selected and restored.

MduX provides no mechanism. Which preset applies to which patient population, and what happens
to presets across a power loss, are clinical and device decisions. A selection control would be an
ordinary component the host binds to its own state.

## §6.6 Alarm limit
<!-- pointer: Not provided by E1; a paired limit editor is proposed separately under #388 as E6, and limit values and their clinical defaults remain the manufacturer's. -->

This clause is understood to cover how alarm limits are set and shown.

MduX provides no mechanism. Epic #388 proposes a paired low/high limit editor as E6, separate from
E1, and it would present and constrain the operator's entry of a limit, not decide it. Default
limit values are a clinical decision that remains with the manufacturer.

## §6.7 Alarm system security
<!-- pointer: Not provided: restricting who may change alarm settings is a device access-control policy with no MduX mechanism; the security process it belongs to is in docs/iec81001/. -->

This clause is understood to concern protecting alarm settings from unintended or unauthorised
change.

MduX provides no mechanism. Access control over settings is a device policy;
[`../iec81001/`](../iec81001/) covers the security process it belongs to.

## §6.8 Alarm signal inactivation states
<!-- pointer: Planned under #388 (E1): acknowledge and audio pause become closed events delivered to the host, which owns the alarm state they change. Not provided today. -->

The standard defines how an operator may suspend or acknowledge an alarm signal — for one signal
or all of them, for a bounded time or until the condition changes — and requires that the
inactivated state be visible; it summarises the states in a table.

E1 plans to carry the operator's **intent** and nothing more: acknowledge and audio pause become
closed system events, from a set the compiler fixes, delivered to the host the way
`resolvePress()` already delivers a press on a `Button` or `CriticalButton` as an action from a
closed set. The host owns the alarm state those events change, the timers that end a pause, and
the decision whether an inactivation is permitted at all. MduX would draw the inactivated state the
host reports back; it would never infer it.

This is **planned under #388** and not provided today. The press-resolution mechanism referred to
above exists, but nothing connects it to an alarm yet.

## §6.9 Alarm reset
<!-- pointer: Not provided and not yet named by E1, which lists acknowledge and audio pause only; whether a reset event is carried is an open E1 decision. -->

This clause is understood to concern the operator action that clears an alarm signal whose
condition has ended.

Epic #388's E1 names acknowledge and audio pause as the events it delivers, and does not name
reset. Whether a reset belongs in the same closed set is a decision E1 still has to make, so this
clause is recorded as **not provided**, not as planned. Which alarm state a reset clears would, as
for every other inactivation, be the host's.

## §6.10 Non-latching and latching alarm signals
<!-- pointer: Not provided: whether a signal latches is device state; E1 would draw whichever state the host reports and never infer it. -->

This clause is understood to cover signals that end with their condition and signals that persist
until the operator acts.

MduX provides no mechanism. Latching is state about an alarm, and the host owns it. Once E1 exists
it would draw a latched signal as the host reports it — which is a presentation property, planned
under #388 and absent today.

## §6.11 Distributed alarm system and distributed information systems about alarm conditions
<!-- pointer: Not provided: alarms delivered to remote equipment or networks are a device and system concern; MduX has no network code. -->

This clause is understood to cover alarm systems spread across more than one piece of equipment,
where a signal is generated or repeated somewhere other than where the condition was detected, and
what happens when that link fails.

MduX provides no mechanism, and none is planned. It has no network code, and whether a remote
display shows an alarm is a system architecture question for the manufacturer. A remote display
built with MduX would receive the alarm state from its host like any other.

## §6.12 Alarm condition system logging
<!-- pointer: Not provided: a record of alarm conditions and operator responses is a device record; E1's planned events would be inputs the host can log, not a log. -->

This clause is understood to concern recording alarm conditions and the operator's responses to
them.

MduX provides no mechanism. A log of alarm events is a device record. E1's planned acknowledge and
pause events would be inputs the host can log, and nothing more.

## §6.13 Alarm system functions
<!-- pointer: Not provided: the clause describes the alarm system as a whole, of which MduX could at most be the on-screen part, planned under #388 and absent today. -->

This clause is understood to describe the functions of an alarm system taken together, which the
standard illustrates with a figure of the whole chain.

MduX is at most one part of that chain, the part that draws a visual signal and carries the
operator's intent back — both planned under #388, neither present today. The functions as a whole
belong to the device.
