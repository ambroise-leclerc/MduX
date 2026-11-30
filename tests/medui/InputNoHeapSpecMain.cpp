// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-09
//
// MduX — tests/medui
// Role: Entry point for the input model's no-heap executable (#316).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// Compliance: ADR-018 Bounded input, application update order and action policy
// LLM: Entry for input_noheap_spec; its own binary because InputNoHeapTests.cpp replaces operator new and
//      medui_noheap_spec already owns one. Do not fold these scenarios into ScreenNoHeapTests.cpp's binary.
//
// Separate from medui_spec and from medui_noheap_spec because this binary replaces the global
// `operator new` family, and that replacement may be defined in exactly one translation unit per
// binary. `ScreenNoHeapTests.cpp` already owns it in medui_noheap_spec, so the event queue and the
// field editor get their own binary rather than sharing.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Input Model No-Heap Spec");
}
