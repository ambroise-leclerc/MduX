// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-11-30
//
// MduX — tests/draw
// Role: Entry point for mdux.draw's no-heap executable (#397).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// LLM: Entry for draw_noheap_spec, separate because NoHeapTests.cpp replaces global operator new. Never merge it into
//      draw_spec: one binary may hold only one replacement and draw_spec must use the normal allocator.
//
// Separate from draw_spec because this binary replaces the global `operator new` family, and that
// replacement may be defined in exactly one translation unit per binary. Keeping it apart also lets
// draw_spec run against the ordinary allocator, as every other suite does.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Draw No-Heap Spec");
}
