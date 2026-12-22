# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2025 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL-3.0+
from instrumentview.FullInstrumentViewPresenter import FullInstrumentViewPresenter
from instrumentview.FullInstrumentViewModel import FullInstrumentViewModel
from instrumentview.Globals import CurrentTab
from instrumentview.Peaks.DetectorPeaks import DetectorPeaks
from instrumentview.Peaks.Peak import Peak
from instrumentview.Projections.ProjectionType import ProjectionType
from instrumentview.renderers.shape_renderer import ShapeRenderer
from instrumentview.renderers.side_by_side_shape_renderer import SideBySideShapeRenderer
from instrumentview.renderers.point_cloud_renderer import PointCloudRenderer


import numpy as np
from mantid.simpleapi import CreateSampleWorkspace
from vtkmodules.vtkRenderingCore import vtkCamera

import unittest
from unittest import mock
from unittest.mock import MagicMock, PropertyMock


class TestFullInstrumentViewPresenter(unittest.TestCase):
    def setUp(self):
        self._mock_view = MagicMock()
        self._mock_view.current_selected_projection.return_value = ProjectionType.CYLINDRICAL_Y
        self._mock_view.get_render_mode_option.return_value = "Points"
        self._mock_view.is_hover_pick_mode_checked.return_value = False
        self._mock_view._RENDER_MODE_POINTS = "Points (Fastest)"
        self._mock_view._RENDER_MODE_SHAPES_FAST = "Approximated Shapes (Fast)"
        self._mock_view._RENDER_MODE_RAW_SHAPES = "Raw Shapes (Slowest)"
        self._mock_view.u_offset_degrees.return_value = 0
        self._mock_view.is_rotate_180_checkbox_checked.return_value = False
        self._mock_view.is_select_peaks_checked.return_value = False
        self._mock_view.is_select_bank_tube_checked.return_value = False
        self._mock_view.get_contour_limits.return_value = (0.0, 1.0)
        self._mock_view.selected_peaks_workspaces.return_value = []
        self._mock_view.run_on_main_thread.side_effect = lambda func, *args, **kwargs: func(*args, **kwargs)
        # The shape renderers outline picked detectors with a silhouette, which
        # needs a real camera: the outline depends on where the scene is viewed from.
        self._mock_view.main_plotter.renderer.GetActiveCamera.return_value = vtkCamera()
        self._ws = CreateSampleWorkspace(OutputWorkspace="TestFullInstrumentViewPresenter", EnableLogging=False)
        self._model = FullInstrumentViewModel(self._ws)
        self._presenter = self._create_test_presenter()
        self._presenter._point_cloud_renderer = MagicMock(spec=PointCloudRenderer)
        self._presenter._shape_renderer = MagicMock(spec=ShapeRenderer)
        self._presenter._shape_renderer_full = MagicMock(spec=ShapeRenderer)
        self._presenter._sbs_shape_renderer = MagicMock(spec=SideBySideShapeRenderer)
        self._presenter._sbs_shape_renderer_full = MagicMock(spec=SideBySideShapeRenderer)
        self._presenter._renderer = self._presenter._point_cloud_renderer
        self._mock_view.reset_mock()
        self._mock_view.selected_peaks_workspaces.return_value = []

    def tearDown(self):
        self._presenter.handle_close()
        self._ws.delete()

    def _create_test_presenter(self) -> FullInstrumentViewPresenter:
        with mock.patch("instrumentview.FullInstrumentViewPresenter.InstrumentViewADSObserver"):
            return FullInstrumentViewPresenter(self._mock_view, self._model)

    def _create_detector_peaks(self, det_id: int) -> DetectorPeaks:
        return DetectorPeaks([Peak(det_id, 0, 0, (1, 1, 1), 100, 1000, 100, 100)])

    def test_update_plotter(self):
        self._presenter.update_plotter()
        self.assertEqual(self._model.projection_type, ProjectionType.CYLINDRICAL_Y)
        self._mock_view.clear_main_plotter.assert_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_integration_limits_reset_clicked")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_contour_limits_updated")
    def test_update_plotter_false_preserves_contour_limits(self, mock_on_contour_limits_updated, mock_on_integration_limits_reset):
        """Test that update_plotter(False) preserves contour limits by calling on_contour_limits_updated
        instead of resetting them via on_integration_limits_reset_clicked."""
        self._presenter.update_plotter(False)
        mock_on_contour_limits_updated.assert_called_once()
        mock_on_integration_limits_reset.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_contour_range_reset_clicked")
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.update_integration_range")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.set_view_integration_limits")
    def test_on_integration_limits_updated_true(
        self, mock_set_view_integration_limits, mock_update_integration_range, mock_on_contour_range_reset_clicked
    ):
        self._mock_view.get_integration_limits.return_value = (0, 100)
        self._presenter.on_integration_limits_updated()
        mock_update_integration_range.assert_called_with(entire_range=False)
        mock_set_view_integration_limits.assert_called_once()
        mock_on_contour_range_reset_clicked.assert_called_once()

    def test_set_view_contour_limits(self):
        self._model._counts_limits = (0, 100)
        self._presenter.set_view_contour_limits()
        self._mock_view.set_plotter_scalar_bar_range.assert_called_once_with(
            (0, 100), self._presenter._counts_label, display_title=self._presenter._counts_label
        )

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_line_plot_ws_and_draw")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_contour_range_reset_clicked")
    def test_set_view_integration_limits(self, mock_on_contour_range_reset_clicked, mock_update_line_plot):
        self._mock_view.current_selected_lineplot_unit.return_value = "MyUnit"
        self._model._counts = np.zeros(200)
        mesh = MagicMock()
        mesh.point_data = {}
        self._presenter._detector_mesh = mesh
        self._presenter._renderer.set_detector_scalars.side_effect = lambda m, counts, label: m.point_data.update({label: counts})
        self._presenter.set_view_integration_limits()
        np.testing.assert_allclose(mesh.point_data[self._presenter._counts_label], self._model.detector_counts)
        mock_on_contour_range_reset_clicked.assert_called_once()
        mock_update_line_plot.assert_called_once_with("MyUnit")

    def test_generate_single_colour(self):
        green_vector = self._presenter.generate_single_colour(2, (0, 255, 0), 0)
        self.assertEqual(len(green_vector), 2)
        self.assertTrue(green_vector.all(where=[0, 1, 0, 0]))

    @mock.patch("instrumentview.FullInstrumentViewPresenter.InteractorStyles")
    def test_reload_interactor_styles_single(self, mock_interactor_styles):
        self._reload_interactor_styles(select_peaks=False, select_bank_tube=False)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.InteractorStyles")
    def test_reload_interactor_styles_bank_tube(self, mock_interactor_styles):
        self._reload_interactor_styles(select_peaks=False, select_bank_tube=True)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.InteractorStyles")
    def test_reload_interactor_styles_select_peaks(self, mock_interactor_styles):
        self._reload_interactor_styles(select_peaks=True, select_bank_tube=False)

    def _reload_interactor_styles(self, select_peaks: bool, select_bank_tube: bool):
        self._mock_view.is_select_peaks_checked.return_value = select_peaks
        self._mock_view.is_select_bank_tube_checked.return_value = select_bank_tube
        self._presenter._renderer.get_callback_tied_to_detector_index.side_effect = lambda _plotter, callback, hover=False: callback
        self._presenter._update_interactor_style = MagicMock()
        self._presenter._model.update_point_picked_detectors = MagicMock()
        self._presenter.update_picked_detectors_on_view = MagicMock()

        self._presenter.reload_interactor_styles()

        self.assertEqual(self._presenter._renderer.get_callback_tied_to_detector_index.call_count, 2)
        self._presenter._renderer.get_callback_tied_to_detector_index.assert_any_call(
            self._mock_view.main_plotter, callback=mock.ANY, hover=False
        )
        self._presenter._renderer.get_callback_tied_to_detector_index.assert_any_call(
            self._mock_view.main_plotter, callback=mock.ANY, hover=True
        )
        callback = self._presenter._renderer.get_callback_tied_to_detector_index.call_args_list[0].kwargs["callback"]
        callback(3)
        self._presenter._model.update_point_picked_detectors.assert_called_once_with(3, select_peaks, select_bank_tube)
        self._presenter.update_picked_detectors_on_view.assert_called_once()
        self._presenter._update_interactor_style.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.InteractorStyles")
    def test_reload_interactor_styles_single_pixel_deduplicates_hover(self, mock_interactor_styles):
        self._presenter._renderer.get_callback_tied_to_detector_index.side_effect = lambda _plotter, callback, hover=False: callback
        self._presenter._update_interactor_style = MagicMock()
        self._presenter._hover_pick_mode = True
        self._presenter._update_hover_pick_plot = MagicMock()

        self._presenter.reload_interactor_styles()

        hover_callback = self._presenter._renderer.get_callback_tied_to_detector_index.call_args_list[1].kwargs["callback"]
        hover_callback(3)
        hover_callback(3)

        self._presenter._update_hover_pick_plot.assert_called_once_with(3)

    def test_on_rubberband_zoom_toggled_enables_zoom_mode(self):
        self._presenter._update_interactor_style = MagicMock()

        self._presenter.on_rubberband_zoom_toggled(True)

        self._mock_view.set_hover_pick_checked.assert_called_once_with(False)
        self._mock_view.delete_current_overlaid_shape.assert_called_once()
        self._mock_view.set_overlaid_shape_controls_enabled.assert_called_once_with(False)
        self._presenter._update_interactor_style.assert_called_once()

    def test_on_rubberband_zoom_toggled_off_restores_regular_plotting(self):
        self._presenter._update_interactor_style = MagicMock()

        self._presenter.on_rubberband_zoom_toggled(False)

        self._mock_view.set_overlaid_shape_controls_enabled.assert_called_once_with(True)
        self._presenter._update_interactor_style.assert_called_once()

    def test_on_hover_pick_toggled_enables_hover_mode(self):
        self._model.projection_type = ProjectionType.CYLINDRICAL_X
        self._presenter._update_interactor_style = MagicMock()
        self._mock_view.is_hover_pick_mode_toggled.return_value = True
        self._mock_view.is_hover_pick_mode_checked.return_value = True
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), True)

        self._presenter.on_hover_pick_toggled(True)

        self._mock_view.set_start_adding_peaks_checked.assert_called_once_with(False)
        self._mock_view.set_rubberband_zoom_checked.assert_called_once_with(False)
        self._mock_view.delete_current_overlaid_shape.assert_called_once()
        self._mock_view.clear_lineplot_overlays.assert_called_once()
        self._mock_view.show_plot_for_detectors.assert_called_once_with(None, None)
        self._mock_view.set_selected_detector_info.assert_called_once_with([])
        self._mock_view.set_relative_detector_angle.assert_called_once_with(None)
        self._mock_view.end_peak_selection_in_lineplot.assert_called_once()
        self._mock_view.set_clear_point_picked_detectors_disabled.assert_called_once_with(True)
        self._mock_view.set_sum_spectra_checkbox_disabled.assert_called_once_with(True)
        self._mock_view.set_select_bank_tube_disabled.assert_not_called()
        self._mock_view.set_export_workspace_button_disabled.assert_called_once_with(True)
        self._mock_view.set_overlaid_shape_controls_enabled.assert_called_once_with(False)
        self._presenter._update_interactor_style.assert_called_once()

    def test_on_hover_pick_toggled_off_restores_regular_plotting(self):
        self._presenter._update_interactor_style = MagicMock()
        self._presenter.update_picked_detectors_on_view = MagicMock()
        self._mock_view.is_hover_pick_mode_toggled.return_value = False

        self._presenter.on_hover_pick_toggled(False)

        self._mock_view.set_clear_point_picked_detectors_disabled.assert_called_once_with(False)
        self._mock_view.set_sum_spectra_checkbox_disabled.assert_called_once_with(False)
        self._mock_view.set_select_bank_tube_disabled.assert_not_called()
        self._mock_view.set_overlaid_shape_controls_enabled.assert_called_once_with(True)
        self._presenter._update_interactor_style.assert_called_once()
        self._presenter.update_picked_detectors_on_view.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_line_plot_ws_and_draw")
    def test_on_hover_pick_toggled_off_enables_export_workspace_with_picked_detectors(self, _):
        self._presenter._update_interactor_style = MagicMock()
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), False)
        self._model._detector_is_picked[0] = True

        self._presenter.on_hover_pick_toggled(False)

        self._mock_view.set_export_workspace_button_disabled.assert_called_once_with(False)

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.extract_spectra_for_line_plot")
    def test_update_hover_pick_plot_single_detector(self, mock_extract_spectra):
        self._mock_view.current_selected_lineplot_unit.return_value = "TOF"

        self._presenter._update_hover_pick_plot(3)

        mock_extract_spectra.assert_called_once_with("TOF", True, mock.ANY)
        np.testing.assert_array_equal(mock_extract_spectra.call_args.args[2], [3])

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.extract_spectra_for_line_plot")
    def test_update_hover_pick_plot_sums_bank_tube(self, mock_extract_spectra):
        self._mock_view.current_selected_lineplot_unit.return_value = "TOF"
        self._mock_view.is_select_bank_tube_checked.return_value = True
        expanded = np.zeros(np.count_nonzero(self._model.is_pickable), dtype=bool)
        expanded[[2, 3, 4]] = True
        self._model.expand_pickable_mask_to_parent_subtrees = MagicMock(return_value=expanded)

        self._presenter._update_hover_pick_plot(3)

        hovered_mask = self._model.expand_pickable_mask_to_parent_subtrees.call_args.args[0]
        np.testing.assert_array_equal(np.flatnonzero(hovered_mask), [3])
        mock_extract_spectra.assert_called_once_with("TOF", True, mock.ANY)
        np.testing.assert_array_equal(mock_extract_spectra.call_args.args[2], [2, 3, 4])

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_integration_limits_reset_clicked")
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.set_integration_units")
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.extract_spectra_for_line_plot")
    def test_unit_option_selected(self, mock_extract_spectra, mock_set_integration_units, mock_reset_integration):
        unit = self._presenter._UNIT_OPTIONS[1]
        self._mock_view.current_selected_sliders_unit.return_value = unit
        self._presenter.on_sliders_unit_selected(1)
        mock_set_integration_units.assert_called_once_with(unit)
        mock_reset_integration.assert_called_once()
        # The reset redraws the line plot, so drawing it here as well would only repeat that
        mock_extract_spectra.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_integration_limits_reset_clicked")
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.set_integration_units")
    @mock.patch.object(FullInstrumentViewModel, "workspace_base_unit", new_callable=PropertyMock)
    def test_sliders_unit_selected_accepts_a_workspace_unit_we_do_not_list(
        self, mock_base_unit, mock_set_integration_units, _mock_reset_integration
    ):
        mock_base_unit.return_value = "Energy"
        self._mock_view.current_selected_sliders_unit.return_value = "Energy"
        self._presenter.on_sliders_unit_selected(4)
        mock_set_integration_units.assert_called_once_with("Energy")

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_integration_limits_reset_clicked")
    def test_sliders_unit_combo_put_back_to_the_workspace_unit_when_conversion_fails(self, _mock_reset_integration):
        """The model falls back to showing the workspace unit, so the combos must say so."""
        self._model._convert_units = MagicMock(side_effect=lambda _ws, unit: self._model._units_failed_to_convert.add(unit))
        self._mock_view.current_selected_sliders_unit.return_value = "dSpacing"
        self._mock_view.current_selected_lineplot_unit.return_value = "Wavelength"

        self._presenter.on_sliders_unit_selected(1)

        self._mock_view.set_unit_combo_options.assert_called_once_with(
            self._presenter.available_unit_options(), self._model.workspace_base_unit, "Wavelength"
        )

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_line_plot_ws_and_draw")
    def test_lineplot_unit_combo_put_back_to_the_workspace_unit_when_conversion_fails(self, _mock_update_line_plot):
        self._model._units_failed_to_convert.add("Wavelength")
        self._mock_view.current_selected_sliders_unit.return_value = "dSpacing"
        self._mock_view.current_selected_lineplot_unit.return_value = "Wavelength"

        self._presenter.on_lineplot_unit_selected(2)

        self._mock_view.set_unit_combo_options.assert_called_once_with(
            self._presenter.available_unit_options(), "dSpacing", self._model.workspace_base_unit
        )

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_line_plot_ws_and_draw")
    def test_unit_combos_left_alone_when_conversion_succeeds(self, _mock_update_line_plot):
        self._mock_view.current_selected_sliders_unit.return_value = "dSpacing"
        self._mock_view.current_selected_lineplot_unit.return_value = "Wavelength"

        self._presenter.on_lineplot_unit_selected(2)

        self._mock_view.set_unit_combo_options.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.set_integration_units")
    def test_sliders_unit_selected_ignores_the_no_units_placeholder(self, mock_set_integration_units):
        """The combo holds a single placeholder when the units cannot be converted. Going by
        index rather than by text would map that placeholder onto the first real unit."""
        self._mock_view.current_selected_sliders_unit.return_value = self._presenter._NO_UNITS
        self._presenter.on_sliders_unit_selected(0)
        mock_set_integration_units.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_line_plot_ws_and_draw")
    def test_lineplot_unit_selected_ignores_the_no_units_placeholder(self, mock_update_line_plot):
        self._mock_view.current_selected_lineplot_unit.return_value = self._presenter._NO_UNITS
        self._presenter.on_lineplot_unit_selected(0)
        mock_update_line_plot.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.save_line_plot_workspace_to_ads")
    def test_export_workspace_clicked(self, mock_save_line_plot_workspace_to_ads):
        self._presenter.on_export_workspace_clicked()
        mock_save_line_plot_workspace_to_ads.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_line_plot_ws_and_draw")
    def test_on_sum_spectra_checkbox_clicked(self, mock_update_line_plot_ws_and_draw):
        self._mock_view.current_selected_lineplot_unit.return_value = "dSpacing"
        self._presenter.on_sum_spectra_checkbox_clicked()
        mock_update_line_plot_ws_and_draw.assert_called_once_with("dSpacing")

    @mock.patch.object(FullInstrumentViewModel, "workspace_base_unit", new_callable=mock.PropertyMock)
    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_available_units_no_units(self, mock_can_convert_units, mock_base_unit):
        mock_can_convert_units.return_value = False
        mock_base_unit.return_value = "Empty"
        units = self._presenter.available_unit_options()
        mock_can_convert_units.assert_called_once()
        self.assertEqual([self._presenter._NO_UNITS], units)

    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_available_units_shows_a_unit_that_cannot_be_converted(self, mock_can_convert_units):
        """e.g. DeltaE, or Degrees, has a unit even though it cannot be converted elastically."""
        mock_can_convert_units.return_value = False
        units = self._presenter.available_unit_options()
        self.assertEqual([self._model.workspace_x_unit_display], units)

    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_available_units_has_units(self, mock_can_convert_units):
        mock_can_convert_units.return_value = True
        units = self._presenter.available_unit_options()
        mock_can_convert_units.assert_called_once()
        self.assertEqual(self._presenter._UNIT_OPTIONS, units)

    @mock.patch.object(FullInstrumentViewModel, "workspace_base_unit", new_callable=mock.PropertyMock)
    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_available_units_include_a_workspace_unit_we_do_not_list(self, mock_can_convert_units, mock_base_unit):
        """Otherwise the combo would show the first unit we list, e.g. TOF, over data in Energy."""
        mock_can_convert_units.return_value = True
        mock_base_unit.return_value = "Energy"
        units = self._presenter.available_unit_options()
        self.assertEqual(self._presenter._UNIT_OPTIONS + ["Energy"], units)

    @mock.patch.object(FullInstrumentViewModel, "is_inelastic", new_callable=mock.PropertyMock)
    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_available_units_for_inelastic_data(self, mock_can_convert_units, mock_is_inelastic):
        """d-spacing and momentum transfer are elastic quantities, while energy transfer is offered."""
        mock_can_convert_units.return_value = True
        mock_is_inelastic.return_value = True
        units = self._presenter.available_unit_options()
        self.assertEqual(self._presenter._INELASTIC_UNIT_OPTIONS, units)
        self.assertIn("DeltaE", units)
        self.assertNotIn("dSpacing", units)
        self.assertNotIn("MomentumTransfer", units)

    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_unit_combo_boxes_disabled_when_units_cannot_be_converted(self, mock_can_convert_units):
        mock_can_convert_units.return_value = False
        self._presenter._populate_unit_combo_boxes()
        self._mock_view.set_unit_combo_options.assert_called_once_with([self._model.workspace_x_unit_display], None, None)
        self._mock_view.set_unit_combo_boxes_enabled.assert_called_once_with(False)
        # AddPeak converts the clicked position to TOF, so it would fail too
        self._mock_view.set_start_adding_peaks_enabled.assert_called_once_with(False)
        # Peaks from elsewhere can still be shown on a workspace in TOF
        self._mock_view.set_peaks_workspaces_enabled.assert_called_once_with(True)

    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_unit_combo_boxes_enabled_when_units_can_be_converted(self, mock_can_convert_units):
        mock_can_convert_units.return_value = True
        self._presenter._populate_unit_combo_boxes()
        self._mock_view.set_unit_combo_options.assert_called_once_with(self._presenter._UNIT_OPTIONS, None, None)
        self._mock_view.set_unit_combo_boxes_enabled.assert_called_once_with(True)
        self._mock_view.set_start_adding_peaks_enabled.assert_called_once_with(True)
        self._mock_view.set_peaks_workspaces_enabled.assert_called_once_with(True)

    @mock.patch.object(FullInstrumentViewModel, "workspace_base_unit", new_callable=mock.PropertyMock)
    @mock.patch.object(FullInstrumentViewModel, "can_convert_units", new_callable=mock.PropertyMock)
    def test_adding_peaks_disabled_in_a_unit_peaks_have_no_location_in(self, mock_can_convert_units, mock_base_unit):
        """Peaks added to an Energy workspace could not be drawn, even though its units convert."""
        mock_can_convert_units.return_value = True
        mock_base_unit.return_value = "Energy"
        self._presenter._populate_unit_combo_boxes()
        self._mock_view.set_unit_combo_boxes_enabled.assert_called_once_with(True)
        self._mock_view.set_start_adding_peaks_enabled.assert_called_once_with(False)
        self._mock_view.set_peaks_workspaces_enabled.assert_called_once_with(False)

    @mock.patch.object(FullInstrumentViewModel, "get_peak_lineplot_overlay_arguments", return_value=([], [], []))
    @mock.patch.object(FullInstrumentViewModel, "get_peak_overlay_arguments", return_value=([], [], []))
    @mock.patch.object(FullInstrumentViewModel, "workspace_base_unit", new_callable=mock.PropertyMock)
    def test_no_peaks_overlaid_in_a_unit_peaks_have_no_location_in(self, mock_base_unit, mock_overlay_args, mock_lineplot_overlay_args):
        """The disabled list keeps its ticks, but the projection would still draw them if the
        sliders were switched to a unit peaks do have a location in."""
        mock_base_unit.return_value = "Energy"
        self._mock_view.selected_peaks_workspaces.return_value = ["peaks"]

        self._presenter.on_peaks_workspace_selected()

        mock_overlay_args.assert_called_once_with([])
        mock_lineplot_overlay_args.assert_called_once_with([])

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._setup_component_tree")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.AnalysisDataService")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_unit_combo_boxes_refreshed_on_ws_replace(self, _mock_update_plotter, mock_ads, _mock_setup_component_tree):
        """The replacement may have different units, or none that can be converted, so the
        combos cannot keep the entries built for the workspace that has just gone."""
        mock_ads.retrieve.return_value = MagicMock()
        self._model.setup = MagicMock()
        self._mock_view.current_selected_lineplot_unit.return_value = "Wavelength"
        self._mock_view.set_unit_combo_options.reset_mock()

        self._presenter._reset_model_workspace(self._model.workspace.name())

        self._mock_view.set_unit_combo_options.assert_called_once_with(
            self._presenter.available_unit_options(), self._model.workspace_base_unit, "Wavelength"
        )
        self._mock_view.set_unit_combo_boxes_enabled.assert_called_once()
        self._mock_view.set_start_adding_peaks_enabled.assert_called_once()

    def test_setup_selects_the_workspace_unit_while_filling_the_unit_combos(self):
        """Selecting it after the combos are connected would put the presenter through a unit
        change, integrating the whole workspace again for nothing."""
        presenter = self._create_test_presenter()
        try:
            self._mock_view.set_unit_combo_options.assert_called_once_with(presenter.available_unit_options(), "TOF", None)
        finally:
            presenter.handle_close()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_setup_draws_the_instrument_once(self, mock_update_plotter):
        """Drawing a large instrument takes seconds, so opening the view must not draw it twice."""
        presenter = self._create_test_presenter()
        try:
            mock_update_plotter.assert_called_once_with()
        finally:
            presenter.handle_close()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._setup_component_tree")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.AnalysisDataService")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_model_refresh_on_correct_ws_replace(self, mock_update_plotter, mock_ads, mock_setup_component_tree):
        mock_ads_retrieve = MagicMock()
        mock_ads.retrieve.return_value = mock_ads_retrieve
        self._model.setup = MagicMock()
        ws_name = self._model.workspace.name()
        mock_ads_retrieve.name.return_value = ws_name
        self._presenter._replace_workspace_callback(ws_name, None)
        self._model.setup.assert_called_once()
        mock_setup_component_tree.assert_called_once()
        # update_plotter is called once explicitly and once via _reload_renderers
        self.assertEqual(mock_update_plotter.call_count, 2)
        self._mock_view.setup.reset_mock()
        mock_update_plotter.reset_mock()
        self._presenter._replace_workspace_callback("not_my_workspace", None)
        self._mock_view.setup.assert_not_called()
        mock_update_plotter.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_relative_detector_angle")
    def test_update_picked_detectors(self, mock_update_det_angle):
        self._model._workspace_indices = np.array([0, 1, 2])
        self._model._is_valid = np.array([True, True, True])
        self._model._is_masked = np.array([False, False, False])
        self._model._is_selected_in_tree = np.array([True, True, True])
        self._model._detector_is_picked = np.array([True, True, False])
        self._model._detector_ids = np.array([1, 2, 3])
        self._model.picked_detectors_info_text = MagicMock(return_value=["a", "a"])
        self._model.extract_spectra_for_line_plot = MagicMock()
        self._presenter._detector_mesh = MagicMock()
        self._mock_view.current_selected_lineplot_unit.return_value = "TOF"
        self._mock_view.sum_spectra_selected.return_value = True
        self._presenter.update_picked_detectors_on_view()
        self._mock_view.show_plot_for_detectors.assert_called_once_with(self._model.line_plot_workspace, self._model.lineplot_limits)
        self._mock_view.set_selected_detector_info.assert_called_once_with(["a", "a"])
        self._model.extract_spectra_for_line_plot.assert_called_once_with("TOF", True)

    def test_actors_are_added_on_the_qt_thread(self):
        """The renderers get the plotter directly, so their actor additions must be marshalled.

        Adding or removing a VTK actor off the Qt thread fails with wglMakeCurrent
        errors, because the Qt thread already holds the OpenGL context.
        """
        self._presenter.update_plotter()

        marshalled = [call[0][0] for call in self._mock_view.run_on_main_thread.call_args_list]
        renderer = self._presenter._renderer
        for expected in (
            renderer.add_detector_mesh_to_plotter,
            renderer.add_masked_mesh_to_plotter,
            renderer.create_picked_highlight_actor,
            renderer.update_picked_highlight,
        ):
            self.assertIn(expected, marshalled)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_relative_detector_angle")
    def test_update_picked_detectors_refreshes_highlight(self, _mock_update_det_angle):
        self._model._workspace_indices = np.array([0, 1, 2])
        self._model._is_valid = np.array([True, True, True])
        self._model._is_masked = np.array([False, False, False])
        self._model._is_selected_in_tree = np.array([True, True, True])
        self._model._detector_is_picked = np.array([True, False, False])
        self._model._detector_ids = np.array([1, 2, 3])
        self._model.picked_detectors_info_text = MagicMock(return_value=["a"])
        self._model.extract_spectra_for_line_plot = MagicMock()
        self._presenter._detector_mesh = MagicMock()

        self._presenter.update_picked_detectors_on_view()

        renderer = self._presenter._renderer
        renderer.update_picked_highlight.assert_called_once()
        args = renderer.update_picked_highlight.call_args[0]
        self.assertIs(args[0], self._mock_view.main_plotter)
        self.assertIs(args[1], self._presenter._detector_mesh)
        np.testing.assert_array_equal(args[2], self._model._detector_is_picked)

        # This path is reached from the callback worker thread, so the highlight update
        # must be marshalled onto the Qt thread rather than called directly.
        marshalled = [call[0][0] for call in self._mock_view.run_on_main_thread.call_args_list]
        self.assertIn(renderer.update_picked_highlight, marshalled)

    def test_on_add_selection_clicked(self):
        n_hist = self._ws.getNumberHistograms()
        mock_mask = np.array([i < n_hist // 2 for i in range(n_hist)])
        self._mock_view.get_shape_mask.return_value = mock_mask
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Grouping
        self._model.add_new_detector_key = MagicMock(return_value="mock_key")
        self._presenter._on_add_item_clicked()
        np.testing.assert_array_equal(self._model.add_new_detector_key.call_args.args[0], mock_mask.tolist())
        self._mock_view.set_new_item_key.assert_called_once_with(CurrentTab.Grouping, "mock_key")
        self._mock_view.set_overlaid_shape_controls_checked.assert_called_once_with(False)

    def test_on_add_selection_clicked_select_bank_tube_expands_mask(self):
        mask = np.array([False, True, False], dtype=bool)
        self._model.projection_type = ProjectionType.THREE_D
        self._mock_view.get_current_widget_implicit_function.return_value = MagicMock(
            EvaluateFunction=MagicMock(side_effect=[1.0, -1.0, 2.0])
        )
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Grouping
        self._model._is_masked = np.array([False, False, False])
        self._model._is_valid = np.array([True, True, True])
        self._model._is_selected_in_tree = np.array([True, True, True])
        self._model._detector_positions_3d = np.array([[0, 0, 0], [1, 1, 1], [2, 2, 2]])
        self._mock_view.is_select_bank_tube_checked.return_value = True
        self._model.expand_pickable_mask_to_parent_subtrees = MagicMock(return_value=mask)
        self._model.add_new_detector_key = MagicMock(return_value="mock_key")

        self._presenter._on_add_item_clicked()

        self._model.expand_pickable_mask_to_parent_subtrees.assert_called_once()
        np.testing.assert_array_equal(self._model.add_new_detector_key.call_args.args[0], mask)

    def _click_create_from_selection(self):
        """Click the button and return the queued work, without letting the worker run it yet.

        Lets a test change the selection or the tab in between, as a user can while the work waits.
        """
        self._mock_view.current_selected_lineplot_unit.return_value = "TOF"
        self._model.add_new_detector_key = MagicMock(return_value="mock_key")
        with mock.patch.object(self._presenter, "_callback_queue") as mock_queue:
            self._presenter.on_create_item_from_selection_clicked()
        func, args = mock_queue.put.call_args.args[0]
        return func, args

    def test_on_create_item_from_selection_clicked(self):
        n_hist = self._ws.getNumberHistograms()
        picked = np.array([i % 3 == 0 for i in range(n_hist)])
        self._model._detector_is_picked = picked
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Masking

        func, args = self._click_create_from_selection()
        func(*args)

        np.testing.assert_array_equal(self._model.add_new_detector_key.call_args.args[0], picked[self._model.is_pickable].tolist())
        self.assertEqual(self._model.add_new_detector_key.call_args.args[1], CurrentTab.Masking)
        self._mock_view.set_new_item_key.assert_called_once_with(CurrentTab.Masking, "mock_key")

    def test_on_create_item_from_selection_clicked_clears_the_selection(self):
        n_hist = self._ws.getNumberHistograms()
        self._model._detector_is_picked = np.full(n_hist, True)
        self._model._point_picked_detectors = np.full(n_hist, True)
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Masking

        func, args = self._click_create_from_selection()
        func(*args)

        self.assertFalse(np.any(self._model._detector_is_picked))
        self.assertFalse(np.any(self._model._point_picked_detectors))
        # The committed mask was taken before the selection was cleared
        self.assertTrue(np.all(self._model.add_new_detector_key.call_args.args[0]))
        self._mock_view.set_create_from_selection_buttons_enabled.assert_called_with(False)

    def test_on_create_item_from_selection_clicked_does_nothing_without_a_selection(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), False)
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Grouping

        func, args = self._click_create_from_selection()
        func(*args)

        self._model.add_new_detector_key.assert_not_called()
        self._mock_view.set_new_item_key.assert_not_called()

    def test_on_create_item_from_selection_commits_the_selection_and_tab_from_when_it_was_clicked(self):
        n_hist = self._ws.getNumberHistograms()
        picked_at_click = np.array([i % 3 == 0 for i in range(n_hist)])
        self._model._detector_is_picked = picked_at_click.copy()
        self._model._point_picked_detectors = picked_at_click.copy()
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Grouping

        func, args = self._click_create_from_selection()

        # The user carries on selecting, and switches tab, before the queued work runs
        self._model._detector_is_picked[:] = True
        self._model._point_picked_detectors[:] = True
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Masking

        func(*args)

        expected = picked_at_click[self._model.is_pickable].tolist()
        np.testing.assert_array_equal(self._model.add_new_detector_key.call_args.args[0], expected)
        self.assertEqual(self._model.add_new_detector_key.call_args.args[1], CurrentTab.Grouping)
        self._mock_view.set_new_item_key.assert_called_once_with(CurrentTab.Grouping, "mock_key")

    def test_on_create_item_from_selection_keeps_detectors_picked_after_it_was_clicked(self):
        n_hist = self._ws.getNumberHistograms()
        at_click, after_click = np.flatnonzero(self._model.is_pickable)[:2]
        self._model._detector_is_picked = np.full(n_hist, False)
        self._model._point_picked_detectors = np.full(n_hist, False)
        self._model._detector_is_picked[at_click] = True
        self._model._point_picked_detectors[at_click] = True
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Grouping

        func, args = self._click_create_from_selection()

        # Another detector is picked while the work is still queued
        self._model._detector_is_picked[after_click] = True
        self._model._point_picked_detectors[after_click] = True

        func(*args)

        # Only what went into the new item is cleared, so the later pick survives
        expected = np.full(n_hist, False)
        expected[after_click] = True
        np.testing.assert_array_equal(self._model._point_picked_detectors, expected)
        np.testing.assert_array_equal(self._model._detector_is_picked, expected)

    def test_on_create_item_from_selection_abandoned_if_a_pickable_detector_is_removed(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), True)
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Grouping

        func, args = self._click_create_from_selection()

        # A mask applied in the meantime takes a detector out of the pickable set, so the snapshot
        # no longer has one entry per pickable detector
        self._model._is_masked = self._model._is_masked.copy()
        self._model._is_masked[np.flatnonzero(self._model.is_pickable)[0]] = True

        with mock.patch("instrumentview.FullInstrumentViewPresenter.logger") as mock_logger:
            func(*args)

        mock_logger.warning.assert_called_once()
        self._model.add_new_detector_key.assert_not_called()
        self._mock_view.set_new_item_key.assert_not_called()

    def test_on_create_item_from_selection_abandoned_if_a_pickable_detector_is_swapped(self):
        """A swap keeps the count the same, so only the identity of the pickable detectors gives it away."""
        n_hist = self._ws.getNumberHistograms()
        self._model._is_masked = np.full(n_hist, False)
        masked_at_click, masked_after_click = np.flatnonzero(self._model.is_pickable)[:2]
        self._model._is_masked[masked_at_click] = True
        self._model._detector_is_picked = np.full(n_hist, True)
        self._mock_view.get_current_selected_tab.return_value = CurrentTab.Grouping

        func, args = self._click_create_from_selection()
        pickable_at_click = np.count_nonzero(self._model.is_pickable)

        # Unmasking one detector and masking another leaves as many pickable detectors as before,
        # but every snapshot entry between the two now lines up against a different detector
        self._model._is_masked[masked_at_click] = False
        self._model._is_masked[masked_after_click] = True
        self.assertEqual(np.count_nonzero(self._model.is_pickable), pickable_at_click)

        with mock.patch("instrumentview.FullInstrumentViewPresenter.logger") as mock_logger:
            func(*args)

        mock_logger.warning.assert_called_once()
        self._model.add_new_detector_key.assert_not_called()
        self._mock_view.set_new_item_key.assert_not_called()

    def test_create_from_selection_enabled_only_while_detectors_are_selected(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), False)
        self._presenter.refresh_create_from_selection_enabled()
        self._mock_view.set_create_from_selection_buttons_enabled.assert_called_once_with(False)

        self._mock_view.reset_mock()
        self._model._detector_is_picked[0] = True
        self._presenter.refresh_create_from_selection_enabled()
        self._mock_view.set_create_from_selection_buttons_enabled.assert_called_once_with(True)

    def test_create_from_selection_disabled_in_hover_pick_mode(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), True)
        self._mock_view.is_hover_pick_mode_checked.return_value = True

        self._presenter.refresh_create_from_selection_enabled()

        self._mock_view.set_create_from_selection_buttons_enabled.assert_called_once_with(False)

    def test_create_from_selection_disabled_while_picking_peaks(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), True)
        self._model.peak_picking_enabled = MagicMock(return_value=True)

        self._presenter.refresh_create_from_selection_enabled()

        self._mock_view.set_create_from_selection_buttons_enabled.assert_called_once_with(False)

    def test_export_workspace_enabled_only_while_detectors_are_selected(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), False)
        self._presenter.refresh_export_workspace_enabled()
        self._mock_view.set_export_workspace_button_disabled.assert_called_once_with(True)

        self._mock_view.reset_mock()
        self._model._detector_is_picked[0] = True
        self._presenter.refresh_export_workspace_enabled()
        self._mock_view.set_export_workspace_button_disabled.assert_called_once_with(False)

    def test_export_workspace_disabled_in_hover_pick_mode(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), True)
        self._mock_view.is_hover_pick_mode_checked.return_value = True

        self._presenter.refresh_export_workspace_enabled()

        self._mock_view.set_export_workspace_button_disabled.assert_called_once_with(True)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_line_plot_ws_and_draw")
    def test_export_workspace_disabled_after_clearing_picked_detectors(self, _):
        self._model.update_point_picked_detectors(0, False, False)

        self._presenter._on_clear_point_picked_detectors_clicked()

        self._mock_view.set_export_workspace_button_disabled.assert_called_once_with(True)

    def test_update_plotter_refreshes_export_workspace_enabled(self):
        self._model._detector_is_picked = np.full(self._ws.getNumberHistograms(), False)

        self._presenter.update_plotter()

        self._mock_view.set_export_workspace_button_disabled.assert_called_with(True)

    def test_adding_a_shape_forces_summed_spectra(self):
        """A shape covers too many detectors to plot individually, so the choice is taken away."""
        self._mock_view.sum_spectra_selected.return_value = False

        self._presenter.on_overlaid_shape_added()

        self._mock_view.set_sum_spectra_selected.assert_called_once_with(True)
        self._mock_view.set_sum_spectra_checkbox_disabled.assert_called_once_with(True)

    def test_removing_a_shape_restores_the_users_sum_spectra_choice(self):
        self._mock_view.sum_spectra_selected.return_value = False
        self._presenter.on_overlaid_shape_added()
        self._mock_view.reset_mock()

        self._presenter.on_overlaid_shape_removed()
        self._presenter._callback_queue.join()

        self._mock_view.set_sum_spectra_selected.assert_called_once_with(False)
        self._mock_view.set_sum_spectra_checkbox_disabled.assert_called_once_with(False)

    def test_replacing_a_shape_remembers_the_original_sum_spectra_choice(self):
        """Swapping shape type re-runs the added handler; it must not remember the forced value."""
        self._mock_view.sum_spectra_selected.return_value = False
        self._presenter.on_overlaid_shape_added()
        self._mock_view.sum_spectra_selected.return_value = True
        self._presenter.on_overlaid_shape_added()
        self._mock_view.reset_mock()

        self._presenter.on_overlaid_shape_removed()
        self._presenter._callback_queue.join()

        self._mock_view.set_sum_spectra_selected.assert_called_once_with(False)

    def test_removing_a_shape_that_was_never_added_leaves_the_checkbox_alone(self):
        """Deleting the shape is unconditional, so it must not re-enable a box hover pick disabled."""
        self._presenter.on_overlaid_shape_removed()
        self._presenter._callback_queue.join()

        self._mock_view.set_sum_spectra_selected.assert_not_called()
        self._mock_view.set_sum_spectra_checkbox_disabled.assert_not_called()

    def test_on_shape_changed_projects_points_before_queueing(self):
        """on_shape_changed projects detector points on the main thread before
        dispatching work to the background queue, because projection uses VTK."""
        self._presenter._callback_queue = MagicMock()
        self._presenter.on_shape_changed()
        self._mock_view.project_and_cache_detector_points.assert_called_once()
        self._presenter._callback_queue.put.assert_called_once()

    def test_on_shape_changed_plots_spectra_covered_by_the_shape(self):
        n_hist = self._ws.getNumberHistograms()
        mask = np.array([i < 3 for i in range(n_hist)])
        self._mock_view.get_shape_mask.return_value = mask
        self._mock_view.current_selected_lineplot_unit.return_value = "TOF"
        self._mock_view.sum_spectra_selected.return_value = True
        self._model.extract_spectra_for_line_plot = MagicMock()

        self._presenter._on_shape_changed(np.array(self._model.detector_positions), self._presenter._shape_update_generation)

        unit, sum_spectra = self._model.extract_spectra_for_line_plot.call_args.args[:2]
        self.assertEqual("TOF", unit)
        self.assertTrue(sum_spectra)
        np.testing.assert_array_equal(np.flatnonzero(mask), self._model.extract_spectra_for_line_plot.call_args.args[2])
        self._mock_view.show_plot_for_detectors.assert_called_once_with(
            self._model.line_plot_workspace, self._model.lineplot_limits, keep_x_limits=True
        )
        self.assertTrue(self._presenter._shape_preview_active)

    def test_on_shape_changed_refreshes_the_lineplot_peak_overlays(self):
        """Peak lines from a previously picked detector must not linger over the shape's plot."""
        n_hist = self._ws.getNumberHistograms()
        self._mock_view.get_shape_mask.return_value = np.array([i < 3 for i in range(n_hist)])
        self._model.extract_spectra_for_line_plot = MagicMock()
        self._presenter.refresh_lineplot_peaks = MagicMock()

        self._presenter._on_shape_changed(np.array(self._model.detector_positions), self._presenter._shape_update_generation)

        self._presenter.refresh_lineplot_peaks.assert_called_once()

    def test_on_shape_changed_select_bank_tube_expands_mask(self):
        n_hist = self._ws.getNumberHistograms()
        mask = np.array([i < 3 for i in range(n_hist)])
        expanded = np.array([i < 5 for i in range(n_hist)])
        self._mock_view.get_shape_mask.return_value = mask
        self._mock_view.is_select_bank_tube_checked.return_value = True
        self._model.expand_pickable_mask_to_parent_subtrees = MagicMock(return_value=expanded)
        self._model.extract_spectra_for_line_plot = MagicMock()

        self._presenter._on_shape_changed(np.array(self._model.detector_positions), self._presenter._shape_update_generation)

        self._model.expand_pickable_mask_to_parent_subtrees.assert_called_once()
        np.testing.assert_array_equal(np.flatnonzero(expanded), self._model.extract_spectra_for_line_plot.call_args.args[2])

    def test_on_shape_changed_does_nothing_if_the_shape_has_already_been_removed(self):
        self._mock_view.is_active_current_overlaid_shape.return_value = False
        self._model.extract_spectra_for_line_plot = MagicMock()

        self._presenter._on_shape_changed(np.array(self._model.detector_positions), self._presenter._shape_update_generation)

        self._model.extract_spectra_for_line_plot.assert_not_called()
        self.assertFalse(self._presenter._shape_preview_active)

    def test_on_shape_changed_drops_updates_superseded_by_a_newer_one(self):
        """A burst of zooms queues several updates; only the newest is worth running."""
        self._model.extract_spectra_for_line_plot = MagicMock()
        stale_generation = self._presenter._shape_update_generation
        self._presenter._shape_update_generation += 1

        self._presenter._on_shape_changed(np.array(self._model.detector_positions), stale_generation)

        self._model.extract_spectra_for_line_plot.assert_not_called()

    def test_zooming_updates_the_line_plot_while_a_shape_is_overlaid(self):
        self._mock_view.is_active_current_overlaid_shape.return_value = True
        self._presenter._callback_queue = MagicMock()

        self._presenter.on_camera_changed()

        self._mock_view.project_and_cache_detector_points.assert_called_once()
        self._presenter._callback_queue.put.assert_called_once()

    def test_zooming_does_nothing_when_no_shape_is_overlaid(self):
        self._mock_view.is_active_current_overlaid_shape.return_value = False
        self._presenter._callback_queue = MagicMock()

        self._presenter.on_camera_changed()

        self._mock_view.project_and_cache_detector_points.assert_not_called()
        self._presenter._callback_queue.put.assert_not_called()

    def test_reload_interactor_styles_wires_the_camera_changed_callback(self):
        with mock.patch("instrumentview.FullInstrumentViewPresenter.InteractorStyles") as mock_styles:
            self._presenter.reload_interactor_styles()
        self.assertEqual(self._presenter.on_camera_changed, mock_styles.call_args.kwargs["camera_changed_callback"])

    def test_reload_interactor_styles_cleans_up_the_previous_styles(self):
        previous_styles = MagicMock()
        self._presenter._interactor_styles = previous_styles
        with mock.patch("instrumentview.FullInstrumentViewPresenter.InteractorStyles"):
            self._presenter.reload_interactor_styles()
        previous_styles.cleanup.assert_called_once()
        self.assertIsNot(self._presenter._interactor_styles, previous_styles)

    def test_handle_close_cleans_up_interactor_styles(self):
        interactor_styles = MagicMock()
        self._presenter._interactor_styles = interactor_styles

        self._presenter.handle_close()

        interactor_styles.cleanup.assert_called_once()
        self.assertIsNone(self._presenter._interactor_styles)

    def test_handle_close_releases_renderers_and_meshes(self):
        self._presenter._detector_mesh = MagicMock()
        self._presenter._masked_mesh = MagicMock()

        self._presenter.handle_close()

        for attribute in (
            "_renderer",
            "_point_cloud_renderer",
            "_shape_renderer",
            "_shape_renderer_full",
            "_sbs_shape_renderer",
            "_sbs_shape_renderer_full",
            "_detector_mesh",
            "_masked_mesh",
            "_component_tree_presenter",
            "_model",
        ):
            self.assertIsNone(getattr(self._presenter, attribute), attribute)

    def test_removing_shape_restores_the_line_plot_for_the_committed_selection(self):
        self._presenter._shape_preview_active = True
        self._presenter._update_line_plot_ws_and_draw = MagicMock()

        self._presenter.on_overlaid_shape_removed()
        self._presenter._callback_queue.join()

        self._presenter._update_line_plot_ws_and_draw.assert_called_once()
        self.assertFalse(self._presenter._shape_preview_active)

    def test_removing_shape_leaves_the_line_plot_alone_when_no_preview_was_shown(self):
        self._presenter._update_line_plot_ws_and_draw = MagicMock()

        self._presenter.on_overlaid_shape_removed()
        self._presenter._callback_queue.join()

        self._presenter._update_line_plot_ws_and_draw.assert_not_called()

    def test_removing_shape_while_extracting_keeps_the_committed_line_plot(self):
        """An extraction already in flight must not draw its preview over the restored plot."""
        self._presenter._shape_preview_active = True
        self._presenter._update_line_plot_ws_and_draw = MagicMock()
        # Stand in for the shape being deleted part-way through the extraction on the worker
        self._model.extract_spectra_for_line_plot = MagicMock(side_effect=lambda *_: self._presenter.on_overlaid_shape_removed())

        self._presenter._on_shape_changed(np.array(self._model.detector_positions), self._presenter._shape_update_generation)
        self._presenter._callback_queue.join()

        self._model.extract_spectra_for_line_plot.assert_called_once()
        self._mock_view.show_plot_for_detectors.assert_not_called()
        self._presenter._update_line_plot_ws_and_draw.assert_called_once()
        self.assertFalse(self._presenter._shape_preview_active)

    def test_on_add_item_projects_points_before_queueing(self):
        """on_add_item_clicked projects detector points on the main thread
        before dispatching work to the background queue."""
        self._presenter._callback_queue = MagicMock()
        self._presenter.on_add_item_clicked()
        self._mock_view.project_and_cache_detector_points.assert_called_once()
        self._presenter._callback_queue.put.assert_called_once()

    def test_on_save_mask_to_workspace_clicked(self):
        self._mock_view.get_current_tab.return_value = CurrentTab.Masking
        self._model.save_workspace_to_ads = MagicMock()
        self._presenter._on_save_to_workspace_clicked()
        self._model.save_workspace_to_ads.assert_called_once()
        self._mock_view.on_mask_item_selected.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_peaks_workspace_selected")
    def test_reload_peaks_workspaces(self, mock_on_peaks_workspace_selected):
        self._presenter._reload_peaks_workspaces()
        self._mock_view.refresh_peaks_ws_list.assert_called_once()
        mock_on_peaks_workspace_selected.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.get_workspaces_in_ads_of_type")
    def test_peaks_workspaces_in_ads(self, mock_peaks_workspaces_in_ads):
        mock_peaks_workspaces_in_ads.return_value = [self._ws, self._ws]
        workspaces = self._presenter.peaks_workspaces_in_ads()
        mock_peaks_workspaces_in_ads.assert_called_once()
        self.assertEqual([self._ws.name(), self._ws.name()], workspaces)

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.get_peak_overlay_arguments")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.refresh_lineplot_peaks")
    def test_on_peaks_workspace_selected(
        self,
        mock_refresh_lineplot_peaks,
        mock_get_peak_overlay_arguments,
    ):
        expected_positions = [np.zeros((1, 3))]
        mock_get_peak_overlay_arguments.return_value = (expected_positions, [["(1, 1, 1)"]], ["ws1"])
        self._presenter.on_peaks_workspace_selected()
        mock_refresh_lineplot_peaks.assert_called_once()
        self._mock_view.clear_overlay_meshes.assert_called_once()
        self._mock_view.plot_overlay_meshes.assert_called_once()
        args, _ = self._mock_view.plot_overlay_meshes.call_args
        np.testing.assert_array_equal(args[0], expected_positions)
        self.assertEqual(args[1], [["(1, 1, 1)"]])
        self.assertEqual(args[2], ["ws1"])

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.get_peak_lineplot_overlay_arguments")
    def test_refresh_lineplot_peaks(self, mock_get_lineplot_args):
        mock_get_lineplot_args.return_value = ([[100]], [["(1, 1, 1)"]], ["ws1"])
        self._presenter.refresh_lineplot_peaks()
        self._mock_view.clear_lineplot_overlays.assert_called_once()
        self._mock_view.redraw_lineplot.assert_called_once()
        self._mock_view.plot_lineplot_peak_overlays.assert_called_once_with([[100]], [["(1, 1, 1)"]], ["ws1"])

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.get_peak_lineplot_overlay_arguments")
    def test_refresh_lineplot_peaks_no_peaks(self, mock_get_lineplot_args):
        mock_get_lineplot_args.return_value = ([], [], [])
        self._presenter.refresh_lineplot_peaks()
        self._mock_view.clear_lineplot_overlays.assert_called_once()
        self._mock_view.redraw_lineplot.assert_called_once()
        self._mock_view.plot_lineplot_peak_overlays.assert_called_once_with([], [], [])

    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.get_peak_lineplot_overlay_arguments")
    def test_refresh_lineplot_peaks_wrong_unit(self, mock_get_lineplot_args):
        mock_get_lineplot_args.side_effect = RuntimeError("Unknown unit Light Years for peak location")
        with self.assertRaises(RuntimeError):
            self._presenter.refresh_lineplot_peaks()

    @mock.patch.object(FullInstrumentViewModel, "picked_detector_ids", new_callable=mock.PropertyMock)
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.relative_detector_angle")
    def test_update_relative_detector_angle_no_dectors(self, mock_relative_detector_angle, mock_picked_detector_ids):
        mock_picked_detector_ids.return_value = []
        self._presenter._update_relative_detector_angle()
        mock_relative_detector_angle.assert_not_called()
        self._mock_view.set_relative_detector_angle.assert_called_once()

    @mock.patch.object(FullInstrumentViewModel, "picked_detector_ids", new_callable=mock.PropertyMock)
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.relative_detector_angle")
    def test_update_relative_detector_angle_two_dectors(self, mock_relative_detector_angle, mock_picked_detector_ids):
        mock_picked_detector_ids.return_value = [11, 12]
        self._presenter._update_relative_detector_angle()
        mock_relative_detector_angle.assert_called_once()
        self._mock_view.set_relative_detector_angle.assert_called_once()

    def test_aspect_ratio_box_visibility_set(self):
        self._mock_view.current_selected_projection.return_value = ProjectionType.THREE_D
        self._presenter.update_plotter()
        self.assertEqual(ProjectionType.THREE_D, self._model.projection_type)
        self._mock_view.current_selected_projection.return_value = ProjectionType.SPHERICAL_X
        self._presenter.update_plotter()
        self.assertEqual(ProjectionType.SPHERICAL_X, self._model.projection_type)

    def test_flip_beam_box_enabled_disabled(self):
        self._mock_view.current_selected_projection.return_value = ProjectionType.THREE_D
        self._presenter.update_plotter()
        self.assertEqual(ProjectionType.THREE_D, self._model.projection_type)
        self._mock_view.current_selected_projection.return_value = ProjectionType.SPHERICAL_X
        self._presenter.update_plotter()
        self.assertEqual(ProjectionType.SPHERICAL_X, self._model.projection_type)

    def test_on_flip_beam_calls_update_plotter(self):
        self._mock_view.is_flip_beam_checkbox_checked.return_value = True
        self._mock_view.get_contour_limits.return_value = (0, 100)
        self._presenter.on_flip_beam_check_box_clicked()
        self._presenter._renderer.add_detector_mesh_to_plotter.assert_called_once()
        self.assertTrue(self._model.flip_beam)

    def test_flip_beam_state_propagated_to_model(self):
        self._mock_view.is_flip_beam_checkbox_checked.return_value = False
        self._presenter.update_plotter()
        self.assertFalse(self._model.flip_beam)
        self._mock_view.is_flip_beam_checkbox_checked.return_value = True
        self._presenter.update_plotter()
        self.assertTrue(self._model.flip_beam)

    def test_u_offset_slider_enabled_disabled(self):
        for projection_type in (ProjectionType.THREE_D, ProjectionType.SIDE_BY_SIDE):
            self._mock_view.current_selected_projection.return_value = projection_type
            self._presenter._on_projection_option_changed()
            self._mock_view.set_u_offset_slider_enabled.assert_called_with(False)
        self._mock_view.current_selected_projection.return_value = ProjectionType.CYLINDRICAL_Y
        self._presenter._on_projection_option_changed()
        self._mock_view.set_u_offset_slider_enabled.assert_called_with(True)

    def test_on_u_offset_changed_stores_option_and_redraws(self):
        self._mock_view.get_contour_limits.return_value = (0, 100)
        self._presenter.on_u_offset_changed(90)
        self._mock_view.store_u_offset_option.assert_called_once()
        self._presenter._renderer.add_detector_mesh_to_plotter.assert_called_once()

    def test_rotate_180_box_disables_the_slider(self):
        self._mock_view.current_selected_projection.return_value = ProjectionType.CYLINDRICAL_Y
        self._mock_view.is_rotate_180_checkbox_checked.return_value = True
        self._presenter._on_projection_option_changed()
        self._mock_view.set_rotate_180_box_enabled.assert_called_with(True)
        self._mock_view.set_u_offset_slider_enabled.assert_called_with(False)
        self._mock_view.is_rotate_180_checkbox_checked.return_value = False
        self._presenter._on_projection_option_changed()
        self._mock_view.set_u_offset_slider_enabled.assert_called_with(True)

    def test_rotate_180_overrides_the_slider(self):
        self._mock_view.u_offset_degrees.return_value = 90
        self._mock_view.is_rotate_180_checkbox_checked.return_value = True
        self._presenter.update_plotter()
        self.assertAlmostEqual(self._model.u_offset, np.pi)

    def test_on_rotate_180_stores_option_and_redraws(self):
        self._mock_view.get_contour_limits.return_value = (0, 100)
        self._mock_view.is_rotate_180_checkbox_checked.return_value = True
        self._presenter.on_rotate_180_check_box_clicked()
        self._mock_view.store_rotate_180_option.assert_called_once()
        self._mock_view.set_u_offset_slider_enabled.assert_called_with(False)
        self._presenter._renderer.add_detector_mesh_to_plotter.assert_called_once()

    def test_rotation_controls_set_on_opening_with_rotate_180_ticked(self):
        self._mock_view.current_selected_projection.return_value = ProjectionType.CYLINDRICAL_Y
        self._mock_view.is_rotate_180_checkbox_checked.return_value = True
        self._mock_view.reset_mock()
        presenter = self._create_test_presenter()
        try:
            self._mock_view.set_rotate_180_box_enabled.assert_called_with(True)
            self._mock_view.set_u_offset_slider_enabled.assert_called_with(False)
        finally:
            presenter.handle_close()

    def test_rotation_controls_disabled_on_opening_in_3d(self):
        self._mock_view.current_selected_projection.return_value = ProjectionType.THREE_D
        self._mock_view.reset_mock()
        presenter = self._create_test_presenter()
        try:
            self._mock_view.set_flip_beam_box_enabled.assert_called_with(False)
            self._mock_view.set_rotate_180_box_enabled.assert_called_with(False)
            self._mock_view.set_u_offset_slider_enabled.assert_called_with(False)
        finally:
            presenter.handle_close()

    def test_flip_beam_disabled_in_side_by_side(self):
        self._mock_view.current_selected_projection.return_value = ProjectionType.SIDE_BY_SIDE
        self._presenter._on_projection_option_changed()
        self._mock_view.set_flip_beam_box_enabled.assert_called_with(False)

    def test_flip_beam_enabled_in_flat_projection(self):
        self._mock_view.current_selected_projection.return_value = ProjectionType.CYLINDRICAL_Y
        self._presenter._on_projection_option_changed()
        self._mock_view.set_flip_beam_box_enabled.assert_called_with(True)

    def test_on_reset_projection_clears_the_rotation(self):
        self._mock_view.get_contour_limits.return_value = (0, 100)
        self._presenter.on_reset_projection_clicked()
        self._mock_view.reset_rotation_controls.assert_called_once()
        self._mock_view.store_u_offset_option.assert_called_once()
        self._mock_view.store_rotate_180_option.assert_called_once()
        self.assertEqual(self._model.u_offset, 0.0)

    def test_u_offset_state_propagated_to_model_in_radians(self):
        self._mock_view.u_offset_degrees.return_value = 180
        self._presenter.update_plotter()
        self.assertAlmostEqual(self._model.u_offset, np.pi)
        self._mock_view.u_offset_degrees.return_value = 0
        self._presenter.update_plotter()
        self.assertEqual(self._model.u_offset, 0.0)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._update_transform")
    def test_transform_updated_on_redraw(self, mock_update_transform):
        # Anything apart from 3D
        self._model.projection_type = ProjectionType.SPHERICAL_X
        self._presenter.update_plotter()
        mock_update_transform.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._transform_mesh_to_fill_window")
    def test_update_transform(self, mock_transform_mesh):
        self._presenter._update_transform()
        np.testing.assert_allclose(np.eye(4), self._model.transform, atol=1e-10)
        np.testing.assert_allclose(self._model.detector_positions, self._model.transformed_detector_positions, atol=1e-10)
        mock_transform_mesh.assert_not_called()
        self._mock_view.is_maintain_aspect_ratio_checkbox_checked.return_value = True
        self._presenter._update_transform()
        np.testing.assert_allclose(np.eye(4), self._model.transform, atol=1e-10)
        np.testing.assert_allclose(self._model.detector_positions, self._model.transformed_detector_positions, atol=1e-10)
        mock_transform_mesh.assert_not_called()
        scale_transform = np.eye(4)
        scale_transform[0][0] = 2
        scale_transform[1][1] = 3
        mock_transform_mesh.return_value = scale_transform
        self._mock_view.is_maintain_aspect_ratio_checkbox_checked.return_value = False
        self._presenter._update_transform()
        np.testing.assert_allclose(scale_transform, self._model.transform, atol=1e-10)
        np.testing.assert_allclose(
            self._model.detector_positions * np.array([2, 3, 1]), self._model.transformed_detector_positions, atol=1e-10
        )
        mock_transform_mesh.assert_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._scale_matrix_relative_to_centre")
    def test_transform_mesh_to_fill_window(self, mock_scale_matrix):
        mock_det_mesh = MagicMock(bounds=[-1, 1, -1, 0, -1, 1])
        mock_mask_mesh = MagicMock(bounds=[0, 1, -1, 1, -1, 1])

        self._mock_view.main_plotter.window_size = (10, 10)
        self._mock_view.world_to_display.side_effect = [(-4, -4, -4), (4, 4, 4)]

        self._presenter._detector_mesh = mock_det_mesh
        self._presenter._masked_mesh = mock_mask_mesh
        self._presenter._transform_mesh_to_fill_window()
        self._mock_view.world_to_display.assert_has_calls([mock.call(-1, -1, -1), mock.call(1, 1, 1)])

        # The mesh width and height in pixels are 8 each, the window is width 10,
        # hence the scale factor should be 10 / 8 = 1.25
        args, _ = mock_scale_matrix.call_args_list[0]
        np.testing.assert_array_equal(args[0], np.zeros(3))
        self.assertEqual(args[1], 1.25)
        self.assertEqual(args[2], 1.25)

    def test_scale_matrix_relative_to_origin(self):
        centre = np.zeros(3)
        expected_transform = np.eye(4)
        expected_transform[0][0] = 2
        expected_transform[1][1] = 3
        transform = self._presenter._scale_matrix_relative_to_centre(centre, 2, 3)
        np.testing.assert_allclose(expected_transform, transform, atol=1e-10)

    def test_scale_matrix_relative_to_point(self):
        centre = np.array([3, 4, 0], dtype=np.float64)
        translation = np.eye(4)
        translation[0][3] = -centre[0]
        translation[1][3] = -centre[1]
        translation[2][3] = -centre[2]
        scale = np.eye(4)
        scale[0][0] = 2
        scale[1][1] = 3
        inverse_translation = np.eye(4)
        inverse_translation[0][3] = centre[0]
        inverse_translation[1][3] = centre[1]
        inverse_translation[2][3] = centre[2]
        expected_transform = inverse_translation @ scale @ translation
        transform = self._presenter._scale_matrix_relative_to_centre(centre, 2, 3)
        np.testing.assert_allclose(expected_transform, transform, atol=1e-10)

    def test_transform_vectors_with_matrix(self):
        vectors = np.array([[1, 0, 0], [0, 1, 0]])
        scale_matrix = np.eye(4)
        scale_matrix[0][0] = 3
        scale_matrix[1][1] = 10
        transformed_vectors = self._model._transform_vectors_with_matrix(vectors, scale_matrix)
        expected_vectors = np.array([[3, 0, 0], [0, 10, 0]])
        np.testing.assert_allclose(expected_vectors, transformed_vectors)

    def _setup_on_peak_selected_tests(self):
        self._presenter._model = MagicMock()
        self._presenter._model.picked_detector_ids = [42]
        self._presenter._view.selected_peaks_workspaces.return_value = ["wsA", "wsB"]

    def test_left_click_calls_add_peak_and_selects_workspace(self):
        """Left click: add_peak -> queue select_peaks_workspace."""
        self._setup_on_peak_selected_tests()
        self._presenter._callback_queue = MagicMock()
        returned_ws = "ReturnedWorkspace"
        self._presenter._model.add_peak.return_value = returned_ws
        self._presenter.on_peak_selected_in_lineplot(3.14, "left")
        self._presenter._model.add_peak.assert_called_once_with(3.14, ["wsA", "wsB"])
        self._presenter._callback_queue.put.assert_called_once_with((self._presenter._view.select_peaks_workspace, (returned_ws,)))
        self._presenter._model.delete_peak.assert_not_called()

    def test_right_click_calls_delete_peak(self):
        """Right click: delete_peak."""
        self._setup_on_peak_selected_tests()
        self._presenter.on_peak_selected_in_lineplot(9.81, "right")
        self._presenter._model.delete_peak.assert_called_once_with(9.81, ["wsA", "wsB"])
        self._presenter._model.add_peak.assert_not_called()
        self._presenter._view.select_peaks_workspace.assert_not_called()

    def test_left_click_uses_selected_peaks_workspaces_from_view(self):
        """Ensures the workspace selection passed to add_peak is sourced from the view."""
        self._setup_on_peak_selected_tests()
        self._presenter._callback_queue = MagicMock()
        self._presenter._view.selected_peaks_workspaces.return_value = ["ws1"]
        returned_ws = "WS"
        self._presenter._model.add_peak.return_value = returned_ws
        self._presenter.on_peak_selected_in_lineplot(2.0, "left")
        self._presenter._model.add_peak.assert_called_once_with(2.0, ["ws1"])
        self._presenter._callback_queue.put.assert_called_once_with((self._presenter._view.select_peaks_workspace, (returned_ws,)))

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._on_list_item_selected")
    def test_on_start_adding_peaks_toggled_on(self, mock_on_list_item_selected):
        """Toggling peak mode on enables single point picking and disables selection list."""
        self._presenter._model = MagicMock()
        self._presenter.on_start_adding_peaks_toggled(True)
        self._presenter._model.turn_on_single_point_picking.assert_called_once()
        self._mock_view.start_peak_selection_in_lineplot.assert_called_once()
        self._mock_view.set_delete_all_selected_peaks_button_enabled.assert_called_once_with(False)
        self._mock_view.disable_and_uncheck_selection_list.assert_called_once()
        mock_on_list_item_selected.assert_called_once_with(CurrentTab.Grouping)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._on_list_item_selected")
    def test_on_start_adding_peaks_toggled_off(self, mock_on_list_item_selected):
        """Toggling peak mode off restores normal picking and re-enables selection list."""
        self._presenter._model = MagicMock()
        self._presenter.on_start_adding_peaks_toggled(False)
        self._presenter._model.turn_off_single_point_picking.assert_called_once()
        self._mock_view.end_peak_selection_in_lineplot.assert_called_once()
        self._mock_view.set_delete_all_selected_peaks_button_enabled.assert_called_once_with(True)
        self._mock_view.enable_and_restore_selection_list.assert_called_once()
        mock_on_list_item_selected.assert_called_once_with(CurrentTab.Grouping)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._create_and_add_monitor_mesh")
    def test_monitor_mesh_added(self, mock_create_monitor_mesh):
        mock_create_monitor_mesh.return_value = None
        self._presenter._update_view_main_plotter(refresh_limits=True)
        mock_create_monitor_mesh.assert_called_once()
        mock_create_monitor_mesh.reset_mock()

        mock_mesh = MagicMock()
        mock_create_monitor_mesh.return_value = mock_mesh
        self._presenter._update_view_main_plotter(refresh_limits=True)
        mock_create_monitor_mesh.assert_called_once()
        mock_mesh.transform.assert_called_once()

    def test_create_and_add_monitor_mesh(self):
        self._mock_view.is_show_monitors_checkbox_checked.return_value = False
        mesh = self._presenter._create_and_add_monitor_mesh()
        self.assertIsNone(mesh)

        self._mock_view.is_show_monitors_checkbox_checked.return_value = True
        self._model._monitor_positions = [np.zeros(3)]
        self._presenter._create_and_add_monitor_mesh()
        self._mock_view.add_rgba_mesh.assert_called_once()

    def test_create_and_add_monitor_mesh_no_monitors(self):
        self._mock_view.is_show_monitors_checkbox_checked.return_value = True
        self._model._monitor_positions = []
        mesh = self._presenter._create_and_add_monitor_mesh()
        self.assertIsNone(mesh)
        self._mock_view.add_rgba_mesh.assert_not_called()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_show_monitors_check_box_clicked_calls_update_plotter(self, mock_update_plotter):
        self._presenter.on_show_monitors_check_box_clicked()
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._create_and_add_sample_mesh")
    def test_sample_position_mesh_added(self, mock_create_sample_mesh):
        mock_create_sample_mesh.return_value = None
        self._presenter._update_view_main_plotter(refresh_limits=True)
        mock_create_sample_mesh.assert_called_once()
        mock_create_sample_mesh.reset_mock()

        mock_mesh = MagicMock()
        mock_create_sample_mesh.return_value = mock_mesh
        self._presenter._update_view_main_plotter(refresh_limits=True)
        mock_create_sample_mesh.assert_called_once()
        mock_mesh.transform.assert_called_once()

    def test_create_and_add_sample_mesh_checkbox_unchecked(self):
        self._mock_view.is_show_sample_position_checkbox_checked.return_value = False
        mesh = self._presenter._create_and_add_sample_mesh()
        self.assertIsNone(mesh)
        self._mock_view.add_rgba_mesh.assert_not_called()

    def test_create_and_add_sample_mesh_no_shape_uses_point_mesh(self):
        self._mock_view.is_show_sample_position_checkbox_checked.return_value = True
        self._model._sample_position = np.array([0.0, 0.0, 0.0])
        self._model._sample_shape = None
        self._presenter._create_and_add_sample_mesh()
        self._mock_view.add_rgba_mesh.assert_called_once()

    def test_create_and_add_sample_mesh_no_sample(self):
        self._mock_view.is_show_sample_position_checkbox_checked.return_value = True
        self._model._sample_position = None
        mesh = self._presenter._create_and_add_sample_mesh()
        self.assertIsNone(mesh)
        self._mock_view.add_rgba_mesh.assert_not_called()

    def test_create_and_add_sample_mesh_with_shape_creates_polydata(self):
        self._mock_view.is_show_sample_position_checkbox_checked.return_value = True
        self._model._sample_position = np.array([0.0, 0.0, 0.0])
        # Two triangles: shape (2, 3, 3) — 2 triangles, each with 3 vertices of xyz
        self._model._sample_shape = np.array([[[0, 0, 0], [1, 0, 0], [0, 1, 0]], [[0, 0, 0], [0, 1, 0], [0, 0, 1]]], dtype=float)
        self._presenter._create_and_add_sample_mesh()
        self._mock_view.add_rgba_mesh.assert_called_once()
        mesh_arg = self._mock_view.add_rgba_mesh.call_args.args[0]
        self.assertEqual(self._mock_view.add_rgba_mesh.call_args.kwargs["scalars"], "colours")
        # 2 triangles x 3 vertices = 6 vertices
        self.assertEqual(mesh_arg.n_points, 6)
        # colours array has 2 rows (one per triangle) with alpha=0.5
        np.testing.assert_allclose(mesh_arg["colours"][:, 3], 0.5)

    def test_create_and_add_sample_mesh_with_shape_uses_sample_colour(self):
        self._mock_view.is_show_sample_position_checkbox_checked.return_value = True
        self._model._sample_position = np.array([0.0, 0.0, 0.0])
        self._model._sample_shape = np.array([[[0, 0, 0], [1, 0, 0], [0, 1, 0]]], dtype=float)
        self._presenter._create_and_add_sample_mesh()
        mesh_arg = self._mock_view.add_rgba_mesh.call_args.args[0]
        r, g, b = self._presenter.sample_position_colour
        np.testing.assert_allclose(mesh_arg["colours"][0, 0], r / 255.0)
        np.testing.assert_allclose(mesh_arg["colours"][0, 1], g / 255.0)
        np.testing.assert_allclose(mesh_arg["colours"][0, 2], b / 255.0)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_show_sample_position_check_box_clicked_calls_update_plotter(self, mock_update_plotter):
        self._presenter.on_show_sample_position_check_box_clicked()
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.set_view_integration_limits")
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.calculate_and_set_full_integration_range")
    def test_on_integration_limits_reset_clicked(self, mock_calculate_range, mock_set_view_integration_limits):
        """Test on_integration_limits_reset_clicked recalculates integration range from model."""
        self._model.full_integration_limits = (0.0, 1000.0)
        self._model._integration_limits = (200, 300)
        self._presenter.on_integration_limits_reset_clicked()
        mock_calculate_range.assert_called_once()
        self._mock_view.set_integration_range_limits.assert_called_once_with((0.0, 1000.0))
        self._mock_view.set_integration_min_max_boxes.assert_called_once_with((0.0, 1000.0))
        mock_set_view_integration_limits.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter._transform_counts")
    @mock.patch.object(FullInstrumentViewModel, "counts_limits", new_callable=PropertyMock)
    def test_on_contour_range_reset_clicked(self, mock_counts_limits, mock_transform_counts):
        """Test on_contour_range_reset_clicked resets to full range."""
        self._model.full_counts_limits = (0, 100)
        self._model._counts_limits = (1, 2)
        mock_transform_counts.return_value = (0, 100)
        self._presenter.on_contour_range_reset_clicked()
        mock_transform_counts.assert_called_once()
        self.assertEqual(2, mock_counts_limits.call_count)
        self._mock_view.set_contour_range_limits.assert_called_once_with((0, 100))
        self._mock_view.set_contour_min_max_boxes.assert_called_once_with((0, 100))

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.on_integration_limits_reset_clicked")
    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    @mock.patch("instrumentview.FullInstrumentViewModel.FullInstrumentViewModel.apply_detector_items")
    def test_on_list_item_selected_masking_resets_integration_limits(self, mock_apply, mock_update_plotter, mock_reset_integration):
        """Test that selecting a mask list item triggers an integration range reset."""
        self._mock_view.selected_items_in_list.return_value = ["Mask 1"]
        self._mock_view.current_selected_lineplot_unit.return_value = "TOF"
        self._mock_view.sum_spectra_selected.return_value = False
        self._presenter._on_list_item_selected(CurrentTab.Masking)
        mock_apply.assert_called_once_with(["Mask 1"], CurrentTab.Masking)
        mock_update_plotter.assert_called_once()
        mock_reset_integration.assert_called_once()

    @mock.patch.object(FullInstrumentViewModel, "integration_limits", new_callable=PropertyMock)
    def test_integration_limits_in_current_unit_converts_from_workspace_to_view_unit(self, mock_integration_limits):
        """Test that integration_limits_in_current_unit returns model limits directly."""
        mock_integration_limits.return_value = (1000.0, 5000.0)
        result = self._presenter.integration_limits_in_current_unit()
        self.assertEqual(result, (1000.0, 5000.0))

    def test_count_scale_selection_by_index_uses_view_item_text(self):
        # Ensure selecting by index queries the view combo box when available
        self._mock_view.current_selected_count_scale.return_value = "Logarithmic"
        self._presenter.on_contour_range_reset_clicked = MagicMock()
        self._presenter.on_count_scale_selected(1)
        self.assertEqual(self._presenter._count_scale_mode, "Logarithmic")
        self._presenter.on_contour_range_reset_clicked.assert_called_once()

    def test_transform_counts_logarithmic(self):
        # Verify internal transform uses log10(counts + 1) for Logarithmic mode
        counts = np.array([0.0, 1.0, 9.0, 99.0])
        self._presenter._count_scale_mode = "Logarithmic"
        transformed = self._presenter._transform_counts(counts)
        np.testing.assert_allclose(transformed, np.log10(counts + 1))

    def test_renderers_eagerly_initialized(self):
        """Test that all renderers are initialized at construction time."""
        self.assertIsNotNone(self._presenter._point_cloud_renderer)
        self.assertIsNotNone(self._presenter._shape_renderer)
        self.assertIsNotNone(self._presenter._shape_renderer_full)
        self.assertIsNotNone(self._presenter._sbs_shape_renderer)
        self.assertIsNotNone(self._presenter._sbs_shape_renderer_full)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_reload_renderers_creates_new_instances(self, mock_update_plotter):
        """Test that _reload_renderers creates fresh renderer instances."""
        old_pc = self._presenter._point_cloud_renderer
        old_shape = self._presenter._shape_renderer
        old_shape_full = self._presenter._shape_renderer_full
        old_sbs = self._presenter._sbs_shape_renderer
        old_sbs_full = self._presenter._sbs_shape_renderer_full
        self._presenter._reload_renderers()
        self.assertIsNot(self._presenter._point_cloud_renderer, old_pc)
        self.assertIsNot(self._presenter._shape_renderer, old_shape)
        self.assertIsNot(self._presenter._shape_renderer_full, old_shape_full)
        self.assertIsNot(self._presenter._sbs_shape_renderer, old_sbs)
        self.assertIsNot(self._presenter._sbs_shape_renderer_full, old_sbs_full)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_render_mode_changed_shapes_fast_uses_fast_renderer(self, mock_update_plotter):
        """Test that Shapes (Fast) mode switches to the fast ShapeRenderer."""
        self._model.projection_type = ProjectionType.CYLINDRICAL_Y
        self._presenter._on_render_mode_changed("Shapes (Fast)")
        self.assertIs(self._presenter._renderer, self._presenter._shape_renderer)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_render_mode_changed_full_shapes_uses_full_renderer(self, mock_update_plotter):
        """Test that Full Shapes mode switches to the full ShapeRenderer."""
        self._model.projection_type = ProjectionType.CYLINDRICAL_Y
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_RAW_SHAPES)
        self.assertIs(self._presenter._renderer, self._presenter._shape_renderer_full)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_render_mode_changed_points_uses_point_cloud(self, mock_update_plotter):
        """Test that Points mode switches to PointCloudRenderer."""
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_POINTS)
        self.assertIs(self._presenter._renderer, self._presenter._point_cloud_renderer)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_render_mode_changed_side_by_side_fast_uses_sbs_renderer(self, mock_update_plotter):
        """Test that Shapes (Fast) with SIDE_BY_SIDE projection uses SideBySideShapeRenderer."""
        self._model.projection_type = ProjectionType.SIDE_BY_SIDE
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_SHAPES_FAST)
        self.assertIsInstance(self._presenter._renderer, SideBySideShapeRenderer)
        self.assertIs(self._presenter._renderer, self._presenter._sbs_shape_renderer)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_render_mode_changed_side_by_side_full_uses_sbs_full_renderer(self, mock_update_plotter):
        """Test that Full Shapes with SIDE_BY_SIDE projection uses the full SideBySideShapeRenderer."""
        self._model.projection_type = ProjectionType.SIDE_BY_SIDE
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_RAW_SHAPES)
        self.assertIs(self._presenter._renderer, self._presenter._sbs_shape_renderer_full)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_reload_renderers_sets_active_renderer(self, mock_update_plotter):
        """Test that _reload_renderers sets the active renderer based on render mode combo."""
        self._mock_view.get_render_mode_option.return_value = self._mock_view._RENDER_MODE_POINTS
        self._presenter._reload_renderers()
        self.assertIs(self._presenter._renderer, self._presenter._point_cloud_renderer)

        self._mock_view.get_render_mode_option.return_value = self._mock_view._RENDER_MODE_SHAPES_FAST
        self._model.projection_type = ProjectionType.CYLINDRICAL_Y
        self._presenter._reload_renderers()
        self.assertIs(self._presenter._renderer, self._presenter._shape_renderer)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_projection_option_changed_syncs_model(self, mock_update_plotter):
        """Test that changing projection updates model and enables the render mode combo."""
        self._mock_view.current_selected_projection.return_value = ProjectionType.SPHERICAL_X
        self._mock_view.get_render_mode_option.return_value = self._mock_view._RENDER_MODE_POINTS
        self._presenter._on_projection_option_changed()
        self.assertEqual(self._model.projection_type, ProjectionType.SPHERICAL_X)
        self._mock_view.set_render_mode_combo_enabled.assert_called_once_with(True)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_projection_option_changed_side_by_side_enables_combo(self, mock_update_plotter):
        """Test that side-by-side projection enables the render mode combo."""
        self._mock_view.current_selected_projection.return_value = ProjectionType.SIDE_BY_SIDE
        self._mock_view.get_render_mode_option.return_value = self._mock_view._RENDER_MODE_POINTS
        self._presenter._on_projection_option_changed()
        self.assertEqual(self._model.projection_type, ProjectionType.SIDE_BY_SIDE)
        self._mock_view.set_render_mode_combo_enabled.assert_called_once_with(True)
        self.assertIs(self._presenter._renderer, self._presenter._point_cloud_renderer)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_renderer_reuse_on_mode_change(self, mock_update_plotter):
        """Test that renderers are reused when switching render modes."""
        self._model.projection_type = ProjectionType.CYLINDRICAL_Y
        pc_renderer1 = self._presenter._renderer
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_SHAPES_FAST)
        shape_renderer1 = self._presenter._renderer
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_POINTS)
        pc_renderer2 = self._presenter._renderer
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_SHAPES_FAST)
        shape_renderer2 = self._presenter._renderer
        # Should reuse cached instances
        self.assertIs(pc_renderer1, pc_renderer2)
        self.assertIs(shape_renderer1, shape_renderer2)
        self.assertEqual(mock_update_plotter.call_count, 3)

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_render_mode_changed_side_by_side_uses_sbs_renderer(self, mock_update_plotter):
        """Test that Shapes (Fast) with SIDE_BY_SIDE projection uses SideBySideShapeRenderer."""
        self._model.projection_type = ProjectionType.SIDE_BY_SIDE
        self._presenter._on_render_mode_changed(self._mock_view._RENDER_MODE_SHAPES_FAST)
        self.assertIsInstance(self._presenter._renderer, SideBySideShapeRenderer)
        self.assertIs(self._presenter._renderer, self._presenter._sbs_shape_renderer)
        mock_update_plotter.assert_called_once()

    @mock.patch("instrumentview.FullInstrumentViewPresenter.FullInstrumentViewPresenter.update_plotter")
    def test_on_render_mode_changed_stores_option(self, mock_update_plotter):
        """Test that on_render_mode_changed calls store_render_mode_option on the view."""
        self._presenter.on_render_mode_changed(1)
        self._mock_view.store_render_mode_option.assert_called_once()


if __name__ == "__main__":
    unittest.main()
