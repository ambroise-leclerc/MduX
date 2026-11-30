// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-02
//
// MduX — tools/verify
// Role: The second command in the screen bundle's production sequence: render, then serialize.
// Zone: host-tool | Alloc: unrestricted | Throws: allowed
// LLM: Read this file's note on why verification is a separate process, then Artifact.cppm. Keep the bake <recipe>
//      <dir> argument shape so mdux_bake_artifact() runs meduic and this tool as one registration.
//
// `mdux-meduic bake <recipe> <dir>` compiles the screen and writes `package.json`, `goldens.json`
// and the report naming those two. This runs next, over the bundle that command just produced, and
// adds the fourth file plus the report members that name it. The argument shape is deliberately the
// baker's own - `bake <recipe> <output-dir>` - so `mdux_bake_artifact()` invokes both tools the same
// way and the sequence stays one registration rather than two.
//
// ## Why this is a separate process rather than a stage inside the compiler
//
// The compiler is what every screen goes through, and a screen compile that required a Vulkan
// device would make a GPU a prerequisite of reading a `.medui` file. Verification needs one; the
// compile does not, and fusing them would spread that requirement over `mdux-medui-check`, the
// emit path and every test that drives a compile as a call.
//
// ## Why a failed check is not a failed bake
//
// A node in the wrong place and a missing Vulkan loader are different facts, and #254 requires the
// artifact to distinguish them. An inability to run - no device, an unreadable input, a digest that
// drifted - exits non-zero and writes nothing, so no committed file can claim a verification that
// did not happen. A check that ran and did not hold is recorded as the finding it produced and the
// bundle is written: that is evidence, and suppressing it would leave the tree with no record that
// the screen fails. The gate that turns such an artifact red belongs to #255.

import std;
import mdux.evidence.json;
import mdux.tools.cli;
import mdux.tools.verify.artifact;
import mdux.tools.verify.driver;

namespace {

namespace cli = mdux::tools::cli;
namespace vu  = mdux::tools::verify;

[[nodiscard]] std::string usage() {
    return std::format("usage:\n  {} bake <recipe.toml> <output-dir>\n\n"
                       "Renders the screen bundle in <output-dir>, writes verification.json beside it and\n"
                       "extends its report.json. The recipe is accepted for symmetry with the compiler and\n"
                       "is not re-read: what is verified is the bundle that was just produced.\n",
                       vu::artifactToolName);
}

void fail(std::string_view message) {
    std::println(std::cerr, "{}: error: {}", vu::artifactToolName, message);
}

[[nodiscard]] std::optional<std::string> readText(const std::filesystem::path& path) {
    std::ifstream in{path, std::ios::binary};
    if (!in)
        return std::nullopt;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in && !in.eof())
        return std::nullopt;
    return buffer.str();
}

}  // namespace

int main(int argc, char** argv) {
    const std::vector<std::string_view> arguments{argv + (argc > 0 ? 1 : 0), argv + std::max(argc, 1)};
    if (arguments.size() == 1 && (arguments[0] == "--help" || arguments[0] == "-h")) {
        std::print(std::cout, "{}", usage());
        return 2;
    }
    if (arguments.size() != 3 || arguments[0] != "bake") {
        std::print(std::cerr, "{}", usage());
        return 2;
    }

    const std::filesystem::path bundle = arguments[2];

    // The artifact root is the committed `generated/` tree: the screen bundle being verified is the
    // freshly baked one in the build tree, while the shader, font and text packages it renders
    // against are the committed artifacts every other consumer reads. Passing it explicitly is what
    // keeps those two apart - the single-argument overload would look for all of them beside the
    // bundle, which during a bake is a build directory.
    const vu::RunResult result = vu::run(bundle, std::filesystem::path{"generated"});

    // Attributed to the process that printed them, not to the library that produced them. The VUI
    // codes stay the driver's. Only the JSON envelope carries the tool name today, so this changes
    // nothing a reader sees from a bake - which is the reason to get it right now rather than when
    // something starts asking this tool for `--format=json` and gets another tool's name back.
    const std::string rendered = cli::render(result.diagnostics, cli::Format::Text, vu::artifactToolName);
    if (!rendered.empty()) {
        std::print(std::cerr, "{}", rendered);
    }

    auto verification = vu::writeVerification(result, bundle.filename().generic_string());
    if (!verification.has_value()) {
        fail(std::format("cannot produce {}: {}", vu::verificationFileName, vu::describe(verification.error())));
        return 1;
    }

    const std::filesystem::path reportPath = bundle / "report.json";
    const auto                  reportText = readText(reportPath);
    if (!reportText.has_value()) {
        fail(std::format("cannot read {}", reportPath.generic_string()));
        return 1;
    }

    auto options = vu::verificationOptions(result);
    if (!options.has_value()) {
        fail(std::format("cannot resolve verification options: {}", vu::describe(options.error())));
        return 1;
    }
    auto extended = vu::extendReport(*reportText, *verification, *options, MDUX_TOOL_VERSION);
    if (!extended.has_value()) {
        fail(std::format("cannot extend report.json: {}", vu::describe(extended.error())));
        return 1;
    }

    const std::array bundleFiles{
        vu::BundleFile{.path = bundle / std::filesystem::path{vu::verificationFileName}, .text = *verification},
        vu::BundleFile{                                              .path = reportPath,     .text = *extended}
    };
    if (const auto published = vu::publishBundle(bundleFiles); !published.has_value()) {
        fail(std::string{vu::describe(published.error())});
        return 1;
    }

    std::println(std::cout,
                 "{}: {} obligations recorded in {} render scope{}",
                 vu::artifactToolName,
                 result.outcomes.size(),
                 result.renderCount,
                 result.renderCount == 1 ? "" : "s");
    return 0;
}
