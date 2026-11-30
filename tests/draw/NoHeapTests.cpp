// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-11-30
//
// MduX — tests/draw
// Role: Layer 1 of the no-heap property for `mdux.draw` (#397): recording every primitive, on its accepted and its
//       refused paths, makes no `operator new` call.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone: std only, no allocation)
// Compliance: ADR-029 Draw primitives by tessellation
// LLM: Layer 1 of mdux.draw no-heap (#397, ADR-029); read tests/framework/CountingAllocations.hpp first. Keep the
//      deliberate-allocation scenario, or a broken interposition passes every case on a counter that never moves.
//
// The tessellated primitives build their vertices and indices in fixed-size arrays on the stack
// before handing them to the list, so a frame's cost is the caller's storage and nothing else. That
// is easy to break silently - a `std::vector` scratch in a tessellator would pass every geometry
// test - so this binary replaces the global `operator new` family and measures it.
//
// `tests/framework/CountingAllocations.hpp` says what the interposition catches and what it does
// not; `draw.noheap.symbolScan` is layer 2, over MduXCore's `/draw/` objects.

import std;
import speclab;
import mdux.core.result;
import mdux.core.units;
import mdux.draw;

#include "../framework/SpecLabBridge.hpp"

// The interposition itself. Included by exactly one translation unit in this binary.
#include "../framework/CountingAllocations.hpp"

namespace {

namespace draw = mdux::draw;
namespace core = mdux::core;

constexpr core::ColorRgba8 white{.r = 255, .g = 255, .b = 255, .a = 255};

/// Storage for a frame, at namespace scope so constructing it is not an allocation either.
struct Frame {
    std::array<draw::UiVertex, 1024> vertices{};
    std::array<draw::Index, 2048> indices{};
    std::array<draw::DrawCommand, 8> commands{};
};

Frame frame;

/// Records one of each primitive under a nested clip and an opacity, then each refusal.
/// Returns how many calls succeeded, so the caller can tell the paths were really taken.
[[nodiscard]] int recordEverything(draw::DrawList& list) noexcept {
    int recorded = 0;
    const auto count = [&](mdux::core::ResultVoid<draw::DrawError> r) {
        if (r.has_value()) {
            ++recorded;
        }
    };
    count(list.clipTo({.x = 0, .y = 0, .width = 200, .height = 200}));
    count(list.clipTo({.x = 10, .y = 10, .width = 100, .height = 100}));
    list.setOpacity(128);
    count(list.addLine({.x = 1, .y = 2}, {.x = 40, .y = 30}, 2.0F, white));
    count(list.addRoundedRect({.x = 0, .y = 0, .width = 40, .height = 20}, 6, white));
    count(list.addBorder({.x = 0, .y = 0, .width = 40, .height = 20}, 6, 2, white));
    count(list.addArc({.x = 50, .y = 50}, 30.0F, 6.0F, -90.0F, 271.5F, white));
    count(list.addRing({.x = 50, .y = 50}, 30.0F, 30.0F, white));

    // The refused paths, which return before recording and must not allocate a message either.
    count(list.clipTo({.x = 500, .y = 500, .width = 5, .height = 5}));
    count(list.addLine({.x = 1, .y = 1}, {.x = 1, .y = 1}, 2.0F, white));
    count(list.addRoundedRect({.x = 0, .y = 0, .width = 4, .height = 4}, 3, white));
    count(list.addBorder({.x = 0, .y = 0, .width = 4, .height = 4}, 0, 3, white));
    count(list.addArc({.x = 0, .y = 0}, 5.0F, 6.0F, 0.0F, 90.0F, white));
    return recorded;
}

}  // namespace

const mdux::spec::Register theCounterMoves{
    "The allocation counter moves when something allocates",
    "noheap",
    [] {
        return speclab::Test("draw-noheap-selftest")
            .Given("the interposed operator new", [] {})
            .When("a deliberate allocation is made", [] {})
            .Then("the counter records it",
                  [] {
                      // Without this scenario the file would be a test that cannot fail: if the
                      // interposition ever stopped taking effect, every scenario would pass on it.
                      mdux::spec::Checks checks;
                      const std::size_t before = allocations();
                      auto* volatile    leaked = new std::array<std::byte, 64>{};
                      const std::size_t after  = allocations();
                      delete leaked;
                      checks.expect(after > before, std::format("the counter moved, {} then {}", before, after));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register primitivesAllocateNothing{
    "Recording every primitive, accepted or refused, allocates nothing",
    "noheap",
    [] {
        return speclab::Test("draw-noheap-primitives")
            .Given("a list over static storage", [] {})
            .When("every primitive is recorded, rolled back and recorded again", [] {})
            .Then("not one allocation happens after construction",
                  [] {
                      mdux::spec::Checks checks;
                      auto list = draw::DrawList::create(
                          frame.vertices, frame.indices, frame.commands,
                          draw::DrawBudget{.maxVertices = 1024, .maxIndices = 2048, .maxCommands = 8});
                      speclab::core::Assertions::require(list.has_value(), "the list was created");

                      const std::size_t before = allocations();
                      const draw::DrawList::Marker start = list->mark();
                      const int first = recordEverything(*list);
                      const bool rolledBack = list->rollback(start).has_value();
                      const int second = recordEverything(*list);
                      list->reset();
                      const std::size_t after = allocations();

                      checks.expect(after == before, std::format("{} allocations", after - before));
                      // Seven calls succeed and five are refused, each time - so both paths ran.
                      checks.expect(first == 7 && second == 7,
                                    std::format("seven recorded each time, got {} and {}", first, second));
                      checks.expect(rolledBack, "the rollback was accepted");
                      checks.raise();
                  })
            .Execute();
    }};
