// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-10
//
// MduX — tests/verify-scenario
// Role: Entry point for the dynamic scenario-capture verifier spec (#321).
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for verify_scenario_spec, which tests the mdux-verify-scenario library under tools/verify-scenario/. Read
//      ADR-021 before adding scenarios; keep discovery via SpecLabBridge.hpp.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Verify Scenario Driver Spec");
}
