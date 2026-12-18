# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import unittest
from mantid.simpleapi import CreateSampleWorkspace, CropWorkspaceForMDNorm


class CropWorkspaceForMDNormTest(unittest.TestCase):
    def test_simple(self):
        ws_in = CreateSampleWorkspace(WorkspaceType="Event", Function="Flat background", XUnit="Momentum", XMax=10, BinWidth=0.1)
        ws_out = CropWorkspaceForMDNorm(InputWorkspace=ws_in, XMin=1, XMax=6)
        self.assertEqual(ws_out.getNumberEvents(), ws_in.getNumberEvents() / 2)
        self.assertLessEqual(ws_out.getSpectrum(1).getTofs().max(), 6.0)
        self.assertGreaterEqual(ws_out.getSpectrum(1).getTofs().min(), 1.0)
        self.assertTrue(ws_out.run().hasProperty("MDNorm_low"))
        self.assertTrue(ws_out.run().hasProperty("MDNorm_high"))
        self.assertTrue(ws_out.run().hasProperty("MDNorm_spectra_index"))
        self.assertEqual(ws_out.run().getProperty("MDNorm_low").value[0], 1.0)
        self.assertEqual(ws_out.run().getProperty("MDNorm_high").value[0], 6.0)
        self.assertEqual(ws_out.run().getProperty("MDNorm_spectra_index").value[-1], ws_out.getNumberHistograms() - 1)

    def test_repeat(self) -> None:
        ws_in = CreateSampleWorkspace(WorkspaceType="Event", Function="Flat background", XUnit="Momentum", XMax=10, BinWidth=0.1)
        ws_out = CropWorkspaceForMDNorm(InputWorkspace=ws_in, XMin=3, XMax=8)
        ws_out2 = CropWorkspaceForMDNorm(InputWorkspace=ws_out, XMin=2, XMax=5)
        ws_out3 = CropWorkspaceForMDNorm(InputWorkspace=ws_out, XMin=4, XMax=9)
        self.assertEqual(ws_out2.getNumberEvents(), ws_out.getNumberEvents() * 0.4)
        self.assertLessEqual(ws_out2.getSpectrum(1).getTofs().max(), 5.0)
        self.assertGreaterEqual(ws_out2.getSpectrum(1).getTofs().min(), 2.0)
        self.assertTrue(ws_out2.run().hasProperty("MDNorm_low"))
        self.assertTrue(ws_out2.run().hasProperty("MDNorm_high"))
        self.assertTrue(ws_out2.run().hasProperty("MDNorm_spectra_index"))
        self.assertEqual(ws_out2.run().getProperty("MDNorm_low").value[0], 3.0)
        self.assertEqual(ws_out2.run().getProperty("MDNorm_high").value[0], 5.0)
        self.assertEqual(ws_out2.run().getProperty("MDNorm_spectra_index").value[-1], ws_out2.getNumberHistograms() - 1)
        self.assertEqual(ws_out3.run().getProperty("MDNorm_low").value[0], 4.0)
        self.assertEqual(ws_out3.run().getProperty("MDNorm_high").value[0], 8.0)
        self.assertEqual(ws_out3.run().getProperty("MDNorm_spectra_index").value[-1], ws_out3.getNumberHistograms() - 1)


if __name__ == "__main__":
    unittest.main()
