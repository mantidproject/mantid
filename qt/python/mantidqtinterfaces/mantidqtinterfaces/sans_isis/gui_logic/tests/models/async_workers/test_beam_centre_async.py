# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2021 ISIS Rutherford Appleton Laboratory UKRI,
#     NScD Oak Ridge National Laboratory, European Spallation Source
#     & Institut Laue - Langevin
# SPDX - License - Identifier: GPL - 3.0 +
import unittest
from unittest import mock

from sans.common.enums import DetectorType
from mantidqtinterfaces.sans_isis.gui_logic.models.async_workers.beam_centre_async import BeamCentreAsync
from mantidqtinterfaces.sans_isis.gui_logic.presenter.beam_centre_presenter import BeamCentrePresenter


@mock.patch("mantidqtinterfaces.sans_isis.gui_logic.models.async_workers.beam_centre_async.SANSCentreFinder")
class BeamCentreAsyncTest(unittest.TestCase):
    def setUp(self) -> None:
        self.mocked_presenter = mock.create_autospec(BeamCentrePresenter, instance=True)

        self.worker = BeamCentreAsync(parent_presenter=self.mocked_presenter)
        self.worker.set_unit_test_mode(True)

    def test_that_find_beam_centre_calls_centre_finder_once_for_lab(self, mocked_alg):
        state = mock.NonCallableMock()
        fields = mock.NonCallableMock()
        fields.component = DetectorType.LAB
        self.worker.find_beam_centre(state, settings=fields)

        mocked_instance = mocked_alg.return_value
        mocked_instance.assert_called_once_with(
            state,
            r_min=fields.r_min,
            r_max=fields.r_max,
            max_iter=fields.max_iterations,
            x_start=fields.lab_pos_1,
            y_start=fields.lab_pos_2,
            tolerance=fields.tolerance,
            find_direction=fields.find_direction,
            verbose=fields.verbose,
            component=fields.component,
            reduction_method=True,
        )

    def test_that_find_beam_centre_calls_centre_finder_once_for_hab(self, mocked_alg):
        state = mock.NonCallableMock()
        fields = mock.NonCallableMock()
        fields.component = DetectorType.HAB
        self.worker.find_beam_centre(state, settings=fields)

        mocked_instance = mocked_alg.return_value
        mocked_instance.assert_called_once_with(
            state,
            r_min=fields.r_min,
            r_max=fields.r_max,
            max_iter=fields.max_iterations,
            x_start=fields.hab_pos_1,
            y_start=fields.hab_pos_2,
            tolerance=fields.tolerance,
            find_direction=fields.find_direction,
            verbose=fields.verbose,
            component=fields.component,
            reduction_method=True,
        )

    def test_returned_value_is_forwarded_on_success(self, mocked_alg):
        state = mock.NonCallableMock()
        fields = mock.NonCallableMock()
        fields.component = DetectorType.HAB

        mocked_instance = mocked_alg.return_value
        expected = {"pos1": 1.0, "pos2": 3.0}
        mocked_instance.return_value = expected

        self.worker.find_beam_centre(state, settings=fields)
        self.mocked_presenter.on_update_centre_values.assert_called_once_with(expected)

    def test_beam_centre_errors_with_no_direction(self, mocked_alg):
        state = mock.NonCallableMock()
        fields = mock.NonCallableMock()
        fields.find_direction = None

        self.worker._logger = mock.create_autospec(self.worker._logger, instance=True)
        self.worker.find_beam_centre(state, fields)
        self.assertEqual(0, mocked_alg.return_value.call_count)
        self.worker._logger.error.assert_called_once()
        self.mocked_presenter.on_processing_error_centre_finder.assert_called_once()
