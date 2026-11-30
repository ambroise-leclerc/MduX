// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-31
//
// MduX — tests/ml
// Role: Compiles and consumes the generated model header fallback.
// Zone: test | Alloc: none | Throws: never
// LLM: Header half of the pair in GeneratedModelConsumers.hpp. Keep import std and mdux.ml.schema before the include of
//      model_ecg_demo.hpp, which assumes both; never also import the generated module here.

import std;
import mdux.ml.schema;

#include "GeneratedModelConsumers.hpp"
#include "model_ecg_demo.hpp"

namespace mdux::test::generated {

/// @brief Returns the package compiled through its generated header fallback.
mdux::ml::ModelPackage modelFromHeader() noexcept {
    return mdux::ml::generated::model_ecg_demo::package();
}

}  // namespace mdux::test::generated
