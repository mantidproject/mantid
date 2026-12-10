# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
"""
Report packages whose version pin in pixi.toml differs from conda/recipes/conda_build_config.yaml.

Only packages pinned in both files are compared, for each platform. Pins must be written identically in both files;
only whitespace is ignored, so equivalent specifications such as ``1.0`` and ``==1.0`` are reported as different.
Nothing is modified. Exits with 1 if any pins differ or conda_build_config.yaml uses a form this script cannot read.
"""

import re
import sys
import tomllib
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
BUILD_CONFIG = REPO_ROOT / "conda/recipes/conda_build_config.yaml"
PIXI_TOML = REPO_ROOT / "pixi.toml"

PLATFORMS = ("linux", "osx", "win")
PIXI_PLATFORMS = {"linux-64": "linux", "osx-arm64": "osx", "win-64": "win"}

# pixi package names whose pin lives under a different key in conda_build_config.yaml.
# Any other package is looked up by its name with "-" replaced by "_".
PIXI_TO_BUILD_CONFIG_KEY = {
    "clang_osx-arm64": "c_compiler_version",
    "clangxx_osx-arm64": "cxx_compiler_version",
    "gxx_linux-64": "cxx_compiler_version",
    "libboost-devel": "libboost",
    "libboost-mpi": "libboost",
    "libboost-python-devel": "libboost",
    "matplotlib-base": "matplotlib",
    "myst-parser": "mystparser",
    "qtconsole-base": "qtconsole",
    "tbb-devel": "tbb",
}

SELECTOR = re.compile(r"#\s*\[(.+?)\]")

# {name: {"all" | platform: pin}}
Pins = dict[str, dict[str, str]]


def _platforms(selector: str | None) -> list[str]:
    if selector is None:
        return ["all"]
    names = []
    for name in selector.split(" or "):
        name = name.strip()
        if name == "unix":
            names += ["linux", "osx"]
        elif name in PLATFORMS:
            names.append(name)
        else:
            raise ValueError(f"unsupported selector '[{selector}]': only {', '.join(PLATFORMS)} and unix joined by 'or'")
    return names


def read_build_config(path: Path = BUILD_CONFIG) -> Pins:
    """Parse line by line, because the platform selectors are YAML comments.

    Only top-level keys holding a list of pins are supported: an indented line that is not a list item is an error.
    """
    pins: Pins = {}
    key: str = ""
    key_selector: str | None = None
    for line in path.read_text().splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        selector = SELECTOR.search(line)
        if stripped.startswith("-"):
            value = stripped[1:].split("#")[0].strip().strip("'\"")
            for platform in _platforms(selector.group(1) if selector else key_selector):
                pins[key][platform] = value
        elif line[0].isspace():
            raise ValueError(f"nested keys are not supported: '{stripped}'")
        else:
            key = stripped.split(":")[0].strip()
            key_selector = selector.group(1) if selector else None
            pins[key] = {}
    return pins


def read_pixi(path: Path = PIXI_TOML) -> Pins:
    """Pins of the default environment only; features define other environments."""
    manifest = tomllib.loads(path.read_text())
    sections = [("all", manifest.get("dependencies", {}))]
    for pixi_platform, platform in PIXI_PLATFORMS.items():
        sections.append((platform, manifest.get("target", {}).get(pixi_platform, {}).get("dependencies", {})))

    pins: Pins = {}
    for platform, dependencies in sections:
        for package, spec in dependencies.items():
            if isinstance(spec, dict):
                spec = f"{spec.get('version', '')} {spec.get('build', '')}"
            pins.setdefault(package, {})[platform] = spec
    return pins


def _normalise(pin: str) -> str:
    return pin.replace(" ", "")


def find_mismatches(build_config: Pins, pixi: Pins) -> list[str]:
    messages = []
    for package, pixi_pins in sorted(pixi.items()):
        config_pins = build_config.get(PIXI_TO_BUILD_CONFIG_KEY.get(package, package.replace("-", "_")))
        if not config_pins:
            continue
        for platform in PLATFORMS:
            pixi_pin = pixi_pins.get(platform, pixi_pins.get("all"))
            config_pin = config_pins.get(platform, config_pins.get("all"))
            if pixi_pin is not None and config_pin is not None and _normalise(pixi_pin) != _normalise(config_pin):
                messages.append(f"{package} ({platform}): '{pixi_pin}' in {PIXI_TOML.name}, '{config_pin}' in {BUILD_CONFIG.name}")
    return messages


def main() -> int:
    try:
        build_config = read_build_config(BUILD_CONFIG)
    except ValueError as error:
        print(f"Cannot read {BUILD_CONFIG.relative_to(REPO_ROOT)}: {error}")
        return 1
    if mismatches := find_mismatches(build_config, read_pixi(PIXI_TOML)):
        print(
            f"Version pins must be written identically (ignoring whitespace) in {PIXI_TOML.name} and {BUILD_CONFIG.relative_to(REPO_ROOT)}:"
        )
        print("\n".join(mismatches))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
