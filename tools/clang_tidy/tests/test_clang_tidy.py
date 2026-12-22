# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import re
import shutil
import subprocess
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import clang_tidy


class ClangTidyTestBase(unittest.TestCase):
    """Creates a fake source tree and build tree with a compile database."""

    def setUp(self):
        temp_dir = TemporaryDirectory()
        self.addCleanup(temp_dir.cleanup)
        root = Path(temp_dir.name).resolve()
        self.repo = root / "mantid"
        self.build = root / "build"
        self.entries = []
        for name in (
            "Framework/Kernel/src/Logger.cpp",
            "Framework/Kernel/inc/MantidKernel/Logger.h",
            "Framework/Kernel/inc/MantidKernel/HeaderOnly.h",
            "Framework/Kernel/test/LoggerTest.h",
            "Framework/Kernel/test/Sub/NestedTest.h",
            "Framework/Kernel/test/TestHelper.cpp",
            "Framework/Json/test/JsonTest.h",
            "qt/widgets/common/src/Dialog.cpp",
            "qt/widgets/common/inc/MantidQtWidgets/Common/Dialog.h",
            "qt/widgets/common/test/DialogTest.h",
            "docs/readme.txt",
            "Framework/ICat/src/GSoap.cpp",
            "Framework/ICat/src/GSoapUser.cpp",
            "qt/widgets/common/src/QtPropertyBrowser/qtpropertybrowser.cpp",
        ):
            self.touch(self.repo / name)
        for name, target in (
            ("Framework/Kernel/src/Logger.cpp", "Kernel"),
            ("Framework/Kernel/test/TestHelper.cpp", "KernelTest"),
            ("qt/widgets/common/src/Dialog.cpp", "MantidQtWidgetsCommon"),
            ("Framework/ICat/src/GSoap.cpp", "ICat"),
            ("Framework/ICat/src/GSoapUser.cpp", "ICat"),
            ("qt/widgets/common/src/QtPropertyBrowser/qtpropertybrowser.cpp", "MantidQtWidgetsCommon"),
        ):
            self.add_entry(self.repo / name, target)
        for name, target in (
            ("Framework/Kernel/test/LoggerTest.cpp", "KernelTest"),
            ("Framework/Kernel/test/NestedTest.cpp", "KernelTest"),
            ("Framework/Kernel/test/KernelTest_runner.cpp", "KernelTest"),
            ("Framework/Json/JsonTest.cpp", "JsonTest"),
            ("qt/widgets/common/test/DialogTest.cpp", "MantidQtWidgetsCommonTest"),
            ("qt/widgets/common/moc_Dialog.cpp", "MantidQtWidgetsCommon"),
        ):
            self.touch(self.build / name)
            self.add_entry(self.build / name, target)
        self.add_entry(Path("/usr/src/external.cpp"), "External")
        self.units = clang_tidy.load_units(self.entries, self.repo, self.build)

    @staticmethod
    def touch(path):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.touch()

    def add_entry(self, file, target):
        output = self.build / "CMakeFiles" / f"{target}.dir" / (file.name + ".o")
        self.entries.append({"directory": str(self.build), "file": str(file), "output": str(output)})

    def path(self, name):
        return self.repo / name

    def sources(self, units):
        return sorted(unit.source.relative_to(self.repo).as_posix() for unit in units)


class LoadUnitsTest(ClangTidyTestBase):
    def test_kinds_and_sources(self):
        found = {unit.source.relative_to(self.repo).as_posix(): unit.kind for unit in self.units}
        self.assertEqual(
            found,
            {
                "Framework/Kernel/src/Logger.cpp": "source",
                "Framework/ICat/src/GSoapUser.cpp": "source",
                "Framework/Kernel/test/TestHelper.cpp": "test",
                "Framework/Kernel/test/LoggerTest.h": "test",
                "Framework/Kernel/test/Sub/NestedTest.h": "test",
                "Framework/Json/test/JsonTest.h": "test",
                "qt/widgets/common/src/Dialog.cpp": "source",
                "qt/widgets/common/test/DialogTest.h": "test",
            },
        )

    def test_runner_is_checked_for_test_header(self):
        unit = next(unit for unit in self.units if unit.source.name == "NestedTest.h")
        self.assertEqual(unit.file, self.build / "Framework/Kernel/test/NestedTest.cpp")
        self.assertEqual(unit.target, "KernelTest")

    def test_generated_and_external_files_are_dropped(self):
        files = {unit.file.name for unit in self.units}
        self.assertNotIn("moc_Dialog.cpp", files)
        self.assertNotIn("KernelTest_runner.cpp", files)
        self.assertNotIn("external.cpp", files)

    def test_committed_generated_and_third_party_code_is_dropped(self):
        files = {unit.file.name for unit in self.units}
        self.assertNotIn("GSoap.cpp", files)
        self.assertNotIn("qtpropertybrowser.cpp", files)
        self.assertIn("GSoapUser.cpp", files)  # a directory entry only matches inside that directory

    def test_excluded_entries_are_in_graphifyignore(self):
        graphifyignore = (clang_tidy.REPO_ROOT / ".graphifyignore").read_text().splitlines()
        for entry in clang_tidy.EXCLUDED:
            self.assertIn("/" + entry, graphifyignore)

    def test_target_from_output(self):
        self.assertEqual(
            clang_tidy.target_from_output("/b/qt/CMakeFiles/MantidQtWidgetsCommonQt6.dir/src/A.cpp.o"), "MantidQtWidgetsCommonQt6"
        )
        self.assertIsNone(clang_tidy.target_from_output("/b/A.cpp.o"))
        self.assertIsNone(clang_tidy.target_from_output(None))


class SelectTest(ClangTidyTestBase):
    def test_select_all_includes_qt_but_not_tests(self):
        selection = clang_tidy.select_all(self.units, self.repo)
        self.assertEqual(
            self.sources(selection.units),
            ["Framework/ICat/src/GSoapUser.cpp", "Framework/Kernel/src/Logger.cpp", "qt/widgets/common/src/Dialog.cpp"],
        )

    def test_select_all_with_tests(self):
        selection = clang_tidy.select_all(self.units, self.repo, tests=True)
        self.assertEqual(len(selection.units), len(self.units))

    def test_directory_with_tests(self):
        selection = clang_tidy.select_paths(self.units, [self.path("Framework/Kernel")], self.repo, tests=True)
        self.assertEqual(
            self.sources(selection.units),
            [
                "Framework/Kernel/src/Logger.cpp",
                "Framework/Kernel/test/LoggerTest.h",
                "Framework/Kernel/test/Sub/NestedTest.h",
                "Framework/Kernel/test/TestHelper.cpp",
            ],
        )

    def test_excluded_file_is_reported(self):
        path = self.path("Framework/ICat/src/GSoap.cpp")
        selection = clang_tidy.select_paths(self.units, [path], self.repo)
        self.assertEqual(selection.unchecked, [(path, clang_tidy.EXCLUDED_REASON)])
        selection = clang_tidy.select_changed(self.units, [path], [], self.repo)
        self.assertEqual(selection.unchecked, [(path, clang_tidy.EXCLUDED_REASON)])

    def test_directory_selects_sources_but_not_tests(self):
        selection = clang_tidy.select_paths(self.units, [self.path("Framework/Kernel")], self.repo)
        self.assertEqual(self.sources(selection.units), ["Framework/Kernel/src/Logger.cpp"])

    def test_repository_root_includes_qt_but_not_tests(self):
        selection = clang_tidy.select_paths(self.units, [self.repo], self.repo)
        self.assertEqual(
            self.sources(selection.units),
            ["Framework/ICat/src/GSoapUser.cpp", "Framework/Kernel/src/Logger.cpp", "qt/widgets/common/src/Dialog.cpp"],
        )

    def test_qt_directory(self):
        selection = clang_tidy.select_paths(self.units, [self.path("qt/widgets")], self.repo)
        self.assertEqual(self.sources(selection.units), ["qt/widgets/common/src/Dialog.cpp"])

    def test_tests_are_checked_when_named(self):
        selection = clang_tidy.select_paths(self.units, [self.path("Framework/Kernel/test")], self.repo)
        self.assertEqual(
            self.sources(selection.units),
            ["Framework/Kernel/test/LoggerTest.h", "Framework/Kernel/test/Sub/NestedTest.h", "Framework/Kernel/test/TestHelper.cpp"],
        )

    def test_single_test_header(self):
        selection = clang_tidy.select_paths(self.units, [self.path("qt/widgets/common/test/DialogTest.h")], self.repo)
        self.assertEqual(self.sources(selection.units), ["qt/widgets/common/test/DialogTest.h"])

    def test_header_is_checked_through_matching_source(self):
        selection = clang_tidy.select_paths(self.units, [self.path("Framework/Kernel/inc/MantidKernel/Logger.h")], self.repo)
        self.assertEqual(self.sources(selection.units), ["Framework/Kernel/src/Logger.cpp"])
        self.assertEqual(selection.unchecked, [])

    def test_header_without_matching_source_is_reported(self):
        header = self.path("Framework/Kernel/inc/MantidKernel/HeaderOnly.h")
        selection = clang_tidy.select_paths(self.units, [header], self.repo)
        self.assertEqual(selection.units, [])
        self.assertEqual([path for path, _ in selection.unchecked], [header])

    def test_file_outside_compile_database_is_reported(self):
        selection = clang_tidy.select_paths(self.units, [self.path("docs/readme.txt")], self.repo)
        self.assertEqual([path for path, _ in selection.unchecked], [self.path("docs/readme.txt")])

    def test_changed_files(self):
        changed = [
            self.path("Framework/Kernel/inc/MantidKernel/Logger.h"),
            self.path("Framework/Kernel/test/LoggerTest.h"),
            self.path("qt/widgets/common/src/Dialog.cpp"),
            self.path("Framework/Kernel/inc/MantidKernel/HeaderOnly.h"),
            self.path("docs/readme.txt"),
        ]
        selection = clang_tidy.select_changed(self.units, changed, [], self.repo)
        self.assertEqual(
            self.sources(selection.units),
            ["Framework/Kernel/src/Logger.cpp", "Framework/Kernel/test/LoggerTest.h", "qt/widgets/common/src/Dialog.cpp"],
        )
        self.assertEqual([path.name for path, _ in selection.unchecked], ["HeaderOnly.h"])

    def test_changed_files_within_paths(self):
        changed = [self.path("Framework/Kernel/src/Logger.cpp"), self.path("qt/widgets/common/src/Dialog.cpp")]
        selection = clang_tidy.select_changed(self.units, changed, [self.path("qt")], self.repo)
        self.assertEqual(self.sources(selection.units), ["qt/widgets/common/src/Dialog.cpp"])


class HeaderFilterTest(ClangTidyTestBase):
    def matches(self, selection, name):
        return re.search(selection.header_filter, self.path(name).as_posix()) is not None

    def test_source_file_shows_its_own_header(self):
        selection = clang_tidy.select_paths(self.units, [self.path("Framework/Kernel/src/Logger.cpp")], self.repo)
        self.assertTrue(self.matches(selection, "Framework/Kernel/inc/MantidKernel/Logger.h"))
        self.assertFalse(self.matches(selection, "Framework/Kernel/inc/MantidKernel/HeaderOnly.h"))
        self.assertFalse(self.matches(selection, "Framework/API/inc/MantidAPI/Logger.h"))

    def test_directory_shows_headers_below_it(self):
        selection = clang_tidy.select_paths(self.units, [self.path("Framework/Kernel")], self.repo)
        self.assertTrue(self.matches(selection, "Framework/Kernel/inc/MantidKernel/HeaderOnly.h"))
        self.assertFalse(self.matches(selection, "Framework/API/inc/MantidAPI/Algorithm.h"))

    def test_changed_shows_only_changed_headers(self):
        changed = [self.path("Framework/Kernel/inc/MantidKernel/Logger.h"), self.path("qt/widgets/common/src/Dialog.cpp")]
        selection = clang_tidy.select_changed(self.units, changed, [], self.repo)
        self.assertTrue(self.matches(selection, "Framework/Kernel/inc/MantidKernel/Logger.h"))
        self.assertFalse(self.matches(selection, "qt/widgets/common/inc/MantidQtWidgets/Common/Dialog.h"))

    def test_nothing_to_show(self):
        self.assertEqual(clang_tidy.header_filter([]), clang_tidy.MATCHES_NOTHING)

    def test_regex_escape(self):
        self.assertEqual(clang_tidy.regex_escape("/a.b/c++(1)"), r"/a\.b/c\+\+\(1\)")


class FindCompileDbTest(ClangTidyTestBase):
    def write_db(self, directory):
        directory.mkdir(parents=True, exist_ok=True)
        (directory / clang_tidy.COMPILE_DB).write_text("[]")
        return directory / clang_tidy.COMPILE_DB

    def test_build_dir_argument_comes_first(self):
        self.write_db(self.repo / "build")
        expected = self.write_db(self.build)
        self.assertEqual(clang_tidy.find_compile_db(self.repo, "../build", self.repo), expected)

    def test_link_in_source_tree_before_build(self):
        self.write_db(self.repo / "build")
        target = self.write_db(self.build)
        (self.repo / clang_tidy.COMPILE_DB).symlink_to(target)
        self.assertEqual(clang_tidy.find_compile_db(self.repo, None, self.repo), self.repo / clang_tidy.COMPILE_DB)

    def test_build_in_source_tree_last(self):
        expected = self.write_db(self.repo / "build")
        self.assertEqual(clang_tidy.find_compile_db(self.repo, None, self.repo), expected)

    def test_missing(self):
        with self.assertRaises(clang_tidy.UsageError):
            clang_tidy.find_compile_db(self.repo, None, self.repo)
        with self.assertRaises(clang_tidy.UsageError):
            clang_tidy.find_compile_db(self.repo, "nowhere", self.repo)


class SplitDiagnosticsTest(unittest.TestCase):
    def test_blocks_keep_excerpt_and_notes(self):
        output = (
            "/r/A.h:3:5: warning: first [check-a]\n"
            "    3 | int x;\n"
            "      |     ^\n"
            "/r/A.h:1:1: note: declared here\n"
            "/r/A.cpp:9:2: error: 'ui_A.h' file not found [clang-diagnostic-error]\n"
        )
        blocks = clang_tidy.split_diagnostics(output)
        self.assertEqual([(path, severity) for path, severity, _ in blocks], [("/r/A.h", "warning"), ("/r/A.cpp", "error")])
        self.assertIn("note: declared here", blocks[0][2])
        self.assertEqual(len(blocks[0][2].splitlines()), 4)


@unittest.skipIf(shutil.which("git") is None, "git is not available")
class ChangedFilesTest(unittest.TestCase):
    def setUp(self):
        temp_dir = TemporaryDirectory()
        self.addCleanup(temp_dir.cleanup)
        self.repo = Path(temp_dir.name).resolve()
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.email", "test@example.com")
        self.git("config", "user.name", "Test")
        for name in ("a.cpp", "b.cpp", "gone.cpp"):
            (self.repo / name).write_text("int x;\n")
        (self.repo / ".gitignore").write_text("ignored.cpp\n")
        self.git("add", ".")
        self.git("commit", "-q", "-m", "base")
        self.git("checkout", "-q", "-b", "feature")
        (self.repo / "a.cpp").write_text("int y;\n")
        self.git("commit", "-q", "-am", "change a")
        (self.repo / "b.cpp").write_text("int z;\n")  # uncommitted
        (self.repo / "gone.cpp").unlink()  # deleted
        (self.repo / "new.cpp").write_text("int n;\n")  # untracked
        (self.repo / "ignored.cpp").write_text("int i;\n")

    def git(self, *args):
        subprocess.run(["git", *args], cwd=self.repo, check=True, capture_output=True)

    def test_changed_since_branch_point(self):
        names = [path.name for path in clang_tidy.changed_files(self.repo, "main")]
        self.assertEqual(names, ["a.cpp", "b.cpp", "new.cpp"])

    def test_main_moving_on_does_not_add_files(self):
        self.git("checkout", "-q", "main")
        (self.repo / "other.cpp").write_text("int o;\n")
        self.git("add", "other.cpp")
        self.git("commit", "-q", "-m", "main moves on")
        self.git("checkout", "-q", "feature")
        self.assertNotIn("other.cpp", [path.name for path in clang_tidy.changed_files(self.repo, "main")])

    def test_default_base_without_upstream(self):
        self.assertEqual(clang_tidy.default_base(self.repo), "main")


if __name__ == "__main__":
    unittest.main()
