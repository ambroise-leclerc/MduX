// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-03
//
// MduX — tests/draw
// Role: Entry point for the mdux.draw SpecLab BDD executable.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// LLM: Entry for draw_spec, linking MduX::Core only. If a scenario ever needs MduX::MduX to build, the mdux.draw
//      trust-zone boundary (ADR-004) has moved; fix the module, not this link line.
//
// Runs SpecLab scenarios under the rest of the suite's discovery contract: `--list-tests` prints
// one `name<TAB>labels` line per scenario, and `--run=<name>` executes exactly one. Like
// the MduXTest suites it replaces, draw_spec links MduX::Core only - mdux.draw contains no Vulkan
// handle, so a scenario that needed MduX::MduX to build would mean the trust-zone boundary had
// moved.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Draw Spec");
}
