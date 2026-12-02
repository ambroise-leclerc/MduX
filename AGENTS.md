# AGENTS.md

Guidance for coding agents, contributors, and maintainers working in this repository.

## 1. Project purpose and maturity

MduX is an **experimental, proof-of-concept** C++23-modules project exploring a pure-Vulkan
complement library for medical-device-oriented graphics/UI infrastructure. It is not a finished
product.

The repository also contains extensive medical-device regulatory reference material (ISO 14971,
ISO 13485, IEC 62304, IEC 62366). **This material documents intent and provides conceptual
scaffolding — it does not, by itself, establish product certification, production readiness, or
legal regulatory compliance.** Do not represent any change as certified, validated, or
production-ready based solely on the presence of this documentation.

## 2. Instruction scope and sources of truth

These root instructions apply to the whole repository unless a more specific nested `AGENTS.md`
exists closer to the files you are changing (none exists today).

When sources disagree, resolve the discrepancy using this precedence order:

1. Active build/CI configuration and the current implementation (`CMakeLists.txt`,
   `CMakePresets.json`, `.github/workflows/`, `include/`, `src/`).
2. Tests (`tests/`).
3. Current ADRs and contributor documentation (`docs/adr/`, `CONTRIBUTING.md`, `README.md`).
4. Historical or reference material (regulatory framework documents under `docs/`,
   `software_development_file/templates/`).

**Do not invent an answer to resolve a contradiction.** If sources conflict in a way that affects
your task, state the contradiction explicitly and ask, or clearly flag the assumption you are
making and why.

Two documents are now the fastest way to resolve a question about current state, and both are
checked against the build rather than written from memory:
[`docs/architecture.md`](docs/architecture.md) for what exists and what is planned, and
[`docs/getting-started.md`](docs/getting-started.md) for supported build and consumption surfaces.

The `README.md` contradiction previously recorded here — an "Implementation Status" table
advertising risk-management and quality-management frameworks with `risk::`, `qms::` and
`lifecycle::` namespaces that do not exist — was fixed by issue `#111`. No such code exists, and
the README now says so rather than claiming otherwise above the table.

### The TrustSC parity programme

MduX has a Rust sibling, [TrustSC](https://github.com/ambroise-leclerc/TrustSC), targeting the same
problem (a medical-device UI SDK with IEC 62304 Class B/C compliance modelling built in) with a more
coherent architecture. MduX is being deliberately steered toward structural parity with it. The full
roadmap is tracked as GitHub epics `#7`-`#19` on `ambroise-leclerc/MduX`, each with child issues.
Three decisions from that programme apply repository-wide:

1. **The HTML/CSS UI story is gone.** `UiFileWatcher`, `MedicalUiContent`, `MedicalUiConfig`,
   `MedicalUiRenderer`, `RenderStatistics` and `VulkanContext` were deleted by issue `#127`. What
   replaces them is `mdux.draw` (a governed description of a frame) plus `mdux.render.vulkan` (the
   adapter that renders it); `.medui` (issue `#15`) will generate the former. Do not reintroduce
   HTML/CSS parsing.
2. **The trust-zone split has landed**: `MduXCore` is a governed target that never receives
   Vulkan's include directories, so `#include <vulkan/vulkan.h>` in governed code is a link-graph
   error `mdux_verify_trust_zones()` reports at configure time (issue `#11`).
3. **Reproduced normative standard text is gone**, from `docs/` and from git history (issue `#7`,
   closed) — see `regulatory-citations` in § 7 and [ADR-006](docs/adr/ADR-006-no-reproduction-of-normative-standard-text.md).
   Do not add new material that reproduces or closely paraphrases a standard's wording.
   `mdux-docs-lint` enforces this in CI.
4. **Evidence is baked and committed** (issue `#12`, closed). Artifacts live under `generated/` —
   see the `evidence-pipeline` skill's own status line for the current count and kinds rather than
   a second copy of it here, which is exactly the number this sentence used to restate and go
   stale by. A normal build never writes into
   the source tree — `mdux-bake-update` is the only path that does, run deliberately by an author
   who commits the diff. CI asserts byte-identity on every toolchain leg that runs the evidence
   label.
5. **Zero-SOUP ML inference has landed** (issue `#18`, closed). `mdux.ml.kernels` is imported by
   both the device runtime and the host baker, and `Classifier1D::create()` fails closed on a
   digest or golden-vector mismatch. See [ADR-008](docs/adr/ADR-008-zero-soup-ml-inference.md).

Waves 1 to 4 of that roadmap have shipped (v0.2.0, v0.3.0, v0.4.0, v0.5.0). Wave 4 was the font
and text pipeline (`#14`), closed by `#162`. Wave 5 is the `.medui` compiler (`#15`), and all
twelve of its children have landed: a screen goes from source to a bounded, budgeted,
golden-annotated set of rectangles, to a committed byte-compared artifact, to `constexpr` C++, to
draw commands recorded without allocating, to a pixel compared under lavapipe. What the wave leaves
behind is component content rather than path: a baked text package now lets the governed runtime
draw a `Label`; `#257` has since given a `SignalTrace` its waveform, expanded on the device from a
caller-owned ring buffer into the screen's pre-sized vertex budget; and `#258` has given a
`NumericDisplay` its digits and a `Clock` its time, which needed an amendment to
[ADR-010](docs/adr/ADR-010-no-on-device-text-shaping.md) decision 4 - read it before touching
`mdux.medui.reading`; `#259` has given a `StatusIndicator` its state, drawn from a list the compiler
closed, with an index outside that list refused rather than drawn blank; `#260` has given a
`TextInput` its value and caret on a fixed-pitch grid, which extended ADR-010 decision 4 a second
time - read that amendment before touching `mdux.medui.field`; and `#261` has given `Button` and
`CriticalButton` a face, a label over it, and `resolvePress()`, which turns a surface coordinate into
the control under it, the requirement that control is traced to, and an action from the set `#219`
closed. That closes `#17`: every component in the dictionary now draws.

Treat any AGENTS.md section below that describes current architecture as authoritative for *today's
code*; treat this subsection as the direction that code is moving in.

## 3. Verified architecture summary

**Module layout** (C++23 `import`/`export` modules, verified against `CMakeLists.txt`):

| Module | Interface | Implementation |
|---|---|---|
| `mdux` (facade: version, compliance, Vulkan capability) | `include/mdux/mdux.cppm` | `src/mdux.cpp` |
| `mdux.core.result`, `mdux.core.units` | `include/mdux/core/` | header-only |
| `mdux.evidence.digest`, `.json`, `.report` | `include/mdux/evidence/` | `src/evidence/` |
| `mdux.governance`, `mdux.governance.compliance` | `include/mdux/governance/` | `src/governance/` |
| `mdux.shader.schema` (governed) | `include/mdux/shader/Schema.cppm` | `src/shader/Schema.cpp` |
| `mdux.image.schema` (governed) | `include/mdux/image/Schema.cppm` | `src/image/Schema.cpp` |
| `mdux.ml.schema` (governed) | `include/mdux/ml/Schema.cppm` | header-only |
| `mdux.ml.kernels` (governed) | `include/mdux/ml/Kernels.cppm` | `src/ml/Kernels.cpp` |
| `mdux.ml.runtime` (governed) | `include/mdux/ml/Runtime.cppm` | `src/ml/Runtime.cpp` |
| `mdux.draw` (governed) | `include/mdux/draw/Draw.cppm` | `src/draw/Draw.cpp` |
| `mdux.medui.schema` (governed) | `include/mdux/medui/Schema.cppm` | header-only |
| `mdux.medui.screen` (governed) | `include/mdux/medui/Screen.cppm` | `src/medui/Screen.cpp` |
| `mdux.medui.reading` (governed) | `include/mdux/medui/Reading.cppm` | `src/medui/Reading.cpp` |
| `mdux.medui.trace` (governed) | `include/mdux/medui/Trace.cppm` | `src/medui/Trace.cpp` |
| `mdux.medui.field` (governed) | `include/mdux/medui/Field.cppm` | `src/medui/Field.cpp` |
| `mdux.verify` (governed) | `include/mdux/verify/Verify.cppm` | `src/verify/Verify.cpp` |
| `mdux.render.vulkan`, `mdux.render.offscreen` (adapter) | `include/mdux/render/` | `src/render/` |
| `mdux.vulkansc.memory` | `include/mdux/vulkansc/MemoryPoolManager.cppm` | `src/vulkansc/MemoryPoolManager.cpp` |
| `mdux.vulkansc.objects` (imports `mdux.vulkansc.memory`) | `include/mdux/vulkansc/DeviceObjectManager.cppm` | `src/vulkansc/DeviceObjectManager.cpp` |

Interfaces are declared under `FILE_SET CXX_MODULES` and implementations as plain `PRIVATE`
sources. Note the split: the governed modules belong to `MduXCore` and the adapter ones to `MduX`.
Not every interface has an implementation file - `mdux.core.result` and `mdux.core.units` are
header-only - and `src/governance/Justification.cpp` and `Program.cpp` implement parts of
`mdux.governance` without interfaces of their own.

**Vulkan boundary / caller-owned resources**: `mdux::render::VulkanRenderContext`
(`include/mdux/render/VulkanRenderer.cppm`) is populated by the caller — `VkDevice`,
`VkPhysicalDevice`, `VkRenderPass` and a `VkQueue` are all supplied by the host application, and
every member is initialised so a partially-filled context fails validation rather than faulting.
`mdux::render::UiRenderer` creates and owns its *own* Vulkan resources (shader modules, descriptor
set layout and pool, pipeline layout, pipeline, the two frame buffers and a default atlas) from
that context; it does not create a device, instance, or swapchain.

**Vulkan SC module**: `mdux.vulkansc.memory` and `mdux.vulkansc.objects` implement static
memory-pool and device-lifetime-object management patterns required by Vulkan SC (memory/objects
that cannot be freed until device destruction). These are independent of the `mdux` UI module and
carry their own `Compliance:` header lines and `@compliance` annotations referencing IEC 62304
Class C / ISO 14971.

**Windowing-dependency policy**: the `MduX` library target itself has no windowing dependency.
GLFW is linked only into `VulkanSCTriangleExample`, as *one* way a host application can create a
window and Vulkan surface — it is not a library requirement. `MedicalUiExample` deliberately does
not link it: building a frame needs neither a window nor a device, and that is part of what the
example demonstrates. `EcgClassifierExample` links neither Vulkan nor GLFW either — it embeds its
model and weights with `mdux_embed_blob()` and opens no files at all.

All three examples in `examples/CMakeLists.txt` are active build targets; there is no inactive
example source left in the tree.

**Current implementation vs. planned/conceptual**: the shader pipeline (`mdux.shader.schema`,
`mdux-shaderbake`, `mdux-shaderemit`), the governed draw types (`mdux.draw`), the Vulkan renderer
and offscreen target (`mdux.render.*`), the compliance-metadata types and the two Vulkan SC
managers are implemented and built today. The
ISO 14971/ISO 13485 risk-management and quality-management framework described in `README.md`
(risk analysis engine, CAPA system, design-control stages) is conceptual/planned and not present
in `include/` or `src/`.

## 4. Repository map

- `include/mdux/*.cppm`, `include/mdux/vulkansc/*.cppm` — C++23 module interfaces (public API surface).
- `src/*.cpp`, `src/vulkansc/*.cpp` — module implementations.
- `tests/` — unit and compliance test executables, driven by `tests/CMakeLists.txt`.
- `examples/` — example programs and their `CMakeLists.txt`. `MedicalUiExample`
  (`SimpleMedicalUiExample.cpp`) builds a frame with no device and no window;
  `VulkanSCTriangleExample` owns a device and a window and renders from the baked shader package.
  `examples/*.html` are inactive/legacy mockups nothing consumes; issue #42 tracks their deletion.
- `cmake/` — CMake support modules (compiler settings, warnings, sanitizers, Doxygen, Vulkan
  discovery helpers, etc.), included from the root `CMakeLists.txt`.
- `docs/adr/` — Architecture Decision Records (see § "Verified architecture summary" above for how
  their status matters).
- `docs/iec62304/`, `docs/iso13485/`, `docs/iso14971/`, `docs/iec62366/`, `docs/iec81001/`,
  `docs/iec60601-1-8/` — the regulatory corpus, one directory per standard: clause-range modules, a
  generated per-clause `AI-Reference.md`/`.json` index, and `schemas/*.json` field-aligned with the
  governance types. `tools/docs-lint/` checks all of it in CI. `docs/iec60601-1-8/` (alarm systems,
  issue #389) is the design input for epic #388's alarm components; it has no `schemas/` yet, its
  clause numbers and headings were checked against the table of contents only (the maintainer
  confirmed that review on 2026-12-02), and no alarm mechanism exists in the tree — every pointer in it reads "planned under #388" or "not provided".
- `docs/regulatory-compliance.md` — the scope limits this project claims, and the ones it does not.
- `docs/governance/` — the citation convention, the shared `Justification` schema, the SOUP
  register, and `superseded-documents.md`, which records every point-in-time document that was
  retired and why. The three framework monoliths (IEC 62304, ISO 13485, ISO 14971),
  `risk-assessment-templates.md` and the Catch2 implementation plan are all retired there, each
  superseded by the clause corpus above or by an ADR. Read that file before concluding content was
  lost — `git log --follow --diff-filter=D -- <path>` recovers any of them in full.
- `.github/workflows/*.yml` — the authoritative description of what actually gets built/tested in
  CI: `windows-build.yml`, `linux-gcc16-build.yml`, `clang-build.yml`, `sanitizers.yml`,
  `macos-arm64-build.yml` (a Release job and a parallel ASan/UBSan job, sharing
  `.github/actions/setup-macos-toolchain`), `security-analysis.yml`, `compliance-docs.yml`,
  `lint.yml` (every Python lint and the CI classifier's tests, one job), `branch-topology.yml`,
  plus `codeql.yml`/`osv-scanner.yml`/`scorecard.yml`, and `prune-compiler-cache.yml`, which runs
  after a toolchain workflow's `develop` push and deletes all but the newest cppmcache cache of each
  job (#392). The toolchain workflows call the reusable
  `changes.yml` first, which lets a pull request that only edits prose skip their build job
  (`tools/ci/classify_changes.py` holds the rule, and fails toward building); every workflow on a
  pull request cancels the run a newer push supersedes, and none ever cancels a push to `develop`.
  CTest runs in parallel on every leg, and each test runs once: the full-suite step excludes the
  labels the named steps assert.
- `CMakePresets.json` — `ninja-msvc`, `ninja-msvc-debug`, `ninja-gcc`, `ninja-gcc-debug`,
  `ninja-clang`, `ninja-macos-clang` and `ninja-macos-clang-debug`.
- `CONTRIBUTING.md` — coding style, formatting, and PR conventions.

## 5. Supported environment and common commands

**Platforms**: Windows 10+, Linux, and Apple Silicon macOS are supported and tested. macOS has one
verified tuple: upstream LLVM/Clang 23.1.6 with libc++, CMake 4.3.6, Ninja, and LunarG Vulkan SDK
1.4.363.1/MoltenVK. `cmake --preset ninja-macos-clang` selects the repository toolchain file, which
also supplies `llvm-ar`, `llvm-ranlib`, the libc++ modules manifest and the active macOS SDK.
AppleClang, GCC on macOS, Intel Macs, and version drift are rejected deliberately. Do not generalise
a result from that tuple into support for an untested macOS configuration.

**Toolchain minimums** (enforced by fatal CMake checks in the root `CMakeLists.txt`):
- MSVC 17.14+ (Visual Studio 2022 version 17.10+)
- GCC 16+
- Clang 20+ on Linux; CI runs LLVM/Clang 23 with libc++ on every push. macOS requires upstream
  Clang 23.1.6 exactly and is automatic CI; that does not verify Linux Clang.
- CMake 4.0-4.3. This is a window, not a floor: the root `CMakeLists.txt` rejects 4.4+ with a
  fatal error until that series' experimental `import std` gate has been reviewed, because the
  gate UUID is version-specific and an unreviewed value silently disables `import std` rather
  than failing. Raise the ceiling deliberately when qualifying a new series.
- Vulkan SDK 1.3+, discoverable by CMake's `find_package(Vulkan REQUIRED)`

**Configuring**: this is an out-of-source-build project (`cmake/PreventInSourceBuilds.cmake`
enforces this). Plain CMake on Linux and Windows:

```bash
mkdir build && cd build
cmake .. -G Ninja
cmake --build .
```

`-G Ninja` is mandatory and checked at configure time: CMake implements C++ modules only for the
Ninja family and Visual Studio 17.4+, and Visual Studio cannot do `import std`. A bare `cmake ..`
takes the platform default and stops with a message naming the generator it found.
`export CMAKE_GENERATOR=Ninja` removes the need for the flag.

On Apple Silicon macOS use the verified preset instead:

```bash
export MDUX_LLVM_ROOT=/path/to/llvm-23.1.6
cmake --preset ninja-macos-clang
cmake --build --preset ninja-macos-clang
ctest --preset ninja-macos-clang --output-on-failure
```

`CMakePresets.json` also defines `ninja-gcc`, `ninja-msvc`, `ninja-clang`,
`ninja-macos-clang` and `-debug` variants.
Those exist so each CI workflow invokes a configuration this repository owns instead of a
look-alike command line; they are not needed to build by hand, and each uses its own binary dir.

**Build options** (`option(...)` in root `CMakeLists.txt`):
- `MDUX_BUILD_EXAMPLES` (default `ON`)
- `MDUX_BUILD_TESTS` (default `ON`)
- `MDUX_BUILD_DOCS` (default `OFF`)
- `MDUX_ENABLE_REGULATORY_DOCS` (default `ON`)

**Targets** (verified in `CMakeLists.txt`, `examples/CMakeLists.txt`, `tests/CMakeLists.txt`):
- Libraries: `MduXCore` (alias `MduX::Core`, governed) and `MduX` (alias `MduX::MduX`, adapter;
  PUBLIC-links `MduXCore`)
- Host-tool libraries and executables: `MduX::ToolsCommon`, `MduX::ShaderBakeLib`,
  `MduX::MlBakeLib`, `MduX::TextBakeLib`, `MduX::MeduiLib`, `MduX::VerifyUiLib`;
  `mdux-shaderbake`, `mdux-shaderemit`, `mdux-mlbake`, `mdux-mlemit`, `mdux-textbake`, `mdux-imagebake`,
  `mdux-meduic`, `mdux-medui-check`, `mdux-screenemit`, `mdux-verify-ui`, and `mdux-verify-bake`.
  Not exported.
- Examples: `MedicalUiExample`; `VulkanSCTriangleExample` (built on every supported compiler; the
  GCC 15 ICE guard was removed when the floor rose to GCC 16); `EcgClassifierExample` (epic #18 -
  links `MduX::Core`, needs no Vulkan or window, consumes generated `constexpr` model metadata, and
  embeds only its weight blob with `mdux_embed_blob()`)
- Spec suites use SpecLab's own facilities: `speclab::Test<State>` for state shared between
  Given/When/Then (state structs at namespace scope, an MSVC 19.44 constraint),
  `Assertions::require(cond, "fmt", args)` for a hard failure, `Assertions::fail` when the message
  must read a failure payload that `require` would evaluate on the success path, and
  `mdux::spec::Checks` for collected expectations. `tests/draw/DrawTests.cpp` is the reference
  pattern; the conversion (#365) is complete. `tests/spec/BridgeSpec.cpp` deliberately retains
  `make_shared` for shared state across its bridge scenarios, including failure propagation.
  Separately, helpers that forward their caller's `std::source_location` retain explicit failure
  calls to preserve that location; these helpers do not use `make_shared`.
- Tests: thirty-five executables. Eight on the in-repository MduXTest framework, whose module is
  compiled once into `mdux_test_framework` (`core_tests`, `evidence_tests`, `tools_tests`,
  `compliance_tests`, `render_tests`, `offscreen_tests`, `vulkansc_memory_tests`,
  `vulkansc_object_tests`), and twenty-six on SpecLab (`shader_spec`, `draw_spec`, `draw_noheap_spec`, `tools_spec`,
  `bridge_spec`, `ml_spec`, `ml_tools_spec`, `image_spec`, `image_tools_spec`, `ml_noheap_spec`,
  `font_spec`, `text_spec`, `text_tools_spec`, `medui_spec`, `medui_tools_spec`, `medui_noheap_spec`,
  `input_noheap_spec`, `verify_spec`, `verify_ui_spec`, `verify_scenario_spec`, `conformance_spec`,
  `glfw_translation_spec`, `monitor_loop_spec`, `scenario_spec`, `scenario_tools_spec`,
  `scenario_noheap_spec`) — see ADR-009 — plus the dedicated `verify_ui_pixel_test`.
  `mdux_discover_tests()` registers one CTest
  entry per case, so `ctest -R <scenario>` selects an individual test. In optimised configurations
  the test directory's own code (and SpecLab) compiles at `-O1` (`/Od` on MSVC) while every library
  under test keeps its configuration's flags (#386); the reasoning is at the top of
  `tests/CMakeLists.txt`.
- Test labels, which the CI steps select on: `evidence` (a committed artifact is byte-identical to
  a freshly baked one, and nothing else carries it), `evidence-unit`, `determinism`, `noheap`,
  `pixel`, `regulatory`, `verify` (`mdux-verify-ui` over a committed screen bundle, registered per
  screen by `mdux_compile_screen()`; asserted as a named step on all four CI legs since `#282`, and
  distinct from `evidence` because it compares a frame to a screen rather than bytes to bytes — also
  carries `verify_ui_spec`'s end-to-end check of `--medui-evidence-out`, the derived, uncommitted
  `MEDUI-PROFILE-RENDERED` E01 envelope, since `#314`),
  `conformance` (`conformance_spec` runs the pinned MedUI observation-profile corpus — the
  `MEDUI-PROFILE-RENDERED` and `MEDUI-PROFILE-EVIDENCE` vectors, the `consumer-manifest` and
  `evidence` contract cases, and negative failure-mode fixtures — validated with
  `mdux.tools.schema` (a JSON-Schema-subset engine in `MduX::ToolsCommon`); asserted as a named step
  on all five CI legs since `#314`), and `sanitizer-coverage` (registered only when a sanitizer is
  enabled: `sanitizers.coverage` reads `compile_commands.json` and fails if any translation unit
  is not compiled with the sanitizers in effect, evaluating each command's options in order so a
  later `-fno-sanitize=` or `-fsanitize-recover=` counts; its self-test is
  `sanitizers.coverage.selftest`, label `build`; asserted as a named step in `sanitizers.yml` since `#360`, which moved
  those flags from `MduX_options` onto every translation unit so `MduXCore` is instrumented too).
- Optional host service: `mdux-preview`, enabled by `MDUX_BUILD_PREVIEW=ON`; native loopback HTTP,
  explicit locale/fixture data, and production offscreen rendering. `MduXPreviewLib` owns the
  backend; `MduXPreviewTransport` isolates cpp-httplib's C++17 textual headers from the C++23
  module graph. Neither is installed into device libraries. See `docs/tools/preview.md` and ADR-024.
  It also serves the embedded MedUI Studio editor and, with `--proposal-git-dir`, pushes reviewed
  change-proposal branches built with git plumbing outside the served checkout; it never merges
  (ADR-025). Its `preview` CTest label includes HTTP contract, unavailable-device, required GPU pixel
  and git-backed proposal tests; `studio` is the headless-browser workflow test, registered where
  Chrome or Chromium is found.
- Documentation: `doxygen-docs` (only available when `MDUX_BUILD_DOCS=ON`)

**Testing**:
```bash
ctest --test-dir build --output-on-failure
```

Do not commit generated build output; keep the build directory out-of-source and out of version
control (see `.gitignore`).

For the detailed build/test workflow, toolchain diagnosis, and evidence checklist, see
[`.agents/skills/mdux-build-and-test/SKILL.md`](.agents/skills/mdux-build-and-test/SKILL.md).

## 6. Repository-wide working rules

### Branch naming

Work branches use the scheme GitHub's **"Create a branch for this issue"** button generates: the
issue number, a dash, then the slugified issue title.

```
158-hand-parsed-truetype-glyf-only
14-text-schema
```

This is not cosmetic. Every workflow that runs on pull requests filters them on the pattern
`[0-9]+-*` — Scorecard is the one exception, triggering only on pushes and a schedule — and
**those filters match a pull request's base branch, not its head**. A PR whose base matches no
listed pattern reports no checks at all — not failures, *nothing* — which is the failure mode
easiest to miss on review. So:

- Create branches from the issue, with that button or by writing the same name by hand.
- Target `develop`, or the predecessor branch for a stack. The only branches that target `master`
  are same-repository `release/vX.Y.Z` branches; the `Branch Topology` check rejects every other
  source.
- A stacked PR (one targeting its predecessor rather than `develop`, so a reviewer sees one
  issue's diff instead of the cumulative one) is covered automatically, because its base is
  itself an issue branch.
- `master`, `develop` and the older `feat/**` prefix also match. `feat/**` predates this
  convention and is kept only for branches already in flight.
- A branch named anything else (`fix-typo`, `wip`, `my-feature`) gets **no CI on a PR based on
  it**. If you need one, add its pattern to the `branches:` list of every workflow under
  `.github/workflows/` that has a `pull_request:` or `pull_request_target:` trigger.

`branch-topology.yml` is the one workflow on `pull_request_target`, because it is the one that
polices the pull request it runs on: `pull_request` evaluates the head branch's copy of the
definition, so a PR targeting `master` could delete the rule in the same diff the rule exists to
reject. `pull_request_target` is evaluated from the repository's **default branch** — `develop`
here — and not from the pull request's base, so a release PR to `master` and a stacked PR to an
issue branch are both checked by `develop`'s copy rather than by a branch their author controls.
Two things follow. **An edit to that file is checked by `develop`'s version, not yours**, and takes
effect only once merged — which is why the trigger arrived in two stages, `pull_request` retained
alongside it until the trusted definition was on `develop` and could check its own removal. And the
job must never check out or execute a pull request's code, since a privileged trigger is only as
safe as that restraint: do not add a `ref:` to its checkout.

`push:` triggers stay limited to `master` and `develop` deliberately: an open PR already covers its
own branch, and adding work branches there would run every workflow twice per commit.

**An unmergeable PR does not run GitHub's `pull_request` workflows.** It can therefore show a green
review-bot check while every build, test and lint check is absent. Treat missing checks as missing
evidence, never as a pass. Branch protection on `master` requires status checks, so an absent
required check remains pending and blocks the merge. Resolve the conflict and wait for every
required check to report success.

`Branch Topology` is not evidence either, and for the opposite reason: `pull_request_target` needs
no merge commit, so it runs and passes on an unmergeable PR exactly as it does on a healthy one. It
is also required on `master`, which makes it the one required check that can report green while
every other one sits pending — the most visible reassurance on precisely the PR that has earned
none. It says the base branch is legitimate, and nothing whatever about whether the build ran.

A **skipped** toolchain job is a third case, and a deliberate one (#386). The toolchain workflows
first call `changes.yml`, and a pull request whose every changed path is prose that nothing builds
or tests reads skips their build job; GitHub reports that skip to branch protection as a success.
The rule is `tools/ci/classify_changes.py`, and it fails toward building: any source, CMake,
workflow, schema or non-Markdown change, `AGENTS.md`, `docs/getting-started.md`, a skill, or an
unreadable file list selects the full build. Lint still runs on every PR, and a push to `develop`
always builds everything. If a skip surprises you, the job's `Classify changed paths` log lists the
paths it saw.

### Stacked delivery

Branch naming above is what keeps CI *attached* to a stack. This is what keeps a stack *correct*.
The full policy is in [`CONTRIBUTING.md`](CONTRIBUTING.md) § "Stacked delivery"; the rules an agent
has to apply while working are:

- **Declare the base.** A PR states whether it targets `develop` or a predecessor branch, and
  which PR that predecessor is. `.github/pull_request_template.md` has the fields.
- **Never merge a successor before its predecessor.** After the predecessor merges, rebase onto
  current `develop` and re-request review of the final diff against `develop` — not against the
  predecessor.
- **Wait for the post-merge `develop` run**, not just the PR check, before merging the next
  dependent PR. The PR check proves the branch builds; only the `develop` run proves the
  integration does.
- **Resolve a shared-registry conflict as a union by default.** The root `CMakeLists.txt`, the
  `FILE_SET CXX_MODULES` lists, `tools/CMakeLists.txt`, `tests/CMakeLists.txt`, the schemas, the
  generated indexes and the committed artifacts under `generated/` are the files where taking one
  side deletes the other side's work while leaving a build that still compiles and tests that
  still pass. If a conflict genuinely has to be resolved by taking one side, say in the PR
  description which side you took and why — an undocumented one-sided resolution is the Wave 2
  failure, a documented one is a decision.
- **Land canonical types and schemas before their consumers.** Import what the predecessor
  defined; do not restate it on a parallel branch.

This is not general good practice written down for its own sake. Wave 2's stacked PRs lost CMake,
module and test wiring during conflict resolution, and allowed two incompatible governance models
to coexist until integration found them — repaired by #104 and reconciled by #105. Each rule above
is one of the things that would have caught that earlier.

### Conventions

- **Read a C++ file's `//` header before editing it.** Every tracked `.cpp`, `.cppm` and `.hpp`
  opens with one (#406): its module, its `Role`, its trust `Zone`, whether it may allocate
  (`Alloc`) or throw (`Throws`), the ADRs it is written against, and an `LLM:` line saying what to
  read first and which invariant breaks silently. `CONTRIBUTING.md` ("Documentation", "File header") defines the
  fields; `check_file_headers.py` refuses one the build contradicts. A new file takes its own
  header, with a `Role` and an `LLM` line written for it, never copied from a neighbour; when a
  change makes either untrue, update it in the same commit.
- Follow the naming, formatting, and documentation conventions in
  [`CONTRIBUTING.md`](CONTRIBUTING.md): `UpperCamelCase` classes/structs, `lowerCamelCase`
  functions/methods/variables, lowercase namespaces, no macros, 4-space indentation, Doxygen
  `@brief`-first comments on declarations. `.clang-format` and `.clang-tidy` are present at the repository root —
  run them before submitting changes.
- Keep changes focused and proportionate to the task.
- When adding, removing, or moving a `.cppm`/`.cpp` module pair, update the corresponding
  `FILE_SET CXX_MODULES` / source list in the relevant `CMakeLists.txt`.
- Preserve deterministic resource ownership and explicit error handling in safety-relevant code
  (see § 8 and the `mdux-regulated-change` skill for what counts as safety-relevant).
- Add or update unit, compliance, or integration tests proportionate to the change, following the
  existing patterns in `tests/`.
- Update affected documentation and ADRs when behavior or architecture changes.
- Never claim a command, build, or test passed unless you actually ran it in this session. If an
  environment limitation prevents running something, say so precisely instead of guessing at the
  outcome.

## 7. Skill routing table

| Skill | Use when | Covers |
|---|---|---|
| [`mdux-build-and-test`](.agents/skills/mdux-build-and-test/SKILL.md) | Configuring, compiling, testing, running examples, or diagnosing a local build failure. | Toolchain/SDK checks, verified configure/build/test commands, target list, evidence to report. |
| [`mdux-clang-tidy`](.agents/skills/mdux-clang-tidy/SKILL.md) | Running clang-tidy, interpreting its findings, or remediating static-analysis warnings. | Compilation-database selection, focused analysis, reporting, and the limits of clang-tidy on C++ module interfaces. |
| [`mdux-cpp23-vulkan-development`](.agents/skills/mdux-cpp23-vulkan-development/SKILL.md) | Changing module interfaces/implementations, Vulkan or Vulkan SC integration, rendering resources, examples, or public APIs. | Module file placement and CMake registration, import/export conventions, the Vulkan/Vulkan SC resource-ownership model, windowing policy, required test/doc updates. |
| [`mdux-regulated-change`](.agents/skills/mdux-regulated-change/SKILL.md) | A change can affect safety behavior, risk controls, compliance metadata, traceability, auditability, lifecycle documents, or claims about medical-device standards. | Impact classification, affected-artifact identification, proportionate documentation updates, traceability, review/escalation triggers, evidence-vs-intent-vs-certification distinctions. |
| [`regulatory-citations`](.agents/skills/regulatory-citations/SKILL.md) | Writing or reviewing anything that claims alignment with IEC 62304, ISO 13485, ISO 14971, IEC 62366-1, IEC 81001-5-1, or IEC 60601-1-8. | Citation-key format, the `Justification` object, the prohibition on reproducing normative text. **Target convention** — see § 2's parity-programme note. |
| [`evidence-pipeline`](.agents/skills/evidence-pipeline/SKILL.md) | Adding or modifying a baked asset (font, shader, image, `.medui` screen, ML model) or anything under `generated/`. | Recipe→baker→committed-artifact doctrine, canonical-JSON rules, why `generated/` is never hand-edited. Each kind's **resolved** option set is published as `docs/recipes/<kind>.schema.json` (#264) and checked against every committed report. **Live** — `mdux-shaderbake` and `mdux-mlbake` both register through `mdux_bake_artifact()`, and `generated/shader/` and `generated/model/` are committed and byte-verified. |
| [`medui-authoring`](.agents/skills/medui-authoring/SKILL.md) | Authoring or discussing a `.medui` screen. | Grammar, component dictionary, theme tokens, text budgets, `@safety_critical`. The machine-readable form of all of it is `docs/medui/grammar.json`, emitted by `mdux-meduic --grammar` from the compiler's own tables (#263) — read that for the *set* of anything, and `mdux-meduic --explain MEDUI-EXXX` for one diagnostic. **Live** — a `.medui` file compiles to a committed artifact, emits `constexpr` C++, and reaches compared pixels; every component the dictionary names draws (epic `#17`, closed). |
| [`sdf-documents`](.agents/skills/sdf-documents/SKILL.md) | Filling in or reviewing a `software_development_file/` document. | Structure, the summarize-don't-duplicate rule, citing into the corpus. **Live** — `software_development_file/` exists with templates and records (issue `#9`). |

Detailed procedures live in the skill files, not here — this table only routes.

Three machine-readable documents answer "what is here" without reading prose, and each is generated
from the tree rather than written about it: [`docs/tools/manifest.json`](docs/tools/manifest.json)
(every host tool, its grammar, options, diagnostic-code family and the artifacts it bakes),
[`docs/medui/grammar.json`](docs/medui/grammar.json) (the `.medui` contract) and
[`docs/recipes/`](docs/recipes/) (each baker's resolved option set). All three are gated by
`docs-lint`, so one that stops describing the tree fails a build rather than misleading a reader.
`mdux-meduic --dump-ir <recipe>` answers the fourth question — what one compile actually resolved.

A fifth document is partly judgement and says so: [`docs/medui/component-inventory.json`](docs/medui/component-inventory.json)
records every component epic `#388` names against the twelve admission criteria of
[ADR-026](docs/adr/ADR-026-component-admission-criteria.md). A component in the dictionary is
`admitted` when it meets all twelve and `provisional` when it meets the four floor criteria and
still owes others; the eleven present today are all provisional.
`check_component_inventory.py` gates the mechanical half (the dictionary set equals the grammar's,
every evidence path exists, the floor is never short, `not-applicable` is refused on the eight universal criteria and needs a
stated reason on the other four, a status matches what the criteria record,
every shortfall names the epic child that closes it); whether a criterion is met is a reviewed
claim. Each dictionary entry also states its `contract`, `pinned` or `local-extension`:
[ADR-027](docs/adr/ADR-027-dictionary-extension-and-local-extensions.md) D3 labels an entry the
pinned MedUI release does not define - a component, or a field, closed-set member or diagnostic
added to a pinned one (`localEntries`) - in `medui-conformance.toml`, `docs/parity/requirements.md`
and the inventory, and the same script refuses any disagreement among the three. The drafted upstream
records for workstreams B-E, and the contract release each epic child needs, are in
[`docs/parity/dictionary-extension/`](docs/parity/dictionary-extension/README.md); read the
sequencing table there before adding a component. Read it before adding a component, and update it when one
changes status.

## 8. Definition of done

- Relevant build and tests were executed where the environment permits, with results reported
  honestly (including what was skipped and why).
- Public API documentation (Doxygen comments) and architecture documentation (this file, ADRs) are
  updated when the change affects them.
- Safety, risk, compliance, and traceability impact has been considered and recorded for any
  change touching safety-relevant behavior (see the `mdux-regulated-change` skill).
- No unverified certification or regulatory-compliance claim has been introduced or implied.
