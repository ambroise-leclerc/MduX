// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-02
//
// MduX — tests/verify_ui
// Role: Entry point for host verification-driver scenarios.
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for verify_ui_spec, the host verification-driver suite over tools/verify/. Keep it host-only; GPU
//      end-to-end runs belong to verify_ui_pixel_test via PixelTestMain.cpp.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Verify UI Driver Spec");
}
