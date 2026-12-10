# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
"""
System tests of HFIRPowderReduction that run full reductions or load the real WAND^2 file HB2C_7000.

These are too slow to run as unit tests on every operating system, so they live here. The unit tests of the
algorithm's input handling and individual steps are in HFIRPowderReductionTest.py under PythonInterface.
"""

import os
import shutil
import tempfile

import numpy as np
import systemtesting
from mantid.api import MatrixWorkspace, WorkspaceGroup
from mantid.simpleapi import (
    AddSampleLog,
    CloneWorkspace,
    CreateSampleWorkspace,
    GroupWorkspaces,
    HFIRPowderReduction,
    Load,
    MoveInstrumentComponent,
    RotateInstrumentComponent,
    SaveNexusESS,
    mtd,
)
from plugins.algorithms.WorkflowAlgorithms.HFIRPowderReduction import HFIRPowderReduction as _HFIRPowderReduction


def _create_algo(**kwargs):
    """Helper to create and initialize an HFIRPowderReduction algorithm with properties set."""
    algo = _HFIRPowderReduction()
    algo.initialize()
    algo.temp_workspace_list = []
    for key, value in kwargs.items():
        algo.setProperty(key, value)
    return algo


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


class HFIRPowderReductionLoadWANDTest(systemtesting.MantidSystemTest):
    """Loading the real WAND^2 file HB2C_7000 through the algorithm's loaders."""

    def setUp(self):
        self._test_dir = tempfile.mkdtemp()
        self._idf = os.path.join(self._test_dir, "My_Custom_IDF.xml")
        with open(self._idf, "w") as f:
            f.write(_CUSTOM_IDF)

    def tearDown(self):
        shutil.rmtree(self._test_dir, ignore_errors=True)

    def runTest(self):
        self.test_load_wand_data()
        self.test_load_wand_workspaces()
        self.test_load_existing_wand()
        self.test_wand_uses_custom_idf()

    def test_load_wand_data(self):
        # Test that valid WAND^2 data loads without error via _load_WAND
        algo = _create_algo(SampleFilename="HB2C_7000.nxs.h5", Instrument="WAND^2")
        try:
            algo._load_WAND_Data("HB2C_7000.nxs.h5", "test_wand_load")
        except RuntimeError as e:
            self.fail(f"Valid WAND^2 data failed to load: {e}")
        finally:
            if mtd.doesExist("test_wand_load"):
                mtd.remove("test_wand_load")

    def test_load_wand_workspaces(self):
        # Test loading WAND^2 for each type of input and verify workspaces are created
        algo = _create_algo(
            SampleFilename="HB2C_7000.nxs.h5",
            VanadiumFilename="HB2C_7000.nxs.h5",
            SampleBackgroundFilename="HB2C_7000.nxs.h5",
            VanadiumBackgroundFilename="HB2C_7000.nxs.h5",
            Instrument="WAND^2",
        )
        sample_ws = algo._load_sample_data()
        self.assertTrue(len(sample_ws) > 0)
        vanadium_ws = algo._load_vanadium_data()
        self.assertIsNotNone(vanadium_ws)
        vanadium_bg_ws = algo._load_vanadium_background_data()
        self.assertIsNotNone(vanadium_bg_ws)
        sample_bg_ws = algo._load_sample_background_data()
        self.assertIsNotNone(sample_bg_ws)

    def test_load_existing_wand(self):
        # Test that _load_WAND creates a workspace in the ADS
        algo = _create_algo(Instrument="WAND^2")
        algo._load_WAND_Data("HB2C_7000.nxs.h5", "test_existing_wand")
        self.assertTrue(mtd.doesExist("test_existing_wand"))

    def test_wand_uses_custom_idf(self):
        algo = _create_algo(Instrument="WAND^2", IDFFilename=self._idf)
        algo._load_WAND_Data("HB2C_7000.nxs.h5", "test_wand_custom_idf")
        instrument_name = mtd["test_wand_custom_idf"].getInstrumentName()
        self.assertEqual(instrument_name, os.path.basename(self._idf))


class HFIRPowderReductionExecutionTest(systemtesting.MantidSystemTest):
    """Full reductions of a synthetic 100x100 pixel bank, from saved histogram and event files."""

    def setUp(self):
        self._test_dir = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self._test_dir)

    def runTest(self):
        self.test()
        self.test_event()
        self.test_save()
        self.test_save_to_directory()

    def _create_workspaces(self):
        cal = CreateSampleWorkspace(NumBanks=1, BinWidth=20000, PixelSpacing=0.1, BankPixelWidth=100)
        RotateInstrumentComponent(cal, ComponentName="bank1", X=1, Y=0.5, Z=2, Angle=35)
        MoveInstrumentComponent(cal, ComponentName="bank1", X=1, Y=1, Z=5)
        bkg = CloneWorkspace(cal)
        data = CloneWorkspace(cal)
        AddSampleLog(
            cal,
            LogName="gd_prtn_chrg",
            LogType="Number",
            NumberType="Double",
            LogText="200",
        )
        AddSampleLog(
            bkg,
            LogName="gd_prtn_chrg",
            LogType="Number",
            NumberType="Double",
            LogText="50",
        )
        AddSampleLog(
            data,
            LogName="gd_prtn_chrg",
            LogType="Number",
            NumberType="Double",
            LogText="100",
        )
        AddSampleLog(cal, LogName="duration", LogType="Number", NumberType="Double", LogText="20")
        AddSampleLog(bkg, LogName="duration", LogType="Number", NumberType="Double", LogText="5")
        AddSampleLog(
            data,
            LogName="duration",
            LogType="Number",
            NumberType="Double",
            LogText="10",
        )

        def get_cal_counts(n):
            if n < 5000:
                return 0.9
            else:
                return 1.0

        def get_bkg_counts(n):
            return 1.5 * get_cal_counts(n)

        def get_data_counts(n, twoTheta):
            tt1 = 30
            tt2 = 45
            return get_bkg_counts(n) + 10 * np.exp(-((twoTheta - tt1) ** 2) / 1) + 20 * np.exp(-((twoTheta - tt2) ** 2) / 0.2)

        spectrum_info = data.spectrumInfo()
        for i in range(cal.getNumberHistograms()):
            cal.setSharedY(i, [get_cal_counts(i) * 2.0])
            bkg.setSharedY(i, [get_bkg_counts(i) / 2.0])
            twoTheta = np.rad2deg(spectrum_info.twoTheta(i))
            data.setSharedY(i, [get_data_counts(i, twoTheta)])

        data_file_name = os.path.join(self._test_dir, "sample_workspace.nxs")
        SaveNexusESS(data, Filename=data_file_name)
        vanadium_file_name = os.path.join(self._test_dir, "vanadium_workspace.nxs")
        SaveNexusESS(cal, Filename=vanadium_file_name)
        background_file_name = os.path.join(self._test_dir, "background_workspace.nxs")
        SaveNexusESS(bkg, Filename=background_file_name)

        return data_file_name, vanadium_file_name, background_file_name

    def test(self):
        data, cal, bkg = self._create_workspaces()

        # data normalised by monitor
        pd_out = HFIRPowderReduction(
            SampleFileName=data, XUnits="2Theta", Instrument="WAND^2", XMax=180, XMin=0, Wavelength=1.6513, VanadiumDiameter=0.5
        )

        x = pd_out.extractX()
        y = pd_out.extractY()

        self.assertAlmostEqual(x.min(), 8.05)
        self.assertAlmostEqual(x.max(), 50.85)
        self.assertAlmostEqual(y.min(), 0.00766896)
        self.assertAlmostEqual(y.max(), 9.67542399)
        self.assertAlmostEqual(x[0, y.argmax()], 44.85)

        # data normalised by monitor <- duplicate input as two
        # NOTE:
        # still needs to check physics
        pd_out_multi = HFIRPowderReduction(
            SampleFileName=(f"{data},{data}"),
            XUnits="2Theta",
            Instrument="WAND^2",
            XMax=180,
            XMin=0,
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
            Sum=True,
        )

        x = pd_out_multi.extractX()
        y = pd_out_multi.extractY()

        self.assertAlmostEqual(x.min(), 8.05)
        self.assertAlmostEqual(x.max(), 50.85)
        self.assertAlmostEqual(y.min(), 0.01533792)
        self.assertAlmostEqual(y.max(), 19.35084798)
        self.assertAlmostEqual(x[0, y.argmax()], 44.85)

        # data and calibration, limited range
        pd_out2 = HFIRPowderReduction(
            SampleFileName=data,
            VanadiumFilename=cal,
            XUnits="2Theta",
            XMin=10,
            XMax=40,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        x = pd_out2.extractX()
        y = pd_out2.extractY()

        self.assertAlmostEqual(x.min(), 10.05)
        self.assertAlmostEqual(x.max(), 39.95)
        self.assertAlmostEqual(y.min(), 1.11418334)
        self.assertAlmostEqual(y.max(), 9.35101736)
        self.assertAlmostEqual(x[0, y.argmax()], 29.95)

        # data and calibration, limited range
        # NOTE:
        # still needs to check physics
        pd_out2_multi = HFIRPowderReduction(
            SampleFileName=(f"{data},{data}"),
            VanadiumFilename=cal,
            XUnits="2Theta",
            XMin=10,
            XMax=40,
            Sum=True,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        x = pd_out2_multi.extractX()
        y = pd_out2_multi.extractY()

        self.assertAlmostEqual(x.min(), 10.05)
        self.assertAlmostEqual(x.max(), 39.95)
        self.assertAlmostEqual(y.min(), 1.11418334)
        self.assertAlmostEqual(y.max(), 9.35101736)
        self.assertAlmostEqual(x[0, y.argmax()], 29.95)

        # data, cal and background, normalised by time
        pd_out3 = HFIRPowderReduction(
            SampleFileName=data,
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            XUnits="2Theta",
            NormaliseBy="Time",
            XMin=0,
            XMax=180,
            Sum=True,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        x = pd_out3.extractX()
        y = pd_out3.extractY()

        self.assertAlmostEqual(x.min(), 8.05)
        self.assertAlmostEqual(x.max(), 50.85)
        self.assertAlmostEqual(y.min(), -31.54665603)
        self.assertAlmostEqual(y.max(), -2.22827336)
        self.assertAlmostEqual(x[0, y.argmax()], 8.05)
        # data, cal and background, normalised by time
        # NOTE:
        # still needs to check physics
        pd_out3_multi = HFIRPowderReduction(
            SampleFileName=(f"{data},{data}"),
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            XUnits="2Theta",
            NormaliseBy="Time",
            Sum=True,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
            XMin=0,
            XMax=180,
        )

        x = pd_out3_multi.extractX()
        y = pd_out3_multi.extractY()

        self.assertAlmostEqual(x.min(), 8.05)
        self.assertAlmostEqual(x.max(), 50.85)
        self.assertAlmostEqual(y.min(), -31.54665603)
        self.assertAlmostEqual(y.max(), -2.22827336)
        self.assertAlmostEqual(x[0, y.argmax()], 8.05)

        # data, cal and background. To d spacing
        pd_out4 = HFIRPowderReduction(
            SampleFileName=data,
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            XUnits="d-spacing",
            Wavelength=1.6513045600369298,
            XMin=2,
            XMax=10,
            Instrument="WAND^2",
            VanadiumDiameter=0.5,
        )

        x = pd_out4.extractX()
        y = pd_out4.extractY()

        self.assertAlmostEqual(x.min(), 2.05)
        self.assertAlmostEqual(x.max(), 9.95)
        self.assertAlmostEqual(y.min(), -15.49971787)
        self.assertAlmostEqual(y.max(), -2.22833933)
        self.assertAlmostEqual(x[0, y.argmax()], 9.95)

        pd_out4_multi = HFIRPowderReduction(
            SampleFileName=(f"{data},{data}"),
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            XUnits="d-spacing",
            Wavelength=1.6513045600369298,
            Sum=True,
            XMin=2,
            XMax=10,
            Instrument="WAND^2",
            VanadiumDiameter=0.5,
        )

        x = pd_out4_multi.extractX()
        y = pd_out4_multi.extractY()

        self.assertAlmostEqual(x.min(), 2.05)
        self.assertAlmostEqual(x.max(), 9.95)
        self.assertAlmostEqual(y.min(), -15.49971787)
        self.assertAlmostEqual(y.max(), -2.22833933)
        self.assertAlmostEqual(x[0, y.argmax()], 9.95)

        # data, cal and background with mask angle, to Q.
        pd_out4 = HFIRPowderReduction(
            SampleFileName=data,
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            XUnits="Q",
            Wavelength=1.6513045600369298,
            MaskAngle=60,
            XMin=1,
            XMax=3.2,
            XBinWidth=0.001125,
            Instrument="WAND^2",
            VanadiumDiameter=0.5,
        )

        x = pd_out4.extractX()
        y = pd_out4.extractY()

        self.assertAlmostEqual(x.min(), 1.0006, places=4)
        self.assertAlmostEqual(x.max(), 3.1988, places=4)
        self.assertAlmostEqual(y.min(), -32.00241, places=4)
        self.assertAlmostEqual(y.max(), -2.22870, places=4)
        self.assertAlmostEqual(x[0, y.argmax()], 1.0006, places=4)

        # NOTE:
        # Need to check the physics
        pd_out4_multi = HFIRPowderReduction(
            SampleFileName=(f"{data},{data}"),
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            XUnits="Q",
            Wavelength=1.6513045600369298,
            MaskAngle=60,
            XMin=1,
            XMax=3.2,
            XBinWidth=0.001125,
            Instrument="WAND^2",
            VanadiumDiameter=0.5,
            Sum=True,
        )

        x = pd_out4_multi.extractX()
        y = pd_out4_multi.extractY()

        self.assertAlmostEqual(x.min(), 1.0006, places=4)
        self.assertAlmostEqual(x.max(), 3.1988, places=4)
        self.assertAlmostEqual(y.min(), -32.00241, places=4)
        self.assertAlmostEqual(y.max(), -2.22870, places=4)
        self.assertAlmostEqual(x[0, y.argmax()], 1.0006, places=4)

        # data, cal and background, scale background
        pd_out4 = HFIRPowderReduction(
            SampleFileName=data,
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            Wavelength=1.6513045600369298,
            Scale=0.5,
            XUnits="2Theta",
            NormaliseBy="Time",
            Instrument="WAND^2",
            VanadiumDiameter=0.5,
            XMin=8,
            XMax=50,
        )

        x = pd_out4.extractX()
        y = pd_out4.extractY()

        self.assertAlmostEqual(x.min(), 8.05)
        self.assertAlmostEqual(x.max(), 49.95)
        self.assertAlmostEqual(y.min(), -15.77332196)
        self.assertAlmostEqual(y.max(), -1.11413625)
        self.assertAlmostEqual(x[0, y.argmax()], 8.05)

        pd_out4_multi = HFIRPowderReduction(
            SampleFileName=(f"{data},{data}"),
            VanadiumFilename=cal,
            VanadiumBackgroundFilename=bkg,
            Wavelength=1.6513045600369298,
            Scale=0.5,
            XUnits="2Theta",
            NormaliseBy="Time",
            Sum=True,
            Instrument="WAND^2",
            VanadiumDiameter=0.5,
            XMin=8,
            XMax=50,
        )

        x = pd_out4_multi.extractX()
        y = pd_out4_multi.extractY()

        self.assertAlmostEqual(x.min(), 8.05)
        self.assertAlmostEqual(x.max(), 49.95)
        self.assertAlmostEqual(y.min(), -15.77332196)
        self.assertAlmostEqual(y.max(), -1.11413625)
        self.assertAlmostEqual(x[0, y.argmax()], 8.05)

    def test_event(self):
        # check that the workflow runs with event workspaces as input, junk data

        event_data = CreateSampleWorkspace(
            NumBanks=1,
            BinWidth=20000,
            PixelSpacing=0.1,
            BankPixelWidth=100,
            WorkspaceType="Event",
        )
        event_cal = CreateSampleWorkspace(
            NumBanks=1,
            BinWidth=20000,
            PixelSpacing=0.1,
            BankPixelWidth=100,
            WorkspaceType="Event",
            Function="Flat background",
        )
        event_bkg = CreateSampleWorkspace(
            NumBanks=1,
            BinWidth=20000,
            PixelSpacing=0.1,
            BankPixelWidth=100,
            WorkspaceType="Event",
            Function="Flat background",
        )
        data_file_name = os.path.join(self._test_dir, "sample_workspace_event.nxs")
        SaveNexusESS(event_data, Filename=data_file_name)
        vanadium_file_name = os.path.join(self._test_dir, "vanadium_workspace_event.nxs")
        SaveNexusESS(event_cal, Filename=vanadium_file_name)
        background_file_name = os.path.join(self._test_dir, "background_workspace_event.nxs")
        SaveNexusESS(event_bkg, Filename=background_file_name)

        # CASE 1
        # input single workspace, output single workspace
        pd_out = HFIRPowderReduction(
            SampleFilename=data_file_name,
            VanadiumFilename=vanadium_file_name,
            VanadiumBackgroundFilename=background_file_name,
            XUnits="2Theta",
            NormaliseBy="None",
            Sum=False,
            XMin=0,
            XMax=70,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        assert isinstance(pd_out, MatrixWorkspace)

        x = pd_out.extractX()
        y = pd_out.extractY()

        self.assertAlmostEqual(x.min(), 0.05)
        self.assertAlmostEqual(x.max(), 69.95)
        self.assertAlmostEqual(y[0, 0], np.inf)

        # CASE 2
        # input multiple single ws, output (single) summed ws
        pd_out = HFIRPowderReduction(
            SampleFilename=f"{data_file_name}, {data_file_name}",
            VanadiumFilename=vanadium_file_name,
            VanadiumBackgroundFilename=background_file_name,
            XUnits="2Theta",
            NormaliseBy="None",
            Sum=True,
            XMin=0,
            XMax=70,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        x = pd_out.extractX()
        y = pd_out.extractY()

        self.assertAlmostEqual(x.min(), 0.05)
        self.assertAlmostEqual(x.max(), 69.95)
        self.assertEqual(y[0, 0], 0.0)
        assert isinstance(pd_out, MatrixWorkspace)

        # CASE 3
        # input group ws containing several ws, output group ws containing several ws
        pd_out = HFIRPowderReduction(
            SampleFilename=f"{data_file_name}, {data_file_name}",
            VanadiumFilename=vanadium_file_name,
            VanadiumBackgroundFilename=background_file_name,
            XUnits="2Theta",
            NormaliseBy="None",
            Sum=False,
            XMin=0,
            XMax=70,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        for i in pd_out:
            x = i.extractX()
            y = i.extractY()

            self.assertAlmostEqual(x.min(), 0.05)
            self.assertAlmostEqual(x.max(), 69.95)
            self.assertAlmostEqual(y[0, 0], np.inf)

        assert isinstance(pd_out, WorkspaceGroup)
        assert len(pd_out) == 2

        event_data2 = CloneWorkspace(event_data)

        event_data_group = WorkspaceGroup()
        event_data_group.addWorkspace(event_data)
        event_data_group.addWorkspace(event_data2)
        group_file_name = os.path.join(self._test_dir, "group_workspace_event.nxs")
        SaveNexusESS(event_data_group, Filename=group_file_name)

        # CASE 4 - input group ws, output group ws
        pd_out = HFIRPowderReduction(
            SampleFilename=group_file_name,
            VanadiumFilename=vanadium_file_name,
            VanadiumBackgroundFilename=background_file_name,
            XUnits="2Theta",
            NormaliseBy="None",
            Sum=False,
            XMin=0,
            XMax=70,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        for i in pd_out:
            x = i.extractX()
            y = i.extractY()

            self.assertAlmostEqual(x.min(), 0.05)
            self.assertAlmostEqual(x.max(), 69.95)
            self.assertAlmostEqual(y[0, 0], np.inf)

        assert isinstance(pd_out, WorkspaceGroup)
        assert len(pd_out) == 2

        event_data2 = CloneWorkspace(event_data)
        event_data_group = GroupWorkspaces([event_data, event_data2])
        group_file_name = os.path.join(self._test_dir, "group_workspace_event.nxs")
        SaveNexusESS(event_data_group, Filename=group_file_name)

        pd_out = HFIRPowderReduction(
            SampleFilename=group_file_name,
            VanadiumFilename=vanadium_file_name,
            VanadiumBackgroundFilename=background_file_name,
            XUnits="2Theta",
            NormaliseBy="None",
            Sum=False,
            XMin=0,
            XMax=70,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
        )

        for i in pd_out:
            x = i.extractX()
            y = i.extractY()

            self.assertAlmostEqual(x.min(), 0.05)
            self.assertAlmostEqual(x.max(), 69.95)
            self.assertAlmostEqual(y[0, 0], np.inf)

        assert isinstance(pd_out, WorkspaceGroup)
        assert len(pd_out) == 2

    def test_save(self):
        # check that the workflow can save output to a file, with event workspace input

        data, cal, bkg = self._create_workspaces()

        output_file_name = os.path.join(self._test_dir, "output_workspace.dat")

        HFIRPowderReduction(
            SampleFilename=data,
            XUnits="2Theta",
            NormaliseBy="None",
            Sum=False,
            XMin=0,
            XMax=70,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
            OutputWorkspace="output_workspace",
            OutputDirectory=output_file_name,
        )

        # Check that the output file was created
        self.assertTrue(os.path.isfile(output_file_name))

        # The file holds space separated X Y E columns with no header lines
        with open(output_file_name) as f:
            lines = f.read().splitlines()
        self.assertGreater(len(lines), 0)
        self.assertFalse(lines[0].startswith("#"))
        self.assertNotIn(",", "".join(lines))
        for line in lines:
            if line.strip():
                self.assertEqual(len(line.split(" ")), 3)
                [float(value) for value in line.split(" ")]

        # Load the output file and check it contains a workspace
        output_ws = Load(output_file_name)
        self.assertIsInstance(output_ws, MatrixWorkspace)

    def test_save_to_directory(self):
        # check that OutputDirectory accepts a directory, naming the files after the output workspace

        data, cal, bkg = self._create_workspaces()

        output_dir = os.path.join(self._test_dir, "reduction_output")
        os.mkdir(output_dir)

        HFIRPowderReduction(
            SampleFilename=data,
            XUnits="2Theta",
            NormaliseBy="None",
            Sum=False,
            XMin=0,
            XMax=70,
            Instrument="WAND^2",
            Wavelength=1.6513,
            VanadiumDiameter=0.5,
            OutputWorkspace="output_workspace",
            OutputDirectory=output_dir,
        )

        self.assertTrue(os.path.isfile(os.path.join(output_dir, "output_workspace.dat")))
        self.assertTrue(os.path.isfile(os.path.join(output_dir, "output_workspace.nxs")))


class HFIRPowderReductionSampleBackgroundAndNormalisationTest(systemtesting.MantidSystemTest):
    """Full reductions of the real WAND^2 file HB2C_7000 against itself as background or vanadium."""

    def runTest(self):
        self.test_sample_background()
        self.test_sample_vanadium()

    def test_sample_background(self):
        """Sample background subtraction test. Sample background subtracted by itself should yield zero."""
        result = HFIRPowderReduction(
            SampleFilename="HB2C_7000",
            SampleBackgroundFilename="HB2C_7000",
            Instrument="WAND^2",
            XMin=10,
            XMax=170,
            Wavelength=1.4865,
            VanadiumDiameter=0,
        )
        np.testing.assert_allclose(result.extractY(), 0)

    def test_sample_vanadium(self):
        """Sample normalized by vanadium. Sample divided by itself should yield 1."""
        result = HFIRPowderReduction(
            SampleFilename="HB2C_7000",
            VanadiumFilename="HB2C_7000",
            Instrument="WAND^2",
            XMin=10,
            XMax=170,
            Wavelength=1.4865,
            VanadiumDiameter=0,
        )
        np.testing.assert_allclose(result.extractY(), 1)
