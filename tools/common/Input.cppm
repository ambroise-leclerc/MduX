// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-14
//
// MduX — mdux.tools.input
// Role: Host input reader seam for request-owned, confined source snapshots.
// Zone: host-tool | Alloc: unrestricted | Throws: allowed
// LLM: Read readInput() in tools/medui/Compile.cpp, its only consumer. An empty optional means refused or unreadable;
//      returning partial bytes instead would let mdux-preview compile a source outside its confined snapshot.

module;

export module mdux.tools.input;
import std;
export namespace mdux::tools {
/// Reads an input as owned bytes. An absent result means the input was refused or unreadable.
using InputReader = std::function<std::optional<std::vector<std::byte>>(const std::filesystem::path&)>;
}  // namespace mdux::tools
