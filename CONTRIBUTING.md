# Contributing Guidelines

## Invitation-only contributions

This project accepts code and documentation contributions only from collaborators explicitly
invited by a maintainer. Opening an issue or pull request does not constitute an invitation, and
unsolicited pull requests may be closed without review.

Before contributing, an invited collaborator must accept the [Contributor Licence
Agreement](CLA.md) in the GitHub issue designated by the maintainer. Only collaborators with
repository access may submit changes for review. Every change remains subject to maintainer review;
an invitation does not guarantee merge.

## Supported build hosts

CI verifies Windows, Linux/GCC, and Apple Silicon macOS. The macOS leg is deliberately exact:
upstream Clang 23.1.6 with libc++, CMake 4.3.6, Ninja, and LunarG Vulkan SDK 1.4.363.1/MoltenVK.
Use `cmake --preset ninja-macos-clang`; AppleClang, GCC on macOS, and Intel Macs are unsupported.
For rendering changes, a passing compile is insufficient: the macOS pixel suite must run without a
skip and `VulkanSCTriangleExample --smoke-test` must present through MoltenVK.

## Coding Style

We follow the **C++ Core Guidelines** to ensure conformance with modern C++23 generic programming. Please refer to the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines) for detailed rules. Key points are summarized below:

### Naming Conventions

- **Classes/Structs:**
  - Use `UpperCamelCase` (e.g., `MyClass`, `DataProcessor`).
- **Functions/Methods:**
  - Use `lowerCamelCase` (e.g., `processData()`, `getValue()`).
- **Variables (including const, constexpr, and constinit variables):**
  - Use `lowerCamelCase` (e.g., `dataBuffer`, `isReady`, `maxSweepWork`).
  - No Hungarian notation, and **no `k` prefix on constants**: `kMaxSweepWork` is wrong,
    `maxSweepWork` is right. A constant is a variable and follows the same rule as one.
- **Namespaces:**
  - Use 'lowercase' (e.g., 'mui', 'backend').
- **Macros:**
  - Use `ALL_CAPS_WITH_UNDERSCORES`. But do not use macros.

### Formatting

- Indent with 4 spaces, no tabs.
- Place pointer/reference symbols next to the type (e.g., `int* ptr`, `const std::string& name`).
- Use `nullptr` instead of `NULL`.

### File Organization

- Header files: `.hpp`
- Source files: `.cpp`
- **File naming:** Use `UpperCamelCase` for `.hpp` and `.cpp` files (e.g., `Logger.hpp`, `DataProcessor.cpp`).

### Releasing

Cutting a version is a controlled event, not a tag on whatever is current:
[`docs/release-process.md`](docs/release-process.md) is the procedure. The one step worth knowing
before you need it is that moving the version in `CMakeLists.txt` invalidates every committed
artifact, because each `report.json` records the `toolVersion` it was baked by — so a release
re-bakes them and reviews the diff.

### Documentation

We use **Doxygen** syntax for code documentation. Follow these guidelines:

- **File header:** every tracked `.cpp`, `.cppm` and `.hpp` opens with a fixed header written in
  plain `//` lines (#406). It says, in a fixed place and a closed vocabulary, what someone has to
  know *before* editing the file, not only what the file is. An agent reads it first.

  ```cpp
  // SPDX-License-Identifier: EUPL-1.2
  // Author: Ambroise Leclerc
  // Created: 2026-08-02
  //
  // MduX — mdux.draw
  // Role: Governed-zone fixed-budget draw types: what a frame is, before Vulkan sees it.
  // Zone: governed | Alloc: none | Throws: never
  // Compliance: ADR-004 Trust zones in C++ (governed zone: std only, no Vulkan, no windowing)
  // Compliance: ADR-005 Error handling and exceptions policy (Result-returning, noexcept)
  // LLM: Read recipes/shader/mdux-ui/ui.vert beside the UiVertex static_asserts. Changing the 24-byte layout or DrawMode
  //      values without the shader corrupts every frame with no compile error.
  //
  // <optional free prose, still in // lines: the design notes that used to follow @brief>

  export module mdux.draw;
  ```

  The fields, in this order:

  - **`SPDX-License-Identifier`**: exactly `EUPL-1.2`, on the first line.
  - **`Author`**: the original author of the file — the author of the commit that added it
    (`git log --diff-filter=A --follow --format=%an -- <file>`, oldest entry). Later contributors
    are in git history; the line is never updated.
  - **`Created`**: the date of that same commit, `YYYY-MM-DD`. Never updated either.
  - **`MduX — <subsystem>`** (an em dash): the C++ module the file declares (`mdux.draw`,
    `mdux.tools.medui.lexer`), or, for a file that declares none, its directory (`tests/framework`).
  - **`Role`**: the file's exact responsibility, in one sentence. It replaces `@brief`.
  - **`Zone`** (ADR-004): `governed` (an `MduXCore` source: std only, no Vulkan), `adapter` (an
    `MduX` source, the Vulkan boundary), `host-tool` (`tools/`, `recipes/`, never on a device),
    `test`, `example`.
  - **`Alloc`**: `none` (the file's code never touches the heap — the `noheap` contract),
    `init-only` (heap at construction or setup, never per frame or per call), `unrestricted`.
  - **`Throws`**: `never` (the file throws nothing itself and reports failure by return value,
    ADR-005) or `allowed`. An allocation failure in an `Alloc: unrestricted` file is not counted
    here; that is what `Alloc` says.
  - **`Compliance`**: the ADRs and other references the file is written against, one per
    `// Compliance:` line. Omitted when there are none.
  - **`LLM`**: how to read or modify the file — what to read first, and which invariant breaks
    silently if it is changed carelessly.
  - Then, optionally, a bare `//` line and free prose in `//` lines.

  `Role`, `Compliance` and `LLM` may continue on following lines indented by two spaces or more.
  **`Role` and `LLM` are written for the file, never copied from a neighbour**, and kept true when
  the file changes: a header that describes the file it was copied from is worse than none.

  There is no `Thread` field. Almost the whole tree is single-threaded per object, so a field that
  reads the same on every file would carry no information; add one only when files start to differ.

  `tools/docs-lint/check_file_headers.py` enforces this in the `Lint` job: the shape, the order,
  the vocabularies, the date, no `Role` or `LLM` line copied between files, and agreement with the
  build — a file listed in `MduXCore`'s `target_sources()` must say `Zone: governed` and
  `Throws: never`, one in `MduX`'s `Zone: adapter`, and one whose objects a `noheap` symbol scan
  covers `Alloc: none`. A field that contradicts the build is worse than a missing one. Fetched
  dependencies (`_deps`) and `fixtures` are not this project's to annotate and are not scanned.

  **Plain `//`, never `///` or `//!`, and no file-level `/** */` block.** Doxygen ignores `//`, so
  the header cannot be attributed to the next declaration. `///` and `//!` *are* Doxygen comments,
  and a header written with them would document whatever follows — the failure #180 measured on
  `tests/framework/RunRecords.hpp`, where a block without `@file` became the documentation of
  `namespace mdux::spec`, with no warning.

  *Why the `@file` rule was retired.* Until #406 a file opened with `/** @file <name.ext> @brief …
  */`, no `@author` (#180, enforced since #223). That block said what a file was, and nothing an
  editor needed before touching it; the rules about it (`@file` first, the name with its extension,
  no `@author`) existed only to keep Doxygen from misattributing it. The `//` header has no such
  failure mode, so those rules went with the block. The cost is accepted: Doxygen file pages no
  longer carry a brief. Declaration-level documentation (`/** @brief */` on a class or a function,
  `///` on a member) is unchanged. Do not re-propose a file-level Doxygen block without answering
  this paragraph.
- **Named CI mechanisms:** when prose under `docs/` or a full-line workflow comment names a local
  `*.yml` workflow, a `ctest -L <label>`, or a standalone `mdux-*` CMake/tool target,
  `tools/docs-lint/check_named_mechanisms.py` requires that name to resolve. For workflows,
  resolving includes having a trigger that fires without a human: `push`, `pull_request`,
  `pull_request_target` or `workflow_call`. This proves only that the named mechanism exists and is
  wired up, not that the surrounding claim is true. Fenced code blocks are skipped because they
  commonly propose future files, and a fence that is never closed is reported rather than silently
  hiding the rest of the document. For a deliberately aspirational citation, append
  `<!-- mdux-named-mechanisms:aspirational; issue #NNN -->` in prose, or
  `mdux-named-mechanisms:aspirational, issue #NNN` in a workflow comment — **on the same line as the
  citation**, since the marker exempts its own line and not a surrounding comment block. The
  tracking issue is required, not decorative: the checker rejects a bare marker, because an
  exception nobody is tracking is the suppression list this deliberately does not have.
- **Class documentation:** Include `@brief` with detailed description and usage examples.
- **Method documentation:**
  - Use compact notation `/** @brief Description */` for simple one-line descriptions.
  - Use full format with `@param`, `@return`, `@note` for complex methods.
  - Include usage examples with `@code` blocks when helpful.
- **`///` line comments carry no `@brief`.** The tag belongs to `/** */` blocks. A `///` comment
  *is* the brief — Doxygen already treats it as one, and prefixing it adds a word that says only
  "this is a comment". The tree is consistent on this: 485 `///` comments, none with `@brief`.
  Reviewers and review bots ask for it regularly; the answer is no, and this line is here so the
  question has somewhere to be answered once.
- **Template parameters:** Document with `@tparam` when non-obvious.
- **Private members:** Generally no documentation needed unless complex.

Example formats:
```cpp
/** @brief Simple one-line description */
void simpleFunction();

/**
 * @brief Complex function with detailed documentation
 *
 * Detailed description of what the function does, including
 * important implementation details and usage patterns.
 *
 * @param param1 Description of first parameter
 * @param param2 Description of second parameter
 * @return Description of return value
 *
 * @note Important notes about usage or behavior
 *
 * @code
 * // Usage example
 * auto result = complexFunction(value1, value2);
 * @endcode
 */
ReturnType complexFunction(Type1 param1, Type2 param2);
```

## Tooling

To ensure consistency, we use `.clang-format` and `.clang-tidy` to enforce our coding style. These configuration files are included in the root of the repository.

- **Clang-Format:** Automatically formats your code to match our style guidelines.
- **Clang-Tidy:** Detects and warns about style violations, bugs, and non-modern C++ practices.

Please run these tools on your code before submitting a pull request.

## Pull Requests

- **Pull requests into `develop` are squash-merged.** Each one lands on `develop` as a single
  commit titled with the pull request title, which is why the title must reference the issue.
  Commit on the branch as the review needs. Once review has started, add commits rather than
  rewriting the branch with force-pushes, so reviewers can see what changed since their last pass
  and a stacked successor can name the exact head SHA it incorporated (see "Stacked delivery"
  below). The exception is a `release/vX.Y.Z` pull request into `master`, which is merged with
  `--merge`; see [`docs/release-process.md`](docs/release-process.md), step 8.
- The pull request (PR) title must reference the related issue or feature (e.g., `Add CameraManager class [#42]`).
- Provide a clear description of the changes and the motivation.
- Ensure your branch is up to date with `develop` before submitting.
- All code must pass CI checks and tests before merging.
- Request a review from at least one maintainer.
- Fill in [`.github/pull_request_template.md`](.github/pull_request_template.md) completely. Its
  fields are the policy below, in the place where it is cheapest to apply.

## Stacked delivery

An epic is delivered as a chain of pull requests, each on its own issue branch, each targeting its
predecessor rather than `develop` so a reviewer sees one issue's diff instead of the cumulative
one. The branch-naming rule that keeps CI attached to such a chain is in
[`AGENTS.md`](AGENTS.md) § 6; the rules below govern the *order* things merge in.

They exist because of a specific failure. During Wave 2, stacked pull requests lost CMake, module
and test wiring while their conflicts were being resolved, and two incompatible governance models
coexisted on separate branches until integration discovered them — which took a repair PR (#104)
and a reconciliation (#105) to undo. Every rule here is one of the things that would have caught
it earlier.

### Merge order

- **A successor cannot merge before its predecessor.** Not "should not" — a stacked PR whose base
  has not merged is proposing a diff against a branch that may still change under it.
- After the predecessor merges, **rebase the successor onto current `develop`** and re-request
  review of its final diff against `develop`. The diff a reviewer approved against the predecessor
  is not the diff that will land.
- **Required PR CI must be green, and then the resulting `develop` workflow must be green,**
  before the next dependent PR merges. A green PR check proves the branch builds; only the
  post-merge `develop` run proves the *integration* does. **Record that run** — its URL or id — in
  the successor's "Post-merge gate" section, so the gate leaves evidence rather than only an
  intention. A checkbox saying the author understood the rule is not a record that it was followed.

### Conflicts

- **Resolve a conflict in a shared registry as an explicit union, not a choice.** The registries
  that matter are listed in the PR template: the root `CMakeLists.txt`, `FILE_SET CXX_MODULES`
  lists, `tools/CMakeLists.txt`, `tests/CMakeLists.txt`, schemas, generated indexes and
  `generated/` artifacts. Taking one side of a conflict in a source list silently deletes the other
  side's target, which still compiles and still passes every test that was not the deleted one.
- If a conflict genuinely has to be resolved by taking one side, say so in the PR description and
  say why.

### Ordering within a chain

- **Canonical shared types and schemas land before their exports and consumers.** A successor
  imports the type its predecessor defined; it does not restate it. Two branches each defining
  their own version of "the same" type is how Wave 2 ended up with two governance models, and
  neither branch's CI could see the problem.

### Emergency merges

A merge that bypasses the gates above — a local merge, an API push, an administrative override —
requires a comment on the issue or PR naming **the exact head SHA that was incorporated** and
**the post-merge CI run that covered it**. An undocumented bypass leaves no way to tell later
which code was actually reviewed.

## Additional Notes

- Write clear, descriptive commit messages.
- Add or update documentation as needed.
- Run all tests locally before submitting your PR.
