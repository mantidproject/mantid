# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2025 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL-3.0+
from functools import partial, wraps
from pyvista import PolyData
from qtpy.QtWidgets import (
    QMainWindow,
    QVBoxLayout,
    QHBoxLayout,
    QGridLayout,
    QWidget,
    QLabel,
    QLineEdit,
    QGroupBox,
    QSizePolicy,
    QComboBox,
    QSplitter,
    QCheckBox,
    QTextEdit,
    QPushButton,
    QListWidget,
    QListWidgetItem,
    QAbstractItemView,
    QScrollArea,
    QSlider,
    QTabWidget,
    QFrame,
)
from qtpy.QtGui import QDoubleValidator, QDragEnterEvent, QDropEvent, QDragMoveEvent, QColor, QPalette, QPixmap, QIcon, QPainter
from qtpy.QtCore import Qt, QEvent, QSize, QMetaObject
from qtpy.QtWidgets import QFileDialog
from superqt import QDoubleRangeSlider
from pyvistaqt import BackgroundPlotter
from matplotlib.backends.backend_qtagg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.widgets import Cursor

import numpy as np
import pyvista as pv
from matplotlib.figure import Figure
from mantid.dataobjects import Workspace2D
from mantid import UsageService, ConfigService
from mantid.kernel import FeatureType
from mantidqt.plotting.mantid_navigation_toolbar import MantidNavigationToolbar
from mantidqt.utils.qt.qappthreadcall import run_on_qapp_thread
from mantidqt.io import open_a_file_dialog

from instrumentview.Detectors import DetectorInfo
from instrumentview.Projections.ProjectionType import ProjectionType
from instrumentview.Globals import CurrentTab
from instrumentview.ComponentTreeView import ComponentTreeView
from instrumentview.ShapeWidgets import (
    AnnulusSelectionShape,
    CircleSelectionShape,
    HollowRectangleSelectionShape,
    RectangleSelectionShape,
    EllipseSelectionShape,
)
from instrumentview.ShapeOverlayManager import ShapeOverlayManager

from contextlib import suppress
from typing import Callable

_LIGHT_GREY = (211, 211, 211)


def _skip_if_closing(method):
    """Decorator that silently returns if the view is closing."""

    @wraps(method)
    def wrapper(self, *args, **kwargs):
        if self._closing:
            return
        return method(self, *args, **kwargs)

    return wrapper


def _add_widgets_in_columns(layout, widgets: list[QWidget], columns: int = 2) -> None:
    """Add the given widgets to a grid nested in the given layout, wrapping every `columns` widgets.

    A row of buttons in a QHBoxLayout has a minimum width of the sum of its buttons, which is what forces the left
    column to scroll horizontally. Wrapping them into equal width columns reduces that minimum to the widest button
    in each column. A trailing widget with no partner spans the full width.
    """
    grid = QGridLayout()
    grid.setContentsMargins(0, 0, 0, 0)
    for column in range(columns):
        grid.setColumnStretch(column, 1)
    for row, index in enumerate(range(0, len(widgets), columns)):
        widgets_in_row = widgets[index : index + columns]
        if len(widgets_in_row) == 1 and columns > 1:
            # QWidget *widget, int fromRow, int fromColumn, int rowSpan, int columnSpan
            grid.addWidget(widgets_in_row[0], row, 0, 1, columns)
            continue
        for column, widget in enumerate(widgets_in_row):
            # QWidget *widget, int row, int column
            grid.addWidget(widget, row, column)
    layout.addLayout(grid)


def _ensure_overlay_manager(method):
    """Decorator that lazily creates the ShapeOverlayManager before the wrapped method runs."""

    @wraps(method)
    def wrapper(self, *args, **kwargs):
        if self._shape_overlay_manager is None:
            self._shape_overlay_manager = ShapeOverlayManager(self.main_plotter)
        shape = method(self, *args, **kwargs)
        self._shape_overlay_manager.set_shape(shape)
        self._presenter.on_overlaid_shape_added()
        self._register_shape_changed_callback()

    return wrapper


class WorkspaceListWidget(QListWidget):
    def __init__(self, parent=None):
        super().__init__(parent)
        self.setDragDropMode(QAbstractItemView.DropOnly)

    def dragEnterEvent(self, event: QDragEnterEvent):
        if event.mimeData().hasText():
            event.acceptProposedAction()

    def dragMoveEvent(self, event: QDragMoveEvent):
        if event.mimeData().hasText():
            event.acceptProposedAction()

    def dropEvent(self, event: QDropEvent):
        drop_text = event.mimeData().text()
        for i in range(self.count()):
            item = self.item(i)
            if item.text() == drop_text:
                item.setCheckState(Qt.Checked)
        event.acceptProposedAction()

    def refresh_items(
        self, keys_from_ads: list[str], keys_cached_in_model: list[str] | None = None, colours: list[str] | None = None
    ) -> None:
        keys_in_current_list = [self.item(i).text() for i in range(self.count())]

        # Keys from ADS but not yet in list
        for key in keys_from_ads:
            if key not in keys_in_current_list:
                item = QListWidgetItem(key, self)
                item.setCheckState(Qt.Unchecked)

        # Remove keys that are neither in cache (if provided) nor in ADS
        for i in range(self.count() - 1, -1, -1):
            item = self.item(i)
            if item.text() in keys_from_ads:
                continue
            if keys_cached_in_model is not None and item.text() in keys_cached_in_model:
                continue
            removed = self.takeItem(i)
            del removed

        if colours is None or len(colours) == 0:
            return

        for list_i in range(self.count()):
            list_item = self.item(list_i)
            colour = colours[list_i % len(colours)]
            list_item.setForeground(QColor(colour))


class NoWheelComboBox(QComboBox):
    """QComboBox that ignores mouse wheel events unless it has focus."""

    def wheelEvent(self, event):
        event.ignore()


class CheckBoxWithColourLabel(QCheckBox):
    """QCheckBox that has a coloured circle next to the text."""

    def __init__(self, text: str, colour: tuple[int, int, int] = _LIGHT_GREY, parent=None):
        super().__init__(text, parent)
        self.setStyleSheet("QCheckBox { spacing: 12px; }")
        self.setIcon(self._make_coloured_circle_icon(colour))

    def set_colour(self, colour: tuple[int, int, int]) -> None:
        """Sets the colour of the circle next to the text."""
        self.setIcon(self._make_coloured_circle_icon(colour))

    def _make_coloured_circle_icon(self, colour: tuple[int, int, int] = _LIGHT_GREY) -> QIcon:
        """Creates a QIcon of a filled circle of the given colour and size."""
        size = 12
        pixmap = QPixmap(size, size)
        pixmap.fill(Qt.transparent)
        painter = QPainter(pixmap)
        painter.setRenderHint(QPainter.Antialiasing)
        painter.setBrush(QColor(*colour))
        painter.setPen(Qt.NoPen)
        painter.drawEllipse(0, 0, size, size)
        painter.end()
        return QIcon(pixmap)


class FullInstrumentViewWindow(QMainWindow):
    """View for the Instrument View window. Contains the 3D view, the projection view, boxes showing information about the selected
    detector, and a line plot of selected detector(s)"""

    def __init__(self, parent=None, off_screen=False):
        """The instrument in the given workspace will be displayed. The off_screen option is for testing or rendering an image
        e.g. in a script."""
        super(FullInstrumentViewWindow, self).__init__(parent)
        # Without this, closing only hides the window, so it and everything it shows stay in memory
        self.setAttribute(Qt.WA_DeleteOnClose, True)
        self.setWindowTitle("Instrument View")
        self._instrument_view_widget = FullInstrumentViewView(self, off_screen)
        self.setCentralWidget(self._instrument_view_widget)

        screen_geometry = self.screen().geometry()
        self.resize(int(screen_geometry.width() * 0.8), int(screen_geometry.height() * 0.8))
        window_geometry = self.frameGeometry()
        center_point = screen_geometry.center()
        window_geometry.moveCenter(center_point)
        self.move(window_geometry.topLeft())

    def get_instrument_view_widget(self) -> "FullInstrumentViewView":
        return self._instrument_view_widget

    def closeEvent(self, QCloseEvent: QEvent) -> None:
        """When closing, make sure to close the plotters and figure correctly to prevent errors"""
        self.get_instrument_view_widget().close()
        super().closeEvent(QCloseEvent)


@run_on_qapp_thread()
class FullInstrumentViewView(QWidget):
    _ASPECT_RATIO_SETTING_STRING = "InstrumentView.MaintainAspectRatio"
    _RENDER_MODE_SETTING_STRING = "InstrumentView.RenderMode"
    _FLIP_BEAM_SETTING_STRING = "InstrumentView.FlipBeam"
    _U_OFFSET_SETTING_STRING = "InstrumentView.UOffset"
    _ROTATE_180_SETTING_STRING = "InstrumentView.Rotate180"
    _U_OFFSET_STEP_DEGREES = 10
    _RENDER_MODE_POINTS = "Points (Fastest)"
    _RENDER_MODE_SHAPES_FAST = "Approximated Shapes (Fast)"
    _RENDER_MODE_RAW_SHAPES = "Raw Shapes (Slowest)"
    _RENDER_MODE_OPTIONS = (_RENDER_MODE_POINTS, _RENDER_MODE_SHAPES_FAST, _RENDER_MODE_RAW_SHAPES)
    _COLOURS = ["#ff7f0e", "#2ca02c", "#d62728", "#9467bd", "#8c564b", "#e377c2", "#7f7f7f", "#bcbd22", "#17becf"]

    pv.global_theme.background = "black"
    pv.global_theme.font.color = "white"

    def __init__(self, parent=None, off_screen=False):
        self._off_screen = off_screen

        super().__init__(parent)

        self._overlay_meshes = []
        self._lineplot_overlays = []
        self._closing = False
        self._shape_overlay_manager = None
        self._last_selected_projection = None
        self._last_camera_position = None
        self._last_parallel_scale = None
        self._detector_spectrum_fig = None
        self._lineplot_has_spectra = False
        self._line_edit_connections: dict[QLineEdit, QMetaObject.Connection] = {}

        self._create_main_widgets()
        self._set_layouts()

        UsageService.registerFeatureUsage(FeatureType.Interface, "InstrumentView2025", False)

    def _create_main_widgets(self):
        self._left_column_tabs = QTabWidget()
        self._left_column_home = QWidget()
        self._left_column_settings = QWidget()
        self._left_column_component_tree = QWidget()
        self._left_column_scroll = QScrollArea()

        self.component_tree = ComponentTreeView()
        self.component_tree.setSelectionMode(QAbstractItemView.ExtendedSelection)

        self._right_column_graphics = QWidget()
        self._parent_hsplitter = QSplitter(Qt.Horizontal)
        # TODO: get connections out of setup
        self.main_plotter = BackgroundPlotter(show=False, menu_bar=False, toolbar=False, off_screen=self._off_screen, update_app_icon=False)

        self._detector_spectrum_fig = Figure()
        self._detector_spectrum_axes = self._detector_spectrum_fig.add_subplot(111, projection="mantid")
        self._detector_spectrum_fig.set_layout_engine(layout="constrained")
        self._detector_figure_canvas = FigureCanvas(self._detector_spectrum_fig)
        self._detector_figure_canvas.setMinimumSize(QSize(0, 0))
        self._plot_toolbar = MantidNavigationToolbar(self._detector_figure_canvas, None)
        # Unwrap matplotlib's internal callback wrappers (_StrongRef, WeakMethod)
        # to store the actual callables, so they can be re-connected later.
        # Must be done after toolbar creation so its callbacks are included.
        self._default_lineplot_callbacks = {
            cid: ref() for cid, ref in self._detector_figure_canvas.callbacks.callbacks.get("button_press_event", {}).items()
        }
        self._lineplot_widget = QWidget()
        self._lineplot_peak_cursor = None

        self._graphics_vsplitter = QSplitter(Qt.Vertical)

        # Used as a single widget
        self._detector_info_group_box = QGroupBox("Detector Info")
        detector_info_layout = QVBoxLayout(self._detector_info_group_box)
        self._detector_name_edit = self._add_detector_info_boxes(detector_info_layout, "Name")
        self._detector_id_edit = self._add_detector_info_boxes(detector_info_layout, "Detector ID")
        self._detector_workspace_index_edit = self._add_detector_info_boxes(detector_info_layout, "Workspace Index")
        self._detector_component_path_edit = self._add_detector_info_boxes(detector_info_layout, "Component Path")
        self._detector_xyz_edit = self._add_detector_info_boxes(detector_info_layout, "XYZ Position")
        self._detector_spherical_position_edit = self._add_detector_info_boxes(detector_info_layout, "Spherical Position")
        self._detector_pixel_counts_edit = self._add_detector_info_boxes(detector_info_layout, "Pixel Counts")
        self._detector_relative_angle_edit = self._add_detector_info_boxes(detector_info_layout, "Relative Angle (degrees)")
        self.set_relative_detector_angle(None)

        # Used as a single widget
        self._integration_limit_group_box = QGroupBox("Units")
        integration_box_layout = QVBoxLayout(self._integration_limit_group_box)
        self._units_combo_box_sliders = NoWheelComboBox()
        self._units_combo_box_sliders.setToolTip("Select the units for the detectors shown.")
        integration_box_layout.addWidget(self._units_combo_box_sliders)
        (
            self._integration_limit_min_edit,
            self._integration_limit_max_edit,
            self._integration_limit_slider,
            self._integration_limit_reset,
        ) = self._add_min_max_group_box(integration_box_layout)

        # Used as a single widget
        self._contour_range_group_box = QGroupBox("Contour Range")
        contour_box_layout = QVBoxLayout(self._contour_range_group_box)
        self._contour_range_min_edit, self._contour_range_max_edit, self._contour_range_slider, self._contour_range_reset = (
            self._add_min_max_group_box(contour_box_layout)
        )

        self._projection_group_box = QGroupBox("Projection")
        self._projection_combo_box = NoWheelComboBox()
        self._reset_projection = QPushButton("Reset Projection")
        self._reset_projection.setToolTip("Resets the projection to default.")
        self._reset_projection.clicked.connect(self.reset_camera)
        self._clear_point_picked_detectors = QPushButton("Clear Mouse Picking")

        self._picking_group_box = QGroupBox("Picking/Interaction")
        self._hover_pick = QPushButton("Hover Pick")
        self._hover_pick.setCheckable(True)
        self._hover_pick.setToolTip("Use mouse hover to preview a single detector spectrum (2D projections only).")
        self._rubberband_zoom = QPushButton("Rectangle Zoom")
        self._rubberband_zoom.setCheckable(True)
        self._rubberband_zoom.setToolTip("Zoom using left click for rectangle selection")
        self._aspect_ratio_check_box = QCheckBox()
        self._aspect_ratio_check_box.setText("Maintain Aspect Ratio")
        self._aspect_ratio_check_box.setToolTip(
            "If checked, the detectors will be drawn in 2D projections in their original aspect ratio, "
            "otherwise they will fill the available area."
        )

        def is_config_setting_true(key: str) -> bool:
            return ConfigService.Instance()[key].casefold() == "yes"

        self._aspect_ratio_check_box.setChecked(is_config_setting_true(self._ASPECT_RATIO_SETTING_STRING))
        self._show_monitors_check_box = CheckBoxWithColourLabel("Monitors")
        self._show_sample_position_check_box = CheckBoxWithColourLabel("Sample")
        self._count_scale_combo_box = NoWheelComboBox()
        self._count_scale_combo_box.setToolTip("Select display scale for integrated counts")
        self._flip_beam_check_box = QCheckBox()
        self._flip_beam_check_box.setText("Flip Beam")
        self._flip_beam_check_box.setChecked(is_config_setting_true(self._FLIP_BEAM_SETTING_STRING))
        self._flip_beam_check_box.setToolTip(
            "If checked, 2D projections are mirrored across the plane perpendicular to the beam direction."
        )
        self._rotate_180_check_box = QCheckBox()
        self._rotate_180_check_box.setText("Rotate 180\N{DEGREE SIGN}")
        self._rotate_180_check_box.setChecked(is_config_setting_true(self._ROTATE_180_SETTING_STRING))
        self._rotate_180_check_box.setToolTip(
            "If checked, 2D projections are rotated half a turn about their axis, which swaps the two halves "
            "of the instrument. Overrides the Rotate slider."
        )
        self._u_offset_slider = QSlider(Qt.Horizontal)
        # The slider counts steps rather than degrees, so that it can only stop on a whole step
        self._u_offset_slider.setRange(0, 360 // self._U_OFFSET_STEP_DEGREES)
        self._u_offset_slider.setSingleStep(1)
        self._u_offset_slider.setPageStep(90 // self._U_OFFSET_STEP_DEGREES)
        self._u_offset_slider.setTickInterval(1)
        self._u_offset_slider.setTickPosition(QSlider.TickPosition.TicksBelow)
        # Redrawing is expensive, so only act once the slider is released
        self._u_offset_slider.setTracking(False)
        self._u_offset_slider.setValue(self._config_setting_int(self._U_OFFSET_SETTING_STRING) // self._U_OFFSET_STEP_DEGREES)
        self._u_offset_slider.setToolTip("Rotates a 2D projection about its axis, moving the seam at which the instrument is cut open.")
        self._u_offset_value_label = QLabel()
        # Reserve room for the widest value, so the slider does not resize as it is dragged
        self._u_offset_value_label.setMinimumWidth(self._u_offset_value_label.fontMetrics().horizontalAdvance("360\N{DEGREE SIGN}"))
        self._on_u_offset_slider_moved(self._u_offset_slider.value())
        self._u_offset_widget = QWidget()
        self._select_bank_tube = QPushButton("Select Bank/Tube")
        self._select_bank_tube.setCheckable(True)
        self._select_peaks = QPushButton("Select Peaks")
        self._select_peaks.setCheckable(True)
        self._render_mode_combo_box = NoWheelComboBox()
        self._render_mode_combo_box.addItems(self._RENDER_MODE_OPTIONS)
        saved_mode = ConfigService.Instance()[self._RENDER_MODE_SETTING_STRING]
        if saved_mode not in self._RENDER_MODE_OPTIONS:
            saved_mode = self._RENDER_MODE_POINTS
        self._render_mode_combo_box.setCurrentText(saved_mode)
        self._render_mode_combo_box.setToolTip(
            f"{self._RENDER_MODE_POINTS}: draw detectors as a point cloud.\n"
            f"{self._RENDER_MODE_SHAPES_FAST}: draw detector shapes with optimised quad approximation.\n"
            f"{self._RENDER_MODE_RAW_SHAPES}: draw the full triangulated detector geometry."
        )

        self._peaks_group_box = QGroupBox("Peaks Workspaces")
        self._delete_all_selected_peaks_button = QPushButton("Delete All Peaks In Selected Detectors")
        self._start_adding_peaks_button = QPushButton("Adding/Deleting Peaks Mode")
        self._start_adding_peaks_button.setCheckable(True)
        self._peak_ws_list = WorkspaceListWidget()
        self._peak_ws_list.setSizeAdjustPolicy(QListWidget.AdjustToContents)

        self._grouping_masking_group_box = QGroupBox("Grouping and Masking")
        self._shapes_widget = QWidget()
        self._shape_options = [
            ("Circle", self.add_circle_widget),
            ("Rectangle", self.add_rectangular_widget),
            ("Ellipse", self.add_ellipse_widget),
            ("Annulus", self.add_annulus_widget),
            ("Hollow Rectangle", self.add_hollow_rectangle_widget),
        ]
        self._shape_selector_combo_box = NoWheelComboBox()
        self._shape_selector_combo_box.addItems([label for label, _ in self._shape_options])
        self._shape_selector_combo_box.setToolTip("Select a shape to add to the projection.")
        self._add_shape_button = QPushButton("Add Shape")
        self._add_shape_button.setToolTip("Add or replace the selected shape.")
        self._add_shape_button.setCheckable(True)

        # TODO: for the ROI and Mask tabs, should separate buttons from layout
        self._selection_tab = QWidget()
        (
            self._add_selection,
            self._create_selection_from_picked,
            self._clear_selections,
            self._selection_list,
            self._save_roi_to_ws,
            self._save_grouping_to_ws,
            self._save_grouping_to_xml,
            self._save_grouping_to_cal,
        ) = self._add_tab(self._selection_tab, "ROI")
        self._save_roi_to_ws.setText("Export ROI to ADS")
        self._save_grouping_to_ws.setText("Export Grouping to ADS")
        self._save_grouping_to_xml.setText("Save Grouping to XML")
        self._save_grouping_to_cal.setText("Save Grouping to CAL")

        self._mask_tab = QWidget()
        (
            self._add_mask,
            self._create_mask_from_picked,
            self._clear_masks,
            self._mask_list,
            self._save_mask_to_ws,
            self._save_mask_to_xml,
            self._save_mask_to_cal,
            self._overwrite_mask,
        ) = self._add_tab(self._mask_tab, "Mask")
        self._save_mask_to_ws.setText("Save Mask to ADS")
        self._save_mask_to_xml.setText("Save Mask to XML")
        self._save_mask_to_cal.setText("Save Mask to CAL")
        self._overwrite_mask.setText("Apply Mask Permanently")

        self._picking_masking_tab = QTabWidget()
        self._picking_masking_tab.addTab(self._selection_tab, CurrentTab.Grouping.value)
        self._picking_masking_tab.addTab(self._mask_tab, CurrentTab.Masking.value)

        self._lineplot_options_group_box = QGroupBox("Line Plot")
        self._units_combo_box_lineplot = NoWheelComboBox()
        self._units_combo_box_lineplot.setToolTip("Select the units for the lineplot.")
        self._export_workspace_button = QPushButton("Export Spectra to ADS")
        self._sum_spectra_checkbox = QCheckBox()
        self._sum_spectra_checkbox.setChecked(True)
        self._sum_spectra_checkbox.setText("Sum Selected Spectra")
        self._sum_spectra_checkbox.setToolTip(
            "Selected spectra will be converted to d-Spacing, summed, then converted back to the desired unit."
        )

        self._lists_vsplitter = QSplitter(Qt.Vertical)

        self._spacer = QWidget()
        self._spacer.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Expanding)

    def _set_layouts(self):
        parent_horizontal_layout = QHBoxLayout(self)
        parent_horizontal_layout.addWidget(self._parent_hsplitter)

        self._parent_hsplitter.addWidget(self._left_column_scroll)
        self._parent_hsplitter.addWidget(self._right_column_graphics)
        self._parent_hsplitter.setSizes([100, 200])

        self._left_column_scroll.setWidgetResizable(True)
        self._left_column_scroll.setWidget(self._left_column_tabs)
        self._left_column_scroll.setFrameShape(QFrame.NoFrame)

        self._left_column_tabs.addTab(self._left_column_home, "Home")
        self._left_column_tabs.addTab(self._left_column_settings, "Settings")
        self._left_column_tabs.addTab(self._left_column_component_tree, "Component Tree")

        left_column_component_layout = QVBoxLayout(self._left_column_component_tree)
        left_column_component_layout.addWidget(self.component_tree)

        left_column_home_layout = QVBoxLayout(self._left_column_home)
        left_column_home_layout.addWidget(self._projection_group_box)
        left_column_home_layout.addWidget(self._integration_limit_group_box)
        left_column_home_layout.addWidget(self._contour_range_group_box)
        left_column_home_layout.addWidget(self._picking_group_box)
        left_column_home_layout.addWidget(self._lineplot_options_group_box)
        left_column_home_layout.addWidget(self._lists_vsplitter)

        projection_layout = QVBoxLayout(self._projection_group_box)
        projection_first_row = QHBoxLayout()

        projection_first_row.addWidget(self._projection_combo_box)
        projection_first_row.addWidget(self._reset_projection)
        projection_layout.addLayout(projection_first_row)

        picking_layout = QVBoxLayout(self._picking_group_box)
        _add_widgets_in_columns(
            picking_layout,
            [
                self._rubberband_zoom,
                self._hover_pick,
                self._select_peaks,
                self._select_bank_tube,
                self._clear_point_picked_detectors,
            ],
        )

        settings_layout = QVBoxLayout(self._left_column_settings)
        u_offset_layout = QHBoxLayout(self._u_offset_widget)
        u_offset_layout.setContentsMargins(0, 0, 0, 0)
        u_offset_layout.addWidget(QLabel("Rotate"))
        u_offset_layout.addWidget(self._u_offset_slider)
        u_offset_layout.addWidget(self._u_offset_value_label)

        settings_layout.addWidget(self._aspect_ratio_check_box)
        settings_layout.addWidget(self._flip_beam_check_box)
        settings_layout.addWidget(self._rotate_180_check_box)
        settings_layout.addWidget(self._u_offset_widget)
        settings_layout.addWidget(self._show_monitors_check_box)
        settings_layout.addWidget(self._show_sample_position_check_box)
        settings_layout.addWidget(self._render_mode_combo_box)
        settings_layout.addWidget(self._count_scale_combo_box)
        settings_layout.addStretch(1)

        lineplot_options_layout = QVBoxLayout(self._lineplot_options_group_box)
        _add_widgets_in_columns(
            lineplot_options_layout,
            [self._units_combo_box_lineplot, self._export_workspace_button, self._sum_spectra_checkbox],
        )

        self._lists_vsplitter.addWidget(self._peaks_group_box)
        self._lists_vsplitter.addWidget(self._grouping_masking_group_box)
        self._lists_vsplitter.addWidget(self._detector_info_group_box)

        # TODO: Figure out if spacer still needed
        self._detector_info_group_box.setMaximumHeight(self._detector_info_group_box.sizeHint().height())
        self._lists_vsplitter.addWidget(self._spacer)
        self._lists_vsplitter.setStretchFactor(0, 1)  # peak_ws_group_box stretches
        self._lists_vsplitter.setStretchFactor(1, 1)  # grouping_masking_group_box stretches
        self._lists_vsplitter.setStretchFactor(2, 0)  # detector_group_box fixed
        self._lists_vsplitter.setStretchFactor(3, 1)  # spacer absorbs extra space
        self._lists_vsplitter.setChildrenCollapsible(False)

        peaks_layout = QVBoxLayout(self._peaks_group_box)
        # Both labels are long enough that a second column would only widen the panel
        _add_widgets_in_columns(peaks_layout, [self._start_adding_peaks_button, self._delete_all_selected_peaks_button], columns=1)
        peaks_layout.addWidget(self._peak_ws_list)

        grouping_masking_group_layout = QVBoxLayout(self._grouping_masking_group_box)
        grouping_masking_group_layout.addWidget(self._shapes_widget)
        grouping_masking_group_layout.addWidget(self._picking_masking_tab)

        shapes_layout = QHBoxLayout(self._shapes_widget)
        shapes_layout.addWidget(self._shape_selector_combo_box)
        shapes_layout.addWidget(self._add_shape_button)

        right_column_graphics_layout = QVBoxLayout(self._right_column_graphics)
        right_column_graphics_layout.addWidget(self._graphics_vsplitter)

        self._graphics_vsplitter.addWidget(self.main_plotter.app_window)
        self._graphics_vsplitter.addWidget(self._lineplot_widget)
        self._graphics_vsplitter.setStretchFactor(0, 5)
        self._graphics_vsplitter.setStretchFactor(1, 4)

        self._lineplot_layout = QVBoxLayout(self._lineplot_widget)
        self._lineplot_layout.addWidget(self._detector_figure_canvas)
        self._lineplot_layout.addWidget(self._plot_toolbar)

        self._left_column_scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self._left_column_scroll.setMinimumWidth(
            self._left_column_tabs.minimumSizeHint().width() + self._left_column_scroll.verticalScrollBar().sizeHint().width()
        )

    def closeEvent(self, event) -> None:
        """Closes view, not window"""
        self._closing = True
        with suppress(TypeError):
            for line_edit in self._line_edit_connections:
                line_edit.disconnect(self._line_edit_connections[line_edit])
        # Shut down any callbacks before closing the plotter and the figure
        if hasattr(self, "_presenter") and self._presenter is not None:
            self._presenter.handle_close()

        # Not via delete_current_overlaid_shape, which would call back into the closed presenter
        if self._shape_overlay_manager is not None:
            self._shape_overlay_manager.remove_shape()
            self._shape_overlay_manager = None
        # Drop the plotted lines, which hold the line plot workspace data
        self._detector_spectrum_fig.clear()

        # NOTE: Closing main plotter should be after presenter handle closing
        self.main_plotter.close()

        super().closeEvent(event)

    def close_window(self) -> None:
        # NOTE: Triggers window close, which in turn closes view
        try:
            self.window().close()
        except RuntimeError:
            pass  # Already deleted

    def check_sum_spectra_checkbox(self) -> None:
        self._sum_spectra_checkbox.setChecked(True)
        self._presenter.on_sum_spectra_checkbox_clicked()

    def is_maintain_aspect_ratio_checkbox_checked(self) -> bool:
        return self._aspect_ratio_check_box.isChecked()

    def store_maintain_aspect_ratio_option(self) -> None:
        self._store_checkbox_option(self._aspect_ratio_check_box, self._ASPECT_RATIO_SETTING_STRING)

    def store_render_mode_option(self) -> None:
        ConfigService.Instance()[self._RENDER_MODE_SETTING_STRING] = self._render_mode_combo_box.currentText()

    def store_flip_beam_option(self) -> None:
        self._store_checkbox_option(self._flip_beam_check_box, self._FLIP_BEAM_SETTING_STRING)

    def store_u_offset_option(self) -> None:
        ConfigService.Instance()[self._U_OFFSET_SETTING_STRING] = str(self.u_offset_degrees())

    def store_rotate_180_option(self) -> None:
        self._store_checkbox_option(self._rotate_180_check_box, self._ROTATE_180_SETTING_STRING)

    def _store_checkbox_option(self, checkbox: QCheckBox, config_key: str) -> None:
        option = "Yes" if checkbox.isChecked() else "No"
        ConfigService.Instance()[config_key] = option

    @staticmethod
    def _config_setting_int(config_key: str) -> int:
        try:
            return int(ConfigService.Instance()[config_key])
        except ValueError:
            return 0

    def set_add_selection_and_mask_buttons_enabled(self, enabled: bool):
        self._add_mask.setEnabled(enabled)
        self._add_selection.setEnabled(enabled)

    def set_create_from_selection_buttons_enabled(self, enabled: bool):
        self._create_mask_from_picked.setEnabled(enabled)
        self._create_selection_from_picked.setEnabled(enabled)

    def set_aspect_ratio_box_enabled(self, enabled):
        self._aspect_ratio_check_box.setEnabled(enabled)

    def set_flip_beam_box_enabled(self, enabled):
        self._flip_beam_check_box.setEnabled(enabled)

    def is_flip_beam_checkbox_checked(self) -> bool:
        return self._flip_beam_check_box.isChecked()

    def set_u_offset_slider_enabled(self, enabled):
        self._u_offset_widget.setEnabled(enabled)

    def set_rotate_180_box_enabled(self, enabled):
        self._rotate_180_check_box.setEnabled(enabled)

    def is_rotate_180_checkbox_checked(self) -> bool:
        return self._rotate_180_check_box.isChecked()

    def u_offset_degrees(self) -> int:
        return self._u_offset_slider.value() * self._U_OFFSET_STEP_DEGREES

    def reset_rotation_controls(self) -> None:
        """Return both rotation controls to their defaults without triggering a redraw for each one."""
        self._u_offset_slider.blockSignals(True)
        self._u_offset_slider.setValue(0)
        self._u_offset_slider.blockSignals(False)
        self._on_u_offset_slider_moved(self._u_offset_slider.value())
        self._rotate_180_check_box.setChecked(False)

    def _on_u_offset_slider_moved(self, value: int) -> None:
        self._u_offset_value_label.setText(f"{value * self._U_OFFSET_STEP_DEGREES}\N{DEGREE SIGN}")

    def is_show_monitors_checkbox_checked(self) -> bool:
        return self._show_monitors_check_box.isChecked()

    def _on_show_monitors_toggled(self, checked: bool) -> None:
        self._show_monitors_check_box.set_colour(self._presenter.monitor_colour if checked else _LIGHT_GREY)

    def is_show_sample_position_checkbox_checked(self) -> bool:
        return self._show_sample_position_check_box.isChecked()

    def _on_show_sample_position_toggled(self, checked: bool) -> None:
        self._show_sample_position_check_box.set_colour(self._presenter.sample_position_colour if checked else _LIGHT_GREY)

    def get_render_mode_option(self) -> str:
        return self._render_mode_combo_box.currentText()

    def set_render_mode_combo_enabled(self, enabled: bool) -> None:
        self._render_mode_combo_box.setEnabled(enabled)

    def cache_current_camera_position(self) -> None:
        self._last_camera_position = self.main_plotter.camera_position
        self._last_parallel_scale = self.main_plotter.parallel_scale

    def cache_current_selected_projection(self) -> None:
        self._last_selected_projection = self.current_selected_projection()

    def set_camera_to_cached_state(self) -> None:
        if self._last_selected_projection == self.current_selected_projection():
            self.main_plotter.camera_position = self._last_camera_position
            self.main_plotter.camera.parallel_scale = self._last_parallel_scale

    def reset_camera(self) -> None:
        if self._off_screen:
            return
        self.main_plotter.reset_camera()
        return

    def _add_min_max_group_box(self, parent_vbox_layout: QVBoxLayout) -> tuple[QLineEdit, QLineEdit, QDoubleRangeSlider, QPushButton]:
        """Creates a minimum and a maximum box (with labels) inside the given group box. The callbacks will be attached to textEdited
        signal of the boxes"""
        min_hbox = QHBoxLayout()
        min_hbox.addWidget(QLabel("Min"))
        min_edit = QLineEdit()
        max_float_64 = np.finfo(np.float64).max
        min_edit.setValidator(QDoubleValidator(0, max_float_64, 4, self))
        min_hbox.addWidget(min_edit)
        max_hbox = QHBoxLayout()
        max_hbox.addWidget(QLabel("Max"))
        max_edit = QLineEdit()
        max_edit.setValidator(QDoubleValidator(0, max_float_64, 4, self))
        max_hbox.addWidget(max_edit)
        reset_hbox = QHBoxLayout()
        reset_button = QPushButton("Reset")
        reset_hbox.addWidget(reset_button)

        slider = QDoubleRangeSlider(Qt.Orientation.Horizontal)
        slider.setRange(0, 1)
        slider_hbox = QHBoxLayout()
        slider_hbox.addWidget(slider)

        root_hbox = QHBoxLayout()
        root_hbox.addLayout(min_hbox)
        root_hbox.addLayout(max_hbox)
        root_hbox.addLayout(reset_hbox)

        parent_vbox_layout.addLayout(slider_hbox)
        parent_vbox_layout.addLayout(root_hbox)
        return (min_edit, max_edit, slider, reset_button)

    def set_contour_min_max_boxes(self, limits: tuple[float, float]) -> None:
        self._set_min_max_edit_boxes(self._contour_range_min_edit, self._contour_range_max_edit, limits)

    def set_integration_min_max_boxes(self, limits: tuple[float, float]) -> None:
        self._set_min_max_edit_boxes(self._integration_limit_min_edit, self._integration_limit_max_edit, limits)

    def _set_min_max_edit_boxes(self, min_edit: QLineEdit, max_edit: QLineEdit, limits: tuple[float, float]) -> None:
        min, max = limits

        def format_float(value):
            return f"{value:.4f}".rstrip("0").rstrip(".")

        min_edit.setText(format_float(min))
        max_edit.setText(format_float(max))

    def _add_connections_to_edits_and_slider(self, min_edit: QLineEdit, max_edit: QLineEdit, slider, presenter_callback: Callable):
        def set_slider(callled_from_min):
            def wrapped():
                try:
                    min_val, max_val = float(min_edit.text()), float(max_edit.text())
                except ValueError:
                    return
                if callled_from_min:
                    min_val = min(min_val, max_val)
                else:
                    max_val = max(min_val, max_val)
                slider.setValue((min_val, max_val))
                presenter_callback()
                return

            return wrapped

        # Connections to sync sliders and edits
        slider.valueChanged.connect(lambda lims: self._set_min_max_edit_boxes(min_edit, max_edit, lims))
        self._line_edit_connections[min_edit] = min_edit.editingFinished.connect(set_slider(callled_from_min=True))
        self._line_edit_connections[max_edit] = max_edit.editingFinished.connect(set_slider(callled_from_min=False))

    def _add_detector_info_boxes(self, parent_box: QVBoxLayout, label: str) -> QTextEdit:
        """Adds a text box to the given parent that is designed to show read-only information about the selected detector"""
        hbox = QHBoxLayout()
        hbox.addWidget(QLabel(label))
        line_edit = QTextEdit()
        line_edit.document().setTextWidth(line_edit.viewport().width())
        line_edit.setFixedHeight(27)
        line_edit.setReadOnly(True)
        line_edit.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        hbox.addWidget(line_edit)
        parent_box.addLayout(hbox)
        palette = line_edit.palette()
        palette.setColor(QPalette.Base, palette.color(QPalette.Window))
        line_edit.setPalette(palette)
        return line_edit

    def _add_tab(self, parent_tab: QWidget, label: str):
        tab_layout = QVBoxLayout(parent_tab)
        add_item_btn = QPushButton(f"Add {label}")
        clear_items_btn = QPushButton("Clear All")
        pre_list_layout = QHBoxLayout()
        pre_list_layout.addWidget(add_item_btn)
        pre_list_layout.addWidget(clear_items_btn)
        create_from_selection_btn = QPushButton("Create From Current Selection")
        create_from_selection_btn.setToolTip(f"Create a new {label} from the detectors currently selected in the projection.")
        item_list = WorkspaceListWidget()
        item_list.setSizeAdjustPolicy(QListWidget.AdjustToContents)
        item_list.setSelectionMode(QAbstractItemView.NoSelection)
        save_to_ws_btn = QPushButton()
        save_to_xml_btn = QPushButton()
        save_to_cal_btn = QPushButton()
        overwrite_btn = QPushButton()
        tab_layout.addLayout(pre_list_layout)
        tab_layout.addWidget(create_from_selection_btn)
        tab_layout.addWidget(item_list)
        _add_widgets_in_columns(tab_layout, [save_to_ws_btn, save_to_xml_btn, save_to_cal_btn, overwrite_btn])
        return (
            add_item_btn,
            create_from_selection_btn,
            clear_items_btn,
            item_list,
            save_to_ws_btn,
            save_to_xml_btn,
            save_to_cal_btn,
            overwrite_btn,
        )

    def subscribe_presenter(self, presenter) -> None:
        self._presenter = presenter
        self._count_scale_combo_box.addItems(self._presenter.count_scale_combo_options())
        self.refresh_peaks_ws_list()
        self.refresh_workspaces_in_list(CurrentTab.Masking)
        self.refresh_workspaces_in_list(CurrentTab.Grouping)

    def setup_connections_to_presenter(self) -> None:
        self._projection_combo_box.currentIndexChanged.connect(self._presenter.on_projection_option_changed)
        self._clear_point_picked_detectors.clicked.connect(self._presenter.on_clear_point_picked_detectors_clicked)
        self._hover_pick.toggled.connect(self._presenter.on_hover_pick_toggled)
        self._rubberband_zoom.toggled.connect(self._presenter.on_rubberband_zoom_toggled)
        self._contour_range_slider.sliderReleased.connect(self._presenter.on_contour_limits_updated)
        self._contour_range_reset.clicked.connect(self._presenter.on_contour_range_reset_clicked)
        self._integration_limit_slider.sliderReleased.connect(self._presenter.on_integration_limits_updated)
        self._integration_limit_reset.clicked.connect(self._presenter.on_integration_limits_reset_clicked)
        self._units_combo_box_sliders.currentIndexChanged.connect(self._presenter.on_sliders_unit_selected)
        self._units_combo_box_lineplot.currentIndexChanged.connect(self._presenter.on_lineplot_unit_selected)
        self._export_workspace_button.clicked.connect(self._presenter.on_export_workspace_clicked)
        self._sum_spectra_checkbox.clicked.connect(self._presenter.on_sum_spectra_checkbox_clicked)
        self._peak_ws_list.itemChanged.connect(self._presenter.on_peaks_workspace_selected)
        self._mask_list.itemChanged.connect(partial(self._presenter.on_list_item_selected, CurrentTab.Masking))
        self._selection_list.itemChanged.connect(partial(self._presenter.on_list_item_selected, CurrentTab.Grouping))
        self._save_mask_to_ws.clicked.connect(self._presenter.on_save_to_workspace_clicked)
        self._save_mask_to_xml.clicked.connect(self._presenter.on_save_mask_to_xml_clicked)
        self._save_mask_to_cal.clicked.connect(self._presenter.on_save_mask_to_cal_clicked)
        self._overwrite_mask.clicked.connect(self._presenter.on_apply_permanently_clicked)
        self._save_roi_to_ws.clicked.connect(self._presenter.on_save_to_workspace_clicked)
        self._save_grouping_to_ws.clicked.connect(self._presenter.on_save_grouping_to_ads_clicked)
        self._save_grouping_to_xml.clicked.connect(self._presenter.on_save_grouping_to_xml_clicked)
        self._save_grouping_to_cal.clicked.connect(self._presenter.on_save_grouping_to_cal_clicked)
        self._clear_masks.clicked.connect(self._presenter.on_clear_list_clicked)
        self._clear_selections.clicked.connect(self._presenter.on_clear_list_clicked)
        self._aspect_ratio_check_box.clicked.connect(self._presenter.on_aspect_ratio_check_box_clicked)
        self._delete_all_selected_peaks_button.clicked.connect(self._presenter.on_delete_all_selected_peaks_clicked)
        self._start_adding_peaks_button.toggled.connect(self._presenter.on_start_adding_peaks_toggled)
        self._show_monitors_check_box.clicked.connect(self._presenter.on_show_monitors_check_box_clicked)
        self._show_monitors_check_box.toggled.connect(self._on_show_monitors_toggled)
        self._show_sample_position_check_box.clicked.connect(self._presenter.on_show_sample_position_check_box_clicked)
        self._show_sample_position_check_box.toggled.connect(self._on_show_sample_position_toggled)
        self._count_scale_combo_box.currentIndexChanged.connect(self._presenter.on_count_scale_selected)
        self._flip_beam_check_box.clicked.connect(self._presenter.on_flip_beam_check_box_clicked)
        self._reset_projection.clicked.connect(self._presenter.on_reset_projection_clicked)
        self._rotate_180_check_box.clicked.connect(self._presenter.on_rotate_180_check_box_clicked)
        self._u_offset_slider.sliderMoved.connect(self._on_u_offset_slider_moved)
        self._u_offset_slider.valueChanged.connect(self._on_u_offset_slider_moved)
        self._u_offset_slider.valueChanged.connect(self._presenter.on_u_offset_changed)
        self._render_mode_combo_box.currentIndexChanged.connect(self._presenter.on_render_mode_changed)

        self._add_connections_to_edits_and_slider(
            self._contour_range_min_edit,
            self._contour_range_max_edit,
            self._contour_range_slider,
            self._presenter.on_contour_limits_updated,
        )
        self._add_connections_to_edits_and_slider(
            self._integration_limit_min_edit,
            self._integration_limit_max_edit,
            self._integration_limit_slider,
            self._presenter.on_integration_limits_updated,
        )

        self._add_shape_button.toggled.connect(self.add_selected_shape)

        self._add_mask.clicked.connect(self._presenter.on_add_item_clicked)
        self._add_mask.setDisabled(True)
        self._add_selection.clicked.connect(self._presenter.on_add_item_clicked)
        self._add_selection.setDisabled(True)

        self._create_mask_from_picked.clicked.connect(self._presenter.on_create_item_from_selection_clicked)
        self._create_selection_from_picked.clicked.connect(self._presenter.on_create_item_from_selection_clicked)
        self.set_create_from_selection_buttons_enabled(False)

    def is_select_peaks_checked(self) -> bool:
        return self._select_peaks.isChecked()

    def set_select_peaks_enabled(self, enabled: bool) -> None:
        self._select_peaks.setEnabled(enabled)

    def is_select_bank_tube_checked(self) -> bool:
        return self._select_bank_tube.isChecked()

    def add_selected_shape(self, checked: bool = False) -> None:
        if not checked:
            self.delete_current_overlaid_shape()
            return

        selected_shape = self._shape_selector_combo_box.currentText()
        for label, add_widget_function in self._shape_options:
            if label == selected_shape:
                add_widget_function()
                return

    def set_overlaid_shape_controls_enabled(self, enabled: bool) -> None:
        self._shape_selector_combo_box.setEnabled(enabled)
        self._add_shape_button.setEnabled(enabled)

    def set_overlaid_shape_controls_checked(self, checked: bool) -> None:
        self._add_shape_button.setChecked(checked)

    def is_rubberband_zoom_toggled(self) -> bool:
        return self._rubberband_zoom.isChecked()

    def set_hover_pick_checked(self, checked: bool) -> None:
        self._hover_pick.setChecked(checked)

    def set_hover_pick_enabled(self, enabled: bool) -> None:
        self._hover_pick.setEnabled(enabled)

    def is_hover_pick_mode_checked(self) -> bool:
        return self._hover_pick.isChecked()

    def set_rubberband_zoom_checked(self, checked):
        self._rubberband_zoom.setChecked(checked)

    def set_rubberband_zoom_enabled(self, enabled):
        self._rubberband_zoom.setEnabled(enabled)

    def set_clear_point_picked_detectors_disabled(self, disabled):
        self._clear_point_picked_detectors.setDisabled(disabled)

    def set_sum_spectra_checkbox_disabled(self, disabled):
        self._sum_spectra_checkbox.setDisabled(disabled)

    def set_sum_spectra_selected(self, selected: bool) -> None:
        self._sum_spectra_checkbox.setChecked(selected)

    def set_select_bank_tube_disabled(self, disabled):
        self._select_bank_tube.setDisabled(disabled)

    def set_start_adding_peaks_checked(self, checked):
        self._start_adding_peaks_button.setChecked(checked)

    def set_peaks_workspaces_enabled(self, enabled: bool) -> None:
        """Enable or disable the whole peaks workspaces group, including its buttons.

        The ticks in the list are kept, so the overlays come back if the group is enabled again.
        """
        self._peaks_group_box.setEnabled(enabled)
        self._peaks_group_box.setToolTip(
            "" if enabled else "Peaks can only be shown on a workspace in TOF, dSpacing, Wavelength or MomentumTransfer."
        )

    def set_start_adding_peaks_enabled(self, enabled: bool) -> None:
        """Enable or disable the peak adding mode button, leaving the mode first if disabling it.

        Unchecking with signals left on lets the presenter tear the mode down as usual.
        """
        if not enabled and self._start_adding_peaks_button.isChecked():
            self._start_adding_peaks_button.setChecked(False)
        self._start_adding_peaks_button.setEnabled(enabled)
        self._start_adding_peaks_button.setToolTip(
            ""
            if enabled
            else "Peaks can only be added to a workspace in TOF, dSpacing, Wavelength or MomentumTransfer, "
            "and whose units can be converted."
        )

    def set_export_workspace_button_disabled(self, disabled):
        self._export_workspace_button.setDisabled(disabled)

    def delete_current_overlaid_shape(self):
        if self._shape_overlay_manager is not None:
            self._shape_overlay_manager.remove_shape()
            self._shape_overlay_manager = None
        self._presenter.on_overlaid_shape_removed()

    def is_active_current_overlaid_shape(self) -> bool:
        return self._shape_overlay_manager is not None

    def refresh_peaks_ws_list(self) -> None:
        self._peak_ws_list.refresh_items(self._presenter.peaks_workspaces_in_ads(), colours=self._COLOURS)

    def refresh_workspaces_in_list(self, kind: CurrentTab) -> None:
        list_to_refresh = self._mask_list if kind is CurrentTab.Masking else self._selection_list
        list_to_refresh.refresh_items(
            self._presenter.get_list_keys_from_workspaces_in_ads(kind), keys_cached_in_model=self._presenter.cached_keys(kind)
        )

    def _cache_and_uncheck_list(self, list_widget: WorkspaceListWidget) -> dict:
        cache = {}
        for i in range(list_widget.count()):
            item = list_widget.item(i)
            cache[i] = item.checkState()
            item.setCheckState(Qt.Unchecked)
        return cache

    def _restore_list(self, list_widget: WorkspaceListWidget, cache):
        """Restore check states from cache."""
        for i in range(list_widget.count()):
            if i in cache:
                list_widget.item(i).setCheckState(cache[i])

    def disable_and_uncheck_selection_list(self) -> None:
        self._selection_list_cache = self._cache_and_uncheck_list(self._selection_list)
        self._selection_tab.setEnabled(False)

    def enable_and_restore_selection_list(self) -> None:
        self._restore_list(self._selection_list, self._selection_list_cache)
        self._selection_tab.setEnabled(True)

    def set_list_enabled(self, kind: CurrentTab, enabled: bool):
        if kind is CurrentTab.Grouping:
            self._selection_tab.setEnabled(enabled)
        elif kind is CurrentTab.Masking:
            self._mask_tab.setEnabled(enabled)

    def select_peaks_workspace(self, peaks_ws: str) -> None:
        for list_i in range(self._peak_ws_list.count()):
            list_item = self._peak_ws_list.item(list_i)
            if list_item.text() == peaks_ws:
                list_item.setCheckState(Qt.Checked)
                return

    def set_delete_all_selected_peaks_button_enabled(self, is_enabled: bool) -> None:
        self._delete_all_selected_peaks_button.setEnabled(is_enabled)

    def set_unit_combo_options(self, options: list[str], sliders_unit: str | None = None, lineplot_unit: str | None = None) -> None:
        """Replace the entries of both unit combo boxes, selecting the given units where they are
        among the options, and the first option otherwise.

        Signals are blocked while they are refilled: clearing a populated combo emits
        currentIndexChanged for rows on their way out, which the presenter would act on.
        """
        for combo_box, unit in ((self._units_combo_box_sliders, sliders_unit), (self._units_combo_box_lineplot, lineplot_unit)):
            was_blocked = combo_box.blockSignals(True)
            try:
                combo_box.clear()
                combo_box.addItems(options)
                if unit in options:
                    combo_box.setCurrentIndex(options.index(unit))
            finally:
                combo_box.blockSignals(was_blocked)

    def set_unit_combo_boxes_enabled(self, enabled: bool) -> None:
        self._units_combo_box_sliders.setEnabled(enabled)
        self._units_combo_box_lineplot.setEnabled(enabled)

    def current_selected_sliders_unit(self) -> str:
        """Get the currently selected unit from the combo box"""
        return self._units_combo_box_sliders.currentText()

    def current_selected_lineplot_unit(self) -> str:
        """Get the currently selected unit from the combo box"""
        return self._units_combo_box_lineplot.currentText()

    def current_selected_count_scale(self) -> str:
        """Get the currently selected display scale for integrated counts"""
        return self._count_scale_combo_box.currentText()

    def sum_spectra_selected(self) -> bool:
        return self._sum_spectra_checkbox.isChecked()

    def get_integration_limits(self) -> tuple[float, float]:
        return self._integration_limit_slider.value()

    def set_integration_range_limits(self, integration_limits: tuple[float, float]) -> None:
        self._set_range_controls(
            self._integration_limit_min_edit,
            self._integration_limit_max_edit,
            self._integration_limit_slider,
            self._integration_limit_reset,
            integration_limits,
        )

    def get_contour_limits(self) -> tuple[float, float]:
        return self._contour_range_slider.value()

    def set_contour_range_limits(self, contour_limits: tuple[int, int]) -> None:
        self._set_range_controls(
            self._contour_range_min_edit,
            self._contour_range_max_edit,
            self._contour_range_slider,
            self._contour_range_reset,
            contour_limits,
        )

    def _set_range_controls(
        self, min_edit: QLineEdit, max_edit: QLineEdit, slider: QDoubleRangeSlider, reset_button: QPushButton, limits: tuple[float, float]
    ) -> None:
        lower, upper = limits
        enabled = bool(upper > lower)
        for widget in (min_edit, max_edit, slider, reset_button):
            widget.setEnabled(enabled)
        if not enabled:
            self._set_min_max_edit_boxes(min_edit, max_edit, limits)
            return
        slider.setRange(*limits)
        slider.setValue(limits)

    @_skip_if_closing
    def set_plotter_scalar_bar_range(self, clim: tuple[int, int], label: str, display_title: str | None = None) -> None:
        """Set the range of the colours displayed, i.e. the legend"""
        if clim[0] >= clim[1]:
            return
        self.main_plotter.update_scalar_bar_range(clim, label)

        if display_title is None:
            return
        self.main_plotter.scalar_bars[self._presenter._counts_label].SetTitle(display_title)

    def set_projection_combo_options(self, options: list[str]) -> None:
        self._projection_combo_box.addItems(options)

    def set_default_projection(self, proj: ProjectionType):
        self._projection_combo_box.setCurrentText(proj.value)

    def current_selected_projection(self) -> str:
        return self._projection_combo_box.currentText()

    @_skip_if_closing
    def add_simple_shape(self, mesh: PolyData, colour=None, pickable=False) -> None:
        """Draw the given mesh in the main plotter window"""
        self.main_plotter.add_mesh(mesh, color=colour, pickable=pickable)

    @_skip_if_closing
    def run_on_main_thread(self, func: Callable, *args, **kwargs):
        """Run *func* on the Qt thread and return its result.

        Every public method of this class is wrapped in a blocking
        ``QAppThreadCall`` by the ``@run_on_qapp_thread`` decorator, so calling
        this one from the presenter's callback worker thread hands the work to
        the Qt thread and waits for it.  Anything that mutates ``main_plotter``
        needs that: VTK removes an actor by releasing its graphics resources,
        which makes the OpenGL context current and fails when the Qt thread
        already holds it.

        Methods on this class get that protection for free.  This exists for the
        calls that reach the plotter directly instead — the renderers, which are
        handed ``main_plotter`` and add actors to it themselves.
        """
        return func(*args, **kwargs)

    @_skip_if_closing
    def clear_main_plotter(self) -> None:
        self.delete_current_overlaid_shape()
        self.main_plotter.clear()

    @_skip_if_closing
    def enable_parallel_projection(self) -> None:
        self.main_plotter.view_xy()
        self.main_plotter.enable_parallel_projection()

    def _register_shape_changed_callback(self) -> None:
        """Make the line plot follow the overlaid shape.

        The overlay manager fires the callback whenever the shape is dragged, resized or
        rotated. It is also called once here so the plot reflects the shape where it is
        first drawn.
        """
        if self._shape_overlay_manager is None:
            return
        self._shape_overlay_manager.set_on_shape_changed(self._presenter.on_shape_changed)
        self._presenter.on_shape_changed()

    @_ensure_overlay_manager
    def add_circle_widget(self) -> None:
        """Add a circle selection shape centred on the viewport."""
        return CircleSelectionShape(cx=0.5, cy=0.5, radius=0.15)

    @_ensure_overlay_manager
    def add_rectangular_widget(self) -> None:
        """Add a rectangle selection shape in the middle third of the viewport."""
        return RectangleSelectionShape(cx=0.5, cy=0.5, half_w=1.0 / 6.0, half_h=1.0 / 6.0)

    @_ensure_overlay_manager
    def add_ellipse_widget(self) -> None:
        """Add an ellipse selection shape centred on the viewport."""
        return EllipseSelectionShape(cx=0.5, cy=0.5, half_a=1.0 / 6.0, half_b=1.0 / 6.0)

    @_ensure_overlay_manager
    def add_annulus_widget(self) -> None:
        """Add an annulus (ring) selection shape centred on the viewport."""
        return AnnulusSelectionShape(cx=0.5, cy=0.5, inner_radius=0.06, outer_radius=0.15)

    @_ensure_overlay_manager
    def add_hollow_rectangle_widget(self) -> None:
        """Add a hollow rectangle (frame) selection shape centred on the viewport."""
        return HollowRectangleSelectionShape(
            cx=0.5, cy=0.5, outer_half_width=0.12, outer_half_height=0.08, inner_half_width=0.06, inner_half_height=0.04
        )

    def display_to_world_coords(self, x, y, z):
        # Convert from display coordinates to world coordinates
        renderer = self.main_plotter.renderer
        renderer.SetDisplayPoint(x, y, z)
        renderer.DisplayToWorld()
        world_x, world_y, world_z, world_w = renderer.GetWorldPoint()
        return world_x / world_w, world_y / world_w, world_z / world_w

    def world_to_display(self, x, y, z):
        # Convert from world coordinates to display coordinates
        renderer = self.main_plotter.renderer
        renderer.SetWorldPoint(x, y, z, 1.0)
        renderer.WorldToDisplay()
        display_x, display_y, display_z = renderer.GetDisplayPoint()
        return display_x, display_y, display_z

    def get_shape_mask(self, points: np.ndarray) -> np.ndarray:
        """Return a boolean mask of which 3D points are inside the current selection shape.

        Points are projected to normalised viewport coordinates and tested
        against the active Chart2D overlay shape.  Returns an array of False
        if no shape is active.
        """
        if self._shape_overlay_manager is None:
            return np.zeros(len(points), dtype=bool)
        return self._shape_overlay_manager.get_shape_mask(points)

    def project_and_cache_detector_points(self, points: np.ndarray):
        """Project *points* to chart-data coords on the main thread and cache.

        Uses VTK's own ``WorldToDisplay`` for guaranteed accuracy.  Must be
        called on the main/Qt thread **before** queuing background work that
        calls ``get_shape_mask``.
        """
        if self._shape_overlay_manager is not None:
            self._shape_overlay_manager.project_and_cache_points(points)

    @_skip_if_closing
    def add_rgba_mesh(self, mesh: PolyData, scalars: np.ndarray | str):
        """Draw the given mesh in the main plotter window, and set the colours manually with RGBA numbers"""
        self.main_plotter.add_mesh(mesh, scalars=scalars, rgba=True, pickable=False, render_points_as_spheres=True, point_size=10)

    @_skip_if_closing
    def show_axes(self) -> None:
        """Show axes on the main plotter"""
        if not self.main_plotter.off_screen:
            self.main_plotter.show_axes()

    def set_camera_focal_point(self, focal_point: np.ndarray) -> None:
        """Set the camera focal point on the main plotter"""
        self.main_plotter.camera.focal_point = focal_point

    @_skip_if_closing
    def show_plot_for_detectors(self, workspace: Workspace2D, integration_limits, keep_x_limits: bool = False) -> None:
        """Plot all the given spectra, where they are defined by their workspace indices, not the spectra numbers

        With keep_x_limits, the x range already shown is kept, e.g. so a zoomed-in peak stays in view while
        an overlaid shape is moved or resized, and the y range is fitted to the data in that x range.
        """
        previous_x_limits = self._detector_spectrum_axes.get_xlim() if keep_x_limits and self._lineplot_has_spectra else None
        self._detector_spectrum_axes.clear()
        self._lineplot_has_spectra = False
        if workspace is not None and workspace.getNumberHistograms() > 0:
            # Spectra that could not be summed are plotted unsummed, and need telling apart
            sum_spectra = self.sum_spectra_selected() and workspace.getNumberHistograms() == 1
            spectra = workspace.getSpectrumNumbers()
            for spec in spectra:
                self._detector_spectrum_axes.plot(workspace, specNum=spec, label=f"Spectrum {spec}" if not sum_spectra else None)
            if not sum_spectra:
                self._detector_spectrum_axes.legend(fontsize=8.0).set_draggable(True)
            for line in self._lineplot_overlays:
                self._detector_spectrum_axes.add_line(line)
            self._lineplot_has_spectra = True
            if previous_x_limits is not None:
                self._detector_spectrum_axes.set_xlim(*previous_x_limits)
                self._fit_lineplot_y_limits_to_visible_data()
            else:
                self._detector_spectrum_axes.set_xlim(integration_limits[0], integration_limits[1])

        self.redraw_lineplot()

    def _fit_lineplot_y_limits_to_visible_data(self) -> None:
        """Set the y limits of the line plot to cover the spectra within the current x limits."""
        axes = self._detector_spectrum_axes
        x_min, x_max = sorted(axes.get_xlim())
        log_scale = axes.get_yscale() == "log"
        y_min, y_max = np.inf, -np.inf
        for line in axes.lines:
            if line in self._lineplot_overlays:
                continue
            x = np.asarray(line.get_xdata(), dtype=float)
            y = np.asarray(line.get_ydata(), dtype=float)
            visible = (x >= x_min) & (x <= x_max) & np.isfinite(y)
            if log_scale:
                visible &= y > 0
            if np.any(visible):
                y_min = min(y_min, y[visible].min())
                y_max = max(y_max, y[visible].max())
        if not np.isfinite(y_min):
            # Nothing to show in this x range, so leave the y limits to matplotlib
            return
        if log_scale:
            axes.set_ylim(y_min / 1.1, y_max * 1.1)
            return
        margin = axes.margins()[1] * (y_max - y_min) if y_max > y_min else max(abs(y_max) * 0.05, 0.5)
        axes.set_ylim(y_min - margin, y_max + margin)

    def set_selected_detector_info(self, detector_infos: list[DetectorInfo]) -> None:
        """For a list of detectors, with their info wrapped up in a class, update all of the info text boxes"""
        self._detector_info_group_box.setVisible(bool(detector_infos))
        self._set_detector_edit_text(self._detector_name_edit, detector_infos, lambda d: d.name)
        self._set_detector_edit_text(self._detector_id_edit, detector_infos, lambda d: str(d.detector_id))
        self._set_detector_edit_text(self._detector_workspace_index_edit, detector_infos, lambda d: str(d.workspace_index))
        self._set_detector_edit_text(self._detector_component_path_edit, detector_infos, lambda d: d.component_path)
        self._set_detector_edit_text(
            self._detector_xyz_edit,
            detector_infos,
            lambda d: f"x: {d.xyz_position[0]:.3f}, y: {d.xyz_position[1]:.3f}, z: {d.xyz_position[2]:.3f}",
        )
        self._set_detector_edit_text(
            self._detector_spherical_position_edit,
            detector_infos,
            lambda d: f"r: {d.spherical_position[0]:.3f}, 2\u03b8: {d.spherical_position[1]:.1f}, \u03c6: {d.spherical_position[2]:.1f}",
        )
        self._set_detector_edit_text(self._detector_pixel_counts_edit, detector_infos, lambda d: str(d.pixel_counts))

    def set_relative_detector_angle(self, angle: float | None) -> None:
        angle_text = "Select exactly two detectors to show angle" if angle is None else f"{angle:.4f}"
        self._detector_relative_angle_edit.setPlainText(angle_text)

    def _set_detector_edit_text(
        self, edit_box: QTextEdit, detector_infos: list[DetectorInfo], property_lambda: Callable[[DetectorInfo], str]
    ) -> None:
        """Set the text in one of the detector info boxes"""
        edit_box.setPlainText("; ".join(property_lambda(d) for d in detector_infos))

    def selected_peaks_workspaces(self) -> list[str]:
        return [
            self._peak_ws_list.item(row_index).text()
            for row_index in range(self._peak_ws_list.count())
            if self._peak_ws_list.item(row_index).checkState() != Qt.CheckState.Unchecked
        ]

    @_skip_if_closing
    def clear_overlay_meshes(self) -> None:
        for mesh in self._overlay_meshes:
            self.main_plotter.remove_actor(mesh[0])
            self.main_plotter.remove_actor(mesh[1])
        self._overlay_meshes.clear()

    def has_any_peak_overlays_in_pyvista_plotter(self) -> bool:
        return bool(self._overlay_meshes)

    @_skip_if_closing
    def clear_lineplot_overlays(self) -> None:
        for line in self._lineplot_overlays:
            if line in self._detector_spectrum_axes.lines:
                line.remove()
        self._lineplot_overlays.clear()
        for text in self._detector_spectrum_axes.texts:
            text.remove()

    @_skip_if_closing
    def plot_overlay_meshes(
        self, positions_by_pws: list[np.ndarray], labels_by_pws: list[list[str]], selected_workspaces: list[str]
    ) -> None:
        for positions, labels, ws_key in zip(positions_by_pws, labels_by_pws, selected_workspaces):
            if len(positions) == 0:
                continue

            items = self._peak_ws_list.findItems(ws_key, Qt.MatchExactly)
            if not items:
                continue
            item_color = items[0].foreground().color().name()

            points_actor = self.main_plotter.add_points(
                positions, color=item_color, point_size=15, render_points_as_spheres=True, opacity=0.2
            )
            labels_actor = self.main_plotter.add_point_labels(
                positions,
                labels,
                font_size=15,
                font_family="times",
                show_points=False,
                always_visible=True,
                fill_shape=False,
                shape_opacity=0,
                text_color=item_color,
            )
            self._overlay_meshes.append((points_actor, labels_actor))

    @_skip_if_closing
    def plot_lineplot_peak_overlays(
        self, x_by_pws: list[list[float]], labels_by_pws: list[list[str]], selected_workspaces: list[str]
    ) -> None:
        for x_values, labels, ws_key in zip(x_by_pws, labels_by_pws, selected_workspaces):
            if len(x_values) == 0:
                continue

            items = self._peak_ws_list.findItems(ws_key, Qt.MatchExactly)
            if not items:
                continue
            item_color = items[0].foreground().color().name()

            for x, label in zip(x_values, labels):
                self._lineplot_overlays.append(self._detector_spectrum_axes.axvline(x, color=item_color, linestyle="--"))
                peak_label = self._detector_spectrum_axes.text(
                    x,
                    0.99,
                    label,
                    transform=self._detector_spectrum_axes.get_xaxis_transform(),
                    color=item_color,
                    ha="right",
                    va="top",
                    fontsize=8,
                    rotation=90,
                )
                peak_label.set_in_layout(False)
            self.redraw_lineplot()

    @_skip_if_closing
    def redraw_lineplot(self) -> None:
        self._detector_figure_canvas.draw()

    def get_current_selected_tab(self) -> CurrentTab:
        index = self._picking_masking_tab.currentIndex()
        tab_name = self._picking_masking_tab.tabText(index)
        return CurrentTab(tab_name)

    def get_current_selected_list_widget(self) -> QListWidget:
        return self._mask_list if self.get_current_selected_tab() == CurrentTab.Masking else self._selection_list

    def selected_items_in_list(self, kind: CurrentTab) -> list[str]:
        list_to_read_from = self._mask_list if kind is CurrentTab.Masking else self._selection_list
        return [
            list_to_read_from.item(row_index).text()
            for row_index in range(list_to_read_from.count())
            if list_to_read_from.item(row_index).checkState() != Qt.CheckState.Unchecked
        ]

    def set_new_item_key(self, kind: CurrentTab, new_key: str) -> None:
        list_to_modify = self._mask_list if kind is CurrentTab.Masking else self._selection_list
        list_item = QListWidgetItem(new_key, list_to_modify)
        list_item.setCheckState(Qt.Checked)

    def clear_item_list(self, kind: CurrentTab):
        list_to_clear = self._mask_list if kind is CurrentTab.Masking else self._selection_list
        # Iterate backwards otherwise breaks indexing
        for i in range(list_to_clear.count() - 1, -1, -1):
            item = list_to_clear.item(i)
            if item.text() not in self._presenter.cached_keys(kind):
                # Skip items that are workspaces
                continue
            removed = list_to_clear.takeItem(i)
            del removed

    def _on_axes_click_during_peak_selection(self, event) -> None:
        if self._plot_toolbar.zoom_enabled() or self._plot_toolbar.pan_enabled():
            # Delegate to matplotlib's default click callbacks when zoom is active.
            for callback in self._default_lineplot_callbacks.values():
                callback(event)
            return
        if event.inaxes is not self._detector_spectrum_axes or event.xdata is None:
            return
        if event.button == 1:  # Left click
            self._presenter.on_peak_selected_in_lineplot(event.xdata, "left")
        elif event.button == 3:  # Right click
            self._presenter.on_peak_selected_in_lineplot(event.xdata, "right")

    def start_peak_selection_in_lineplot(self) -> None:
        if self._lineplot_peak_cursor is not None:
            self.end_peak_selection_in_lineplot()
        self._lineplot_peak_cursor = Cursor(self._detector_spectrum_axes, color="tab:red", linewidth=1, horizOn=False)
        for cid in self._default_lineplot_callbacks:
            self._detector_figure_canvas.mpl_disconnect(cid)
        self._figure_canvas_click_id = self._detector_figure_canvas.mpl_connect(
            "button_press_event", self._on_axes_click_during_peak_selection
        )

    def end_peak_selection_in_lineplot(self) -> None:
        if self._lineplot_peak_cursor is None:
            return
        self._detector_figure_canvas.mpl_disconnect(self._figure_canvas_click_id)
        new_lineplot_callbacks = {}
        for cid, func in self._default_lineplot_callbacks.items():
            new_cid = self._detector_figure_canvas.mpl_connect("button_press_event", func)
            new_lineplot_callbacks[new_cid] = func
        self._default_lineplot_callbacks = new_lineplot_callbacks
        self._figure_canvas_click_id = None
        del self._lineplot_peak_cursor
        self._lineplot_peak_cursor = None
        self._detector_figure_canvas.draw_idle()

    def get_filename_from_dialog(self, file_filter: str):
        # NOTE: Needs to be in view to run in main thread
        return open_a_file_dialog(
            accept_mode=QFileDialog.AcceptSave,
            file_mode=QFileDialog.AnyFile,
            file_filter=file_filter,
            directory=ConfigService["defaultsave.directory"],
        )
