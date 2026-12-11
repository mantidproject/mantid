# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
#  This file is part of the mantidqt package
import unittest
from unittest.mock import MagicMock, patch

from qtpy.QtCore import Qt

from mantidqt.utils import theme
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

    def test_system_follows_the_system_scheme(self):
        app = MagicMock()
        apply_color_scheme(app, SYSTEM_SCHEME)
        app.styleHints().setColorScheme.assert_not_called()
        app.styleHints().unsetColorScheme.assert_called_once()
        app.processEvents.assert_called_once()

    def test_style_sheets_are_applied_again(self):
        styled, unstyled = MagicMock(), MagicMock()
        styled.styleSheet.return_value = "QLabel { color: palette(text); }"
        unstyled.styleSheet.return_value = ""
        app = MagicMock()
        app.allWidgets.return_value = [styled, unstyled]

        apply_color_scheme(app, LIGHT_SCHEME)

        styled.setStyleSheet.assert_called_once_with("QLabel { color: palette(text); }")
        unstyled.setStyleSheet.assert_not_called()

    @patch.object(theme.mtd_env, "is_windows", return_value=False)
    @patch.object(theme.mtd_env, "is_linux", return_value=True)
    def test_linux_uses_the_standard_palette_of_the_style(self, *_):
        app = MagicMock()
        apply_color_scheme(app, DARK_SCHEME)
        self.assertEqual(app.style().standardPalette(), app.setPalette.call_args_list[-1].args[0])

    @patch.object(theme, "_windows_light_style", None)
    @patch.object(theme.mtd_env, "is_windows", return_value=True)
    @patch.object(theme.mtd_env, "is_linux", return_value=False)
    def test_windows_goes_back_to_its_own_style_when_switched_to_light(self, *_):
        app = MagicMock()
        app.style().name.return_value = "windows11"
        app.styleHints().colorScheme.return_value = Qt.ColorScheme.Dark
        apply_color_scheme(app, DARK_SCHEME)
        app.setStyle.assert_called_once_with("Fusion")

        app.setStyle.reset_mock()
        app.style().name.return_value = "Fusion"
        app.styleHints().colorScheme.return_value = Qt.ColorScheme.Light
        apply_color_scheme(app, LIGHT_SCHEME)
        app.setStyle.assert_called_once_with("windows11")


if __name__ == "__main__":
    unittest.main()
