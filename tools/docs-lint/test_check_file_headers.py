"""Tests for check_file_headers.

The tests that matter are the ones proving the check *fails*. A header lint that only ever passes is
indistinguishable from no lint, and it is the failure paths a reviewer trusts when they read
"file headers OK" in a CI log - so every departure CONTRIBUTING.md names has a test that it is
caught, and the shape the tree actually uses has one that it is not.
"""

import tempfile
import unittest
from pathlib import Path

import check_file_headers as headers

CONFORMING = """\
// SPDX-License-Identifier: EUPL-1.2
// Author: A. Person
// Created: 2026-01-31
//
// MduX — mdux.widget
// Role: A widget that exists only so this test has a file to check, described over
//       two lines to prove a Role may continue.
// Zone: governed | Alloc: none | Throws: never
// Compliance: ADR-004 Trust zones in C++
// Compliance: ADR-005 Error handling and exceptions policy
// LLM: Read the test first; the header is the contract.
//
// Prose that mentions @brief and /// in passing, well after the fields.

module;
export module mdux.widget;

/** @brief A declaration's own documentation is unchanged by #406. */
void f();
"""

FACTS = headers.BuildFacts(
    governed=frozenset({"src/widget/Widget.cppm", "src/other/Other.cpp"}),
    adapter=frozenset({"src/render/Renderer.cpp"}),
    noheap_filters=("/widget/",),
)


def check(text: str, relative: str = "src/widget/Widget.cppm", facts: headers.BuildFacts | None = FACTS) -> list[str]:
    return [finding.message for finding in headers.check_text(Path(relative), text, relative, facts)]


class ShapeTests(unittest.TestCase):
    def test_accepts_the_documented_shape(self) -> None:
        self.assertEqual(check(CONFORMING), [])

    def test_accepts_a_header_with_no_compliance_and_no_prose(self) -> None:
        text = CONFORMING.replace(
            "// Compliance: ADR-004 Trust zones in C++\n// Compliance: ADR-005 Error handling and exceptions policy\n", ""
        ).replace("//\n// Prose that mentions @brief and /// in passing, well after the fields.\n", "")
        self.assertEqual(check(text), [])

    def test_rejects_a_file_level_doxygen_block(self) -> None:
        findings = check("/**\n * @file Widget.cppm\n * @brief The retired shape.\n */\nmodule;\n")
        self.assertEqual(len(findings), 1)
        self.assertIn("file-level '/**' block", findings[0])

    def test_rejects_a_doxygen_block_kept_after_the_header(self) -> None:
        text = CONFORMING.replace("\nmodule;", "\n/**\n * @file Widget.cppm\n * @brief Kept by mistake.\n */\nmodule;")
        findings = check(text)
        self.assertEqual(len(findings), 1)
        self.assertIn("@file", findings[0])

    def test_rejects_an_untagged_block_directly_after_the_header(self) -> None:
        text = CONFORMING.replace("\nmodule;", "\n/**\n * The old block, minus its tags.\n */\nmodule;")
        findings = check(text)
        self.assertEqual(len(findings), 1)
        self.assertIn("'/**' block", findings[0])

    def test_rejects_triple_slash_in_the_header(self) -> None:
        # `///` is a Doxygen comment: a header written with it documents the next declaration.
        findings = check(CONFORMING.replace("// Role:", "/// Role:", 1))
        self.assertTrue(any("Doxygen comment" in message for message in findings), findings)

    def test_rejects_exclamation_comment_in_the_prose(self) -> None:
        findings = check(CONFORMING.replace("// Prose that", "//! Prose that"))
        self.assertEqual(len(findings), 1)
        self.assertIn("Doxygen comment", findings[0])

    def test_rejects_a_backslash_at_the_end_of_a_header_line(self) -> None:
        # A shell continuation copied into prose splices the next source line into the comment;
        # GCC's -Werror=comment refuses it, after a full configure, which this catches first.
        findings = check(CONFORMING.replace("well after the fields.", "well after the fields. \\"))
        self.assertEqual(len(findings), 1)
        self.assertIn("backslash", findings[0])

    def test_rejects_a_missing_header(self) -> None:
        findings = check("module;\nexport module mdux.widget;\n")
        self.assertEqual(len(findings), 1)
        self.assertIn("no '//' file header", findings[0])

    def test_rejects_another_licence(self) -> None:
        findings = check(CONFORMING.replace("EUPL-1.2", "MIT"))
        self.assertEqual(len(findings), 1)
        self.assertIn("EUPL-1.2", findings[0])

    def test_rejects_an_empty_author(self) -> None:
        findings = check(CONFORMING.replace("// Author: A. Person", "// Author:"))
        self.assertEqual(len(findings), 1)
        self.assertIn("Author", findings[0])

    def test_rejects_an_impossible_date(self) -> None:
        findings = check(CONFORMING.replace("2026-01-31", "2026-02-31"))
        self.assertEqual(len(findings), 1)
        self.assertIn("not a YYYY-MM-DD date", findings[0])

    def test_rejects_a_date_in_another_format(self) -> None:
        findings = check(CONFORMING.replace("2026-01-31", "31/01/2026"))
        self.assertEqual(len(findings), 1)
        self.assertIn("not a YYYY-MM-DD date", findings[0])

    def test_rejects_fields_out_of_order(self) -> None:
        swapped = CONFORMING.replace("// Author: A. Person\n// Created: 2026-01-31\n", "// Created: 2026-01-31\n// Author: A. Person\n")
        findings = check(swapped)
        self.assertEqual(len(findings), 1)
        self.assertIn("Author", findings[0])

    def test_rejects_a_missing_subsystem(self) -> None:
        findings = check(CONFORMING.replace("// MduX — mdux.widget\n", ""))
        self.assertEqual(len(findings), 1)
        self.assertIn("MduX —", findings[0])

    def test_rejects_a_missing_role(self) -> None:
        text = CONFORMING.replace(
            "// Role: A widget that exists only so this test has a file to check, described over\n"
            "//       two lines to prove a Role may continue.\n",
            "",
        )
        findings = check(text)
        self.assertEqual(len(findings), 1)
        self.assertIn("Role", findings[0])

    def test_rejects_a_malformed_policy_line(self) -> None:
        findings = check(CONFORMING.replace("Zone: governed | Alloc: none | Throws: never", "Zone: governed, Alloc: none"))
        self.assertEqual(len(findings), 1)
        self.assertIn("Zone: <zone>", findings[0])

    def test_rejects_values_outside_each_vocabulary(self) -> None:
        for field, bad in (("Zone: governed", "Zone: core"), ("Alloc: none", "Alloc: some"), ("Throws: never", "Throws: rarely")):
            with self.subTest(field=field):
                findings = check(CONFORMING.replace(field, bad), facts=None)
                self.assertEqual(len(findings), 1, findings)
                self.assertIn("must be one of", findings[0])

    def test_rejects_a_missing_llm_line(self) -> None:
        findings = check(CONFORMING.replace("// LLM: Read the test first; the header is the contract.\n", ""))
        self.assertEqual(len(findings), 1)
        self.assertIn("LLM", findings[0])

    def test_rejects_prose_not_separated_from_the_header(self) -> None:
        findings = check(CONFORMING.replace("contract.\n//\n// Prose", "contract.\n// Prose"))
        self.assertEqual(len(findings), 1)
        self.assertIn("bare '//' line", findings[0])


class BuildAgreementTests(unittest.TestCase):
    def test_rejects_a_subsystem_that_is_not_the_declared_module(self) -> None:
        findings = check(CONFORMING.replace("// MduX — mdux.widget", "// MduX — mdux.gadget"))
        self.assertEqual(len(findings), 1)
        self.assertIn("'mdux.widget'", findings[0])

    def test_a_file_without_a_module_names_its_directory(self) -> None:
        text = CONFORMING.replace("module;\nexport module mdux.widget;\n", "#include <cstddef>\n").replace(
            "// MduX — mdux.widget", "// MduX — tests/widget"
        ).replace("Zone: governed | Alloc: none | Throws: never", "Zone: test | Alloc: unrestricted | Throws: allowed")
        self.assertEqual(check(text, "tests/widget/WidgetTests.cpp"), [])
        findings = check(text, "tests/gadget/WidgetTests.cpp")
        self.assertEqual(len(findings), 1)
        self.assertIn("'tests/gadget'", findings[0])

    def test_rejects_a_zone_the_build_contradicts(self) -> None:
        findings = check(CONFORMING.replace("Zone: governed", "Zone: adapter"))
        self.assertTrue(any("the build puts it in 'governed'" in message for message in findings), findings)

    def test_rejects_a_governed_file_that_may_throw(self) -> None:
        findings = check(CONFORMING.replace("Throws: never", "Throws: allowed"))
        self.assertEqual(len(findings), 1)
        self.assertIn("Throws: never", findings[0])

    def test_rejects_a_noheap_scanned_file_that_may_allocate(self) -> None:
        findings = check(CONFORMING.replace("Alloc: none", "Alloc: init-only"))
        self.assertEqual(len(findings), 1)
        self.assertIn("noheap", findings[0])

    def test_a_governed_file_outside_the_scan_may_allocate(self) -> None:
        text = CONFORMING.replace("Alloc: none", "Alloc: unrestricted").replace(
            "module;\nexport module mdux.widget;\n", "module mdux.other;\n"
        ).replace("// MduX — mdux.widget", "// MduX — mdux.other")
        self.assertEqual(check(text, "src/other/Other.cpp"), [])

    def test_rejects_a_source_in_no_known_target(self) -> None:
        findings = check(CONFORMING, "src/stray/Widget.cppm")
        self.assertTrue(any("neither MduXCore" in message for message in findings), findings)

    def test_directory_zones(self) -> None:
        self.assertEqual(FACTS.expected_zone("tools/medui/Lexer.cpp"), "host-tool")
        self.assertEqual(FACTS.expected_zone("recipes/image/x/gen.cpp"), "host-tool")
        self.assertEqual(FACTS.expected_zone("tests/draw/DrawTests.cpp"), "test")
        self.assertEqual(FACTS.expected_zone("examples/Example.cpp"), "example")
        self.assertEqual(FACTS.expected_zone("src/render/Renderer.cpp"), "adapter")

    def test_reads_membership_and_filters_from_cmake(self) -> None:
        with tempfile.TemporaryDirectory() as raw:
            root = Path(raw)
            (root / "tests").mkdir()
            (root / "CMakeLists.txt").write_text(
                "target_sources(MduXCore\n    PUBLIC\n        include/mdux/a/A.cppm\n    PRIVATE\n        src/a/A.cpp\n)\n"
                "target_sources(MduX\n    PRIVATE\n        src/render/R.cpp\n)\n",
                encoding="utf-8",
            )
            (root / "tests" / "CMakeLists.txt").write_text(
                'CONTENT "$<JOIN:$<FILTER:$<TARGET_OBJECTS:MduXCore>,INCLUDE,/a/>,\\n>"\n', encoding="utf-8"
            )
            facts = headers.read_build_facts(root)
            self.assertEqual(facts.problems, ())
            self.assertEqual(facts.governed, {"include/mdux/a/A.cppm", "src/a/A.cpp"})
            self.assertEqual(facts.adapter, {"src/render/R.cpp"})
            self.assertTrue(facts.scanned_for_noheap("src/a/A.cpp"))
            self.assertFalse(facts.scanned_for_noheap("src/render/R.cpp"))

    def test_fails_closed_when_cmake_cannot_be_read(self) -> None:
        with tempfile.TemporaryDirectory() as raw:
            facts = headers.read_build_facts(Path(raw))
            self.assertEqual(len(facts.problems), 3)


class TreeTests(unittest.TestCase):
    def test_rejects_a_role_or_llm_line_copied_between_files(self) -> None:
        with tempfile.TemporaryDirectory() as raw:
            root = Path(raw)
            (root / "src" / "widget").mkdir(parents=True)
            first = root / "src" / "widget" / "Widget.cppm"
            second = root / "src" / "other" / "Other.cpp"
            second.parent.mkdir(parents=True)
            first.write_text(CONFORMING, encoding="utf-8")
            second.write_text(
                CONFORMING.replace("module;\nexport module mdux.widget;\n", "module mdux.other;\n")
                .replace("// MduX — mdux.widget", "// MduX — mdux.other")
                .replace("Alloc: none", "Alloc: unrestricted"),
                encoding="utf-8",
            )
            findings = [finding.message for finding in headers.check_files(root, [first, second], FACTS)]
            self.assertEqual(len(findings), 2, findings)
            self.assertIn("copies its Role line", findings[0])
            self.assertIn("copies its LLM line", findings[1])

    def test_collects_sources_and_skips_dependencies(self) -> None:
        with tempfile.TemporaryDirectory() as raw:
            root = Path(raw)
            (root / "src").mkdir()
            (root / "src" / "Widget.cpp").write_text(CONFORMING, encoding="utf-8")
            (root / "src" / "notes.md").write_text("not a source", encoding="utf-8")
            (root / "recipes" / "image").mkdir(parents=True)
            (root / "recipes" / "image" / "gen.cpp").write_text(CONFORMING, encoding="utf-8")
            (root / "tests" / "_deps" / "vendor").mkdir(parents=True)
            (root / "tests" / "_deps" / "vendor" / "Vendor.cpp").write_text("no header here", encoding="utf-8")
            (root / "tests" / "fixtures").mkdir(parents=True)
            (root / "tests" / "fixtures" / "Fixture.cpp").write_text("no header either", encoding="utf-8")
            # `.h` is deliberately absent from the suffix list: CONTRIBUTING fixes this project's
            # extensions as .hpp, .cpp and .cppm.
            (root / "src" / "legacy.h").write_text("no header here", encoding="utf-8")

            collected = [path.relative_to(root).as_posix() for path in headers.collect_sources(root, [])]
            self.assertEqual(collected, ["src/Widget.cpp", "recipes/image/gen.cpp"])

    def test_the_tree_itself_conforms(self) -> None:
        # The conversion in #406 is what makes this pass; it is here so that a file added later
        # cannot drop or contradict its header without a test saying so.
        root = Path(__file__).resolve().parents[2]
        facts = headers.read_build_facts(root)
        self.assertEqual(facts.problems, ())
        findings = headers.check_files(root, headers.collect_sources(root, []), facts)
        self.assertEqual([f"{headers.relative_name(root, f.path)}: {f.message}" for f in findings], [])


if __name__ == "__main__":
    unittest.main()
