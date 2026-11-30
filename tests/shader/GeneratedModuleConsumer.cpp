// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-02
//
// MduX — tests/shader
// Role: Reaches the generated shader package through its module interface.
// Zone: test | Alloc: none | Throws: never
// LLM: Reaches mdux_ui via import mdux.shader.generated.mdux_ui; compiling it is half of #121's acceptance. Do not add
//      the header include here, that pairing lives in GeneratedHeaderConsumer.cpp.
//
// This translation unit existing and compiling *is* half of #121's acceptance: the generated
// module form must be importable by an ordinary consumer.

import std;
import mdux.shader.schema;
import mdux.shader.generated.mdux_ui;

#include "GeneratedConsumers.hpp"

namespace mdux::test::generated {

mdux::shader::PackageView fromModule() noexcept {
    return mdux::shader::generated::mdux_ui::package();
}

}  // namespace mdux::test::generated
