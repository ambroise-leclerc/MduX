// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-13
//
// MduX — mdux.tools.medui.parser
// Role: Recursive-descent `.medui` parser: tokens to an unresolved AST.
// Zone: host-tool | Alloc: unrestricted | Throws: never
// Compliance: ADR-004 Trust zones in C++ (host tools zone)
// Compliance: ADR-011 The deterministic `.medui` compile boundary
// LLM: Read Ast.cppm before giving the parser semantic knowledge. It enforces only grammar-level rules (depth, no
//      nested Row, unique ids); dictionary checks belong to Semantic.cpp.
//
// Host-only, hand-written, one token of lookahead. What it enforces and what it deliberately does
// not are both worth stating, because the boundary is the design.
//
// ## What it enforces
//
// - The shape: one `Screen`, an optional `layout:` and `surface:`, then nodes with fields.
// - **No control flow.** `if`, `else`, `for`, `while`, `loop`, `match`, `fn`, `let`, `return` and
//   `import` are rejected with `MEDUI-E016` wherever they appear. ADR-011 decision 5: each makes the
//   primitive count depend on data the compiler cannot see, and a `DrawBudget` that cannot be
//   computed exactly is not a budget.
// - **No nested `Row`** (`MEDUI-E015`). ADR-011 is explicit that this one is a *solver* restriction,
//   not a budget one - a nested Row's depth is visible and the primitive count stays exact - so the
//   diagnostic says flatten it, and does not cite the budget argument that does not apply.
// - **No duplicate node ids within a screen** (`MEDUI-E014`). Ids address nodes in golden references
//   (#196) and requirement traces, so a duplicate makes those ambiguous.
//
// ## What it does not
//
// Component names, field names and theme tokens are carried unresolved. The component dictionary
// and the theme table belong to #193, and a parser that consulted them would have to change every
// time a component is added. See `Ast.cppm` for the argument in full.
//
// ## Whitespace, and a one-way portability note
//
// This parser is token-based, so `width: 512px; height: 512px;` on one line parses exactly as the
// two-line form. TrustSC's reference implementation is *line*-based: it splits a component body
// line by line and takes each line's first `:`, so the one-line form is read there as a width of
// `512px; height: 512px` and rejected.
//
// That makes MduX's accepted grammar a strict superset, and portability one-way: every screen
// TrustSC accepts compiles here, and a screen written with two properties on a line does not
// compile there. The superset is not the problem - a token-based parser is the better tool, and
// narrowing it to match a line-based one would buy nothing. What matters is that authored screens
// stay portable, so the `medui-authoring` skill now documents one property per line and the
// fixture corpus is written that way.
//
// ## Recovery
//
// On an unexpected token the parser skips to the next `;` or `}` and continues, so one run reports
// several problems rather than the first. A compiler that stops at the first error makes fixing a
// screen an iterative guessing game, and #200's `mdux-medui-check` exists precisely to give an
// author everything at once.

module;

export module mdux.tools.medui.parser;

import std;
import mdux.tools.cli;
import mdux.tools.medui.ast;

export namespace mdux::tools::medui {

/// The parsed screen, or the diagnostics that stopped it parsing.
struct ParseResult {
    std::optional<ast::Screen> screen;
    std::vector<cli::Diagnostic> diagnostics;

    [[nodiscard]] bool ok() const noexcept { return screen.has_value() && diagnostics.empty(); }
};

/**
 * @brief Lexes and parses `source`, attributing diagnostics to `file`.
 *
 * Never throws for malformed input. A `screen` is returned whenever enough parsed to be worth
 * examining, *even alongside diagnostics* - #200 wants to report a text-budget problem and a
 * syntax problem in the same run where it can. Callers must therefore check `ok()` or the
 * diagnostics, not merely whether `screen` is engaged.
 */
[[nodiscard]] ParseResult parse(std::string_view source, std::string file);

}  // namespace mdux::tools::medui
