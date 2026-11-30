// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-05
//
// MduX — tests/image
// Role: Governed baked-image schema test entry point.
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Entry for image_spec, the governed mdux.image.schema suite linking MduX::Core only. Keep host-tool scenarios
//      (QOI decode, baking) in image_tools_spec so this binary stays std-only evidence.

import std;
import speclab;
#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Image Spec");
}
