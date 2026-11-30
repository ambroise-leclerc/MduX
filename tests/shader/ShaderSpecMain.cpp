// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-03
//
// MduX — tests/shader
// Role: Entry point for the shader schema and baker SpecLab BDD executable.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed + host-tools zones)
// Compliance: ADR-007 Evidence pipeline doctrine
// LLM: Entry for shader_spec, which mixes governed mdux.shader.schema with host-only SPIR-V and baker suites. Discovery
//      contract is in tests/framework/SpecLabBridge.hpp; keep --run=<name> one-to-one.
//
// Runs SpecLab scenarios under the rest of the suite's discovery contract: `--list-tests` prints
// one `name<TAB>labels` line per scenario, and `--run=<name>` executes exactly one. The shader_spec
// target carries the suites converted to BDD (issue #141): the governed `mdux.shader.schema`, the
// host-only SPIR-V reflector and baker, and the generated-module consumers.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Shader Spec");
}
