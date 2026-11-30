// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-07-27
//
// MduX — tests/evidence
// Role: Entry point for the evidence-kernel test executable (MduXTest framework).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-007 Evidence pipeline doctrine
// LLM: Only main() for evidence_tests (MduXTest). New evidence modules add their own test file beside DigestTests.cpp;
//      adding cases here makes a second registration unit for no gain and complicates discovery.
//
// One main() per executable, in its own translation unit, so each new evidence module can add a
// test file without touching this one. Registration order across files does not matter.

import std;
import mdux.test;

#include "../framework/MduXTest.hpp"

MDUX_TEST_MAIN("MduX Evidence Kernel Tests")
