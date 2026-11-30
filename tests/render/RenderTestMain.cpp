// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-02
//
// MduX — tests/render
// Role: Entry point for the adapter-zone renderer test executable (MduXTest framework).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (adapter zone)
// Compliance: ADR-005 Error handling and exceptions policy
// LLM: Entry for render_tests (MduXTest, adapter zone). It links MduX::MduX and Vulkan; keep governed draw scenarios in
//      draw_spec so the separate binaries still check the trust-zone boundary.
//
// Separate from draw_spec because these link MduX::MduX and therefore Vulkan, where mdux.draw is
// governed and must build against MduX::Core alone. Keeping the two suites in different binaries
// is itself a check that the boundary holds.

import std;
import mdux.test;

#include "../framework/MduXTest.hpp"

MDUX_TEST_MAIN("MduX Renderer Tests")
