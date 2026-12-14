# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2017 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
#  This file is part of the mantid workbench.
#
from qtpy.QtWidgets import QWidget, QProgressBar
from qtpy.QtCore import QEvent, Qt, Slot, Signal

from mantidqt.utils.theme import is_dark_mode

BAR_STYLE = """
QProgressBar {{
    text-align: center;
    border-radius: 3px;
}}
QProgressBar::chunk {{
    background-color: {chunk_colour};
    border-radius: 3px;
    border: 1px solid transparent;
}}
"""

# The bar text is drawn in the theme's text colour over both the chunk and the groove,
# so in dark mode the chunk must be dark enough for light text to be read on it.
LIGHT_CHUNK_COLOURS = {"normal": "lightgreen", "critical": "red"}
DARK_CHUNK_COLOURS = {"normal": "#2e7d32", "critical": "#b71c1c"}


def bar_style(critical: bool) -> str:
    """
    Returns the progress bar style sheet for the current colour scheme
    :param critical: True for the critical memory usage style
    """
    colours = DARK_CHUNK_COLOURS if is_dark_mode() else LIGHT_CHUNK_COLOURS
    return BAR_STYLE.format(chunk_colour=colours["critical" if critical else "normal"])


CRITICAL_PERCENTAGE = 90


def from_normal_to_critical(critical: int, current_value: int, new_value: int) -> bool:
    """
    Returns true if the memory usage is going from normal to critical stage
    or false otherwise
    :param critical: Critical limit for memory usage in percentage
    :param current_value: Used system memory in percentage from previous update
    :param new_value: Latest used system memory in percentage
    """
    return current_value < critical <= new_value


def from_critical_to_normal(critical: int, current_value: int, new_value: int) -> bool:
    """
    Returns true if the memory usage is going from critical to normal stage
    or false otherwise
    :param critical: Critical limit for memory usage in percentage
    :param current_value: Used system memory in percentage from previous update
    :param new_value: Latest used system memory in percentage
    """
    return current_value >= critical > new_value


class MemoryView(QWidget):
    set_value = Signal(int, float, float)
    set_mantid_value = Signal(int, float, float)
    """
    Initializes and updates the view of memory(progress) bar.
    """

    def __init__(self, parent):
        super(MemoryView, self).__init__(parent)
        self.critical = CRITICAL_PERCENTAGE

        self.mantid_memory_bar = QProgressBar(self)
        self.mantid_memory_bar.setStyleSheet(bar_style(critical=False))
        self.mantid_memory_bar.setAlignment(Qt.AlignCenter)
        self.set_mantid_value.connect(self._set_mantid_value)

        self.memory_bar = QProgressBar(self)
        self.memory_bar.setStyleSheet(bar_style(critical=False))
        self.memory_bar.setAlignment(Qt.AlignCenter)
        self.set_value.connect(self._set_value)

    def changeEvent(self, event):
        # the chunk colours depend on the colour scheme, which can be switched while Workbench runs
        if event.type() == QEvent.PaletteChange:
            for bar in (self.mantid_memory_bar, self.memory_bar):
                bar.setStyleSheet(bar_style(critical=bar.value() >= self.critical))
        super().changeEvent(event)

    def set_bar_color(self, current_value: int, new_value: int):
        """
        Updates the memory(progress) bar style if needed
        :param current_value: Used system memory in percentage from previous update
        :param new_value: Latest used system memory in percentage
        """
        if from_normal_to_critical(self.critical, current_value, new_value):
            self.memory_bar.setStyleSheet(bar_style(critical=True))
        elif from_critical_to_normal(self.critical, current_value, new_value):
            self.memory_bar.setStyleSheet(bar_style(critical=False))

    def set_mantid_bar_color(self, current_value: int, new_value: int):
        """
        Updates the memory(progress) bar style if needed
        :param current_value: Used system memory in percentage from previous update
        :param new_value: Latest used system memory in percentage
        """
        if from_normal_to_critical(self.critical, current_value, new_value):
            self.mantid_memory_bar.setStyleSheet(bar_style(critical=True))
        elif from_critical_to_normal(self.critical, current_value, new_value):
            self.mantid_memory_bar.setStyleSheet(bar_style(critical=False))

    def invoke_set_value(self, new_value: int, mem_used: float, mem_avail: float):
        self.set_value.emit(new_value, mem_used, mem_avail)

    def invoke_mantid_set_value(self, new_value: int, mem_used: float, mem_avail: float):
        self.set_mantid_value.emit(new_value, mem_used, mem_avail)

    @Slot(int, float, float)
    def _set_value(self, new_value, mem_used, mem_avail):
        """
        Receives memory usage information passed by memory presenter
        and updates the displayed content as well as the style if needed
        :param new_value: Latest used system memory in percentage
        :param mem_used: Used system memory in Gigabytes(GB)
        :param mem_avail: Available system memory in GB
        """
        # newValue is the latest mem_used_percent
        current_value = self.memory_bar.value()
        if current_value == new_value:
            return
        self.set_bar_color(current_value, new_value)
        self.memory_bar.setValue(new_value)
        display_str = f"{mem_used:3.1f}/{mem_avail:3.1f} GB ({new_value:d}%) - System Total"
        self.memory_bar.setFormat(display_str)

    @Slot(int, float, float)
    def _set_mantid_value(self, new_value, mem_used, mem_avail):
        """
        Receives memory usage information passed by memory presenter
        and updates the displayed content as well as the style if needed
        :param new_value: Latest used system memory in percentage
        :param mem_used: Used system memory in Gigabytes(GB)
        :param mem_avail: Available system memory in GB
        """
        # newValue is the latest mem_used_percent
        current_value = self.mantid_memory_bar.value()
        if current_value == new_value:
            return
        self.set_mantid_bar_color(current_value, new_value)
        self.mantid_memory_bar.setValue(new_value)
        display_str = f"{mem_used:3.1f}/{mem_avail:3.1f} GB ({new_value:d}%) - Mantid"
        self.mantid_memory_bar.setFormat(display_str)
