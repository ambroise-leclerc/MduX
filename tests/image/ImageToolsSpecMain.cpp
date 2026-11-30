// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-05
//
// MduX — tests/image
// Role: Host-only QOI baker test entry point.
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for image_tools_spec, the host-only QOI decoder and image baker suite. Governed schema scenarios belong in
//      image_spec; moving them here would hide a host-tool dependency leaking into MduXCore.

import std;
import speclab;
#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Image Tools Spec");
}
