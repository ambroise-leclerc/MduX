# A2-DRAFT-D: Containers and navigation

Status: **Draft, not filed.** Five family records for workstream D of MduX epic
[#388](https://github.com/ambroise-leclerc/MduX/issues/388), drafted under
[#395](https://github.com/ambroise-leclerc/MduX/issues/395). Each is filed as its own MedUI decision
record in the release the [sequencing table](README.md#sequencing-table) names, and inherits the
[common conventions](README.md#conventions-every-family-record-inherits). A field table lists only
the fields beyond `id`, `width`, `height` and `position`. Component names are proposals, not
existing APIs.

Every container here depends on R3's nested containers and overlay layer, and most on R7's screens,
navigation graph and modal layers. A container that survives into the compiled screen — because it
clips, pages, takes focus or is switched at run time — has a compiled form of its own; it is not a
construct the compiler resolves away, as `Row` is.

---

## A2-DRAFT-D1 — Grouping (R7)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Panel` | `background` | `title`, `border` |
| `Tabs` | `tabs`, `source` | `requirement` |
| `Pager` | `pages`, `source` | `requirement` |

`Tabs` and `Pager` hold one child container per tab or page, in source order.

### Domains and named values

| Field | Domain |
|---|---|
| `background` | ColorToken |
| `title` | TextKey |
| `border` | an R2 stroke-width token |
| `tabs` | TextKeyList, one per child |
| `pages` | Number, equal to the child count |

### Diagnostics

**list-length-mismatch** for `tabs` or `pages` against the child count.

### Conformance cases

- semantics: one `*-valid` per component; `tabs-children-count`, `pager-children-count`.
- BINDING: the selected tab or page index, refused outside the child count.
- INTERACTION: a tab press selects only that tab; paging refuses at either end.
- PRESENTATION: the face and title rectangle of `Panel`; each tab selected in turn.

**Naming, open for review.** At the pin, `Panel` already names the node the compiler synthesises for
a `Row` background (`docs/parity/behavior-matrix.md`). Admitting an authored `Panel` would give one
name two origins. The draft keeps the epic's name so the collision is visible; filing should either
rename the authored component (`Card` is the epic's alternative) or rename the synthetic node.

---

## A2-DRAFT-D2 — Dialogs (R8)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Dialog` | `title`, `buttons`, `source`, `requirement` | — |
| `MessageBox` | `title`, `text`, `buttons`, `source` | `requirement` |

A dialog is placed in R7's modal layer. It holds child content (`Dialog`) or a single text
(`MessageBox`).

### Domains and named values

| Field | Domain |
|---|---|
| `buttons` | closed set `dialog_buttons`: `Ok`, `OkCancel`, `YesNo`, `ConfirmCancel` — the result reaches `source` as the member's button name, never as a callable |
| `title`, `text` | TextKey |

### Diagnostics

A new **modal-occludes-reserved-region** diagnostic (safety capability): a modal layer whose area
intersects a region the screen reserves for alarm presentation (E1) or the patient banner (E11) is
refused. Modality is defined by R7: input outside an open modal layer reaches nothing beneath it.

### Conformance cases

- semantics: `dialog-valid`, `message-box-valid`, `dialog-buttons-members`, `unknown-dialog-buttons`;
  safety: `dialog-over-alarm-region`.
- INTERACTION: while open, a press outside the dialog activates nothing; each button resolves to its
  member; cancel on focus loss.
- PRESENTATION: open and closed; the region beneath stays drawn.

---

## A2-DRAFT-D3 — Menus and drawers (R7)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Menu` | `items`, `targets` | — |
| `Drawer` | `edge`, `source` | — |

### Domains and named values

| Field | Domain |
|---|---|
| `items` | TextKeyList |
| `targets` | ScreenRefList, one per item; every target is an edge of R7's compiled navigation graph |
| `edge` | closed set `edge`: `Start`, `End` (logical edges, mirrored by F5) |

A hierarchical menu is a `Menu` whose targets are screens holding further menus; there is no
recursion in one screen.

### Diagnostics

**list-length-mismatch** for `targets` against `items`; a new **navigation-target-not-in-graph**
diagnostic for a target the compiled graph does not contain.

### Conformance cases

`menu-valid`, `drawer-valid`, `edge-members`, `unknown-edge`, `menu-targets-length`,
`menu-target-not-in-graph`; INTERACTION: an item press resolves to its target screen; a drawer opens
and closes on its bound state.

---

## A2-DRAFT-D4 — Guided flows (R8)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Wizard` | `steps`, `source`, `requirement` | — |
| `Checklist` | `items`, `source`, `requirement` | — |

### Domains and named values

| Field | Domain |
|---|---|
| `steps`, `items` | TextKeyList |

### Diagnostics

**duplicate-list-member** for a repeated key.

### Conformance cases

- semantics: `wizard-valid`, `checklist-valid`, `steps-duplicate-key`.
- BINDING: the current step, refused outside the list; checklist state as one boolean per item.
- INTERACTION: forward only from a completed step; back is always permitted; a step cannot be
  skipped by input.
- PRESENTATION: each step current in turn; each item checked and unchecked.

---

## A2-DRAFT-D5 — Transient notices (R8)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Toast` | `messages`, `source`, `queue`, `duration` | — |

### Domains and named values

| Field | Domain |
|---|---|
| `messages` | TextKeyList — the closed set of notices, selected by index |
| `queue` | Number — the bounded queue length |
| `duration` | Duration |

### Diagnostics

A new **notice-carries-safety-information** diagnostic (safety capability): a `Toast` that is
`@safety_critical` or carries a `requirement:` is refused. A transient notice may carry
non-safety information only; safety information belongs to E1.

### Conformance cases

- semantics: `toast-valid`; safety: `toast-safety-critical`, `toast-with-requirement`.
- BINDING: an index outside `messages` is refused; a full queue drops the newest notice and counts
  it, as MEDUI-DEC-008's event batch does.
- PRESENTATION: shown and expired, under injected time.
