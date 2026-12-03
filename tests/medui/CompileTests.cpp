// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-21
//
// MduX — tests/medui
// Role: BDD scenarios for the `.medui` compiler driver (issue #198).
// Zone: test | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (host tools zone)
// Compliance: ADR-007 Evidence pipeline doctrine
// Compliance: ADR-011 The deterministic `.medui` compile boundary
// Compliance: ADR-012 What a compiled screen emits, and which parts are committed
// LLM: Driver contract of the .medui compiler (#198): stage order, recipe completeness and three artifacts. Drive
//      run()/write()/verify() as calls, not via mdux-meduic exit codes, so failures say what broke.
//
// The stages have their own suites; what is under test here is the driver's own contract - the order
// they run in, the recipe being complete for the screen it names, and the three artifacts a compile
// produces being exactly what the schema, the sidecar rule and the bake report require.
//
// The scenarios drive `run()`, `write()` and `verify()` as calls rather than spawning `mdux-meduic`,
// which is why the tool is split library-and-executable: an assertion on an exit status could only
// report that something was wrong, never what.

import std;
import speclab;
import mdux.draw;
import mdux.evidence.digest;
import mdux.evidence.report;
import mdux.font.schema;
import mdux.medui.field;
import mdux.medui.schema;
import mdux.medui.screen;
import mdux.text.schema;
import mdux.tools.cli;
import mdux.evidence.json;
import mdux.tools.medui.compile;
import mdux.tools.medui.package;
import mdux.tools.medui.parser;
import mdux.tools.medui.textbudget;

#include "../framework/SpecLabBridge.hpp"
#include "../framework/TemporaryDirectory.hpp"

namespace {

using speclab::core::Assertions;

namespace md  = mdux::tools::medui;
namespace ms  = mdux::medui;
namespace cli = mdux::tools::cli;

[[nodiscard]] std::filesystem::path repoRoot() {
    return std::filesystem::path{MDUX_REPO_ROOT};
}

[[nodiscard]] std::string fixture(std::string_view name) {
    std::ifstream in{repoRoot() / "tests" / "medui" / "fixtures" / name, std::ios::binary};
    Assertions::require(static_cast<bool>(in), "fixture {} could not be opened", name);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

[[nodiscard]] std::span<const std::byte> asBytes(const std::string& text) noexcept {
    return {reinterpret_cast<const std::byte*>(text.data()), text.size()};
}

[[nodiscard]] std::string firstCode(std::span<const cli::Diagnostic> diagnostics) {
    return diagnostics.empty() ? std::string{"<none>"} : diagnostics.front().code;
}

/// The fixture recipe, parsed. Every scenario that compiles starts here.
[[nodiscard]] md::Recipe textlessRecipe(std::vector<cli::Diagnostic>& diagnostics) {
    const std::optional<md::Recipe> recipe = md::parseRecipe(fixture("textless-screen.toml"), "tests/medui/fixtures/textless-screen.toml", diagnostics);
    if (!recipe.has_value()) {
        Assertions::fail(std::format("the fixture recipe did not parse: {}", firstCode(diagnostics)));
    }
    return *recipe;
}


/// One shell command line, spelled the way the platform's shell will actually read it.
///
/// `cmd.exe` strips the outer pair of quotes when a command line begins with one, so a quoted
/// program path arrives mangled unless the whole line is wrapped in a second pair - and it reads a
/// leading `/` as a switch, so the path needs native separators. Getting this wrong does not make a
/// scenario fail honestly: the process never starts, the exit status is non-zero for the wrong
/// reason, and only an assertion on what the process printed notices.
[[nodiscard]] std::string shellCommand(std::string_view program, std::string_view arguments) {
#ifdef _WIN32
    std::string native{program};
    std::ranges::replace(native, '/', '\\');
    return std::format(R"(""{}" {}")", native, arguments);
#else
    return std::format(R"("{}" {})", program, arguments);
#endif
}

[[nodiscard]] std::string contentsOf(const std::filesystem::path& path) {
    std::ifstream in{path, std::ios::binary};
    if (!in) {
        return {};
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

}  // namespace

const mdux::spec::Register everyRecipeKnobIsRequired{
    "Every recipe knob is required, because a defaulted one would not appear in the report",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-recipe")
            .Given("the fixture recipe, and copies with one knob removed", [] {})
            .When("each is parsed", [] {})
            .Then("the complete one resolves and each incomplete one is refused",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;

                      const md::Recipe recipe = textlessRecipe(diagnostics);
                      checks.expect(diagnostics.empty(), "the complete recipe parses without diagnostics");
                      checks.expect(recipe.id == "textless-screen", std::format("the artifact slug, got '{}'", recipe.id));
                      checks.expect(recipe.surfaceWidth == 400 && recipe.surfaceHeight == 300, "the declared surface");
                      checks.expect(recipe.budget.maxVertices == 4096 && recipe.budget.maxCommands == 256, "the declared budget");
                      checks.expect(recipe.fontPackage.empty() && recipe.textPackages.empty(), "a text-free screen names no locale inputs");

                      // ADR-007's rule, checked rather than described: a knob with a default would
                      // not appear in report.json, so a later change to that default would leave
                      // every report looking unchanged.
                      const std::string complete = fixture("textless-screen.toml");
                      for (const std::string_view knob : {"id", "source", "surfaceWidth", "maxVertices", "maxIndices"}) {
                          // Anchored to the start of a line, which is not fussiness: an unanchored
                          // search for "id" finds "did" in the recipe's own commentary first, and
                          // then this scenario deletes half a comment and asserts that a recipe
                          // which is still complete was refused. It passed for four knobs and failed
                          // for the one where the comment happened to come first.
                          std::string       broken = complete;
                          const std::size_t at     = broken.find("\n" + std::string{knob});
                          if (at == std::string::npos) {
                              checks.expect(false, std::format("the fixture declares {} at the start of a line", knob));
                              continue;
                          }
                          const std::size_t lineEnd = broken.find('\n', at + 1);
                          broken.erase(at, lineEnd - at);

                          std::vector<cli::Diagnostic> refused;
                          const auto                   parsed = md::parseRecipe(broken, "recipe.toml", refused);
                          checks.expect(!parsed.has_value(), std::format("a recipe without {} is refused", knob));
                          checks.expect(firstCode(refused) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(refused)));
                      }

                      std::vector<cli::Diagnostic> unparsed;
                      const auto                   broken = md::parseRecipe("this is not TOML {{", "recipe.toml", unparsed);
                      checks.expect(!broken.has_value(), "a recipe that is not TOML is refused");
                      checks.expect(firstCode(unparsed) == "MEDUI-E001", std::format("reported as MEDUI-E001, got '{}'", firstCode(unparsed)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aCompileProducesThreeArtifacts{
    "A compile produces the three artifacts ADR-012 fixes",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-artifacts")
            .Given("a screen that draws no text", [] {})
            .When("the compiler runs every stage over it", [] {})
            .Then("the package validates, the goldens pin the positioned node, and the report records both",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;

                      const md::Recipe  recipe     = textlessRecipe(diagnostics);
                      const std::string recipeText = fixture("textless-screen.toml");
                      const auto        outputs    = md::run(recipe, "tests/medui/fixtures/textless-screen.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      if (!outputs.has_value()) {
                          checks.expect(false, std::format("the fixture screen compiles, first diagnostic '{}'", firstCode(diagnostics)));
                          checks.raise();
                          return;
                      }
                      checks.expect(diagnostics.empty(), "a clean compile reports nothing");

                      // The package is read back through the reader rather than inspected as the
                      // value that produced it, so this exercises the round trip a device's build
                      // would take.
                      const md::PackageReadResult read = md::readPackage(outputs->packageJson, "package.json");
                      checks.expect(read.ok(), std::format("the emitted package reads back, first diagnostic '{}'", firstCode(read.diagnostics)));
                      if (read.ok()) {
                          const ms::ScreenPackage package = read.document.package();
                          checks.expect(package.id == "textless-screen", "the package carries the artifact slug, not the screen name");
                          checks.expect(package.nodes.size() == 4, std::format("four compiled nodes, got {}", package.nodes.size()));
                          checks.expect(package.find("topbar-background") != nullptr, "the Row's synthetic background is compiled");
                          checks.expect(package.validate().has_value(), "the compiled screen satisfies its schema");
                      }

                      // One golden, for the positioned SignalTrace. An empty array here would have
                      // meant the sidecar proved nothing.
                      checks.expect(outputs->goldenCount == 1, std::format("one golden reference, got {}", outputs->goldenCount));
                      checks.expect(outputs->goldensJson.contains("\"nodeId\": \"ecg\""), "the positioned node is the one pinned");

                      const auto report = mdux::evidence::BakeReport::parse(outputs->reportJson);
                      checks.expect(report.has_value(), "the bake report parses");
                      if (report.has_value()) {
                          checks.expect(report->tool == "mdux-meduic", std::format("the report names the tool, got '{}'", report->tool));
                          // Two outputs, not three: a file cannot carry its own digest, which is the
                          // same reason ADR-007 gives for there being no commit SHA in a report.
                          checks.expect(report->outputs.size() == 2, std::format("package.json and goldens.json are recorded, got {}", report->outputs.size()));
                          checks.expect(report->inputs.size() == 3,
                                        std::format("the .medui source plus image package and sidecar are recorded, got {}", report->inputs.size()));
                          checks.expect(report->validate().has_value(), "the report satisfies its own schema");
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register compileCarriesApprovedPackageIdentity{
    "A compiled screen carries the exact text package identity it was measured against",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-text-package-approval")
            .Given("the committed endoscope screen recipe and its approved en-US text package", [] {})
            .When("the compiler produces package.json", [] {})
            .Then("the screen records that package's locale, id and exact input digest",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;
                      const std::string            recipeText = contentsOf(repoRoot() / "recipes/screen/endoscope-monitor.toml");
                      const auto                   recipe     = md::parseRecipe(recipeText, "recipes/screen/endoscope-monitor.toml", diagnostics);
                      if (!recipe.has_value()) {
                          checks.expect(false, std::format("the committed recipe parses, first diagnostic '{}'", firstCode(diagnostics)));
                          checks.raise();
                          return;
                      }

                      const auto outputs = md::run(*recipe, "recipes/screen/endoscope-monitor.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      if (!outputs.has_value()) {
                          checks.expect(false, std::format("the committed screen compiles, first diagnostic '{}'", firstCode(diagnostics)));
                          checks.raise();
                          return;
                      }

                      const md::PackageReadResult read = md::readPackage(outputs->packageJson, "package.json");
                      checks.expect(read.ok(), std::format("the compiled package reads back, first diagnostic '{}'", firstCode(read.diagnostics)));
                      if (read.ok()) {
                          const ms::ScreenPackage package = read.document.package();
                          checks.expect(package.approvedTextPackages.size() == 4,
                                        std::format("four locales are approved (#318, #401), got {}", package.approvedTextPackages.size()));
                          if (package.approvedTextPackages.size() == 4) {
                              const ms::TextPackageApproval& approval = package.approvedTextPackages.front();
                              const std::string              textJson = contentsOf(repoRoot() / "generated/text/endoscope-monitor-en-us/package.json");
                              checks.expect(approval.locale == "en-US", std::format("the locale is en-US, got '{}'", approval.locale));
                              checks.expect(approval.packageId == "endoscope-monitor-en-us",
                                            std::format("the package id is retained, got '{}'", approval.packageId));
                              checks.expect(approval.packageSha256 == mdux::evidence::sha256(asBytes(textJson)),
                                            "the approval digest is the exact package.json input digest");

                              const std::string fontJson = contentsOf(repoRoot() / "generated/font/dejavu-ui/package.json");
                              const std::string runs     = contentsOf(repoRoot() / "generated/text/endoscope-monitor-en-us/runs.bin");
                              const auto        font     = mdux::font::FontPackage::parse(fontJson);
                              const auto        text     = mdux::text::TextPackage::parse(textJson);
                              checks.expect(font.has_value() && text.has_value(), "the committed font and text packages parse without Vulkan");
                              if (font.has_value() && text.has_value()) {
                                  const auto binding = ms::TextBinding::create(package, *font, *text, asBytes(textJson), asBytes(runs));
                                  checks.expect(binding.has_value(), "the compiler digest and runtime digest agree on the committed package");
                              }

                              const ms::TextPackageApproval& french     = package.approvedTextPackages[1];
                              const std::string              frenchJson = contentsOf(repoRoot() / "generated/text/endoscope-monitor-fr-fr/package.json");
                              checks.expect(french.locale == "fr-FR", std::format("the second locale is fr-FR, got '{}'", french.locale));
                              checks.expect(french.packageId == "endoscope-monitor-fr-fr",
                                            std::format("the second package id is retained, got '{}'", french.packageId));
                              checks.expect(french.packageSha256 == mdux::evidence::sha256(asBytes(frenchJson)),
                                            "the fr-FR approval digest is the exact package.json input digest");
                          }
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register theIrDescribesTheCompileThatProducedIt{
    "The IR carries the resolved boxes, the colours they resolve to, and the budgets they were checked against",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-ir-dump")
            .Given("the committed endoscope screen recipe", [] {})
            .When("the compiler runs and its intermediate representation is read back", [] {})
            .Then("every resolved node is there, colours are float bit patterns, and text budgets name their locale",
                  [] {
                      // #265's IR. What `package.json` records is the compile's *conclusion*; this
                      // is the working, and the scenario checks the three things the issue names -
                      // the bounded box tree, resolved colour tokens, and text budgets.
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;
                      const std::string            recipeText = contentsOf(repoRoot() / "recipes/screen/endoscope-monitor.toml");
                      const auto                   recipe     = md::parseRecipe(recipeText, "recipes/screen/endoscope-monitor.toml", diagnostics);
                      if (!recipe.has_value()) {
                          checks.expect(false, std::format("the committed recipe parses, first diagnostic '{}'", firstCode(diagnostics)));
                          checks.raise();
                          return;
                      }

                      const auto outputs = md::run(*recipe, "recipes/screen/endoscope-monitor.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      if (!outputs.has_value()) {
                          checks.expect(false, std::format("the committed screen compiles, first diagnostic '{}'", firstCode(diagnostics)));
                          checks.raise();
                          return;
                      }

                      const auto parsed = mdux::evidence::json::parse(outputs->irJson);
                      if (!parsed.has_value()) {
                          checks.expect(false, "the IR is canonical JSON a reader accepts");
                          checks.raise();
                          return;
                      }

                      const auto* nodes = parsed->find("nodes");
                      checks.expect(nodes != nullptr && nodes->elements().size() == outputs->nodeCount,
                                    std::format("one IR node per compiled node, got {} against {}",
                                                nodes == nullptr ? 0U : nodes->elements().size(),
                                                outputs->nodeCount));

                      // The bounded box tree: the halt control's rectangle, as the solver placed it.
                      // Read out of the IR rather than recomputed, so this compares the document
                      // against the screen rather than against a second opinion about it.
                      bool sawControl = false;
                      bool sawColour  = false;
                      if (nodes != nullptr) {
                          for (const auto& node : nodes->elements()) {
                              const auto* id = node.find("id");
                              if (id == nullptr || id->asString().value_or("") != "emergency-halt") {
                                  continue;
                              }
                              sawControl              = true;
                              const auto* bounds      = node.find("bounds");
                              const auto* annotations = node.find("annotations");
                              checks.expect(bounds != nullptr && bounds->find("width") != nullptr && bounds->find("width")->asInt().value_or(0) == 160,
                                            "the control's resolved width is in the IR");
                              checks.expect(annotations != nullptr && annotations->elements().size() == 1, "and the annotation the author wrote on it");

                              const auto* fields = node.find("fields");
                              if (fields == nullptr) {
                                  continue;
                              }
                              for (const auto& field : fields->elements()) {
                                  const auto* kind = field.find("kind");
                                  if (kind == nullptr || kind->asString().value_or("") != "ColorToken") {
                                      continue;
                                  }
                                  sawColour            = true;
                                  const auto* resolved = field.find("resolved");
                                  checks.expect(resolved != nullptr, "a colour token carries what it resolves to");
                                  if (resolved != nullptr) {
                                      // Bit patterns, not decimal text: ADR-007 decision 2's rule, so
                                      // two runs of one commit are diffable. `Theme.Colors.Fault`'s
                                      // alpha is 1.0, whose IEEE-754 bit pattern is 0x3F800000.
                                      const auto* alpha = resolved->find("a");
                                      checks.expect(alpha != nullptr && alpha->asFloat32().value_or(0.0F) == 1.0F,
                                                    "as a float this reader decodes from its bits");
                                  }
                              }
                          }
                      }
                      checks.expect(sawControl, "the IR names the screen's critical control");
                      checks.expect(sawColour, "and carries a resolved colour token");

                      // The text budgets: one per authored text value, each naming the locale whose
                      // translation was widest - which is what an author needs when MEDUI-E050 says
                      // a box is too small.
                      const auto* budgets = parsed->find("textBudgets");
                      checks.expect(budgets != nullptr && !budgets->elements().empty(), "the IR carries the text budgets");
                      if (budgets != nullptr && !budgets->elements().empty()) {
                          const auto& first = budgets->elements().front();
                          std::string firstLocale;
                          if (const auto* wl = first.find("widestLocale"); wl != nullptr) {
                              firstLocale = std::string{wl->asString().value_or("")};
                          }
                          checks.expect(firstLocale == "en-US" || firstLocale == "fr-FR",
                                        std::format("each budget names one of the approved locales, got '{}'", firstLocale));
                          const auto* extent = first.find("extent");
                          checks.expect(extent != nullptr && extent->find("width") != nullptr && extent->find("width")->asInt().value_or(0) > 0,
                                        "and the extent it was measured at");
                          // Since #318 the screen approves fr-FR, and 'Moniteur d'endoscopie' is
                          // wider than 'Endoscope Monitor' - so the widest-translation machinery
                          // must actually pick the French package for at least one box.
                          bool anyFrench = false;
                          for (const auto& budget : budgets->elements()) {
                              if (budget.find("widestLocale") != nullptr && budget.find("widestLocale")->asString().value_or("") == "fr-FR") {
                                  anyFrench = true;
                              }
                          }
                          checks.expect(anyFrench, "at least one box's widest translation is the fr-FR one");
                      }

                      // Two compiles of one recipe produce one document. A dump that moved between
                      // runs could not be diffed, which is the whole reason floats are bit patterns.
                      std::vector<cli::Diagnostic> second;
                      const auto                   again = md::run(*recipe, "recipes/screen/endoscope-monitor.toml", asBytes(recipeText), repoRoot(), second);
                      checks.expect(again.has_value() && again->irJson == outputs->irJson, "two compiles of one recipe produce one IR");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aCharsetNameIsResolvedIntoTheCompiledNode{
    "A TextInput's charset is compiled into the node as a set, from a table one name may repeat in",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-charset-is-resolved")
            .Given("a recipe naming one charset over two entries, and a screen that uses it", [] {})
            .When("the screen is compiled", [] {})
            .Then("the node carries both ranges, sorted, and an overlapping table is refused instead",
                  [] {
                      // #297. The compiled node used to carry the charset's *name*, which a device
                      // could only look up in a table shipped beside the screen - so the narrowing
                      // stopped at the compiler and a field declared for digits displayed the letter
                      // a host sent it. This is the resolution that closes it, checked end to end
                      // from the recipe rather than from a hand-built spec.
                      //
                      // The repeated name is the other half: one entry carries one contiguous run,
                      // and a patient identifier is digits *and* uppercase letters. Repeating a name
                      // used to create a second rule that `checkDynamicText()`'s `find` never
                      // reached, so the budget stage checked one range and ignored the rest - a
                      // charset could escape its font while the compile stayed green.
                      mdux::spec::Checks             checks;
                      mdux::test::TemporaryDirectory root{"mdux-meduic-charset"};

                      const auto copy = [&](std::string_view relative) {
                          const std::filesystem::path destination = root.path() / relative;
                          std::filesystem::create_directories(destination.parent_path());
                          std::filesystem::copy_file(repoRoot() / relative, destination, std::filesystem::copy_options::overwrite_existing);
                      };
                      copy("generated/font/dejavu-ui/package.json");
                      copy("generated/text/endoscope-monitor-en-us/package.json");
                      copy("generated/text/endoscope-monitor-en-us/runs.bin");
                      // The committed font approves fr-FR too (#318), so `checkLocaleWiring()`
                      // needs a package for it as well - the ad-hoc screens below use no `t()`
                      // keys, so an unused package satisfies the wiring check.
                      copy("generated/text/endoscope-monitor-fr-fr/package.json");
                      copy("generated/text/endoscope-monitor-fr-fr/runs.bin");
                      // ...and for vi-VN and ru-RU, the Tier 1 locales it approves since #401.
                      copy("generated/text/endoscope-monitor-vi-vn/package.json");
                      copy("generated/text/endoscope-monitor-vi-vn/runs.bin");
                      copy("generated/text/endoscope-monitor-ru-ru/package.json");
                      copy("generated/text/endoscope-monitor-ru-ru/runs.bin");

                      const std::filesystem::path source = root.path() / "recipes/screen/badge/Badge.medui";
                      std::filesystem::create_directories(source.parent_path());
                      {
                          std::ofstream out{source, std::ios::binary};
                          out << "Screen Badge {\n"
                                 "    layout: Vertical { spacing: 0px; padding: 0px; }\n"
                                 "    surface: 400px, 200px;\n"
                                 "\n"
                                 "    TextInput {\n"
                                 "        id: badge;\n"
                                 "        width: 240px;\n"
                                 "        height: 40px;\n"
                                 "        source: \"BADGE\";\n"
                                 "        max_length: 6;\n"
                                 "        color: Theme.Colors.Title;\n"
                                 "        charset: BADGE-ID;\n"
                                 "    }\n"
                                 "}\n";
                      }

                      // 48..57 is U+0030..U+0039 and 65..90 is U+0041..U+005A. Decimal because
                      // mdux.tools.toml's subset has no hexadecimal literals.
                      const auto recipeWith = [](std::string_view firsts, std::string_view lasts) {
                          return std::format("[package]\n"
                                             "id            = \"badge\"\n"
                                             "source        = \"recipes/screen/badge/Badge.medui\"\n"
                                             "surfaceWidth  = 400\n"
                                             "surfaceHeight = 200\n"
                                             "\n"
                                             "[budget]\n"
                                             "maxVertices = 1024\n"
                                             "maxIndices  = 1536\n"
                                             "maxCommands = 16\n"
                                             "\n"
                                             "[dynamicText]\n"
                                             "names           = [\"BADGE-ID\", \"BADGE-ID\"]\n"
                                             "firstCodePoints = [{}]\n"
                                             "lastCodePoints  = [{}]\n"
                                             "\n"
                                             "[text]\n"
                                             "fontPackage = \"generated/font/dejavu-ui/package.json\"\n"
                                             "packages    = [\"generated/text/endoscope-monitor-en-us/package.json\", \"generated/text/endoscope-monitor-fr-fr/package.json\", \"generated/text/endoscope-monitor-vi-vn/package.json\", \"generated/text/endoscope-monitor-ru-ru/package.json\"]\n",
                                             firsts,
                                             lasts);
                      };

                      // Deliberately given out of order, so the sort is exercised rather than
                      // agreed with: the compiled set has to be sorted whatever order it was written
                      // in, because `ScreenPackage::validate()` refuses one that is not.
                      const std::string            recipeText = recipeWith("65, 48", "90, 57");
                      std::vector<cli::Diagnostic> diagnostics;
                      const auto                   recipe = md::parseRecipe(recipeText, "recipes/screen/badge.toml", diagnostics);
                      if (!recipe.has_value()) {
                          checks.expect(false, std::format("the recipe parses, first diagnostic '{}'", firstCode(diagnostics)));
                          checks.raise();
                          return;
                      }

                      const auto outputs = md::run(*recipe, "recipes/screen/badge.toml", asBytes(recipeText), root.path(), diagnostics);
                      if (!outputs.has_value()) {
                          checks.expect(false, std::format("the screen compiles, first diagnostic '{}'", firstCode(diagnostics)));
                          checks.raise();
                          return;
                      }

                      const md::PackageReadResult reread = md::readPackage(outputs->packageJson, "package.json");
                      checks.expect(reread.ok(), "the compiled package reads back");
                      if (!reread.ok()) {
                          checks.raise();
                          return;
                      }
                      const ms::ScreenPackage  package = reread.document.package();
                      const ms::CompiledNode*  node    = package.find("badge");
                      const ms::TextInputSpec* input   = node == nullptr ? nullptr : std::get_if<ms::TextInputSpec>(&node->payload);
                      checks.expect(input != nullptr, "the compiled screen carries the TextInput");
                      if (input != nullptr) {
                          checks.expect(input->charset == "BADGE-ID", std::format("the name the source wrote, got '{}'", input->charset));
                          const std::array expected{
                              mdux::font::CharsetRange{.first = U'0', .last = U'9'},
                              mdux::font::CharsetRange{.first = U'A', .last = U'Z'}
                          };
                          checks.expect(std::ranges::equal(input->charsetRanges, expected),
                                        std::format("both ranges, in order, got {}", input->charsetRanges.size()));
                          // The set is the narrower of the two by construction, which is what makes
                          // `recordField()`'s second question worth asking at all.
                          checks.expect(!ms::admits(input->charsetRanges, U'a'), "a lowercase letter the font draws is outside the node's set");
                      }

                      // And an author who writes two runs that overlap is told which entry, at the
                      // recipe, rather than through a schema failure that names no line.
                      std::vector<cli::Diagnostic> overlapping;
                      const std::string            bad     = recipeWith("48, 55", "57, 90");
                      const auto                   refused = md::parseRecipe(bad, "recipes/screen/badge.toml", overlapping);
                      checks.expect(!refused.has_value(), "a table whose ranges overlap is refused");
                      checks.expect(firstCode(overlapping) == "MEDUI-E002", std::format("reported at the recipe, got '{}'", firstCode(overlapping)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aRefusedScreenStillYieldsItsIr{
    "A screen refused by its text budget still hands over the box tree that refused it",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-ir-on-refusal")
            .Given("a screen whose title box is one pixel wide", [] {})
            .When("the compiler refuses it and the caller asks for the diagnostic IR", [] {})
            .Then("there are no artifacts, and the IR carries the refused node's resolved rectangle",
                  [] {
                      // The IR is worth most on the compile that failed, and the first revision of
                      // #265 gave it up exactly then: `run()` returned before the outputs were
                      // built, so `--dump-ir` on a screen reporting MEDUI-E050 printed nothing at
                      // all. The dump and the artifacts are different things with different
                      // lifetimes, and this scenario is what keeps them apart.
                      mdux::spec::Checks             checks;
                      std::vector<cli::Diagnostic>   diagnostics;
                      mdux::test::TemporaryDirectory root{"mdux-meduic-ir-refusal"};

                      const auto copy = [&](std::string_view relative) {
                          const std::filesystem::path destination = root.path() / relative;
                          std::filesystem::create_directories(destination.parent_path());
                          std::filesystem::copy_file(repoRoot() / relative, destination, std::filesystem::copy_options::overwrite_existing);
                      };
                      copy("generated/font/dejavu-ui/package.json");
                      copy("generated/text/endoscope-monitor-en-us/package.json");
                      copy("generated/text/endoscope-monitor-en-us/runs.bin");
                      // The committed font approves fr-FR too (#318), so `checkLocaleWiring()`
                      // needs a package for it as well - the ad-hoc screens below use no `t()`
                      // keys, so an unused package satisfies the wiring check.
                      copy("generated/text/endoscope-monitor-fr-fr/package.json");
                      copy("generated/text/endoscope-monitor-fr-fr/runs.bin");
                      // ...and for vi-VN and ru-RU, the Tier 1 locales it approves since #401.
                      copy("generated/text/endoscope-monitor-vi-vn/package.json");
                      copy("generated/text/endoscope-monitor-vi-vn/runs.bin");
                      copy("generated/text/endoscope-monitor-ru-ru/package.json");
                      copy("generated/text/endoscope-monitor-ru-ru/runs.bin");

                      const std::filesystem::path source = root.path() / "recipes/screen/too-narrow/TooNarrow.medui";
                      std::filesystem::create_directories(source.parent_path());
                      {
                          std::ofstream out{source, std::ios::binary};
                          out << "Screen TooNarrow {\n"
                                 "    layout: Vertical { spacing: 0px; padding: 0px; }\n"
                                 "    surface: 400px, 200px;\n"
                                 "\n"
                                 "    Label {\n"
                                 "        id: title;\n"
                                 "        width: 1px;\n"
                                 "        height: 20px;\n"
                                 "        text: t(\"STR-EM-TITLE\");\n"
                                 "        color: Theme.Colors.Title;\n"
                                 "    }\n"
                                 "}\n";
                      }

                      const std::string recipeText = "[package]\n"
                                                     "id            = \"too-narrow\"\n"
                                                     "source        = \"recipes/screen/too-narrow/TooNarrow.medui\"\n"
                                                     "surfaceWidth  = 400\n"
                                                     "surfaceHeight = 200\n"
                                                     "\n"
                                                     "[budget]\n"
                                                     "maxVertices = 1024\n"
                                                     "maxIndices  = 1536\n"
                                                     "maxCommands = 16\n"
                                                     "\n"
                                                     "[text]\n"
                                                     "fontPackage = \"generated/font/dejavu-ui/package.json\"\n"
                                                     "packages    = [\"generated/text/endoscope-monitor-en-us/package.json\", \"generated/text/endoscope-monitor-fr-fr/package.json\", \"generated/text/endoscope-monitor-vi-vn/package.json\", \"generated/text/endoscope-monitor-ru-ru/package.json\"]\n";

                      const auto recipe = md::parseRecipe(recipeText, "recipes/screen/too-narrow.toml", diagnostics);
                      if (!recipe.has_value()) {
                          checks.expect(false, "the recipe parses");
                          checks.raise();
                          return;
                      }

                      std::string ir;
                      const auto  outputs = md::run(*recipe, "recipes/screen/too-narrow.toml", asBytes(recipeText), root.path(), diagnostics, &ir);
                      checks.expect(!outputs.has_value(), "the screen is refused, so there is nothing to write");
                      checks.expect(firstCode(diagnostics) == "MEDUI-E050", std::format("reported as MEDUI-E050, got '{}'", firstCode(diagnostics)));

                      const auto parsed = mdux::evidence::json::parse(ir);
                      if (!parsed.has_value()) {
                          checks.expect(false, "the diagnostic IR is canonical JSON a reader accepts");
                          checks.raise();
                          return;
                      }

                      // The one thing the diagnostic cannot carry. MEDUI-E050 names the extent and
                      // the locale; what an author cannot see from it is the box among its
                      // neighbours, which is the rectangle read out here.
                      bool        sawRefusedBox = false;
                      const auto* nodes         = parsed->find("nodes");
                      if (nodes != nullptr) {
                          for (const auto& node : nodes->elements()) {
                              const auto* id = node.find("id");
                              if (id == nullptr || id->asString().value_or("") != "title") {
                                  continue;
                              }
                              const auto* bounds = node.find("bounds");
                              sawRefusedBox      = bounds != nullptr && bounds->find("width") != nullptr && bounds->find("width")->asInt().value_or(0) == 1;
                          }
                      }
                      checks.expect(sawRefusedBox, "the IR carries the refused node's resolved rectangle");

                      // And is honest about what it does not have. `TextBudgetResult` empties its
                      // measurements whenever it reports, so no caller - this one included - can
                      // read the budget of a screen that failed its budget check.
                      const auto* budgets = parsed->find("textBudgets");
                      checks.expect(budgets != nullptr && budgets->elements().empty(), "and no text budgets, because the budgeting pass reported instead");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aTextInputOnlyScreenCompiles{
    "A screen whose only text-bearing component is a TextInput compiles end to end",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-textinput-only-screen")
            .Given("a screen carrying one TextInput and no Label, Clock or NumericDisplay", [] {})
            .When("it is compiled with the committed font and locale packages", [] {})
            .Then("the compile succeeds and the field was measured against its box",
                  [] {
                      // The regression this exists for, and it is the second time this exact hole
                      // has been dug: `needsTextBudget()` decides whether a recipe may declare a
                      // `[text]` table, and it asks the same predicates the measuring pass asks. A
                      // component added to the second and not the first is a component that cannot
                      // be compiled alone - #258 hit it with `NumericDisplay` and #260 hit it again
                      // with `TextInput`.
                      //
                      // Both ways out were closed, which is what made it a trap rather than a
                      // diagnostic: with a `[text]` table the screen was `MEDUI-E002` "carries no
                      // measurable text", and without one it was `MEDUI-E000`, an *internal* error,
                      // because `needsTextPackageApproval()` puts `TextInput` among the components
                      // whose screen must approve a text package. The two predicates disagreed and
                      // the author was told to report a compiler defect either way.
                      mdux::spec::Checks             checks;
                      std::vector<cli::Diagnostic>   diagnostics;
                      mdux::test::TemporaryDirectory root{"mdux-meduic-textinput-only"};

                      const auto copy = [&](std::string_view relative) {
                          const std::filesystem::path destination = root.path() / relative;
                          std::filesystem::create_directories(destination.parent_path());
                          std::filesystem::copy_file(repoRoot() / relative, destination, std::filesystem::copy_options::overwrite_existing);
                      };
                      copy("generated/font/dejavu-ui/package.json");
                      copy("generated/text/endoscope-monitor-en-us/package.json");
                      copy("generated/text/endoscope-monitor-en-us/runs.bin");
                      // The committed font approves fr-FR too (#318), so `checkLocaleWiring()`
                      // needs a package for it as well - the ad-hoc screens below use no `t()`
                      // keys, so an unused package satisfies the wiring check.
                      copy("generated/text/endoscope-monitor-fr-fr/package.json");
                      copy("generated/text/endoscope-monitor-fr-fr/runs.bin");
                      // ...and for vi-VN and ru-RU, the Tier 1 locales it approves since #401.
                      copy("generated/text/endoscope-monitor-vi-vn/package.json");
                      copy("generated/text/endoscope-monitor-vi-vn/runs.bin");
                      copy("generated/text/endoscope-monitor-ru-ru/package.json");
                      copy("generated/text/endoscope-monitor-ru-ru/runs.bin");

                      const std::filesystem::path source = root.path() / "recipes/screen/entry-only/EntryOnly.medui";
                      std::filesystem::create_directories(source.parent_path());
                      {
                          std::ofstream out{source, std::ios::binary};
                          out << "Screen EntryOnly {\n"
                                 "    layout: Vertical { spacing: 0px; padding: 0px; }\n"
                                 "    surface: 400px, 200px;\n"
                                 "\n"
                                 "    TextInput {\n"
                                 "        id: patient-id;\n"
                                 "        width: 240px;\n"
                                 "        height: 40px;\n"
                                 "        source: \"PATIENT_ID\";\n"
                                 "        max_length: 8;\n"
                                 "        color: Theme.Colors.Title;\n"
                                 "    }\n"
                                 "}\n";
                      }

                      const std::string recipeText = "[package]\n"
                                                     "id            = \"entry-only\"\n"
                                                     "source        = \"recipes/screen/entry-only/EntryOnly.medui\"\n"
                                                     "surfaceWidth  = 400\n"
                                                     "surfaceHeight = 200\n"
                                                     "\n"
                                                     "[budget]\n"
                                                     "maxVertices = 1024\n"
                                                     "maxIndices  = 1536\n"
                                                     "maxCommands = 16\n"
                                                     "\n"
                                                     "[text]\n"
                                                     "fontPackage = \"generated/font/dejavu-ui/package.json\"\n"
                                                     "packages    = [\"generated/text/endoscope-monitor-en-us/package.json\", \"generated/text/endoscope-monitor-fr-fr/package.json\", \"generated/text/endoscope-monitor-vi-vn/package.json\", \"generated/text/endoscope-monitor-ru-ru/package.json\"]\n";

                      const auto recipe = md::parseRecipe(recipeText, "recipes/screen/entry-only.toml", diagnostics);
                      checks.expect(recipe.has_value(), "the recipe parses");
                      if (!recipe.has_value()) {
                          checks.raise();
                          return;
                      }

                      const auto outputs = md::run(*recipe, "recipes/screen/entry-only.toml", asBytes(recipeText), root.path(), diagnostics);
                      checks.expect(outputs.has_value(), std::format("the screen compiles, got '{}'", diagnostics.empty() ? "" : diagnostics.front().message));
                      if (!outputs.has_value()) {
                          checks.raise();
                          return;
                      }

                      // And the box really was measured rather than skipped: eight cells of the
                      // committed font's widest permitted glyph plus the caret is 129px, which fits
                      // 240px - so the same screen with a narrower box must be refused, and it is
                      // that refusal which proves the measurement ran at all.
                      std::vector<cli::Diagnostic> narrowDiagnostics;
                      {
                          std::ofstream out{source, std::ios::binary};
                          out << "Screen EntryOnly {\n"
                                 "    layout: Vertical { spacing: 0px; padding: 0px; }\n"
                                 "    surface: 400px, 200px;\n"
                                 "\n"
                                 "    TextInput {\n"
                                 "        id: patient-id;\n"
                                 "        width: 60px;\n"
                                 "        height: 40px;\n"
                                 "        source: \"PATIENT_ID\";\n"
                                 "        max_length: 8;\n"
                                 "        color: Theme.Colors.Title;\n"
                                 "    }\n"
                                 "}\n";
                      }
                      const auto narrow = md::run(*recipe, "recipes/screen/entry-only.toml", asBytes(recipeText), root.path(), narrowDiagnostics);
                      checks.expect(!narrow.has_value(), "a box too narrow for the field is refused");
                      checks.expect(firstCode(narrowDiagnostics) == "MEDUI-E050",
                                    std::format("reported as MEDUI-E050, got '{}'", firstCode(narrowDiagnostics)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register multiLineTextIsBudgetedInEveryLocale{
    "A multi-line text is budgeted for width, height and line count in every approved locale (#402)",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-multiline-budget")
            .Given("the committed notice-panel screen and its four locale packages", [] {})
            .When("it is compiled as committed, then with a box too short and a box too narrow", [] {})
            .Then("it records more than one line, and either shortfall fails the build as MEDUI-E050",
                  [] {
                      mdux::spec::Checks             checks;
                      mdux::test::TemporaryDirectory root{"mdux-meduic-multiline"};
                      const auto                     copy = [&](std::string_view relative) {
                          const std::filesystem::path destination = root.path() / relative;
                          std::filesystem::create_directories(destination.parent_path());
                          std::filesystem::copy_file(repoRoot() / relative, destination, std::filesystem::copy_options::overwrite_existing);
                      };
                      copy("generated/font/dejavu-ui/package.json");
                      for (const char* locale : {"en-us", "fr-fr", "ru-ru", "vi-vn"}) {
                          copy(std::format("generated/text/endoscope-monitor-{}/package.json", locale));
                          copy(std::format("generated/text/endoscope-monitor-{}/runs.bin", locale));
                      }
                      copy("recipes/screen/notice-panel.toml");
                      copy("recipes/screen/notice-panel/NoticePanel.medui");

                      const std::string recipeText = contentsOf(root.path() / "recipes/screen/notice-panel.toml");
                      const auto        compileWith = [&](std::string_view width, std::string_view height, std::vector<cli::Diagnostic>& diagnostics)
                          -> std::optional<md::CompileOutputs> {
                          const std::filesystem::path source = root.path() / "recipes/screen/notice-panel/NoticePanel.medui";
                          std::string                 text   = contentsOf(repoRoot() / "recipes/screen/notice-panel/NoticePanel.medui");
                          const auto replace = [&text](std::string_view from, std::string_view to) {
                              const auto at = text.find(from);
                              if (at != std::string::npos) {
                                  text.replace(at, from.size(), to);
                              }
                          };
                          replace("        width: 480px;", std::format("        width: {};", width));
                          replace("        height: 64px;", std::format("        height: {};", height));
                          {
                              std::ofstream out{source, std::ios::binary};
                              out << text;
                          }
                          const auto recipe = md::parseRecipe(recipeText, "recipes/screen/notice-panel.toml", diagnostics);
                          if (!recipe.has_value()) {
                              return std::nullopt;
                          }
                          return md::run(*recipe, "recipes/screen/notice-panel.toml", asBytes(recipeText), root.path(), diagnostics);
                      };

                      std::vector<cli::Diagnostic> diagnostics;
                      const auto                   committed = compileWith("480px", "64px", diagnostics);
                      checks.expect(committed.has_value(), std::format("the committed screen compiles, got '{}'", firstCode(diagnostics)));
                      if (committed.has_value()) {
                          const auto ir = mdux::evidence::json::parse(committed->irJson);
                          bool       multi = false;
                          if (ir.has_value()) {
                              if (const auto* rows = ir->find("textBudgets"); rows != nullptr) {
                                  for (const auto& row : rows->elements()) {
                                      const auto* lines = row.find("lines");
                                      multi             = multi || (lines != nullptr && lines->asInt().value_or(0) > 1);
                                  }
                              }
                          }
                          checks.expect(multi, "the IR records a text budget of more than one line");
                      }

                      // One line of ink is about 16px and three lines about 56px, so 30px holds neither
                      // the second line nor the third: a translation that grows is a build error, never
                      // a truncation.
                      std::vector<cli::Diagnostic> shortDiagnostics;
                      const auto                   tooShort = compileWith("480px", "30px", shortDiagnostics);
                      checks.expect(!tooShort.has_value() && firstCode(shortDiagnostics) == "MEDUI-E050",
                                    std::format("a box too short for the lines is MEDUI-E050, got '{}'", firstCode(shortDiagnostics)));
                      std::vector<cli::Diagnostic> narrowDiagnostics;
                      const auto                   tooNarrow = compileWith("300px", "64px", narrowDiagnostics);
                      checks.expect(!tooNarrow.has_value() && firstCode(narrowDiagnostics) == "MEDUI-E050",
                                    std::format("a box narrower than the committed lines is MEDUI-E050, got '{}'", firstCode(narrowDiagnostics)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register noncanonicalTextPackageIsRefused{
    "A valid but noncanonical text package is refused where an author can rebake it",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-canonical-text-package")
            .Given("the committed screen inputs with whitespace added to the text package JSON", [] {})
            .When("the compiler loads the locale package", [] {})
            .Then("it reports MEDUI-E002 instead of emitting an identity the runtime cannot reproduce",
                  [] {
                      mdux::spec::Checks             checks;
                      std::vector<cli::Diagnostic>   diagnostics;
                      mdux::test::TemporaryDirectory root{"mdux-meduic-canonical-text"};

                      const auto copy = [&](std::string_view relative) {
                          const std::filesystem::path destination = root.path() / relative;
                          std::filesystem::create_directories(destination.parent_path());
                          std::filesystem::copy_file(repoRoot() / relative, destination, std::filesystem::copy_options::overwrite_existing);
                      };
                      copy("recipes/screen/endoscope-monitor/EndoscopeMonitor.medui");
                      copy("generated/font/dejavu-ui/package.json");
                      copy("generated/text/endoscope-monitor-en-us/runs.bin");

                      const std::filesystem::path textPath = root.path() / "generated/text/endoscope-monitor-en-us/package.json";
                      std::filesystem::create_directories(textPath.parent_path());
                      std::ofstream textFile{textPath, std::ios::binary};
                      textFile << ' ' << contentsOf(repoRoot() / "generated/text/endoscope-monitor-en-us/package.json");
                      textFile.close();

                      const std::string recipeText = contentsOf(repoRoot() / "recipes/screen/endoscope-monitor.toml");
                      const auto        recipe     = md::parseRecipe(recipeText, "recipes/screen/endoscope-monitor.toml", diagnostics);
                      checks.expect(recipe.has_value(), "the committed recipe parses");
                      if (recipe.has_value()) {
                          const auto outputs = md::run(*recipe, "recipes/screen/endoscope-monitor.toml", asBytes(recipeText), root.path(), diagnostics);
                          checks.expect(!outputs.has_value(), "the noncanonical text package is refused");
                          checks.expect(firstCode(diagnostics) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(diagnostics)));
                          checks.expect(!diagnostics.empty() && diagnostics.front().message.find("not canonical") != std::string::npos,
                                        "the diagnostic tells the author which invariant failed");
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register unusedTextRecipeIsRefused{
    "A text-free screen cannot silently ignore a recipe's text packages",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-unused-text-table")
            .Given("a text-free screen recipe that nevertheless names font and locale packages", [] {})
            .When("the compiler checks whether the screen needs a text budget", [] {})
            .Then("it reports MEDUI-E002 before producing an empty approval manifest",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;
                      md::Recipe                   recipe = textlessRecipe(diagnostics);
                      recipe.fontPackage                  = "unused-font.json";
                      recipe.textPackages                 = {"unused-text.json"};

                      const std::string recipeText = fixture("textless-screen.toml");
                      const auto        outputs    = md::run(recipe, "recipe.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      checks.expect(!outputs.has_value(), "unused text inputs are refused rather than ignored");
                      checks.expect(firstCode(diagnostics) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(diagnostics)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aNumericTemplateMustBeStructurallyDrawable{
    "A numeric template that could never show a reading is refused at compile time",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-numeric-template-slots")
            .Given("the committed recipe, with its template's rendering replaced", [] {})
            .When("the rendering has no digit slots, and then too many", [] {})
            .Then("each is refused, so a compiled template is one the device can draw",
                  [] {
                      mdux::spec::Checks checks;

                      // `measurePattern()` answers "does the widest reading fit the box", which a
                      // rendering with no slots passes trivially - `mmHg` measures fine and can never
                      // show a number. The runtime is stricter: `digitsOf()` refuses zero slots and
                      // more than `maxDigitsPerField`, so a template outside that range is one the
                      // device must refuse on every frame, rolling back the whole screen. Both ends
                      // are now checked here, through the runtime's own `countSlots()`.
                      const std::string committed     = contentsOf(repoRoot() / "recipes/screen/endoscope-monitor.toml");
                      const auto        withRendering = [&committed](std::string_view replacement) {
                          std::string text = committed;
                          const auto  at   = text.find(R"(renderings = ["##.# mmHg"])");
                          text.replace(at, std::string_view{R"(renderings = ["##.# mmHg"])"}.size(), replacement);
                          return text;
                      };

                      for (const auto& [rendering, what] : std::vector<std::pair<std::string, std::string>>{
                               {       R"(renderings = ["mmHg"])",     "a rendering with no digit slots"},
                               {R"(renderings = ["###########"])", "a rendering with eleven digit slots"}
                      }) {
                          std::vector<cli::Diagnostic> diagnostics;
                          const std::string            recipeText = withRendering(rendering);
                          const auto                   recipe     = md::parseRecipe(recipeText, "recipes/screen/endoscope-monitor.toml", diagnostics);
                          checks.expect(recipe.has_value(), std::format("{} still parses as a recipe", what));
                          if (!recipe.has_value()) {
                              continue;
                          }
                          const auto outputs = md::run(*recipe, "recipes/screen/endoscope-monitor.toml", asBytes(recipeText), repoRoot(), diagnostics);
                          checks.expect(!outputs.has_value(), std::format("{} is refused", what));
                      }
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aTemplateNameIsDeclaredOnce{
    "A numeric-template name declared twice is refused rather than resolved to the first",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-numeric-template-duplicate")
            .Given("a recipe declaring one template name twice, with different renderings", [] {})
            .When("the recipe is parsed", [] {})
            .Then("it is refused, because a name is a lookup key",
                  [] {
                      // The budget stage resolves a template name with a find-first, so a duplicate
                      // is ambiguous in the quietest way available: the second rendering is never
                      // measured, and an author who edited the wrong entry would see a template that
                      // compiles and draws the other one's shape. Refused rather than de-duplicated,
                      // because which entry was meant is not knowable from the recipe.
                      mdux::spec::Checks checks;
                      std::string        text = contentsOf(repoRoot() / "recipes/screen/endoscope-monitor.toml");
                      const auto         at   = text.find(R"(names      = ["TPL-PRESSURE-MMHG"])");
                      text.replace(at,
                                   std::string_view{R"(names      = ["TPL-PRESSURE-MMHG"])"}.size(),
                                   R"(names      = ["TPL-PRESSURE-MMHG", "TPL-PRESSURE-MMHG"])");
                      const auto renderingAt = text.find(R"(renderings = ["##.# mmHg"])");
                      text.replace(renderingAt, std::string_view{R"(renderings = ["##.# mmHg"])"}.size(), R"(renderings = ["##.# mmHg", "###.# mmHg"])");

                      std::vector<cli::Diagnostic> diagnostics;
                      const auto                   recipe = md::parseRecipe(text, "recipes/screen/endoscope-monitor.toml", diagnostics);
                      checks.expect(!recipe.has_value(), "a duplicated template name is refused");
                      checks.expect(!diagnostics.empty() && diagnostics.front().message.find("twice") != std::string::npos,
                                    "the diagnostic says the name was declared twice");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aScreenThatDrawsTextNeedsItsLocales{
    "A screen that draws text is refused when the recipe declares no locales",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-requires-locales")
            .Given("a recipe with no [text] table, naming a screen full of text keys", [] {})
            .When("the compiler runs", [] {})
            .Then("it refuses rather than compiling a screen whose boxes nobody measured",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;

                      // The hazard this rule closes: skipping the budget stage is safe only for a
                      // screen with nothing to measure. A screen with text and no approved locale
                      // would otherwise be certified against a set nobody approved - and the
                      // omitted translation is exactly the one that overflows.
                      md::Recipe recipe    = textlessRecipe(diagnostics);
                      recipe.source        = "tests/medui/fixtures/accepted-every-component.medui";
                      recipe.surfaceWidth  = 800;
                      recipe.surfaceHeight = 700;

                      const std::string recipeText = fixture("textless-screen.toml");
                      const auto        outputs    = md::run(recipe, "recipe.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      checks.expect(!outputs.has_value(), "a text-drawing screen with no locales is refused");
                      checks.expect(firstCode(diagnostics) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(diagnostics)));

                      // And the predicate that decides it, asked directly: the driver must not be
                      // the second place that knows what counts as text.
                      md::ParseResult drawsText = md::parse(fixture("accepted-every-component.medui"), "every.medui");
                      md::ParseResult drawsNone = md::parse(fixture("accepted-textless.medui"), "textless.medui");
                      checks.expect(drawsText.screen.has_value() && md::needsTextBudget(*drawsText.screen), "a screen with keys needs the budget stage");
                      checks.expect(drawsNone.screen.has_value() && !md::needsTextBudget(*drawsNone.screen), "a screen without them does not");

                      // And a numeric template counts, which it did not until #258 was reviewed. Its
                      // rendering is measured against the font exactly as a clock's pattern is, so a
                      // screen carrying only a NumericDisplay needs the budget stage - and while this
                      // answered false, the driver refused that screen's [text] table before the
                      // template could be measured, so it could not be compiled without a Label or a
                      // Clock beside it. Asked through the predicate rather than through a bake,
                      // because the predicate is what the driver consults.
                      md::ParseResult drawsNumeric = md::parse(fixture("accepted-numeric-only.medui"), "numeric.medui");
                      checks.expect(drawsNumeric.screen.has_value() && md::needsTextBudget(*drawsNumeric.screen),
                                    "a screen whose only text is a numeric template needs the budget stage");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aRejectedStageStopsTheCompile{
    "A stage that rejects the screen stops the compile",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-stops-at-the-cause")
            .Given("a recipe whose declared surface is not the one the screen was drawn for", [] {})
            .When("the compiler runs", [] {})
            .Then("it reports the disagreement and produces nothing",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;

                      md::Recipe recipe   = textlessRecipe(diagnostics);
                      recipe.surfaceWidth = 640;

                      const std::string recipeText = fixture("textless-screen.toml");
                      const auto        outputs    = md::run(recipe, "recipe.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      checks.expect(!outputs.has_value(), "a screen drawn for another panel is refused");
                      checks.expect(!diagnostics.empty(), "and the refusal is reported");
                      // Diagnostics are not accumulated across stages: a later stage reading a screen
                      // an earlier one rejected reports consequences rather than causes.
                      checks.expect(diagnostics.size() == 1, std::format("one diagnostic, at the cause, got {}", diagnostics.size()));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register writingAndVerifyingAgree{
    "What a compile writes is what verifying it accepts",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-write-verify")
            .Given("a compiled screen", [] {})
            .When("it is written, verified, and verified again after an edit", [] {})
            .Then("all three files appear, the untouched ones verify, and the edited one does not",
                  [] {
                      mdux::spec::Checks             checks;
                      std::vector<cli::Diagnostic>   diagnostics;
                      mdux::test::TemporaryDirectory scratch{"mdux-meduic-write"};

                      const md::Recipe  recipe     = textlessRecipe(diagnostics);
                      const std::string recipeText = fixture("textless-screen.toml");
                      const auto        outputs    = md::run(recipe, "recipe.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      if (!outputs.has_value()) {
                          checks.expect(false, "the fixture screen compiles");
                          checks.raise();
                          return;
                      }

                      checks.expect(md::write(*outputs, scratch.path(), diagnostics), "writing succeeds");
                      const std::filesystem::path package = scratch.path() / "package.json";
                      const std::filesystem::path goldens = scratch.path() / "goldens.json";
                      const std::filesystem::path report  = scratch.path() / "report.json";
                      // All three unconditionally: ADR-012 declares each a build output, so a
                      // compiler that skipped one would break the build rather than produce less.
                      checks.expect(std::filesystem::exists(package) && std::filesystem::exists(goldens) && std::filesystem::exists(report),
                                    "all three artifacts are written");
                      checks.expect(contentsOf(goldens) == outputs->goldensJson, "the sidecar holds what the compile produced");

                      std::vector<cli::Diagnostic> verified;
                      checks.expect(md::verify(*outputs, package, goldens, report, verified), "the freshly written artifacts verify");
                      checks.expect(verified.empty(), "and verifying reports nothing");

                      std::ofstream tamper{goldens, std::ios::binary | std::ios::trunc};
                      tamper << "[]\n";
                      tamper.close();

                      std::vector<cli::Diagnostic> mismatched;
                      checks.expect(!md::verify(*outputs, package, goldens, report, mismatched), "a hand-edited artifact does not verify");
                      checks.expect(!mismatched.empty(), "and the mismatch is reported");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register theGovernedDynamicTextTableIsARecipeInput{
    "The governed dynamic-text table comes from the recipe, not from the compiler",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-dynamic-text")
            .Given("a recipe declaring what each named dynamic-text source can produce", [] {})
            .When("it is parsed", [] {})
            .Then("the rules resolve, and a malformed table is refused rather than half-read",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;

                      // The names belong to a product's governed tables. A compiler shipping its own
                      // list would be authoritative about a set it does not own - the same argument
                      // that keeps the theme tokens and the approved locales out of the language.
                      const std::string recipeText = "[package]\n"
                                                     "id = \"clock\"\n"
                                                     "source = \"tests/medui/fixtures/accepted-textless.medui\"\n"
                                                     "surfaceWidth = 400\n"
                                                     "surfaceHeight = 300\n"
                                                     "[budget]\n"
                                                     "maxVertices = 64\n"
                                                     "maxIndices = 96\n"
                                                     "maxCommands = 8\n"
                                                     "[dynamicText]\n"
                                                     "names = [\"TimeSeconds\", \"Ascii\"]\n"
                                                     "firstCodePoints = [48, 32]\n"
                                                     "lastCodePoints = [58, 126]\n";

                      const auto recipe = md::parseRecipe(recipeText, "recipe.toml", diagnostics);
                      checks.expect(recipe.has_value(), std::format("the recipe parses, first diagnostic '{}'", firstCode(diagnostics)));
                      if (recipe.has_value()) {
                          checks.expect(recipe->dynamicText.size() == 2, std::format("two rules, got {}", recipe->dynamicText.size()));
                          if (recipe->dynamicText.size() == 2) {
                              checks.expect(recipe->dynamicText[0].name == "TimeSeconds", "the first rule's name");
                              checks.expect(recipe->dynamicText[0].produces.size() == 1 && recipe->dynamicText[0].produces[0].first == U'0'
                                                && recipe->dynamicText[0].produces[0].last == U':',
                                            "and the range a clock's digits and separator occupy");
                          }
                      }

                      // Parallel arrays, so a length mismatch is a diagnostic rather than a silent
                      // truncation to the shortest - the same rule the font recipe's charset has.
                      std::vector<cli::Diagnostic> mismatched;
                      const auto                   ragged = md::parseRecipe(std::string{recipeText}.replace(recipeText.find("lastCodePoints = [58, 126]"),
                                                                                          std::string_view{"lastCodePoints = [58, 126]"}.size(),
                                                                                          "lastCodePoints = [58]"),
                                                          "recipe.toml",
                                                          mismatched);
                      checks.expect(!ragged.has_value(), "a ragged dynamic-text table is refused");
                      checks.expect(firstCode(mismatched) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(mismatched)));

                      // A range outside Unicode is named at the entry rather than left for the
                      // charset walk to stop on.
                      std::vector<cli::Diagnostic> outside;
                      const auto                   beyond = md::parseRecipe(std::string{recipeText}.replace(recipeText.find("lastCodePoints = [58, 126]"),
                                                                                          std::string_view{"lastCodePoints = [58, 126]"}.size(),
                                                                                          "lastCodePoints = [58, 2000000]"),
                                                          "recipe.toml",
                                                          outside);
                      checks.expect(!beyond.has_value(), "a range outside Unicode is refused");
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register theSlugAndTheScreenNameAreOneScreen{
    "The artifact slug and the screen name have to be the same screen",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-identity")
            .Given("recipes whose id is malformed, and whose id names another screen", [] {})
            .When("each is compiled", [] {})
            .Then("both are refused before anything is written",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;
                      const std::string            recipeText = fixture("textless-screen.toml");

                      // The slug names a directory, an evidence test and a generated C++ identifier.
                      // `mdux_bake_artifact()` refuses a non-slug at configure time; a compile run
                      // directly would otherwise write `generated/screen/Textless/`, which no
                      // registration could ever match.
                      for (const std::string_view bad : {"Textless", "textless_screen", "-textless"}) {
                          std::vector<cli::Diagnostic> refused;
                          const auto                   parsed = md::parseRecipe(std::string{recipeText}.replace(recipeText.find("\"textless-screen\""),
                                                                                              std::string_view{"\"textless-screen\""}.size(),
                                                                                              std::format("\"{}\"", bad)),
                                                              "recipe.toml",
                                                              refused);
                          checks.expect(!parsed.has_value(), std::format("the id '{}' is refused", bad));
                          checks.expect(firstCode(refused) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(refused)));
                      }

                      // A well-formed slug naming a different screen: the registration would place
                      // outputs in one directory while the package inside called itself something
                      // else, and every later consumer would follow one name with nothing to say the
                      // other exists.
                      md::Recipe recipe  = textlessRecipe(diagnostics);
                      recipe.id          = "another-screen";
                      const auto outputs = md::run(recipe, "recipe.toml", asBytes(recipeText), repoRoot(), diagnostics);
                      checks.expect(!outputs.has_value(), "an id naming another screen is refused");
                      checks.expect(firstCode(diagnostics) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(diagnostics)));

                      // Hyphenation is the author's, the word is not: `TextlessScreen` may be
                      // spelled `textless-screen` or `textlessscreen`, and nothing else.
                      std::vector<cli::Diagnostic> accepted;
                      md::Recipe                   renamed = textlessRecipe(accepted);
                      renamed.id                           = "textlessscreen";
                      const auto compiled                  = md::run(renamed, "recipe.toml", asBytes(recipeText), repoRoot(), accepted);
                      checks.expect(compiled.has_value(), std::format("a differently hyphenated slug compiles, first diagnostic '{}'", firstCode(accepted)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register aBudgetTheScreenCannotUseIsRefused{
    "A budget the screen cannot use is a diagnostic, not a termination",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-budget-bounds")
            .Given("a budget past the 16-bit index width, and an empty budget on a screen with nodes", [] {})
            .When("each is compiled", [] {})
            .Then("each is reported against the recipe that declared it",
                  [] {
                      mdux::spec::Checks checks;
                      const std::string  recipeText = fixture("textless-screen.toml");

                      // Both of these reach `ScreenPackage::validate()` if they are not caught here,
                      // and `buildPackage()` treats a schema failure as a compiler bug and throws -
                      // so an author's extra digit would terminate the tool rather than produce a
                      // report.
                      std::vector<cli::Diagnostic> tooWide;
                      const auto                   wide = md::parseRecipe(std::string{recipeText}.replace(recipeText.find("maxVertices = 4096"),
                                                                                        std::string_view{"maxVertices = 4096"}.size(),
                                                                                        "maxVertices = 70000"),
                                                        "recipe.toml",
                                                        tooWide);
                      checks.expect(!wide.has_value(), "a budget past the 16-bit index width is refused");
                      checks.expect(firstCode(tooWide) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(tooWide)));

                      std::vector<cli::Diagnostic> empty;
                      md::Recipe                   recipe = textlessRecipe(empty);
                      recipe.budget                       = mdux::draw::DrawBudget{};
                      const auto outputs                  = md::run(recipe, "recipe.toml", asBytes(recipeText), repoRoot(), empty);
                      checks.expect(!outputs.has_value(), "an empty budget on a screen with nodes is refused");
                      checks.expect(firstCode(empty) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(empty)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register anInvertedDynamicRangeIsRefused{
    "An inverted dynamic-text range is refused rather than read as empty",
    "evidence-unit",
    [] {
        return speclab::Test("medui-compile-inverted-range")
            .Given("a governed table whose entry descends", [] {})
            .When("the recipe is parsed", [] {})
            .Then("it is refused, because an empty range would check nothing",
                  [] {
                      mdux::spec::Checks           checks;
                      std::vector<cli::Diagnostic> diagnostics;

                      // Fail-open is the reason this one matters. `checkDynamicText()` deliberately
                      // skips a range with `last < first`, so an inverted entry does not narrow the
                      // charset - it removes the check, on the table that is the governed upper bound
                      // for what a Clock or a TextInput can put on screen.
                      const std::string recipeText = "[package]\n"
                                                     "id = \"textless\"\n"
                                                     "source = \"tests/medui/fixtures/accepted-textless.medui\"\n"
                                                     "surfaceWidth = 400\n"
                                                     "surfaceHeight = 300\n"
                                                     "[budget]\n"
                                                     "maxVertices = 64\n"
                                                     "maxIndices = 96\n"
                                                     "maxCommands = 8\n"
                                                     "[dynamicText]\n"
                                                     "names = [\"TimeSeconds\"]\n"
                                                     "firstCodePoints = [58]\n"
                                                     "lastCodePoints = [48]\n";

                      const auto parsed = md::parseRecipe(recipeText, "recipe.toml", diagnostics);
                      checks.expect(!parsed.has_value(), "a descending range is refused");
                      checks.expect(firstCode(diagnostics) == "MEDUI-E002", std::format("reported as MEDUI-E002, got '{}'", firstCode(diagnostics)));
                      checks.raise();
                  })
            .Execute();
    }};

const mdux::spec::Register theExecutableFailsLikeATool{
    "A malformed recipe makes the executable exit with an envelope, not a crash",
    "evidence-unit",  // the one scenario here that spawns mdux-meduic rather than calling into it
    [] {
        return speclab::Test("medui-compile-cli")
            .Given("mdux-meduic and a recipe naming a screen that does not exist", [] {})
            .When("it is run with --format=json", [] {})
            .Then("it exits non-zero having printed a diagnostic envelope",
                  [] {
                      mdux::spec::Checks             checks;
                      mdux::test::TemporaryDirectory scratch{"mdux-meduic-cli"};

                      // The one scenario that spawns the process rather than calling into the
                      // library. Everything else here drives the calls, which says more when it
                      // fails - but nothing at call level can show that `main()` renders an envelope
                      // and returns a status rather than letting an exception reach the terminate
                      // handler, and that is exactly the behaviour an author sees first.
                      const std::filesystem::path recipe = scratch.path() / "recipe.toml";
                      std::ofstream               out{recipe, std::ios::binary | std::ios::trunc};
                      out << "[package]\n"
                             "id = \"missing-screen\"\n"
                             "source = \"tests/medui/fixtures/no-such-screen.medui\"\n"
                             "surfaceWidth = 400\n"
                             "surfaceHeight = 300\n"
                             "[budget]\n"
                             "maxVertices = 64\n"
                             "maxIndices = 96\n"
                             "maxCommands = 8\n";
                      out.close();

                      const std::filesystem::path log       = scratch.path() / "stdout.txt";
                      const std::string           arguments = std::format(R"(bake "{}" "{}" --format=json > "{}")",
                                                                recipe.generic_string(),
                                                                (scratch.path() / "out").generic_string(),
                                                                log.generic_string());
                      const int                   status    = std::system(shellCommand(MDUX_MEDUIC_PATH, arguments).c_str());
                      checks.expect(status != 0, "a malformed recipe exits non-zero");

                      const std::string envelope = contentsOf(log);
                      // Asserted before the contents: an empty log means the process never ran, and the
                      // status above was non-zero for a reason that has nothing to do with the recipe.
                      checks.expect(!envelope.empty(), "the compiler ran and printed something");
                      checks.expect(envelope.contains("mdux-meduic"), "the envelope names the tool");
                      checks.expect(envelope.contains("MEDUI-E003"), std::format("and carries the unreadable-source code, got:\n{}", envelope));
                      checks.raise();
                  })
            .Execute();
    }};
