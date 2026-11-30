// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2025-07-25
//
// MduX — tests
// Role: Main entry point for MduX compliance tests (MduXTest framework)
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Only the MDUX_TEST_MAIN entry for compliance_tests; read tests/framework/MduXTest.hpp first. Add cases in their
//      own files, never here, or CTest discovery of compliance_tests can register them twice.

import std;
import mdux.test;

#include "framework/MduXTest.hpp"

MDUX_TEST_MAIN("MduX Medical Device Compliance Tests")
