// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-11-30
//
// MduX — tests/render
// Role: The primitives #397 added to mdux.draw, rendered under lavapipe and compared pixel by pixel.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-029 Draw primitives by tessellation
// LLM: Read ADR-029 and the primitive section of include/mdux/draw/Draw.cppm. Only the half-pixel edge band may be
//      fill-or-background; widening that band would hide tessellation errors.
//
// ## What the expectation is, for a shape that is not a rectangle
//
// `PixelExpectation.hpp` describes a frame as rectangles, which is exact for axis-aligned geometry
// and cannot describe a curve. A golden image is no answer - `PixelExpectation.hpp` says why - so a
// curved primitive's expectation here is still code: the **ideal** shape's signed distance,
// evaluated at every pixel centre, which a reviewer can read as a sentence ("a 40x30 rectangle at
// (6, 6) with corners of radius 8").
//
// Each pixel is then classified, and every class is asserted:
//
// - centre at least half a pixel inside the ideal shape: the fill colour, exactly;
// - centre at least half a pixel outside it: the background, exactly;
// - centre within half a pixel of the ideal edge: the fill **or** the background, and nothing else.
//
// The middle band is the only freedom, and it is the freedom tessellation needs: a chord lies up to
// `r * (1 - cos(pi / 32))` inside its arc (0.12 px at the radii used here), and lavapipe snaps
// vertices to 1/256 px. Neither can move a pixel centre that is half a pixel from the ideal edge
// across the drawn one. Along an integer straight edge every centre is exactly half a pixel away,
// so the band is empty there and those edges are compared exactly - which is the property that
// makes a rounded rectangle's sides indistinguishable from `addSolidRect()`'s.
//
// The third rule is the one that catches stray geometry: a pixel of any other colour anywhere fails,
// including in the band. Under a translucent fill it also catches a double blend - two triangles of
// one primitive covering the same pixel would leave it darker or lighter than the single blend
// expected, and the fill, the background and nothing else is what the classification allows.

#include <cstddef>
#include <cstdint>

#include <vulkan/vulkan.h>

import std;
import mdux.core.result;
import mdux.core.units;
import mdux.draw;
import mdux.render.offscreen;
import mdux.render.vulkan;
import mdux.shader.schema;
import mdux.shader.generated.mdux_ui;
import mdux.test;

#include "../framework/MduXTest.hpp"
#include "HeadlessDevice.hpp"
#include "PixelExpectation.hpp"

namespace {

using namespace mdux::render;
namespace core = mdux::core;
namespace draw = mdux::draw;
using mdux::test::compare;
using mdux::test::ExpectedImage;
using mdux::test::sharedDevice;
using mdux::test::toHex;

constexpr core::Extent2D surface{.width = 64, .height = 48};
constexpr core::ColorRgba8 background{.r = 0, .g = 0, .b = 0, .a = 255};
constexpr core::ColorRgba8 amber{.r = 255, .g = 176, .b = 0, .a = 255};
constexpr core::ColorRgba8 white{.r = 255, .g = 255, .b = 255, .a = 255};
/// White at opacity 128 over opaque black: 128/255 of full scale, which is 128 exactly.
constexpr core::ColorRgba8 halfGrey{.r = 128, .g = 128, .b = 128, .a = 255};

struct Frame {
    std::array<draw::UiVertex, 512> vertices{};
    std::array<draw::Index, 1024> indices{};
    std::array<draw::DrawCommand, 4> commands{};

    [[nodiscard]] static constexpr draw::DrawBudget budget() noexcept {
        return draw::DrawBudget{.maxVertices = 512, .maxIndices = 1024, .maxCommands = 4};
    }
};

struct RecordContext {
    UiRenderer* renderer;
    const draw::DrawList* list;
};

void recordFrame(VkCommandBuffer commandBuffer, void* context) {
    auto* recording = static_cast<RecordContext*>(context);
    static_cast<void>(recording->renderer->record(commandBuffer, *recording->list));
}

/// Renders whatever `build` records into a fresh list, and returns the read-back pixels.
template <typename Build>
[[nodiscard]] std::vector<core::ColorRgba8> render(Build&& build) {
    const auto& gpu = sharedDevice();
    auto target = OffscreenTarget::create(gpu.device(), gpu.physicalDevice(), surface, gpu.queueFamilyIndex());
    REQUIRE(target.has_value());

    VulkanRenderContext context;
    context.device = gpu.device();
    context.physicalDevice = gpu.physicalDevice();
    context.renderPass = target->renderPass();
    context.queue = gpu.queue();
    context.queueFamilyIndex = gpu.queueFamilyIndex();
    context.viewport = surface;

    auto renderer = UiRenderer::create(context, mdux::shader::generated::mdux_ui::package(), Frame::budget());
    REQUIRE(renderer.has_value());

    static Frame frame;
    auto list = draw::DrawList::create(frame.vertices, frame.indices, frame.commands, Frame::budget());
    REQUIRE(list.has_value());
    build(*list);

    RecordContext recording{.renderer = &*renderer, .list = &*list};
    auto pixels = target->renderAndRead(gpu.queue(), background, recordFrame, &recording);
    REQUIRE(pixels.has_value());
    // The span reads the target's own readback memory, which dies with the target: copy it out.
    return std::vector<core::ColorRgba8>{pixels->begin(), pixels->end()};
}

/// What `compareShape()` found. Empty `message` means every pixel was in its class.
struct ShapeDiff {
    std::size_t inside{0};
    std::size_t outside{0};
    std::size_t band{0};
    std::size_t wrong{0};
    std::string message;

    [[nodiscard]] bool matched() const noexcept { return wrong == 0; }
};

/**
 * @brief Classifies every pixel by `distance` at its centre and checks it against its class.
 *
 * `distance(x, y)` is the ideal shape's signed distance in pixels, negative inside. See the file
 * comment for the three classes.
 */
template <typename Distance>
[[nodiscard]] ShapeDiff compareShape(std::span<const core::ColorRgba8> actual, core::ColorRgba8 fill,
                                     Distance&& distance, std::size_t reportLimit = 8) {
    ShapeDiff diff;
    std::string listed;
    for (core::Px y = 0; y < surface.height; ++y) {
        for (core::Px x = 0; x < surface.width; ++x) {
            const double d = distance(static_cast<double>(x) + 0.5, static_cast<double>(y) + 0.5);
            const core::ColorRgba8 got =
                actual[(static_cast<std::size_t>(y) * static_cast<std::size_t>(surface.width)) +
                       static_cast<std::size_t>(x)];
            bool ok = false;
            std::string_view want;
            if (d <= -0.5) {
                ++diff.inside;
                ok = got == fill;
                want = "the fill";
            } else if (d >= 0.5) {
                ++diff.outside;
                ok = got == background;
                want = "the background";
            } else {
                ++diff.band;
                ok = got == fill || got == background;
                want = "the fill or the background";
            }
            if (!ok) {
                ++diff.wrong;
                if (diff.wrong <= reportLimit) {
                    listed += std::format("\n  ({}, {}) at distance {:.3f}: expected {}, actual {}", x, y, d, want,
                                          toHex(got));
                }
            }
        }
    }
    if (diff.wrong != 0) {
        diff.message = std::format("{} pixels out of class (fill {}):{}", diff.wrong, toHex(fill), listed);
    }
    return diff;
}

/// Signed distance to a rectangle from (left, top) to (right, bottom) with corners of `radius`.
[[nodiscard]] double roundedBox(double px, double py, double left, double top, double right, double bottom,
                                double radius) noexcept {
    const double qx = std::fabs(px - ((left + right) / 2.0)) - (((right - left) / 2.0) - radius);
    const double qy = std::fabs(py - ((top + bottom) / 2.0)) - (((bottom - top) / 2.0) - radius);
    const double outside = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0));
    const double inside = std::min(std::max(qx, qy), 0.0);
    return outside + inside - radius;
}

/// Signed distance to an annulus about (cx, cy) between `inner` and `outer`.
[[nodiscard]] double annulus(double px, double py, double cx, double cy, double inner, double outer) noexcept {
    const double r = std::hypot(px - cx, py - cy);
    return std::max(r - outer, inner - r);
}

}  // namespace

TEST_CASE("A rounded rectangle covers its rectangle but its corners, exactly along its edges", "pixel") {
    constexpr core::Rect box{.x = 6, .y = 6, .width = 40, .height = 30};
    const auto pixels = render([&](draw::DrawList& list) { REQUIRE(list.addRoundedRect(box, 8, amber).has_value()); });

    const ShapeDiff diff = compareShape(pixels, amber, [](double x, double y) {
        return roundedBox(x, y, 6.0, 6.0, 46.0, 36.0, 8.0);
    });
    CHECK_MESSAGE(diff.matched(), diff.message);
    CHECK(diff.inside > 1000);
    CHECK(diff.outside > 1000);
    // The pixel just inside each corner's square is outside the arc: a corner was really cut.
    CHECK(pixels[(6 * 64) + 6] == background);
    CHECK(pixels[(20 * 64) + 6] == amber);
}

TEST_CASE("A border is drawn inside its rectangle and leaves the middle untouched", "pixel") {
    constexpr core::Rect box{.x = 6, .y = 6, .width = 40, .height = 30};
    const auto pixels =
        render([&](draw::DrawList& list) { REQUIRE(list.addBorder(box, 10, 3, amber).has_value()); });

    const ShapeDiff diff = compareShape(pixels, amber, [](double x, double y) {
        const double outer = roundedBox(x, y, 6.0, 6.0, 46.0, 36.0, 10.0);
        const double inner = roundedBox(x, y, 9.0, 9.0, 43.0, 33.0, 7.0);
        return std::max(outer, -inner);
    });
    CHECK_MESSAGE(diff.matched(), diff.message);
    CHECK(diff.inside > 150);
    CHECK(pixels[(20 * 64) + 26] == background);
}

TEST_CASE("Lines cover their width along their length, exactly when axis-aligned", "pixel") {
    const auto pixels = render([](draw::DrawList& list) {
        REQUIRE(list.addLine({.x = 4, .y = 44}, {.x = 40, .y = 44}, 2.0F, amber).has_value());
        REQUIRE(list.addLine({.x = 6, .y = 38}, {.x = 58, .y = 6}, 3.0F, amber).has_value());
    });

    const auto segment = [](double px, double py, double ax, double ay, double bx, double by, double width) {
        const double dx = bx - ax;
        const double dy = by - ay;
        const double length = std::hypot(dx, dy);
        const double along = (((px - ax) * dx) + ((py - ay) * dy)) / length;
        const double across = std::fabs(((px - ax) * dy) - ((py - ay) * dx)) / length;
        return std::max(across - (width / 2.0), std::max(-along, along - length));
    };
    const ShapeDiff diff = compareShape(pixels, amber, [&](double x, double y) {
        return std::min(segment(x, y, 4.0, 44.0, 40.0, 44.0, 2.0), segment(x, y, 6.0, 38.0, 58.0, 6.0, 3.0));
    });
    CHECK_MESSAGE(diff.matched(), diff.message);
    // The horizontal line's band is empty: rows 43 and 44, columns 4 to 39, and nothing else.
    for (core::Px x = 0; x < 64; ++x) {
        const bool covered = x >= 4 && x < 40;
        CHECK(pixels[(43 * 64) + static_cast<std::size_t>(x)] == (covered ? amber : background));
        CHECK(pixels[(42 * 64) + static_cast<std::size_t>(x)] == background);
        CHECK(pixels[(45 * 64) + static_cast<std::size_t>(x)] == background);
    }
}

TEST_CASE("An arc covers its band between its two angles and nowhere else", "pixel") {
    // A quarter from +x clockwise to +y: the lower-right quadrant on screen.
    const auto pixels = render([](draw::DrawList& list) {
        REQUIRE(list.addArc({.x = 20, .y = 10}, 30.0F, 8.0F, 0.0F, 90.0F, amber).has_value());
    });

    const ShapeDiff diff = compareShape(pixels, amber, [](double x, double y) {
        const double wedge = std::max(20.0 - x, 10.0 - y);
        return std::max(annulus(x, y, 20.0, 10.0, 22.0, 30.0), wedge);
    });
    CHECK_MESSAGE(diff.matched(), diff.message);
    CHECK(diff.inside > 200);
}

TEST_CASE("A translucent ring and disc blend once, with no seam drawn twice", "pixel") {
    // Opacity 128 over opaque black is 128 exactly - and any pixel two triangles both covered would
    // be blended twice and come out at 192, which the classification refuses.
    const auto pixels = render([](draw::DrawList& list) {
        list.setOpacity(128);
        REQUIRE(list.addRing({.x = 16, .y = 24}, 14.0F, 5.0F, white).has_value());
        REQUIRE(list.addRing({.x = 46, .y = 24}, 14.0F, 14.0F, white).has_value());
    });

    const ShapeDiff diff = compareShape(pixels, halfGrey, [](double x, double y) {
        return std::min(annulus(x, y, 16.0, 24.0, 9.0, 14.0), annulus(x, y, 46.0, 24.0, 0.0, 14.0));
    });
    CHECK_MESSAGE(diff.matched(), diff.message);
    CHECK(diff.inside > 600);
}

TEST_CASE("A translucent rounded rectangle and border blend once across their triangles", "pixel") {
    const auto pixels = render([](draw::DrawList& list) {
        list.setOpacity(128);
        REQUIRE(list.addRoundedRect({.x = 2, .y = 2, .width = 28, .height = 44}, 12, white).has_value());
        REQUIRE(list.addBorder({.x = 34, .y = 2, .width = 28, .height = 44}, 9, 4, white).has_value());
    });

    const ShapeDiff diff = compareShape(pixels, halfGrey, [](double x, double y) {
        const double fill = roundedBox(x, y, 2.0, 2.0, 30.0, 46.0, 12.0);
        const double border = std::max(roundedBox(x, y, 34.0, 2.0, 62.0, 46.0, 9.0),
                                       -roundedBox(x, y, 38.0, 6.0, 58.0, 42.0, 5.0));
        return std::min(fill, border);
    });
    CHECK_MESSAGE(diff.matched(), diff.message);
    CHECK(diff.inside > 900);
}

TEST_CASE("A nested clip confines drawing to the overlap of the two clips, exactly", "pixel") {
    constexpr core::Rect parent{.x = 8, .y = 4, .width = 40, .height = 30};
    constexpr core::Rect child{.x = 20, .y = 16, .width = 40, .height = 30};
    const auto pixels = render([&](draw::DrawList& list) {
        REQUIRE(list.clipTo(parent).has_value());
        REQUIRE(list.clipTo(child).has_value());
        REQUIRE(list.addSolidRect({.x = 0, .y = 0, .width = 64, .height = 48}, amber).has_value());
    });

    ExpectedImage expected{surface, background};
    expected.paint(core::Rect{.x = 20, .y = 16, .width = 28, .height = 18}, amber);
    const auto diff = compare(expected, pixels);
    CHECK_MESSAGE(diff.matched(), diff.message);
}

TEST_CASE("A rounded rectangle with the wrong radius fails its classification", "pixel") {
    // The sensitivity claim for the band rule, demonstrated: a corner of radius 5 where the
    // expectation says 8 leaves pixels the ideal shape puts outside painted, and the half-pixel band
    // does not absorb a difference that large. Without this, a classification loose enough to pass
    // anything would look exactly like one that works.
    constexpr core::Rect box{.x = 6, .y = 6, .width = 40, .height = 30};
    const auto pixels = render([&](draw::DrawList& list) { REQUIRE(list.addRoundedRect(box, 5, amber).has_value()); });

    const ShapeDiff diff = compareShape(pixels, amber, [](double x, double y) {
        return roundedBox(x, y, 6.0, 6.0, 46.0, 36.0, 8.0);
    });
    CHECK(!diff.matched());
    CHECK(diff.message.find("expected the background") != std::string::npos);
}
