// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-03
//
// MduX — tests/tools
// Role: Entry point for the host-tools SpecLab BDD executable.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (host-tools zone)
// Compliance: ADR-005 Error handling and exceptions policy
// Compliance: ADR-007 Evidence pipeline doctrine
// LLM: Entry for tools_spec, the host-tools suites converted to SpecLab; tools_tests keeps the MduXTest ones. Discovery
//      comes from tests/framework/SpecLabBridge.hpp, so keep --list-tests output stable.
//
// Runs SpecLab scenarios under the rest of the suite's discovery contract: `--list-tests` prints
// one `name<TAB>labels` line per scenario, and `--run=<name>` executes exactly one. The tools_spec
// target carries the tools that were converted to BDD; tools_tests keeps the pre-Wave-3 suites that
// stayed on MduXTest.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Host Tools Spec");
}