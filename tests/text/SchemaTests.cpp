// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-06
//
// MduX — tests/text
// Role: BDD scenarios for mdux.text.schema (issue #157).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-007 Evidence pipeline doctrine
// Compliance: ADR-010 No on-device text shaping
// LLM: Read include/mdux/text/Schema.cppm. One case per SchemaError plus the write()/parse() round-trip; this suite
//      links MduX::Core only via TextSpecMain.cpp, so no host-tools import.
//
// The rejections are the point. A schema whose `validate()` only ever succeeds is a comment
// claiming there are invariants, so every `SchemaError` blow has a case that produces exactly it -
// and the round-trip scenario asserts that a package survives `write()` and `parse()` unchanged,
// which is the property the whole evidence pipeline rests on.

import std;
import speclab;
import mdux.evidence.digest;
import mdux.evidence.json;
import mdux.evidence.report;
import mdux.text.schema;

#include "../framework/SpecLabBridge.hpp"

namespace {

using namespace mdux::text;
using speclab::core::Assertions;

namespace evidence = mdux::evidence;

evidence::Digest digestOf(std::string_view text) {
    return evidence::sha256(std::as_bytes(std::span{text.data(), text.size()}));
}

/// A minimal package that validates: one locale, atlas reference, a 12-byte sidecar with two
/// adjacent runs (one record each, `recordSize` = 6).
TextPackage validPackage() {
    TextPackage package;
    package.header.id = "label-welcome";
    package.header.kind = "text";
    package.atlasId = "roboto-ui";
    package.locale = "en-US";
    package.sidecarPath = "runs.bin";
    package.sidecarByteLength = 12;
    package.sidecarSha256 = digestOf("sidecar");
    package.runs.push_back(TextRun{.id = "title",
                                    .byteOffset = 0,
                                    .byteLength = 6,
                                    .sha256 = digestOf("title-run")});
    package.runs.push_back(TextRun{.id = "subtitle",
                                    .byteOffset = 6,
                                    .byteLength = 6,
                                    .sha256 = digestOf("subtitle-run")});
    return package;
}

/// The error a package validates to, or nullopt when it is valid. Keeps each case to one line.
std::optional<SchemaError> errorOf(const TextPackage& package) {
    auto result = package.validate();
    if (result.has_value()) {
        return std::nullopt;
    }
    return result.error();
}

}  // namespace

// ---------------------------------------------------------------------------
// Reference package and core identity
// ---------------------------------------------------------------------------

/// What a rejection scenario keeps: the error `errorOf()` reported, or nothing.
struct ValidationErrorState {
    std::optional<SchemaError> error;
};

const mdux::spec::Register referencePackageValidates{
    "The reference package validates", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-reference-package-validates")
            .Given("the reference package", [](ValidationErrorState& state) { state.error = errorOf(validPackage()); })
            .When("it is validated", [] {})
            .Then("no error is reported",
                   [](ValidationErrorState& state) {
                        // Guards every rejection below: if this failed, they could all pass for the
                        // wrong reason.
                        mdux::spec::Checks checks;
                        checks.expect(!state.error.has_value(), "the reference package validates");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register kindAndRecordSizeConstants{
    "The package kind and record size are the published constants", "evidence-unit", [] {
        return speclab::Test("text-published-constants")
            .Given("the published package format", [] {})
            .When("each constant is read", [] {})
            .Then("the values are the published ones",
                   [] {
                        mdux::spec::Checks checks;
                        // These strings and sizes are the published package format; renaming one
                        // silently invalidates every committed artifact that carries it.
                        checks.expect(packageKind == "text", "packageKind = \"text\"");
                        checks.expect(recordSize == 6, "recordSize = 6");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register wrongKindRejected{
    "A package of the wrong kind is rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-wrong-kind-rejected")
            .Given("a package whose kind is not text", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                package.header.kind = "font";
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as WrongKind",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::WrongKind, "WrongKind");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register unsupportedSchemaVersionRejected{
    "A package with the wrong schemaVersion is rejected", "evidence-unit", [] {
        // Note: the schema rejects this as ReportRejected rather than UnsupportedSchemaVersion,
        // because evidence::PackageHeader::validate() inspects schemaVersion before this module
        // gets to its own UnsupportedSchemaVersion enum. The enumerator stays for diagnostic
        // parity with the shader schema and for the description scenario; it is not a path that
        // TextPackage::validate() reaches, and asserting otherwise would test behaviour the
        // header provides rather than this module.
        return speclab::Test<ValidationErrorState>("text-unsupported-schema-version-rejected")
            .Given("a package whose schemaVersion is not the current one", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                package.header.schemaVersion = evidence::kSchemaVersion + 1;
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected (as ReportRejected, via the header)",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error.has_value(), "some error is reported");
                        checks.expect(state.error == SchemaError::ReportRejected,
                                       "the header rejected it as ReportRejected");
                        checks.raise();
                   })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Atlas and locale
// ---------------------------------------------------------------------------

const mdux::spec::Register atlasIdRequired{
    "An empty atlas id is rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-empty-atlas-rejected")
            .Given("a package with an empty atlas", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                package.atlasId.clear();
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as EmptyAtlasId",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::EmptyAtlasId, "EmptyAtlasId");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register localeRequired{
    "An empty locale is rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-empty-locale-rejected")
            .Given("a package with an empty locale", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                package.locale.clear();
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as EmptyLocale",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::EmptyLocale, "EmptyLocale");
                        checks.raise();
                   })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Sidecar
// ---------------------------------------------------------------------------

struct SidecarPathBareFilenameState {
    std::optional<SchemaError> empty;
    std::optional<SchemaError> forward;
    std::optional<SchemaError> backward;
};

const mdux::spec::Register sidecarPathBareFilename{
    "A sidecar path must be a bare filename", "evidence-unit", [] {
        return speclab::Test<SidecarPathBareFilenameState>("text-sidecar-path-bare-filename")
            .Given("sidecar paths that are not bare filenames", [](SidecarPathBareFilenameState& state) {
                TextPackage package = validPackage();
                package.sidecarPath.clear();
                state.empty = errorOf(package);

                package = validPackage();
                package.sidecarPath = "nested/runs.bin";
                state.forward = errorOf(package);

                package = validPackage();
                package.sidecarPath = "nested\\runs.bin";
                state.backward = errorOf(package);
            })
            .When("each is validated", [] {})
            .Then("each is rejected with SidecarPathHasSeparator or EmptySidecarPath",
                   [](SidecarPathBareFilenameState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.empty == SchemaError::EmptySidecarPath,
                                       "an empty path is EmptySidecarPath");
                        checks.expect(state.forward == SchemaError::SidecarPathHasSeparator,
                                       "a '/' separator is SidecarPathHasSeparator");
                        checks.expect(state.backward == SchemaError::SidecarPathHasSeparator,
                                       "a '\\' separator is SidecarPathHasSeparator");
                        checks.raise();
                   })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Runs: identity, alignment, bounds, overlap
// ---------------------------------------------------------------------------

const mdux::spec::Register runsIdentityRequired{
    "A run with an empty id is rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-run-id-required")
            .Given("a package with an empty run id", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                package.runs[0].id.clear();
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as EmptyRunId",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::EmptyRunId, "EmptyRunId");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register duplicateRunIdRejected{
    "Two runs sharing an id are rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-duplicate-run-id-rejected")
            .Given("a package where two runs share an id", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                package.runs[1].id = "title";  // same as runs[0]
                // Make the ranges non-overlapping so only the duplicate id is the failure.
                package.runs[1].byteOffset = 100;
                package.sidecarByteLength = 106;
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as DuplicateRunId",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::DuplicateRunId, "DuplicateRunId");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register runAlignmentRequired{
    "A run whose byteLength is not a multiple of recordSize is rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-run-alignment-required")
            .Given("a package with a misaligned run length", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                // 7 is not a multiple of 6.
                package.runs[0].byteLength = 7;
                // Keep bounds consistent so only the alignment is the failure.
                package.sidecarByteLength = 13;
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as UnalignedRun",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::UnalignedRun, "UnalignedRun");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register runOutOfBoundsRejected{
    "A run whose range extends past the sidecar is rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-run-out-of-bounds-rejected")
            .Given("a package with a run past the end of its sidecar", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                // Offset 12 with a 6-byte length, but the sidecar is only 12 bytes long.
                package.runs[1].byteOffset = 12;
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as RunOutOfBounds",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::RunOutOfBounds, "RunOutOfBounds");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register overlappingRunsRejected{
    "Two overlapping run ranges are rejected", "evidence-unit", [] {
        return speclab::Test<ValidationErrorState>("text-overlapping-runs-rejected")
            .Given("a package where two runs share bytes", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                // runs[0] = [0, 6), runs[1] starts at 4 -> overlap.
                package.runs[1].byteOffset = 4;
                package.runs[1].byteLength = 6;
                package.sidecarByteLength = 16;
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("it is rejected as OverlappingRuns",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.error == SchemaError::OverlappingRuns, "OverlappingRuns");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register emptyRunListAllowed{
    "An empty run list is valid", "evidence-unit", [] {
        // ADR-010's empty-screen case: a text package with zero runs is valid. Enforcing "at least
        // one run" would force every locale to produce a sidecar even for screens with no static
        // text, which is pointless.
        return speclab::Test<ValidationErrorState>("text-empty-run-list-allowed")
            .Given("a package with no runs and a zero-byte sidecar", [](ValidationErrorState& state) {
                TextPackage package = validPackage();
                package.runs.clear();
                package.sidecarByteLength = 0;
                package.sidecarSha256 = digestOf("");
                state.error = errorOf(package);
            })
            .When("it is validated", [] {})
            .Then("no error is reported",
                   [](ValidationErrorState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(!state.error.has_value(), "the empty package validates");
                        checks.raise();
                   })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// Round trip
// ---------------------------------------------------------------------------

struct PackageRoundTripState {
    std::optional<std::string> text;
    std::optional<TextPackage> parsed;
    bool bytesSurvive{false};
};

const mdux::spec::Register packageRoundTrip{
    "A text package survives write() and parse() unchanged", "evidence-unit", [] {
        return speclab::Test<PackageRoundTripState>("text-package-round-trip")
            .Given("the reference package", [](PackageRoundTripState& state) {
                TextPackage package = validPackage();
                auto text = package.write();
                Assertions::require(text.has_value(), "write() rejected a valid package");
                state.text = *text;

                auto parsed = TextPackage::parse(*state.text);
                Assertions::require(parsed.has_value(), "parse() rejected its own output");
                state.parsed = *parsed;

                // Re-writing the parsed package must reproduce the same bytes. This is the
                // property the evidence pipeline's byte comparison depends on; a round trip
                // that merely preserved the fields would not be enough.
                auto rewritten = state.parsed->write();
                Assertions::require(rewritten.has_value(), "re-writing the parsed package failed");
                state.bytesSurvive = (*rewritten == *state.text);
            })
            .When("the parsed package is compared field by field and re-serialized", [] {})
            .Then("every field survives and the bytes are reproduced exactly",
                   [](PackageRoundTripState& state) {
                        const TextPackage& package = *state.parsed;
                        mdux::spec::Checks checks;
                        checks.expect(package.header.id == "label-welcome", "header id");
                        checks.expect(package.header.kind == "text", "header kind");
                        checks.expect(package.atlasId == "roboto-ui", "atlas id");
                        checks.expect(package.locale == "en-US", "locale");
                        checks.expect(package.sidecarPath == "runs.bin", "sidecar path");
                        checks.expect(package.sidecarByteLength == 12, "sidecar byte length");
                        checks.expect(package.sidecarSha256 == digestOf("sidecar"),
                                       "sidecar digest");
                        Assertions::require(package.runs.size() == 2, "expected 2 runs, got {}", package.runs.size());
                        for (std::size_t i = 0; i < package.runs.size(); ++i) {
                            checks.expect(package.runs[i].id ==
                                              (i == 0 ? "title" : "subtitle"),
                                           std::format("run {} id", i));
                            checks.expect(package.runs[i].byteOffset == (i == 0 ? 0 : 6),
                                           std::format("run {} offset", i));
                            checks.expect(package.runs[i].byteLength == 6,
                                           std::format("run {} length", i));
                            checks.expect(package.runs[i].sha256 ==
                                              (i == 0 ? digestOf("title-run")
                                                      : digestOf("subtitle-run")),
                                           std::format("run {} digest", i));
                        }
                        checks.expect(state.bytesSurvive,
                                       "re-serializing reproduces the same bytes");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register allocationFreeCanonicalDigest{
    "The allocation-free package digest is the digest of canonical write() bytes", "evidence-unit", [] {
        return speclab::Test("text-package-canonical-digest")
            .Given("packages with ordinary, escaped, and empty-run content", [] {})
            .When("each is hashed both by write() and by canonicalSha256()", [] {})
            .Then("the digests agree byte for byte",
                  [] {
                      mdux::spec::Checks checks;
                      const auto agrees = [&checks](const TextPackage& package, std::string_view description) {
                          const auto written = package.write();
                          const auto streamed = package.canonicalSha256();
                          checks.expect(written.has_value(), std::format("{} writes", description));
                          checks.expect(streamed.has_value(), std::format("{} hashes", description));
                          if (written.has_value() && streamed.has_value()) {
                              checks.expect(*streamed == digestOf(*written),
                                            std::format("{} digest matches write()", description));
                          }
                      };

                      agrees(validPackage(), "ordinary package");

                      TextPackage escaped = validPackage();
                      escaped.header.id = "label-\"welcome\"";
                      escaped.runs[0].id = "title\\primary\nline";
                      agrees(escaped, "escaped package");

                      TextPackage empty = validPackage();
                      empty.sidecarByteLength = 0;
                      empty.runs.clear();
                      agrees(empty, "empty-run package");
                      checks.raise();
                  })
            .Execute();
    }};

struct MalformedPackageRejectedState {
    std::optional<SchemaError> notJson;
    std::optional<SchemaError> notAnObject;
    std::optional<SchemaError> noSidecar;
    std::optional<SchemaError> noRunsArray;
};

const mdux::spec::Register malformedPackageRejected{
    "Parsing rejects malformed text", "evidence-unit", [] {
        return speclab::Test<MalformedPackageRejectedState>("text-malformed-package-rejected")
            .Given("several malformed package texts", [](MalformedPackageRejectedState& state) {
                // Not JSON at all.
                state.notJson = TextPackage::parse("not json at all").error();

                // JSON but not an object.
                state.notAnObject = TextPackage::parse("[]").error();

                // An object missing the "sidecar" member.
                state.noSidecar = TextPackage::parse(R"({
                    "schemaVersion": 1, "id": "x", "kind": "text",
                    "atlas": "roboto-ui", "locale": "en-US",
                    "runs": []
                })").error();

                // An object missing the "runs" array.
                state.noRunsArray = TextPackage::parse(R"({
                    "schemaVersion": 1, "id": "x", "kind": "text",
                    "atlas": "roboto-ui", "locale": "en-US",
                    "sidecar": { "path": "runs.bin", "byteLength": 0, "sha256": "0000000000000000000000000000000000000000000000000000000000000000" }
                })").error();
            })
            .When("each is parsed", [] {})
            .Then("each is rejected as MalformedPackage",
                   [](MalformedPackageRejectedState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.notJson == SchemaError::MalformedPackage, "not-json");
                        checks.expect(state.notAnObject == SchemaError::MalformedPackage, "not-object");
                        checks.expect(state.noSidecar == SchemaError::MalformedPackage, "no-sidecar");
                        checks.expect(state.noRunsArray == SchemaError::MalformedPackage, "no-runs");
                        checks.raise();
                   })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// find()
// ---------------------------------------------------------------------------

struct FindLocatesRunState {
    TextPackage package;
    const TextRun* present{nullptr};
    const TextRun* absent{nullptr};
};

const mdux::spec::Register findLocatesRun{
    "find() locates a run by id and returns null for absent ids", "evidence-unit", [] {
        // The package is held in State, not as a Given-local: find() returns a pointer *into*
        // the package, and a Then that reads through that pointer would be a use-after-free if
        // the package were a Given-local. The shader schema's find test happens to read only a
        // trivially-destructible member through a dangling pointer, which is silent UB; this
        // version holds the package so the readthrough is well-defined.
        return speclab::Test<FindLocatesRunState>("text-find-locates-run")
            .Given("the reference package", [](FindLocatesRunState& state) {
                state.package = validPackage();
                state.present = state.package.find("title");
                state.absent = state.package.find("missing-id");
            })
            .When("find() is called with a present and an absent id", [] {})
            .Then("the present id yields a pointer and the absent id yields null",
                   [](FindLocatesRunState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.present != nullptr, "present run located");
                        checks.expect(state.present != nullptr && state.present->id == "title",
                                       "present run is the right one");
                        checks.expect(state.absent == nullptr, "absent run is null");
                        checks.raise();
                   })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// SchemaError descriptions
// ---------------------------------------------------------------------------

const mdux::spec::Register schemaErrorDescriptions{
    "Every SchemaError has a non-empty description", "evidence-unit", [] {
        return speclab::Test("text-schema-error-descriptions")
            .Given("every SchemaError enumerator", [] {})
            .When("describe() is called on each", [] {})
            .Then("no description is empty",
                   [] {
                        mdux::spec::Checks checks;
                        const SchemaError all[] = {
                            SchemaError::WrongKind,
                            SchemaError::EmptyAtlasId,
                            SchemaError::EmptyLocale,
                            SchemaError::EmptySidecarPath,
                            SchemaError::SidecarPathHasSeparator,
                            SchemaError::EmptyRunId,
                            SchemaError::DuplicateRunId,
                            SchemaError::UnalignedRun,
                            SchemaError::RunOutOfBounds,
                            SchemaError::OverlappingRuns,
                            SchemaError::UnsupportedSchemaVersion,
                            SchemaError::MalformedPackage,
                            SchemaError::ReportRejected,
                        };
                        for (SchemaError error : all) {
                            checks.expect(!describe(error).empty(),
                                           std::format("describe({}) is non-empty",
                                                        static_cast<unsigned>(error)));
                        }
                        checks.raise();
                   })
            .Execute();
    }};

// ---------------------------------------------------------------------------
// PackageView / RunView
// ---------------------------------------------------------------------------
//
// `PackageView` is the type the device runtime consumes: non-owning, `constexpr`-constructible,
// assembled from generated code. Its own comment calls out the bounds guard on `runBytes()` as
// the one mistake that "would not fail visibly" if a hand-assembled view pointed past the
// sidecar. The scenarios below exercise that guard, plus the find/runBytes happy paths.

struct ViewFindsRunByIdState {
    std::array<RunView, 2> runs{};
    PackageView view;
    const RunView* found{nullptr};
    const RunView* miss{nullptr};
};

const mdux::spec::Register viewFindsRunById{
    "PackageView::find() locates a run by id and reports a miss", "evidence-unit", [] {
        return speclab::Test<ViewFindsRunByIdState>("text-view-find-locates-run")
            .Given("a view with two runs", [](ViewFindsRunByIdState& state) {
                state.runs = {
                    RunView{.id = "title", .byteOffset = 0, .byteLength = 6},
                    RunView{.id = "subtitle", .byteOffset = 6, .byteLength = 6},
                };
                state.view = PackageView{.id = "label-welcome",
                                          .atlasId = "roboto-ui",
                                          .locale = "en-US",
                                          .runsBytes = {},
                                          .runs = std::span{state.runs}};
                state.found = state.view.find("subtitle");
                state.miss = state.view.find("missing-id");
            })
            .When("find() is called with a present and an absent id", [] {})
            .Then("the present id is located and the absent id is null",
                   [](ViewFindsRunByIdState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.found != nullptr, "present run located");
                        checks.expect(state.found != nullptr && state.found->id == "subtitle",
                                       "the located run is the right one");
                        checks.expect(state.miss == nullptr, "absent run is null");
                        checks.raise();
                   })
            .Execute();
    }};

struct ViewRunBytesForPresentRunState {
    std::array<std::byte, 12> sidecar{};
    std::array<RunView, 2> runs{};
    PackageView view;
    std::span<const std::byte> titleBytes;
    std::span<const std::byte> absentBytes;
};

const mdux::spec::Register viewRunBytesForPresentRun{
    "PackageView::runBytes() returns the slice for a present run", "evidence-unit", [] {
        return speclab::Test<ViewRunBytesForPresentRunState>("text-view-run-bytes-present")
            .Given("a view whose sidecar holds two runs", [](ViewRunBytesForPresentRunState& state) {
                // Fill the 12 bytes with distinct values per run so the slice is checked
                // against byte content, not just length. The first run is [0,6); the second is
                // [6,12). The schema never interprets the records, so any bytes are fine here.
                for (std::size_t i = 0; i < 6; ++i) {
                    state.sidecar[i] =
                        std::byte{static_cast<unsigned char>(0x10 + static_cast<unsigned char>(i))};
                }
                for (std::size_t i = 6; i < 12; ++i) {
                    state.sidecar[i] = std::byte{
                        static_cast<unsigned char>(0x20 + static_cast<unsigned char>(i - 6))};
                }
                state.runs = {
                    RunView{.id = "title", .byteOffset = 0, .byteLength = 6},
                    RunView{.id = "subtitle", .byteOffset = 6, .byteLength = 6},
                };
                state.view = PackageView{.id = "label-welcome",
                                          .atlasId = "roboto-ui",
                                          .locale = "en-US",
                                          .runsBytes = std::span{state.sidecar},
                                          .runs = std::span{state.runs}};
            })
            .When("runBytes() is called for a present and an absent id", [](ViewRunBytesForPresentRunState& state) {
                state.titleBytes = state.view.runBytes("title");
                state.absentBytes = state.view.runBytes("missing-id");
            })
            .Then("the present slice matches the sidecar bytes and the absent slice is empty",
                   [](ViewRunBytesForPresentRunState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.titleBytes.size() == 6, "title slice is 6 bytes");
                        checks.expect(state.titleBytes.data() == state.sidecar.data(),
                                       "title slice begins at the sidecar start");
                        checks.expect(state.titleBytes[0] == std::byte{0x10},
                                       "title slice first byte is 0x10");
                        checks.expect(state.titleBytes[5] == std::byte{0x15},
                                       "title slice last byte is 0x15");
                        checks.expect(state.absentBytes.empty(), "absent slice is empty");
                        checks.raise();
                   })
            .Execute();
    }};

struct RunViewState {
    std::array<std::byte, 4> sidecar{};
    std::array<RunView, 1> runs{};
    PackageView view;
    std::span<const std::byte> bytes;
};

const mdux::spec::Register viewRunBytesOutOfBoundsReturnsEmpty{
    "PackageView::runBytes() returns an empty span when the range exceeds the sidecar",
    "evidence-unit", [] {
        // The bounds guard exists precisely for this case. A view assembled by hand (or by a
        // buggy emitter) can record a range that points past `runsBytes`. Without the guard,
        // `subspan` would have undefined behaviour; with it, the caller gets an empty span and
        // `DrawList` records no glyphs, which a caller is entitled to detect. The schema module's
        // own comment names this as the one mistake that would not fail visibly otherwise.
        return speclab::Test<RunViewState>("text-view-run-bytes-out-of-bounds")
            .Given("a view whose run points past the end of its sidecar", [](RunViewState& state) {
                // Sidecar is only 4 bytes; the run claims offset 0, length 6.
                state.sidecar = {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
                state.runs = {
                    RunView{.id = "title", .byteOffset = 0, .byteLength = 6},
                };
                state.view = PackageView{.id = "label-welcome",
                                          .atlasId = "roboto-ui",
                                          .locale = "en-US",
                                          .runsBytes = std::span{state.sidecar},
                                          .runs = std::span{state.runs}};
            })
            .When("runBytes() is called", [](RunViewState& state) {
                state.bytes = state.view.runBytes("title");
            })
            .Then("the returned span is empty",
                   [](RunViewState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.bytes.empty(), "out-of-bounds slice is empty");
                        checks.raise();
                   })
            .Execute();
    }};

const mdux::spec::Register viewRunBytesOffsetPastEndReturnsEmpty{
    "PackageView::runBytes() returns an empty span when the offset alone exceeds the sidecar",
    "evidence-unit", [] {
        // Companion to the length-past-end case: an offset that already points beyond the
        // sidecar must also return empty, not a subspan that wraps or is taken from an empty
        // range. Cheap to verify and the comment in `runBytes()` covers it explicitly.
        return speclab::Test<RunViewState>("text-view-run-bytes-offset-past-end")
            .Given("a view whose run offset alone exceeds the sidecar length", [](RunViewState& state) {
                state.sidecar = {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
                // A non-zero length is load-bearing here: a zero-length run returns an empty
                // span even under a guardless `subspan(offset, 0)`, so the assertion would pass
                // whether the guard existed or not. A length of 6 makes the empty span
                // reachable only through the bounds check - exactly what `runBytes()`'s own
                // comment promises.
                state.runs = {
                    RunView{.id = "title", .byteOffset = 8, .byteLength = 6},
                };
                state.view = PackageView{.id = "label-welcome",
                                          .atlasId = "roboto-ui",
                                          .locale = "en-US",
                                          .runsBytes = std::span{state.sidecar},
                                          .runs = std::span{state.runs}};
            })
            .When("runBytes() is called", [](RunViewState& state) {
                state.bytes = state.view.runBytes("title");
            })
            .Then("the returned span is empty",
                   [](RunViewState& state) {
                        mdux::spec::Checks checks;
                        checks.expect(state.bytes.empty(), "offset-past-end slice is empty");
                        checks.raise();
                   })
            .Execute();
    }};
