# A2-DRAFT-C: Display and data

Status: **Draft, not filed.** Six family records for workstream C of MduX epic
[#388](https://github.com/ambroise-leclerc/MduX/issues/388), drafted under
[#395](https://github.com/ambroise-leclerc/MduX/issues/395). Each is filed as its own MedUI decision
record in the release the [sequencing table](README.md#sequencing-table) names, and inherits the
[common conventions](README.md#conventions-every-family-record-inherits). A field table lists only
the fields beyond `id`, `width`, `height` and `position`. Component names are proposals, not
existing APIs.

Components here display; none writes device state, so `requirement` is an optional field of every
one of them, listed in each table, and is required only where `@safety_critical` already requires it
(`MEDUI-E070`).

---

## A2-DRAFT-C1 — Text (R3)

Carried with F9's height and line-count budgets.

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Paragraph` | `text`, `color`, `max_lines`, `overflow` | `requirement` |
| `Divider` | `color` | `orientation`, `requirement` |

### Domains and named values

| Field | Domain |
|---|---|
| `text` | TextKey; line breaks are baked per locale, never computed on the device |
| `max_lines` | Number |
| `overflow` | closed set `overflow`: `Refuse`, `Ellipsis` — required, so the policy is always explicit |
| `orientation` | closed set `orientation`: `Vertical`, `Horizontal` — introduced here, reused by B1 and C3 |

### Diagnostics

- `MEDUI-E050` extended to height and line count: a locale whose baked lines exceed `max_lines`
  or the box height fails the build under `Refuse`.
- A new **truncation-on-safety-critical-text** diagnostic (safety capability): `overflow: Ellipsis`
  on a `@safety_critical` node is refused, because a safety-critical text is never truncated.

### Conformance cases

- semantics and layout: `paragraph-valid`, `divider-valid`, `overflow-members`, `unknown-overflow`,
  `orientation-members`, `unknown-orientation`,
  `paragraph-lines-exceeded` (`MEDUI-E050`); safety: `ellipsis-on-safety-critical`.
- PRESENTATION: one line rectangle per baked line, per approved locale.

Styled spans within one run are left to F9's record: they need a span model in the text package
before they can be a field.

---

## A2-DRAFT-C2 — Iconography (R4)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Icon` | `icon`, `color` | `requirement` |

### Domains and named values

| Field | Domain |
|---|---|
| `icon` | IconRef, resolved against a baked symbol package; the package records per symbol whether it is directional, which F5 reads |

### Diagnostics

`MEDUI-E035` for an unknown symbol.

### Conformance cases

`icon-valid`, `unknown-icon`; PRESENTATION: the symbol's rectangle within the node. An icon carries
no state, so colour-only distinction (G2) cannot arise inside it; it can arise between icons, which
G2's diagnostic covers.

---

## A2-DRAFT-C3 — Scalar indicators (R5)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `ProgressBar` | `source`, `min`, `max`, `color` | `orientation`, `requirement` |
| `Bar` | `source`, `min`, `max`, `color` | `orientation`, `zones`, `requirement` |
| `ArcGauge` | `source`, `min`, `max`, `start_angle`, `sweep_angle`, `color` | `zones`, `requirement` |
| `Scale` | `min`, `max`, `major_step`, `minor_step`, `shape`, `labels`, `color` | `zones`, `requirement` |
| `ActivityIndicator` | `color` | `requirement` |

### Domains and named values

| Field | Domain |
|---|---|
| `min`, `max`, `major_step`, `minor_step` | Integer or Decimal, as in B2 |
| `start_angle`, `sweep_angle` | Integer degrees; `sweep_angle` in `(0, 360]` |
| `zones` | a non-empty list of `zone(LOW, HIGH, Theme.Colors.<Token>)` — a new `ZoneList` domain |
| `shape` | closed set `scale_shape`: `Linear`, `Radial` |
| `labels` | closed set `scale_labels`: `None`, `Major` |

`ActivityIndicator` is animated under R8's fixed-step model; until R8 it is a static face, and the
record says so rather than drawing an unbounded animation.

### Diagnostics

- **range-inconsistent** for the range, the steps, a `sweep_angle` outside its interval, or a zone
  outside `[min, max]`; a new **overlapping-zones** diagnostic for zones that intersect (half-open
  intervals).
- **declared-bound-exceeds-limit** for a tick count above the implementation's limit.

### Conformance cases

- semantics: one `*-valid` per component; `scale-shape-members`, `scale-labels-members` and their
  `unknown-*`; `zone-outside-range`; `zones-overlap`; `arc-sweep-out-of-interval`.
- BINDING: a value outside `[min, max]` is refused for `ProgressBar`, `Bar` and `ArcGauge` — a
  quantity shown against a declared range is not a continuous sample against a display range, so
  AC-05's saturation convention does not apply; non-finite is refused.
- PRESENTATION: fill rectangle at `min`, mid and `max`; one rectangle per zone band.

---

## A2-DRAFT-C4 — Charts (R6)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `LineChart` | `source`, `series`, `max_points`, `x_min`, `x_max`, `y_min`, `y_max`, `colors` | `grid`, `requirement` |
| `BarChart` | `source`, `categories`, `series`, `y_min`, `y_max`, `colors` | `grid`, `requirement` |
| `ScatterChart` | `source`, `max_points`, `x_min`, `x_max`, `y_min`, `y_max`, `color` | `grid`, `requirement` |

### Domains and named values

| Field | Domain |
|---|---|
| `series`, `max_points` | Number |
| `categories` | TextKeyList |
| `x_min` … `y_max` | Integer or Decimal |
| `colors` | ColorTokenList, one per series |
| `grid` | closed set `grid`: `None`, `Major`, `MajorMinor` |

Axes, tick positions and axis labels are measured at build time; the device receives points only.

### Diagnostics

**list-length-mismatch** for `colors` against `series`; **range-inconsistent** for an axis range;
**declared-bound-exceeds-limit** for `max_points` or `series`; `MEDUI-E034` for `grid`.

### Conformance cases

- semantics: one `*-valid` per component; `chart-colors-length`; `chart-axis-range`;
  `chart-points-above-limit`; `grid-members`, `unknown-grid`.
- BINDING: a point count above `max_points` or a series index outside `series` is refused; a
  finite sample beyond the y-range is saturated at the rail under AC-05, a non-finite one refused.
- PRESENTATION: plot-area rectangle, one rectangle per bar, gridline positions.

---

## A2-DRAFT-C5 — Tabular and list data (R6)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Table` | `source`, `columns`, `column_kinds`, `max_rows`, `rows_per_page`, `color` | `requirement` |
| `List` | `source`, `item_kind`, `max_rows`, `rows_per_page`, `color` | `requirement` |

### Domains and named values

| Field | Domain |
|---|---|
| `columns` | TextKeyList — the column headers |
| `column_kinds`, `item_kind` | closed set `cell_kind`: `Text` (a key from a closed list), `Numeric` (a build-measured template), `State` (an index into a closed list) |
| `max_rows`, `rows_per_page` | Number |

### Diagnostics

**list-length-mismatch** for `column_kinds` against `columns`; **range-inconsistent** for
`rows_per_page` above `max_rows`; **declared-bound-exceeds-limit** for `max_rows`.

### Conformance cases

- semantics: `table-valid`, `list-valid`, `cell-kind-members`, `unknown-cell-kind`,
  `table-kinds-length`, `rows-per-page-above-max`.
- BINDING: a row count above `max_rows` is refused; each cell carries an R2 data-quality member.
- INTERACTION: paging forward and back, and its refusal at either end.
- PRESENTATION: first and last page; a cell in each data-quality state.

Open for review: whether a `Text` cell may carry dynamic text from a charset (as `TextInput` does)
or only keys; the draft admits only keys.

---

## A2-DRAFT-C6 — Machine-readable marks (R6)

Static payloads only. A bounded on-device encoder for dynamic payloads is a separate decision and is
not proposed here.

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `QrCode` | `payload`, `error_correction` | `requirement` |
| `Barcode` | `payload`, `symbology` | `requirement` |

### Domains and named values

| Field | Domain |
|---|---|
| `payload` | String, encoded by the baker; the module grid is committed |
| `error_correction` | closed set `qr_error_correction`: `L`, `M`, `Q`, `H` |
| `symbology` | closed set `symbology`: `Code128`, `GS1_128` |

### Diagnostics

A new **payload-not-encodable** diagnostic for a payload the symbology cannot carry, or one whose
module grid does not fit the node at one device pixel per module.

### Conformance cases

`qr-valid`, `barcode-valid`, the two member sets and their `unknown-*`, `payload-not-encodable`,
`payload-does-not-fit`; PRESENTATION: the quiet zone and the module grid's rectangle.
