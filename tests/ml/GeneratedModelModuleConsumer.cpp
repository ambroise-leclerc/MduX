// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-31
//
// MduX — tests/ml
// Role: Compiles and consumes the generated model module form.
// Zone: test | Alloc: none | Throws: never
// LLM: Module half of the pair in GeneratedModelConsumers.hpp; it compiling is evidence the generated model module
//      imports cleanly. Never also include model_ecg_demo.hpp in this TU.

import std;
import mdux.ml.schema;
import mdux.ml.generated.model_ecg_demo;

#include "GeneratedModelConsumers.hpp"

namespace mdux::test::generated {

/// @brief Returns the package compiled through its generated module interface.
mdux::ml::ModelPackage modelFromModule() noexcept {
    return mdux::ml::generated::model_ecg_demo::package();
}

}  // namespace mdux::test::generated
