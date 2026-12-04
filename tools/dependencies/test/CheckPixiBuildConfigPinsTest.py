# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import io
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from tempfile import TemporaryDirectory
from textwrap import dedent
from unittest import mock

import check_pixi_build_config_pins as checker


class CheckPixiBuildConfigPinsTest(unittest.TestCase):
    def setUp(self):
        temp_dir = TemporaryDirectory()
        self.addCleanup(temp_dir.cleanup)
        self.root = Path(temp_dir.name)

    # ------------------------------------------------------------------ helpers

    def _write(self, name: str, text: str) -> Path:
        path = self.root / name
        path.write_text(dedent(text))
        return path

    def _build_config(self, text: str) -> checker.Pins:
        return checker.read_build_config(self._write("conda_build_config.yaml", text))

    def _pixi(self, text: str) -> checker.Pins:
        return checker.read_pixi(self._write("pixi.toml", text))

    # ------------------------------------------------------------------ read_build_config

    def test_key_without_selector_applies_to_all_platforms(self):
        self.assertEqual(self._build_config("gsl:\n  - '2.8.*'\n"), {"gsl": {"all": "2.8.*"}})

    def test_key_selector_with_per_item_selectors(self):
        pins = self._build_config(
            """\
            c_compiler_version:          # [unix]
              - '21.*'                   # [osx]
              - '15.*'                   # [linux]
            """
        )
        self.assertEqual(pins, {"c_compiler_version": {"osx": "21.*", "linux": "15.*"}})

    def test_key_selector_applies_to_items_without_selector(self):
        pins = self._build_config("tbb:    # [unix]\n  - '2022.*'\n")
        self.assertEqual(pins, {"tbb": {"linux": "2022.*", "osx": "2022.*"}})

    def test_or_selector(self):
        pins = self._build_config("mkl:\n  - '2026.1.*'   # [linux or win]\n")
        self.assertEqual(pins, {"mkl": {"linux": "2026.1.*", "win": "2026.1.*"}})

    def test_unsupported_selector_raises(self):
        for selector in ("not win", "osx and arm64", "linux64", "aarch64"):
            with self.subTest(selector=selector), self.assertRaisesRegex(ValueError, "unsupported selector"):
                self._build_config(f"gsl:\n  - '2.8.*'   # [{selector}]\n")

    def test_nested_key_raises(self):
        with self.assertRaisesRegex(ValueError, "nested keys"):
            self._build_config(
                """\
                python:
                  - '3.13.*'
                pin_run_as_build:
                  python:
                    max_pin: x.x
                """
            )

    # ------------------------------------------------------------------ read_pixi

    def test_read_pixi_platform_and_dict_specs(self):
        pins = self._pixi(
            """\
            [dependencies]
            gsl = "2.8.*"
            occt = { version = "7.*", build = "novtk*" }

            [target.linux-64.dependencies]
            mkl = "2026.1.*"
            """
        )
        self.assertEqual(pins, {"gsl": {"all": "2.8.*"}, "occt": {"all": "7.* novtk*"}, "mkl": {"linux": "2026.1.*"}})

    # ------------------------------------------------------------------ find_mismatches

    def test_matching_pins_ignore_whitespace(self):
        build_config = {"gsl": {"all": "2.8.*"}, "occt": {"all": "7.* novtk*"}}
        pixi = {"gsl": {"all": "2.8.*"}, "occt": {"all": "7.*  novtk*"}}
        self.assertEqual(checker.find_mismatches(build_config, pixi), [])

    def test_mismatched_pin_is_reported_per_platform(self):
        mismatches = checker.find_mismatches({"gsl": {"all": "2.8.*"}}, {"gsl": {"all": "2.7.*"}})
        self.assertEqual(len(mismatches), len(checker.PLATFORMS))
        self.assertIn("gsl (linux): '2.7.*'", mismatches[0])

    def test_equivalent_but_differently_written_pins_are_reported(self):
        self.assertEqual(len(checker.find_mismatches({"a": {"linux": "==1.0"}}, {"a": {"linux": "1.0"}})), 1)

    def test_platform_pixi_pin_against_all_config_pin(self):
        build_config = {"mkl": {"all": "2026.1.*"}}
        self.assertEqual(checker.find_mismatches(build_config, {"mkl": {"linux": "2026.1.*"}}), [])
        self.assertEqual(
            checker.find_mismatches(build_config, {"mkl": {"linux": "2025.*"}}),
            ["mkl (linux): '2025.*' in pixi.toml, '2026.1.*' in conda_build_config.yaml"],
        )

    def test_mapped_package_names(self):
        build_config = {"libboost": {"all": "1.90.*"}, "cxx_compiler_version": {"linux": "15.*"}}
        pixi = {"libboost-mpi": {"linux": "1.89.*"}, "gxx_linux-64": {"linux": "15.*"}}
        self.assertEqual(len(checker.find_mismatches(build_config, pixi)), 1)

    def test_packages_only_in_one_file_are_ignored(self):
        self.assertEqual(checker.find_mismatches({"gsl": {"all": "2.8.*"}}, {"cmake": {"all": ">=4"}}), [])

    # ------------------------------------------------------------------ main

    def _main(self, build_config: str, pixi: str) -> tuple[int, str]:
        output = io.StringIO()
        with (
            mock.patch.multiple(
                checker,
                REPO_ROOT=self.root,
                BUILD_CONFIG=self._write("conda_build_config.yaml", build_config),
                PIXI_TOML=self._write("pixi.toml", pixi),
            ),
            redirect_stdout(output),
        ):
            return checker.main(), output.getvalue()

    def test_main_returns_zero_when_pins_match(self):
        self.assertEqual(self._main("gsl:\n  - '2.8.*'\n", '[dependencies]\ngsl = "2.8.*"\n'), (0, ""))

    def test_main_returns_one_on_mismatch(self):
        code, output = self._main("gsl:\n  - '2.8.*'\n", '[dependencies]\ngsl = "2.7.*"\n')
        self.assertEqual(code, 1)
        self.assertIn("gsl (linux)", output)

    def test_main_returns_one_on_unreadable_build_config(self):
        code, output = self._main("gsl:\n  - '2.8.*'   # [aarch64]\n", '[dependencies]\ngsl = "2.8.*"\n')
        self.assertEqual(code, 1)
        self.assertIn("unsupported selector", output)


if __name__ == "__main__":
    unittest.main()
