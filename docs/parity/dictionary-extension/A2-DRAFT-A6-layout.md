# A2-DRAFT-A6: Layout — nested containers, grid, overlay, logical edges

Status: **Draft, not filed.** One family record for child A6
([#400](https://github.com/ambroise-leclerc/MduX/issues/400)) of MduX epic
[#388](https://github.com/ambroise-leclerc/MduX/issues/388), under the conventions of the
[dictionary-extension README](README.md#conventions-every-family-record-inherits). It is a proposal
to [Compliatory/MedUI](https://github.com/Compliatory/MedUI), carried by release R3 in the
[sequencing table](README.md#sequencing-table). None of it is an accepted MedUI decision, and
nothing here is a conformance claim: MduX implements it as a **local extension**
([ADR-027](../../adr/ADR-027-dictionary-extension-and-local-extensions.md) D3) until a pinned
release defines it.

The compiler solves all of it at build time to absolute rectangles with integer arithmetic
([ADR-011](../../adr/ADR-011-deterministic-medui-compile-boundary.md)). No container node reaches
the compiled screen: a container resolves into its children's rectangles and, with a `background`,
one synthetic `Panel` named `<id>-background`. The governed runtime is unchanged.

---

## A2-DRAFT-A6 — Containers (R3)

### Grammar

| Component | Required fields | Optional fields |
|---|---|---|
| `Column` | `id`, `width`, `height` | `spacing`, `background`, `align`, `distribute`, `requirement` |
| `Grid` | `id`, `width`, `height`, `columns` | `spacing`, `background`, `align`, `requirement` |
| `Overlay` | `id`, `width`, `height` | `background`, `align`, `valign`, `requirement` |

A container has no `position`: it is always in flow, so `MEDUI-E054` cannot apply to it. Its
children may be positioned, in absolute surface coordinates inside the container, exactly as a
`Row`'s may.

- **`Column`** stacks its children top to bottom. `Fill` heights share the remaining space equally.
- **`Grid`** places its children, in source order, into `columns` equal cells filled row by row. The
  row count is the child count divided by `columns`, rounded up.
- **`Overlay`** places every child over the same box. Children overlap by design; that is the one
  place the compiler does not report overlap.
- **Nesting.** Any container holds children, including containers, to a depth of four containers.
  `Row` is unchanged: a `Row` anywhere under a `Row` is still `MEDUI-E015`, so a `Row` may hold a
  `Column` and a `Column` may hold a `Row`, but a `Row` under a `Column` under a `Row` is refused.
  Whether the contract keeps that rule once it defines nesting is for review; this record does not
  retire `MEDUI-E015`.

### Domains and named values

| Field | Domain | Members |
|---|---|---|
| `align` | AlignName | `Start`, `Center`, `End` |
| `distribute` | DistributeName | `Start`, `Center`, `End`, `SpaceBetween` |
| `valign` | VerticalAlignName | `Top`, `Center`, `Bottom` |
| `columns` | Number | a positive integer |
| `spacing` | Size | non-negative pixels, as for `Row` |
| `background` | ColorToken | as for `Row` |
| `requirement` | String | as for any component that carries one |

`Start` and `End` are the logical leading and trailing edges. They never mean left and right, so
the layout of a right-to-left locale (F5) mirrors without re-authoring a screen.
`distribute` places a `Column`'s free space, which exists only when no child is `Fill`; an
indivisible integer remainder stays at the end.

### Diagnostics

No new code. Overflow, an unsatisfiable constraint and a `Fill` with no room are `MEDUI-E051`; a
positioned child with `Fill` is `MEDUI-E054`; an unknown member of a closed set is `MEDUI-E034`;
overlap outside an `Overlay` is `MEDUI-E051`. A container nested deeper than four is reported as
`MEDUI-E010`, the parser's "cannot appear here", because the contract has no code for a depth bound.
Filing should ask whether it wants one.

### Safety annotation

A `Column`, `Grid` or `Overlay` may carry `@safety_critical`. The node a golden names is its
background, `<id>-background`, so an annotated container without a `background` is refused with
`MEDUI-E012`: it would select no node. `Row` stays unannotatable, as at the pin.

### Conformance cases

- semantics: one `*-valid` per container; `unknown-align`, `unknown-distribute`, `unknown-valign`
  rejections with `MEDUI-E034`; `grid-columns-zero`.
- layout: nested containers resolve to the same rectangles on every toolchain; `Grid` cells, `align`
  at `Start`, `Center` and `End`, `distribute` at each member, an `Overlay` with two children;
  `container-depth-five`; `row-under-column-under-row` is `MEDUI-E015`.
- safety: an annotated container with a background yields one golden; without one, `MEDUI-E012`.
