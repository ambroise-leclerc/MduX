# ADR-028: Script support — shaping moves into the baker, implemented in this repository

## Status
Proposed (maintainer acceptance). Amends [ADR-010](ADR-010-no-on-device-text-shaping.md)
decision 5; leaves its decisions 1-4 and 6 unchanged.

## Context

[ADR-010](ADR-010-no-on-device-text-shaping.md) keeps shaping off the device: the runtime draws
positioned glyph runs from a committed text package and walks no font table. Its decision 5 bounds
what the baker accepts — right-to-left and contextual scripts, ligatures, GPOS positioning and CFF
outlines fail the build — and that bound is what makes "the shaping relationship is the identity"
true of every committed run today.

How that bound is enforced today, precisely, because the amendment below changes it:

- **CFF and CFF2 outlines** are refused by the TrueType parser (`tools/text/Truetype.cpp`,
  `CffOutlinesRejected`).
- **`GSUB`, `GPOS` and `GDEF` are skipped, not refused.** The parser never reads them
  (`tools/text/Truetype.cppm` explains why a presence rule would refuse every real font), so a
  baked run is one code point to one glyph through `cmap`, advanced by `hmtx`. The font package's
  `kerning` array is emitted empty.
- **Scripts** are refused by a declared repertoire, before the font is consulted: `mdux-textbake`
  refuses any code point outside ADR-010's v1 scope — Latin, Greek and Cyrillic, left to right, with
  those blocks' combining marks carved out — with `TXT026` (`v1Repertoire` in
  `tools/text/TextBake.cpp`). The font's own charset does not do this: a font package may bake an
  Arabic letter or a combining acute, and the lookup would succeed while the pen walk drew it wrong.
  Separately, a screen whose locale the font recipe's `[locales]` does not approve fails the `.medui`
  compiler.
- **Composite glyphs** have been flattened in the baker since #318, which was decision 5's first
  amendment.

Epic #388 asks for four tiers of script support (its workstream F), each delivered as approved
locales with committed packages and rendered verification per locale:

| Tier | Scripts | Representative locales |
|---|---|---|
| 1 | Extended Latin, Greek, Cyrillic | EU official languages, `tr`, `vi`, `uk`, `ru` |
| 2 | Right-to-left | `ar`, `he`, `fa`, `ur` |
| 3 | East Asian | `zh-Hans`, `zh-Hant`, `ja`, `ko` |
| 4 | Indic and South-East Asian | `hi`, `bn`, `ta`, `th` |

Tiers 2-4 need exactly what decision 5 refuses, and Tier 1 already needs mark positioning, since
Vietnamese stacks a tone mark on a vowel mark and no precomposed form covers every Latin Extended
sequence a font must handle. Shaping has to happen somewhere, and ADR-010 already settled that it is
not the device. What remains open — epic #388's open decision 2 — is **how the host does it**:

1. a from-scratch implementation, in the baker, of the OpenType features each tier needs; or
2. a qualified host-only shaping tool, such as HarfBuzz, whose output is a committed, reviewed
   artifact.

The device boundary is the same under both. The choice decides what has to be qualified, how
byte-identity across MSVC, GCC and Clang is kept, and what evidence a locale approval carries.

## Medical Device Considerations

- **`IEC 62304:2006 §5.3 Software architectural design`.** The governed runtime keeps no shaping
  unit under either option; this record changes the host tool's decomposition, not the device's.
  What keeps a shaping dependency out of the governed zone today is review, not a mechanism:
  `mdux_verify_trust_zones()` rejects only the dependencies its pattern list names (Vulkan, GLFW,
  cpp-httplib), and `mdux-governed-lint`'s header rule does not name a shaping or font library.
  Decision 8 closes that gap before the baker grows any shaping code.
- **`IEC 62304:2006 §7.1 Analysis of software contributing to hazardous situations`.** Mis-shaped,
  misplaced or reordered clinical text is a way for correct software to present wrong information.
  Decision 6 lists those failure modes now, before Tier 2 discovers them.
- **`ISO 13485:2016 §4.1 General requirements`** and **`ISO 13485:2016 §7.5 Production and service
  provision`.** A baker whose output reaches a device is software used in production, and a
  manufacturer has to validate such software for its intended use in proportion to the risk of
  using it. Both options need that validation; decision 4 says what it consists of, and why it is
  the same evidence under either option.
- **`ISO 14971:2019 §5.4 Identification of hazards and hazardous situations`.** Decision 6's
  register is prospective. It names failure modes and proposed controls; it assigns no severity,
  probability or acceptability, which need a device and its clinical context.
- **`IEC 62366-1:2015 §5.3 Identify known or foreseeable hazards and hazardous situations`.** An
  operator who cannot read a value, or reads it reordered, in their own script is a use-related
  hazard, which is why a locale's approval requires native-reader review (decision 5) and not only
  a passing build.
- **Traceability.** Every feature a tier needs is listed against the epic child that delivers it
  (decision 2), and every hazard against the child that implements its control (decision 6).
- This record decides and proposes. It changes no runtime, no baker and nothing under
  `generated/`, and it establishes no certification, conformity or production-readiness claim.
  Complex-script claims need native-reader review once implemented.

## Decision

### D1 — Shaping is implemented in the baker, in this repository (option 1)

Shaping moves into the host-side text pipeline (`MduX::TextBakeLib`, in the host-tools zone), and
it is written in this repository rather than delegated to a shaping library. No shaping library is
linked into any target, host or device.

The device boundary does not move. A text package still carries positioned glyph runs, the
runtime still draws them as `CoverageR8` rectangles, and no governed module gains a font-table
walk, a `GSUB`/`GPOS` interpreter, a bidirectional algorithm or a line breaker. Decision 4's bounded
exception for build-measured patterns is not widened by this record: a dynamic reading stays a
left-to-right digit pattern, placed in a right-to-left locale as a left-to-right isolate whose
position the build computed (decision 2, Tier 2). Whether dynamic text *entry* is admitted in
joining or stacking scripts is F11's decision, not this one.

The reasoning, in order of weight:

1. **The validation is the same under both options, so option 2 saves implementation, not
   qualification.** Nobody can qualify a general shaping engine by inspection; what demonstrates
   that a font, a locale and a string shape correctly is a reviewed fixture corpus, rendered
   verification and a committed artifact a reviewer compares (decision 4). Option 2 needs every one
   of those, and adds a dependency to qualify on top.
2. **The baker does not need a general shaper.** It shapes for the fonts the recipes approve, for
   the locales those recipes name, horizontally, with a closed feature list per tier (decision 2).
   A lookup type, feature or script outside that list is refused with a stable code, not
   approximated. That is a far smaller problem than the one a general engine solves, and it is the
   problem the evidence has to cover anyway.
3. **Byte-identity is reasoned about rather than observed.** Decision 3's rules — integer
   arithmetic, committed Unicode data, a closed option set in `report.json` — are properties of code
   this repository owns. With option 2 the `evidence` label would still catch a divergence between
   toolchains, but the cause would lie in code nobody here maintains.
4. **It is the doctrine this repository already follows** wherever a host tool feeds a device: a
   hand-parsed TrueType reader rather than FreeType (#158), a hand-written SHA-256 and canonical JSON
   (#12), zero-SOUP ML inference with one implementation shared by baker and device
   ([ADR-008](ADR-008-zero-soup-ml-inference.md)). `docs/governance/soup-register.toml` states that
   policy in its `scoping_policy`.

The cost is real and stated in *Consequences*: this is the larger implementation by a wide margin,
largest at Tier 4.

**What would reopen this decision.** A superseding ADR, not a local exception. The one foreseeable
trigger is Tier 4 (F8): if the Indic shaper cannot pass the native-reader-reviewed corpus for the
fonts its locales approve, the alternative is option 2 *for the whole baker*, not for one tier —
two shaping implementations side by side are alternative E below.

### D2 — The features each tier requires

Each tier's features are a closed list. A feature leaves decision 5's refusal only when it lands
with its unit tests and its fixture corpus (decision 4); until then it is not applied, and text that
would need it cannot be baked (D7 says which mechanism refuses what). Once shaping exists, lookups are
applied for the approved fonts only, and a lookup type or feature tag not listed here is refused when
a recipe's strings would reach it.

| Tier | Shaping features (OpenType tags and Unicode algorithms) | Also requires | Delivered by |
|---|---|---|---|
| 1 | `cmap`; `ccmp` (composition/decomposition); `locl` (e.g. Romanian comma-below, Turkish dotted I, Serbian and Bulgarian Cyrillic forms); `kern` through `GPOS` PairPos formats 1-2 and the legacy `kern` table; `mark` (MarkToBase) and `mkmk` (MarkToMark) for stacked diacritics; NFC normalisation at the input boundary | `GDEF` glyph classes and mark-filtering sets; `GSUB` lookup types 1, 2, 4 and 6 for `ccmp`/`locl` | F2 (#401), F3 |
| 2 | Unicode Bidirectional Algorithm (UAX #9) at bake time for static text; isolation of values, units and identifiers as left-to-right runs; mirroring (`Bidi_Mirroring_Glyph`, `rtlm`); Arabic joining (`ArabicShaping.txt` joining types) selecting `isol`/`init`/`medi`/`fina`; `rlig`; `calt`; `mark`/`mkmk` for harakat and niqqud; `curs` (cursive attachment) | `GSUB` lookup types 5-6 (contextual and chaining contextual); a per-locale digit-shape decision; mirrored layout (F5) | F4, F5, F6 |
| 3 | `cmap` over large sets; per-locale Han forms by choosing the font per locale (`locl` where one font serves several); full-width forms through `cmap`; UAX #14 line breaking with East Asian rules (F9) | CFF and CFF2 outlines without variations; subsetting to the glyphs the committed strings use (F2); horizontal text only | F2 (#401), F7, F9 (#402) |
| 4 | Indic syllable clustering from `IndicSyllabicCategory.txt` and `IndicPositionalCategory.txt`; reordering of pre-base matras and reph; `nukt`, `akhn`, `rphf`, `blwf`, `half`, `pstf`, `vatu`, `cjct`, `pres`, `abvs`, `blws`, `psts`, `haln`; `abvm`, `blwm`, `dist`; Thai mark stacking through `mark`/`mkmk` | Baked break opportunities for Thai, computed on the host and committed (F9) | F8, F9 (#402) |

Three things are deliberately outside every tier: **vertical text** (`vert`, `vrt2`), **variable
fonts** (a font carrying `fvar`/`gvar` is baked only at its default instance, and an instance other
than the default is refused), and **discretionary and standard ligatures** (`liga`, `dlig`, `hlig`)
in scripts that do not require them. Clinical text in Latin, Greek, Cyrillic and Han is set without
typographic ligatures, so a ligature is never the reason a word looks different from its fixture;
`rlig` and the Indic presentation features are applied because those scripts are misspelled without
them.

The shaped output is glyph identifiers, not code points, and a joining form or a conjunct has no code
point of its own. The font package's glyph table is keyed by code point today
(`include/mdux/font/Schema.cppm`, `GlyphRecord::codePoint`); F2 extends it to carry glyphs reached
only through `GSUB`, as a schema-version change under [ADR-007](ADR-007-evidence-pipeline-doctrine.md).
The restricted charset that bounds *dynamic* text stays keyed by code point, since a reading is
still a one-to-one lookup under decision 4's exception.

### D3 — How byte-identity across toolchains is kept

The `evidence` label already asserts that every committed package is byte-identical to a fresh bake
on every toolchain leg that runs it. The shaping code is written so that this property follows from
the code rather than being observed after the fact:

1. **Integer arithmetic only.** Positions are computed in font units as integers, and the scaling
   to the atlas's pixel size stays the integer arithmetic of the rasteriser path, which already
   keeps floating point out of `tools/text/Raster.cpp`. No floating point enters the shaping path, so neither a compiler's contraction of multiply-add nor a
   standard library's rounding can change a position.
2. **Unicode data is a committed source asset.** The Unicode Character Database files the algorithms
   read (`BidiBrackets.txt`, `BidiMirroring.txt`, `ArabicShaping.txt`, the Indic category files,
   `LineBreak.txt` and the general category data) are committed at one Unicode version and pinned by
   digest, exactly as the `.ttf` under `recipes/font/` is. Nothing is fetched at build time, and no
   platform's character classification (`std::isalpha`, ICU, the C locale) is consulted.
3. **The shaping input is fully stated.** Script, language system, direction, paragraph level and
   the enabled feature list are resolved options recorded in `report.json`, published with the other
   resolved option sets under `docs/recipes/`. A default that changes therefore changes a report, and
   a reviewer sees it.
4. **Order is the specification's order.** Lookups apply in `LookupList` order per feature stage,
   clusters are processed in logical order, and no output depends on the iteration order of a hash
   container.
5. **Algorithms are checked against Unicode's own conformance data.** UAX #9 against
   `BidiTest.txt` and `BidiCharacterTest.txt`, UAX #14 against `LineBreakTest.txt`, committed as test
   inputs. This is verification against externally published vectors, the same standard
   `mdux.evidence.digest` meets with FIPS 180-4.

### D4 — How the shaping code is validated

The baker is host software whose output a device draws, so its validation is evidence about that
output for the fonts and locales it is used with, not a claim about shaping in general:

- **Unit tests per feature and lookup type**, in `text_tools_spec` and its successors, written
  against small purpose-built strings.
- **Unicode conformance vectors** for the algorithms (D3, item 5).
- **A shaping fixture corpus per locale**: committed input strings, the glyph identifiers and
  positions the baker must produce for the approved font, and the rendering a native reader
  reviewed (F14). The corpus's expected values are data, and their provenance is recorded in the
  corpus: hand-authored, or derived from another shaping engine run once outside the build and then
  reviewed. A reference engine may therefore *inform* a fixture; it never runs in the build and never
  produces a committed package.
- **Rendered verification per locale**: `mdux-verify-ui --locales=all` on every screen, on every
  leg that runs the `verify` label.

### D5 — What "approved for a locale" requires as evidence

A locale is approved when all of the following hold. They are written as the fields
`docs/i18n/locales.json` (F14) will carry, so that a lint can gate the file against this list
rather than against a second statement of it.

| # | Evidence | Proposed field in `locales.json` | Produced by |
|---|---|---|---|
| L1 | The locale's script tier and the D2 features it requires, every one implemented rather than refused | `tier`, `script`, `direction`, `shapingFeatures` | F2, F4, F6-F8 |
| L2 | Every font package in the locale's fallback chain names the locale in its recipe's `[locales]`, and the chain's resolution is recorded | `fonts` | F3 |
| L3 | Committed font and text packages covering every string of every screen in the locale, byte-verified by the `evidence` label | `packages` | F2, existing pipeline |
| L4 | A shaping fixture corpus for the locale, committed, with the native reader who reviewed it, the date and the corpus digest | `fixtureCorpus`, `fixtureReview` | F14 |
| L5 | Rendered verification passing for every screen in the locale on every leg that runs the `verify` label, including the obligations that witness direction and stacked-mark containment | `verifiedScreens` | F14, existing `verify` gate |
| L6 | An approval record naming who reviewed the clinical wording, the package digests approved and the date | `approvalRecord` | F13 |
| L7 | Every decision 6 hazard that applies to the tier has its proposed control implemented and verified | `hazardControls` | per hazard, decision 6 |

An approval is of **digests**: a re-bake that changes any package in L3 invalidates L4-L6 for the
strings it changed, and the gate F14 adds says so rather than carrying the approval forward.

The two locales approved today, `en-US` and `fr-FR`, were approved under ADR-010 by the font
recipe's `[locales]` list, and measured against this list most of their evidence is still owed:

| # | `en-US` and `fr-FR` today | Closed by |
|---|---|---|
| L1 | **Not met.** Their committed strings shape correctly under the identity mapping, but none of the Tier 1 features is implemented: `GSUB` and `GPOS` are skipped, `kerning` is empty, and there is no NFC step | F2 (#401) |
| L2 | **Partly.** `dejavu-ui` names both locales in `[locales]`; the chain is that one font, and no resolution is recorded because no fallback exists | F3 |
| L3 | Met — `generated/font/dejavu-ui/` and the screen's text packages, byte-verified by the `evidence` label | — |
| L4 | **Not met.** No fixture corpus | F14 |
| L5 | Met for the checks that exist; the direction and stacked-mark obligations do not exist yet | F14 |
| L6 | **Not met.** No approval record | F13 |
| L7 | **Not met.** The Tier 1 controls for HAZ-SCRIPT-002 and HAZ-SCRIPT-009 are proposed, not implemented | F2 (#401), F14 |

Those children bring both locales up to L1-L7 **before, or in the same change as, the gate that
checks them**, so no locale is grandfathered and none silently fails on the day the gate lands.
Until then both remain approved under ADR-010's terms and no stronger claim is made for them.

### D6 — Hazards registered prospectively

These are software failure modes this decision introduces, recorded before any of them can occur.
They are **not** assessed hazards: no severity, probability or acceptability is assigned, because
those need a device and its clinical context. Identifiers are local and stable; they are not records
in a populated `ComplianceProgram`.

| ID | Failure mode | Possible consequence | Proposed control | Control lands with |
|---|---|---|---|---|
| HAZ-SCRIPT-001 | A string is shaped wrongly: wrong joining form, missing required ligature, wrong conjunct | A clinical word reads as a different word, or is unreadable | Native-reader-reviewed fixture corpus per locale (L4); the bake refuses an unlisted feature or lookup instead of skipping it (D2) | F6, F8, F14 |
| HAZ-SCRIPT-002 | A combining mark is misplaced, dropped or collides with another mark or a neighbouring line | A diacritic that changes meaning (Vietnamese tone, Thai tone mark, Hebrew niqqud) is lost or attached to the wrong letter | `mark`/`mkmk` unit tests; a rendered obligation witnessing stacked-mark containment (L5) | F2, F14 |
| HAZ-SCRIPT-003 | Indic reordering places a pre-base matra or reph on the wrong syllable | The word is misspelled as read | Fixture corpus covering every reordering class in the approved fonts | F8, F14 |
| HAZ-SCRIPT-004 | Bidirectional resolution reorders a value, a unit, a sign or a range in right-to-left text | `120/80 mmHg` read as `80/120`, a minus sign or decimal separator moved, a unit attached to the wrong value | Values, units and identifiers isolated as left-to-right runs by construction; dynamic readings never pass through the bidirectional algorithm (D1); fixtures in right-to-left context | F4 |
| HAZ-SCRIPT-005 | Digits are drawn in a shape the reader does not expect, or two digit systems are mixed on one screen | A digit is misread | A recorded per-locale digit-shape decision, applied to static text and patterns alike | F4, F10 |
| HAZ-SCRIPT-006 | Layout is mirrored where it must not be (waveform, time axis, keypad, anatomical image), or a directional icon is not mirrored | Time or laterality read backwards | A closed never-mirror rule and goldens per direction | F5 |
| HAZ-SCRIPT-007 | A glyph is taken from an unintended font, or a Han character is drawn in another locale's form | Text is illegible or unacceptable to the reader | Fallback resolved at bake time with the supplying font recorded (L2); the font chosen per locale for Han forms | F3, F7 |
| HAZ-SCRIPT-008 | A line breaks inside a value, between a value and its unit, or inside a word in a script without spaces | A value is separated from its unit, or a word split into two | Break opportunities computed at bake time and committed; no break inside an isolated value-unit run | F9 (#402) |
| HAZ-SCRIPT-009 | The same text in different Unicode normalisation forms shapes differently | Text that passed review renders differently from the same text entered elsewhere | NFC normalisation at the input boundary (D2, Tier 1) | F2, F11 |
| HAZ-SCRIPT-010 | A baker change silently re-shapes text that was already approved | The device shows text no native reader reviewed | Approval is of digests (D5); a re-shape is a diff under `generated/` that invalidates the approval for the strings it changed | F13, F14 |

The pre-existing control for missing glyphs is unchanged and stays the strongest one: a code point no
approved font supplies fails the build (ADR-010 decision 5), and F3's fallback chain does not relax
that.

### D7 — The amendment to ADR-010 decision 5

Decision 5 changes from a fixed refusal to a closed, growing list. Right-to-left and contextual
scripts, ligatures required by a script, `GPOS` positioning and CFF outlines are admitted **as each
D2 feature lands with its tests and fixtures, and for locales approved under D5**. Until a feature
lands, three distinct mechanisms keep text that needs it off a device, and each changes in its own
way:

- **Code points: the declared repertoire refuses them.** `mdux-textbake` refuses a code point outside
  `v1Repertoire` with `TXT026`. The repertoire widens by a range only in the change that lands the D2
  features that range's script needs, so a script whose shaping has not landed stays refused.
- **Outlines: the parser refuses them.** `tools/text/Truetype.cpp` refuses CFF and CFF2 with
  `CffOutlinesRejected` until F2 (#401) adds a CFF outline reader.
- **Layout tables: the parser skips them.** `GSUB`, `GPOS` and `GDEF` are never read, so no
  substitution, ligature, kerning or mark attachment is applied and every run is identity-shaped.
  That is not a refusal, and it is safe only because the repertoire admits no text that needs those
  tables — which is why a repertoire range and the features its script needs land together. From the
  first shaping change on, the closed-list refusal of D2 applies to the tables the baker reads.

Hinting is unchanged: its bytecode is stepped over and never applied, which is not a refusal and
does not become one. The amendment is recorded in
ADR-010 itself, beside the #318 amendment.

### D8 — A mechanical control that keeps shaping off the device

D1 says no shaping library enters any target, and the governed zone is where that matters most.
Today nothing mechanical enforces it (see *Medical Device Considerations*). Before the baker gains
shaping code, F2 (#401) extends the two existing gates rather than adding a third:

- `_MDUX_FORBIDDEN_TARGET_PATTERNS` in `cmake/MduXTrustZones.cmake` gains the shaping, font and
  Unicode libraries a contributor would plausibly reach for (HarfBuzz, FreeType, ICU, FriBidi), so a
  governed target linking one by target name fails the configure step;
- `mdux-governed-lint`'s platform-header rule (`GOV009`) gains their public headers, so a governed
  source including one fails lint even when the library is found on a default search path — the same
  gap that rule already closes for `<vulkan/vulkan.h>`.

Neither gate sees a library linked by bare file path, nor one under a name the lists omit; that
residual is reviewed in the change that adds the dependency, as it is for every other banned
dependency today.

## Alternatives Considered

### A. A qualified host-only shaping tool (option 2)

HarfBuzz is the realistic candidate: MIT-licensed, mature, and the reference most fonts are tested
against. It would run only in the baker, its output committed and byte-compared like any other
package. Rejected, for the reasons in D1, but it is the closest alternative and its costs are
stated:

| | Option 1 (chosen) | Option 2 (HarfBuzz in the baker) |
|---|---|---|
| Dependency | none | one library, pinned by commit; a `soup-register.toml` entry in the build zone, `runtime_deployment = false` |
| Language boundary | none | C++11 textual headers kept out of the C++23 module graph by an isolating target, as `MduXPreviewTransport` does for cpp-httplib |
| Implementation cost | large, and largest at Tier 4 | small: a call site and an adapter from its buffers to MduX's packages |
| Validation (D4) | unit tests, Unicode conformance vectors, fixture corpus, rendered verification | the same fixture corpus and rendered verification, plus validating the pinned version for its use |
| Byte-identity (D3) | follows from rules this repository owns | observed by the `evidence` label; a divergence between legs would be diagnosed in code maintained elsewhere |
| Upgrade | a change here, reviewed as a diff | a version bump that can re-shape every committed string at once (HAZ-SCRIPT-010) |
| Breadth | the closed D2 list only | every script and font the library supports, wider than any approval would use |

The breadth row cuts both ways. It is what makes option 2 attractive for Tier 4, and it is also code
that runs on approved inputs without anybody having decided it should.

### B. Shaping on the device

Rejected by ADR-010 (its alternatives A and B), and unchanged here.

### C. Arabic Presentation Forms instead of joining

Map Arabic letters to the precomposed presentation-form code points (U+FB50-U+FDFF, U+FE70-U+FEFF)
and draw them through `cmap` as one-to-one glyphs. Rejected: many fonts do not map those code
points, the blocks cover neither every Persian and Urdu form nor any `curs` attachment, and it
solves only Arabic, leaving Tiers 1, 3 and 4 where they were.

### D. Text shaped by translators' tools and delivered as glyph runs

Rejected. A translation would arrive as glyph identifiers for one font revision, with no record of
how they were produced; the baker could verify nothing about it, and a font update would orphan it.

### E. Option 1 for Tiers 1-3, option 2 for Tier 4

Rejected now. Two shaping implementations in one baker is ADR-010's alternative D moved to the host:
when two of them disagree about a font both are used with, a rendering difference has two possible
causes. If Tier 4 forces option 2, the superseding ADR moves the whole baker (D1).

### F. A reference engine as a differential oracle in CI

Considered and not adopted as a build step. It would add a dependency to every leg to check the very
outputs the fixture corpus already pins, and the corpus is what a native reader reviews. D4 admits a
reference engine run once, outside the build, to *propose* fixture values, with that provenance
recorded.

## Consequences

### Positive

- No shaping library enters any target, and the SOUP register does not grow.
- Byte-identity of shaped text is a consequence of D3's rules rather than an observation.
- "Approved for a locale" has a definition a lint can check (D5), and the hazards a right-to-left or
  stacking script introduces are on record before the first such locale is attempted (D6).
- The runtime does not change: a run in Arabic or Devanagari is no harder to draw than one in
  English.

### Negative

- **A large implementation.** A bidirectional algorithm, Arabic joining, `GSUB`/`GPOS` interpretation
  for the listed lookup types, CFF outlines and an Indic shaper are all written here. Tier 4 is the
  largest single piece, and the decision accepts that it may take longer than option 2 would have.
- **Narrower than a general engine by design.** A font whose required lookups fall outside D2's list
  cannot be approved until the list grows, even when another shaper would handle it.
- **Unicode updates are manual.** A new Unicode version is a reviewed change to committed data files,
  which re-bakes and may re-shape text (HAZ-SCRIPT-010).
- **The font schema changes.** Glyphs reached only through `GSUB` need a glyph table not keyed by code
  point (D2), a schema-version change and a re-bake of every font package.

### Risks

- **The from-scratch shaper is wrong where the fixtures do not look.** The bake refuses a feature or
  lookup type outside D2 rather than skipping it, but that bounds only *which* code can run: a string
  that combines listed features in a way no fixture exercises still bakes, through a path nobody
  reviewed. That residual is accepted, not closed. Mitigation: unit tests per lookup type, Unicode's
  own conformance vectors for the algorithms, a fixture corpus per locale built to cover every
  reordering, joining and mark class the approved fonts use, and rendered verification and native-reader
  review of the committed screens themselves — which is what a device actually shows.
- **Tier 4 does not converge.** Mitigation: D1 names the trigger and the response — a superseding ADR
  moving the whole baker — so the fallback is a decision rather than a drift.
- **A fixture is derived from a reference engine and inherits its error.** Mitigation: the corpus
  records provenance, and the native reader reviews the rendering, not the numbers.

## Implementation Notes

- No runtime, baker, CMake or `generated/` change lands with this record; D8's two gates land with
  F2 (#401), before its first shaping code.
- [ADR-010](ADR-010-no-on-device-text-shaping.md) decision 5 carries the amendment (D7) and points
  here.
- `software_development_file/regulatory/ISO_14971/Risk_Management_File.md` points at D6 rather than
  copying it, under that tree's summarise-don't-duplicate rule.
- Epic #388 records its open decision 2 as proposed for resolution by this record, pending
  maintainer acceptance.
- The D5 field names are a proposal for F14; the schema that fixes them lands with
  `docs/i18n/locales.json` and its lint.

## References

- [ADR-004](ADR-004-trust-zones-in-cpp.md), [ADR-007](ADR-007-evidence-pipeline-doctrine.md),
  [ADR-008](ADR-008-zero-soup-ml-inference.md), [ADR-010](ADR-010-no-on-device-text-shaping.md).
- Epic #388 workstream F; children #396 (F1, this record), #401 (F2), #402 (F9).
- Unicode Standard Annex #9 (Unicode Bidirectional Algorithm), #14 (Unicode Line Breaking
  Algorithm), #15 (Unicode Normalization Forms); the Unicode Character Database.
- OpenType specification: `GSUB`, `GPOS`, `GDEF`, `CFF `/`CFF2`, and the script-specific shaping
  descriptions for Arabic, Hebrew and the Indic scripts.
- `docs/governance/soup-register.toml` — the zero-SOUP scoping policy D1 extends to shaping.

## Approval
- **Decision Date**: 2026-11-29
- **Approved By**: pending maintainer acceptance
- **Review Date**: when F2 (#401) starts, and again before F8 (Tier 4) starts
