// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-09
//
// MduX — tests/adapter
// Role: Entry point for the assembled monitor update spec - `examples/support/MonitorApp.hpp` (#318).
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for monitor_loop_spec, linking MduX::Core and the committed endoscope-monitor screen module only. Linking
//      MduX::MduX here would hide a Vulkan dependency creeping into examples/support/MonitorApp.hpp.
//
// Links `MduX::Core` and the committed `endoscope-monitor` screen module only: `updateMonitor()`
// is `std` and `mdux.medui.*`, so its coverage needs no window, no Vulkan and no display.

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Monitor Loop Spec");
}
