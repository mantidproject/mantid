# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2021 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import unittest
from unittest.mock import patch

from qtpy.QtCore import QEvent

from mantidqt.utils.qt.testing import start_qapplication
from mantidqt.utils.qt.testing.qt_assertions_helper import QtAssertionsHelper
from mantidqt.widgets.memorywidget.memoryview import (
    DARK_CHUNK_COLOURS,
    LIGHT_CHUNK_COLOURS,
    MemoryView,
    bar_style,
)

MODULE = "mantidqt.widgets.memorywidget.memoryview"


@start_qapplication
class MemoryViewTest(unittest.TestCase, QtAssertionsHelper):
    def setUp(self):
        self.view = MemoryView(None)

    def test_invoke_set_value_connects_slot_set_value(self):
        self.assert_connected_once(self.view, self.view.set_value)
        self.assert_connected_once(self.view, self.view.set_mantid_value)

    def test_palette_change_restyles_bars_for_the_colour_scheme(self):
        self.view.memory_bar.setValue(95)
        self.view.mantid_memory_bar.setValue(10)

        with patch(f"{MODULE}.is_dark_mode", return_value=True):
            self.view.changeEvent(QEvent(QEvent.PaletteChange))

        self.assertIn(DARK_CHUNK_COLOURS["critical"], self.view.memory_bar.styleSheet())
        self.assertIn(DARK_CHUNK_COLOURS["normal"], self.view.mantid_memory_bar.styleSheet())


class BarStyleTest(unittest.TestCase):
    @patch(f"{MODULE}.is_dark_mode", return_value=False)
    def test_light_mode_uses_light_chunk_colours(self, _):
        self.assertIn(LIGHT_CHUNK_COLOURS["normal"], bar_style(critical=False))
        self.assertIn(LIGHT_CHUNK_COLOURS["critical"], bar_style(critical=True))

    @patch(f"{MODULE}.is_dark_mode", return_value=True)
    def test_dark_mode_uses_dark_chunk_colours(self, _):
        self.assertIn(DARK_CHUNK_COLOURS["normal"], bar_style(critical=False))
        self.assertIn(DARK_CHUNK_COLOURS["critical"], bar_style(critical=True))
