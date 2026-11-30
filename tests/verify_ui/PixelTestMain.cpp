// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-09-02
//
// MduX — tests/verify_ui
// Role: End-to-end rendered-truth execution through the production driver.
// Zone: test | Alloc: unrestricted | Throws: allowed
// LLM: Drives fixtures textless (passes, frame image) and overdrawn (fails, diff image) under tests/verify_ui/fixtures.
//      Keep exit 77 reserved for no Vulkan device; reuse would hide real failures.
//
// Two fixtures, one device. `textless` passes and proves the locale-free render scope ADR-014
// decision 3 requires, and the frame image #261 attaches on a *passing* run; `overdrawn` fails and
// proves the diff image #255 attaches on a failure. The two images are asserted on opposite outcomes
// deliberately: each is the run the other one cannot describe.
//
// `overdrawn` is a screen whose `Panel` is listed after the `SignalTrace` it covers half of, so the
// trace's field is painted and then partly painted over. Its golden opts into both checks: `Bounds`
// still holds, because the covering panel is not the ground either and the painted box is still the
// whole rectangle, while `ColorHash` reports `ForeignColour` at the first covered pixel. That pairing
// is deliberate - one held and one failed obligation in one scope - because a fixture where
// everything failed could not show that the image marks the failure rather than the frame.
//
// The failing one is here rather than in `verify_ui_spec` because nothing about it is checkable
// without a frame: the image is composed from a readback, and a test that handed `composeDiff()` an
// array it painted itself - which `DiffTests.cpp` does, and should - could not notice that the
// driver never called it, wrote it to the wrong place, or drew the previous scope's frame.

import std;
import mdux.tools.verify.driver;
import mdux.verify;

namespace {

void printDiagnostics(const mdux::tools::verify::RunResult& result, std::ostream& output) {
    for (std::size_t index = 0; index < result.diagnostics.size(); ++index)
        std::println(output, "{}", result.diagnostics[index].message);
}

/// Whether `path` begins with the eight bytes every PNG begins with.
[[nodiscard]] bool looksLikePng(const std::filesystem::path& path) {
    std::ifstream       file{path, std::ios::binary};
    std::array<char, 8> head{};
    if (!file.read(head.data(), head.size()))
        return false;
    constexpr std::array<unsigned char, 8> signature{0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    for (std::size_t index = 0; index < signature.size(); ++index) {
        if (static_cast<unsigned char>(head[index]) != signature[index])
            return false;
    }
    return true;
}

}  // namespace

int main() {
    namespace vu = mdux::tools::verify;
    const std::filesystem::path root{MDUX_REPO_ROOT};
    const std::filesystem::path generated = root / "generated";

    // Outside the source tree, because these images are measurements of a frame rather than
    // properties of a screen - ADR-014 decision 4 keeps them out of `generated/`, and the "no
    // source-tree writes" gate on every CI leg would catch it if this drifted.
    //
    // Checked rather than assumed: `temp_directory_path()` returns an empty path on failure, and
    // appending to that yields a *relative* directory, so the one thing this scenario is careful to
    // avoid - writing next to the checkout - is exactly what a silent failure here would do.
    std::error_code             ignored;
    const std::filesystem::path temporary = std::filesystem::temp_directory_path(ignored);
    if (temporary.empty()) {
        std::println(std::cerr, "no temporary directory on this host, so an attached image would land in the working directory");
        return 1;
    }
    // A unique token keeps two concurrent runs - a `ctest -j` on one machine, or two developers on a
    // shared one - from removing each other's directory mid-run. `std::random_device` rather than a
    // process id because this test runs on the Windows leg too, and `getpid()`/`_getpid()` would
    // need a platform header in a translation unit that otherwise has none.
    std::random_device          entropy;
    const std::filesystem::path imageDirectory = temporary / std::format("mdux-verify-ui-images-{:08x}", entropy());
    std::filesystem::remove_all(imageDirectory, ignored);

    // Both destinations, one directory, which is the arrangement a person actually types - and the
    // one that would silently lose an image if the two filenames were not distinct.
    const vu::RunResult passing = vu::run(
        root / "tests/verify_ui/fixtures/textless",
        vu::RunOptions{.artifactRoot = generated, .diffImageDirectory = imageDirectory, .frameImageDirectory = imageDirectory});
    // 77 is CTest's skip status and must mean exactly one thing: this host has no Vulkan device.
    // Every other impossibility -- unreadable artifacts, digest drift, a renderer that refused the
    // fixture -- is a failure, and reporting it as a skip would let CI pass on a broken driver.
    if (passing.state == vu::RunState::NoRenderDevice) {
        printDiagnostics(passing, std::cout);
        return 77;
    }
    if (passing.state != vu::RunState::Passed || passing.renderCount != 1 || passing.obligations.size() != 2 || passing.outcomes.size() != 2) {
        printDiagnostics(passing, std::cerr);
        return 1;
    }
    // The claim #255 made and #261 must not have broken: a run with nothing to mark writes no diff
    // image *even with a destination configured*, because a dimmed frame with no outlines on it says
    // a failure happened somewhere the reader cannot see.
    if (!passing.diffImages.empty()) {
        std::println(std::cerr, "a passing run wrote {} diff image(s) with nothing to mark", passing.diffImages.size());
        return 1;
    }
    // ...and the frame image is written on exactly that run, which is the one whose frame is worth
    // looking at. Its name differs from the diff image's, so pointing both at one directory - which
    // this scenario does - cannot lose either.
    if (passing.frameImages.size() != 1) {
        std::println(std::cerr, "expected one frame image for one render scope, got {}", passing.frameImages.size());
        printDiagnostics(passing, std::cerr);
        return 1;
    }
    if (passing.frameImages[0] != imageDirectory / "textless.%28locale-free%29.frame.png") {
        std::println(std::cerr, "frame image written to unexpected path {}", passing.frameImages[0].generic_string());
        return 1;
    }
    if (!looksLikePng(passing.frameImages[0])) {
        std::println(std::cerr, "{} is not a PNG", passing.frameImages[0].generic_string());
        return 1;
    }
    std::println(std::cout, "mdux-verify-ui textless fixture: 2 obligations discharged in 1 render, frame image attached");

    const vu::RunResult failing = vu::run(root / "tests/verify_ui/fixtures/overdrawn",
                                          vu::RunOptions{.artifactRoot = generated, .diffImageDirectory = imageDirectory, .frameImageDirectory = {}});
    if (failing.state != vu::RunState::ChecksFailed) {
        std::println(std::cerr, "the overdrawn fixture must fail its ColorHash obligation, not be impossible to run");
        printDiagnostics(failing, std::cerr);
        return 1;
    }
    if (failing.diffImages.size() != 1) {
        std::println(std::cerr, "expected one diff image for one failing render scope, got {}", failing.diffImages.size());
        printDiagnostics(failing, std::cerr);
        return 1;
    }
    // The name is asserted because CI uploads the directory, and because the encoding is what keeps
    // two scopes of one screen from overwriting each other's image. The locale-free scope spells
    // itself `(locale-free)`, so its parentheses are escaped and nothing else is - which is exactly
    // the property that lets a locale literally named `locale-free` coexist with it.
    if (failing.diffImages[0] != imageDirectory / "overdrawn.%28locale-free%29.png") {
        std::println(std::cerr, "diff image written to unexpected path {}", failing.diffImages[0].generic_string());
        return 1;
    }
    if (!looksLikePng(failing.diffImages[0])) {
        std::println(std::cerr, "{} is not a PNG", failing.diffImages[0].generic_string());
        return 1;
    }
    // Which obligation failed, not merely that one did. Without this the scenario would still pass
    // if the fixture stopped exercising the case it was built for - a `Bounds` failure, or both
    // obligations failing - and the image would then be drawn for a defect nobody intended to test.
    // The fixture's whole design is one held and one failed obligation in a single scope.
    const auto failedOutcome = std::ranges::find_if(failing.outcomes, [](const vu::Outcome& outcome) {
        return !outcome.held();
    });
    const bool onlyOneFailed = std::ranges::count_if(failing.outcomes,
                                                     [](const vu::Outcome& outcome) {
                                                         return !outcome.held();
                                                     })
                               == 1;
    if (!onlyOneFailed || failedOutcome == failing.outcomes.end() || failedOutcome->nodeId != "trace" || failedOutcome->check != "ColorHash"
        || failedOutcome->finding != mdux::verify::Finding::ForeignColour) {
        std::println(std::cerr, "the overdrawn fixture must fail exactly one obligation: ColorHash on 'trace', as ForeignColour");
        printDiagnostics(failing, std::cerr);
        return 1;
    }
    std::filesystem::remove_all(imageDirectory, ignored);
    std::println(std::cout, "mdux-verify-ui overdrawn fixture: failure reported and drawn");
    return 0;
}
