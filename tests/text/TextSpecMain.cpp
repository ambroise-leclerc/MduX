// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-06
//
// MduX — tests/text
// Role: Entry point for the mdux.text.schema SpecLab BDD executable.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// Compliance: ADR-010 No on-device text shaping
// LLM: Entry for text_spec, governed zone linking MduX::Core only. A scenario needing MduX::MduX or TextBakeLib means
//      the boundary moved; put baker scenarios under text_tools_spec instead.
//
// Runs SpecLab scenarios under the rest of the suite's discovery contract: `--list-tests` prints
// one `name<TAB>labels` line per scenario, and `--run=<name>` executes exactly one. Like the
// other governed-zone specs (shader, draw, ml), text_spec links `MduX::Core` only - mdux.text
// contains no Vulkan handle, so a scenario that needed `MduX::MduX` to build would mean the
// trust-zone boundary had moved.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Text Spec");
}
