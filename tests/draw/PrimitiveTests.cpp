// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-11-30
//
// MduX — tests/draw
// Role: BDD scenarios for the primitives #397 added to mdux.draw: line, rounded rectangle, border, arc and ring, nested
//       clip and constant opacity.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// Compliance: ADR-029 Draw primitives by tessellation
// LLM: Geometry, declared worst-case cost and refusal for #397 primitives; read ADR-029 first. The declared
//      per-primitive cost constants must equal actual vertex/index use, since the H2 cost model sums them unchecked.
//
// Three questions per primitive, and each has its own scenarios. Is the geometry where the
// primitive says it is - checked on the vertices, with exact values wherever the design promises
// exactness (the cardinal points of a curve, the straight edges of a rounded rectangle)? Is the
// worst-case cost the module declares for it the cost it actually takes, so H2's cost model can sum
// those constants and trust the sum? And is a primitive whose parameters describe nothing refused,
// with the list left exactly as it was?
//
// Whether those vertices become the right pixels is `tests/render/PrimitivePixelTests.cpp`'s
// question, and whether recording them allocates is `PrimitiveNoHeapTests.cpp`'s.

import std;
import speclab;
import mdux.core.result;
import mdux.core.units;
import mdux.draw;

#include "../framework/SpecLabBridge.hpp"

namespace {

using namespace mdux::draw;
using speclab::core::Assertions;
namespace core = mdux::core;

/// Room for every primitive's worst case several times over, under a few clips.
struct Roomy {
    std::array<UiVertex, 1024> vertices{};
    std::array<Index, 2048> indices{};
    std::array<DrawCommand, 8> commands{};

    [[nodiscard]] static constexpr DrawBudget budget() noexcept {
        return DrawBudget{.maxVertices = 1024, .maxIndices = 2048, .maxCommands = 8};
    }
};

/// Storage sized to exactly one primitive's declared cost, so a cost that is one too small fails
/// to record and one that is too large is visible as unused room.
template <PrimitiveCost Cost>
struct Exact {
    std::array<UiVertex, Cost.vertices> vertices{};
    std::array<Index, Cost.indices> indices{};
    std::array<DrawCommand, Cost.commands> commands{};

    [[nodiscard]] static constexpr DrawBudget budget() noexcept {
        return DrawBudget{.maxVertices = Cost.vertices, .maxIndices = Cost.indices, .maxCommands = Cost.commands};
    }
};

constexpr core::ColorRgba8 white{.r = 255, .g = 255, .b = 255, .a = 255};
constexpr core::ColorRgba8 translucent{.r = 10, .g = 20, .b = 30, .a = 200};

template <typename S>
[[nodiscard]] DrawList created(S& storage, std::source_location where = std::source_location::current()) {
    auto result = DrawList::create(storage.vertices, storage.indices, storage.commands, S::budget());
    if (!result.has_value()) {
        Assertions::fail(std::format("create() failed: {}", describe(result.error())), where);
    }
    return std::move(*result);
}

void requireAdded(core::ResultVoid<DrawError> result, std::string_view what,
                  std::source_location where = std::source_location::current()) {
    if (!result.has_value()) {
        Assertions::fail(std::format("{}: {}", what, describe(result.error())), where);
    }
}

/// The error a refused call returned, or a hard failure if it was recorded instead.
[[nodiscard]] DrawError refused(core::ResultVoid<DrawError> result, std::string_view what,
                                std::source_location where = std::source_location::current()) {
    if (result.has_value()) {
        Assertions::fail(std::format("{}: expected a refusal but it was recorded", what), where);
    }
    return result.error();
}

/// Whether a list is still exactly empty - the state every refusal below must leave it in.
[[nodiscard]] bool untouched(const DrawList& list) noexcept {
    return list.vertices().empty() && list.indices().empty() && list.commands().empty();
}

/// Every index the list holds names a vertex it holds.
[[nodiscard]] bool indicesInRange(const DrawList& list) noexcept {
    return std::ranges::all_of(list.indices(), [&](Index i) { return i < list.vertices().size(); });
}

[[nodiscard]] bool near(float actual, double expected, double tolerance = 1e-4) noexcept {
    return std::fabs(static_cast<double>(actual) - expected) <= tolerance;
}

/// The distance of a vertex from (cx, cy).
[[nodiscard]] double radiusOf(const UiVertex& v, double cx, double cy) noexcept {
    const double dx = static_cast<double>(v.x) - cx;
    const double dy = static_cast<double>(v.y) - cy;
    return std::sqrt((dx * dx) + (dy * dy));
}

/// The colour a vertex carries, unpacked from its memory-order bytes.
[[nodiscard]] core::ColorRgba8 colorOf(const UiVertex& v) noexcept {
    const auto bytes = std::bit_cast<std::array<std::uint8_t, 4>>(v.color);
    return core::ColorRgba8{.r = bytes[0], .g = bytes[1], .b = bytes[2], .a = bytes[3]};
}

// ---------------------------------------------------------------------------
// Declared costs are the costs taken
// ---------------------------------------------------------------------------

const mdux::spec::Register costsAreExact{
    "Each primitive's worst case takes exactly the cost mdux.draw declares for it", "evidence-unit", [] {
        return speclab::Test("draw-primitive-costs-exact")
            .Given("storage sized to exactly one primitive's declared cost", [] {})
            .When("each primitive is recorded at its worst case", [] {})
            .Then("it fits, and fills the vertex and index budget to the last slot",
                  [] {
                      mdux::spec::Checks checks;
                      const auto filled = [&](const DrawList& list, PrimitiveCost cost, std::string_view what) {
                          checks.expect(list.vertices().size() == cost.vertices,
                                        std::format("{}: {} vertices, declared {}", what, list.vertices().size(),
                                                    cost.vertices));
                          checks.expect(list.indices().size() == cost.indices,
                                        std::format("{}: {} indices, declared {}", what, list.indices().size(),
                                                    cost.indices));
                          checks.expect(list.commands().size() == cost.commands, std::format("{}: one command", what));
                          checks.expect(indicesInRange(list), std::format("{}: every index names a vertex", what));
                      };

                      Exact<quadCost> line;
                      DrawList lineList = created(line);
                      requireAdded(lineList.addLine({.x = 1, .y = 2}, {.x = 30, .y = 17}, 3.0F, white), "addLine");
                      filled(lineList, quadCost, "line");

                      Exact<roundedRectCost> rounded;
                      DrawList roundedList = created(rounded);
                      requireAdded(roundedList.addRoundedRect({.x = 0, .y = 0, .width = 40, .height = 20}, 6, white),
                                   "addRoundedRect");
                      filled(roundedList, roundedRectCost, "rounded rectangle");

                      Exact<borderCost> border;
                      DrawList borderList = created(border);
                      requireAdded(borderList.addBorder({.x = 0, .y = 0, .width = 40, .height = 20}, 6, 2, white),
                                   "addBorder");
                      filled(borderList, borderCost, "border");

                      // A sweep just short of a full turn is the arc's worst case: every segment,
                      // and a last pair of vertices that a closed ring shares with its first.
                      Exact<arcCost> arc;
                      DrawList arcList = created(arc);
                      requireAdded(arcList.addArc({.x = 50, .y = 50}, 40.0F, 8.0F, 0.0F, 359.0F, white), "addArc");
                      filled(arcList, arcCost, "arc of 359 degrees");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register costsSum{
    "Costs add, so a component's face can be priced as the sum of its primitives", "evidence-unit", [] {
        return speclab::Test("draw-primitive-costs-sum")
            .Given("the declared costs", [] {})
            .When("two are added", [] {})
            .Then("each field is the sum",
                  [] {
                      constexpr PrimitiveCost face = roundedRectCost + borderCost;
                      static_assert(face.vertices == roundedRectCost.vertices + borderCost.vertices);
                      mdux::spec::Checks checks;
                      checks.expect(face == PrimitiveCost{.vertices = 37 + 72, .indices = 108 + 216, .commands = 2},
                                    "a bordered face costs 109 vertices, 324 indices and at most 2 commands");
                      checks.expect(quadCost == PrimitiveCost{.vertices = 4, .indices = 6, .commands = 1},
                                    "a quad is two triangles");
                      checks.expect(arcCost == PrimitiveCost{.vertices = 130, .indices = 384, .commands = 1},
                                    "an arc is at most 64 segments");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register oneShortIsRefused{
    "A budget one vertex short of a primitive's cost refuses it whole", "evidence-unit", [] {
        return speclab::Test("draw-primitive-one-short")
            .Given("storage one vertex short of a rounded rectangle", [] {})
            .When("a rounded rectangle is recorded", [] {})
            .Then("it is refused and nothing is recorded",
                  [] {
                      std::array<UiVertex, roundedRectCost.vertices - 1> vertices{};
                      std::array<Index, roundedRectCost.indices> indices{};
                      std::array<DrawCommand, 1> commands{};
                      auto list = DrawList::create(vertices, indices, commands,
                                                   DrawBudget{.maxVertices = roundedRectCost.vertices - 1,
                                                              .maxIndices = roundedRectCost.indices,
                                                              .maxCommands = 1});
                      Assertions::require(list.has_value(), "the list was created");
                      const DrawError error =
                          refused(list->addRoundedRect({.x = 0, .y = 0, .width = 20, .height = 20}, 4, white),
                                  "addRoundedRect");
                      mdux::spec::Checks checks;
                      checks.expect(error == DrawError::VertexBudgetExceeded, "the vertex budget is named");
                      checks.expect(untouched(*list), "nothing half-recorded");
                      checks.raise();
                  })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Line
// ---------------------------------------------------------------------------

const mdux::spec::Register lineGeometry{
    "A line is a quad centred on its segment, with square ends at the two points", "evidence-unit", [] {
        return speclab::Test("draw-line-geometry")
            .Given("a horizontal and a diagonal line", [] {})
            .When("they are recorded", [] {})
            .Then("the horizontal one is exact, and the diagonal one is its width wide",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.addLine({.x = 2, .y = 10}, {.x = 20, .y = 10}, 4.0F, white), "horizontal");
                      requireAdded(list.addLine({.x = 0, .y = 0}, {.x = 30, .y = 40}, 2.0F, white), "diagonal");
                      const auto v = list.vertices();
                      Assertions::require(v.size() == 8, "two quads, {} vertices", v.size());

                      mdux::spec::Checks checks;
                      // Axis-aligned: the normal is exact, so the corners are the half-width offsets.
                      checks.expect(v[0].x == 2.0F && v[0].y == 12.0F, "first corner at (2, 12)");
                      checks.expect(v[1].x == 20.0F && v[1].y == 12.0F, "second corner at (20, 12)");
                      checks.expect(v[2].x == 20.0F && v[2].y == 8.0F, "third corner at (20, 8)");
                      checks.expect(v[3].x == 2.0F && v[3].y == 8.0F, "fourth corner at (2, 8)");
                      // A 3-4-5 slope: the unit normal is (-0.8, 0.6), times half the width.
                      checks.expect(near(v[4].x, -0.8) && near(v[4].y, 0.6), "diagonal corner offset along the normal");
                      checks.expect(near(v[6].x, 30.8) && near(v[6].y, 39.4), "opposite corner offset the other way");
                      checks.expect(std::ranges::all_of(v, [](const UiVertex& x) {
                                        return x.mode == static_cast<std::uint32_t>(DrawMode::Solid) && x.u == 0.0F &&
                                               x.v == 0.0F;
                                    }),
                                    "solid, with uv zero");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register lineRefusals{
    "A line with no length, no width or a non-finite value is refused", "evidence-unit", [] {
        return speclab::Test("draw-line-refusals")
            .Given("an empty list", [] {})
            .When("degenerate lines are recorded", [] {})
            .Then("each is refused as DegenerateShape and nothing is recorded",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      const float nan = std::numeric_limits<float>::quiet_NaN();
                      const float inf = std::numeric_limits<float>::infinity();
                      mdux::spec::Checks checks;
                      const auto expectRefused = [&](core::ResultVoid<DrawError> r, std::string_view what) {
                          checks.expect(refused(r, what) == DrawError::DegenerateShape, std::string{what});
                      };
                      expectRefused(list.addLine({.x = 5, .y = 5}, {.x = 5, .y = 5}, 2.0F, white), "zero length");
                      expectRefused(list.addLine({.x = 0, .y = 0}, {.x = 5, .y = 5}, 0.0F, white), "zero width");
                      expectRefused(list.addLine({.x = 0, .y = 0}, {.x = 5, .y = 5}, -1.0F, white), "negative width");
                      expectRefused(list.addLine({.x = 0, .y = 0}, {.x = 5, .y = 5}, nan, white), "NaN width");
                      expectRefused(list.addLine({.x = nan, .y = 0}, {.x = 5, .y = 5}, 1.0F, white), "NaN point");
                      expectRefused(list.addLine({.x = 0, .y = 0}, {.x = inf, .y = 5}, 1.0F, white), "infinite point");
                      expectRefused(list.addLine({.x = 0, .y = 1e8F}, {.x = 50, .y = 1e8F}, 1.0F, white),
                                    "a 1 px line where float's spacing is 8 px: distinct in double, one edge in float");
                      expectRefused(list.addLine({.x = -3e38F, .y = 3e38F}, {.x = 3e38F, .y = 3e38F}, 3e38F, white),
                                    "corners that overflow to infinity");
                      checks.expect(untouched(list), "nothing recorded");
                      checks.raise();
                  })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Rounded rectangle and border
// ---------------------------------------------------------------------------

const mdux::spec::Register roundedRectGeometry{
    "A rounded rectangle's corners are arcs and its straight edges are the rectangle's own", "evidence-unit", [] {
        return speclab::Test("draw-rounded-rect-geometry")
            .Given("a 40x20 rectangle at (10, 30) with a radius of 6", [] {})
            .When("it is recorded", [] {})
            .Then("its outline lies inside the rectangle, on the corner arcs, and meets every edge exactly",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      constexpr core::Rect r{.x = 10, .y = 30, .width = 40, .height = 20};
                      requireAdded(list.addRoundedRect(r, 6, translucent), "addRoundedRect");
                      const auto v = list.vertices();
                      Assertions::require(v.size() == roundedRectCost.vertices, "{} vertices", v.size());

                      mdux::spec::Checks checks;
                      checks.expect(v[0].x == 30.0F && v[0].y == 40.0F, "the fan's centre is the rectangle's");
                      const auto outline = v.subspan(1);
                      checks.expect(std::ranges::all_of(outline,
                                                        [](const UiVertex& p) {
                                                            return p.x >= 10.0F && p.x <= 50.0F && p.y >= 30.0F &&
                                                                   p.y <= 50.0F;
                                                        }),
                                    "every outline point is inside the rectangle");
                      // Each corner starts and ends on a cardinal angle, which the module computes
                      // exactly - so the straight edges are on the integer rectangle, not near it.
                      checks.expect(outline[0].x == 10.0F && outline[0].y == 36.0F, "top-left begins on the left edge");
                      checks.expect(outline[8].x == 16.0F && outline[8].y == 30.0F, "top-left ends on the top edge");
                      checks.expect(outline[9].x == 44.0F && outline[9].y == 30.0F, "top-right begins on the top edge");
                      checks.expect(outline[17].x == 50.0F && outline[17].y == 36.0F, "top-right ends on the right edge");
                      checks.expect(outline[27].x == 16.0F && outline[27].y == 50.0F, "bottom-left begins on the bottom");
                      checks.expect(outline[35].x == 10.0F && outline[35].y == 44.0F, "bottom-left ends on the left");
                      const std::array<std::pair<double, double>, 4> centres{
                          std::pair{16.0, 36.0}, std::pair{44.0, 36.0}, std::pair{44.0, 44.0}, std::pair{16.0, 44.0}};
                      for (std::size_t c = 0; c < 4; ++c) {
                          for (std::size_t k = 0; k <= cornerSegments; ++k) {
                              const UiVertex& p = outline[(c * (cornerSegments + 1)) + k];
                              checks.expect(std::fabs(radiusOf(p, centres[c].first, centres[c].second) - 6.0) < 1e-5,
                                            std::format("corner {} point {} is on its arc", c, k));
                          }
                      }
                      checks.expect(std::ranges::all_of(v, [](const UiVertex& p) { return colorOf(p) == translucent; }),
                                    "every vertex carries the colour");
                      checks.expect(indicesInRange(list), "every index names a vertex");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register roundedRectZeroRadius{
    "A rounded rectangle with radius zero is recorded as a plain rectangle", "evidence-unit", [] {
        return speclab::Test("draw-rounded-rect-zero-radius")
            .Given("a rectangle and radius zero", [] {})
            .When("it is recorded beside the same rectangle drawn by addSolidRect()", [] {})
            .Then("the two produce identical vertices",
                  [] {
                      Roomy a;
                      Roomy b;
                      DrawList rounded = created(a);
                      DrawList plain = created(b);
                      constexpr core::Rect r{.x = 3, .y = 4, .width = 5, .height = 6};
                      requireAdded(rounded.addRoundedRect(r, 0, white), "addRoundedRect");
                      requireAdded(plain.addSolidRect(r, white), "addSolidRect");
                      mdux::spec::Checks checks;
                      checks.expect(std::ranges::equal(rounded.vertices(), plain.vertices()), "same vertices");
                      checks.expect(std::ranges::equal(rounded.indices(), plain.indices()), "same indices");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register roundedRectRefusals{
    "A rounded rectangle with no area or an impossible radius is refused, not clamped", "evidence-unit", [] {
        return speclab::Test("draw-rounded-rect-refusals")
            .Given("an empty list", [] {})
            .When("impossible rounded rectangles are recorded", [] {})
            .Then("each is refused with the reason, and a radius of exactly half the side is a pill",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      mdux::spec::Checks checks;
                      checks.expect(refused(list.addRoundedRect({.x = 0, .y = 0, .width = 0, .height = 10}, 0, white),
                                            "zero width") == DrawError::DegenerateRect,
                                    "no area is DegenerateRect");
                      checks.expect(refused(list.addRoundedRect({.x = 0, .y = 0, .width = 20, .height = 10}, 6, white),
                                            "radius above half the height") == DrawError::DegenerateShape,
                                    "a radius above half the shorter side is DegenerateShape");
                      checks.expect(refused(list.addRoundedRect({.x = 0, .y = 0, .width = 20, .height = 10}, -1, white),
                                            "negative radius") == DrawError::DegenerateShape,
                                    "a negative radius is DegenerateShape");
                      checks.expect(refused(list.addRoundedRect({.x = 100000000, .y = 0, .width = 1, .height = 10}, 0,
                                                                white),
                                            "a 1 px rectangle where float's spacing is 8 px") == DrawError::DegenerateShape,
                                    "a rectangle whose float vertices collapse is refused, at radius zero too");
                      checks.expect(untouched(list), "nothing recorded by a refusal");
                      // Its right edge is INT32_MAX: computed in Px it would be one addition from
                      // overflow (and the sanitizer legs would say so); in double it is exact, and
                      // float's 256 px spacing there then collapses the 8 px width to none.
                      checks.expect(refused(list.addRoundedRect({.x = std::numeric_limits<core::Px>::max() - 8, .y = 0,
                                                                 .width = 8, .height = 8},
                                                                0, white),
                                            "ending at INT32_MAX") == DrawError::DegenerateShape,
                                    "a rectangle ending at INT32_MAX is measured without overflow, then refused");
                      checks.expect(untouched(list), "still nothing recorded");
                      requireAdded(list.addRoundedRect({.x = 0, .y = 0, .width = 20, .height = 10}, 5, white), "a pill");
                      requireAdded(list.addRoundedRect({.x = 0, .y = 0, .width = 11, .height = 11}, 5, white),
                                   "an odd side holds the radius that is its half rounded down");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register borderGeometry{
    "A border is a band of constant width inside its rectangle", "evidence-unit", [] {
        return speclab::Test("draw-border-geometry")
            .Given("a 40x30 rectangle at (0, 0), radius 8, thickness 3", [] {})
            .When("its border is recorded", [] {})
            .Then("the outer outline is the rounded rectangle's and the inner one is concentric, 3 px in",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.addBorder({.x = 0, .y = 0, .width = 40, .height = 30}, 8, 3, white),
                                   "addBorder");
                      const auto v = list.vertices();
                      Assertions::require(v.size() == borderCost.vertices, "{} vertices", v.size());
                      constexpr std::size_t points = 4 * (cornerSegments + 1);
                      const auto outer = v.first(points);
                      const auto inner = v.subspan(points);

                      mdux::spec::Checks checks;
                      checks.expect(outer[0].x == 0.0F && outer[0].y == 8.0F, "outer begins on the left edge");
                      checks.expect(inner[0].x == 3.0F && inner[0].y == 8.0F, "inner begins 3 px in, at the same height");
                      checks.expect(inner[8].x == 8.0F && inner[8].y == 3.0F, "inner top-left ends 3 px below the top");
                      for (std::size_t k = 0; k <= cornerSegments; ++k) {
                          checks.expect(std::fabs(radiusOf(outer[k], 8.0, 8.0) - 8.0) < 1e-5 &&
                                            std::fabs(radiusOf(inner[k], 8.0, 8.0) - 5.0) < 1e-5,
                                        std::format("top-left point {} is on radii 8 and 5 about one centre", k));
                      }
                      checks.expect(indicesInRange(list), "every index names a vertex");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register borderThickerThanCorner{
    "A border thicker than its corner radius has a sharp inner corner", "evidence-unit", [] {
        return speclab::Test("draw-border-sharp-inner")
            .Given("radius 2 and thickness 4", [] {})
            .When("the border is recorded", [] {})
            .Then("every inner top-left point is the inner rectangle's corner",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.addBorder({.x = 10, .y = 10, .width = 20, .height = 20}, 2, 4, white),
                                   "addBorder");
                      constexpr std::size_t points = 4 * (cornerSegments + 1);
                      const auto inner = list.vertices().subspan(points);
                      mdux::spec::Checks checks;
                      for (std::size_t k = 0; k <= cornerSegments; ++k) {
                          checks.expect(inner[k].x == 14.0F && inner[k].y == 14.0F,
                                        std::format("inner point {} is (14, 14)", k));
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register borderRefusals{
    "A border with no thickness, or one wider than half the rectangle, is refused", "evidence-unit", [] {
        return speclab::Test("draw-border-refusals")
            .Given("an empty list", [] {})
            .When("impossible borders are recorded", [] {})
            .Then("each is refused and nothing is recorded",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      constexpr core::Rect r{.x = 0, .y = 0, .width = 20, .height = 10};
                      mdux::spec::Checks checks;
                      checks.expect(refused(list.addBorder(r, 0, 0, white), "zero thickness") ==
                                        DrawError::DegenerateShape,
                                    "zero thickness");
                      checks.expect(refused(list.addBorder(r, 0, 6, white), "thickness above half") ==
                                        DrawError::DegenerateShape,
                                    "thickness above half the shorter side");
                      checks.expect(refused(list.addBorder(r, 6, 1, white), "radius above half") ==
                                        DrawError::DegenerateShape,
                                    "radius above half the shorter side");
                      checks.expect(refused(list.addBorder(r, -1, 1, white), "negative radius") ==
                                        DrawError::DegenerateShape,
                                    "negative radius");
                      checks.expect(refused(list.addBorder({.x = 0, .y = 0, .width = 5, .height = -1}, 0, 1, white),
                                            "no area") == DrawError::DegenerateRect,
                                    "no area");
                      checks.expect(untouched(list), "nothing recorded");
                      checks.raise();
                  })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Arc and ring
// ---------------------------------------------------------------------------

const mdux::spec::Register arcGeometry{
    "An arc's band runs between its radii and ends exactly on the requested angles", "evidence-unit", [] {
        return speclab::Test("draw-arc-geometry")
            .Given("a quarter arc about (50, 50), radius 20, thickness 5, from 0 degrees", [] {})
            .When("it is recorded", [] {})
            .Then("it has 16 segments, starts on +x and ends on +y (clockwise on screen)",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.addArc({.x = 50, .y = 50}, 20.0F, 5.0F, 0.0F, 90.0F, white), "addArc");
                      const auto v = list.vertices();
                      // 90 degrees is a quarter of 64 segments.
                      Assertions::require(v.size() == 2 * 17, "{} vertices", v.size());

                      mdux::spec::Checks checks;
                      checks.expect(list.indices().size() == 6 * 16, "six indices per segment");
                      checks.expect(v[0].x == 70.0F && v[0].y == 50.0F, "outer start at (70, 50)");
                      checks.expect(v[1].x == 65.0F && v[1].y == 50.0F, "inner start at (65, 50)");
                      checks.expect(v[32].x == 50.0F && v[32].y == 70.0F, "outer end at (50, 70)");
                      checks.expect(v[33].x == 50.0F && v[33].y == 65.0F, "inner end at (50, 65)");
                      for (std::size_t i = 0; i < v.size(); ++i) {
                          const double expected = (i % 2 == 0) ? 20.0 : 15.0;
                          checks.expect(std::fabs(radiusOf(v[i], 50.0, 50.0) - expected) < 1e-4,
                                        std::format("vertex {} is on radius {}", i, expected));
                      }
                      checks.expect(indicesInRange(list), "every index names a vertex");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register arcArbitraryEnd{
    "An arc to an arbitrary angle ends on that angle, not the nearest segment", "evidence-unit", [] {
        return speclab::Test("draw-arc-arbitrary-end")
            .Given("an arc from -90 sweeping 37.3 degrees, and one sweeping -37.3", [] {})
            .When("they are recorded", [] {})
            .Then("the last pair lies on the end angle, and a negative sweep turns the other way",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.addArc({.x = 0, .y = 0}, 100.0F, 10.0F, -90.0F, 37.3F, white), "clockwise");
                      const std::size_t first = list.vertices().size();
                      requireAdded(list.addArc({.x = 0, .y = 0}, 100.0F, 10.0F, -90.0F, -37.3F, white),
                                   "anticlockwise");
                      const auto v = list.vertices();
                      // ceil(37.3 / 360 * 64) = 7 segments, 8 pairs.
                      Assertions::require(first == 16 && v.size() == 32, "{} then {} vertices", first, v.size());
                      constexpr double pi = 3.14159265358979323846;
                      const double end = (-90.0 + 37.3) * pi / 180.0;
                      const double mirrored = (-90.0 - 37.3) * pi / 180.0;
                      mdux::spec::Checks checks;
                      checks.expect(v[0].x == 0.0F && v[0].y == -100.0F, "starts straight up");
                      checks.expect(near(v[14].x, 100.0 * std::cos(end)) && near(v[14].y, 100.0 * std::sin(end)),
                                    "the clockwise arc ends on -52.7 degrees");
                      checks.expect(near(v[30].x, 100.0 * std::cos(mirrored)) &&
                                        near(v[30].y, 100.0 * std::sin(mirrored)),
                                    "the anticlockwise arc ends on -127.3 degrees");
                      checks.expect(v[14].x > 0.0F && v[30].x < 0.0F, "the two turn opposite ways");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register hugeStartAngle{
    "An arc whose start is many turns away is drawn as the same arc a reduced start draws", "evidence-unit", [] {
        return speclab::Test("draw-arc-huge-start")
            .Given("an arc starting at 1e20 degrees, and the same arc starting at 1e20 mod 360", [] {})
            .When("both are recorded", [] {})
            .Then("they record the same vertices, and the band is not collapsed onto one angle",
                  [] {
                      // 1e20 is exactly representable as a float's value, and fmod is exact, so the
                      // reduced start below is the one the module must compute internally.
                      const auto reduced = static_cast<float>(std::fmod(static_cast<double>(1e20F), 360.0));
                      Roomy a;
                      Roomy b;
                      DrawList far = created(a);
                      DrawList near = created(b);
                      requireAdded(far.addArc({.x = 50, .y = 50}, 20.0F, 5.0F, 1e20F, 90.0F, white), "far start");
                      requireAdded(near.addArc({.x = 50, .y = 50}, 20.0F, 5.0F, reduced, 90.0F, white), "reduced start");
                      mdux::spec::Checks checks;
                      checks.expect(std::ranges::equal(far.vertices(), near.vertices()), "the same vertices");
                      const auto v = far.vertices();
                      checks.expect(v.size() == 34 && (v[0].x != v[32].x || v[0].y != v[32].y),
                                    "the band's two ends are different points");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register ringCloses{
    "A ring closes on its own first vertices, and a full-thickness ring is a disc", "evidence-unit", [] {
        return speclab::Test("draw-ring-closes")
            .Given("a ring and a disc", [] {})
            .When("they are recorded", [] {})
            .Then("the ring has 64 pairs whose last segment indexes the first pair, and the disc's inner "
                  "vertices are its centre",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.addRing({.x = 32, .y = 32}, 16.0F, 4.0F, white), "addRing");
                      const auto ringIndices = list.indices();
                      Assertions::require(list.vertices().size() == 128 && ringIndices.size() == 384,
                                          "{} vertices and {} indices", list.vertices().size(), ringIndices.size());
                      mdux::spec::Checks checks;
                      const auto last = ringIndices.last(6);
                      checks.expect(last[0] == 126 && last[1] == 0 && last[2] == 1 && last[5] == 127,
                                    "the closing segment joins pair 63 to pair 0");
                      requireAdded(list.addRing({.x = 32, .y = 32}, 16.0F, 16.0F, white), "a disc");
                      const auto disc = list.vertices().subspan(128);
                      for (std::size_t i = 1; i < disc.size(); i += 2) {
                          checks.expect(disc[i].x == 32.0F && disc[i].y == 32.0F,
                                        std::format("disc inner vertex {} is the centre", i));
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register cardinalPointsAreExact{
    "Curves pass exactly through their cardinal points, at any multiple of a turn", "evidence-unit", [] {
        return speclab::Test("draw-cardinal-points-exact")
            .Given("arcs starting at 90, 180, 270, 720 and -90 degrees", [] {})
            .When("they are recorded", [] {})
            .Then("each starts exactly on its axis",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      struct Case {
                          float start;
                          float x;
                          float y;
                      };
                      constexpr std::array<Case, 5> cases{Case{.start = 90.0F, .x = 0.0F, .y = 10.0F},
                                                          Case{.start = 180.0F, .x = -10.0F, .y = 0.0F},
                                                          Case{.start = 270.0F, .x = 0.0F, .y = -10.0F},
                                                          Case{.start = 720.0F, .x = 10.0F, .y = 0.0F},
                                                          Case{.start = -90.0F, .x = 0.0F, .y = -10.0F}};
                      mdux::spec::Checks checks;
                      for (const Case& c : cases) {
                          list.reset();
                          requireAdded(list.addArc({.x = 0, .y = 0}, 10.0F, 1.0F, c.start, 10.0F, white), "addArc");
                          const UiVertex& v = list.vertices()[0];
                          checks.expect(v.x == c.x && v.y == c.y,
                                        std::format("{} degrees starts at ({}, {}), got ({}, {})", c.start, c.x, c.y,
                                                    v.x, v.y));
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register arcRefusals{
    "An arc with no band, no sweep, more than a turn or a non-finite value is refused", "evidence-unit", [] {
        return speclab::Test("draw-arc-refusals")
            .Given("an empty list", [] {})
            .When("degenerate arcs are recorded", [] {})
            .Then("each is refused as DegenerateShape and nothing is recorded",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      const float nan = std::numeric_limits<float>::quiet_NaN();
                      constexpr Point2F c{.x = 10, .y = 10};
                      mdux::spec::Checks checks;
                      const auto expectRefused = [&](core::ResultVoid<DrawError> r, std::string_view what) {
                          checks.expect(refused(r, what) == DrawError::DegenerateShape, std::string{what});
                      };
                      expectRefused(list.addArc(c, 0.0F, 0.0F, 0.0F, 90.0F, white), "zero radius");
                      expectRefused(list.addArc(c, 10.0F, 0.0F, 0.0F, 90.0F, white), "zero thickness");
                      expectRefused(list.addArc(c, 10.0F, 11.0F, 0.0F, 90.0F, white), "thickness above radius");
                      expectRefused(list.addArc(c, 10.0F, 2.0F, 0.0F, 0.0F, white), "zero sweep");
                      expectRefused(list.addArc(c, 10.0F, 2.0F, 0.0F, 360.5F, white), "more than a turn");
                      expectRefused(list.addArc(c, 10.0F, 2.0F, 0.0F, -361.0F, white), "more than a turn back");
                      expectRefused(list.addArc(c, 10.0F, 2.0F, nan, 90.0F, white), "NaN start");
                      expectRefused(list.addArc({.x = nan, .y = 0}, 10.0F, 2.0F, 0.0F, 90.0F, white), "NaN centre");
                      expectRefused(list.addRing(c, -4.0F, 2.0F, white), "negative ring radius");
                      expectRefused(list.addRing({.x = 1e8F, .y = 1e8F}, 1.0F, 1.0F, white),
                                    "a disc smaller than float's spacing at its centre collapses to a point");
                      checks.expect(untouched(list), "nothing recorded");
                      checks.raise();
                  })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Clip
// ---------------------------------------------------------------------------

const mdux::spec::Register clipToNarrows{
    "clipTo() sets a first clip, then narrows it to the overlap", "evidence-unit", [] {
        return speclab::Test("draw-clip-to-narrows")
            .Given("a list with no clip", [] {})
            .When("a parent clip and then an overlapping child clip are applied", [] {})
            .Then("the parent is set, and then the intersection is in force",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.clipTo({.x = 10, .y = 10, .width = 30, .height = 20}), "parent");
                      mdux::spec::Checks checks;
                      checks.expect(list.clip() == core::Rect{.x = 10, .y = 10, .width = 30, .height = 20},
                                    "the parent is the clip");
                      requireAdded(list.clipTo({.x = 0, .y = 20, .width = 25, .height = 40}), "child");
                      checks.expect(list.clip() == core::Rect{.x = 10, .y = 20, .width = 15, .height = 10},
                                    "the child is narrowed to the parent");
                      requireAdded(list.addSolidRect({.x = 0, .y = 0, .width = 5, .height = 5}, white), "a rect");
                      checks.expect(list.commands()[0].clip == list.clip(), "the command carries the narrowed clip");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register clipToEmptyRefused{
    "A clip that leaves nothing visible is refused and the clip in force is kept", "evidence-unit", [] {
        return speclab::Test("draw-clip-to-empty")
            .Given("a list clipped to (10, 10) 30x20", [] {})
            .When("a disjoint, an empty and a negative clip are applied", [] {})
            .Then("each is refused as EmptyClip, and the clip is unchanged rather than cleared",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      constexpr core::Rect parent{.x = 10, .y = 10, .width = 30, .height = 20};
                      requireAdded(list.clipTo(parent), "parent");
                      mdux::spec::Checks checks;
                      // The hazard this refusal closes: an empty intersection written as a Rect is
                      // the default Rect, which means "no clip" - content would draw everywhere.
                      checks.expect(refused(list.clipTo({.x = 40, .y = 10, .width = 5, .height = 5}), "edge-adjacent") ==
                                        DrawError::EmptyClip,
                                    "touching only along an edge is no overlap");
                      checks.expect(refused(list.clipTo({.x = 100, .y = 100, .width = 5, .height = 5}), "disjoint") ==
                                        DrawError::EmptyClip,
                                    "a disjoint clip");
                      checks.expect(refused(list.clipTo({.x = 12, .y = 12, .width = 0, .height = 5}), "empty") ==
                                        DrawError::EmptyClip,
                                    "an empty clip");
                      checks.expect(refused(list.clipTo({.x = std::numeric_limits<core::Px>::max(), .y = 12, .width = 1,
                                                         .height = 5}),
                                            "far edge past INT32_MAX") == DrawError::EmptyClip,
                                    "a clip whose far edge no scissor can express");
                      checks.expect(refused(list.clipTo({.x = -1, .y = 12, .width = 50, .height = 5}), "negative") ==
                                        DrawError::EmptyClip,
                                    "a clip left of the surface");
                      checks.expect(list.clip() == parent, "the parent clip is still in force");
                      checks.raise();
                  })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Opacity
// ---------------------------------------------------------------------------

const mdux::spec::Register applyOpacityExact{
    "applyOpacity() keeps alpha at 255, removes it at 0, and rounds in between", "evidence-unit", [] {
        return speclab::Test("draw-apply-opacity")
            .Given("colours of several alphas", [] {})
            .When("opacity is applied", [] {})
            .Then("the ends are exact and only alpha changes",
                  [] {
                      static_assert(applyOpacity(translucent, 255) == translucent);
                      mdux::spec::Checks checks;
                      for (int a = 0; a <= 255; ++a) {
                          const core::ColorRgba8 c{.r = 1, .g = 2, .b = 3, .a = static_cast<std::uint8_t>(a)};
                          checks.expect(applyOpacity(c, 255) == c, std::format("alpha {} unchanged at 255", a));
                          checks.expect(applyOpacity(c, 0).a == 0, std::format("alpha {} removed at 0", a));
                      }
                      checks.expect(applyOpacity(white, 128).a == 128, "255 at 128 is 128");
                      checks.expect(applyOpacity(translucent, 128).a == 100, "200 at 128 is 100.39, so 100");
                      checks.expect(applyOpacity(white, 77).a == 77, "255 at 77 is 77");
                      const core::ColorRgba8 half = applyOpacity(translucent, 128);
                      checks.expect(half.r == 10 && half.g == 20 && half.b == 30, "colour channels are untouched");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register opacityScalesPrimitives{
    "setOpacity() scales every subsequent primitive's alpha, and reset() and rollback() restore it",
    "evidence-unit", [] {
        return speclab::Test("draw-set-opacity")
            .Given("a list at full opacity", [] {})
            .When("opacity is set to 128 and every kind of primitive is recorded", [] {})
            .Then("each vertex carries the scaled alpha, and the opacity is restored afterwards",
                  [] {
                      Roomy storage;
                      DrawList list = created(storage);
                      mdux::spec::Checks checks;
                      checks.expect(list.opacity() == 255, "opaque by default");
                      const DrawList::Marker before = list.mark();
                      list.setOpacity(128);
                      requireAdded(list.addSolidRect({.x = 0, .y = 0, .width = 4, .height = 4}, white), "rect");
                      requireAdded(list.addRect({.x = 0, .y = 0, .width = 4, .height = 4}, white,
                                                DrawMode::CoverageR8, UvRect{.u0 = 0, .v0 = 0, .u1 = 1, .v1 = 1}),
                                   "textured rect");
                      requireAdded(list.addSolidQuad({Point2F{.x = 0, .y = 0}, Point2F{.x = 4, .y = 0},
                                                      Point2F{.x = 4, .y = 4}, Point2F{.x = 0, .y = 4}},
                                                     white),
                                   "quad");
                      requireAdded(list.addLine({.x = 0, .y = 0}, {.x = 9, .y = 0}, 1.0F, white), "line");
                      requireAdded(list.addRoundedRect({.x = 0, .y = 0, .width = 8, .height = 8}, 2, white), "rounded");
                      requireAdded(list.addBorder({.x = 0, .y = 0, .width = 8, .height = 8}, 2, 1, white), "border");
                      requireAdded(list.addArc({.x = 9, .y = 9}, 5.0F, 1.0F, 0.0F, 45.0F, white), "arc");
                      checks.expect(std::ranges::all_of(list.vertices(),
                                                        [](const UiVertex& v) { return colorOf(v).a == 128; }),
                                    "every vertex of every primitive has alpha 128");

                      requireAdded(list.rollback(before), "rollback");
                      checks.expect(list.opacity() == 255, "rollback restores the opacity the marker saw");
                      list.setOpacity(10);
                      list.reset();
                      checks.expect(list.opacity() == 255, "reset restores full opacity");
                      checks.raise();
                  })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Toolchain independence
// ---------------------------------------------------------------------------

/// FNV-1a over the bytes of every vertex a list holds.
[[nodiscard]] std::uint64_t vertexDigest(const DrawList& list) noexcept {
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (const UiVertex& v : list.vertices()) {
        for (const std::uint8_t byte : std::bit_cast<std::array<std::uint8_t, sizeof(UiVertex)>>(v)) {
            hash = (hash ^ byte) * 0x100000001b3ULL;
        }
    }
    return hash;
}

const mdux::spec::Register tessellationIsToolchainIndependent{
    "Tessellated vertices are the same bits on every toolchain", "determinism", [] {
        return speclab::Test("draw-tessellation-bits")
            .Given("one of each curved primitive, at awkward angles and sizes", [] {})
            .When("they are recorded", [] {})
            .Then("the digest of their vertex bytes is the pinned one",
                  [] {
                      // The pin is the claim ADR-029 decision 2 makes: the sines and cosines are this
                      // module's own IEEE arithmetic, so MSVC, GCC and Clang - on x86-64 and on arm64 -
                      // produce the same float in every vertex. A libm call, an FMA contraction or a
                      // reordered sum would move a last bit somewhere and change this digest on the leg
                      // that did it. Changing the tessellation changes it too, deliberately: update the
                      // pin in the same diff, and say why.
                      Roomy storage;
                      DrawList list = created(storage);
                      requireAdded(list.addRoundedRect({.x = 3, .y = 5, .width = 41, .height = 27}, 9, translucent),
                                   "rounded");
                      requireAdded(list.addBorder({.x = 7, .y = 2, .width = 33, .height = 61}, 13, 5, translucent),
                                   "border");
                      requireAdded(list.addLine({.x = 1.25F, .y = 7.5F}, {.x = 93.0F, .y = 41.75F}, 2.5F, translucent),
                                   "line");
                      requireAdded(list.addArc({.x = 61.5F, .y = 40.25F}, 37.0F, 6.5F, -137.3F, 271.9F, translucent),
                                   "arc");
                      requireAdded(list.addRing({.x = 100.0F, .y = 100.0F}, 81.0F, 3.0F, translucent), "ring");
                      constexpr std::uint64_t pinned = 0x020ef9d4d20798e8ULL;
                      const std::uint64_t digest = vertexDigest(list);
                      Assertions::require(digest == pinned, "digest {:#018x}, pinned {:#018x}", digest, pinned);
                  })
            .Execute();
    }};

}  // namespace
