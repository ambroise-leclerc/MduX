// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-18
//
// MduX — tests/medui
// Role: Entry point for the governed `mdux.medui` SpecLab BDD executable.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (governed zone)
// Compliance: ADR-012 What a compiled screen emits, and which parts are committed
// LLM: Entry for medui_spec, linking MduX::Core only as evidence the compiled-screen schema and runtime reach nothing
//      but std. A scenario needing the parser or layout solver belongs in medui_tools_spec.
//
// Deliberately a separate binary from `medui_tools_spec`, which links the host-tools compiler.
// This one links MduX::Core only, so it is standing evidence that the compiled-screen schema - the
// one type a device holds - reaches nothing but `std`. A scenario here that needed the parser or
// the layout solver would mean the boundary had moved.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX MedUI Schema Spec");
}
