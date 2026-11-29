# MduX architecture

What is in the tree on `develop`, and what is not.

Every target, module and path named here exists. Where something is planned rather than built, it
says so and links the issue. If you find a statement here that the build contradicts, the statement
is the bug — this document is meant to be checkable against `CMakeLists.txt` and `ctest`, not taken
on trust.

**This document establishes no certification, validation, production readiness, or regulatory
compliance.** MduX is an experimental proof-of-concept. See
[`regulatory-compliance.md`](regulatory-compliance.md) for the scope limits the project claims.

For the pinned TrustSC comparison and accepted Phase 2 architectural direction, see the
[sibling behavior matrix](parity/behavior-matrix.md) and
[ADR-015](adr/ADR-015-versioned-sibling-observations.md). Its acceptance does not establish
implemented interaction/verification APIs or accepted shared-contract capabilities.

## Verified platforms

Windows and Linux use native Vulkan implementations. Apple Silicon macOS is also a verified target
through one pinned configuration: upstream Clang 23.1.6/libc++, CMake 4.3.6, Ninja, and LunarG
Vulkan SDK 1.4.363.1 with MoltenVK. The preset and toolchain file reject AppleClang, macOS GCC,
Intel Macs, and version drift. MoltenVK is an adapter over Metal, so this adds a distinct driver
path rather than claiming native-Vulkan equivalence; automatic CI must execute both pixel tests and
a three-frame presentation smoke test on that path.

## Trust zones

The organising idea, from [ADR-004](adr/ADR-004-trust-zones-in-cpp.md). Three zones, with the
boundary between them enforced at configure time rather than by review:

| Zone | Targets | May reach | Exceptions |
|---|---|---|---|
| **Governed** | `MduXCore`, `MduX_warnings` | `std` only | never throws ([ADR-005](adr/ADR-005-error-handling-and-exceptions-policy.md)) |
| **Adapter** | `MduX` | governed + Vulkan | throws where Vulkan makes it unavoidable |
| **Host tools** | `MduXToolsCommon`, `MduXShaderBakeLib`, `MduXMlBakeLib`, `MduXTextBakeLib`, `MduXMeduiLib`, `MduXScenarioLib`, `MduXVerifyUiLib` | anything | may throw freely; never linked into a device target |

`mdux_verify_trust_zones()` in [`cmake/MduXTrustZones.cmake`](../cmake/MduXTrustZones.cmake) walks
the full link graph of every declared-governed target at the end of configure and fails on a
forbidden dependency.

**What that guarantee is, precisely:** a governed target's link graph reaches no Vulkan or windowing
target, directly or transitively, and the check runs on every configure rather than at review time.
It is a *link-graph* property, checked mechanically.

**What it is not:** it is not `#![forbid(unsafe_code)]`. It does not prove the absence of undefined
behaviour, and no combination of C++ tooling here does. Governed modules are compiled without access
to platform, graphics or OS headers, are checked at the source level by
[`mdux-governed-lint`](../tools/governed-lint/) and at the object level by
`governed.noThrow.symbolScan`, are covered by determinism and no-heap tests, and are held to an
enforced warning set — that is the whole of the claim.

Two things that claim deliberately does not include. Governed code can still reach libstdc++'s
throwing helpers through ordinary `std::string` and `std::vector` use — 14 such references exist and
the scan prints them on every run rather than implying otherwise. And `MduXCore` cannot be built
with `-fno-exceptions`: `import std` and that flag are mutually exclusive on GCC, because the std
BMI records its dialect and CMake synthesises one shared std target. Both are recorded in
[ADR-005](adr/ADR-005-error-handling-and-exceptions-policy.md), "What is enforced".

## Modules

C++23 named modules throughout. Interfaces are declared in `FILE_SET CXX_MODULES`; implementations
are ordinary `PRIVATE` sources.

### Governed — `MduXCore`

| Module | Interface | Implementation |
|---|---|---|
| `mdux.core.units` | `include/mdux/core/Units.cppm` | header-only |
| `mdux.core.result` | `include/mdux/core/Result.cppm` | header-only |
| `mdux.evidence.digest` | `include/mdux/evidence/Digest.cppm` | `src/evidence/Digest.cpp` |
| `mdux.evidence.json` | `include/mdux/evidence/Json.cppm` | `src/evidence/Json.cpp` |
| `mdux.evidence.report` | `include/mdux/evidence/Report.cppm` | `src/evidence/Report.cpp` |
| `mdux.governance` | `include/mdux/governance/Governance.cppm` | `src/governance/{Governance,Justification,Program}.cpp` |
| `mdux.governance.compliance` | `include/mdux/governance/Compliance.cppm` | `src/governance/Compliance.cpp` |
| `mdux.shader.schema` | `include/mdux/shader/Schema.cppm` | `src/shader/Schema.cpp` |
| `mdux.image.schema` | `include/mdux/image/Schema.cppm` | `src/image/Schema.cpp` |
| `mdux.text.schema` | `include/mdux/text/Schema.cppm` | `src/text/Schema.cpp` |
| `mdux.font.schema` | `include/mdux/font/Schema.cppm` | `src/font/Schema.cpp` |
| `mdux.text.draw` | `include/mdux/text/Draw.cppm` | `src/text/Draw.cpp` |
| `mdux.draw` | `include/mdux/draw/Draw.cppm` | `src/draw/Draw.cpp` |
| `mdux.ml.schema` | `include/mdux/ml/Schema.cppm` | header-only |
| `mdux.ml.kernels` | `include/mdux/ml/Kernels.cppm` | `src/ml/Kernels.cpp` |
| `mdux.ml.runtime` | `include/mdux/ml/Runtime.cppm` | `src/ml/Runtime.cpp` |
| `mdux.medui.schema` | `include/mdux/medui/Schema.cppm` | header-only |
| `mdux.medui.input` | `include/mdux/medui/Input.cppm` | header-only |
| `mdux.medui.reading` | `include/mdux/medui/Reading.cppm` | `src/medui/Reading.cpp` |
| `mdux.medui.screen` | `include/mdux/medui/Screen.cppm` | `src/medui/Screen.cpp` |
| `mdux.medui.trace` | `include/mdux/medui/Trace.cppm` | `src/medui/Trace.cpp` |
| `mdux.medui.viewport` | `include/mdux/medui/Viewport.cppm` | `src/medui/Viewport.cpp` |
| `mdux.medui.scenario` | `include/mdux/medui/Scenario.cppm` | header-only |
| `mdux.verify` | `include/mdux/verify/Verify.cppm` | `src/verify/Verify.cpp` |

`mdux.core.result` is a naming alias over `std::expected`, not a reimplementation
([ADR-005](adr/ADR-005-error-handling-and-exceptions-policy.md)).

### Adapter — `MduX`

| Module | Interface | Implementation |
|---|---|---|
| `mdux` (facade) | `include/mdux/mdux.cppm` | `src/mdux.cpp` |
| `mdux.render.vulkan` | `include/mdux/render/VulkanRenderer.cppm` | `src/render/VulkanRenderer.cpp` |
| `mdux.render.offscreen` | `include/mdux/render/Offscreen.cppm` | `src/render/Offscreen.cpp` |
| `mdux.vulkansc.memory` | `include/mdux/vulkansc/MemoryPoolManager.cppm` | `src/vulkansc/MemoryPoolManager.cpp` |
| `mdux.vulkansc.objects` | `include/mdux/vulkansc/DeviceObjectManager.cppm` | `src/vulkansc/DeviceObjectManager.cpp` |

`MduX` PUBLIC-links `MduXCore`, so a consumer of `MduX::MduX` gets the governed modules
transitively.

The `mdux` facade is deliberately small: `Version`, `Compliance`, `VulkanSupport`,
`ComplianceMetadata`, and `initialize()` / `shutdown()`. `ComplianceMetadata` is a **metadata
record the caller fills in** — it describes what a manufacturer asserts about their own device. It
performs no checking and confers no compliance.

### Host tools

| Target | Sources | Produces |
|---|---|---|
| `MduXToolsCommon` | `tools/common/` | TOML subset reader, CLI parser, shared diagnostic envelope |
| `MduXShaderBakeLib` | `tools/shader/` | `mdux-shaderbake`, `mdux-shaderemit` |
| `MduXMlBakeLib` | `tools/ml/` | `mdux-mlbake`, `mdux-mlemit` |
| `MduXTextBakeLib` | `tools/text/` | `mdux-textbake`; also hosts `mdux.tools.truetype` (the host-only glyf parser with cmap/hmtx, #158 — since #318 it also flattens composite glyphs into flat contour lists, so accented Latin bakes as ordinary coverage per ADR-010 decision 5), `mdux.tools.atlaspacker` (the shelf packer, #160) and `mdux.text.raster` (the glyph rasteriser, #159) |
| `MduXImageBakeLib` | `tools/image/` | `mdux-imagebake`; its dependency-free QOI decoder is host-only and writes a committed straight-alpha RGBA8 sidecar (#256) |
| `MduXMeduiLib` | `tools/medui/` | the `.medui` compiler (#15); the shared `MEDUI-E` diagnostic registry (#191), parser (#192), component/theme/locale semantic analyzer (#193), integer-only bounded layout solver (#194), the text-budget check that measures resolved boxes against the widest approved translation (#195), and the golden references that say where safety-critical content must appear (#196), the canonical package with its two C++ emitters (#197), the compiler driver behind `mdux-meduic` (#198), the machine-readable contract `--grammar` and `--explain` publish (#263), and the canonical `.medui` source serializer `mdux.tools.medui.serialize` (#325, [ADR-023](adr/ADR-023-medui-host-editing-api-and-round-trip-source-contract.md)) that completes the host editing API's round-trip direction, and the versioned AST JSON document `mdux.tools.medui.document` (#327, [ADR-025](adr/ADR-025-medui-studio-editing-and-reviewable-change-proposals.md)) with comment-loss and safety-metadata change detection |
| `MduXPreviewLib` | `tools/preview/` | Optional `mdux-preview` authenticated loopback service: request-owned source compilation, explicit fixture bindings and production offscreen PNG previews ([ADR-024](adr/ADR-024-local-native-preview-service.md)); the embedded MedUI Studio editor, document routes and opt-in change proposals built with git plumbing in a service-owned repository, never merged ([ADR-025](adr/ADR-025-medui-studio-editing-and-reviewable-change-proposals.md)) |
| `MduXScenarioLib` | `tools/scenario/` | the interaction-scenario compiler (#319, ADR-020): the closed line-oriented `.scenario` parser with `SCN0NN` diagnostics, `mdux-scenariobake` (a `.scenario` → committed `generated/scenario/<id>/` bundle, byte-verified like a screen), and `mdux-scenarioemit` (that bundle → `constexpr` `mdux.medui.scenario` C++). Reads the committed screen `package.json` to resolve `pointer <node>` directives. Also hosts `mdux.tools.scenario.trace` (#320): the host-side `renderTraceText()` that turns a `ReplayReport` + `CompiledScenario` into a deterministic step-by-step expected/observed trace |
| `MduXVerifyUiLib` | `tools/verify/` | `mdux-verify-ui` (#253): committed-artifact loading, complete golden/text obligation planning, headless offscreen rendering once per locale, owning outcomes and distinct check-failed/run-impossible statuses. Exports `evaluateFrame()` (the per-scope golden/text check pass), `readGoldens()`, the `mdux.tools.verify.artifacts` module (shader/text/font/image loaders + digest helpers) and the shared `HeadlessDevice.hpp`, all reused unchanged by the scenario-capture verifier |
| `MduXVerifyScenarioLib` | `tools/verify-scenario/` | `mdux-verify-scenario` / `mdux-verify-scenario-bake` (#321, ADR-021): the dynamic rendered-evidence gate. Replays the committed `.scenario` through the assembled `updateMonitor()` loop (linking the examples-zone glue) per approved locale, renders every `capture` frame through the production offscreen adapter, and commits `scenario-verification.json` — one binding obligation per `Expect` step per locale, one rendered obligation per golden/text check per capture per locale (via `evaluateFrame()`, minus golden `ColorHash` on a node whose content the scenario drives, plus `mdux.verify::regionPainted()` on that node), one capture obligation per marker. The `CompiledScenario`, the screen and every package are read from `generated/` and used directly for the replay and render, so the digest recorded is of the bytes replayed; an internally inconsistent edit fails a binding obligation, and `evidence.scenario.<id>`'s byte comparison catches a same-id edit that stays consistent but never re-baked. Missing / duplicate / surplus outcomes fail the reconcile; per-backend capture digests stay diagnostic |

Host tools parse untrusted input, so they are deliberately outside the governed zone. They are
never linked into `MduXCore` or `MduX` and are absent from the install/export set.

`mdux.text.raster` was governed until [#116](https://github.com/ambroise-leclerc/MduX/issues/116).
It allocates, and `std::vector` reports failure by throwing, so its `noexcept` entry point has to
catch — which [ADR-005](adr/ADR-005-error-handling-and-exceptions-policy.md) forbids in governed
code. It runs once per glyph at build time and never on a device, which is what made the host-tools
zone the right home rather than a reason to rewrite it.

## The Vulkan boundary

`mdux::render::VulkanRenderContext` is **populated by the caller**: `VkDevice`, `VkPhysicalDevice`,
`VkRenderPass` and a `VkQueue` all come from the host application. Every member is initialised, so a
partially-filled context fails validation rather than faulting.

`mdux::render::UiRenderer` creates and owns its own resources from that context — shader modules,
descriptor set layout and pool, pipeline layout, pipeline, frame buffers, default atlas. It does
**not** create an instance, device or swapchain. Those are the application's.

**Windowing is not a library dependency.** GLFW is linked into `VulkanSCTriangleExample` and
`MedicalScreenMonitorExample` only, as one way an application might create a surface. The reusable
window + swapchain + native-event-translation shell those share is
`examples/support/GlfwPresentationAdapter.hpp` ([ADR-019](adr/ADR-019-windowed-presentation-and-input-adapter.md)),
which #318's `MedicalScreenMonitorExample` reuses unchanged; its only governed dependency is
`mdux::medui::SurfaceMapping`, the pure window→authored coordinate transform in `mdux.medui.input`.
`examples/support/MonitorApp.hpp` (#318) sits beside it and carries the application-update logic —
`updateMonitor()`, the deterministic clock, the demonstration state — with no windowing or Vulkan
dependency, so `monitor_loop_spec` unit-tests it linking `MduX::Core` alone. `MedicalUiExample` deliberately links
no windowing at all — building a frame needs neither a window nor a device, which is part of what
it demonstrates.

## Evidence pipeline

From [ADR-007](adr/ADR-007-evidence-pipeline-doctrine.md). A host tool bakes an artifact, the
artifact is committed, and CI re-derives it and asserts byte-identity:

```
recipes/<kind>/<id>.toml  ──[ mdux-<kind>bake ]──▶  generated/<kind>/<id>/
                                                      package.json
                                                      report.json
                                                      <payload>.bin
```

Each kind's **resolved** option set — every default expanded, which is what ADR-007 decision 4
requires `report.json` to record — is published as `docs/recipes/<kind>.schema.json` (#264). Those
schemas document what a report's `options` carries rather than the literal TOML, because a schema
describing only the recipe would document a different thing from what the report names.

They are checked rather than written and left: `tools/docs-lint/check_schema_type_drift.py` validates
every committed `generated/<kind>/<id>/report.json` against the schema for its kind, in both
directions — an option a baker records that the schema does not declare, and a property the schema
declares that no report carries, are both drift. Binding to the reports rather than to a C++ struct
is deliberate: a baker's options are a *projection* (`ShaderBake`'s `Recipe` holds `modules`, and
`toOptions()` flattens it into `moduleIds` and `moduleSources`), and the reports are byte-compared
against a fresh bake on four toolchains, so checking against them is checking against the bakers
exactly.

Eight artifacts are committed today:

| Artifact | Baker | Payload |
|---|---|---|
| `generated/shader/mdux-ui/` | `mdux-shaderbake` | `shaders.spv` |
| `generated/shader/triangle/` | `mdux-shaderbake` | `shaders.spv` |
| `generated/model/ecg-demo/` | `mdux-mlbake` | `weights.bin` |
| `generated/model/ecg-demo-alt/` | `mdux-mlbake` | `weights.bin` |
| `generated/font/dejavu-ui/` | `mdux-textbake` | `atlas.bin` |
| `generated/text/endoscope-monitor-en-us/` | `mdux-textbake` | `runs.bin` |
| `generated/text/endoscope-monitor-fr-fr/` | `mdux-textbake` | `runs.bin` |
| `generated/image/brand-mark/` | `mdux-imagebake` | `pixels.rgba` |
| `generated/screen/endoscope-monitor/` | `mdux-meduic`, then `mdux-verify-bake` | `package.json` + `goldens.json` + `verification.json` |
| `generated/scenario/endoscope-monitor-basics/` | `mdux-scenariobake`, then `mdux-verify-scenario-bake` | `scenario.json` + `scenario-verification.json` |

The screen is the one entry whose payload is not opaque bytes, and ADR-012 explains why: a screen
cannot bake vertices, because five of the eleven components in the dictionary — `NumericDisplay`,
`SignalTrace`, `StatusIndicator`, `Clock` and `TextInput` — draw from live data, and the *reading*
they show does not exist until the frame does. What `package.json` carries instead is layout: where each node is,
how much it may draw, and which validated token and key it draws with.

An `Image` joins that screen to one approved `mdux.image.schema` package by id, canonical-package
digest and intrinsic extent. The QOI decoder runs only in `mdux-imagebake`; neither compressed bytes
nor decoder code enter `MduXCore` or `MduX`. At startup the runtime authenticates the committed RGBA8
sidecar, and each frame records one full-sheet `SampledRgba` rectangle. The UI shader keeps coverage
and RGBA textures on distinct fixed descriptor bindings, so a frame can render text and an image
without changing its descriptor shape or allocating.

Two of those four have one part that *is* in the artifact, and since #255 the runtime paints it: a
`NumericDisplay` and a `SignalTrace` carry a single colour token over a single rectangle, which is
exactly the pair their golden entry pins. ADR-014 decision 5 is why that is read off the golden
sidecar rather than invented in the renderer, and why a `Clock` (no token) and a `StatusIndicator`
(one per state) are not in it. A `StatusIndicator` acquires one the moment a state is bound, which is
what #259 draws — the plural was the obstacle, not the absence.

Both now draw the live part as well. `mdux.medui.trace` expands a **caller-owned ring
buffer** into stroke quads — segments as quads with square joint caps rather than mitred joins, which
have no unbounded spike as an angle closes — and `SignalBinding` is what joins a stream name the
screen carries to the samples and the scale only the host knows. The samples never enter the
artifact and never could: what a sample of `ECG_LEAD_II` means in millivolts is a property of the
amplifier, not of the layout.

Three properties are worth naming because they are what makes that safe rather than merely working.
The expansion writes into the vertex budget the screen already declares, sized once and never grown.
A ring past `maxSamplesPerTrace` is **refused**, not truncated — a waveform silently showing a
different window is indistinguishable on a monitor from a correct reading of different data. And a
bound trace paints its field at reduced coverage under a full-tint stroke, which is the one
composition an additive draw list and a `ColorHash` golden both admit; an *unbound* trace is
unchanged, which is why the committed screen's pixel and `verify` legs are unchanged too — both
render it without signals.

`mdux.medui.viewport` (#322/#323/#324, [ADR-022](adr/ADR-022-streaming-viewport-data-and-composition-contract.md))
is the same idea generalised to two dimensions for `VulkanViewport`: a `WaterfallGrid` rings at *row*
granularity rather than `SampleRing`'s scalar one, because a waterfall's producer emits a whole row
at a time, and `waterfallCellRect()`/`waterfallCellColor()` compute where a cell lands and what it
paints — pure functions `validate()` calls to prove a frame *could* be recorded before
`recordWaterfall()` turns that into one `addSolidRect()` per cell, all-or-nothing, exactly as
`recordTrace()` expands a proven `SampleRing`. `VulkanViewport` has never carried a governed colour
token — `fieldColorToken()` has no case for it, and the compiler's own golden-reference pass already
lists it beside `Image` and `Clock` as declaring none — so this module keeps that exclusion rather
than reversing it: the two-colour ramp `WaterfallStyle` carries is caller-supplied and unverified,
exactly as `TraceStyle`'s numeric range already is, and an *unbound* `VulkanViewport` therefore draws
nothing at all rather than an opaque field — there is no token to reserve one in. `ViewportBinding`
is `SignalBinding`'s counterpart in `mdux.medui.screen`, proving the same two things for the same
reasons (every slot names a real stream, no two slots collide) and leaving what `validate()` cannot
prove until a node's actual rectangle is known - a grid's live shape, a style's range against that
rectangle - to `render()`'s own call into `recordWaterfall()` each frame. `#324` is the demonstrator
side of the same join: `examples/support/MonitorApp.hpp`'s `DemoState` gains a deterministic
synthetic waterfall grid, and `MonitorFrame.hpp` binds the committed `endoscope-monitor` screen's
`endoscope-view` node to it every frame, unconditionally, exactly as the ECG trace already is - which
is what reaches the window, `--headless-smoke` and the scenario replay through the one function all
four already shared. `tools/verify-scenario/ScenarioDriver.cpp`'s scene-driven-node list gained the
viewport too, so the dynamic evidence gate discharges a `RegionPainted` obligation for it - needing
no golden, since that check reads a node's own compiled bounds directly - and a
`tests/render/ScreenPixelTests.cpp` scenario predicts every cell from this module's own composition
functions and checks the real rendered bytes against that prediction across two different grids.

All five slot bindings — signal, viewport, reading, status and text input — keep a *view* of slots
the caller goes on owning, so `render()` runs each binding's `create()` checks again on every frame
before recording anything, and a slot's target is fixed for the life of its binding: the binding
keeps a digest of the names its slots carried at creation, in slot order, and a frame whose slots
name anything else is refused as `SlotRetargeted` rather than drawn with a value under the wrong
node (ADR-026, `AC-05`). Retargeting is done by making a new binding.

`mdux.medui.reading` (#258) does the same for a `NumericDisplay`'s digits and a `Clock`'s time, and
it needed an **amendment to ADR-010** to exist at all. That ADR's decision 4 forbade "on-device code
that advances a pen by a runtime-computed width", while its decision 3 permitted dynamic text — a
contradiction nobody had to resolve while no component drew a live value. The amendment resolves it
narrowly: a reading is drawn from a *pattern* (`HH:MM:SS`, `###.# mmHg`) whose literals, slot
positions and glyph count are build-time constants, whose worst-case ink envelope the compiler
measures against the node that will hold it, and whose pen arithmetic has one implementation the
host budget stage imports rather than copies. Only which digit stands in each slot varies.

What a `template:` renders as is a **product table**, supplied by the screen recipe rather than
resolved into the artifact — so the compiled screen still carries a validated name and the shared
contract's compiled-screen semantics are untouched. The obvious exposure of that split is closed the
way a `Label`'s is: the runtime measures what it actually drew against the node and refuses the frame
if it does not fit, so a device holding a table the compiler never saw cannot put digits over a
neighbour.

`mdux.medui.screen`'s `StatusBinding` (#259) is the third join, and the smallest: a slot names a node
and a **position in that node's own `states:` list**. The list is closed in the artifact — every key
validated against every approved locale, the widest of them measured against the node's box — so an
index outside it is refused at `create()` and again in the frame, never clamped, wrapped or drawn as
a blank box, each of which would show a state the device is not in. A bound indicator paints its
field in that state's tint, with the state's word over it when a locale is bound; unbound it is
deferred, because a default state is a reading nobody supplied. One refusal there is about appearance
rather than names: a node that declares no `colors:` cannot be bound at all, since with no per-state
tint its states are told apart by nothing a frame carries unless a locale happens to be bound.

`mdux.medui.field` (#260) is the fourth join and the one that needed ADR-010 extended a second time.
A `TextInput`'s value is characters from an open-ended charset, so the pattern form #258 admitted
does not describe it — no fixed string of literals describes what an operator types. What does hold
is the clause that amendment turns on, *slot positions are build-time constants*, applied to a
**fixed-pitch grid**: cell *k* sits at `k * cellWidth(font)`, where `cellWidth()` is the widest
advance the font package's restricted charset admits. A proportional pen was the alternative and is
precisely what decision 4 forbids, since cell 5 would then sit where characters 0 to 4 put it.

Two consequences are worth naming. The compiler and the device derive the pitch from the *same
committed package* through the same function, so a `max_length` is measurable at build time —
`measureField()` is what the budget stage checks a box against, closing the last "this stage
deliberately does not check" in `TextBudget.cppm`. And a value longer than its field, or a character
the package cannot draw, refuses the frame rather than truncating or substituting: a shortened
patient identifier is a different identifier that looks like a whole one.

#297 added the second bound. A `TextInput`'s `charset:` used to reach the compiler and stop there:
the compiled node carried the charset's *name*, so a device had nothing to compare a character
against but the font package, and a field declared for digits displayed the letter a host sent it.
The node now carries the code points that name resolved to, and the two bounds stay distinguishable —
`GlyphNotInPackage` is a character the package cannot draw, `CharacterOutsideFieldCharset` is one it
draws perfectly well that this node never declared.

`charsetRanges` is the **only** place a compiled screen carries a resolved value where it could have
carried a name, and the contrast with its neighbours is the point rather than an exception to it. A
`colorToken` and a `textKey` stay names: ADR-011 fixes that boundary and the device resolves each by
a bounded lookup in a governed table it already holds, which is also what keeps the package readable
in a diff. A `templateId` stays a name for a stronger reason — what it stands for is a *rendering the
host supplies at run time*, so resolving it would mean shipping a product table beside the screen.
What a charset stands for is neither: a set the compiler has already resolved and already checked the
font against, with nothing left for a device to look up. ADR-012 names the three cases and says why
this one is carrying a resolved value rather than baking configuration.

Display and caret is the whole of the component. #17 cuts input-method editing and ADR-004 is the
reason — an IME needs the platform, graphics and OS headers a governed module is compiled without —
so the host owns the keystrokes and what crosses the boundary is what to display.

`Button` and `CriticalButton` (#261) close the dictionary, and they are the first components whose
rectangle is not only where content goes but where a **press lands**. Both draw the same thing — the
face their single colour token names, with the label's word over it at reduced coverage once a locale
is bound, which is `StatusIndicator`'s composition reused rather than copied. Two arguments decided
that a button has a face at all, and only the pair is sufficient: the golden entry an annotated or
positioned button carries pins its whole rectangle against that token, and `goldenBounds()` reads
that pairing as an equality; and a control drawn as a word floating on the ground has a pressable
area an operator must guess at, which on a halt control is a press that did not happen when someone
believes it did.

The press itself is `resolvePress()` — a pure, allocation-free function from a surface coordinate to
the control under it. It resolves to the node drawn *last*, because that is the one an operator can
see, and every node is opaque to a press rather than only the controls. What it returns is the whole
of what crosses this boundary: the node's id, the **requirement it is traced to**, and either a
member of the closed `SystemEvent` set (a `CriticalButton`) or the open product action name a
`Button`'s `source:` carries. Making the safety-relevant control the one with the closed set is the
point of having two components — #219 closed that set so a screen cannot name an action nothing
implements, and a critical control naming one anyway refuses the press as `UnimplementedEvent` rather
than reporting a no-op nothing performs. A critical control with no requirement refuses it as
`UntracedCriticalControl`, for the same reason at the other end: an action nobody can trace is not one
this module hands to a host.

`resolvePress()` is one coordinate to one control, and nothing more — no queue, no release, no
focus, no text. That is `mdux.medui.input` (#315/#316/#317,
[ADR-018](adr/ADR-018-bounded-input-and-update-order.md),
[ADR-019](adr/ADR-019-windowed-presentation-and-input-adapter.md)), a header-only governed module:

- a closed pointer/key/text/focus event vocabulary with contract spellings;
- `normalizeSurfacePoint()` — the one physical→authored coordinate conversion the adapter does,
  flooring toward −∞ and failing closed rather than wrapping — and `SurfaceMapping`, the value an
  adapter (#317) rebuilds on every resize/scale change and asks each window-space pointer through;
- `PressLatch` — arms a target on press, activates it only if the release lands on the same one;
- `EventQueue` — a caller-owned bounded ring the adapter fills and one update drains, dropping the
  newest event on overflow with a saturating counter;
- `FieldEditor` — scalar-indexed editing over a caller-owned buffer: insert / backspace /
  delete-forward / caret moves, bounded by the font's charset, the node's `charset:` and
  `max_length`, and never partially applied; `handleKey` / `handleText` route the contract's
  events, and `value()` / `caret()` feed a `TextInputSlot`.

Everything is `constexpr` over caller storage — the module allocates nothing, proved by
`input_noheap_spec`. The platform adapter that captures native events and fills the queue is the
examples-zone `examples/support/GlfwPresentationAdapter.hpp` (#317, ADR-019) — GLFW and the
swapchain live there, never in `MduXCore` or `MduX`. The assembled input→update→bind→render loop
(ADR-018 clause 6) is `examples/support/MonitorApp.hpp`'s `updateMonitor()` (#318): it drains one
accepted batch, applies its presses and edits to caller-owned state, then advances a deterministic
clock and the demonstration generators; `MedicalScreenMonitorExample` drives it over the committed
`endoscope-monitor` screen — the interactive window and the deterministic `--headless-smoke` both —
in two approved locales, with every live component bound. A critical press is still resolved and
traced by MduX and **executed by the host** — `TriggerHalt` is a request for the host's halt path,
not a behavior this library performs; an ordinary `Button` press yields only its open `source` name.

Replaying a committed scenario over that same loop (#320, ADR-020 §3) is
`mdux::medui::ScenarioRunner` in `mdux.medui.scenario`: governed, bounded and allocation-free, it
fills the caller's `EventQueue` one batch at a time from a `CompiledScenario`, and after each
`advance` settles the state it checks a typed expected/observed pair per obligation and records a
`StepOutcome`. A queue overflow, a failed expectation or a `capture` marker that is declared but
never reached fails the run. `examples/support/ScenarioReplay.hpp` is the `updateMonitor()` glue and
`MedicalScreenMonitorExample --replay=<id>` renders one offscreen frame per `capture`
(`example.monitor.replay`); the GPU-free replay path is covered by `scenario_spec` and a full-loop
no-alloc case in `scenario_noheap_spec`.

`mdux-verify-scenario` (#321, ADR-021) turns that replay into committed evidence. It links the
`ScenarioReplay.hpp` / `MonitorApp.hpp` update-and-record glue and the lean `MonitorFrame.hpp` frame
path, but embeds no compiled scenario or screen: it rebuilds the `CompiledScenario` from
`scenario.json` with `mdux.tools.scenario::readScenarioDoc()` and loads the screen, goldens, shader,
per-locale text/font and image packages from `generated/` with the shared `mdux.tools.verify.artifacts`
loaders — so the digest it records is of the bytes it actually replayed and rendered against. It
attests that run, not source-to-recipe identity: an internally inconsistent edit fails a binding
obligation here, while a same-id edit that stays consistent but never re-baked is a byte difference
in `evidence.scenario.<id>`. For each `capture` it renders the settled frame through `mdux.render.offscreen` and
discharges the screen's own golden and mandatory-text obligations against it —
`mdux::tools::verify::evaluateFrame()`, factored unchanged out of the screen driver's per-scope
check loop, minus golden `ColorHash` on a node whose content the scenario drives, plus
`mdux.verify::regionPainted()` (governed, `mdux.local/region-painted`) on each such node so a
scene-driven node that went blank is still caught — plus one binding obligation per `Expect` step
and one capture obligation per marker. Missing, duplicate and surplus outcomes fail the reconcile
before the artifact is written. `mdux-verify-scenario-bake` writes the findings to the committed,
byte-verified `scenario-verification.json` (no measured pixel); a per-backend `rgba8-sha256` manifest
and the capture PNGs are diagnostic attachments. `verify.scenario.<id>` gates the committed bundle on
the GPU legs beside the retained `verify.screen.<id>`.

`goldens.json` is a sidecar with a different consumer — #16's frame verifier, not the runtime — and a
different rule. ADR-011 puts **every `@safety_critical` node and every node with an explicit
`position:`** in the golden set, which is why the committed screen has three entries: its
`NumericDisplay` and its `CriticalButton` are safety-critical and its `SignalTrace` is positioned.
Both files are reviewable as text, which is the point.

`mdux-verify-ui --screen=generated/screen/<id> --locales=all` consumes this bundle without changing
it. It derives render scopes only from the screen manifest, rejects locale subsets and zero
obligations, and distinguishes a completed check failure from a run that Vulkan or an artifact
problem made impossible. The committed endoscope screen discharges eleven obligations per approved
locale (`en-US` and `fr-FR` since #318), so twenty-two in total — two golden checks on the
`NumericDisplay`, two on the `CriticalButton`, one on the `SignalTrace`, and the two mandatory text
checks on each of the `Label`, the `CriticalButton` and the `freeze` `Button`.

The button is what made those two text checks need a distinction they had never needed: they ask
whether the pixels a glyph does not cover are still the ground, and it is the first component that
paints its own field *under* its run. So the driver hands them the field rather than the panel
beneath the node, together with the number of device composites that produced it — one — and the
checks allow that many UNORM steps on a ground pixel. Zero keeps the old exactness, which is what
every other node still passes: a slack granted where none is needed is a wrong tint waved through.

### The toolchain as a file an agent can read

`docs/tools/manifest.json` lists every host tool: its entry point, whether it speaks the shared
`bake`/`verify` grammar or its own, the long options it accepts, the library it links, the
diagnostic-code family that library publishes, and the artifacts it bakes with their recipes,
sources and outputs.

It is **generated** — from `add_executable()` in `tools/CMakeLists.txt` and the
`mdux_bake_artifact()` and `mdux_compile_screen()` call sites — and `generate_tool_manifest.py
--check` gates it on the docs-only CI job. That derivation is the point rather than a convenience:
a hand-written manifest is a present-tense claim about what exists, true until somebody adds a tool,
and `mdux-named-mechanisms` would not catch the lapse because it resolves the names a document
mentions rather than verifying a list is complete. A manifest missing a tool mentions nothing that
fails to resolve.

`mdux-meduic --dump-ir <recipe>` answers the question no published document can: what *this* compile
resolved. It prints the bounded box tree the layout solver produced, each node's authored fields with
their values as the source wrote them, the RGBA every `Theme.Colors.<Token>` resolves to, and the
text measurement each budgeted node was checked against — so an author handed `MEDUI-E050` can read
the extent that failed and the locale that produced it instead of inferring them. Colours are `u32`
bit patterns for ADR-007 decision 2's reason, and the IR is built on every compile rather than on
demand, so a dump cannot describe a different compile from the artifact beside it.

### The language as a file an agent can read

`mdux-meduic --grammar` emits the whole `.medui` contract as canonical JSON, committed as
`docs/medui/grammar.json`: tokens, productions, the component dictionary with each field's
requiredness and domain, the field domains themselves, both closed named-value sets, the governed
theme tokens, and every diagnostic with its summary and fix hint. `--explain MEDUI-EXXX` answers for
one code and exits 2 on one no row names, rather than printing an empty explanation.

This is the other half of #118. A stable diagnostic envelope says *what went wrong* in a form an
agent need not parse prose to read; this says *what the language is* in the same form.

Every section but one is **read off the compiler's own tables** — `componentDictionary()`,
`registry()`, `themeColors`, the schema's `toWire()` sets — so it cannot drift from the
implementation without the implementation moving with it. The exception is the EBNF, which the
hand-written recursive-descent parser gives no table to emit from; it is held honest instead by
carrying executable examples, accepted and rejected with the code each rejection must produce, which
`GrammarTests.cpp` runs through the real front end. The limit that leaves is stated rather than
implied: the examples are verified, the EBNF prose only as far as they reach.

The upstream pin is deliberately not embedded. `medui-conformance.toml` is already machine-readable,
and a second copy compiled into a tool is the drift the issue exists to prevent.

`mdux_compile_screen()` registers that invocation as `verify.screen.<id>`, so the gate covers every
committed screen and a new one is gated by being committed. Three legs assert it as a named step —
lavapipe on Linux/GCC 16 and Linux/Clang 23, MoltenVK on macOS — with `--no-tests=error`, so a label
matching no screen fails rather than passing over nothing. It has no skip status: `mdux-verify-ui`
exits 3 for an absent device as for any impossible run, and since #254 made the bake render, a leg
without a device fails to build long before this test could be reached.

When a check fails, `--diff-image-dir` makes the driver write `<screen>.<scope>.png` under the build
tree — the rendered frame dimmed, with each failed obligation's expected rectangle outlined in
magenta and what was actually found in cyan. The scope is percent-encoded rather than filtered, so
two scopes of one screen cannot overwrite each other's image. CI uploads it.

`--frame-image-dir` is its counterpart for the run that succeeded, and it exists because until #261
there was no way to *look at* a screen that verifies: it writes `<screen>.<scope>.frame.png` for
every render scope, pass or fail, undimmed and unannotated — the readback as it came back. The two
names differ so that pointing both flags at one directory, which is what a reader naturally types,
cannot lose either image. Neither flag changes what is checked or what is returned. It is an attachment rather than a
fifth file in the bundle because it *is* the frame, and ADR-014 decision 4 keeps measurements out of
a byte-compared artifact.

The screen is also the one entry baked by a *sequence* rather than a single tool (#254).
`mdux-meduic` compiles it, then `mdux-verify-bake` renders the result and writes `verification.json`
beside it, extending the same `report.json` with the new output's digest and the locale set the run
resolved. Both stages are one `mdux_bake_artifact()` registration and one `evidence.screen.<id>`
comparison, so the rendered half cannot end up with weaker evidence than the compiled half. The two
are separate tools because their dependencies differ: reading a `.medui` file needs no GPU, and
fusing them would make a Vulkan device a prerequisite of every screen compile.

That artifact records one outcome per enumerated obligation and nothing else — no measured pixel, no
path, no duration. What it says is that the frame agreed with the compiled screen, which is internal
consistency rather than truth: the expectation and the frame come from one source. It carried three
`NothingPainted` findings between #254 and #255, because an artifact that hid them would have been
worse than none; #255 resolved them by drawing the fields rather than by removing the obligations.

Since #313 each outcome also names an `observationProfile` — an id and version identifying *which*
observation the check performs (`mdux.local/extent-equality`, `tint-composition`, `ink-containment`,
`ink-coverage`), so a reader never mistakes MduX's `ColorHash` (a tint-composition predicate) for
TrustSC's (a raw-pixel digest). A `Bounds` or `ColorHash` outcome additionally records a candidate
`candidateProfile` — the shared `MEDUI-PROFILE-RENDERED` `{profile, check}` identity
(`extent-equality/1`, `tint-composition/1`), resolved through one pure `canonicalRenderedCheckFor()`
— beside the local one, because `goldenBounds()` and `colorHash()` compute exactly R01 and R03, so
the committed bundle runs both identities together (ADR-016 §4 / ADR-017 §3 migration).
`InkContainment` and `LocalizedTextPresence` carry none: `inkContainment()` is a compound predicate
stronger than shared R02, and there is no shared localized-text predicate — both stay
implementation-local. These are identities rather than measurements, so they do not change what
ADR-014 decision 4 keeps out. `mdux.verify` also exposes
`rawImageDigest()`, the RGBA8
SHA-256 predicate ADR-015 decision 2 names; it has no committed baseline by design
([ADR-016](adr/ADR-016-locally-versioned-observation-profiles.md)), returns `NoBaseline` on every
production call, and is exercised only by `tests/verify/RawImageDigestTests.cpp`.
`canonicalRenderedCheckFor()` maps its `mdux.local/raw-image-digest` profile to R04's
`rgba8-sha256/1` for completeness, but since no obligation runs it, no `candidateProfile` for R04
ever reaches `verification.json` — only the three checks above appear there.

Every baker registers through `mdux_bake_artifact()`
([`cmake/MduXBake.cmake`](../cmake/MduXBake.cmake)), which creates the bake target, an
`evidence.<kind>.<id>` test, and membership in `mdux-bake-all` / `mdux-bake-update`.

**A normal build never writes into the source tree.** It bakes into the build directory and
compares. `cmake --build <dir> --target mdux-bake-update` is the only path that stages an artifact
into `generated/`, run deliberately by an author who then commits and reviews the diff. CI has a
step asserting the source tree is unmodified after a build.

Canonical JSON encodes floats as bit patterns, because decimal float text is not byte-identical
across MSVC, glibc and libc++ — and this pipeline crosses all three.

## ML inference

From [ADR-008](adr/ADR-008-zero-soup-ml-inference.md). No foreign inference stack is linked into any
device target.

`mdux.ml.kernels` is imported by **both** the device runtime and the host golden-vector generator —
one definition, one object file, one set of compile flags. That identity is what makes a
golden-vector mismatch on device mean "the FPU or the toolchain differs" rather than "one of two
implementations drifted".

`Classifier1D::create()` validates the package, verifies `sha256(weights)` against the digest it was
baked with, checks the scratch budget, requires at least one golden vector, and re-runs every one of
them through the real kernels comparing bit patterns. Any divergence returns an error and the object
is never constructed.

`mdux-mlemit` mechanically renders the committed package metadata and golden vectors as a generated
module plus a header fallback. Both carry a compile-time schema assertion; weights remain a separate
caller-supplied blob. `EcgClassifierExample` therefore links only `MduX::Core`, opens no files, and
runs no parser at startup. The host-only `PackageLoad` remains for dynamic tooling such as the
two-package weight-swap test.

Floating-point determinism is enforced at configure time by
[`cmake/MduXDeterminism.cmake`](../cmake/MduXDeterminism.cmake), which sets `-ffp-contract=off` and
fails the build if `-ffast-math`, `/fp:fast`, `/fp:contract` or similar reaches a governed target
from anywhere — including through a dependency's interface options.

## Tests

Two frameworks, one discovery contract ([ADR-009](adr/ADR-009-in-repository-test-framework.md)):
the in-repository `MduXTest` across nine executables, and SpecLab for Given/When/Then across seventeen.
One additional dedicated executable runs the production verification driver against Vulkan and can
report CTest skip status when no implementation is present.
`mdux_discover_tests()` registers one CTest entry per case, so a failure names the scenario rather
than the binary.

Labels select the evidence-bearing suites:

| Label | Means |
|---|---|
| `evidence` | a committed artifact is byte-identical to a freshly baked one — and nothing else |
| `evidence-unit` | unit tests of the evidence modules themselves |
| `determinism` | the ML kernels produce the frozen bit patterns |
| `noheap` | `predict()` performs no allocation |
| `governed` | no governed source contains a throw expression; object-symbol gate on libstdc++, informational on MSVC/libc++ ([ADR-005](adr/ADR-005-error-handling-and-exceptions-policy.md)) |
| `pixel` | rendered output matches expectations, under lavapipe and MoltenVK |
| `regulatory` | corpus indexes and schemas are current |

The `evidence` / `evidence-unit` split is deliberate: a broken SHA-256 test and a drifted artifact
must not produce the same CI signal. `governed` is separate from `noheap` for the same reason: both
run `cmake/MduXNoHeapScan.cmake`, but over different objects with different forbidden sets, and a
CI leg selecting one should not silently start covering the other.

`governed` includes a negative test where the standard library keeps its own throws distinguishable
from source throws (the GCC/libstdc++ leg). `governed.noThrow.symbolScan.negative` scans a
deliberately non-conforming object (`tests/governed/ThrowFixture.cpp`) and passes only when the scan
rejects it with the expected message — because a check that has only ever run against conforming
code passes identically when it is working and when it is looking for the wrong thing.

The object scan is informational on MSVC and macOS libc++: both emit library-owned throw references
that are indistinguishable from a hand-written throw in the same object. The scan reports those
references, and [`mdux-governed-lint`](../tools/governed-lint/) — which reads source and is
toolchain-independent — enforces the rule on those legs.

## Install and export

`install(TARGETS MduXCore MduX MduX_options MduX_warnings EXPORT MduXTargets ...)` with
`FILE_SET CXX_MODULES` installed to the include destination. Consumers use
`find_package(MduX)` and link `MduX::Core` or `MduX::MduX`. An install-tree consumer test builds
against the exported package.

Host tools are not exported. They are build-time only.

## Regulatory material

`docs/iec62304/`, `docs/iso13485/`, `docs/iso14971/`, `docs/iec62366/`, `docs/iec81001/` and
`docs/iec60601-1-8/` are
clause-structured reference modules with a generated per-clause index and JSON Schemas, linted in
CI by `tools/docs-lint/`.

They **describe clauses and point at mechanisms**. They do not certify anything, and no document in
this repository does. Reproducing normative standard text is forbidden outright
([ADR-006](adr/ADR-006-no-reproduction-of-normative-standard-text.md)).

`docs/governance/` holds the citation convention, the shared `Justification` schema, the SOUP
register, and `superseded-documents.md` — which records every retired document and why. Read that
before concluding content was lost.

## Planned, not built

The items below have not shipped — or, where noted, only the first slice has. Each row links the
tracking issue; the issue is authoritative for what remains.

| Planned | Issue | Note |
|---|---|---|
| `.medui` compiler | [#15](https://github.com/ambroise-leclerc/MduX/issues/15) | complete front to back: parsing, semantic validation, bounded layout, text budgets, golden references, the canonical package, both C++ emitters, `mdux-meduic`, `mdux-medui-check`, and a governed runtime that draws a compiled screen. One committed screen reaches pixels in `ScreenPixelTests`, carrying text (#242), fields (#255) and a baked QOI-derived Image (#256); it also carries a `StatusIndicator` (#259) whose bound state reaches pixels in the same suite — word and tint — and which `EcgClassifierExample` binds as a tint alone, since it opens no files to join a locale with, a `TextInput` (#260) whose bound value and caret reach pixels there too, a `CriticalButton` (#261) whose face and label do, traced to a requirement and pinned by a golden, and — since #318 — a deterministic `Clock` and an ordinary `Button` the assembled monitor loop drives in two approved locales |
| Rendered-truth verification | [#16](https://github.com/ambroise-leclerc/MduX/issues/16) | beyond the current pixel test |
| Content components | [#17](https://github.com/ambroise-leclerc/MduX/issues/17) | complete. `Image` shipped with #256, `SignalTrace` with #257 — the `EcgClassifierExample` binds the same ring its classifier reads — `NumericDisplay` and `Clock` with #258, `StatusIndicator` with #259, which the same demonstrator binds its classifier's output class to, `TextInput` with #260 — display and caret on a fixed-pitch grid, no input-method editing — and `Button` and `CriticalButton` with #261, which draw a face and resolve a press to a closed action and the requirement it is traced to |

### The HTML/CSS path is gone, not planned

`MedicalUiRenderer`, `MedicalUiConfig`, `MedicalUiContent`, `UiFileWatcher`, `UiReloadEvent` and
`RenderStatistics` were **deleted** by [#127](https://github.com/ambroise-leclerc/MduX/issues/127).
`MedicalUiRenderer::render()` recorded no Vulkan commands and `uiPipeline` stayed `VK_NULL_HANDLE`
for the object's whole lifetime; it was removed rather than fixed.

What replaces it is `mdux.draw` (a governed description of a frame) plus `mdux.render.vulkan` (the
adapter that renders it). `.medui` generates the former today, through the chain in the previous section. **Do not reintroduce HTML/CSS parsing.**

## Reading order

1. [ADR-004](adr/ADR-004-trust-zones-in-cpp.md) — trust zones, the organising constraint
2. [ADR-005](adr/ADR-005-error-handling-and-exceptions-policy.md) — error handling per zone
3. [ADR-007](adr/ADR-007-evidence-pipeline-doctrine.md) — why artifacts are committed
4. [`getting-started.md`](getting-started.md) — building and consuming
5. [`regulatory-compliance.md`](regulatory-compliance.md) — what is and is not claimed
