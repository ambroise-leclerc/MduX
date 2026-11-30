// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-01
//
// MduX — tests/verify
// Role: A framebuffer a scenario paints by hand, so a check can be exercised with no GPU.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (test-only; the library allocates, this may)
// Compliance: ADR-014 What rendered-truth verification checks, and what it cannot
// LLM: A hand-painted RGBA framebuffer so checks run without a GPU (ADR-014 decision 1). It uses std::vector on
//      purpose; keep its row stride and extent consistent with what the framebuffer view expects.
//
// ADR-014 decision 1 says a framebuffer is an array, so a unit test paints a rectangle into one and
// asserts that `GoldenBounds` passes, then moves it by a pixel and asserts that it fails. This is
// that array. It is deliberately the only fixture machinery in this suite: everything else a
// scenario needs is a compiled screen, a golden entry or a run of records, all of which are plain
// data a scenario writes out where a reader can see it.
//
// A `std::vector` rather than the caller-owned storage the governed zone insists on. The rule
// ADR-004 states is about the library, and inverting it here would only mean sizing an array from
// numbers a scenario would then have to repeat.

#ifndef MDUX_TESTS_VERIFY_SYNTHETICFRAME_HPP
#define MDUX_TESTS_VERIFY_SYNTHETICFRAME_HPP

namespace mdux::test::verify {

/// A tightly packed RGBA8 image, painted rectangle by rectangle.
class Canvas {
public:
    Canvas(mdux::core::Px width, mdux::core::Px height, mdux::core::ColorRgba8 ground)
        : width_{width}, height_{height}, ground_{ground}, pixels_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), ground) {}

    /// Paints `rect` in `colour`, clipped to the image so a scenario can deliberately overflow.
    void fill(mdux::medui::NodeRect rect, mdux::core::ColorRgba8 colour) {
        for (mdux::core::Px y = rect.y; y < rect.y + rect.height; ++y) {
            for (mdux::core::Px x = rect.x; x < rect.x + rect.width; ++x) {
                set(x, y, colour);
            }
        }
    }

    void set(mdux::core::Px x, mdux::core::Px y, mdux::core::ColorRgba8 colour) {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) {
            return;
        }
        pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)] = colour;
    }

    /// The colour at (x, y), or the ground for a coordinate outside the image.
    ///
    /// So a scenario can blend a glyph over whatever the previous one left, which is what the draw
    /// path does and therefore what an overlapping run's frame actually holds.
    [[nodiscard]] mdux::core::ColorRgba8 at(mdux::core::Px x, mdux::core::Px y) const noexcept {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) {
            return ground_;
        }
        return pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
    }

    [[nodiscard]] std::span<const mdux::core::ColorRgba8> pixels() const noexcept {
        return pixels_;
    }

    /// The view the checks take. Throws rather than returning a `Result`: a fixture that cannot
    /// describe its own image is a broken scenario, not a verification outcome.
    [[nodiscard]] mdux::verify::FramebufferView view() const {
        auto made = mdux::verify::FramebufferView::createPacked(pixels_, width_, height_);
        if (!made.has_value()) {
            speclab::core::Assertions::fail(std::format("the synthetic frame was refused: {}", mdux::verify::describe(made.error())));
        }
        return *made;
    }

private:
    mdux::core::Px                      width_{0};
    mdux::core::Px                      height_{0};
    mdux::core::ColorRgba8              ground_{};
    std::vector<mdux::core::ColorRgba8> pixels_;
};

/// The quantised colour a token resolves to, which is what a correct frame actually carries.
///
/// Through the governed table and the governed quantisation rather than four numbers written into a
/// scenario: an expectation carrying its own copy of a colour would keep passing while the table
/// moved, which is one of the two regressions this suite exists to catch.
[[nodiscard]] inline mdux::core::ColorRgba8 tintOf(std::string_view token) {
    const auto resolved = mdux::medui::resolveColorToken(token);
    speclab::core::Assertions::require(resolved.has_value(), "the governed table does not define {}", token);
    return mdux::medui::quantise(*resolved);
}

/// A v1 run record: glyph index, then x, then y, little-endian, six bytes.
///
/// Written out here rather than memcpy'd over a struct for `decodeRecord()`'s reason: the sidecar's
/// byte order is a contract, and a fixture that inherited the host's would make a byte-order defect
/// invisible to every scenario built on it.
[[nodiscard]] inline std::array<std::byte, 6> record(std::uint16_t glyph, std::int16_t x, std::int16_t y) {
    const auto ux = static_cast<std::uint16_t>(x);
    const auto uy = static_cast<std::uint16_t>(y);
    return std::array<std::byte, 6>{static_cast<std::byte>(glyph & 0xFFU),
                                    static_cast<std::byte>((glyph >> 8) & 0xFFU),
                                    static_cast<std::byte>(ux & 0xFFU),
                                    static_cast<std::byte>((ux >> 8) & 0xFFU),
                                    static_cast<std::byte>(uy & 0xFFU),
                                    static_cast<std::byte>((uy >> 8) & 0xFFU)};
}

/// Concatenates records into the sidecar bytes a run addresses.
[[nodiscard]] inline std::vector<std::byte> runOf(std::span<const std::array<std::byte, 6>> records) {
    std::vector<std::byte> bytes;
    for (const std::array<std::byte, 6>& one : records) {
        bytes.insert(bytes.end(), one.begin(), one.end());
    }
    return bytes;
}

}  // namespace mdux::test::verify

#endif  // MDUX_TESTS_VERIFY_SYNTHETICFRAME_HPP
