# ADR-029: Draw primitives by tessellation, with gradients and shadows left out

## Status
**Accepted**, 2026-11-30, by maintainer approval of PR #405. Epic #388 child A3, issue #397.

## Context

Before #397, `mdux.draw` recorded axis-aligned rectangles in three fragment modes (`Solid`,
`CoverageR8`, `SampledRgba`) and, since #257, one untextured quad for a stroke segment. Every
component face was therefore a filled rectangle — `Screen.cppm` says so for `Button` — and a
`Switch`, `Slider`, `ArcGauge`, `Dialog` or `AlarmBanner` could not be drawn honestly. Epic #388
asks for rounded rectangles, strokes and borders, lines, arcs and rings, a scissor clip and constant
opacity, each with a worst-case cost the AC-03 cost model of
[ADR-026](ADR-026-component-admission-criteria.md) can sum, recorded without allocating into the
caller-sized buffers a `DrawList` already uses.

The issue leaves one choice open and asks for it to be argued: analytic coverage in the baked UI
shader, or tessellation into the geometry the shader already draws. It also asks for an explicit
decision on gradients and shadows rather than a default.

Three facts about the existing pipeline bound the answer:

- **The vertex is fixed at 24 bytes** (`UiVertex`, pinned by `static_assert`s against
  `recipes/shader/mdux-ui/ui.vert`). An analytic rounded rectangle or ring needs its half-extent,
  radius and band width at every fragment; none fits beside position, uv, colour and mode without
  widening the vertex, which changes the renderer's input layout, every recorded frame's bytes and
  every screen artifact that pins them.
- **Pixels are compared exactly.** The pixel tests (#126) and rendered-truth verification
  ([ADR-014](ADR-014-rendered-truth-verification.md)) compare frames byte for byte under lavapipe.
  Rasterising a triangle with fixed vertices is specified by Vulkan's coverage and tie-breaking rules,
  so its pixels are a function of the vertices. A coverage ramp computed from screen-space derivatives
  (`fwidth`) is not: its precision is implementation-defined, so its edge pixels may differ between
  lavapipe and a device GPU, and between two drivers.
- **Blending is on** (`SRC_ALPHA, ONE_MINUS_SRC_ALPHA`), so any pixel two triangles of one
  translucent primitive both cover is blended twice.

## Medical Device Considerations

- **`IEC 62304:2006 §5.3 Software architectural design`.** The primitives are governed code in
  `MduXCore` (`mdux.draw`), std-only, `noexcept`, all-or-nothing per primitive. Nothing crosses the
  trust-zone boundary of [ADR-004](ADR-004-trust-zones-in-cpp.md): the adapter and the baked shader
  are unchanged.
- **`IEC 62304:2006 §7.1 Analysis of software contributing to hazardous situations`.** Every
  displayed value is drawn through this path, so a primitive that silently draws the wrong shape,
  in the wrong place or not at all contributes to a hazardous situation. Decision 7 records the
  failure modes this change introduces and the control each already has.
- **`IEC 62366-1:2015 §5.3 Identify known or foreseeable hazards and hazardous situations`.** Two
  choices here bear on legibility: curves are aliased (decision 1), and gradients and shadows are not
  offered (decision 5). Both are recorded so that a component's usability evaluation reads them as
  decisions, not as omissions.
- **`ISO 14971:2019 §5.4 Identification of hazards and hazardous situations`.** Decision 7's
  failure modes are registered prospectively, and the risk management file points at them.

No certification claim follows from this decision or from the tests that implement it.

## Decision

### D1 — Tessellation into the existing `Solid` mode; the shader does not change

Every new primitive is triangles recorded in `DrawMode::Solid`. The vertex layout, the fragment
modes and the baked shader package under `generated/shader/mdux-ui/` are unchanged, so the
committed artifact keeps its digest and stays byte-verified by the `evidence` label on every leg
exactly as before: each evidence leg bakes the UI shader package in the build tree and
byte-compares the result with the committed artifact, and it still matches because nothing it bakes
changed. The committed artifact is therefore not regenerated. That is a deviation from #397's
re-bake acceptance criterion, stated in PR #405 and accepted by the maintainer with this ADR.

Curves are **aliased**: a pixel is the primitive's colour when its centre is inside the
tessellated polygon, and untouched otherwise. That is the pixel-stability argument: the drawn set
is a function of the vertices and of Vulkan's rasterisation rules alone, so a pixel test can state it
exactly (decision 6) and rendered-truth verification keeps comparing bytes. Antialiasing, if a later
child needs it, is an additive fragment mode with its own stability argument; it is not taken here,
and no primitive's contract depends on it.

### D2 — Vertices are the same bits on every toolchain

Curved primitives need sines and cosines, and a libm's last bit differs between glibc, the MSVC CRT
and Apple's libm. A vertex that moves by one ulp can move an edge pixel, so `mdux.draw` computes its
own: exact reduction to a quadrant (`fmod`, then subtracting an exact multiple of 90°), then Taylor
polynomials to the 1/17! term evaluated in a fixed order in double precision. `MduXCore` is already
built with FP contraction off (`mdux_enforce_fp_determinism`, [ADR-008](ADR-008-zero-soup-ml-inference.md)
decision 3), so no compiler may fuse a step into an FMA. The cardinal angles are exact, which keeps
a rounded rectangle's straight edges on its integer rectangle.

The claim is tested rather than asserted: `draw-tessellation-bits` (label `determinism`) pins the
digest of the vertex bytes of one of each curved primitive at awkward angles and sizes, and fails
on the leg that produces a different bit.

### D3 — Fixed segment counts, so each primitive has one worst-case cost

| Primitive | Call | Tessellation | Worst case (vertices / indices / commands) |
|---|---|---|---|
| Line | `addLine(from, to, width, colour)` | one quad, butt ends | `quadCost` = 4 / 6 / 1 |
| Rounded rectangle | `addRoundedRect(rect, radius, colour)` | fan from the centre, 8 chords per corner | `roundedRectCost` = 37 / 108 / 1 |
| Border / stroke | `addBorder(rect, radius, thickness, colour)` | strip between two concentric outlines | `borderCost` = 72 / 216 / 1 |
| Arc | `addArc(centre, outerRadius, thickness, startDegrees, sweepDegrees, colour)` | strip, `ceil(abs(sweep) / 360 × 64)` chords | `arcCost` = 130 / 384 / 1 |
| Ring / disc | `addRing(centre, outerRadius, thickness, colour)` | closed strip, 64 chords | ≤ `arcCost` (128 / 384 / 1) |
| Clip | `clipTo(rect)`, `setClip(rect)` | none | 0 / 0 / 0 — the next primitive pays its command |
| Opacity | `setOpacity(alpha)` | none | 0 / 0 / 0 |

These are `constexpr PrimitiveCost` values exported by `mdux.draw` — **this is where H2's cost
model reads them**, from the governed module the runtime also uses, so the compiler and the device
read one number rather than a document and a copy. Each primitive's unit test records it at its
worst case into storage sized to exactly its declared cost and proves it fills that storage to the
last slot; `PrimitiveCost` adds, so a face is priced as the sum of its primitives.

The chord error is `r × (1 − cos(θ/2))` for a segment spanning `θ`. A corner's segment spans π/16,
giving `r × (1 − cos(π/32))`, under 0.12 px for a radius up to 24 px. An arc's segment spans π/32,
giving `r × (1 − cos(π/64))`, under 0.25 px for a radius up to 200 px. A radius-dependent segment count would draw large curves
more smoothly at the price of a cost that depends on a field's value; the fixed count keeps the cost
a function of the primitive's kind alone, which is what AC-03 asks.

The start angle is reduced modulo 360° before the sweep is divided, so a start of `1e20` still
draws a band rather than collapsing every segment onto one angle. An arc's ends lie exactly on the requested angles — its sweep is divided evenly, not rounded to a
table — so an arc gauge's value is drawn where the value is. A ring closes on its own first pair of
vertices rather than recomputing them at 360°, so its seam shares bit-identical vertices and no
pixel is covered twice or missed.

### D4 — Refuse rather than clamp; clip by intersection; opacity per primitive

- A primitive whose parameters describe no area — a zero-length line, a radius above half the
  shorter side, a band thicker than its radius, a sweep beyond a full turn, a non-finite value, a
  coordinate a float cannot hold, or vertices that collapse to no area once converted to float (a
  1 px line at y = 1e8, where float's spacing is 8 px) — is refused (`DegenerateShape`, or `DegenerateRect` for a rectangle
  with no area) and records nothing. A clamped radius would be a different shape from the one the
  caller declared ([ADR-026](ADR-026-component-admission-criteria.md) AC-04).
- `clipTo()` narrows the clip in force to its intersection with a child's, so nested content can
  never draw outside its parent. An intersection that is empty is refused as `EmptyClip`, leaving the
  clip in force: the empty `Rect` already means "no clip", and recording it would draw the content
  everywhere instead of nowhere. A clip with a negative origin is refused for the same reason the
  scissor it becomes cannot have one, and so is a clip whose far edge passes `INT32_MAX`. `setClip()`
  is unchanged and still replaces the clip.
- `setOpacity()` scales the alpha of every subsequent primitive's colour by `applyOpacity()`, in
  integers on the CPU — exact at 255 and at 0, so the byte in the vertex is the byte a test predicts.
  It is constant per primitive, not a group opacity: overlapping translucent primitives blend with
  each other. Every tessellation is non-overlapping, so a translucent primitive blends each pixel once.
  `reset()` restores 255 and `rollback()` restores the opacity the marker saw.

### D5 — Gradients and shadows are out

Neither is offered, and the decision is recorded rather than left to a default:

- **Gradients.** Per-vertex colour interpolation would make one primitive's colour vary across
  its area, so the contrast between a value and its background would depend on where the value sits.
  Contrast is a legibility property a component's usability evaluation states per token pair; a
  gradient turns it into a range nobody evaluated. It would also make an exact pixel expectation
  depend on the interpolator's rounding.
- **Shadows.** A soft shadow is a blur — a second pass, or an analytic falloff in the shader — and
  either one brings the stability problem D1 avoids. Depth and grouping are conveyed by borders,
  fills and spacing, which the primitives above draw.

Reopening either needs a new decision that answers both points for the component that wants it.

### D6 — Pixel tests state the ideal shape, not a golden image

A curve's expectation in `tests/render/PrimitivePixelTests.cpp` is the ideal shape's signed
distance at each pixel centre: at least half a pixel inside is the fill colour exactly, at least half
a pixel outside is the background exactly, and the half-pixel band between may be either — and
nothing else. Chord error and lavapipe's 1/256 px snapping are both far below half a pixel, so the
band is the only freedom; along an integer straight edge it is empty and the comparison is exact. A
translucent case catches a double blend as a colour the classification refuses, and a sensitivity
case proves a wrong radius fails.

### D7 — Failure modes registered prospectively

| ID | Failure mode | Possible consequence | Control | Status |
|---|---|---|---|---|
| HAZ-DRAW-001 | A nested clip that leaves nothing visible is recorded as "no clip" | Content meant to be hidden is drawn over the whole surface, obscuring a value | `clipTo()` refuses `EmptyClip` and keeps the clip in force | Implemented, `draw-clip-to-empty` |
| HAZ-DRAW-002 | An impossible radius, thickness or sweep is clamped into a different shape | A control or indicator is drawn with a shape the author did not declare | Refused as `DegenerateShape` / `DegenerateRect`, nothing recorded | Implemented, the `*-refusals` scenarios |
| HAZ-DRAW-003 | Tessellated vertices differ between toolchains | The verified frame and the deployed frame differ at edge pixels | Own trigonometry, FP contraction off (D2) | Implemented, `draw-tessellation-bits` on every leg |
| HAZ-DRAW-004 | Triangles of one translucent primitive overlap | A face shows darker seams, read as a state or a boundary | Non-overlapping fans and strips; closed ring shares its seam vertices | Implemented, the translucent pixel tests |
| HAZ-DRAW-005 | An aliased thin curve or diagonal is hard to read at small sizes | An arc gauge's value or a ring indicator is misread | None in this change: a component states its minimum stroke in its own evaluation, and antialiasing is an additive mode if one needs it (D1) | Open, per component |

They are **not** `Hazard` records in a `ComplianceProgram` and carry no severity, probability or
acceptability; a manufacturer integrating MduX assesses them in its own device context.

## Alternatives Considered

- **Analytic coverage in the shader** (signed-distance rounded boxes and rings, antialiased with
  `fwidth`). Smoother edges, fewer vertices per curve. Rejected for this change: it needs per-fragment
  shape parameters the 24-byte vertex cannot carry, so it widens the vertex and changes every recorded
  frame; and derivative-based coverage makes edge pixels implementation-defined, which turns exact
  pixel comparison into a tolerance.
- **A precomputed angle table instead of a polynomial.** Deterministic for multiples of the table's
  step, but an arc's end would then snap to the nearest step (5.6° at 64 per turn), which is the
  wrong place for a gauge's value. Rejected.
- **A radius-dependent segment count.** Smoother large curves, but the cost becomes a function of a
  field's value rather than of the primitive. Rejected for D3's reason; a larger fixed count is a
  one-constant change if a component needs it.
- **Clamping out-of-range radii and thicknesses.** Convenient for authors, and silently draws a
  shape nobody declared. Rejected (D4).
- **Group opacity** (render a subtree offscreen, composite once). Needs an intermediate target and a
  second pass. Out of scope; per-primitive opacity is what a disabled or dimmed face needs.

## Consequences

### Positive
- Every primitive A3 names exists, with a worst-case cost the cost model reads from code.
- No shader, vertex-layout or committed-artifact change; existing frames and screen artifacts are
  byte-identical.
- Pixel expectations stay readable code, and stay exact wherever the geometry is axis-aligned.

### Negative
- Curves are aliased.
- A ring costs 128 vertices, a rounded rectangle 37, where an analytic shader would need 4.

### Risks
- A component may need antialiasing to be legible (HAZ-DRAW-005); that is a new fragment mode and
  its own stability argument, decided when the component asks.

## Implementation Notes

- `include/mdux/draw/Draw.cppm`, `src/draw/Draw.cpp`: the primitives, `PrimitiveCost` and the cost
  constants, `applyOpacity()`, `clipTo()`, `setOpacity()`; `DrawError` gains `DegenerateShape` and
  `EmptyClip`.
- Tests: `tests/draw/PrimitiveTests.cpp` (`draw_spec`), `tests/draw/NoHeapTests.cpp`
  (`draw_noheap_spec`, label `noheap`), `draw.noheap.symbolScan` over MduXCore's `/draw/` objects,
  and `tests/render/PrimitivePixelTests.cpp` (`offscreen_tests`, label `pixel`).
- `software_development_file/regulatory/ISO_14971/Risk_Management_File.md` points at D7.

## References
- Epic #388, child A3 (#397); H2 (the cost model) reads D3.
- [ADR-004](ADR-004-trust-zones-in-cpp.md), [ADR-008](ADR-008-zero-soup-ml-inference.md),
  [ADR-014](ADR-014-rendered-truth-verification.md), [ADR-026](ADR-026-component-admission-criteria.md).

## Approval
- **Decision Date**: 2026-11-30
- **Approved By**: Ambroise Leclerc, maintainer, by approving PR #405, which carries this ADR and
  the implementation of #397
- **Review Date**: when a component first needs antialiasing, a gradient or a shadow
