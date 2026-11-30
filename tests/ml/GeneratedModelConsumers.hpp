// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-31
//
// MduX — tests/ml
// Role: Declares the module and header routes to one generated model package.
// Zone: test | Alloc: none | Throws: never
// LLM: Declares the two accessors GeneratedModelTests.cpp compares. Each must stay defined in its own TU, since
//      importing and including the generated model in one TU would duplicate entities.

#pragma once

namespace mdux::test::generated {

/// @brief Returns the package compiled through its generated module interface.
[[nodiscard]] mdux::ml::ModelPackage modelFromModule() noexcept;

/// @brief Returns the package compiled through its generated header fallback.
[[nodiscard]] mdux::ml::ModelPackage modelFromHeader() noexcept;

}  // namespace mdux::test::generated
