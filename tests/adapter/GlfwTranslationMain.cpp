// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-09
//
// MduX — tests/adapter
// Role: Entry point for the GLFW → `mdux.medui.input` translation spec (#317).
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for glfw_translation_spec, which links glfw for key constants only. Read
//      examples/support/GlfwEventTranslation.hpp; adding glfwInit or a window here makes the spec need a display in
//      headless CI.
//
// Its own binary, linking `glfw` for the key constants only — no `glfwInit`, no window, no display.
// `examples/support/GlfwEventTranslation.hpp` is the pure half of the ADR-019 adapter and this is
// its unit coverage.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX GLFW Input Translation Spec");
}
