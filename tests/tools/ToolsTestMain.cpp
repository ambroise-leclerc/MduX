// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-07-27
//
// MduX — tests/tools
// Role: Entry point for the host-tools test executable (MduXTest framework).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (host-tools zone)
// Compliance: ADR-007 Evidence pipeline doctrine
// LLM: Entry for tools_tests on MduXTest (tests/framework/MduXTest.hpp), linking MduXToolsCommon. Host-tools code may
//      throw per ADR-005, so an escaping exception must be reported, not swallowed.
//
// Separate from evidence_tests because these tests exercise the host-tools zone, which links
// MduXToolsCommon rather than MduX::Core and is permitted to throw (ADR-005).

import std;
import mdux.test;

#include "../framework/MduXTest.hpp"

MDUX_TEST_MAIN("MduX Host Tools Tests")
