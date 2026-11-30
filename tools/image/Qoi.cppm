// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-05
//
// MduX — mdux.tools.qoi
// Role: Host-only, dependency-free QOI decoder used by mdux-imagebake.
// Zone: host-tool | Alloc: unrestricted | Throws: never
// Compliance: ADR-004 Trust zones in C++ (host-tools zone)
// Compliance: ADR-007 Evidence pipeline doctrine
// LLM: Read Qoi.cpp's decode() before changing limits. The maximum decoded pixel count bounds host memory per image;
//      raising it without a test lets a crafted header request gigabytes.

module;

export module mdux.tools.qoi;

import std;
import mdux.core.result;

export namespace mdux::tools::qoi {

/// Maximum decoded pixel count: 4096 squared RGBA8 pixels, or 64 MiB.
inline constexpr std::uint64_t maxDecodedPixels = 4'096u * 4'096u;

enum class DecodeError : std::uint8_t {
    Truncated,
    BadMagic,
    ZeroExtent,
    UnsupportedChannels,
    UnsupportedColorSpace,
    SizeOverflow,
    BadEndMarker,
    TruncatedChunk,
    RunExceedsImage,
    TrailingChunkData,
};

[[nodiscard]] std::string_view describe(DecodeError error) noexcept;

struct Image {
    std::uint32_t          width{0};
    std::uint32_t          height{0};
    std::uint8_t           sourceChannels{0};
    std::uint8_t           colorSpace{0};
    std::vector<std::byte> rgba;
};

/** @brief Decodes a complete QOI stream to straight-alpha, row-major RGBA8. */
[[nodiscard]] mdux::core::Result<Image, DecodeError> decode(std::span<const std::byte> bytes) noexcept;

}  // namespace mdux::tools::qoi
