// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-02
//
// MduX — mdux.tools.verify.artifact
// Role: Implementation of `verification.json` and the report members it adds.
// Zone: host-tool | Alloc: unrestricted | Throws: allowed
// LLM: Read Artifact.cppm and tests/verify_ui/ArtifactTests.cpp first. verification.json is the fourth committed file
//      of a screen bundle; it may only serialize RunResult, never re-run a predicate or embed pixels.

module;

module mdux.tools.verify.artifact;

import std;
import mdux.core.result;
import mdux.evidence.digest;
import mdux.evidence.json;
import mdux.evidence.report;
import mdux.tools.verify.driver;
import mdux.verify;

namespace mdux::tools::verify {
namespace {

namespace evj = mdux::evidence::json;

using mdux::core::err;

/// Sets a member on a freshly built object, turning canonical JSON's refusal into this module's
/// error rather than dropping the field. Every key here is a distinct literal, so a duplicate is
/// impossible today; it is still checked, so a future edit that repeats one fails loudly.
[[nodiscard]] bool put(evj::Value& object, std::string key, evj::Value value) {
    return object.set(std::move(key), std::move(value)).has_value();
}

/// One bound artifact as the file records it: what it was to this run, which artifact it is, and
/// its digest. `locale` appears only where it means something, so a shader package does not carry
/// an empty locale that reads as "no locale was approved".
[[nodiscard]] std::optional<evj::Value> inputToJson(const BoundArtifact& input) {
    evj::Value entry = evj::Value::emptyObject();
    if (!put(entry, "id", evj::Value::string(input.id)) || !put(entry, "role", evj::Value::string(input.role))
        || !put(entry, "sha256", evj::Value::string(input.sha256))) {
        return std::nullopt;
    }
    if (!input.locale.empty() && !put(entry, "locale", evj::Value::string(input.locale))) {
        return std::nullopt;
    }
    return entry;
}

/**
 * @brief One outcome as the file records it: the obligation, which observation performed it, and
 *        whether it held.
 *
 * `check` and `scope` are what keep a claim scoped to the obligation it came from - a node verified
 * in `en-US` and not in `de-DE` shows up as two entries with different findings rather than as one
 * summary - and `finding` is a named reason rather than a boolean so that "nothing was drawn there"
 * and "it was drawn in the wrong colour" stay distinguishable.
 *
 * `observationProfile` is an **identity, not a measurement**: it names *what* the check observed and
 * at which revision (ADR-015 decision 2, ADR-016), so a reader - and #314's cross-implementation
 * gate - never mistakes MduX's `ColorHash` (a tint predicate) for TrustSC's (a pixel digest). It is
 * a fixed property of the check, so it does not turn this file into the driver-tuple-dependent
 * artifact ADR-014 decision 4 forbids; no measured pixel value is recorded here.
 *
 * `candidateProfile` is the ADR-016 §4 / ADR-017 §3 migration: the shared `MEDUI-PROFILE-RENDERED`
 * `{profile, check}` identity the outcome's local profile maps onto, recorded *beside* the retained
 * `observationProfile` so the two run together (`spec/profiles.md`: "run old and candidate
 * obligations together, retain both reports"). It is derived here from the local profile the writer
 * has already validated, not carried through the driver - there is no independent source to check it
 * against, and the mapping is pure. An outcome whose local profile has no shared equivalent
 * (`LocalizedTextPresence` / `mdux.local/ink-coverage`) carries no `candidateProfile` member: it
 * stays implementation-local after the migration.
 */
[[nodiscard]] std::optional<evj::Value> outcomeToJson(const Outcome& outcome) {
    evj::Value profile = evj::Value::emptyObject();
    if (!put(profile, "id", evj::Value::string(std::string{outcome.profile.id()}))
        || !put(profile, "version", evj::Value::unsignedInteger(outcome.profile.version()))) {
        return std::nullopt;
    }

    evj::Value entry = evj::Value::emptyObject();
    if (!put(entry, "check", evj::Value::string(outcome.check)) || !put(entry, "finding", evj::Value::string(std::string{mdux::verify::spell(outcome.finding)}))
        || !put(entry, "nodeId", evj::Value::string(outcome.nodeId)) || !put(entry, "observationProfile", std::move(profile))
        || !put(entry, "scope", evj::Value::string(outcome.scope))) {
        return std::nullopt;
    }

    if (const auto canonical = mdux::verify::canonicalRenderedCheckFor(outcome.profile); canonical.has_value()) {
        evj::Value candidateProfile = evj::Value::emptyObject();
        evj::Value candidateCheck   = evj::Value::emptyObject();
        if (!put(candidateProfile, "id", evj::Value::string(std::string{canonical->profileId}))
            || !put(candidateProfile, "version", evj::Value::unsignedInteger(canonical->profileVersion))
            || !put(candidateCheck, "id", evj::Value::string(std::string{canonical->checkId}))
            || !put(candidateCheck, "version", evj::Value::unsignedInteger(canonical->checkVersion))) {
            return std::nullopt;
        }
        evj::Value candidate = evj::Value::emptyObject();
        if (!put(candidate, "check", std::move(candidateCheck)) || !put(candidate, "profile", std::move(candidateProfile))
            || !put(entry, "candidateProfile", std::move(candidate))) {
            return std::nullopt;
        }
    }
    return entry;
}

}  // namespace

namespace {

/// Writes `text` to `path`, whole. Returns false on any stream failure.
[[nodiscard]] bool writeWhole(const std::filesystem::path& path, std::string_view text) {
    std::ofstream out{path, std::ios::binary | std::ios::trunc};
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    return static_cast<bool>(out);
}

void removeQuietly(const std::filesystem::path& path) {
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

}  // namespace

std::string_view describe(ArtifactError error) noexcept {
    switch (error) {
        case ArtifactError::NotRun:
            return "the verification run could not be made, so there are no outcomes to record";
        case ArtifactError::NoObligations:
            return "the run discharged no obligations, and a verification of nothing is not evidence";
        case ArtifactError::OutcomeMismatch:
            return "the run produced a different number of outcomes than it enumerated obligations";
        case ArtifactError::ObservationProfileInvalid:
            return "an outcome carries no observation profile, or one that is not the profile its check reports under";
        case ArtifactError::MalformedReport:
            return "the screen bundle's report.json is not a bake report";
        case ArtifactError::ReportRewriteFailed:
            return "the extended bake report failed its own validation";
        case ArtifactError::SerializationFailed:
            return "canonical JSON refused a verification member";
        case ArtifactError::PublishFailed:
            return "the bundle could not be written; it has been left as it was";
    }
    return "unknown verification artifact error";
}

mdux::core::Result<std::string, ArtifactError> writeVerification(const RunResult& result, std::string_view screenId) {
    // Only a run that actually rendered and evaluated may be serialized. ADR-014 decision 3 makes a
    // skipped check a failure; #254 adds that a run which could not be made must fail artifact
    // production rather than commit a file that looks like a verification of nothing.
    if (result.state != RunState::Passed && result.state != RunState::ChecksFailed) {
        return err(ArtifactError::NotRun);
    }
    if (result.obligations.empty()) {
        return err(ArtifactError::NoObligations);
    }
    if (result.outcomes.size() != result.obligations.size()) {
        return err(ArtifactError::OutcomeMismatch);
    }
    // Equal counts are not coverage. The driver appends an outcome per obligation in one pass, so
    // these agree today - but this writer is what turns them into committed evidence, and an
    // outcome recorded against an obligation the run did not enumerate is exactly the claim the
    // artifact must not be able to make. Checking the pairing costs one comparison per obligation.
    for (std::size_t index = 0; index < result.obligations.size(); ++index) {
        const Obligation& obligation = result.obligations[index];
        const Outcome&    outcome    = result.outcomes[index];
        if (outcome.nodeId != obligation.nodeId || outcome.scope != obligation.scope || outcome.check != obligation.check) {
            return err(ArtifactError::OutcomeMismatch);
        }
        // The same "derive, don't trust" rule ADR-014 decision 2 states for expectations, applied to
        // the identity ADR-016 adds: the profile the driver attached must be exactly the one this
        // check reports under. A missing profile (`{"", 0}`) or a digest profile on a `ColorHash`
        // outcome would put an unidentified or misidentified observation into a byte-compared file,
        // which is the guarantee this field exists to make. `profileForCheckName()` is the same
        // resolver the driver used, so this cannot disagree with it by construction.
        const std::optional<mdux::verify::ObservationProfile> expected = mdux::verify::profileForCheckName(outcome.check);
        if (!expected.has_value() || !outcome.profile.valid() || outcome.profile != *expected) {
            return err(ArtifactError::ObservationProfileInvalid);
        }
    }

    std::vector<evj::Value> inputs;
    inputs.reserve(result.inputs.size());
    for (const BoundArtifact& input : result.inputs) {
        auto entry = inputToJson(input);
        if (!entry.has_value())
            return err(ArtifactError::SerializationFailed);
        inputs.push_back(std::move(*entry));
    }

    std::vector<evj::Value> outcomes;
    outcomes.reserve(result.outcomes.size());
    for (const Outcome& outcome : result.outcomes) {
        auto entry = outcomeToJson(outcome);
        if (!entry.has_value())
            return err(ArtifactError::SerializationFailed);
        outcomes.push_back(std::move(*entry));
    }

    // The render scopes, in the order the run rendered them, so a reader can see that every
    // approved locale was covered rather than inferring it from the outcome list.
    std::vector<evj::Value> scopes;
    for (const Obligation& obligation : result.obligations) {
        const bool seen = std::ranges::any_of(scopes, [&obligation](const evj::Value& scope) {
            const auto text = scope.asString();
            return text.has_value() && *text == obligation.scope;
        });
        if (!seen)
            scopes.push_back(evj::Value::string(obligation.scope));
    }

    const evidence::PackageHeader header{.schemaVersion = evidence::kSchemaVersion, .id = std::string{screenId}, .kind = "screen"};
    evj::Value                    document = evj::Value::emptyObject();
    if (!header.writeInto(document).has_value()) {
        return err(ArtifactError::SerializationFailed);
    }
    if (!put(document, "inputs", evj::Value::array(std::move(inputs))) || !put(document, "outcomes", evj::Value::array(std::move(outcomes)))
        || !put(document, "renderScopes", evj::Value::array(std::move(scopes)))) {
        return err(ArtifactError::SerializationFailed);
    }

    auto text = evj::write(document);
    if (!text.has_value()) {
        return err(ArtifactError::SerializationFailed);
    }
    return *text;
}

mdux::core::Result<evj::Value, ArtifactError> verificationOptions(const RunResult& result) {
    std::vector<evj::Value> locales;
    for (const Obligation& obligation : result.obligations) {
        const bool seen = std::ranges::any_of(locales, [&obligation](const evj::Value& locale) {
            const auto text = locale.asString();
            return text.has_value() && *text == obligation.scope;
        });
        if (!seen)
            locales.push_back(evj::Value::string(obligation.scope));
    }

    evj::Value options = evj::Value::emptyObject();
    if (!put(options, "locales", evj::Value::array(std::move(locales)))) {
        return err(ArtifactError::SerializationFailed);
    }
    return options;
}

mdux::core::Result<std::string, ArtifactError>
extendReport(std::string_view reportText, std::string_view verificationJson, const evj::Value& options, std::string_view toolVersion) {
    auto report = evidence::BakeReport::parse(reportText);
    if (!report.has_value()) {
        return err(ArtifactError::MalformedReport);
    }

    // Appended rather than inserted: `mdux-meduic` writes `goldens.json` then `package.json`, so
    // appending `verification.json` keeps the list in the sorted order a reader expects. report.json
    // stays absent from its own outputs - a file cannot carry its own digest.
    const auto bytes = std::as_bytes(std::span{verificationJson.data(), verificationJson.size()});
    report->outputs.push_back({.path = std::string{verificationFileName}, .sha256 = evidence::sha256(bytes)});

    evj::Value resolved = report->options.kind() == evj::Value::Kind::Object ? report->options : evj::Value::emptyObject();
    if (!put(resolved, "verification", options)) {
        return err(ArtifactError::SerializationFailed);
    }
    report->options = std::move(resolved);

    // The stage that says who wrote the file just added. The report's `tool` names the compiler
    // this bake is registered to and stays that way; this is the rest of the chain.
    report->stages.push_back({.tool = std::string{artifactToolName}, .toolVersion = std::string{toolVersion}, .output = std::string{verificationFileName}});

    auto text = report->write();
    if (!text.has_value()) {
        return err(ArtifactError::ReportRewriteFailed);
    }
    return *text;
}

mdux::core::ResultVoid<ArtifactError> publishBundle(std::span<const BundleFile> files, const PromoteStep& promote) {
    const auto move = [&promote](const std::filesystem::path& from, const std::filesystem::path& to) -> std::error_code {
        if (promote) {
            return promote(from, to);
        }
        std::error_code failure;
        std::filesystem::rename(from, to, failure);
        return failure;
    };

    std::vector<std::filesystem::path>                staged;
    std::vector<std::optional<std::filesystem::path>> displaced(files.size());
    staged.reserve(files.size());

    const auto abandonStaged = [&staged] {
        for (const std::filesystem::path& path : staged) {
            removeQuietly(path);
        }
    };

    // 1. Every file lands beside its target first, so a serialization or disk failure happens
    //    before anything the bundle consists of has been touched.
    for (const BundleFile& file : files) {
        std::filesystem::path temporary = file.path;
        temporary                      += ".staged";
        if (!writeWhole(temporary, file.text)) {
            removeQuietly(temporary);
            abandonStaged();
            return err(ArtifactError::PublishFailed);
        }
        staged.push_back(std::move(temporary));
    }

    // 2. Existing targets move aside rather than being overwritten, so there is something to
    //    restore. A file that did not exist stays recorded as absent.
    for (std::size_t index = 0; index < files.size(); ++index) {
        if (!std::filesystem::exists(files[index].path)) {
            continue;
        }
        std::filesystem::path previous = files[index].path;
        previous                      += ".previous";
        if (const std::error_code failure = move(files[index].path, previous); failure) {
            for (std::size_t done = 0; done < index; ++done) {
                if (displaced[done].has_value()) {
                    static_cast<void>(move(*displaced[done], files[done].path));
                }
            }
            abandonStaged();
            return err(ArtifactError::PublishFailed);
        }
        displaced[index] = std::move(previous);
    }

    // 3. Promote. A failure here is the case this whole dance exists for: everything already
    //    promoted goes back to what it was, and a target that had no previous version is removed
    //    rather than left holding a file the bundle never had.
    for (std::size_t index = 0; index < files.size(); ++index) {
        if (const std::error_code failure = move(staged[index], files[index].path); failure) {
            for (std::size_t done = 0; done < index; ++done) {
                removeQuietly(files[done].path);
                if (displaced[done].has_value()) {
                    static_cast<void>(move(*displaced[done], files[done].path));
                }
            }
            for (std::size_t rest = index; rest < files.size(); ++rest) {
                removeQuietly(staged[rest]);
                if (displaced[rest].has_value()) {
                    static_cast<void>(move(*displaced[rest], files[rest].path));
                }
            }
            return err(ArtifactError::PublishFailed);
        }
    }

    for (const auto& previous : displaced) {
        if (previous.has_value()) {
            removeQuietly(*previous);
        }
    }
    return {};
}

}  // namespace mdux::tools::verify
