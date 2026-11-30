// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-15
//
// MduX — tests/medui
// Role: The pinned `Compliatory/MedUI` conformance cases, run against this parser.
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (host tools zone)
// Compliance: ADR-011 The deterministic `.medui` compile boundary
// LLM: Runs the pinned MedUI compiler case corpus; read CorpusFixture.hpp and MEDUI-DEC-005. Expectations come only
//      from case.json, and each capability claimed in medui-conformance.toml must be backed by an executed case.
//
// Every expectation is read from the pinned checkout's `case.json`, never from a copy in this
// file. A hand-written copy is a second source of truth: the shared contract can change an
// expected code or position and a copy keeps passing, which is the one thing pinning a contract
// is supposed to prevent.
//
// `MEDUI-DEC-005` says a consumer "must not silently skip a claimed phase". Two rules follow:
//
// - CI has the checkout, so a missing one there is a failure rather than a skip. A developer
//   without it gets a notice on stderr; `CI` in the environment turns that into a hard failure,
//   so the run that produces evidence can never be vacuous.
// - A capability named in `medui-conformance.toml` must be one this file can actually observe,
//   and must be backed by a case that really executed. Claiming a phase with no adapter fails
//   here instead of passing quietly.
//
// Syntax, semantics, layout and safety are observable: `md::parse` answers syntax acceptance,
// `md::analyze` checks the portable theme-token and per-locale key views in semantic case inputs,
// `md::resolveLayout` runs the integer-only bounded solver, and `md::validateSafetyAnnotations`
// applies the `@safety_critical` rules (#196).
//
// The safety adapter deliberately does not run semantic analysis first. Those rules are decidable
// from source alone, the shared case schema carries no inputs for a safety case, and a screen that
// declares no `surface:` - as `MEDUI-CASE-SAFETY-MISSING-REQUIREMENT` does not - cannot reach the
// solver at all. Running analyze would add theme and locale findings the case never claimed.

import std;
import speclab;
import mdux.core.result;
import mdux.evidence.json;
import mdux.text.schema;
import mdux.tools.cli;
import mdux.tools.medui.ast;
import mdux.tools.medui.diagnostics;
import mdux.tools.medui.goldens;
import mdux.tools.medui.grammar;
import mdux.tools.medui.layout;
import mdux.tools.medui.parser;
import mdux.tools.medui.semantic;
import mdux.tools.schema;
import mdux.tools.toml;

#include "../framework/SpecLabBridge.hpp"
#include "../conformance/CorpusFixture.hpp"

namespace {

namespace md   = mdux::tools::medui;
namespace cli  = mdux::tools::cli;
namespace json = mdux::evidence::json;

// The corpus location, the checkout-revision reader, the consumer-manifest reader and validator,
// and the JSON helpers are shared with `conformance_spec`; see `tests/conformance/CorpusFixture.hpp`.
using namespace mdux::conformance;

// ---------------------------------------------------------------------------
// conformance/**/case.json
// ---------------------------------------------------------------------------

struct ExpectedDiagnostic {
    std::string code;
    std::size_t line{0};
    std::size_t column{0};
};

struct TextPackageInput {
    std::string              locale;
    std::vector<std::string> keys;
};

struct Case {
    std::string                     id;
    std::string                     phase;
    std::filesystem::path           source;
    bool                            valid{false};
    std::vector<ExpectedDiagnostic> diagnostics;
    std::vector<std::string>        themeTokens;
    std::vector<TextPackageInput>   textPackages;
    std::vector<std::string>        templates;  ///< resolvable NumericDisplay template ids (MEDUI-E035)
    std::vector<std::string>        imageIds;   ///< resolvable img("ID") ids (MEDUI-E035)
};

[[nodiscard]] Case readCase(const std::filesystem::path& path) {
    const std::string text     = readFile(path);
    const auto        document = json::parse(text);
    if (!document) {
        fail(std::format("{}: is not valid JSON", path.generic_string()));
    }

    Case result;
    result.id    = requireString(*document, "id", path);
    result.phase = requireString(*document, "phase", path);

    const std::string source = requireString(*document, "source", path);
    if (source.contains('/') || source.contains('\\') || !source.ends_with(".medui")) {
        fail(std::format("{}: source must be a sibling .medui file, got '{}'", path.generic_string(), source));
    }
    result.source = path.parent_path() / source;

    // `case.schema.json` binds the phase to the directory holding the case, so a case filed under
    // the wrong phase is a contract error rather than something to route around.
    const std::string directoryPhase = path.parent_path().parent_path().filename().string();
    if (result.phase != directoryPhase) {
        fail(std::format("{}: declares phase '{}' but sits under '{}'", path.generic_string(), result.phase, directoryPhase));
    }

    if (const json::Value* inputs = document->find("inputs")) {
        if (inputs->kind() != json::Value::Kind::Object) {
            fail(std::format("{}: member 'inputs' is not an object", path.generic_string()));
        }
        rejectUnknownMembers(*inputs, {"themeTokens", "textPackages", "templates", "imageIds"}, "inputs", path);
        const auto readStringList = [&](std::string_view key, std::vector<std::string>& into) {
            if (inputs->find(key) == nullptr) {
                return;
            }
            for (const json::Value& entry : requireArray(*inputs, key, path)) {
                const auto value = entry.asString();
                if (!value) {
                    fail(std::format("{}: {} contains a non-string", path.generic_string(), key));
                }
                into.emplace_back(*value);
            }
        };
        if (inputs->find("themeTokens") != nullptr) {
            for (const json::Value& token : requireArray(*inputs, "themeTokens", path)) {
                const auto value = token.asString();
                if (!value) {
                    fail(std::format("{}: themeTokens contains a non-string", path.generic_string()));
                }
                result.themeTokens.emplace_back(*value);
            }
        }
        readStringList("templates", result.templates);
        readStringList("imageIds", result.imageIds);
        if (inputs->find("textPackages") != nullptr) {
            for (const json::Value& package : requireArray(*inputs, "textPackages", path)) {
                if (package.kind() != json::Value::Kind::Object) {
                    fail(std::format("{}: textPackages contains a non-object", path.generic_string()));
                }
                rejectUnknownMembers(package, {"locale", "keys"}, "text package", path);
                TextPackageInput packageInput{.locale = requireString(package, "locale", path), .keys = {}};
                for (const json::Value& key : requireArray(package, "keys", path)) {
                    const auto value = key.asString();
                    if (!value) {
                        fail(std::format("{}: text package keys contains a non-string", path.generic_string()));
                    }
                    packageInput.keys.emplace_back(*value);
                }
                result.textPackages.push_back(std::move(packageInput));
            }
        }
    }

    const json::Value& expected = member(*document, "expected", path);
    result.valid                = requireBool(expected, "valid", path);
    for (const json::Value& entry : requireArray(expected, "diagnostics", path)) {
        result.diagnostics.push_back(
            {.code = requireString(entry, "code", path), .line = requirePosition(entry, "line", path), .column = requirePosition(entry, "column", path)});
    }
    return result;
}

/// @brief Compares the canonical contract dictionary with the executable transcription.
///
/// Checking both at the pinned revision prevents a new or renamed field from becoming an
/// unreviewed local dialect merely because implementation and unit tests copied the old table.
using DictionaryEntry = std::tuple<std::string, std::string, bool>;

[[nodiscard]] std::vector<std::string> backtickValues(std::string_view cell) {
    std::vector<std::string> values;
    std::size_t              cursor = 0;
    for (;;) {
        const std::size_t open = cell.find('`', cursor);
        if (open == std::string_view::npos) {
            break;
        }
        const std::size_t close = cell.find('`', open + 1);
        if (close == std::string_view::npos) {
            fail("spec/component-model.md contains an unterminated backtick value");
        }
        values.emplace_back(cell.substr(open + 1, close - open - 1));
        cursor = close + 1;
    }
    return values;
}

[[nodiscard]] std::vector<std::string_view> tableCells(std::string_view line) {
    std::vector<std::string_view> cells;
    std::size_t                   start = 1;
    for (;;) {
        const std::size_t separator = line.find('|', start);
        if (separator == std::string_view::npos) {
            break;
        }
        std::string_view cell = line.substr(start, separator - start);
        while (!cell.empty() && std::isspace(static_cast<unsigned char>(cell.front())) != 0) {
            cell.remove_prefix(1);
        }
        while (!cell.empty() && std::isspace(static_cast<unsigned char>(cell.back())) != 0) {
            cell.remove_suffix(1);
        }
        cells.push_back(cell);
        start = separator + 1;
    }
    return cells;
}

[[nodiscard]] std::set<DictionaryEntry> contractDictionary(const std::filesystem::path& checkout) {
    const std::filesystem::path path = checkout / "spec" / "component-model.md";
    std::istringstream          lines{readFile(path)};
    std::set<DictionaryEntry>   entries;
    bool                        inTable = false;
    for (std::string line; std::getline(lines, line);) {
        if (line.starts_with("| Construct |")) {
            inTable = true;
            continue;
        }
        if (!inTable) {
            continue;
        }
        if (!line.starts_with('|')) {
            break;
        }
        if (line.starts_with("|---")) {
            continue;
        }

        const std::vector<std::string_view> cells = tableCells(line);
        if (cells.size() != 3) {
            fail(std::format("{}: malformed component dictionary row '{}'", path.generic_string(), line));
        }
        const std::vector<std::string> component = backtickValues(cells[0]);
        if (component.size() != 1) {
            fail(std::format("{}: component dictionary row has no single component name", path.generic_string()));
        }
        for (const std::string& field : backtickValues(cells[1])) {
            entries.emplace(component.front(), field, true);
        }
        for (const std::string& field : backtickValues(cells[2])) {
            entries.emplace(component.front(), field, false);
        }
    }
    if (entries.empty()) {
        fail(std::format("{}: component dictionary table is empty or missing", path.generic_string()));
    }
    return entries;
}

[[nodiscard]] std::set<DictionaryEntry> implementedDictionary() {
    std::set<DictionaryEntry> entries;
    for (const md::ComponentRule& component : md::componentDictionary()) {
        for (const md::FieldRule& field : component.fields) {
            entries.emplace(component.name, field.name, field.required);
        }
    }
    return entries;
}

/// @brief A closed named value as (component, field, member), e.g. (`CriticalButton`, `on_press`,
/// `TriggerHalt`). The component is part of the identity: two components may share a field name, and
/// a member accepted on the wrong one is an extension like any other.
using NamedValueEntry = std::tuple<std::string, std::string, std::string>;

/// @brief Reads the pinned "Closed named values" table, whose continuation rows leave the field and
/// component blank.
[[nodiscard]] std::set<NamedValueEntry> contractNamedValues(const std::filesystem::path& checkout) {
    const std::filesystem::path path = checkout / "spec" / "component-model.md";
    std::istringstream          lines{readFile(path)};
    std::set<NamedValueEntry>   entries;
    bool                        inTable = false;
    std::string                 field;
    std::string                 component;
    for (std::string line; std::getline(lines, line);) {
        if (line.starts_with("| Field | Component | Members |")) {
            inTable = true;
            continue;
        }
        if (!inTable) {
            continue;
        }
        if (!line.starts_with('|')) {
            break;
        }
        if (line.starts_with("|---")) {
            continue;
        }
        const std::vector<std::string_view> cells = tableCells(line);
        if (cells.size() != 4) {
            fail(std::format("{}: malformed closed named-value row '{}'", path.generic_string(), line));
        }
        if (const std::vector<std::string> named = backtickValues(cells[0]); !named.empty()) {
            field = named.front();
            const std::vector<std::string> owner = backtickValues(cells[1]);
            if (owner.size() != 1) {
                fail(std::format("{}: closed named-value row '{}' names no single component", path.generic_string(), line));
            }
            component = owner.front();
        }
        const std::vector<std::string> member = backtickValues(cells[2]);
        if (field.empty() || member.size() != 1) {
            fail(std::format("{}: closed named-value row '{}' names no single member of a field", path.generic_string(), line));
        }
        entries.emplace(component, field, member.front());
    }
    if (entries.empty()) {
        fail(std::format("{}: closed named-value table is empty or missing", path.generic_string()));
    }
    return entries;
}

/// @brief The closed named values the compiler accepts, from the grammar it publishes: every member
/// of a set, on every component field whose domain is that set.
[[nodiscard]] std::set<NamedValueEntry> implementedNamedValues() {
    const json::Value  document   = md::grammar();
    const json::Value* named      = document.find("namedValues");
    const json::Value* domains    = document.find("fieldDomains");
    const json::Value* components = document.find("components");
    if (named == nullptr || domains == nullptr || components == nullptr) {
        fail("the compiler's grammar publishes no namedValues, fieldDomains or components");
    }
    const auto stringAt = [](const json::Value& object, std::string_view key) {
        const json::Value* value = object.find(key);
        return value == nullptr ? std::string{} : std::string{value->asString().value_or("")};
    };

    // A domain whose form is "a member of namedValues.<set>" draws its values from that set.
    constexpr std::string_view setPrefix = "a member of namedValues.";
    std::map<std::string, std::string> setOfDomain;
    for (const json::Value& domain : domains->elements()) {
        if (const std::string form = stringAt(domain, "form"); form.starts_with(setPrefix)) {
            setOfDomain.emplace(stringAt(domain, "name"), form.substr(setPrefix.size()));
        }
    }

    std::set<NamedValueEntry> entries;
    for (const json::Value& component : components->elements()) {
        const json::Value* fields = component.find("fields");
        if (fields == nullptr) {
            continue;
        }
        for (const json::Value& field : fields->elements()) {
            const auto set = setOfDomain.find(stringAt(field, "domain"));
            if (set == setOfDomain.end()) {
                continue;
            }
            const json::Value* members = named->find(set->second);
            if (members == nullptr) {
                fail(std::format("the compiler's grammar names namedValues.{} and publishes no such set", set->second));
            }
            for (const json::Value& member : members->elements()) {
                entries.emplace(stringAt(component, "name"), stringAt(field, "name"), std::string{member.asString().value_or("")});
            }
        }
    }
    return entries;
}

/// @brief Reads every registered `MEDUI-E###` code from the pinned `spec/diagnostics.md`.
[[nodiscard]] std::set<std::string> contractDiagnosticCodes(const std::filesystem::path& checkout) {
    const std::filesystem::path path = checkout / "spec" / "diagnostics.md";
    std::istringstream          lines{readFile(path)};
    std::set<std::string>       codes;
    for (std::string line; std::getline(lines, line);) {
        if (!line.starts_with("| `MEDUI-E")) {
            continue;
        }
        const std::vector<std::string> code = backtickValues(tableCells(line).front());
        if (code.size() != 1) {
            fail(std::format("{}: diagnostic row '{}' names no single code", path.generic_string(), line));
        }
        codes.insert(code.front());
    }
    if (codes.empty()) {
        fail(std::format("{}: diagnostic registry is empty or missing", path.generic_string()));
    }
    return codes;
}

[[nodiscard]] std::set<std::string> implementedDiagnosticCodes() {
    std::set<std::string> codes;
    for (const md::CodeInfo& entry : md::registry()) {
        codes.emplace(entry.id);
    }
    return codes;
}

/// @brief One `# local-extension: <Entry> <draft-id>` label of `medui-conformance.toml` (ADR-027 D3),
/// split into the entry form it names: a component, `Component.field`, `Component.field=Member`, or an
/// implementation-local `MDUX-X###` diagnostic. The inventory lint checks the form; this only splits it.
struct LocalLabel {
    std::string entry;
    std::string component;
    std::string field;
    std::string member;
    std::string diagnostic;
};

[[nodiscard]] std::vector<LocalLabel> localExtensionLabels() {
    const std::filesystem::path path = std::filesystem::path{MDUX_REPO_ROOT} / "medui-conformance.toml";
    std::istringstream          lines{readFile(path)};
    constexpr std::string_view  prefix = "# local-extension:";
    std::vector<LocalLabel>     labels;
    for (std::string line; std::getline(lines, line);) {
        if (!line.starts_with(prefix)) {
            continue;
        }
        std::istringstream words{line.substr(prefix.size())};
        std::string        entry;
        std::string        draft;
        std::string        extra;
        if (!(words >> entry >> draft) || (words >> extra)) {
            fail(std::format("{}: malformed local-extension label '{}'", path.generic_string(), line));
        }
        LocalLabel label{.entry = entry};
        if (entry.starts_with("MDUX-X")) {
            label.diagnostic = entry;
        } else {
            const std::size_t dot = entry.find('.');
            label.component       = entry.substr(0, dot);
            if (dot != std::string::npos) {
                const std::string rest  = entry.substr(dot + 1);
                const std::size_t equal = rest.find('=');
                label.field             = rest.substr(0, equal);
                if (equal != std::string::npos) {
                    label.member = rest.substr(equal + 1);
                }
            }
        }
        labels.push_back(std::move(label));
    }
    return labels;
}

/// @brief Compares every kind of dictionary entry the compiler accepts with the pinned contract.
///
/// ADR-027 D3 labels an entry the pin does not define. The comparison is exact once the labelled
/// entries are set aside, so an unlabelled extension fails it; and a label on an entry the pin does
/// define fails it too, so a local-extension claim cannot be made about the contract's own entries.
void checkComponentDictionary(const std::filesystem::path& checkout, mdux::spec::Checks& checks) {
    const std::set<DictionaryEntry> contract       = contractDictionary(checkout);
    const std::set<NamedValueEntry> contractValues = contractNamedValues(checkout);
    const std::set<std::string>     contractCodes  = contractDiagnosticCodes(checkout);
    std::set<DictionaryEntry>       implemented    = implementedDictionary();
    std::set<NamedValueEntry>       values         = implementedNamedValues();
    std::set<std::string>           codes          = implementedDiagnosticCodes();

    for (const LocalLabel& label : localExtensionLabels()) {
        const auto inComponent = [&label](const auto& entry) { return std::get<0>(entry) == label.component; };
        const auto inField     = [&](const auto& entry) { return inComponent(entry) && std::get<1>(entry) == label.field; };
        bool       pinned      = false;
        if (!label.diagnostic.empty()) {
            pinned = contractCodes.contains(label.diagnostic);
            codes.erase(label.diagnostic);
        } else if (label.field.empty()) {
            pinned = std::ranges::any_of(contract, inComponent);
            std::erase_if(implemented, inComponent);
            std::erase_if(values, inComponent);
        } else if (label.member.empty()) {
            pinned = std::ranges::any_of(contract, inField);
            std::erase_if(implemented, inField);
            std::erase_if(values, inField);
        } else {
            const NamedValueEntry member{label.component, label.field, label.member};
            pinned = contractValues.contains(member);
            values.erase(member);
        }
        checks.expect(!pinned,
                      std::format("medui-conformance.toml labels {} a local extension, but the pinned contract "
                                  "defines it",
                                  label.entry));
    }

    checks.expect(implemented == contract,
                  "the implemented component/field/requiredness set, less labelled local extensions, exactly "
                  "matches the pinned spec/component-model.md table");
    checks.expect(values == contractValues,
                  "the implemented closed named values, less labelled local extensions, exactly match the "
                  "pinned spec/component-model.md 'Closed named values' table");
    checks.expect(codes == contractCodes,
                  "the implemented diagnostic codes, less labelled local extensions, exactly match the pinned "
                  "spec/diagnostics.md registry");
}

[[nodiscard]] std::vector<Case> loadCases(const std::filesystem::path& root) {
    std::vector<std::filesystem::path> paths;
    const std::filesystem::path        directory = root / "conformance";
    if (!std::filesystem::is_directory(directory)) {
        fail(std::format("{} has no conformance/ directory; is MEDUI_CONFORMANCE_DIR pointing at "
                         "a Compliatory/MedUI checkout?",
                         root.generic_string()));
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator{directory}) {
        if (entry.is_regular_file() && entry.path().filename() == "case.json") {
            paths.push_back(entry.path());
        }
    }
    std::ranges::sort(paths);

    std::vector<Case> cases;
    cases.reserve(paths.size());
    for (const std::filesystem::path& path : paths) {
        cases.push_back(readCase(path));
    }
    return cases;
}

// ---------------------------------------------------------------------------
// Running one case
// ---------------------------------------------------------------------------

[[nodiscard]] std::string join(const std::vector<std::string>& parts) {
    std::string joined;
    for (const std::string& part : parts) {
        if (!joined.empty()) {
            joined += ", ";
        }
        joined += part;
    }
    return joined;
}

[[nodiscard]] std::string codesOf(const std::vector<cli::Diagnostic>& diagnostics) {
    if (diagnostics.empty()) {
        return "no diagnostics";
    }
    std::string joined;
    for (const cli::Diagnostic& diagnostic : diagnostics) {
        if (!joined.empty()) {
            joined += ", ";
        }
        joined += std::format("{} at {}:{}", diagnostic.code, diagnostic.line, diagnostic.column);
    }
    return joined;
}

/// Collects authored external names so layout cases can pass the semantic shape gate without
/// inventing theme, locale, or resource-identifier failures that belong to the semantics phase.
void collectLayoutSemanticNames(const md::ast::Node&   node,
                                std::set<std::string>& themeTokens,
                                std::set<std::string>& textKeys,
                                std::set<std::string>& imageIds,
                                std::set<std::string>& templateIds) {
    const auto collectValue = [&](auto&& self, const md::ast::Value& value) -> void {
        if (value.kind == md::ast::ValueKind::ColorToken) {
            themeTokens.insert(value.text);
        } else if (value.kind == md::ast::ValueKind::TextKey) {
            textKeys.insert(value.text);
        } else if (value.kind == md::ast::ValueKind::ImageRef) {
            imageIds.insert(value.text);
        }
        for (const std::shared_ptr<md::ast::Value>& element : value.list) {
            if (element != nullptr) {
                self(self, *element);
            }
        }
    };

    for (const md::ast::Field& field : node.fields) {
        if (field.value != nullptr) {
            collectValue(collectValue, *field.value);
            if (node.component == "NumericDisplay" && field.name == "template" && field.value->kind == md::ast::ValueKind::String) {
                templateIds.insert(field.value->text);
            }
        }
    }
    for (const md::ast::Node& child : node.children) {
        collectLayoutSemanticNames(child, themeTokens, textKeys, imageIds, templateIds);
    }
}

/// Views over an owning string container, for the `SemanticInputs` spans.
[[nodiscard]] std::vector<std::string_view> asViews(const std::vector<std::string>& values) {
    std::vector<std::string_view> views;
    views.reserve(values.size());
    for (const std::string& value : values) {
        views.push_back(value);
    }
    return views;
}

[[nodiscard]] std::vector<std::string_view> asViews(const std::set<std::string>& values) {
    std::vector<std::string_view> views;
    views.reserve(values.size());
    for (const std::string& value : values) {
        views.push_back(value);
    }
    return views;
}

/// `spec/diagnostics.md`, "Positions in conformance cases": a pinned position is matched as far as
/// the declared precision goes, and reporting more than was declared fails. The declaration is
/// checked rather than tolerated, so precision cannot move in either direction without a manifest
/// edit. MduX reports `0` for "unknown", which is how an absent position is spelled.
void checkPosition(const Case& item, const ExpectedDiagnostic& expected, const cli::Diagnostic& got, Positions positions, mdux::spec::Checks& checks) {
    switch (positions) {
        case Positions::Full:
            checks.expect(got.line == expected.line && got.column == expected.column,
                          std::format("{}: {} at {}:{}, got {}:{}", item.id, expected.code, expected.line, expected.column, got.line, got.column));
            return;
        case Positions::LineOnly:
            checks.expect(got.line == expected.line, std::format("{}: {} at line {}, got {}", item.id, expected.code, expected.line, got.line));
            checks.expect(got.column == 0,
                          std::format("{}: medui-conformance.toml declares positions = \"line-only\", "
                                      "but {} reported column {}. Raise the declaration to \"full\" so "
                                      "the pinned column {} is checked.",
                                      item.id,
                                      expected.code,
                                      got.column,
                                      expected.column));
            return;
        case Positions::None:
            checks.expect(got.line == 0 && got.column == 0,
                          std::format("{}: medui-conformance.toml declares positions = \"none\", but "
                                      "{} reported {}:{}. Raise the declaration so the pinned position "
                                      "{}:{} is checked.",
                                      item.id,
                                      expected.code,
                                      got.line,
                                      got.column,
                                      expected.line,
                                      expected.column));
            return;
    }
}

void runCase(const Case& item, Positions positions, mdux::spec::Checks& checks) {
    const std::string            source      = readFile(item.source);
    const std::string            file        = item.source.filename().string();
    const md::ParseResult        parsed      = md::parse(source, file);
    std::vector<cli::Diagnostic> diagnostics = parsed.diagnostics;

    if (item.phase == "semantics" && parsed.screen) {
        const std::vector<std::string_view> themeTokens  = asViews(item.themeTokens);
        const std::vector<std::string_view> templateIds  = asViews(item.templates);
        const std::vector<std::string_view> imageIds     = asViews(item.imageIds);

        std::vector<mdux::text::TextPackage> packages;
        packages.reserve(item.textPackages.size());
        for (const TextPackageInput& input : item.textPackages) {
            mdux::text::TextPackage package;
            package.header.id   = std::format("shared-conformance-{}", input.locale);
            package.atlasId     = "shared-conformance-atlas";
            package.locale      = input.locale;
            package.sidecarPath = "runs.bin";
            for (const std::string& key : input.keys) {
                package.runs.push_back(mdux::text::TextRun{.id = key, .byteOffset = 0, .byteLength = 0, .sha256 = {}});
            }
            packages.push_back(std::move(package));
        }

        md::SemanticResult semantic = md::analyze(*parsed.screen,
                                                 file,
                                                 md::SemanticInputs{.themeTokens         = themeTokens,
                                                                    .textPackages        = packages,
                                                                    .numericTemplateNames = templateIds,
                                                                    .imageIds            = imageIds});
        diagnostics.insert(diagnostics.end(), std::make_move_iterator(semantic.diagnostics.begin()), std::make_move_iterator(semantic.diagnostics.end()));
    }
    if (item.phase == "layout" && parsed.screen && diagnostics.empty()) {
        std::set<std::string> themeTokenStorage;
        std::set<std::string> textKeyStorage;
        std::set<std::string> imageIdStorage;
        std::set<std::string> templateIdStorage;
        for (const md::ast::Node& node : parsed.screen->nodes) {
            collectLayoutSemanticNames(node, themeTokenStorage, textKeyStorage, imageIdStorage, templateIdStorage);
        }

        const std::vector<std::string_view> themeTokens  = asViews(themeTokenStorage);
        const std::vector<std::string_view> layoutImages = asViews(imageIdStorage);
        const std::vector<std::string_view> layoutTmpls  = asViews(templateIdStorage);

        mdux::text::TextPackage textPackage;
        textPackage.header.id   = "shared-layout-semantic-gate";
        textPackage.atlasId     = "shared-layout-atlas";
        textPackage.locale      = "shared-layout-locale";
        textPackage.sidecarPath = "runs.bin";
        for (const std::string& key : textKeyStorage) {
            textPackage.runs.push_back(mdux::text::TextRun{.id = key, .byteOffset = 0, .byteLength = 0, .sha256 = {}});
        }
        const std::array textPackages{textPackage};

        md::SemanticResult semantic = md::analyze(*parsed.screen,
                                                 file,
                                                 md::SemanticInputs{.themeTokens          = themeTokens,
                                                                    .textPackages         = textPackages,
                                                                    .numericTemplateNames = layoutTmpls,
                                                                    .imageIds             = layoutImages});
        diagnostics.insert(diagnostics.end(), std::make_move_iterator(semantic.diagnostics.begin()), std::make_move_iterator(semantic.diagnostics.end()));

        if (diagnostics.empty()) {
            // The shared schema has no build-surface input. Use a declared surface when present;
            // otherwise pass the honest "unspecified" sentinel. Preflight findings such as
            // positioned Fill remain observable, while a case that needs actual resolution must
            // declare dimensions rather than inherit a local 800x600 invention.
            md::LayoutInputs inputs{};
            if (parsed.screen->surface) {
                inputs.surfaceWidth  = parsed.screen->surface->x;
                inputs.surfaceHeight = parsed.screen->surface->y;
            }
            md::LayoutResult resolved = md::resolveLayout(*parsed.screen, file, inputs);
            diagnostics.insert(diagnostics.end(), std::make_move_iterator(resolved.diagnostics.begin()), std::make_move_iterator(resolved.diagnostics.end()));
        }
    }

    if (item.phase == "safety" && parsed.screen) {
        md::SafetyResult safety = md::validateSafetyAnnotations(*parsed.screen, file);
        diagnostics.insert(diagnostics.end(), std::make_move_iterator(safety.diagnostics.begin()), std::make_move_iterator(safety.diagnostics.end()));
    }

    const bool accepted = parsed.screen.has_value() && diagnostics.empty();

    if (item.valid) {
        checks.expect(accepted, std::format("{}: accepted, got {}", item.id, codesOf(diagnostics)));
        return;
    }

    checks.expect(!accepted, std::format("{}: rejected, but the claimed phase accepted it", item.id));

    std::vector<bool> consumed(diagnostics.size(), false);
    for (const ExpectedDiagnostic& expected : item.diagnostics) {
        std::size_t match = diagnostics.size();
        for (std::size_t index = 0; index < diagnostics.size(); ++index) {
            if (!consumed[index] && diagnostics[index].code == expected.code) {
                match = index;
                break;
            }
        }
        const bool reported = match != diagnostics.size();
        checks.expect(reported, std::format("{}: {} reported, got {}", item.id, expected.code, codesOf(diagnostics)));
        if (reported) {
            consumed[match] = true;
            checkPosition(item, expected, diagnostics[match], positions, checks);
        }
    }

    checks.expect(std::ranges::all_of(consumed,
                                      [](bool value) {
                                          return value;
                                      }),
                  std::format("{}: every emitted diagnostic is expected, got {}", item.id, codesOf(diagnostics)));
}

}  // namespace

// ---------------------------------------------------------------------------
// Scenarios
// ---------------------------------------------------------------------------

const mdux::spec::Register claimsNameAPhaseThisSuiteCanObserve{"Every claimed capability is one this suite can actually check", "evidence-unit", [] {
                                                                   return speclab::Test("medui-shared-claims-are-observable")
                                                                       .Given("the capabilities named in medui-conformance.toml", [] {})
                                                                       .When("they are compared with what this suite can observe", [] {})
                                                                       .Then("no phase is claimed without an adapter behind it",
                                                                             [] {
                                                                                 mdux::spec::Checks checks;
                                                                                 for (const std::string& capability : manifest().capabilities) {
                                                                                     checks.expect(std::ranges::find(runnableCapabilities, capability)
                                                                                                       != runnableCapabilities.end(),
                                                                                                   std::format("'{}' is observable here; add the adapter that "
                                                                                                               "checks that phase before claiming it",
                                                                                                               capability));
                                                                                 }
                                                                                 checks.raise();
                                                                             })
                                                                       .Execute();
                                                               }};

const mdux::spec::Register pinnedCasesPass{"The parser satisfies every pinned case in a claimed phase", "evidence-unit", [] {
                                               return speclab::Test("medui-shared-conformance")
                                                   .Given("the exact checkout named by medui-conformance.toml", [] {})
                                                   .When("each case in a claimed phase is parsed", [] {})
                                                   .Then("acceptance, codes and positions match the pinned expectations",
                                                         [] {
                                                             mdux::spec::Checks checks;
                                                             const Manifest     pinned = manifest();

                                                             const std::optional<std::filesystem::path> root = corpusRootOrSkip(checks);
                                                             if (!root) {
                                                                 checks.raise();
                                                                 return;
                                                             }

                                                             const std::filesystem::path checkout = *root;
                                                             const std::string           actualCommit = checkoutRevision(checkout);
                                                             checks.expect(actualCommit == pinned.commit,
                                                                           std::format("MEDUI_CONFORMANCE_DIR is checked out at {}, but "
                                                                                       "medui-conformance.toml pins {}",
                                                                                       actualCommit,
                                                                                       pinned.commit));
                                                             checks.raise();

                                                             checkComponentDictionary(checkout, checks);
                                                             checks.raise();

                                                             const std::vector<Case> cases = loadCases(checkout);
                                                             checks.expect(!cases.empty(), "the pinned checkout contains conformance cases");

                                                             std::set<std::string>    executed;
                                                             std::vector<std::string> unclaimed;
                                                             for (const Case& item : cases) {
                                                                 if (std::ranges::find(pinned.capabilities, item.phase) != pinned.capabilities.end()) {
                                                                     runCase(item, pinned.positions, checks);
                                                                     executed.insert(item.phase);
                                                                 } else {
                                                                     unclaimed.push_back(std::format("{} ({})", item.id, item.phase));
                                                                 }
                                                             }

                                                             for (const std::string& capability : pinned.capabilities) {
                                                                 checks.expect(executed.contains(capability),
                                                                               std::format("capability '{}' is backed by a case that ran; "
                                                                                           "either the pin is wrong or the claim is unsupported",
                                                                                           capability));
                                                             }

                                                             std::cerr << std::format("MedUI conformance: {} case(s) at {}; unclaimed and not asserted: {}\n",
                                                                                      cases.size(),
                                                                                      pinned.commit,
                                                                                      unclaimed.empty() ? std::string{"none"} : join(unclaimed));
                                                             checks.raise();
                                                         })
                                                   .Execute();
                                           }};
