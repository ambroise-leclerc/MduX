// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-21
//
// MduX — tests/medui
// Role: Reaches the generated screen through its module interface.
// Zone: test | Alloc: none | Throws: never
// LLM: Reaches screen_every_component through its generated module; compiling it evaluates the emitted
//      static_assert(validate()). Do not import host-tool modules here, the consumer must link MduX::Core only.
//
// This translation unit existing and compiling *is* half of #197's acceptance: the generated module
// form must be importable by an ordinary consumer, and the `static_assert` the generated source
// carries is evaluated here rather than on a device.

import std;
import mdux.medui.schema;
import mdux.medui.generated.screen_every_component;

#include "GeneratedScreenConsumers.hpp"

namespace mdux::test::generated {

mdux::medui::ScreenPackage screenFromModule() noexcept {
    return mdux::medui::generated::screen_every_component::package();
}

}  // namespace mdux::test::generated
