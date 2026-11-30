// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-09
//
// MduX — tests/scenario
// Role: Entry point for the governed scenario spec (#319/#320). Links MduX::Core only.
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for scenario_spec, the governed scenario suite linking MduX::Core only. Scenarios that need host tools go
//      to scenario_tools_spec (ScenarioToolsSpecMain.cpp), not here.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Scenario Spec");
}
