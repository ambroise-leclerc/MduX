// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-09
//
// MduX — tests/scenario
// Role: Entry point for the scenario host-tools SpecLab suite (#319, ADR-020).
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for scenario_tools_spec, the host-tools .scenario parser/baker/emitter suite. Discovery comes from
//      tests/framework/SpecLabBridge.hpp; keep scenario_spec free of these links.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Scenario Tools Spec");
}
