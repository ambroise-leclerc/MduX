// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-07
//
// MduX — tests/conformance
// Role: Entry point for the shared MedUI observation-profile conformance suite (#314).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (host tools zone)
// Compliance: ADR-014 What rendered-truth verification checks, and what it cannot
// LLM: Entry for conformance_spec (label conformance); links MduX::Core plus tools JSON/TOML readers, no compiler.
//      Linking MduX::MeduiLib here would merge it with medui_tools_spec and blur which suite proves what.
//
// Links `MduX::Core` (for `mdux.verify`'s exported rendered-check arithmetic) and the tools JSON/
// TOML readers - no Vulkan, no compiler. The scenarios run MedUI's `MEDUI-PROFILE-RENDERED` vectors
// and `conformance/contracts` manifest cases from the pinned checkout named by
// `medui-conformance.toml`. Kept separate from `verify_spec` (which needs a framebuffer) and
// `medui_tools_spec` (which links the compiler): this suite is pure data over one shared header.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX MedUI Conformance Spec");
}
