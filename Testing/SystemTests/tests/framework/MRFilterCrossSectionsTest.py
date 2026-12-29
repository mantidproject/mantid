# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
# pylint: disable=no-init
"""
System test for Magnetism Reflectometer cross-sections algorithm utilizing FilterEvents
on a big data set comprising ~1.2*10^6 events being split by ~15*10^6 time boundaries
"""

from mantid.api import mtd
from mantid.simpleapi import DeleteWorkspace, MRFilterCrossSections
import systemtesting


class MRFilterCrossSectionsTest(systemtesting.MantidSystemTest):
    def requiredMemoryMB(self):
        return 100

    def requiredFiles(self):
        return ["REF_M_40380.nxs.h5"]

    def cleanup(self):
        return True

    def runTest(self):
        # Data information
        # Log = WaveTriggerDownstairs
        # Int32TimeSeriesProperty with 15211333 values (either 0 or 1)
        # 1,282,919 events, acquired in 2 hours
        ws_stem_name = "SazKfLZFoIvn_entry"
        MRFilterCrossSections(
            Filename="REF_M_40380.nxs.h5",
            PolState="WaveTriggerDownstairs",
            AnaState="",
            PolVeto="",
            AnaVeto="",
            CheckDevices=False,
            CrossSectionWorkspaces=ws_stem_name,
        )

        # LoadEventNexus trims the WaveTriggerDownstairs log to the intervals that are not paused. With the trimmed
        # log, the "on_on" and "off_on" states are not created.
        expected_event_count = {"on_off": 635933, "off_off": 646983}
        for suffix, expected in expected_event_count.items():
            partial_ws_name = ws_stem_name + "_" + suffix
            event_count = mtd[partial_ws_name].getNumberEvents()
            self.assertEqual(event_count, expected)
            DeleteWorkspace(partial_ws_name)
        for suffix in ["on_on", "off_on"]:
            self.assertFalse(mtd.doesExist(ws_stem_name + "_" + suffix))
