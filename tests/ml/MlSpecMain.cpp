// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-03
//
// MduX — tests/ml
// Role: Entry point for the mdux.ml SpecLab BDD executable.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// Compliance: ADR-008 Zero-SOUP ML inference
// LLM: Entry for ml_spec; discovery lives in tests/framework/SpecLabBridge.hpp. This target links MduX::Core only, so a
//      scenario needing MlBakeLib belongs in ml_tools_spec instead.
//
// Runs SpecLab scenarios under the rest of the suite's discovery contract: `--list-tests` prints
// one `name<TAB>labels` line per scenario, and `--run=<name>` executes exactly one. Links
// MduX::Core only - the ML schema, kernels and runtime are governed modules, so a scenario that
// needed MduX::MduX to build one would mean the trust-zone boundary had moved.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX ML Spec");
}
