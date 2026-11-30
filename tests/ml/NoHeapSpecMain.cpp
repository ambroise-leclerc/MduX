// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-03
//
// MduX — tests/ml
// Role: Entry point for the no-heap SpecLab executable (issue #63).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-008 Zero-SOUP ML inference
// LLM: Entry for ml_noheap_spec, which replaces global operator new. Do not merge these scenarios into ml_spec: the
//      counting allocator would then distort every other suite and blur which property failed.
//
// Separate from ml_spec because this binary replaces the global `operator new` family. Keeping
// that replacement out of the main suite means the other scenarios run against the ordinary
// allocator, and a failure here names the no-heap property rather than appearing as one line among
// two dozen unrelated ones.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX ML No-Heap Spec");
}
