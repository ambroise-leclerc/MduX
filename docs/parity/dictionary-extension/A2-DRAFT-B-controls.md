# A2-DRAFT-B: Controls

Status: **Draft, not filed.** Six family records for workstream B of MduX epic
[#388](https://github.com/ambroise-leclerc/MduX/issues/388), drafted under
[#395](https://github.com/ambroise-leclerc/MduX/issues/395). Each is filed as its own MedUI decision
record in the release the [sequencing table](README.md#sequencing-table) names. Every record
inherits the [common conventions](README.md#conventions-every-family-record-inherits) and the shared
domains and diagnostics; a field table lists only the fields beyond `id`, `width`, `height` and
`position`. Component names are proposals, not existing APIs.

Every control in this file except B4's writes device state through `source`, so `requirement` is
required on it (convention 2). B4's `IconButton` and `ButtonGroup` are buttons in the sense of `Button`:
their `source` names a command or navigation binding rather than a value they hold, so, like `Button`,
they carry `requirement` optionally — and a press that changes device state belongs on `CriticalButton`
or E4's `ConfirmAction`, which require it. Each is an actionable node with `MEDUI-PROFILE-INTERACTION`
vectors: press resolves to the node and to its source, never to a callable.

---

## A2-DRAFT-B1 — Binary and exclusive choice (R4)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Checkbox` | `label`, `source`, `requirement`, `color` | — |
| `Switch` | `states`, `source`, `requirement`, `color` | — |
| `RadioGroup` | `options`, `source`, `requirement`, `color` | `orientation` |
| `SegmentedControl` | `options`, `source`, `requirement`, `color` | — |
| `ToggleButton` | `label`, `source`, `requirement`, `color` | — |

### Domains and named values

| Field | Domain |
|---|---|
| `label` | TextKey |
| `states` | TextKeyList of exactly two keys, off then on — so the state is carried by text as well as tint |
| `options` | TextKeyList |
| `orientation` | the closed set `orientation` C1 introduces in R3: `Vertical`, `Horizontal` |

### Diagnostics

- `MEDUI-E012` for a missing field; `MEDUI-E033` for a wrong kind; `MEDUI-E034` for an unknown
  `orientation`.
- **list-length-mismatch** for `Switch.states` with other than two keys.
- **duplicate-list-member** for an option key named twice in one `options` list.

### Conformance cases

- semantics: `checkbox-valid`, `switch-valid`, `radio-group-valid`, `segmented-control-valid`,
  `toggle-button-valid`; `choice-missing-requirement` (`MEDUI-E012`);
  `switch-states-length` (list-length-mismatch); `options-duplicate-key` (duplicate-list-member);
  `orientation-members` (each member) and `unknown-orientation` (`MEDUI-E034`).
- BINDING: a boolean for `Checkbox`, `Switch`, `ToggleButton`; an index for `RadioGroup` and
  `SegmentedControl`, refused outside `[0, options)`.
- INTERACTION: press on an option resolves to the node, the option index and the source;
  release outside the armed option activates nothing.
- PRESENTATION: selected and unselected, each under every R2 interaction state.

---

## A2-DRAFT-B2 — Range (R4)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Slider` | `source`, `requirement`, `min`, `max`, `step`, `unit`, `color` | `orientation` |
| `Stepper` | `source`, `requirement`, `min`, `max`, `step`, `unit`, `wrap`, `color` | `repeat`, `repeat_delay`, `repeat_interval` |
| `RangeSlider` | `low_source`, `high_source`, `requirement`, `min`, `max`, `step`, `unit`, `color` | `orientation` |

### Domains and named values

| Field | Domain |
|---|---|
| `min`, `max`, `step` | Integer or Decimal; all three of one component share one kind and one number of fraction digits |
| `unit` | UnitRef — the unit is a field of the control, so it cannot be detached from the value |
| `wrap` | closed set `wrap`: `Stop`, `Wrap` — required, so the policy at an end is always stated |
| `repeat`, `repeat_delay`, `repeat_interval` | see B4 |
| `low_source`, `high_source` | String |

### Diagnostics

- **range-inconsistent** for `min` not below `max`, a non-positive `step`, a `step` that does not
  divide `max - min`, or mixed kinds or fraction digits.
- `MEDUI-E035` for an unknown `unit`; `MEDUI-E034` for an unknown `wrap`.

### Conformance cases

- semantics: one `*-valid` per component; `range-min-not-below-max`, `range-step-not-positive`,
  `range-step-does-not-divide`, `range-mixed-fraction-digits` (all range-inconsistent);
  `unknown-unit` (`MEDUI-E035`); `wrap-members`, `unknown-wrap`.
- BINDING: a value off the step grid, below `min`, above `max` or non-finite is refused, never
  snapped or clamped; for `RangeSlider`, `low` above `high` is refused.
- INTERACTION: a `Stepper` increment at `max` under `Stop` produces no change and an observable
  refusal, under `Wrap` produces `min`; a `Slider` drag resolves to the grid value under the
  release coordinate.
- PRESENTATION: thumb and track rectangles at `min`, mid-range and `max`, under every R2 state.

---

## A2-DRAFT-B3 — Selection from a closed list (R6)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Dropdown` | `options`, `source`, `requirement`, `visible_rows`, `color` | — |
| `WheelPicker` | `options`, `source`, `requirement`, `visible_rows`, `color` | — |
| `OptionList` | `options`, `source`, `requirement`, `visible_rows`, `selection`, `color` | `max_selected` |

### Domains and named values

| Field | Domain |
|---|---|
| `visible_rows` | Number; odd for `WheelPicker`, so one row is the centred selection |
| `selection` | closed set `selection`: `Single`, `Multiple` |
| `max_selected` | Number; required when `selection` is `Multiple` |

`Dropdown` opens into R3's overlay layer, sized at compile time to `visible_rows`; it never grows
at run time.

### Diagnostics

- **conditional-field-missing** for `Multiple` without `max_selected`; **range-inconsistent** for
  `max_selected` above the option count, or an even `visible_rows` on `WheelPicker`;
  **duplicate-list-member** for a repeated option key.

### Conformance cases

- semantics: one `*-valid` per component; `selection-members`, `unknown-selection`;
  `multiple-without-max-selected`; `wheel-even-rows`; `max-selected-above-options`.
- BINDING: an index, or a set of indices for `Multiple`, refused outside the list or above
  `max_selected`.
- INTERACTION: open, choose, cancel for `Dropdown` (cancel leaves the bound value unchanged);
  paging by `visible_rows` for `OptionList`; a wheel step for `WheelPicker`.
- PRESENTATION: closed and open `Dropdown`; first, middle and last page of `OptionList`.

---

## A2-DRAFT-B4 — Button families (R4)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `IconButton` | `icon`, `label`, `label_placement`, `source`, `color` | `requirement`, `repeat`, `repeat_delay`, `repeat_interval` |
| `ButtonGroup` | `labels`, `columns`, `source`, `color` | `requirement` |

Hold-to-repeat is added as an **explicit per-control property** to `Button`, `IconButton` and
`Stepper`, by three optional fields. A control without `repeat` never repeats.

### Domains and named values

| Field | Domain |
|---|---|
| `icon` | IconRef (C2, same release) |
| `label` | TextKey — required even with an icon, so the control is never identified by a glyph alone |
| `label_placement` | closed set `label_placement`: `Below`, `End` (logical end, R3) |
| `labels` | TextKeyList, one per key of the matrix |
| `columns` | Number |
| `repeat` | closed set `repeat`: `None`, `Repeat` |
| `repeat_delay`, `repeat_interval` | Duration; required when `repeat` is `Repeat` |

### Diagnostics

- **conditional-field-missing** for `Repeat` without its durations; **range-inconsistent** for a
  `labels` count that `columns` does not divide; **duplicate-list-member** for a repeated key.
- A new **repeat-on-critical-control** diagnostic (safety capability): `repeat` on a
  `CriticalButton`, or on a node marked `@safety_critical`, is refused — a critical action is one
  press, one activation.

### Conformance cases

- semantics: `icon-button-valid`, `button-group-valid`, `unknown-icon` (`MEDUI-E035`),
  `label-placement-members`, `repeat-members`, `repeat-without-durations`,
  `button-group-ragged-matrix`; safety: `repeat-on-critical-button`.
- INTERACTION: a held `Repeat` control activates once at press, once after `repeat_delay`, then
  every `repeat_interval` of injected time; release or cancel stops it; a `ButtonGroup` press
  resolves to the key index.
- PRESENTATION: each key of a matrix; icon and label rectangles under each `label_placement`.

---

## A2-DRAFT-B5 — Text entry (R9)

Needs F10's locale-aware templates and F11's decision on which scripts admit governed entry. Until
F11 decides, this record covers the scripts the fixed-pitch field grid already admits.

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `TextArea` | `source`, `max_length`, `max_lines`, `color`, `requirement` | `charset` |
| `Keyboard` | `layout`, `target` | — |
| `NumericKeypad` | `keys`, `target` | — |

`TextInput` gains one optional field, `mask`.

### Domains and named values

| Field | Domain |
|---|---|
| `max_lines` | Number |
| `layout` | `kbd("ID")`, resolved per approved locale against baked keyboard layouts |
| `target` | NodeRef naming a `TextInput` or `TextArea` |
| `keys` | closed set `keypad_keys`: `Digits`, `DigitsDecimal`, `DigitsSign` |
| `mask` | closed set `mask`: `Plain`, `Masked` |

### Diagnostics

- **reference-kind-mismatch** for a `target` naming no node or a node of another kind.
- `MEDUI-E035` for a layout missing in an approved locale (by analogy with `MEDUI-E032`); a new
  **keyboard-escapes-charset** diagnostic for a layout producing a scalar outside its target's
  `charset` (the static counterpart of `MEDUI-E053`).

### Conformance cases

- semantics: `text-area-valid`, `keyboard-valid`, `numeric-keypad-valid`, `keypad-keys-members`,
  `unknown-keypad-keys`, `mask-members`, `keyboard-target-wrong-kind`, `keyboard-layout-missing-locale`,
  `keyboard-escapes-charset`.
- BINDING: committed text refused above `max_length` or `max_lines`, or outside `charset`,
  without partial mutation.
- INTERACTION: a key press delivers one scalar to the target only; a `Masked` field's observable
  text is its mask, its bound value is the scalars.
- PRESENTATION: caret at start, middle and end; `Masked` and `Plain`.

---

## A2-DRAFT-B6 — Date and time entry (R9)

Needs F10's extended clock and date format sets; the calendar system and the first day of the week
are resolved per locale at build time, not authored.

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `DatePicker` | `source`, `requirement`, `min_date`, `max_date`, `format`, `color` | — |
| `TimePicker` | `source`, `requirement`, `format`, `color` | `step` |
| `Calendar` | `source`, `requirement`, `min_date`, `max_date`, `color` | — |

### Domains and named values

| Field | Domain |
|---|---|
| `min_date`, `max_date` | Date |
| `format` | a member of F10's date or clock format set, as `Clock.format` is today |
| `step` | Duration, at least one minute |

### Diagnostics

- **range-inconsistent** for `min_date` after `max_date`; `MEDUI-E033` for an invalid calendar date
  literal; `MEDUI-E034` for a `format` outside its set.

### Conformance cases

- semantics: one `*-valid` per component; `date-range-out-of-order`, `date-literal-invalid`
  (a 30 February), `unknown-date-format`.
- BINDING: a civil date or time outside the range, or not a valid date, is refused; time is
  injected, never read from a clock.
- INTERACTION: field-by-field stepping and its refusal at an end.
- PRESENTATION: a month view with the locale's first day, for each approved locale.

Open for review: whether calendar systems other than the proleptic Gregorian are in scope at all
(F10 names this an explicit scope decision).
