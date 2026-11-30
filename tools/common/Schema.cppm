// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-07
//
// MduX — mdux.tools.schema
// Role: A dependency-free validator for the JSON Schema subset MedUI's repository contracts use.
// Zone: host-tool | Alloc: unrestricted | Throws: never
// Compliance: ADR-004 Trust zones in C++ (host tools zone)
// Compliance: ADR-007 Evidence pipeline doctrine (canonical JSON)
// LLM: Read tests/conformance/ManifestContractTests.cpp before widening the keyword list. The validator fails closed by
//      design; adding a keyword name without implementing it turns a gate into a pass.
//
// A port of `Compliatory/MedUI`'s `tools/schema_check.py`: it validates *documents* against a
// schema, not implementations, and it **fails closed** on any schema keyword it does not implement
// so a constraint the contract adds cannot silently stop being checked. MduX uses it for the
// `consumer-manifest` and `evidence` schema documents the pinned corpus ships, so one validator
// covers `medui-conformance.toml`, the `conformance/contracts` manifest cases and the evidence
// cases rather than three hand-coded readers drifting apart.
//
// Supported keywords: `$schema $id $defs $ref title description type properties additionalProperties
// required items minItems maxItems uniqueItems minLength pattern minimum maximum enum const anyOf`.
// `$ref` is local only (`#/...`). `pattern` is `std::regex` in ECMAScript mode, matched anywhere -
// the contract schemas anchor themselves with `^`/`$` where the whole string matters.

module;

export module mdux.tools.schema;

import std;
import mdux.evidence.json;

export namespace mdux::tools::schema {

/**
 * @brief The keywords `schema` uses that this subset does not implement, plus unresolvable local
 *        `$ref`s and structurally malformed schema objects.
 *
 * Empty means `schema` is one this validator can enforce in full. `validate()` reports the same
 * problems as violations, so a contract that outgrows this subset fails a gate rather than passing
 * a document nothing checked.
 */
[[nodiscard]] std::vector<std::string> checkSchema(const mdux::evidence::json::Value& schema);

/**
 * @brief The rules `value` breaks against `schema`. Empty means valid.
 *
 * If `schema` itself is outside the supported subset (`checkSchema` returns problems), those are
 * returned as violations prefixed `schema: ` and `value` is not examined - fail closed.
 */
[[nodiscard]] std::vector<std::string> validate(const mdux::evidence::json::Value& value,
                                                const mdux::evidence::json::Value& schema);

/**
 * @brief Fieldwise JSON equality, independent of object-key order.
 *
 * This is what the contract calls *identity comparison*. Numbers compare by value across the
 * `Int`/`UInt`/`Float32` kinds - exact for integers of either sign, the whole `std::uint64_t` range
 * included - and a boolean is never equal to a number (Python's `True != 1` rule). Used for schema
 * `const`/`enum`/`uniqueItems`, for `spec/profiles.md` E01 (aggregate-evidence) and R04's
 * capture/baseline identity, and for the embedded-schema drift guard.
 */
[[nodiscard]] bool jsonEqual(const mdux::evidence::json::Value& left, const mdux::evidence::json::Value& right);

}  // namespace mdux::tools::schema
