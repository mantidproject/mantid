# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
#  This file is part of the mantidqt package
import unittest
from unittest.mock import MagicMock

from qtpy.QtCore import Qt

from mantidqt.utils.theme import (
    DARK_SCHEME,
    LIGHT_SCHEME,
    SYSTEM_SCHEME,
    apply_color_scheme,
    color_scheme_choice,
)


class ColorSchemeChoiceTest(unittest.TestCase):
    def test_saved_choice_is_returned(self):
        for scheme in (SYSTEM_SCHEME, LIGHT_SCHEME, DARK_SCHEME):
            self.assertEqual(scheme, color_scheme_choice(scheme))

    def test_saved_choice_is_case_insensitive(self):
        self.assertEqual(DARK_SCHEME, color_scheme_choice(" dark "))
        self.assertEqual(LIGHT_SCHEME, color_scheme_choice("LIGHT"))

    def test_no_choice_follows_system(self):
        self.assertEqual(SYSTEM_SCHEME, color_scheme_choice(""))
        self.assertEqual(SYSTEM_SCHEME, color_scheme_choice("not a scheme"))

    def test_no_choice_with_old_dark_editor_setting_is_dark(self):
        self.assertEqual(DARK_SCHEME, color_scheme_choice("", "True"))
        self.assertEqual(SYSTEM_SCHEME, color_scheme_choice("", "False"))

    def test_saved_choice_overrides_old_dark_editor_setting(self):
        self.assertEqual(LIGHT_SCHEME, color_scheme_choice(LIGHT_SCHEME, "True"))
        self.assertEqual(SYSTEM_SCHEME, color_scheme_choice(SYSTEM_SCHEME, "True"))


class ApplyColorSchemeTest(unittest.TestCase):
    def test_light_and_dark_are_forced(self):
        for scheme, qt_scheme in ((LIGHT_SCHEME, Qt.ColorScheme.Light), (DARK_SCHEME, Qt.ColorScheme.Dark)):
            app = MagicMock()
            apply_color_scheme(app, scheme)
            app.styleHints().setColorScheme.assert_called_once_with(qt_scheme)
            app.processEvents.assert_called_once()

    def test_system_keeps_the_system_scheme(self):
        app = MagicMock()
        apply_color_scheme(app, SYSTEM_SCHEME)
        app.styleHints().setColorScheme.assert_not_called()
        app.processEvents.assert_not_called()


if __name__ == "__main__":
    unittest.main()
