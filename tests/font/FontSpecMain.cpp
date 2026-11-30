// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-08
//
// MduX — tests/font
// Role: Entry point for the mdux.font.schema SpecLab BDD executable.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// Compliance: ADR-010 No on-device text shaping
// LLM: Entry for font_spec, linking MduX::Core only as standing evidence that mdux.font.schema names no Vulkan handle
//      (ADR-004, ADR-010). Do not add an adapter link to make a scenario compile.
//
// Links `MduX::Core` only, like the other governed-zone specs. That is standing evidence rather
// than convention: `mdux.font.schema` describes an atlas and a charset without naming a Vulkan
// handle, so a scenario that needed `MduX::MduX` to build would mean the trust-zone boundary had
// moved and the configure-time check had missed it.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Font Spec");
}
