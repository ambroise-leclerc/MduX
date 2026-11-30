// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-22
//
// MduX — tests/medui
// Role: Entry point for the screen runtime's no-heap executable (issue #199).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// LLM: Entry for medui_noheap_spec, which owns the operator new replacement for screen render(). Keep it apart from
//      medui_spec so other scenarios use the normal allocator and a failure names the no-heap property.
//
// Separate from medui_spec because this binary replaces the global `operator new` family, exactly as
// ml_noheap_spec is separate from ml_spec. Keeping the replacement out of the main suite means the
// other scenarios run against the ordinary allocator, and a failure here names the no-heap property
// rather than appearing as one line among two dozen unrelated ones.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Screen Runtime No-Heap Spec");
}
