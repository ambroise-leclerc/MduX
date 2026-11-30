#!/usr/bin/env python3
"""Fails when a C++ file does not open with the `//` header CONTRIBUTING.md defines.

Host-only tool (ADR-004): standard library only, no third-party dependencies.

Issue #406 replaced the file-level Doxygen block (`/** @file ... @brief ... */`) with a fixed header
written in plain `//` lines, in the shape WebFront uses. The block said *what* a file is; the header
also says, in a fixed place and a closed vocabulary, what an agent or a new contributor has to know
*before* editing it - its trust zone, whether it may allocate or throw, what to read first:

    // SPDX-License-Identifier: EUPL-1.2
    // Author: <author of the commit that added the file>
    // Created: <date of that commit, YYYY-MM-DD>
    //
    // MduX — <module name, or the directory for a non-module file>
    // Role: <the file's exact responsibility, in one sentence>
    // Zone: <governed|adapter|host-tool|test|example> | Alloc: <none|init-only|unrestricted> | Throws: <never|allowed>
    // Compliance: <ADR or other reference>          (zero or more lines)
    // LLM: <how to read or modify this file>
    //
    // <optional free prose, still in // lines>

`Role`, `Compliance` and `LLM` may continue on following lines indented by two spaces or more.

## What it checks

- the header is the first lines of the file, every field present, in order;
- the licence is exactly `EUPL-1.2`, `Author:` is not empty, `Created:` is a real ISO date;
- `Zone`, `Alloc` and `Throws` take a value from their closed vocabulary;
- no `///` or `//!` anywhere in the leading comment: those *are* Doxygen comments, and would
  attach the header to the next declaration - the failure #180 measured with the old block;
- no line of the leading comment ends in a backslash: that splices the next line into the comment
  (a shell continuation in copied prose did, and GCC's `-Werror=comment` stopped the build);
- no file-level `/**` block: none directly after the header, and no `@file` tag anywhere;
- no `Role` or `LLM` text copied verbatim from another file.

And, where the build can answer, that the header agrees with it - a field contradicting the build is
worse than a missing one:

- the subsystem names the C++ module the file declares, or its directory when it declares none;
- `Zone` is `governed` exactly for `MduXCore`'s sources and `adapter` for `MduX`'s, both read from
  the root `CMakeLists.txt`; files under `tools/` and `recipes/` are `host-tool`, under `tests/`
  `test`, under `examples/` `example`;
- a governed file says `Throws: never` (`governed.noThrow.symbolScan` checks every `MduXCore`
  object), and one whose objects a `noheap` symbol scan covers says `Alloc: none` (the
  `$<FILTER:$<TARGET_OBJECTS:MduXCore>,INCLUDE,...>` lists in `tests/CMakeLists.txt`).

It does not check `Author` and `Created` against git: CI checks out one commit, so the history that
would answer is not there. Those two lines are written once, when the file is added, and never move.

Usage:
    python3 tools/docs-lint/check_file_headers.py [--repo-root PATH] [paths...]

Exit status 0 when every scanned file conforms, 1 otherwise.
"""
from __future__ import annotations

import argparse
import datetime
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

# The extensions CONTRIBUTING.md declares this project uses: `.hpp` for headers, `.cpp` for sources,
# `.cppm` for module interfaces. `.h` is deliberately not here - a `.h` in this tree would be a
# naming violation, and listing it would quietly bless it as a project extension.
SOURCE_SUFFIXES = (".cpp", ".cppm", ".hpp")

# Where MduX's own C++ lives. `_deps` holds fetched dependencies and `fixtures` holds inputs that
# are not this project's to annotate; `CMakeFiles` is a build tree configured inside the source
# tree (an example built on its own). None of them is scanned.
SCAN_ROOTS = ("include", "src", "tools", "tests", "examples", "recipes")
SKIP_DIRECTORY_NAMES = {"_deps", "__pycache__", "fixtures", "CMakeFiles"}

LICENCE = "EUPL-1.2"
PROJECT = "MduX"
ZONES = ("governed", "adapter", "host-tool", "test", "example")
ALLOCS = ("none", "init-only", "unrestricted")
THROWS = ("never", "allowed")

# Zone by top-level directory, for the trees whose zone does not depend on a CMake target.
DIRECTORY_ZONES = {"tools": "host-tool", "recipes": "host-tool", "tests": "test", "examples": "example"}

FIELD_PATTERN = re.compile(r"^// ([A-Za-z-]+): ?(.*)$")
CONTINUATION_PATTERN = re.compile(r"^//  +\S")
SUBSYSTEM_PATTERN = re.compile(rf"^// {PROJECT} — (\S.*)$")
POLICY_PATTERN = re.compile(r"^// Zone: (\S+) \| Alloc: (\S+) \| Throws: (\S+)$")
DOXYGEN_LINE_PATTERN = re.compile(r"^\s*//[/!]")
MODULE_PATTERN = re.compile(r"^\s*(?:export\s+)?module\s+([A-Za-z_][\w.]*(?::[\w.]+)?)\s*;", re.MULTILINE)
FILE_TAG_PATTERN = re.compile(r"^\s*\*?\s*[@\\]file\b", re.MULTILINE)


@dataclass(frozen=True)
class Finding:
    path: Path
    message: str


@dataclass(frozen=True)
class Header:
    """The parsed fields of one file's header."""

    author: str
    created: str
    subsystem: str
    role: str
    zone: str
    alloc: str
    throws: str
    compliance: tuple[str, ...]
    llm: str


@dataclass(frozen=True)
class BuildFacts:
    """What the build says about a file, read from the CMake lists rather than restated here."""

    governed: frozenset[str] = frozenset()
    adapter: frozenset[str] = frozenset()
    noheap_filters: tuple[str, ...] = ()
    problems: tuple[str, ...] = field(default_factory=tuple)

    def expected_zone(self, relative: str) -> str | None:
        if relative in self.governed:
            return "governed"
        if relative in self.adapter:
            return "adapter"
        return DIRECTORY_ZONES.get(relative.split("/", 1)[0])

    def scanned_for_noheap(self, relative: str) -> bool:
        # The filters match object paths, which mirror the source path under the target's object
        # directory: `.../MduXCore.dir/src/ml/Kernels.cpp.o` is selected by `/ml/`.
        return relative in self.governed and any(pattern in "/" + relative for pattern in self.noheap_filters)


def _target_sources(cmake: str, target: str) -> frozenset[str] | None:
    match = re.search(rf"target_sources\(\s*{re.escape(target)}\s(.*?)\n\)", cmake, re.DOTALL)
    if match is None:
        return None
    return frozenset(re.findall(r"((?:include|src)/\S+?\.(?:cppm|cpp|hpp))\b", match.group(1)))


def read_build_facts(root: Path) -> BuildFacts:
    """Reads target membership and the `noheap` scan filters from the CMake lists under `root`."""
    problems: list[str] = []
    root_cmake = root / "CMakeLists.txt"
    tests_cmake = root / "tests" / "CMakeLists.txt"
    cmake = root_cmake.read_text(encoding="utf-8") if root_cmake.is_file() else ""
    governed = _target_sources(cmake, "MduXCore")
    adapter = _target_sources(cmake, "MduX")
    if governed is None:
        problems.append("cannot find target_sources(MduXCore ...) in CMakeLists.txt; Zone cannot be checked")
    if adapter is None:
        problems.append("cannot find target_sources(MduX ...) in CMakeLists.txt; Zone cannot be checked")
    tests = tests_cmake.read_text(encoding="utf-8") if tests_cmake.is_file() else ""
    filters = tuple(re.findall(r"\$<FILTER:\$<TARGET_OBJECTS:MduXCore>,INCLUDE,([^>]+)>", tests))
    if not filters:
        problems.append("cannot find the noheap object filters in tests/CMakeLists.txt; Alloc cannot be checked")
    return BuildFacts(governed or frozenset(), adapter or frozenset(), filters, tuple(problems))


def leading_comment(lines: list[str]) -> list[str]:
    """The run of `//` lines the file opens with."""
    run: list[str] = []
    for line in lines:
        if not line.lstrip().startswith("//"):
            break
        run.append(line.rstrip())
    return run


def _take_field(lines: list[str], index: int, name: str) -> tuple[str | None, int]:
    """Reads `// <name>: value` at `index`, plus any continuation lines; returns (value, next index)."""
    if index >= len(lines):
        return None, index
    match = FIELD_PATTERN.match(lines[index])
    if match is None or match.group(1) != name:
        return None, index
    parts = [match.group(2).strip()]
    index += 1
    while index < len(lines) and CONTINUATION_PATTERN.match(lines[index]):
        parts.append(lines[index][2:].strip())
        index += 1
    return " ".join(part for part in parts if part), index


def parse_header(path: Path, text: str) -> tuple[Header | None, list[Finding]]:
    """Parses the header at the top of `text`, reporting every way it departs from the shape."""
    lines = text.splitlines()
    comment = leading_comment(lines)
    findings: list[Finding] = []

    def fail(message: str) -> tuple[None, list[Finding]]:
        findings.append(Finding(path, message))
        return None, findings

    for line in comment:
        if DOXYGEN_LINE_PATTERN.match(line):
            findings.append(
                Finding(path, f"carries a Doxygen comment ('{line.strip()[:3]}') in its header; use plain '//'")
            )
            break

    for number, line in enumerate(comment, start=1):
        if line.endswith("\\"):
            findings.append(
                Finding(path, f"ends header line {number} with a backslash, which continues the comment onto the next line")
            )

    if not comment:
        if text.lstrip().startswith("/**"):
            return fail("opens with a file-level '/**' block; the header is written in '//' lines (#406)")
        return fail("has no '//' file header; it must open with '// SPDX-License-Identifier: EUPL-1.2'")

    expected_licence = f"// SPDX-License-Identifier: {LICENCE}"
    if comment[0] != expected_licence:
        return fail(f"must open with '{expected_licence}'")

    author, index = _take_field(comment, 1, "Author")
    if not author:
        return fail("needs a non-empty '// Author:' line second")
    created, index = _take_field(comment, index, "Created")
    if created is None:
        return fail("needs a '// Created: YYYY-MM-DD' line after Author")
    try:
        if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", created):
            raise ValueError(created)
        datetime.date.fromisoformat(created)
    except ValueError:
        return fail(f"has Created '{created}', which is not a YYYY-MM-DD date")
    if index >= len(comment) or comment[index] != "//":
        return fail("needs a bare '//' line after Created")
    index += 1

    if index >= len(comment) or (subsystem_match := SUBSYSTEM_PATTERN.match(comment[index])) is None:
        return fail(f"needs a '// {PROJECT} — <module or subsystem>' line after the blank '//' line")
    subsystem = subsystem_match.group(1).strip()
    index += 1

    role, index = _take_field(comment, index, "Role")
    if not role:
        return fail("needs a non-empty '// Role:' line after the subsystem")

    if index >= len(comment) or (policy := POLICY_PATTERN.match(comment[index])) is None:
        return fail("needs '// Zone: <zone> | Alloc: <alloc> | Throws: <throws>' after Role")
    zone, alloc, throws = policy.groups()
    index += 1
    for name, value, allowed in (("Zone", zone, ZONES), ("Alloc", alloc, ALLOCS), ("Throws", throws, THROWS)):
        if value not in allowed:
            findings.append(Finding(path, f"has {name} '{value}'; it must be one of {', '.join(allowed)}"))

    compliance: list[str] = []
    while True:
        entry, after = _take_field(comment, index, "Compliance")
        if entry is None:
            break
        if not entry:
            findings.append(Finding(path, "has an empty '// Compliance:' line"))
        compliance.append(entry)
        index = after

    llm, index = _take_field(comment, index, "LLM")
    if not llm:
        return fail("needs a non-empty '// LLM:' line after Zone (and any Compliance lines)")
    if index < len(comment) and comment[index] != "//":
        return fail(f"has '{comment[index].strip()[:40]}' after LLM; separate any prose with a bare '//' line")

    rest = lines[len(comment):]
    following = next((line.strip() for line in rest if line.strip()), "")
    if following.startswith("/**") and FILE_TAG_PATTERN.search(text) is None:
        findings.append(Finding(path, "follows its header with a '/**' block; the file-level block is retired (#406)"))
    if FILE_TAG_PATTERN.search(text):
        findings.append(Finding(path, "carries an @file tag; the file-level Doxygen block is retired (#406)"))

    return Header(author, created, subsystem, role, zone, alloc, throws, tuple(compliance), llm), findings


def relative_name(root: Path, path: Path) -> str:
    try:
        return path.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        return path.as_posix()


def check_against_build(path: Path, relative: str, text: str, header: Header, facts: BuildFacts) -> list[Finding]:
    """Every header field the build contradicts."""
    findings: list[Finding] = []

    module = MODULE_PATTERN.search(text)
    expected_subsystem = module.group(1) if module else str(Path(relative).parent.as_posix())
    if header.subsystem != expected_subsystem:
        what = "the module it declares" if module else "its directory, since it declares no module"
        findings.append(Finding(path, f"names '{header.subsystem}'; it must name '{expected_subsystem}', {what}"))

    zone = facts.expected_zone(relative)
    if zone is None:
        findings.append(
            Finding(path, "is in neither MduXCore's nor MduX's target_sources(), so its Zone cannot be checked")
        )
    elif header.zone != zone:
        findings.append(Finding(path, f"says Zone '{header.zone}'; the build puts it in '{zone}'"))

    if zone == "governed" and header.throws != "never":
        findings.append(Finding(path, "is governed and must say 'Throws: never' (governed.noThrow.symbolScan)"))
    if facts.scanned_for_noheap(relative) and header.alloc != "none":
        findings.append(Finding(path, "is covered by a noheap symbol scan and must say 'Alloc: none'"))
    return findings


def check_text(path: Path, text: str, relative: str | None = None, facts: BuildFacts | None = None) -> list[Finding]:
    """Every way `text`'s header departs from the documented shape (and from `facts`, when given)."""
    header, findings = parse_header(path, text)
    if header is not None and facts is not None:
        findings.extend(check_against_build(path, relative or path.as_posix(), text, header, facts))
    return findings


def check_files(root: Path, sources: list[Path], facts: BuildFacts) -> list[Finding]:
    """Checks every file, then the cross-file rule: no Role or LLM text copied between files."""
    findings: list[Finding] = []
    seen: dict[tuple[str, str], Path] = {}
    for source in sources:
        text = source.read_text(encoding="utf-8", errors="replace")
        relative = relative_name(root, source)
        header, parsed = parse_header(source, text)
        findings.extend(parsed)
        if header is None:
            continue
        findings.extend(check_against_build(source, relative, text, header, facts))
        for name, value in (("Role", header.role), ("LLM", header.llm)):
            key = (name, value)
            if key in seen:
                findings.append(
                    Finding(source, f"copies its {name} line from {relative_name(root, seen[key])}; write one for this file")
                )
            else:
                seen[key] = source
    return findings


def collect_sources(root: Path, paths: list[str]) -> list[Path]:
    """The files to scan: the ones named, or every C++ source under the scan roots."""
    if paths:
        return [Path(entry) if Path(entry).is_absolute() else root / entry for entry in paths]

    found: list[Path] = []
    for scan_root in SCAN_ROOTS:
        base = root / scan_root
        if not base.is_dir():
            continue
        for candidate in sorted(base.rglob("*")):
            if candidate.suffix not in SOURCE_SUFFIXES or not candidate.is_file():
                continue
            if SKIP_DIRECTORY_NAMES.intersection(candidate.relative_to(root).parts):
                continue
            found.append(candidate)
    return found


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=Path(__file__).resolve().parents[2],
        help="repository root (default: inferred from this script's location)",
    )
    parser.add_argument("paths", nargs="*", help="files to check (default: every C++ source in the tree)")
    args = parser.parse_args(argv)
    root: Path = args.repo_root

    facts = read_build_facts(root)
    sources = collect_sources(root, args.paths)
    findings = [Finding(root / "CMakeLists.txt", problem) for problem in facts.problems]
    findings.extend(check_files(root, sources, facts))

    if findings:
        for finding in findings:
            print(f"mdux-file-headers: {relative_name(root, finding.path)}: {finding.message}", file=sys.stderr)
        print(f"mdux-file-headers: {len(findings)} finding(s)", file=sys.stderr)
        print("mdux-file-headers: the header and its vocabularies are in CONTRIBUTING.md, 'File header'", file=sys.stderr)
        return 1

    print(f"mdux-file-headers: OK ({len(sources)} sources checked)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
