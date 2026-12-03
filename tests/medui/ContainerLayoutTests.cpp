// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-12-03
//
// MduX — tests/medui
// Role: BDD scenarios for nested containers, Grid, Overlay and logical placement (issue #400, A6).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (host tools zone)
// Compliance: ADR-011 The deterministic `.medui` compile boundary
// Compliance: ADR-027 Dictionary extension and local extensions
// LLM: Every rectangle below is derived by hand in its scenario, not read back from the solver. Column, Grid and
//      Overlay are local extensions (A2-DRAFT-A6): keep the derivations when the contract defines them.

import std;
import speclab;
import mdux.tools.cli;
import mdux.tools.medui.ast;
import mdux.tools.medui.diagnostics;
import mdux.tools.medui.goldens;
import mdux.tools.medui.layout;
import mdux.tools.medui.parser;

#include "../framework/SpecLabBridge.hpp"

namespace {

using speclab::core::Assertions;

namespace md  = mdux::tools::medui;
namespace cli = mdux::tools::cli;

/// A 100x100 Vertical screen around `body`, with the padding and spacing the derivations assume.
[[nodiscard]] std::string screenWith(std::string_view body) {
    return std::format("Screen Test {{\n"
                       "    layout: Vertical {{ spacing: 0px; padding: 0px; }}\n"
                       "    surface: 100px, 100px;\n"
                       "{}"
                       "}}\n",
                       body);
}

/// One Label, which has no fields beyond the common ones and a text key.
[[nodiscard]] std::string label(std::string_view id, std::string_view width, std::string_view height) {
    return std::format("Label {{ id: {}; width: {}; height: {}; text: t(\"STR-{}\"); color: Theme.Colors.Title; }}\n", id, width, height, id);
}

[[nodiscard]] md::ParseResult parseSource(std::string_view source) {
    return md::parse(source, "containers.medui");
}

[[nodiscard]] md::LayoutResult layout(std::string_view body) {
    md::ParseResult parsed = parseSource(screenWith(body));
    if (!parsed.screen || !parsed.diagnostics.empty()) {
        Assertions::fail("container test source did not parse");
    }
    return md::resolveLayout(*parsed.screen, "containers.medui", {.surfaceWidth = 100, .surfaceHeight = 100});
}

[[nodiscard]] bool reports(const std::vector<cli::Diagnostic>& diagnostics, md::Code code) {
    return std::ranges::any_of(diagnostics, [code](const cli::Diagnostic& d) {
        return d.code == md::id(code);
    });
}

/// The rectangle a node resolved to, or an empty one when the node is absent.
[[nodiscard]] md::LayoutRect boundsOf(const md::LayoutResult& result, std::string_view id) {
    const auto found = std::ranges::find(result.nodes, id, &md::ResolvedNode::id);
    return found == result.nodes.end() ? md::LayoutRect{-1, -1, -1, -1} : found->bounds;
}

/// A Column of two fixed 20px labels, with the distribution under test.
[[nodiscard]] std::string distributed(std::string_view distribute) {
    return std::format("Column {{ id: col; width: Fill; height: Fill; distribute: {};\n{}{}}}\n",
                       distribute,
                       label("a", "Fill", "20px"),
                       label("b", "Fill", "20px"));
}

}  // namespace

const mdux::spec::Register nestedColumnsResolveByHand{
    "A Column nested in a Column resolves to hand-derived rectangles",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-nested-column")
            .Given("a 100px surface holding a spaced Column of a fixed label and a 60px-wide Column that fills the rest", [] { })
            .When("the tree is resolved", [] { })
            .Then("the inner Column takes 100-10-20 = 70px, starts at y = 20+10 and holds its label whole",
                  [] {
                      mdux::spec::Checks     checks;
                      const md::LayoutResult result = layout("Column { id: outer; width: Fill; height: Fill; spacing: 10px;\n" + label("a", "Fill", "20px")
                                                             + "    Column { id: inner; width: 60px; height: Fill;\n" + label("c", "Fill", "Fill")
                                                             + "    }\n}\n");
                      checks.expect(result.ok(), "layout succeeds");
                      checks.expect(boundsOf(result, "a") == md::LayoutRect{0, 0, 100, 20}, "the label spans the outer Column");
                      checks.expect(boundsOf(result, "c") == md::LayoutRect{0, 30, 60, 70}, "the inner label fills the inner Column");
                      checks.expect(!std::ranges::contains(result.nodes, "outer", &md::ResolvedNode::id),
                                    "a container without a background contributes no node of its own");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register alignPlacesOnTheCrossAxis{
    "align places a narrower child at the logical start, center or end",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-align")
            .Given("a 100px-wide Column holding a 40px-wide label", [] { })
            .When("align is Start, Center and End", [] { })
            .Then("the label sits at x = 0, (100-40)/2 = 30 and 100-40 = 60",
                  [] {
                      mdux::spec::Checks checks;
                      for (const auto& [align, x] : std::vector<std::pair<std::string_view, std::int64_t>>{
                               { "Start",  0},
                               {"Center", 30},
                               {   "End", 60}
                      }) {
                          const md::LayoutResult result = layout(
                              std::format("Column {{ id: col; width: Fill; height: Fill; align: {};\n{}}}\n", align, label("a", "40px", "20px")));
                          checks.expect(result.ok(), std::format("{}: layout succeeds", align));
                          checks.expect(boundsOf(result, "a") == md::LayoutRect{x, 0, 40, 20}, std::format("{}: x is {}", align, x));
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register distributeSharesFreeSpace{
    "distribute places the free main-axis space of a Column in integer shares",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-distribute")
            .Given("a 100px-high Column of two 20px labels, so 60px is free", [] { })
            .When("distribute is Start, Center, End and SpaceBetween", [] { })
            .Then(
                "the labels sit at y = 0/20, 30/50, 60/80 and 0/80",
                [] {
                    mdux::spec::Checks checks;
                    struct Case {
                        std::string_view how;
                        std::int64_t     first;
                        std::int64_t     second;
                    };
                    for (const Case c : {
                             Case{       "Start",  0, 20},
                             Case{      "Center", 30, 50},
                             Case{         "End", 60, 80},
                             Case{"SpaceBetween",  0, 80}
                    }) {
                        const md::LayoutResult result = layout(distributed(c.how));
                        checks.expect(result.ok(), std::format("{}: layout succeeds", c.how));
                        checks.expect(
                            boundsOf(result, "a").y == c.first && boundsOf(result, "b").y == c.second,
                            std::format("{}: labels at {} and {}, got {} and {}", c.how, c.first, c.second, boundsOf(result, "a").y, boundsOf(result, "b").y));
                    }
                    checks.raise();
                })
            .Execute();
    }};

const mdux::spec::Register gridFillsCellsRowByRow{
    "A Grid places its children in equal cells, row by row",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-grid")
            .Given("a 100px Grid of two columns with 10px spacing holding three Fill labels", [] { })
            .When("the tree is resolved", [] { })
            .Then("each cell is (100-10)/2 = 45px square and the third label starts the second row at y = 55",
                  [] {
                      mdux::spec::Checks     checks;
                      const md::LayoutResult result = layout("Grid { id: tiles; width: Fill; height: Fill; columns: 2; spacing: 10px;\n"
                                                             + label("a", "Fill", "Fill") + label("b", "Fill", "Fill") + label("c", "Fill", "Fill") + "}\n");
                      checks.expect(result.ok(), "layout succeeds");
                      checks.expect(boundsOf(result, "a") == md::LayoutRect{0, 0, 45, 45}, "first cell");
                      checks.expect(boundsOf(result, "b") == md::LayoutRect{55, 0, 45, 45}, "second cell");
                      checks.expect(boundsOf(result, "c") == md::LayoutRect{0, 55, 45, 45}, "third cell opens the second row");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register overlayStacksChildren{
    "An Overlay places overlapping children by align and valign without reporting overlap",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-overlay")
            .Given("a 100px Overlay with a background, a Fill label and a 40x20 label, aligned End and Bottom", [] { })
            .When("the tree is resolved", [] { })
            .Then("the small label sits at (60,80), overlapping the Fill one, and the background is emitted first",
                  [] {
                      mdux::spec::Checks     checks;
                      const md::LayoutResult result = layout(
                          "Overlay { id: dialog; width: Fill; height: Fill; background: Theme.Colors.Title; align: End; valign: Bottom;\n"
                          + label("back", "Fill", "Fill") + label("front", "40px", "20px") + "}\n");
                      checks.expect(result.ok(), "overlap inside an Overlay is not an error");
                      checks.expect(result.nodes.size() == 3 && result.nodes.front().id == "dialog-background" && result.nodes.front().synthetic,
                                    "the background is the first node, synthetic");
                      checks.expect(boundsOf(result, "back") == md::LayoutRect{0, 0, 100, 100}, "a Fill child covers the box");
                      checks.expect(boundsOf(result, "front") == md::LayoutRect{60, 80, 40, 20}, "End and Bottom place the small child");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register overlapOutsideOverlayIsRefused{
    "A positioned node overlapping a Column's flow child is refused, but not inside an Overlay",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-overlap")
            .Given("a positioned 20px label placed over a flow label, in a Column and in an Overlay", [] { })
            .When("each is resolved", [] { })
            .Then(
                "the Column is MEDUI-E051 and the Overlay resolves",
                [] {
                    mdux::spec::Checks checks;
                    const std::string  positioned =
                        "Label { id: pinned; width: 20px; height: 20px; position: 5px, 5px; text: t(\"STR-PIN\"); color: Theme.Colors.Title; }\n";
                    const md::LayoutResult column = layout("Column { id: col; width: Fill; height: Fill;\n" + label("a", "Fill", "50px") + positioned + "}\n");
                    checks.expect(reports(column.diagnostics, md::Code::LayoutOverflow) && column.nodes.empty(), "a Column refuses it with no partial layout");
                    const md::LayoutResult overlay = layout("Overlay { id: ov; width: Fill; height: Fill;\n" + label("a", "Fill", "50px") + positioned + "}\n");
                    checks.expect(overlay.ok(), "an Overlay allows it");
                    checks.raise();
                })
            .Execute();
    }};

const mdux::spec::Register unsatisfiableContainersAreRefused{
    "Children that cannot fit their container are MEDUI-E051, never clamped",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-overflow")
            .Given("a Column whose children need 120px of 100, a Grid of 200 columns, and a child wider than its Overlay", [] { })
            .When("each is resolved", [] { })
            .Then("each reports MEDUI-E051 and exposes no node",
                  [] {
                      mdux::spec::Checks checks;
                      const std::array   sources{
                          "Column { id: col; width: Fill; height: Fill;\n" + label("a", "Fill", "60px") + label("b", "Fill", "60px") + "}\n",
                          "Grid { id: g; width: Fill; height: Fill; columns: 200;\n" + label("a", "Fill", "Fill") + "}\n",
                          "Overlay { id: ov; width: Fill; height: Fill;\n" + label("a", "120px", "10px") + "}\n",
                          // The row count is rounded up without adding `columns` to the child count.
                          "Grid { id: g; width: Fill; height: Fill; columns: 9223372036854775807;\n" + label("a", "Fill", "Fill") + label("b", "Fill", "Fill")
                              + "}\n",
                      };
                      for (std::size_t i = 0; i < sources.size(); ++i) {
                          const md::LayoutResult result = layout(sources[i]);
                          checks.expect(reports(result.diagnostics, md::Code::LayoutOverflow) && result.nodes.empty(),
                                        std::format("case {} is MEDUI-E051 with no nodes", i));
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register nestingIsBoundedAndRowRuleHolds{
    "Containers nest to four deep, and a Row under a Row stays MEDUI-E015 at any depth",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-nesting-rules")
            .Given("four nested Columns, five nested Columns, and a Row inside a Column inside a Row", [] { })
            .When("each is parsed", [] { })
            .Then("four parse, five are refused by the parser, and the Row under a Row is MEDUI-E015",
                  [] {
                      mdux::spec::Checks checks;
                      const auto         columns = [](int depth) {
                          std::string open;
                          std::string close;
                          for (int level = 0; level < depth; ++level) {
                              open  += std::format("Column {{ id: c{}; width: Fill; height: {}px;\n", level, 90 - 10 * level);
                              close += "}\n";
                          }
                          return screenWith(open + close);
                      };
                      checks.expect(parseSource(columns(4)).diagnostics.empty(), "four deep parses cleanly");
                      checks.expect(reports(parseSource(columns(5)).diagnostics, md::Code::UnexpectedToken), "five deep is refused");
                      const md::ParseResult rowUnderRow = parseSource(screenWith(
                          "Row { id: outer; height: 40px;\n  Column { id: mid; width: 50px; height: 40px;\n    Row { id: inner; height: 20px; }\n  }\n}\n"));
                      checks.expect(reports(rowUnderRow.diagnostics, md::Code::NestedRow), "Row under Column under Row is MEDUI-E015");
                      const md::ParseResult columnInRow = parseSource(
                          screenWith("Row { id: outer; height: 40px;\n  Column { id: mid; width: 50px; height: 40px; }\n}\n"));
                      checks.expect(columnInRow.diagnostics.empty(), "a Column inside a Row is allowed");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register layoutIsDeterministic{
    "The same container source resolves to identical nodes on every run",
    "determinism",
    [] {
        return speclab::Test("medui-container-deterministic")
            .Given("a Grid inside a Column inside an Overlay", [] { })
            .When("it is resolved twice", [] { })
            .Then("both resolutions are identical, node for node",
                  [] {
                      mdux::spec::Checks checks;
                      const std::string  body = "Overlay { id: ov; width: Fill; height: Fill; background: Theme.Colors.Title; align: Center; valign: Center;\n"
                                                "  Column { id: col; width: 70px; height: 60px; spacing: 3px; distribute: Center;\n"
                                                "    Grid { id: g; width: Fill; height: 30px; columns: 3; spacing: 1px;\n"
                                                + label("a", "Fill", "Fill") + label("b", "Fill", "Fill") + label("c", "Fill", "Fill") + "    }\n  }\n}\n";
                      const md::LayoutResult first  = layout(body);
                      const md::LayoutResult second = layout(body);
                      checks.expect(first.ok() && second.ok(), "both resolve");
                      checks.expect(first.nodes.size() == second.nodes.size()
                                        && std::ranges::equal(first.nodes,
                                                              second.nodes,
                                                              [](const md::ResolvedNode& a, const md::ResolvedNode& b) {
                                                                  return a.id == b.id && a.bounds == b.bounds && a.synthetic == b.synthetic;
                                                              }),
                                    "the nodes are identical");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register annotatedContainerBackgroundIsNameable{
    "The background of an annotated container is the node a golden names, and without one it is refused",
    "evidence-unit",
    [] {
        return speclab::Test("medui-container-golden")
            .Given("an annotated Column with a background, and one without", [] { })
            .When("the annotations are validated and goldens collected", [] { })
            .Then("the first yields one golden named <id>-background with the Column's rectangle; the second is MEDUI-E012",
                  [] {
                      mdux::spec::Checks checks;
                      const auto         annotated = [](std::string_view extra) {
                          return screenWith(std::format("    @safety_critical(cv_check: Bounds)\n"
                                                        "    Column {{ id: bar; width: 60px; height: 30px; requirement: \"REQ-1\"; {}\n{}    }}\n",
                                                        extra,
                                                        label("a", "Fill", "Fill")));
                      };
                      {
                          md::ParseResult parsed = parseSource(annotated("background: Theme.Colors.Title;"));
                          checks.expect(parsed.screen && parsed.diagnostics.empty(), "the annotated Column parses");
                          if (parsed.screen) {
                              checks.expect(md::validateSafetyAnnotations(*parsed.screen, "containers.medui").ok(), "its annotations validate");
                              const md::LayoutResult resolved = md::resolveLayout(*parsed.screen,
                                                                                  "containers.medui",
                                                                                  {.surfaceWidth = 100, .surfaceHeight = 100});
                              const auto             goldens  = md::collectGoldens(resolved);
                              checks.expect(goldens.size() == 1 && goldens.front().nodeId == "bar-background"
                                                && goldens.front().bounds == md::LayoutRect{0, 0, 60, 30} && goldens.front().colorToken.empty(),
                                            "one golden names the background, with its rectangle and no colour token");
                          }
                      }
                      {
                          // Children paint over a container's background, so a tint cannot be expected of it.
                          md::ParseResult parsed = parseSource(
                              screenWith("    @safety_critical(cv_check: [Bounds, ColorHash])\n"
                                         "    Column { id: bar; width: 60px; height: 30px; requirement: \"REQ-1\"; background: Theme.Colors.Title;\n"
                                         + label("a", "Fill", "Fill") + "    }\n"));
                          checks.expect(parsed.screen.has_value(), "the ColorHash-annotated Column parses");
                          if (parsed.screen) {
                              checks.expect(reports(md::validateSafetyAnnotations(*parsed.screen, "containers.medui").diagnostics, md::Code::UnknownCvCheck),
                                            "ColorHash on a container is refused");
                          }
                      }
                      {
                          md::ParseResult parsed = parseSource(annotated(""));
                          checks.expect(parsed.screen.has_value(), "the annotated Column without a background parses");
                          if (parsed.screen) {
                              const md::SafetyResult result = md::validateSafetyAnnotations(*parsed.screen, "containers.medui");
                              checks.expect(reports(result.diagnostics, md::Code::MissingRequiredField), "MEDUI-E012: it would select no node");
                          }
                      }
                      checks.raise();
                  })
            .Execute();
    }};
