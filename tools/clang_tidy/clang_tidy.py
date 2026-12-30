#!/usr/bin/env python
# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
"""Run clang-tidy on Mantid's C++ code using the compile database of a build tree.

This is run by the ``tidy`` and ``tidy-static`` pixi tasks. Without paths it checks the hand-written sources, except the
unit tests. Unit tests are checked with --tests, or when they are named or changed. Generated files, including the
generated or third-party code committed to the repository (EXCLUDED), are never checked.
"""

from __future__ import annotations

import argparse
import collections
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from collections.abc import Iterable, Sequence
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
COMPILE_DB = "compile_commands.json"
SOURCE_SUFFIXES = frozenset({".c", ".cc", ".cpp", ".cxx"})
HEADER_SUFFIXES = frozenset({".h", ".hh", ".hpp", ".hxx", ".tcc"})
KIND_SOURCE, KIND_TEST = "source", "test"
# A clang diagnostic, e.g. "/path/File.cpp:12:3: warning: message [check-name]"
DIAGNOSTIC_RE = re.compile(r"^(?P<path>.+?):(?P<line>\d+):(?P<column>\d+): (?P<severity>warning|error): (?P<message>.*)$")
MATCHES_NOTHING = "^$"
# Generated or third-party code committed to the repository, relative to its root. Directories end with "/".
# These are the C++ entries of .graphifyignore and are never checked.
EXCLUDED = (
    "Framework/ICat/src/GSoap/",
    "Framework/ICat/inc/MantidICat/GSoap/",
    "Framework/ICat/src/ICat4/GSoapGenerated/",
    "Framework/ICat/inc/MantidICat/ICat4/GSoapGenerated/",
    "Framework/ICat/src/GSoap.cpp",
    "Framework/ICat/src/ICat4/ICat4GSoapGenerated.cpp",
    "Framework/LiveData/src/Kafka/private/Schema/",
    "qt/widgets/common/src/QtPropertyBrowser/",
    "qt/widgets/common/inc/MantidQtWidgets/Common/QtPropertyBrowser/",
    "qt/widgets/common/src/pixmaps.cpp",
)
EXCLUDED_REASON = "generated or third-party code"


class UsageError(Exception):
    """A problem with the arguments or the environment that should be reported without a traceback."""


@dataclass(frozen=True)
class Unit:
    """A translation unit that clang-tidy can check."""

    file: Path  # file given to clang-tidy, which is a generated CxxTest runner for unit tests
    source: Path  # file in the source tree that it represents, which is the test header for unit tests
    kind: str
    target: str | None  # CMake target that compiles it, for hints about generated files


@dataclass
class Selection:
    units: list[Unit]
    header_filter: str
    unchecked: list[tuple[Path, str]]  # files that were asked for but cannot be checked, with the reason


# --------------------------------------------------------------------------------------------------------------------
# Paths
# --------------------------------------------------------------------------------------------------------------------
def regex_escape(text: str) -> str:
    """Escape text for the POSIX extended regular expressions used by clang-tidy's header filters."""
    return re.sub(r"([.^$|()\[\]{}*+?\\])", r"\\\1", text)


def is_excluded(path: Path, repo: Path) -> bool:
    """Whether a file is generated or third-party code committed to the repository (see EXCLUDED)."""
    if not path.is_relative_to(repo):
        return False
    rel = path.relative_to(repo).as_posix()
    return any(rel == entry or (entry.endswith("/") and rel.startswith(entry)) for entry in EXCLUDED)


def excluded_patterns(repo: Path) -> list[str]:
    """Header filter patterns for EXCLUDED."""
    return [regex_escape((repo / entry).as_posix()) + ("/" if entry.endswith("/") else "$") for entry in EXCLUDED]


def find_compile_db(repo: Path, build_dir: str | None, cwd: Path) -> Path:
    """Locate compile_commands.json from -p, then the link in the source tree, then build/."""
    if build_dir:
        candidate = (cwd / build_dir).resolve() / COMPILE_DB
        if not candidate.is_file():
            raise UsageError(f"{candidate} does not exist. Configure the build tree with CMake first.")
        return candidate
    for candidate in (repo / COMPILE_DB, repo / "build" / COMPILE_DB):
        if candidate.is_file():
            return candidate
    raise UsageError(
        f"Could not find {COMPILE_DB}. Pass the build tree with -p <dir>, "
        f"or configure it with -DLINK_COMPILE_COMMANDS=ON to link {COMPILE_DB} into {repo}."
    )


def target_from_output(output: str | None) -> str | None:
    """The CMake target that writes an object file, from a path like .../CMakeFiles/<target>.dir/src/Foo.cpp.o"""
    if output:
        match = re.search(r"CMakeFiles[/\\]([^/\\]+)\.dir[/\\]", output)
        if match:
            return match.group(1)
    return None


def test_dir_parts(parts: Sequence[str]) -> tuple[str, ...] | None:
    """Path components up to and including the last 'test' directory, or None if there is no 'test' directory."""
    for index in range(len(parts) - 1, -1, -1):
        if parts[index] == "test":
            return tuple(parts[: index + 1])
    return None


def index_test_headers(repo: Path, test_dirs: Iterable[tuple[str, ...]]) -> dict[tuple[tuple[str, ...], str], Path]:
    """Map (test directory, header stem) to the header for every header below the given test directories."""
    index: dict[tuple[tuple[str, ...], str], Path] = {}
    for test_dir in set(test_dirs):
        root = repo.joinpath(*test_dir)
        if not root.is_dir():
            continue
        for header in sorted(root.rglob("*.h")):
            index.setdefault((test_dir, header.stem), header)
    return index


# --------------------------------------------------------------------------------------------------------------------
# Compile database
# --------------------------------------------------------------------------------------------------------------------
def kind_of(source: Path, repo: Path) -> str:
    return KIND_TEST if "test" in source.relative_to(repo).parts else KIND_SOURCE


def load_units(entries: Sequence[dict], repo: Path, build: Path) -> list[Unit]:
    """Turn compile database entries into units, dropping generated files and anything outside the source tree.

    Generated or third-party code committed to the repository (EXCLUDED) is dropped as well.

    CxxTest runners are generated in the build tree as <build>/<lib>/test/FooTest.cpp from a header somewhere below
    <repo>/<lib>/test/ (sometimes in a subdirectory). They are kept and represent their header.
    """
    runners: list[tuple[Path, tuple[str, ...], str | None]] = []
    units: list[Unit] = []
    for entry in entries:
        file = Path(entry["directory"], entry["file"]).resolve()
        target = target_from_output(entry.get("output"))
        if file.is_relative_to(build):
            rel = file.relative_to(build)
            if file.suffix in SOURCE_SUFFIXES and file.stem.endswith("Test"):
                test_dir = test_dir_parts(rel.parts[:-1]) or (*rel.parts[:-1], "test")
                runners.append((file, test_dir, target))
        elif file.is_relative_to(repo) and not is_excluded(file, repo):
            units.append(Unit(file, file, kind_of(file, repo), target))
    headers = index_test_headers(repo, (test_dir for _, test_dir, _ in runners))
    for file, test_dir, target in runners:
        header = headers.get((test_dir, file.stem))
        if header is not None:
            units.append(Unit(file, header, KIND_TEST, target))
    return units


def read_compile_db(path: Path) -> tuple[list[dict], Path]:
    """Entries of the compile database and the build tree they belong to."""
    entries = json.loads(path.read_text(encoding="utf-8"))
    directories = collections.Counter(entry["directory"] for entry in entries)
    if not directories:
        raise UsageError(f"{path} has no entries")
    return entries, Path(directories.most_common(1)[0][0]).resolve()


# --------------------------------------------------------------------------------------------------------------------
# Selecting what to check
# --------------------------------------------------------------------------------------------------------------------
def library_root(path: Path, repo: Path) -> Path:
    """The library a file belongs to: the directory above its last inc/ or src/, or its own directory."""
    parts = path.relative_to(repo).parts
    for index in range(len(parts) - 2, -1, -1):
        if parts[index] in ("inc", "src"):
            return repo.joinpath(*parts[:index])
    return path.parent


def matching_source(header: Path, units: Sequence[Unit], repo: Path) -> Unit | None:
    """The unit for the .cpp with the same name as a header in the same library, preferring files in src/."""
    root = library_root(header, repo)
    candidates = [
        unit
        for unit in units
        if unit.source.stem == header.stem and unit.source.suffix in SOURCE_SUFFIXES and unit.source.is_relative_to(root)
    ]
    candidates.sort(key=lambda unit: ("src" not in unit.source.parts, len(unit.source.parts), str(unit.source)))
    return candidates[0] if candidates else None


def is_named(unit: Unit, path: Path, repo: Path, tests: bool = False) -> bool:
    """Whether a path given on the command line selects a unit.

    Unit tests are only selected with --tests, or when the path is in a test directory.
    """
    if not unit.source.is_relative_to(path):
        return False
    return unit.kind != KIND_TEST or tests or "test" in path.relative_to(repo).parts


def header_filter(patterns: Iterable[str]) -> str:
    patterns = sorted(set(patterns))
    return "^(" + "|".join(patterns) + ")" if patterns else MATCHES_NOTHING


def own_headers_pattern(source: Path, repo: Path) -> str:
    """Headers with the same name as a source file in the same library."""
    root = library_root(source, repo)
    suffixes = "|".join(sorted(suffix[1:] for suffix in HEADER_SUFFIXES))
    return f"{regex_escape(root.as_posix())}/(.*/)?{regex_escape(source.stem)}\\.({suffixes})$"


def _add(selected: dict[Path, Unit], unit: Unit) -> None:
    selected.setdefault(unit.file, unit)


def select_all(units: Sequence[Unit], repo: Path, tests: bool = False) -> Selection:
    """Everything, without the unit tests unless tests is set."""
    chosen = [unit for unit in units if tests or unit.kind == KIND_SOURCE]
    return Selection(chosen, header_filter([regex_escape(repo.as_posix()) + "/"]), [])


def select_paths(units: Sequence[Unit], paths: Sequence[Path], repo: Path, tests: bool = False) -> Selection:
    selected: dict[Path, Unit] = {}
    patterns: list[str] = []
    unchecked: list[tuple[Path, str]] = []
    by_source = {unit.source: unit for unit in units}
    for path in paths:
        if path.is_dir():
            patterns.append(regex_escape(path.as_posix()) + "/")
            for unit in units:
                if is_named(unit, path, repo, tests):
                    _add(selected, unit)
        elif is_excluded(path, repo):
            unchecked.append((path, EXCLUDED_REASON))
        elif path in by_source:  # a source file or a unit test header
            _add(selected, by_source[path])
            patterns.append(regex_escape(path.as_posix()) + "$")
            if path.suffix in SOURCE_SUFFIXES:
                patterns.append(own_headers_pattern(path, repo))
        elif path.suffix in HEADER_SUFFIXES:
            patterns.append(regex_escape(path.as_posix()) + "$")
            unit = matching_source(path, units, repo)
            if unit is None:
                unchecked.append((path, "no matching .cpp to check it through"))
            else:
                _add(selected, unit)
        else:
            unchecked.append((path, "not in the compile database"))
    return Selection(list(selected.values()), header_filter(patterns), unchecked)


def select_changed(units: Sequence[Unit], changed: Sequence[Path], within: Sequence[Path], repo: Path) -> Selection:
    """Changed files, optionally limited to the given paths. Headers are checked through their matching .cpp."""
    selected: dict[Path, Unit] = {}
    patterns: list[str] = []
    unchecked: list[tuple[Path, str]] = []
    by_source = {unit.source: unit for unit in units}
    for path in changed:
        if within and not any(path == limit or path.is_relative_to(limit) for limit in within):
            continue
        if path.suffix not in SOURCE_SUFFIXES | HEADER_SUFFIXES:
            continue
        if is_excluded(path, repo):
            unchecked.append((path, EXCLUDED_REASON))
            continue
        if path.suffix in HEADER_SUFFIXES:
            patterns.append(regex_escape(path.as_posix()) + "$")
        if path in by_source:
            _add(selected, by_source[path])
        elif path.suffix in HEADER_SUFFIXES:
            unit = matching_source(path, units, repo)
            if unit is None:
                unchecked.append((path, "no matching .cpp to check it through"))
            else:
                _add(selected, unit)
        else:
            unchecked.append((path, "not in the compile database"))
    return Selection(list(selected.values()), header_filter(patterns), unchecked)


# --------------------------------------------------------------------------------------------------------------------
# git
# --------------------------------------------------------------------------------------------------------------------
def git(repo: Path, *args: str) -> str:
    result = subprocess.run(["git", *args], cwd=repo, capture_output=True, text=True, check=False)
    if result.returncode != 0:
        raise UsageError(f"git {' '.join(args)} failed: {result.stderr.strip()}")
    return result.stdout


def default_base(repo: Path) -> str:
    """The branch that local main tracks, or main if it does not track one."""
    try:
        return git(repo, "rev-parse", "--abbrev-ref", "--symbolic-full-name", "main@{upstream}").strip()
    except UsageError:
        return "main"


def changed_files(repo: Path, base: str) -> list[Path]:
    """Files changed since the branch point with base, including uncommitted changes and untracked files."""
    branch_point = git(repo, "merge-base", base, "HEAD").strip()
    names = git(repo, "diff", "--name-only", "--diff-filter=d", "-z", branch_point).split("\0")
    names += git(repo, "ls-files", "--others", "--exclude-standard", "-z").split("\0")
    return sorted({(repo / name).resolve() for name in names if name})


# --------------------------------------------------------------------------------------------------------------------
# Running clang-tidy
# --------------------------------------------------------------------------------------------------------------------
def split_diagnostics(output: str) -> list[tuple[str, str, str]]:
    """Split clang-tidy output into (path, severity, text) for each diagnostic with its source excerpt and notes."""
    blocks: list[tuple[str, str, list[str]]] = []
    for line in output.splitlines():
        match = DIAGNOSTIC_RE.match(line)
        if match:
            blocks.append((match.group("path"), match.group("severity"), [line]))
        elif blocks:
            blocks[-1][2].append(line)
    return [(path, severity, "\n".join(lines)) for path, severity, lines in blocks]


def run_unit(command: list[str]) -> tuple[int, str, str]:
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    return result.returncode, result.stdout, result.stderr


def clang_tidy_command(
    clang_tidy: str, unit: Unit, db_dir: Path, config_file: Path, filter_regex: str, exclude: str, fixes: Path | None
) -> list[str]:
    command = [clang_tidy, f"-p={db_dir}", f"--config-file={config_file}", f"--header-filter={filter_regex}"]
    command += [f"--exclude-header-filter={exclude}", "--quiet"]
    if fixes is not None:
        command.append(f"--export-fixes={fixes}")
    command.append(str(unit.file))
    return command


def tool(name: str) -> str:
    path = shutil.which(name)
    if path is None:
        raise UsageError(f"{name} was not found. Run this through pixi, e.g. 'pixi run tidy'.")
    return path


def check(
    selection: Selection,
    db_dir: Path,
    build: Path,
    repo: Path,
    config_file: Path,
    jobs: int,
    fix: bool,
    verbose: bool,
) -> int:
    clang_tidy = tool("clang-tidy")
    apply_replacements = tool("clang-apply-replacements") if fix else None
    # Generated code, third-party headers, and generated or third-party code committed to the repository
    exclude = header_filter(
        [regex_escape(build.as_posix()) + "/", regex_escape((repo / ".pixi").as_posix()) + "/", *excluded_patterns(repo)]
    )
    hidden = re.compile(exclude)
    missing = [unit for unit in selection.units if not unit.file.exists()]
    units = [unit for unit in selection.units if unit.file.exists()]
    seen: set[str] = set()
    warnings = errors = failures = 0
    needs_build: dict[str, set[str]] = collections.defaultdict(set)

    with tempfile.TemporaryDirectory(prefix="mantid-clang-tidy-") as fixes_dir:
        commands = {}
        for number, unit in enumerate(units):
            fixes = Path(fixes_dir, f"{number}.yaml") if fix else None
            commands[unit] = clang_tidy_command(clang_tidy, unit, db_dir, config_file, selection.header_filter, exclude, fixes)
        with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
            futures = {pool.submit(run_unit, command): unit for unit, command in commands.items()}
            for future in as_completed(futures):
                unit = futures[future]
                returncode, stdout, stderr = future.result()
                if verbose:
                    print(" ".join(commands[unit]), file=sys.stderr)
                    if stderr.strip():
                        print(stderr.rstrip(), file=sys.stderr)
                for path, severity, text in split_diagnostics(stdout):
                    if text in seen or (severity == "warning" and hidden.search(Path(path).as_posix()) is not None):
                        # Repeated from a header already reported, or a warning in generated or third-party code. The
                        # header filters do not stop clang-analyzer reporting paths that end in third-party headers.
                        continue
                    seen.add(text)
                    print(text, flush=True)
                    if severity == "error":
                        errors += 1
                        # Compile errors usually mean that generated files are missing or out of date
                        if unit.target:
                            needs_build[unit.target].add(str(unit.source.relative_to(repo)))
                    else:
                        warnings += 1
                if returncode != 0 and not stdout.strip():
                    failures += 1
                    print(f"clang-tidy failed on {unit.file}:\n{stderr.rstrip()}", file=sys.stderr)
        if apply_replacements is not None and any(Path(fixes_dir).iterdir()):
            subprocess.run([apply_replacements, "--format", "--style=file", fixes_dir], check=False)

    for unit in missing:
        if unit.target:
            needs_build[unit.target].add(str(unit.source.relative_to(repo)))
    report(selection, repo, len(units), warnings, errors, failures, missing, needs_build)
    return 1 if warnings or errors or failures or missing else 0


def report(
    selection: Selection,
    repo: Path,
    checked: int,
    warnings: int,
    errors: int,
    failures: int,
    missing: Sequence[Unit],
    needs_build: dict[str, set[str]],
) -> None:
    out = sys.stderr
    for path, reason in selection.unchecked:
        print(f"Not checked: {path.relative_to(repo) if path.is_relative_to(repo) else path} ({reason})", file=out)
    if missing:
        print(f"Not checked: {len(missing)} generated file(s) do not exist yet", file=out)
    if needs_build:
        print("Generated files are missing or out of date, or the code does not compile. Build these targets:", file=out)
        for target in sorted(needs_build):
            print(f"  ninja {target}    # for {', '.join(sorted(needs_build[target])[:3])}", file=out)
    summary = f"Checked {checked} file(s): {warnings} warning(s), {errors} error(s)"
    if failures:
        summary += f", clang-tidy failed on {failures} file(s)"
    print(summary, file=out)


# --------------------------------------------------------------------------------------------------------------------
# Command line
# --------------------------------------------------------------------------------------------------------------------
def parse_args(argv: Sequence[str] | None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        prog="pixi run tidy | pixi run tidy-static",
        description=__doc__.split("\n\n")[0],
        epilog="Paths are relative to the directory pixi was run from. Unit tests are only checked with --tests, when "
        "named (a path containing a test/ directory, or a test file), or with --changed.",
    )
    parser.add_argument("paths", nargs="*", help="files or directories to check")
    parser.add_argument("--changed", action="store_true", help="check files changed since the branch point")
    parser.add_argument("--base", help="branch to find the branch point with (default: the branch main tracks)")
    parser.add_argument("-p", "--build-dir", help="build tree containing compile_commands.json")
    parser.add_argument("--config-file", default=".clang-tidy", help="clang-tidy configuration, relative to the repository")
    parser.add_argument("--fix", action="store_true", help="apply the fixes suggested by the checks")
    parser.add_argument("--tests", action="store_true", help="include unit tests when checking paths or everything")
    parser.add_argument("--all-headers", action="store_true", help="show warnings from every Mantid header")
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 1, help="number of parallel jobs")
    parser.add_argument("-v", "--verbose", action="store_true", help="show clang-tidy commands and summaries")
    args = parser.parse_args(argv)
    if args.base and not args.changed:
        parser.error("--base requires --changed")
    return args


def resolve_paths(paths: Sequence[str], cwd: Path, repo: Path) -> list[Path]:
    resolved = []
    for name in paths:
        path = (cwd / name).resolve()
        if not path.exists():
            raise UsageError(f"{name} does not exist")
        if not path.is_relative_to(repo):
            raise UsageError(f"{name} is outside {repo}")
        resolved.append(path)
    return resolved


def main(argv: Sequence[str] | None = None) -> int:
    args = parse_args(argv)
    cwd = Path(os.environ.get("INIT_CWD", os.getcwd()))  # pixi runs tasks from the repository root
    repo = REPO_ROOT
    try:
        db_path = find_compile_db(repo, args.build_dir, cwd)
        entries, build = read_compile_db(db_path)
        units = load_units(entries, repo, build)
        paths = resolve_paths(args.paths, cwd, repo)
        if args.changed:
            selection = select_changed(units, changed_files(repo, args.base or default_base(repo)), paths, repo)
        elif paths:
            selection = select_paths(units, paths, repo, args.tests)
        else:
            selection = select_all(units, repo, args.tests)
        if args.all_headers:
            selection.header_filter = header_filter([regex_escape(repo.as_posix()) + "/"])
        # Always pass the configuration: clang-tidy would not find it for CxxTest runners outside the source tree
        config_file = (repo / args.config_file).resolve()
        if not config_file.is_file():
            raise UsageError(f"{config_file} does not exist")
        if not selection.units:
            report(selection, repo, 0, 0, 0, 0, [], {})
            return 1 if selection.unchecked else 0
        return check(selection, db_path.resolve().parent, build, repo, config_file, args.jobs, args.fix, args.verbose)
    except UsageError as error:
        print(f"error: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
