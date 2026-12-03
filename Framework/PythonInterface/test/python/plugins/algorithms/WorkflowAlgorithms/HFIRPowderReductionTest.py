# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
# pylint: disable=no-init,invalid-name,attribute-defined-outside-init
import unittest
from mantid.simpleapi import (
    HFIRPowderReduction,
    CreateSampleWorkspace,
    CreateWorkspace,
    EditInstrumentGeometry,
    ExtractMask,
    AddSampleLog,
    SaveNexusESS,
    SaveNexusProcessed,
    MaskDetectors,
    LoadEmptyInstrument,
    mtd,
)
from mantid.api import AlgorithmManager, ExperimentInfo
from mantid.kernel import Logger, Property
from plugins.algorithms.WorkflowAlgorithms.HFIRPowderReduction import HFIRPowderReduction as _HFIRPowderReduction, _findRunFiles
import h5py
import os
import numpy as np
import tempfile
import shutil
from unittest.mock import patch

_MODULE = "plugins.algorithms.WorkflowAlgorithms.HFIRPowderReduction"


def _patchFileFinder():
    """Patch FileFinder, clearing the run file cache so that no earlier lookup is reused."""
    _findRunFiles.cache_clear()
    return patch(f"{_MODULE}.FileFinder")


def _findRunsInIPTS(ipts):
    """A FileFinder.findRuns stand-in that finds every run of a comma separated hint in the given IPTS."""
    return lambda hint, *args: [f"/HFIR/HB2C/IPTS-{ipts}/nexus/{run}.nxs.h5" for run in hint.split(",")]


def _create_algo(**kwargs):
    """Helper to create and initialize an HFIRPowderReduction algorithm with properties set."""
    algo = _HFIRPowderReduction()
    algo.initialize()
    algo.temp_workspace_list = []
    for key, value in kwargs.items():
        algo.setProperty(key, value)
    return algo


class LoadInputErrorMessages(unittest.TestCase):
    def test_validate_sample_inputs_too_many_fields(self):
        # Test that providing both filename and IPTS/RunNumbers raises a RuntimeError
        with self.assertRaises(RuntimeError) as cm:
            res = HFIRPowderReduction(SampleFilename="HB2C_7000.nxs.h5", SampleIPTS=123, SampleRunNumbers=[456], Instrument="WAND^2")  # noqa: F841

        # Check the error message
        error_msg = str(cm.exception)
        self.assertIn("SampleFilename", error_msg)
        self.assertIn(
            "Too many fields filled: Must specify either SampleFilename or SampleRunNumbers (with optional SampleIPTS)", error_msg
        )

    def test_validate_sample_inputs_missing_fields(self):
        # Test that not providing any sample inputs raises a RuntimeError
        with self.assertRaises(RuntimeError) as cm:
            res = HFIRPowderReduction(Instrument="WAND^2")  # noqa: F841

        # Check the error message
        error_msg = str(cm.exception)
        self.assertIn("SampleFilename", error_msg)
        self.assertIn("Missing required field: Must specify either SampleFilename or SampleRunNumbers", error_msg)

    def test_validate_optional_fields_too_many(self):
        # Test each optional field (Vanadium, VanadiumBackground, SampleBackground)
        all_fields = ["Sample", "Vanadium", "VanadiumBackground", "SampleBackground"]

        for field in all_fields:
            # Test that providing both filename and IPTS/RunNumbers for optional fields raises a RuntimeError
            kwargs = {
                "SampleFilename": "HB2C_7000.nxs.h5",  # Valid sample input
                f"{field}Filename": "HB2C_7000.nxs.h5",
                f"{field}IPTS": 123,
                f"{field}RunNumbers": [456],
                "Instrument": "WAND^2",
            }

            with self.assertRaises(RuntimeError) as cm:
                res = HFIRPowderReduction(**kwargs)  # noqa: F841

            # Check the error message
            error_msg = str(cm.exception)
            self.assertIn(f"{field}Filename", error_msg)
            self.assertIn(
                f"Too many fields filled: Must specify either {field}Filename or {field}RunNumbers (with optional {field}IPTS)", error_msg
            )

    def test_validate_missing_runnumbers(self):
        all_fields = ["Sample", "Vanadium", "VanadiumBackground", "SampleBackground"]

        for field in all_fields:
            # Test that an IPTS without RunNumbers raises a RuntimeError
            kwargs = {f"{field}IPTS": 123, "Instrument": "WAND^2"}

            with self.assertRaises(RuntimeError) as cm:
                res = HFIRPowderReduction(**kwargs)  # noqa: F841

            # Check the error message
            error_msg = str(cm.exception)
            self.assertIn(f"{field}RunNumbers", error_msg)
            self.assertIn(f"{field}RunNumbers must be provided if {field}IPTS is provided", error_msg)

    def test_validate_runnumbers_without_ipts_looks_up_ipts(self):
        # The IPTS is optional: run numbers alone are valid when the runs can be found
        found = {"Sample": 456, "Vanadium": 457, "VanadiumBackground": 458, "SampleBackground": 459}
        kwargs = {f"{field}RunNumbers": [run] for field, run in found.items()}
        algo = _create_algo(Instrument="WAND^2", **kwargs)
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = _findRunsInIPTS(1234)
            issues = algo.validateInputs()
        for field in found:
            self.assertNotIn(f"{field}IPTS", issues)
            self.assertNotIn(f"{field}RunNumbers", issues)

    def test_valid_sample_input_combinations(self):
        # Test filename only - should not raise
        try:
            res = HFIRPowderReduction(
                SampleFilename="HB2C_7000.nxs.h5",
                Instrument="WAND^2",
                OutputWorkspace="test_workspace",
            )
        except RuntimeError as e:
            if "Must specify either SampleFilename or SampleIPTS AND SampleRunNumbers" in str(e):
                self.fail("Valid input combination with SampleFilename failed validation")

        # Test IPTS and RunNumbers - should not raise
        try:
            res = HFIRPowderReduction(  # noqa: F841
                SampleIPTS=123,
                SampleRunNumbers=[456],
                Instrument="WAND^2",
                OutputWorkspace="test_workspace",
            )
        except RuntimeError as e:
            if "Must specify either SampleFilename or SampleIPTS AND SampleRunNumbers" in str(e):
                self.fail("Valid input combination with IPTS and RunNumbers failed validation")

    def test_validate_xmin_xmax(self):
        # XMin and XMax are optional, so leaving either out must not be a validation error
        for limits in ({"XMax": 10.0}, {"XMin": 1.0}, {}):
            algo = _create_algo(SampleFilename="HB2C_7000.nxs.h5", Instrument="WAND^2", **limits)
            issues = algo.validateInputs()
            self.assertNotIn("XMin", issues)
            self.assertNotIn("XMax", issues)

        # Test that XMin >= XMax raises a RuntimeError
        with self.assertRaises(RuntimeError) as cm:
            res = HFIRPowderReduction(  # noqa: F841
                SampleFilename="HB2C_7000.nxs.h5",
                XMin=10.0,
                XMax=5.0,
                Instrument="WAND^2",
                OutputWorkspace="test_workspace",
            )

        error_msg = str(cm.exception)
        self.assertIn("XMin", error_msg)
        self.assertIn("XMax", error_msg)
        self.assertIn("XMin (10.0) cannot be greater than or equal to XMax (5.0)", error_msg)

    def test_validate_bin_width(self):
        # Test that a zero bin width raises a RuntimeError
        with self.assertRaises(RuntimeError) as cm:
            res = HFIRPowderReduction(  # noqa: F841
                SampleFilename="HB2C_7000.nxs.h5",
                XBinWidth=0.0,
                Instrument="WAND^2",
                OutputWorkspace="test_workspace",
            )
        error_msg = str(cm.exception)
        self.assertIn("XBinWidth must be greater than zero", error_msg)

    def test_validate_instrument(self):
        # Test that missing Instrument raises a RuntimeError
        with self.assertRaises(RuntimeError) as cm:
            res = HFIRPowderReduction(  # noqa: F841
                SampleFilename="HB2C_7000.nxs.h5",
                XMin=1.0,
                XMax=10.0,
                OutputWorkspace="test_workspace",
            )

        error_msg = str(cm.exception)
        self.assertIn("Instrument", error_msg)
        self.assertIn("Instrument must be provided", error_msg)

    def test_validate_wavelength(self):
        # Test that missing Wavelength raises a RuntimeError
        with self.assertRaises(RuntimeError) as cm:
            res = HFIRPowderReduction(  # noqa: F841
                SampleFilename="HB2C_7000.nxs.h5",
                XMin=1.0,
                XMax=10.0,
                Instrument="WAND^2",
                VanadiumDiameter=0.5,
                OutputWorkspace="test_workspace",
            )

        error_msg = str(cm.exception)
        self.assertIn("Wavelength", error_msg)
        self.assertIn("Wavelength must be provided", error_msg)

    def test_vanadium_diameter(self):
        # Test that missing Vandaium Diameter raises a RuntimeError
        with self.assertRaises(RuntimeError) as cm:
            res = HFIRPowderReduction(  # noqa: F841
                SampleFilename="HB2C_7000.nxs.h5",
                XMin=1.0,
                XMax=10.0,
                Instrument="WAND^2",
                Wavelength=2.5,
                OutputWorkspace="test_workspace",
            )

        error_msg = str(cm.exception)
        self.assertIn("VanadiumDiameter", error_msg)
        self.assertIn("VanadiumDiameter must be provided", error_msg)

    # These tests will be uncommented and verified once real MIDAS data is obtained
    # def test_load_midas_data(self):
    #     # Test that valid MIDAS data loads without error via _loadMIDASData
    #     algo = _create_algo(Instrument="MIDAS")
    #     try:
    #         algo._loadMIDASData(["Midas_HFIR_1234.nxs.h5"], None, [], "test_midas_load")
    #     except RuntimeError as e:
    #         self.fail(f"Valid MIDAS data failed to load: {e}")
    #     finally:
    #         if mtd.doesExist("test_midas_load"):
    #             mtd.remove("test_midas_load")

    # def test_load_midas_contents(self):
    #     # Test loading MIDAS data and verify contents
    #     algo = _create_algo(Instrument="MIDAS")
    #     algo._loadMIDASData(["Midas_HFIR_1234.nxs.h5"], None, [], "test_midas_contents")
    #     ws = mtd["test_midas_contents"]
    #     self.assertTrue(ws)
    #     self.assertEqual(ws.blocksize(), 1)
    #     self.assertEqual(ws.getNumberHistograms(), 1966080 // 4)
    #     self.assertEqual(ws.y(257775), 4)
    #     self.assertEqual(ws.run().getProtonCharge(), 907880)
    #     self.assertAlmostEqual(ws.run().getLogData("duration").value, 40.05)

    #     # Check masking
    #     self.assertTrue(ws.detectorInfo().isMasked(0))
    #     self.assertTrue(ws.detectorInfo().isMasked(1))
    #     self.assertFalse(ws.detectorInfo().isMasked(2))
    #     self.assertTrue(ws.detectorInfo().isMasked(512))
    #     self.assertTrue(ws.detectorInfo().isMasked(480 * 512 * 8 - 256))
    #     self.assertFalse(ws.detectorInfo().isMasked(480 * 512 * 8 - 256 - 512 * 6))

    # def test_load_midas_workspaces(self):
    #     # Test loading MIDAS for each type of input and verify workspaces are created
    #     algo = _create_algo(
    #         SampleFilename="Midas_HFIR_1234.nxs.h5",
    #         VanadiumFilename="Midas_HFIR_1234.nxs.h5",
    #         SampleBackgroundFilename="Midas_HFIR_1234.nxs.h5",
    #         VanadiumBackgroundFilename="Midas_HFIR_1234.nxs.h5",
    #         Instrument="MIDAS",
    #     )
    #     sample_ws = algo._load_sample_data()
    #     self.assertTrue(len(sample_ws) > 0)
    #     vanadium_ws = algo._load_vanadium_data()
    #     self.assertIsNotNone(vanadium_ws)
    #     vanadium_bg_ws = algo._load_vanadium_background_data()
    #     self.assertIsNotNone(vanadium_bg_ws)
    #     sample_bg_ws = algo._load_sample_background_data()
    #     self.assertIsNotNone(sample_bg_ws)

    # def test_load_existing_midas(self):
    #     # Test that _loadMIDASData creates a workspace in the ADS
    #     algo = _create_algo(Instrument="MIDAS")
    #     algo._loadMIDASData(["HB2C_7000.nxs.h5"], None, [], "test_existing_midas")
    #     self.assertTrue(mtd.doesExist("test_existing_midas"))


class WarnUnsetOptionalFieldsTests(unittest.TestCase):
    def test_all_warnings_when_no_optional_fields_set(self):
        """Test that all optional field warnings are logged when none are set."""
        algo = _create_algo(Instrument="WAND^2")
        with patch.object(Logger, "warning") as mock_warning:
            algo._warn_unset_optional_fields()
            messages = [call.args[0] for call in mock_warning.call_args_list]
            self.assertIn("No vanadium run supplied. Data will not be normalized by vanadium.", messages)
            self.assertIn("VanadiumBackground is not set.", messages)
            self.assertIn("SampleBackground is not set.", messages)
            self.assertIn("MaskWorkspace is not set.", messages)
            self.assertIn("MaskAngle is not set.", messages)
            self.assertEqual(mock_warning.call_count, 5)

    def test_no_vanadium_warning_when_vanadium_filename_set(self):
        """Test that no vanadium warning is logged when VanadiumFilename is provided."""
        algo = _create_algo(Instrument="WAND^2", VanadiumFilename="HB2C_7000.nxs.h5")
        with patch.object(Logger, "warning") as mock_warning:
            algo._warn_unset_optional_fields()
            messages = [call.args[0] for call in mock_warning.call_args_list]
            self.assertNotIn("No vanadium run supplied. Data will not be normalized by vanadium.", messages)

    def test_no_vanadium_warning_when_vanadium_ipts_and_runs_set(self):
        """Test that no vanadium warning is logged when VanadiumIPTS and VanadiumRunNumbers are provided."""
        algo = _create_algo(Instrument="WAND^2", VanadiumIPTS=123, VanadiumRunNumbers=[456])
        with patch.object(Logger, "warning") as mock_warning:
            algo._warn_unset_optional_fields()
            messages = [call.args[0] for call in mock_warning.call_args_list]
            self.assertNotIn("No vanadium run supplied. Data will not be normalized by vanadium.", messages)

    def test_no_vanadium_background_warning_when_set(self):
        """Test that no VanadiumBackground warning is logged when it is provided."""
        algo = _create_algo(Instrument="WAND^2", VanadiumBackgroundFilename="HB2C_7000.nxs.h5")
        with patch.object(Logger, "warning") as mock_warning:
            algo._warn_unset_optional_fields()
            messages = [call.args[0] for call in mock_warning.call_args_list]
            self.assertNotIn("VanadiumBackground is not set.", messages)

    def test_no_sample_background_warning_when_set(self):
        """Test that no SampleBackground warning is logged when it is provided."""
        algo = _create_algo(Instrument="WAND^2", SampleBackgroundFilename="HB2C_7000.nxs.h5")
        with patch.object(Logger, "warning") as mock_warning:
            algo._warn_unset_optional_fields()
            messages = [call.args[0] for call in mock_warning.call_args_list]
            self.assertNotIn("SampleBackground is not set.", messages)

    def test_no_mask_angle_warning_when_set(self):
        """Test that no MaskAngle warning is logged when it is provided."""
        algo = _create_algo(Instrument="WAND^2", MaskAngle=60.0)
        with patch.object(Logger, "warning") as mock_warning:
            algo._warn_unset_optional_fields()
            messages = [call.args[0] for call in mock_warning.call_args_list]
            self.assertNotIn("MaskAngle is not set.", messages)

    def test_no_warnings_when_all_optional_fields_set(self):
        """Test that no warnings are logged when all optional fields are provided."""
        sample_ws = CreateSampleWorkspace()
        mask_workspace = ExtractMask(InputWorkspace=sample_ws, OutputWorkspace="test_mask").OutputWorkspace
        algo = _create_algo(
            Instrument="WAND^2",
            VanadiumFilename="HB2C_7000.nxs.h5",
            VanadiumBackgroundFilename="HB2C_7000.nxs.h5",
            SampleBackgroundFilename="HB2C_7000.nxs.h5",
            MaskWorkspace=mask_workspace,
            MaskAngle=60.0,
        )
        with patch.object(Logger, "warning") as mock_warning:
            algo._warn_unset_optional_fields()
            messages = [call.args[0] for call in mock_warning.call_args_list]
            self.assertEqual(mock_warning.call_count, 0)
            self.assertEqual(messages, [])


class AutoPopulateTests(unittest.TestCase):
    def test_auto_populate_instrument_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        instrument_prop = algo.getProperty("Instrument")
        instrument_prop.settings._applyChanges(algo, "Instrument")
        instrument = instrument_prop.value
        self.assertEqual(instrument, "WAND^2")

    def test_auto_populate_normalise_by_from_instrument(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        # Test WAND^2 sets NormaliseBy to Monitor
        algo.setProperty("Instrument", "WAND^2")
        normalise_by_prop = algo.getProperty("NormaliseBy")
        normalise_by_prop.settings._applyChanges(algo, "NormaliseBy")
        normalise_by = normalise_by_prop.value
        self.assertEqual(normalise_by, "Monitor")
        # Test MIDAS sets NormaliseBy to Time
        algo.setProperty("Instrument", "MIDAS")
        normalise_by_prop.settings._applyChanges(algo, "NormaliseBy")
        normalise_by = algo.getProperty("NormaliseBy").value
        self.assertEqual(normalise_by, "Time")

    def test_auto_populate_wavelength_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        vanadium_diameter_prop = algo.getProperty("Wavelength")
        if isinstance(vanadium_diameter_prop.settings, list):
            for setting in vanadium_diameter_prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "Wavelength")
        else:
            if hasattr(vanadium_diameter_prop.settings, "_applyChanges"):
                vanadium_diameter_prop.settings._applyChanges(algo, "Wavelength")
        diameter = vanadium_diameter_prop.value
        self.assertEqual(diameter, 2.5)

    def test_auto_populate_vanadium_diameter_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        vanadium_diameter_prop = algo.getProperty("VanadiumDiameter")
        if isinstance(vanadium_diameter_prop.settings, list):
            for setting in vanadium_diameter_prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "VanadiumDiameter")
        else:
            if hasattr(vanadium_diameter_prop.settings, "_applyChanges"):
                vanadium_diameter_prop.settings._applyChanges(algo, "VanadiumDiameter")
        diameter = vanadium_diameter_prop.value
        self.assertEqual(diameter, 0.5)

    def test_auto_populate_vanadium_run_numbers_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        vanadium_run_numbers_prop = algo.getProperty("VanadiumRunNumbers")
        if isinstance(vanadium_run_numbers_prop.settings, list):
            for setting in vanadium_run_numbers_prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "VanadiumRunNumbers")
        else:
            if hasattr(vanadium_run_numbers_prop.settings, "_applyChanges"):
                vanadium_run_numbers_prop.settings._applyChanges(algo, "VanadiumRunNumbers")
        run_numbers = vanadium_run_numbers_prop.value
        compareResult = (run_numbers == np.array([7001, 7002])).all()
        self.assertTrue(compareResult)

    def test_auto_populate_vanadium_background_run_numbers_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        vanadium_background_run_numbers_prop = algo.getProperty("VanadiumBackgroundRunNumbers")
        if isinstance(vanadium_background_run_numbers_prop.settings, list):
            for setting in vanadium_background_run_numbers_prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "VanadiumBackgroundRunNumbers")
        else:
            if hasattr(vanadium_background_run_numbers_prop.settings, "_applyChanges"):
                vanadium_background_run_numbers_prop.settings._applyChanges(algo, "VanadiumBackgroundRunNumbers")
        run_numbers = vanadium_background_run_numbers_prop.value
        compareResult = (run_numbers == np.array([7003, 7004])).all()
        self.assertTrue(compareResult)

    def test_auto_populate_vanadium_ipts_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        vanadium_ipts_prop = algo.getProperty("VanadiumIPTS")
        if isinstance(vanadium_ipts_prop.settings, list):
            for setting in vanadium_ipts_prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "VanadiumIPTS")
        else:
            if hasattr(vanadium_ipts_prop.settings, "_applyChanges"):
                vanadium_ipts_prop.settings._applyChanges(algo, "VanadiumIPTS")
        ipts = vanadium_ipts_prop.value
        self.assertEqual(ipts, 789)

    def test_auto_populate_vanadium_background_ipts_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        vanadium_background_ipts_prop = algo.getProperty("VanadiumBackgroundIPTS")
        if isinstance(vanadium_background_ipts_prop.settings, list):
            for setting in vanadium_background_ipts_prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "VanadiumBackgroundIPTS")
        else:
            if hasattr(vanadium_background_ipts_prop.settings, "_applyChanges"):
                vanadium_background_ipts_prop.settings._applyChanges(algo, "VanadiumBackgroundIPTS")
        ipts = vanadium_background_ipts_prop.value
        self.assertEqual(ipts, 987)

    def test_auto_populate_wavelength_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            wavelength_prop = algo.getProperty("Wavelength")
            if isinstance(wavelength_prop.settings, list):
                for setting in wavelength_prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "Wavelength")
            else:
                if hasattr(wavelength_prop.settings, "_applyChanges"):
                    wavelength_prop.settings._applyChanges(algo, "Wavelength")
            wavelength = wavelength_prop.value
            self.assertEqual(wavelength, 2.5)

    def test_auto_populate_vanadium_diameter_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            vanadium_diameter_prop = algo.getProperty("VanadiumDiameter")
            if isinstance(vanadium_diameter_prop.settings, list):
                for setting in vanadium_diameter_prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "VanadiumDiameter")
            else:
                if hasattr(vanadium_diameter_prop.settings, "_applyChanges"):
                    vanadium_diameter_prop.settings._applyChanges(algo, "VanadiumDiameter")
            diameter = vanadium_diameter_prop.value
            self.assertEqual(diameter, 0.5)

    def test_auto_populate_vanadium_run_numbers_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            vanadium_run_numbers_prop = algo.getProperty("VanadiumRunNumbers")
            if isinstance(vanadium_run_numbers_prop.settings, list):
                for setting in vanadium_run_numbers_prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "VanadiumRunNumbers")
            else:
                if hasattr(vanadium_run_numbers_prop.settings, "_applyChanges"):
                    vanadium_run_numbers_prop.settings._applyChanges(algo, "VanadiumRunNumbers")
            run_numbers = vanadium_run_numbers_prop.value
            compareResult = (run_numbers == np.array([7001, 7002])).all()
            self.assertTrue(compareResult)

    def test_auto_populate_vanadium_background_run_numbers_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            vanadium_background_run_numbers_prop = algo.getProperty("VanadiumBackgroundRunNumbers")
            if isinstance(vanadium_background_run_numbers_prop.settings, list):
                for setting in vanadium_background_run_numbers_prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "VanadiumBackgroundRunNumbers")
            else:
                if hasattr(vanadium_background_run_numbers_prop.settings, "_applyChanges"):
                    vanadium_background_run_numbers_prop.settings._applyChanges(algo, "VanadiumBackgroundRunNumbers")
            run_numbers = vanadium_background_run_numbers_prop.value
            compareResult = (run_numbers == np.array([7003, 7004])).all()
            self.assertTrue(compareResult)

    def test_auto_populate_vanadium_ipts_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            prop = algo.getProperty("VanadiumIPTS")
            if isinstance(prop.settings, list):
                for setting in prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "VanadiumIPTS")
            else:
                if hasattr(prop.settings, "_applyChanges"):
                    prop.settings._applyChanges(algo, "VanadiumIPTS")
            val = prop.value
            compareResult = val == 789
            self.assertTrue(compareResult)

    def test_auto_populate_vanadium_background_ipts_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            prop = algo.getProperty("VanadiumBackgroundIPTS")
            if isinstance(prop.settings, list):
                for setting in prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "VanadiumBackgroundIPTS")
            else:
                if hasattr(prop.settings, "_applyChanges"):
                    prop.settings._applyChanges(algo, "VanadiumBackgroundIPTS")
            val = prop.value
            compareResult = val == 987
            self.assertTrue(compareResult)

    def test_auto_populate_sample_chemical_formula_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        prop = algo.getProperty("SampleChemicalFormula")
        if isinstance(prop.settings, list):
            for setting in prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "SampleChemicalFormula")
        else:
            if hasattr(prop.settings, "_applyChanges"):
                prop.settings._applyChanges(algo, "SampleChemicalFormula")
        formula = prop.value
        self.assertEqual(formula, "Fe2 O3")

    def test_auto_populate_sample_crystal_density_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        prop = algo.getProperty("SampleCrystalDensity")
        if isinstance(prop.settings, list):
            for setting in prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "SampleCrystalDensity")
        else:
            if hasattr(prop.settings, "_applyChanges"):
                prop.settings._applyChanges(algo, "SampleCrystalDensity")
        density = prop.value
        self.assertEqual(density, 5.24)

    def test_auto_populate_sample_packing_fraction_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        prop = algo.getProperty("SamplePackingFraction")
        if isinstance(prop.settings, list):
            for setting in prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "SamplePackingFraction")
        else:
            if hasattr(prop.settings, "_applyChanges"):
                prop.settings._applyChanges(algo, "SamplePackingFraction")
        fraction = prop.value
        self.assertEqual(fraction, 0.6)

    def test_auto_populate_sample_diameter_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        prop = algo.getProperty("SampleDiameter")
        if isinstance(prop.settings, list):
            for setting in prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "SampleDiameter")
        else:
            if hasattr(prop.settings, "_applyChanges"):
                prop.settings._applyChanges(algo, "SampleDiameter")
        diameter = prop.value
        self.assertEqual(diameter, 0.8)

    def test_auto_populate_sample_height_from_filename(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        fp = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        algo.setProperty("SampleFilename", fp)
        prop = algo.getProperty("SampleHeight")
        if isinstance(prop.settings, list):
            for setting in prop.settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, "SampleHeight")
        else:
            if hasattr(prop.settings, "_applyChanges"):
                prop.settings._applyChanges(algo, "SampleHeight")
        height = prop.value
        self.assertEqual(height, 3.0)

    def test_auto_populate_sample_chemical_formula_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            prop = algo.getProperty("SampleChemicalFormula")
            if isinstance(prop.settings, list):
                for setting in prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "SampleChemicalFormula")
            else:
                if hasattr(prop.settings, "_applyChanges"):
                    prop.settings._applyChanges(algo, "SampleChemicalFormula")
            self.assertEqual(prop.value, "Fe2 O3")

    def test_auto_populate_sample_crystal_density_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            prop = algo.getProperty("SampleCrystalDensity")
            if isinstance(prop.settings, list):
                for setting in prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "SampleCrystalDensity")
            else:
                if hasattr(prop.settings, "_applyChanges"):
                    prop.settings._applyChanges(algo, "SampleCrystalDensity")
            self.assertEqual(prop.value, 5.24)

    def test_auto_populate_sample_packing_fraction_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            prop = algo.getProperty("SamplePackingFraction")
            if isinstance(prop.settings, list):
                for setting in prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "SamplePackingFraction")
            else:
                if hasattr(prop.settings, "_applyChanges"):
                    prop.settings._applyChanges(algo, "SamplePackingFraction")
            self.assertEqual(prop.value, 0.6)

    def test_auto_populate_sample_diameter_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            prop = algo.getProperty("SampleDiameter")
            if isinstance(prop.settings, list):
                for setting in prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "SampleDiameter")
            else:
                if hasattr(prop.settings, "_applyChanges"):
                    prop.settings._applyChanges(algo, "SampleDiameter")
            self.assertEqual(prop.value, 0.8)

    def test_auto_populate_sample_height_from_run_numbers(self):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")
        original_h5py_File = h5py.File

        def mock_file_func(path, mode="r"):
            return original_h5py_File(existing_file, mode)

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            prop = algo.getProperty("SampleHeight")
            if isinstance(prop.settings, list):
                for setting in prop.settings:
                    if hasattr(setting, "_applyChanges"):
                        setting._applyChanges(algo, "SampleHeight")
            else:
                if hasattr(prop.settings, "_applyChanges"):
                    prop.settings._applyChanges(algo, "SampleHeight")
            self.assertEqual(prop.value, 3.0)

    # Bad / corrupt file handling for sample auto-population
    SAMPLE_PROPS = ["SampleChemicalFormula", "SampleCrystalDensity", "SamplePackingFraction", "SampleDiameter", "SampleHeight"]

    def _apply_sample_settings(self, algo):
        """Trigger every registered _applyChanges for the 5 sample auto-pop properties."""
        for name in self.SAMPLE_PROPS:
            prop = algo.getProperty(name)
            settings = prop.settings if isinstance(prop.settings, list) else [prop.settings]
            for setting in settings:
                if hasattr(setting, "_applyChanges"):
                    setting._applyChanges(algo, name)

    def _assert_sample_defaults_unchanged(self, algo):
        """Assert all 5 sample properties remain at their declared defaults."""
        self.assertEqual(algo.getProperty("SampleChemicalFormula").value, "")
        self.assertEqual(algo.getProperty("SampleCrystalDensity").value, Property.EMPTY_DBL)
        self.assertEqual(algo.getProperty("SamplePackingFraction").value, 0.5)
        self.assertEqual(algo.getProperty("SampleDiameter").value, Property.EMPTY_DBL)
        self.assertEqual(algo.getProperty("SampleHeight").value, 0.0)

    def test_sample_auto_populate_from_run_numbers_nonexistent_file_does_not_crash(self):
        """Run-number-driven auto-pop should gracefully skip when the constructed path doesn't exist.

        Note: SampleFilename itself validates existence at set-time, so this scenario is
        only reachable via the SampleIPTS + SampleRunNumbers path that constructs file paths.
        """
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        def mock_file_func(path, mode="r"):
            raise FileNotFoundError(f"No such file: {path}")

        with patch("h5py.File", side_effect=mock_file_func):
            algo.setProperty("SampleIPTS", 123)
            algo.setProperty("SampleRunNumbers", [456])
            algo.setProperty("Instrument", "WAND^2")
            self._apply_sample_settings(algo)
            self._assert_sample_defaults_unchanged(algo)

    def test_sample_auto_populate_corrupted_file_does_not_crash(self):
        """Auto-pop should gracefully skip when SampleFilename points to a non-HDF5 file."""
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        temp_dir = tempfile.mkdtemp()
        try:
            corrupt_file = os.path.join(temp_dir, "HB2C_999.nxs.h5")
            with open(corrupt_file, "wb") as f:
                f.write(b"not a valid HDF5 file - just garbage bytes")
            algo.setProperty("SampleFilename", corrupt_file)
            self._apply_sample_settings(algo)
            self._assert_sample_defaults_unchanged(algo)
        finally:
            shutil.rmtree(temp_dir, ignore_errors=True)

    def test_sample_auto_populate_missing_datasets_does_not_crash(self):
        """Auto-pop should gracefully skip when the HDF5 file is valid but lacks the sample datasets."""
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        temp_dir = tempfile.mkdtemp()
        try:
            stripped_file = os.path.join(temp_dir, "HB2C_999.nxs.h5")
            with h5py.File(stripped_file, "w") as f:
                # valid HDF5, but missing the sample_* datasets the auto-pop reads
                f.create_dataset("/entry/instrument/name", data=[b"WAND^2"])
                f.create_dataset("/entry/wavelength", data=[b"2.5"])
            algo.setProperty("SampleFilename", stripped_file)
            self._apply_sample_settings(algo)
            self._assert_sample_defaults_unchanged(algo)
        finally:
            shutil.rmtree(temp_dir, ignore_errors=True)

    def test_sample_auto_populate_from_run_numbers_corrupted_file_does_not_crash(self):
        """Run-number-driven auto-pop should gracefully skip when the resolved path is a corrupted file."""
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        temp_dir = tempfile.mkdtemp()
        try:
            corrupt_file = os.path.join(temp_dir, "HB2C_999.nxs.h5")
            with open(corrupt_file, "wb") as f:
                f.write(b"not a valid HDF5 file - just garbage bytes")

            original_h5py_File = h5py.File

            def mock_file_func(path, mode="r"):
                return original_h5py_File(corrupt_file, mode)

            with patch("h5py.File", side_effect=mock_file_func):
                algo.setProperty("SampleIPTS", 123)
                algo.setProperty("SampleRunNumbers", [456])
                algo.setProperty("Instrument", "WAND^2")
                self._apply_sample_settings(algo)
                self._assert_sample_defaults_unchanged(algo)
        finally:
            shutil.rmtree(temp_dir, ignore_errors=True)


class OutputWorkspaceNameTests(unittest.TestCase):
    """The default OutputWorkspace name is built from the sample IPTS and run numbers, and the
    default name of the saved files follows from it."""

    def _auto_populated_name(self, **properties):
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()
        for name, value in properties.items():
            algo.setProperty(name, value)
        prop = algo.getProperty("OutputWorkspace")
        settings = prop.settings if isinstance(prop.settings, list) else [prop.settings]
        for setting in settings:
            if hasattr(setting, "_applyChanges"):
                setting._applyChanges(algo, "OutputWorkspace")
        return algo.getPropertyValue("OutputWorkspace")

    def test_single_run(self):
        self.assertEqual(self._auto_populated_name(SampleIPTS=1234, SampleRunNumbers=[456]), "IPTS1234_Run456")

    def test_continuous_range_of_runs(self):
        self.assertEqual(self._auto_populated_name(SampleIPTS=1234, SampleRunNumbers=[5, 6, 7]), "IPTS1234_Run5-7")

    def test_several_continuous_ranges_of_runs(self):
        self.assertEqual(self._auto_populated_name(SampleIPTS=1234, SampleRunNumbers=[5, 6, 7, 9, 10]), "IPTS1234_Run5-7_9-10")

    def test_discontinuous_runs(self):
        self.assertEqual(self._auto_populated_name(SampleIPTS=1234, SampleRunNumbers=[5, 7, 9]), "IPTS1234_Run5_7_9")

    def test_runs_are_sorted_and_deduplicated(self):
        self.assertEqual(self._auto_populated_name(SampleIPTS=1234, SampleRunNumbers=[10, 6, 5, 6]), "IPTS1234_Run5-6_10")

    def test_name_entered_by_the_user_is_not_overwritten(self):
        name = self._auto_populated_name(OutputWorkspace="my_workspace", SampleIPTS=1234, SampleRunNumbers=[456])
        self.assertEqual(name, "my_workspace")

    def test_not_populated_without_ipts_and_run_numbers(self):
        algo = _create_algo()
        self.assertEqual(algo._defaultOutputWorkspaceName(), "")

    def test_not_populated_without_ipts_or_instrument(self):
        # without the instrument the IPTS cannot be looked up from the run numbers
        algo = _create_algo(SampleRunNumbers=[456])
        self.assertEqual(algo._defaultOutputWorkspaceName(), "")

    def test_ipts_looked_up_from_run_numbers(self):
        algo = _create_algo(Instrument="WAND^2", SampleRunNumbers=[5, 6, 7])
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = _findRunsInIPTS(1234)
            self.assertEqual(algo._defaultOutputWorkspaceName(), "IPTS1234_Run5-7")

    def test_not_populated_when_ipts_lookup_fails(self):
        algo = _create_algo(Instrument="WAND^2", SampleRunNumbers=[456])
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = RuntimeError("not found")
            self.assertEqual(algo._defaultOutputWorkspaceName(), "")

    def test_ipts_and_runs_taken_from_filenames(self):
        # files in the standard HFIR layout carry the IPTS and run numbers in their paths
        algo = _create_algo()
        files = [f"/HFIR/HB2C/IPTS-1234/nexus/HB2C_{run}.nxs.h5" for run in (5, 6, 8)]
        self.assertEqual(algo._iptsAndRunNumbersFromFilenames(files), (1234, [5, 6, 8]))

    def test_midas_filenames(self):
        algo = _create_algo()
        self.assertEqual(algo._iptsAndRunNumbersFromFilenames(["/HFIR/HB2A/IPTS-99/nexus/HB2A_7.nxs.h5"]), (99, [7]))

    def test_filenames_outside_the_standard_layout_are_ignored(self):
        algo = _create_algo()
        self.assertEqual(algo._iptsAndRunNumbersFromFilenames(["/home/user/my_data.nxs.h5"]), (None, []))
        self.assertEqual(algo._iptsAndRunNumbersFromFilenames(["/HFIR/HB2C/IPTS-1234/shared/reduced.nxs.h5"]), (None, []))

    def test_filenames_from_different_ipts_are_ignored(self):
        algo = _create_algo()
        files = ["/HFIR/HB2C/IPTS-1234/nexus/HB2C_5.nxs.h5", "/HFIR/HB2C/IPTS-5678/nexus/HB2C_6.nxs.h5"]
        self.assertEqual(algo._iptsAndRunNumbersFromFilenames(files), (None, []))


class RunFileLookupTests(unittest.TestCase):
    """Run files are built from the IPTS when it is given, and looked up from the run numbers otherwise."""

    def test_files_built_from_ipts(self):
        algo = _create_algo(Instrument="MIDAS", SampleIPTS=99, SampleRunNumbers=[7, 8])
        with _patchFileFinder() as finder:
            files = algo._runFiles("Sample")
            finder.findRuns.assert_not_called()
        self.assertEqual(files, ["/HFIR/HB2A/IPTS-99/nexus/HB2A_7.nxs.h5", "/HFIR/HB2A/IPTS-99/nexus/HB2A_8.nxs.h5"])

    def test_files_looked_up_without_ipts(self):
        algo = _create_algo(Instrument="WAND^2", VanadiumRunNumbers=[5, 6])
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = _findRunsInIPTS(1234)
            files = algo._runFiles("Vanadium")
            finder.findRuns.assert_called_once_with("HB2C_5,HB2C_6", [".nxs.h5"], True)
        self.assertEqual(files, ["/HFIR/HB2C/IPTS-1234/nexus/HB2C_5.nxs.h5", "/HFIR/HB2C/IPTS-1234/nexus/HB2C_6.nxs.h5"])

    def test_lookup_failure_raises(self):
        algo = _create_algo(Instrument="WAND^2", SampleRunNumbers=[456])
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = RuntimeError("not found")
            with self.assertRaisesRegex(RuntimeError, "not found"):
                algo._runFiles("Sample")

    def test_lookup_is_cached(self):
        # the dialog validates on every property change, so repeated lookups must not search the archive again
        algo = _create_algo(Instrument="WAND^2", SampleRunNumbers=[5, 6])
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = _findRunsInIPTS(1234)
            first = algo._runFiles("Sample")
            second = algo._runFiles("Sample")
            finder.findRuns.assert_called_once()
        self.assertEqual(first, second)

    def test_lookup_failure_is_not_cached(self):
        algo = _create_algo(Instrument="WAND^2", SampleRunNumbers=[456])
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = [RuntimeError("not found"), ["/HFIR/HB2C/IPTS-1234/nexus/HB2C_456.nxs.h5"]]
            with self.assertRaises(RuntimeError):
                algo._runFiles("Sample")
            self.assertEqual(algo._runFiles("Sample"), ["/HFIR/HB2C/IPTS-1234/nexus/HB2C_456.nxs.h5"])

    def test_no_files_without_run_numbers(self):
        algo = _create_algo(Instrument="WAND^2")
        self.assertEqual(algo._runFiles("SampleBackground"), [])

    def test_lookup_failure_reported_by_validate_inputs(self):
        # the dialog only runs PyExec once validateInputs passes, so a missing run must be reported there
        for field in ("Sample", "Vanadium", "VanadiumBackground", "SampleBackground"):
            with self.subTest(field=field):
                algo = _create_algo(Instrument="WAND^2", Wavelength=1.5, VanadiumDiameter=0.5, **{f"{field}RunNumbers": [456]})
                with _patchFileFinder() as finder:
                    finder.findRuns.side_effect = RuntimeError("not found")
                    issues = algo.validateInputs()
                self.assertIn(f"{field}RunNumbers", issues)
                self.assertIn("not found", issues[f"{field}RunNumbers"])

    def test_found_runs_not_reported_by_validate_inputs(self):
        algo = _create_algo(Instrument="WAND^2", Wavelength=1.5, VanadiumDiameter=0.5, SampleRunNumbers=[456])
        with _patchFileFinder() as finder:
            finder.findRuns.side_effect = _findRunsInIPTS(1234)
            issues = algo.validateInputs()
        self.assertNotIn("SampleRunNumbers", issues)


class MetadataConsistencyTests(unittest.TestCase):
    def test_metadata_consistency_single_file(self):
        """Test that single file does not trigger metadata check"""
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")

        # Single file should not check metadata consistency
        algo.setProperty("SampleFilename", existing_file)
        algo.setProperty("Instrument", "WAND^2")
        algo.setProperty("XMin", 1.0)
        algo.setProperty("XMax", 10.0)
        algo.setProperty("Wavelength", 2.5)
        algo.setProperty("VanadiumDiameter", 0.5)

        # Patch the Logger class's warning method
        with patch.object(Logger, "warning") as mock_warning:
            algo.validateInputs()

            # Verify that warning was called once
            self.assertEqual(mock_warning.call_count, 0)

    def test_metadata_consistency_with_multiple_run_numbers(self):
        """Test that metadata consistency check is invoked for multiple run numbers"""
        algo = AlgorithmManager.create("HFIRPowderReduction")
        algo.initialize()

        # When multiple run numbers are provided, the validation should attempt to check metadata
        # We won't test actual file differences here since that requires complex mocking,
        # but we verify the check is in place by ensuring no crashes with valid setup
        algo.setProperty("SampleIPTS", 123)
        algo.setProperty("SampleRunNumbers", [456])  # Single run - no metadata check
        algo.setProperty("Instrument", "WAND^2")
        algo.setProperty("XMin", 1.0)
        algo.setProperty("XMax", 10.0)
        algo.setProperty("Wavelength", 2.5)
        algo.setProperty("VanadiumDiameter", 0.5)

        # Patch the Logger class's warning method
        with patch.object(Logger, "warning") as mock_warning:
            algo.validateInputs()

            # Verify that warning was called once
            self.assertEqual(mock_warning.call_count, 0)

    def test_metadata_consistency_detects_mismatched_wavelength(self):
        """Test that mismatched wavelength is detected between multiple files"""
        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")

        # Create a temporary modified file with different wavelength
        temp_dir = tempfile.mkdtemp()
        try:
            modified_file = os.path.join(temp_dir, "HB2C_457.nxs.h5")
            shutil.copy(existing_file, modified_file)

            # Modify the wavelength in the copied file
            with h5py.File(modified_file, "a") as f:
                if "/entry/wavelength" in f:
                    del f["/entry/wavelength"]
                    f["/entry/wavelength"] = np.array([b"3.5"])  # Different from original 2.5

            # Now test with both files
            algo = AlgorithmManager.create("HFIRPowderReduction")
            algo.initialize()

            # Use a comma-separated string for multiple files
            algo.setProperty("SampleFilename", f"{existing_file},{modified_file}")
            algo.setProperty("Instrument", "WAND^2")
            algo.setProperty("XMin", 1.0)
            algo.setProperty("XMax", 10.0)
            algo.setProperty("Wavelength", 2.5)
            algo.setProperty("VanadiumDiameter", 0.5)

            # Patch the Logger class's warning method
            with patch.object(Logger, "warning") as mock_warning:
                algo.validateInputs()

                # Verify that warning was called once
                self.assertEqual(mock_warning.call_count, 1)

        finally:
            # Clean up temporary directory
            shutil.rmtree(temp_dir, ignore_errors=True)

    def test_metadata_consistency_detects_mismatched_sample_diameter(self):
        """Test that mismatched sample diameter is detected between multiple files"""
        existing_file = os.path.join(os.getcwd(), "../../ExternalData/Testing/Data/UnitTest/HB2C_456.nxs.h5")

        temp_dir = tempfile.mkdtemp()
        try:
            modified_file = os.path.join(temp_dir, "HB2C_457.nxs.h5")
            shutil.copy(existing_file, modified_file)

            with h5py.File(modified_file, "a") as f:
                if "/entry/sample_diameter" in f:
                    del f["/entry/sample_diameter"]
                    f["/entry/sample_diameter"] = np.array([b"1.2"])  # Different from original 0.8

            algo = AlgorithmManager.create("HFIRPowderReduction")
            algo.initialize()

            algo.setProperty("SampleFilename", f"{existing_file},{modified_file}")
            algo.setProperty("Instrument", "WAND^2")
            algo.setProperty("XMin", 1.0)
            algo.setProperty("XMax", 10.0)
            algo.setProperty("Wavelength", 2.5)
            algo.setProperty("VanadiumDiameter", 0.5)

            with patch.object(Logger, "warning") as mock_warning:
                algo.validateInputs()

                self.assertEqual(mock_warning.call_count, 1)

        finally:
            shutil.rmtree(temp_dir, ignore_errors=True)


class BinningGridTests(unittest.TestCase):
    """The bins are laid out on a grid of XBinWidth anchored at XMin, or at zero when XMin
    is not given, and only the bins holding data are kept."""

    BIN_WIDTH = 0.1

    def setUp(self):
        # data covering 6.07 to 69.99, so that the ends do not sit on a bin boundary
        x = np.arange(6.07, 70.0, 0.01)
        CreateWorkspace(DataX=x, DataY=np.ones_like(x), NSpec=1, OutputWorkspace="__grid_data")

    def tearDown(self):
        mtd.remove("__grid_data")

    def _centres(self, **kwargs):
        algo = _create_algo(XBinWidth=self.BIN_WIDTH, **kwargs)
        x_min, x_max, num_bins = algo._locate_global_xlimit(["__grid_data"])
        self.assertAlmostEqual((x_max - x_min) / num_bins, self.BIN_WIDTH)
        return x_min + self.BIN_WIDTH / 2.0, x_max - self.BIN_WIDTH / 2.0, num_bins

    def test_no_limits_given(self):
        # case A: the grid is anchored at zero and trimmed to the data
        first, last, num_bins = self._centres()
        self.assertAlmostEqual(first, 6.05)
        self.assertAlmostEqual(last, 69.95)
        self.assertEqual(num_bins, 640)

    def test_both_limits_given(self):
        # case B: the grid is anchored at XMin and stops before XMax
        first, last, num_bins = self._centres(XMin=6.0, XMax=40.0)
        self.assertAlmostEqual(first, 6.05)
        self.assertAlmostEqual(last, 39.95)
        self.assertEqual(num_bins, 340)

    def test_xmax_only(self):
        # case C: the grid is anchored at zero and stops before XMax
        first, last, num_bins = self._centres(XMax=40.0)
        self.assertAlmostEqual(first, 6.05)
        self.assertAlmostEqual(last, 39.95)
        self.assertEqual(num_bins, 340)

    def test_xmin_only(self):
        # case D: the grid is anchored at XMin and trimmed to the data
        first, last, _ = self._centres(XMin=6.1)
        self.assertAlmostEqual(first, 6.15)
        self.assertAlmostEqual(last, 69.95)

    def test_xmin_outside_the_data_keeps_the_grid(self):
        # XMin below the start of the data anchors the grid without shifting it onto the data
        for x_min in (6.0, 5.0, 0.0):
            first, _, _ = self._centres(XMin=x_min)
            self.assertAlmostEqual(first, 6.05)

    def test_xmin_inside_the_data_trims_the_data(self):
        first, last, _ = self._centres(XMin=10.0)
        self.assertAlmostEqual(first, 10.05)
        self.assertAlmostEqual(last, 69.95)

    def test_last_bin_does_not_pass_xmax(self):
        # 6.0 + 213 * 0.3 = 69.9, the next bin would end at 70.2 which is past XMax
        algo = _create_algo(XBinWidth=0.3, XMin=0.0, XMax=70.0)
        x_min, x_max, num_bins = algo._locate_global_xlimit(["__grid_data"])
        self.assertAlmostEqual(x_min, 6.0)
        self.assertAlmostEqual(x_max, 69.9)
        self.assertEqual(num_bins, 213)

    def test_data_starting_on_a_bin_boundary_gains_no_empty_bin(self):
        # 6.1 / 0.1 is 60.99999999999999, so without a tolerance the first boundary would
        # round down and put an empty bin in front of the data
        x = np.arange(6.1, 70.0, 0.01)
        CreateWorkspace(DataX=x, DataY=np.ones_like(x), NSpec=1, OutputWorkspace="__grid_edge_data")
        try:
            algo = _create_algo(XBinWidth=self.BIN_WIDTH)
            x_min, _, _ = algo._locate_global_xlimit(["__grid_edge_data"])
            self.assertAlmostEqual(x_min, 6.1)
        finally:
            mtd.remove("__grid_edge_data")

    def test_data_ending_on_a_bin_boundary_gains_no_empty_bin(self):
        # 69.9 / 0.3 is 233.00000000000003, so without a tolerance the last boundary would
        # round up and put an empty bin after the data
        x = np.append(np.arange(6.07, 69.9, 0.01), 69.9)
        CreateWorkspace(DataX=x, DataY=np.ones_like(x), NSpec=1, OutputWorkspace="__grid_edge_data")
        try:
            algo = _create_algo(XBinWidth=0.3)
            x_min, x_max, num_bins = algo._locate_global_xlimit(["__grid_edge_data"])
            self.assertAlmostEqual(x_min, 6.0)
            self.assertAlmostEqual(x_max, 69.9)
            self.assertEqual(num_bins, 213)
        finally:
            mtd.remove("__grid_edge_data")

    def test_range_outside_the_data_raises(self):
        algo = _create_algo(XBinWidth=self.BIN_WIDTH, XMin=100.0, XMax=200.0)
        with self.assertRaises(RuntimeError) as cm:
            algo._locate_global_xlimit(["__grid_data"])
        self.assertIn("does not overlap the data", str(cm.exception))

    def test_bin_width_larger_than_the_range_raises(self):
        algo = _create_algo(XBinWidth=10.0, XMin=6.0, XMax=12.0)
        with self.assertRaises(RuntimeError) as cm:
            algo._locate_global_xlimit(["__grid_data"])
        self.assertIn("too large to fit a bin", str(cm.exception))


class VanadiumAbsorptionCorrectionTests(unittest.TestCase):
    """Tests for the vanadium absorption correction via CylinderAbsorptionCW."""

    def _create_vanadium_workspace(self, name, counts=100.0, monitor=200.0, duration=20.0):
        """Create a simple workspace with 4 spectra at known 2theta angles."""
        ws = CreateSampleWorkspace(NumBanks=4, BankPixelWidth=1, BinWidth=20000, OutputWorkspace=name)
        EditInstrumentGeometry(
            ws,
            PrimaryFlightPath=5.0,
            SpectrumIDs=[1, 2, 3, 4],
            L2=[2.0, 2.0, 2.0, 2.0],
            Polar=[45.0, 90.0, 135.0, 90.0],
            Azimuthal=[0.0, 0.0, 0.0, 0.0],
            DetectorIDs=[1, 2, 3, 4],
            InstrumentName="TestInstrument",
        )
        for i in range(ws.getNumberHistograms()):
            ws.setSharedY(i, [counts])
            ws.setSharedE(i, [np.sqrt(counts)])
        AddSampleLog(ws, LogName="gd_prtn_chrg", LogType="Number", NumberType="Double", LogText=str(monitor))
        AddSampleLog(ws, LogName="duration", LogType="Number", NumberType="Double", LogText=str(duration))
        return ws

    def tearDown(self):
        # Clean up any workspaces left in the ADS
        for name in list(mtd.getObjectNames()):
            if mtd.doesExist(name):
                mtd.remove(name)

    def test_no_correction_when_vanadium_ws_is_none(self):
        """When vanadium_ws is None, the method should be a no-op."""
        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=0.5, VanadiumHeight=3.0)
        algo.vanadium_ws = None
        algo.vanadium_background_ws = None

        # Should not raise
        algo._apply_vanadium_absorption_correction()

        # vanadium_ws remains None
        self.assertIsNone(algo.vanadium_ws)

    def test_no_absorption_when_diameter_zero(self):
        """When VanadiumDiameter=0, Δ=0 and A=1 so Vcorr = V - VB."""
        self._create_vanadium_workspace("van_ws", counts=100.0, monitor=200.0)
        self._create_vanadium_workspace("van_bg_ws", counts=20.0, monitor=100.0)

        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=0.0, VanadiumHeight=3.0, NormaliseBy="Monitor")
        algo.vanadium_ws = "van_ws"
        algo.vanadium_background_ws = "van_bg_ws"

        algo._apply_vanadium_absorption_correction()

        # V_scale/VB_scale = 200/100 = 2.0, so VB is scaled by 2: VB_scaled = 20*2 = 40
        # Vcorr = 100 - 40 = 60
        ws = mtd["van_ws"]
        for i in range(ws.getNumberHistograms()):
            self.assertAlmostEqual(ws.y(i)[0], 60.0, places=5)

        # Background should be marked as processed
        self.assertIsNone(algo.vanadium_background_ws)

    def test_no_absorption_no_background_when_diameter_zero(self):
        """When VanadiumDiameter=0 and no background, Vcorr = V (unchanged)."""
        self._create_vanadium_workspace("van_ws", counts=100.0, monitor=200.0)

        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=0.0, VanadiumHeight=3.0, NormaliseBy="Monitor")
        algo.vanadium_ws = "van_ws"
        algo.vanadium_background_ws = None

        algo._apply_vanadium_absorption_correction()

        ws = mtd["van_ws"]
        for i in range(ws.getNumberHistograms()):
            self.assertAlmostEqual(ws.y(i)[0], 100.0, places=5)

    def test_absorption_correction_applied_with_nonzero_diameter(self):
        """When VanadiumDiameter > 0, absorption correction should modify data."""
        self._create_vanadium_workspace("van_ws", counts=100.0, monitor=200.0)

        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=1.0, VanadiumHeight=3.0, NormaliseBy="Monitor")
        algo.vanadium_ws = "van_ws"
        algo.vanadium_background_ws = None

        algo._apply_vanadium_absorption_correction()

        ws = mtd["van_ws"]
        # After correction, values should be V * (1 - Δ) / A
        # Since A < 1 for absorption, corrected values should be > original values
        for i in range(ws.getNumberHistograms()):
            self.assertGreater(ws.y(i)[0], 100.0)
            # Errors should also be scaled
            self.assertGreater(ws.e(i)[0], np.sqrt(100.0))

    def test_absorption_correction_with_background(self):
        """Verify Vcorr = (V - VB) * (1 - Δ) / A when both are given."""
        self._create_vanadium_workspace("van_ws", counts=100.0, monitor=200.0)
        self._create_vanadium_workspace("van_bg_ws", counts=20.0, monitor=200.0)

        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=1.0, VanadiumHeight=3.0, NormaliseBy="Monitor")
        algo.vanadium_ws = "van_ws"
        algo.vanadium_background_ws = "van_bg_ws"

        algo._apply_vanadium_absorption_correction()

        # After BG subtraction (same monitor so scale=1): V - VB = 100 - 20 = 80
        # Then (80) * (1-Δ)/A should give values > 80 since A < 1
        ws = mtd["van_ws"]
        for i in range(ws.getNumberHistograms()):
            self.assertGreater(ws.y(i)[0], 80.0)

        self.assertIsNone(algo.vanadium_background_ws)

    def test_absorption_correction_per_spectrum_varies(self):
        """Verify that per-spectrum absorption correction values differ for different 2theta."""
        self._create_vanadium_workspace("van_ws", counts=100.0, monitor=200.0)

        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=1.0, VanadiumHeight=3.0, NormaliseBy="None")
        algo.vanadium_ws = "van_ws"
        algo.vanadium_background_ws = None

        algo._apply_vanadium_absorption_correction()

        ws = mtd["van_ws"]
        # Spectra at 45° and 135° should have different correction than 90°
        val_45 = ws.y(0)[0]
        val_90 = ws.y(1)[0]
        val_90_2 = ws.y(3)[0]

        # 90° spectra should give the same result
        self.assertAlmostEqual(val_90, val_90_2, places=5)
        # Different angles should give different corrections
        self.assertNotAlmostEqual(val_45, val_90, places=2)

    def test_vanadium_height_property_default(self):
        """Test that VanadiumHeight property defaults to 3.0 cm."""
        algo = _create_algo(Instrument="WAND^2")
        height = algo.getProperty("VanadiumHeight").value
        self.assertEqual(height, 3.0)

    def test_vanadium_height_property_custom(self):
        """Test that VanadiumHeight property can be set to a custom value."""
        algo = _create_algo(Instrument="WAND^2", VanadiumHeight=5.0)
        height = algo.getProperty("VanadiumHeight").value
        self.assertEqual(height, 5.0)

    def test_normalise_by_time_scaling(self):
        """When NormaliseBy=Time, background should be scaled by duration ratio."""
        self._create_vanadium_workspace("van_ws", counts=100.0, duration=20.0)
        self._create_vanadium_workspace("van_bg_ws", counts=50.0, duration=10.0)

        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=0.0, VanadiumHeight=3.0, NormaliseBy="Time")
        algo.vanadium_ws = "van_ws"
        algo.vanadium_background_ws = "van_bg_ws"

        algo._apply_vanadium_absorption_correction()

        # V_scale/VB_scale = 20/10 = 2.0, so VB_scaled = 50*2 = 100
        # Vcorr = 100 - 100 = 0
        ws = mtd["van_ws"]
        for i in range(ws.getNumberHistograms()):
            self.assertAlmostEqual(ws.y(i)[0], 0.0, places=5)

    def test_normalise_by_none_no_scaling(self):
        """When NormaliseBy=None, background scale factor is 1 (no scaling)."""
        self._create_vanadium_workspace("van_ws", counts=100.0, monitor=200.0, duration=20.0)
        self._create_vanadium_workspace("van_bg_ws", counts=30.0, monitor=100.0, duration=10.0)

        algo = _create_algo(Instrument="WAND^2", Wavelength=1.7982, VanadiumDiameter=0.0, VanadiumHeight=3.0, NormaliseBy="None")
        algo.vanadium_ws = "van_ws"
        algo.vanadium_background_ws = "van_bg_ws"

        algo._apply_vanadium_absorption_correction()

        # With NormaliseBy=None, scale factor = 1/1 = 1, so VB not scaled
        # Vcorr = 100 - 30 = 70
        ws = mtd["van_ws"]
        for i in range(ws.getNumberHistograms()):
            self.assertAlmostEqual(ws.y(i)[0], 70.0, places=5)


class SampleAbsorptionCorrectionTests(unittest.TestCase):
    """Tests for sample absorption correction via CylinderAbsorptionCW."""

    def _create_workspace(self, name, counts=100.0, monitor=200.0, duration=20.0):
        """Create a simple workspace with 4 spectra at known 2theta angles."""
        ws = CreateSampleWorkspace(NumBanks=4, BankPixelWidth=1, BinWidth=20000, OutputWorkspace=name)
        EditInstrumentGeometry(
            ws,
            PrimaryFlightPath=5.0,
            SpectrumIDs=[1, 2, 3, 4],
            L2=[2.0, 2.0, 2.0, 2.0],
            Polar=[45.0, 90.0, 135.0, 90.0],
            Azimuthal=[0.0, 0.0, 0.0, 0.0],
            DetectorIDs=[1, 2, 3, 4],
            InstrumentName="TestInstrument",
        )
        for i in range(ws.getNumberHistograms()):
            ws.setSharedY(i, [counts])
            ws.setSharedE(i, [np.sqrt(counts)])
        AddSampleLog(ws, LogName="gd_prtn_chrg", LogType="Number", NumberType="Double", LogText=str(monitor))
        AddSampleLog(ws, LogName="duration", LogType="Number", NumberType="Double", LogText=str(duration))
        return ws

    def tearDown(self):
        for name in list(mtd.getObjectNames()):
            if mtd.doesExist(name):
                mtd.remove(name)

    def test_validate_absolute_units_requires_vanadium_and_height(self):
        """AbsoluteIntensityUnits=True requires VanadiumDiameter>0, VanadiumHeight>0, SampleHeight>0."""
        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=0.0,
            VanadiumHeight=3.0,
            DoAttenuationCorrection=True,
            AbsoluteIntensityUnits=True,
            SampleChemicalFormula="Fe2 O3",
            SampleCrystalDensity=5.24,
            SampleDiameter=0.8,
            SampleHeight=0.0,
        )
        issues = algo.validateInputs()
        self.assertIn("VanadiumDiameter", issues)
        self.assertIn("SampleHeight", issues)

    def test_validate_do_attenuation_requires_fields(self):
        """DoAttenuationCorrection=True requires formula, density, diameter."""
        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=0.5,
            DoAttenuationCorrection=True,
        )
        issues = algo.validateInputs()
        self.assertIn("SampleChemicalFormula", issues)
        self.assertIn("SampleCrystalDensity", issues)
        self.assertIn("SampleDiameter", issues)

    def test_no_validation_errors_when_attenuation_off(self):
        """When DoAttenuationCorrection=False, sample fields are not validated."""
        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=0.5,
        )
        issues = algo.validateInputs()
        self.assertNotIn("SampleChemicalFormula", issues)
        self.assertNotIn("SampleCrystalDensity", issues)
        self.assertNotIn("SampleDiameter", issues)

    def test_sample_absorption_correction_applied(self):
        """When DoAttenuationCorrection=True, sample absorption is applied."""
        self._create_workspace("sample_ws", counts=100.0, monitor=200.0)

        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=0.5,
            VanadiumHeight=3.0,
            DoAttenuationCorrection=True,
            SampleChemicalFormula="Fe2 O3",
            SampleCrystalDensity=5.24,
            SamplePackingFraction=0.5,
            SampleDiameter=0.8,
            SampleHeight=3.0,
            NormaliseBy="Monitor",
        )
        algo.vanadium_ws = None
        algo.vanadium_background_ws = None
        algo.sample_background_ws = None

        algo._apply_sample_corrections_pre_conversion(["sample_ws"])

        ws = mtd["sample_ws"]
        # After absorption correction (dividing by A < 1), values should increase
        for i in range(ws.getNumberHistograms()):
            self.assertGreater(ws.y(i)[0], 100.0)

    def test_sample_correction_with_background_subtraction(self):
        """Background is subtracted (with fB and normalization) before absorption."""
        self._create_workspace("sample_ws", counts=100.0, monitor=200.0)
        self._create_workspace("sample_bg", counts=20.0, monitor=100.0)

        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=0.5,
            VanadiumHeight=3.0,
            DoAttenuationCorrection=True,
            SampleChemicalFormula="Fe2 O3",
            SampleCrystalDensity=5.24,
            SamplePackingFraction=0.5,
            SampleDiameter=0.8,
            SampleHeight=3.0,
            SampleBackgroundScaleFactor=1.0,
            NormaliseBy="Monitor",
        )
        algo.vanadium_ws = None
        algo.vanadium_background_ws = None
        algo.sample_background_ws = "sample_bg"

        algo._apply_sample_corrections_pre_conversion(["sample_ws"])

        # BG scaled by fB * (S_monitor/BG_monitor) = 1.0 * (200/100) = 2.0
        # BG_scaled = 20 * 2 = 40
        # S - BG_scaled = 100 - 40 = 60
        # Then divided by A (< 1) and multiplied by (1-Δ), so result > 60
        ws = mtd["sample_ws"]
        for i in range(ws.getNumberHistograms()):
            self.assertGreater(ws.y(i)[0], 60.0)

        # Sample background should be marked as processed
        self.assertIsNone(algo.sample_background_ws)

    def test_sample_background_scale_factor(self):
        """SampleBackgroundScaleFactor (fB) scales the background before subtraction."""
        self._create_workspace("sample_ws", counts=100.0, monitor=200.0)
        self._create_workspace("sample_bg", counts=20.0, monitor=200.0)

        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=0.5,
            VanadiumHeight=3.0,
            DoAttenuationCorrection=True,
            SampleChemicalFormula="Fe2 O3",
            SampleCrystalDensity=5.24,
            SamplePackingFraction=0.5,
            SampleDiameter=0.8,
            SampleHeight=3.0,
            SampleBackgroundScaleFactor=0.5,
            NormaliseBy="Monitor",
        )
        algo.vanadium_ws = None
        algo.vanadium_background_ws = None
        algo.sample_background_ws = "sample_bg"

        algo._apply_sample_corrections_pre_conversion(["sample_ws"])

        # BG scaled by fB * (S_monitor/BG_monitor) = 0.5 * (200/200) = 0.5
        # BG_scaled = 20 * 0.5 = 10
        # S - BG_scaled = 100 - 10 = 90
        # Then corrected (> 90 because A < 1)
        ws = mtd["sample_ws"]
        for i in range(ws.getNumberHistograms()):
            self.assertGreater(ws.y(i)[0], 90.0)

    def test_sample_correction_per_spectrum_varies(self):
        """Per-spectrum absorption values differ for different 2theta angles."""
        self._create_workspace("sample_ws", counts=100.0, monitor=200.0)

        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=0.5,
            VanadiumHeight=3.0,
            DoAttenuationCorrection=True,
            SampleChemicalFormula="Fe2 O3",
            SampleCrystalDensity=5.24,
            SamplePackingFraction=0.5,
            SampleDiameter=0.8,
            SampleHeight=3.0,
            NormaliseBy="None",
        )
        algo.vanadium_ws = None
        algo.vanadium_background_ws = None
        algo.sample_background_ws = None

        algo._apply_sample_corrections_pre_conversion(["sample_ws"])

        ws = mtd["sample_ws"]
        val_45 = ws.y(0)[0]
        val_90 = ws.y(1)[0]
        val_90_2 = ws.y(3)[0]

        # Same angle should give same correction
        self.assertAlmostEqual(val_90, val_90_2, places=5)
        # Different angles should give different corrections
        self.assertNotAlmostEqual(val_45, val_90, places=2)

    def test_default_property_values(self):
        """Test that new properties have correct defaults."""
        algo = _create_algo(Instrument="WAND^2")
        self.assertFalse(algo.getProperty("DoAttenuationCorrection").value)
        self.assertFalse(algo.getProperty("AbsoluteIntensityUnits").value)
        self.assertEqual(algo.getProperty("SamplePackingFraction").value, 0.5)
        self.assertEqual(algo.getProperty("SampleHeight").value, 0.0)
        self.assertEqual(algo.getProperty("SampleBackgroundScaleFactor").value, 1.0)

    def test_compute_fnorm(self):
        """Test that fnorm computation returns a positive value."""
        algo = _create_algo(
            Instrument="WAND^2",
            Wavelength=1.7982,
            VanadiumDiameter=1.0,
            VanadiumHeight=3.0,
            DoAttenuationCorrection=True,
            AbsoluteIntensityUnits=True,
            SampleChemicalFormula="Fe2 O3",
            SampleCrystalDensity=5.24,
            SamplePackingFraction=0.5,
            SampleDiameter=0.8,
            SampleHeight=3.0,
        )
        fnorm = algo._compute_fnorm()
        self.assertGreater(fnorm, 0)
        # fnorm should be in mb/sr/f.u. range (typically order of magnitude ~1-1000)
        self.assertLess(fnorm, 10000)


# A minimal but valid instrument definition file with a distinctive name. When applied via the
# IDFFilename property, the loaded workspace's instrument name becomes this file's basename.
_CUSTOM_IDF = """<?xml version='1.0' encoding='UTF-8'?>
<instrument name="CUSTOM_IDF" valid-from="1900-01-31 23:59:59" valid-to="2100-01-31 23:59:59" last-modified="2020-01-01 00:00:00">
  <defaults>
    <length unit="metre"/>
    <angle unit="degree"/>
    <reference-frame>
      <along-beam axis="z"/>
      <pointing-up axis="y"/>
      <handedness val="right"/>
    </reference-frame>
  </defaults>
  <component type="moderator"><location z="-5.0"/></component>
  <type is="Source" name="moderator"/>
  <component type="sample-position"><location y="0.0" x="0.0" z="0.0"/></component>
  <type is="SamplePos" name="sample-position"/>
  <component type="detector-bank" idlist="dets"><location/></component>
  <type name="detector-bank">
    <component type="pixel"><location y="0.0" x="0.707" z="0.707"/></component>
  </type>
  <type is="detector" name="pixel">
    <cylinder id="cyl-approx">
      <centre-of-bottom-base p="0.0" r="0.0" t="0.0"/>
      <axis y="1.0" x="0.0" z="0.0"/>
      <radius val="0.0127"/>
      <height val="0.1"/>
    </cylinder>
    <algebra val="cyl-approx"/>
  </type>
  <idlist idname="dets"><id start="1" end="1"/></idlist>
</instrument>
"""


class IDFOverrideTests(unittest.TestCase):
    """Tests for the optional IDFFilename property that overrides the instrument geometry.

    When IDFFilename is supplied, the loaders overlay it with LoadInstrument, which sets the
    workspace's instrument name to the IDF file's basename. Each test verifies the override by
    checking the loaded workspace has the custom instrument rather than the default WAND/MIDAS one.
    """

    def setUp(self):
        self._test_dir = tempfile.mkdtemp()
        self._idf = os.path.join(self._test_dir, "My_Custom_IDF.xml")
        with open(self._idf, "w") as f:
            f.write(_CUSTOM_IDF)

    def tearDown(self):
        shutil.rmtree(self._test_dir, ignore_errors=True)
        for name in list(mtd.getObjectNames()):
            if mtd.doesExist(name):
                mtd.remove(name)

    def test_midas_uses_custom_idf(self):
        # Save a small workspace as the MIDAS sample file. _loadMIDASData falls back to the
        # generic loader for this (non-event) file, which then applies the custom IDF.
        CreateSampleWorkspace(NumBanks=1, BankPixelWidth=4, BinWidth=20000, OutputWorkspace="_midas_sample")
        midas_file = os.path.join(self._test_dir, "midas_sample.nxs")
        SaveNexusESS(mtd["_midas_sample"], Filename=midas_file)

        algo = _create_algo(Instrument="MIDAS", Wavelength=2.5, IDFFilename=self._idf)
        algo._loadMIDASData(midas_file, "test_midas_custom_idf")
        instrument_name = mtd["test_midas_custom_idf"].getInstrumentName()
        self.assertEqual(instrument_name, os.path.basename(self._idf))


class MIDASMaskTests(unittest.TestCase):
    """Tests for the standard MIDAS mask applied by _loadMIDASData when ApplyMask is True."""

    @classmethod
    def setUpClass(cls):
        cls._test_dir = tempfile.mkdtemp()
        LoadEmptyInstrument(InstrumentName="MIDAS", OutputWorkspace="_midas_empty")
        cls._midas_file = os.path.join(cls._test_dir, "midas_sample.nxs")
        SaveNexusProcessed(mtd["_midas_empty"], Filename=cls._midas_file)
        mtd.remove("_midas_empty")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls._test_dir, ignore_errors=True)

    def tearDown(self):
        for name in list(mtd.getObjectNames()):
            if mtd.doesExist(name):
                mtd.remove(name)

    @staticmethod
    def _masked_detector_ids(ws):
        detector_info = ws.detectorInfo()
        ids = detector_info.detectorIDs()
        return {int(ids[i]) for i in range(len(ids)) if detector_info.isMasked(i) and not detector_info.isMonitor(i)}

    @staticmethod
    def _expected_mask_ids():
        # 7 banks x 16 tubes x 512 pixels; the first and last 40 pixels of each tube are masked
        expected = set()
        for tube in range(7 * 16):
            start = tube * 512
            expected.update(range(start, start + 40))
            expected.update(range(start + 472, start + 512))
        return expected

    def test_apply_mask_masks_tube_ends(self):
        algo = _create_algo(Instrument="MIDAS", Wavelength=2.5, ApplyMask=True)
        algo._loadMIDASData(self._midas_file, "test_midas_masked")
        self.assertEqual(self._masked_detector_ids(mtd["test_midas_masked"]), self._expected_mask_ids())

    def test_apply_mask_with_custom_idf(self):
        # A custom IDF renames the instrument; the mask is defined by detector ID so it still applies
        custom_idf = os.path.join(self._test_dir, "My_MIDAS_IDF.xml")
        shutil.copyfile(ExperimentInfo.getInstrumentFilename("MIDAS"), custom_idf)

        algo = _create_algo(Instrument="MIDAS", Wavelength=2.5, ApplyMask=True, IDFFilename=custom_idf)
        algo._loadMIDASData(self._midas_file, "test_midas_masked_custom_idf")
        ws = mtd["test_midas_masked_custom_idf"]
        self.assertEqual(ws.getInstrumentName(), os.path.basename(custom_idf))
        self.assertEqual(self._masked_detector_ids(ws), self._expected_mask_ids())

    def test_no_mask_when_apply_mask_false(self):
        algo = _create_algo(Instrument="MIDAS", Wavelength=2.5, ApplyMask=False)
        algo._loadMIDASData(self._midas_file, "test_midas_unmasked")
        self.assertEqual(self._masked_detector_ids(mtd["test_midas_unmasked"]), set())

    @staticmethod
    def _mask_workspace_ids(mask_ws):
        """Detector IDs flagged in a MaskWorkspace (one detector per spectrum)."""
        return {
            int(det_id)
            for i in range(mask_ws.getNumberHistograms())
            if mask_ws.y(i)[0] > 0.5
            for det_id in mask_ws.getSpectrum(i).getDetectorIDs()
        }

    def test_user_mask_without_mask_angle_keeps_midas_mask(self):
        # ExtractUnmaskedSpectra ignores the workspace's masked flags once a MaskWorkspace is given,
        # so the MIDAS mask must be combined into the mask passed on, even without MaskAngle
        user_masked_id = 100  # inside the unmasked central region of the first tube
        LoadEmptyInstrument(InstrumentName="MIDAS", OutputWorkspace="_user_mask_src")
        MaskDetectors(Workspace="_user_mask_src", DetectorList=[user_masked_id])
        ExtractMask(InputWorkspace="_user_mask_src", OutputWorkspace="_user_mask")

        algo = _create_algo(Instrument="MIDAS", Wavelength=2.5, ApplyMask=True, MaskWorkspace="_user_mask")
        algo._loadMIDASData(self._midas_file, "test_midas_user_mask")

        with patch.object(algo, "_to_spectrum_axis") as to_spectrum_axis:
            mask_workspaces = algo._extract_masks(["test_midas_user_mask"], ["test_midas_user_mask_out"])

        mask_used = to_spectrum_axis.call_args.args[2]
        self.assertEqual(mask_workspaces, [mask_used])
        mask_ws = mtd[mask_used] if isinstance(mask_used, str) else mask_used
        self.assertEqual(self._mask_workspace_ids(mask_ws), self._expected_mask_ids() | {user_masked_id})


if __name__ == "__main__":
    unittest.main()
