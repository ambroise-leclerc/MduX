# A2-DRAFT-E: Clinical components

Status: **Draft, not filed.** Fourteen family records for workstream E of MduX epic
[#388](https://github.com/ambroise-leclerc/MduX/issues/388), drafted under
[#395](https://github.com/ambroise-leclerc/MduX/issues/395). Each is filed as its own MedUI decision
record in the release the [sequencing table](README.md#sequencing-table) names, and inherits the
[common conventions](README.md#conventions-every-family-record-inherits). A field table lists only
the fields beyond `id`, `width`, `height` and `position`. Component names are proposals, not
existing APIs.

These records address hazards a general-purpose control leaves to the application, so each needs
clinical domain review before it is filed, beyond the engineering review the others need. No record
assigns a hazard, a severity or a risk control; each names the behaviour a conformance case can pin,
and the manufacturer remains responsible for the adequacy of the risk controls built on it. E3 and
E14 are cross-cutting rules rather than components.

---

## A2-DRAFT-E1 — Alarm presentation (R11)

IEC 60601-1-8 is a design input, cited through the corpus at
[`docs/iec60601-1-8/`](../../iec60601-1-8/) (#389) under the `regulatory-citations` convention. This
draft reproduces none of its text and makes no conformity claim; which of its provisions the records
below support is for E1's own design to state, citation by citation.

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `AlarmBanner` | `messages`, `source`, `requirement` | — |
| `AlarmList` | `messages`, `source`, `requirement`, `max_rows` | — |

### Domains and named values

| Field | Domain |
|---|---|
| `messages` | TextKeyList — the closed set of alarm messages, selected by index |
| `max_rows` | Number |

| New closed set | Members |
|---|---|
| `alarm_priority` (bound, not authored) | `High`, `Medium`, `Low` — each with a distinct colour token, shape and text marker, so priority is never carried by colour alone |
| `on_press` (extended) | `AcknowledgeAlarm`, `PauseAudio` — closed system events the host executes, as `TriggerHalt` is today |

Flashing follows R8's fixed-step animation, with its period a property of the priority, not of the
screen. Audio is the host's; this component requests it only through the closed events.

### Diagnostics

- A new **alarm-region-occluded** diagnostic (safety capability): any node, layer or modal whose area
  intersects an alarm node, drawn after it, is refused. Nothing covers an alarm.
- **declared-bound-exceeds-limit** for `max_rows`.

### Conformance cases

- semantics: `alarm-banner-valid`, `alarm-list-valid`, `system-event-members` (extended),
  `unknown-system-event` (unchanged); safety: `alarm-occluded-by-node`, `alarm-occluded-by-modal`.
- BINDING: a priority outside its set, a message index outside `messages`, or more active alarms
  than `max_rows` is refused — never truncated to the rows available.
- INTERACTION: acknowledge and audio-pause resolve to their closed events and requirement.
- PRESENTATION: each priority's colour, shape and text marker; flashing phases under injected time.

---

## A2-DRAFT-E2 — `ParameterTile` (R5)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `ParameterTile` | `label`, `template`, `unit`, `source`, `limits_source`, `requirement`, `color` | — |

### Domains and named values

| Field | Domain |
|---|---|
| `label` | TextKey |
| `template` | a build-measured numeric pattern, as `NumericDisplay.template` |
| `unit` | UnitRef — drawn with the value; never a separate node |
| `limits_source` | String naming the low and high alarm limits, shown beside the value |

### Diagnostics

`MEDUI-E035` for an unknown unit; `MEDUI-E050` for a value, unit or limit that does not fit in any
approved locale.

### Conformance cases

- semantics: `parameter-tile-valid`, `parameter-tile-unknown-unit`, `parameter-tile-budget`.
- BINDING: a value not fitting `template` is refused, never saturated (a digit string is not a
  continuous sample); limits with low above high are refused; every value carries an R2 data-quality
  member.
- PRESENTATION: value, unit, label and limit rectangles; the tile in each data-quality state and
  each alarm state.

---

## A2-DRAFT-E3 — Data-quality presentation (R2, rule)

Carried with A5's data-quality vocabulary (`Valid`, `Stale`, `Invalid`, `OutOfRange`). The rule:
**every component that shows a bound value has a PRESENTATION variant for each data-quality member,
and every variant other than `Valid` differs from `Valid` by more than colour** — by a marker, a
pattern or text — so that a frozen reading is visibly not a reading.

### Conformance cases

- BINDING: each bound value of each component carries a data-quality member; an absent member is
  refused, never defaulted to `Valid`.
- PRESENTATION: for each bound component, the four variants, and an assertion that each non-valid
  variant has a non-colour difference observable in its rectangles.

No grammar entry: the vocabulary is the contract's, not an authored field.

---

## A2-DRAFT-E4 — Confirmed actions (R10)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `ConfirmAction` | `label`, `mode`, `on_press`, `requirement`, `color` | `hold`, `confirm_label` |

### Domains and named values

| Field | Domain |
|---|---|
| `mode` | closed set `confirm_mode`: `TwoStep`, `HoldToConfirm`, `SlideToConfirm` |
| `hold` | Duration; required for `HoldToConfirm` |
| `confirm_label` | TextKey; required for `TwoStep` |
| `on_press` | the closed system-event set, as for `CriticalButton` |

### Diagnostics

**conditional-field-missing** for `hold` or `confirm_label`; `MEDUI-E034` for `mode` or `on_press`.

### Conformance cases

- semantics: `confirm-action-valid`, `confirm-mode-members`, `unknown-confirm-mode`,
  `hold-without-duration`, `two-step-without-confirm-label`.
- INTERACTION: `TwoStep` activates only on the second press of the same control within its armed
  state, and cancels on focus loss; `HoldToConfirm` activates only after `hold` of injected time and
  cancels on early release; `SlideToConfirm` activates only at the end of the track.
- PRESENTATION: armed and unarmed; hold progress at start, mid and end.

---

## A2-DRAFT-E5 — Bounded quantity entry (R9)

Carried with F10's unit-bearing templates.

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `QuantityInput` | `source`, `requirement`, `template`, `unit`, `hard_min`, `hard_max`, `confirm` | `soft_min`, `soft_max` |

### Domains and named values

| Field | Domain |
|---|---|
| `hard_min`, `hard_max`, `soft_min`, `soft_max` | Integer or Decimal, one kind and fraction-digit count |
| `unit` | UnitRef |
| `confirm` | closed set `quantity_confirm`: `ReadBack` — the only member; required so the step is never implicit |

### Diagnostics

**range-inconsistent** for a hard range out of order, a soft limit outside the hard range, or — when
both are present — `soft_min` above `soft_max`. Either soft limit alone is accepted.

### Conformance cases

- semantics: `quantity-input-valid`, `quantity-input-one-soft-limit` (accepted), `soft-outside-hard`,
  `soft-range-inverted`, `hard-range-out-of-order`, `unknown-unit`.
- BINDING: an entered value outside the hard range is refused; between a soft and a hard limit it
  requires the read-back step before it reaches `source`.
- INTERACTION: entry, read-back showing value and unit together, confirm and cancel; cancel leaves
  the bound value unchanged.

---

## A2-DRAFT-E6 — `LimitEditor` (R9)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `LimitEditor` | `low_source`, `high_source`, `requirement`, `min`, `max`, `step`, `unit`, `color` | — |

Domains as B2's `RangeSlider`. **range-inconsistent** applies.

### Conformance cases

`limit-editor-valid` and the B2 range cases; BINDING: low above or equal to high is refused, as is a
value off the step grid; INTERACTION: an edit that would cross the other limit is refused, not
pushed.

---

## A2-DRAFT-E7 — Clinical waveforms (R10)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `SweepWaveform` | `stream_sources`, `labels`, `colors`, `sweep`, `erase_bar`, `grid` | `requirement` |

### Domains and named values

| Field | Domain |
|---|---|
| `stream_sources` | StringList, one per channel |
| `labels` | TextKeyList, one per channel — the lead or channel name and gain label |
| `colors` | ColorTokenList, one per channel |
| `sweep` | Duration — the time one sweep spans |
| `erase_bar` | Size in pixels |
| `grid` | closed set `waveform_grid`: `None`, `Calibrated` |

Freeze is a bound boolean, not a field.

### Diagnostics

**list-length-mismatch** across the three lists; **declared-bound-exceeds-limit** for the channel
count.

### Conformance cases

- semantics: `sweep-waveform-valid`, `waveform-lists-length`, `waveform-grid-members`.
- BINDING: samples saturate at the display rail under AC-05; a non-finite sample is refused; a
  frozen channel shows its frozen state by more than colour (E3).
- PRESENTATION: erase-bar position under injected time; calibrated grid positions.

---

## A2-DRAFT-E8 — `TrendChart` (R6)

Carried with C4.

| Component | Required fields | Optional fields |
|---|---|---|
| `TrendChart` | `source`, `series`, `max_points`, `time_span`, `y_min`, `y_max`, `colors` | `markers`, `grid` |

`time_span` is a Duration; `markers` is a TextKeyList of event-marker labels. Gaps are drawn as gaps:
a missing sample is a BINDING member of its own, never interpolated. The time axis is formatted per
locale by F10's templates. Cases follow C4, plus `trend-gap-drawn-as-gap` and
`trend-marker-outside-span` (refused).

---

## A2-DRAFT-E9 — Time-critical displays (R5)

| Component | Required fields | Optional fields |
|---|---|---|
| `Timer` | `source`, `format`, `color` | `requirement` |
| `Countdown` | `source`, `format`, `color` | `requirement` |
| `Stopwatch` | `source`, `format`, `color` | `requirement` |

`format` is a member of a new closed set `duration_format`: `MinutesSeconds` (`MM:SS`),
`HoursMinutesSeconds` (`HH:MM:SS`) — fixed renderings, so the text budget is measurable, as
MEDUI-DEC-006 made `Clock` measurable. A duration not fitting its format is refused (a `Countdown` past
99:59 under `MinutesSeconds`). Cases: one `*-valid` per component, `duration-format-members`,
`unknown-duration-format`, BINDING `duration-overflows-format`; time is injected.

---

## A2-DRAFT-E10 — Device status (R5)

| Component | Required fields | Optional fields |
|---|---|---|
| `DeviceStatus` | `kind`, `source`, `requirement`, `states`, `icons` | `colors` |

`kind` is a closed set `device_status`: `Battery`, `Mains`, `Connectivity`, `SignalQuality`,
`Storage`. `states` (TextKeyList) and `icons` (IconRefList) have one entry per state, so a state is
carried by text and symbol as well as tint. **list-length-mismatch** applies across `states`, `icons`
and `colors`. BINDING: a state index outside the list is refused, as for `StatusIndicator`.

---

## A2-DRAFT-E11 — `PatientBanner` (R5)

| Component | Required fields | Optional fields |
|---|---|---|
| `PatientBanner` | `fields`, `source`, `requirement` | — |

`fields` is an ordered list from a closed set `patient_field`; the contract fixes the order members
are drawn in, whatever the authored order. The member set is left to clinical domain review; the
draft does not propose one.

A new screen annotation, `@patient_data`, marks a screen that shows or changes patient data, and a
new **patient-banner-missing** diagnostic (safety capability) refuses such a screen without a
`PatientBanner`. Cases: `patient-banner-valid`, `patient-field-members`, `patient-data-without-banner`;
BINDING: a field value not fitting its template is refused, never truncated.

---

## A2-DRAFT-E12 — `ScreenLock` and cleaning mode (R8)

| Component | Required fields | Optional fields |
|---|---|---|
| `ScreenLock` | `mode`, `unlock`, `label`, `source`, `requirement` | `hold` |

`mode` is `lock_mode`: `Lock`, `Cleaning`; `unlock` is `unlock_gesture`: `HoldToUnlock`,
`SlideToUnlock`, with `hold` required for the first. While locked, R7's modal layer suppresses all
input except the unlock gesture, and the locked state is drawn. Cases: the member sets,
`hold-without-duration`, and INTERACTION vectors showing that a press anywhere else while locked
activates nothing.

---

## A2-DRAFT-E13 — `RegionSelector` (R10)

| Component | Required fields | Optional fields |
|---|---|---|
| `RegionSelector` | `image`, `regions`, `source` | — |

`image` is an ImageRef. `regions` is a new `RegionList` domain: a non-empty list of
`region("ID", Xpx, Ypx, Wpx, Hpx, "REQUIREMENT")`, so each region carries its own trace. New
diagnostics: **region-outside-image** and **overlapping-regions** (half-open rectangles), plus
**duplicate-list-member** for a repeated region ID. INTERACTION: a press resolves to exactly one
region, its ID and its requirement; a press outside every region resolves to nothing.

---

## A2-DRAFT-E14 — Role-gated controls (R10, rule)

A new node annotation, `@roles(NAME, …)`, restricts a node to a closed role set the product recipe
declares; an unknown role name is `MEDUI-E035`. The rule: **a node gated to roles is absent from the
compiled screen for every other role**, not hidden at run time — the compiler emits one variant per
declared role, and the runtime selects among compiled variants.

Cases: `roles-valid`, `unknown-role`, and a compiled-observation case showing a service-only node
absent from the clinician variant. Open for review: whether one compiled variant per role is
affordable, or whether a role mask on a single compiled screen is an acceptable equivalent.
