# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import os
import shutil
import tempfile
import unittest

import h5py
import numpy as np

from mantid.api import FileFinder, FrameworkManager
from mantid.simpleapi import LoadEventAsWorkspace2D, LoadEventNexus

BASE_FILE = "CG3_13118.nxs.h5"
# bank2_events is not used: its 91 detector IDs are outside the instrument, so neither loader counts them
BANKS = ("bank1_events",)
PICOCOULOMB_TO_MICROAMP_HOUR = 1.0e-6 / 3600.0
TOTAL_EVENTS = 6052  # events of the banks BANKS in CG3_13118.nxs.h5


class PausedRun:
    """A copy of CG3_13118.nxs.h5 with a `pause` and a `proton_charge` log added to entry/DASlogs.

    Every boundary of the pause log is placed midway between two pulses, given by the index of the pulse that follows it,
    so the pulses kept by the pause filter are unambiguous.
    """

    def __init__(self, directory, name, paused_pulse_ranges, pause_values=None, event_in_last_pulse=False, pause_log=None):
        """
        :param paused_pulse_ranges: list of [first, last) pulse index ranges in which the run is paused. If last is None,
            the run is still paused at its end
        :param pause_values: values of the `pause` log, to override the ones derived from the ranges
        :param pause_log: list of (time in seconds from the start of the run, value) entries of the `pause` log, to override
            the ones derived from the ranges. The times can be negative
        :param event_in_last_pulse: move the last event of the first bank to the last pulse, which is at the end of the run
        """
        self.path = os.path.join(directory, name)
        shutil.copyfile(FileFinder.getFullPath(BASE_FILE), self.path)
        if event_in_last_pulse:
            with h5py.File(self.path, "r+") as h5:
                group = h5["entry"][BANKS[0]]
                group["event_index"][-1] = group["event_id"].shape[0] - 1
        with h5py.File(self.path, "r") as h5:
            entry = h5["entry"]
            self.start_time = entry["start_time"][0].decode()
            self.pulse_times = entry[BANKS[0]]["event_time_zero"][:]
            self.event_index = {bank: entry[bank]["event_index"][:] for bank in BANKS}
            self.number_of_events = {bank: entry[bank]["event_id"].shape[0] for bank in BANKS}
            total_charge = float(entry["proton_charge"][0])
        self.number_of_pulses = len(self.pulse_times)
        self.charge_per_pulse = total_charge / self.number_of_pulses  # in picoCoulomb
        self.run_length = float(self.pulse_times[-1])  # the last pulse coincides with the end of the run
        self.paused_pulse_ranges = paused_pulse_ranges

        times, values = [0.0], [0]
        for first, last in paused_pulse_ranges:
            times.append(self.boundary(first))
            values.append(1)
            if last is not None:
                times.append(self.boundary(last))
                values.append(0)
        if pause_values is not None:
            times, values = [0.0, self.boundary(100)][: len(pause_values)], pause_values
        if pause_log is not None:
            times, values = [time for time, _ in pause_log], [value for _, value in pause_log]
        self.pause_times, self.pause_values = np.array(times), np.array(values, dtype="int32")
        self._add_logs()

    def boundary(self, pulse_index):
        """Time, in seconds from the start of the run, midway between pulse `pulse_index - 1` and `pulse_index`"""
        return 0.5 * float(self.pulse_times[pulse_index - 1] + self.pulse_times[pulse_index])

    def _add_log(self, logs, name, times, values, units):
        log = logs.create_group(name)
        log.attrs["NX_class"] = "NXlog"
        time = log.create_dataset("time", data=times)
        time.attrs["start"] = self.start_time
        time.attrs["units"] = "second"
        value = log.create_dataset("value", data=values)
        if units:
            value.attrs["units"] = units

    def _add_logs(self):
        with h5py.File(self.path, "r+") as h5:
            logs = h5["entry"].create_group("DASlogs")
            logs.attrs["NX_class"] = "NXcollection"
            self._add_log(logs, "pause", self.pause_times, self.pause_values, "")
            charge = np.full(self.number_of_pulses, self.charge_per_pulse)
            self._add_log(logs, "proton_charge", self.pulse_times, charge, "picoCoulomb")

    def kept_pulses(self):
        """Number of pulses outside of the paused ranges"""
        return self.number_of_pulses - sum(self._end(last) - first for first, last in self.paused_pulse_ranges)

    def paused_time(self):
        return sum(self._end_time(last) - self.boundary(first) for first, last in self.paused_pulse_ranges)

    def _end(self, last):
        return self.number_of_pulses if last is None else last

    def _end_time(self, last):
        return self.run_length if last is None else self.boundary(last)

    def event_count(self, first=0, last=None, exclude_paused=True):
        """Number of events of the banks BANKS in the pulses [first, last), without those in the paused pulses"""
        selected = np.zeros(self.number_of_pulses, dtype=bool)
        selected[first : self._end(last)] = True
        if exclude_paused:
            for paused_first, paused_last in self.paused_pulse_ranges:
                selected[paused_first : self._end(paused_last)] = False
        total = 0
        for bank in BANKS:
            per_pulse = np.diff(np.append(self.event_index[bank], self.number_of_events[bank]))
            total += int(per_pulse[selected].sum())
        return total


class LoadEventAsWorkspace2DTest(unittest.TestCase):
    LOAD_ARGS = dict(XCenter=6.0, XWidth=0.13235)

    def setUp(self):
        FrameworkManager.clearData()
        self._directory = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self._directory, ignore_errors=True)
        # two pauses, in the middle of the run, each lasting about 500 s
        self.run = PausedRun(self._directory, "paused.nxs.h5", [(60000, 90000), (200000, 230000)])

    def _load(self, run=None, **kwargs):
        run = run or self.run
        return LoadEventAsWorkspace2D(Filename=run.path, OutputWorkspace="out", **self.LOAD_ARGS, **kwargs)

    @staticmethod
    def _counts(workspace):
        return int(workspace.extractY().sum())

    @staticmethod
    def _duration(workspace):
        return workspace.run().getProperty("duration").value

    def test_duration_and_time_roi(self):
        expected = self.run.run_length - self.run.paused_time()
        out = self._load()
        self.assertAlmostEqual(self._duration(out), expected, delta=1e-6)
        roi = out.run().getTimeROI()
        self.assertFalse(roi.useAll())
        self.assertAlmostEqual(roi.durationInSeconds(), expected, delta=1e-6)
        self.assertEqual(roi.numberOfRegions(), 3)

    def test_counts(self):
        expected = self.run.event_count()
        self.assertLess(expected, TOTAL_EVENTS)  # the paused pulses contain events
        self.assertEqual(self._counts(self._load()), expected)

    def test_counts_with_time_window(self):
        # the window overlaps the first pause; its bounds are midway between pulses 50000 and 99999
        out = self._load(FilterByTimeStart=self.run.boundary(50000), FilterByTimeStop=self.run.boundary(100000))
        expected = self.run.event_count(50000, 100000)
        self.assertLess(expected, self.run.event_count(50000, 100000, exclude_paused=False))
        self.assertEqual(self._counts(out), expected)

    def test_event_in_the_last_pulse(self):
        # the last pulse is at the end of the run, which is not paused: its event must be counted
        run = PausedRun(self._directory, "last_pulse.nxs.h5", [(60000, 90000)], event_in_last_pulse=True)
        last_pulse = run.number_of_pulses - 1
        self.assertEqual(run.event_count(last_pulse), 1)
        self.assertEqual(self._counts(self._load(run)), run.event_count())
        self.assertEqual(self._counts(self._load(run, IncludeRunPauses=True)), TOTAL_EVENTS)

    def test_run_paused_at_the_end(self):
        run = PausedRun(self._directory, "paused_at_end.nxs.h5", [(300000, None)])
        out = self._load(run)
        self.assertLess(run.event_count(), run.event_count(exclude_paused=False))
        self.assertEqual(self._counts(out), run.event_count())
        self.assertAlmostEqual(self._duration(out), run.run_length - run.paused_time(), delta=1e-6)

    def test_duration_with_time_window(self):
        # the window starts in the middle of the first pause and ends after it
        start = self.run.boundary(60000) + 100.0
        stop = self.run.boundary(90000) + 200.0
        out = self._load(FilterByTimeStart=start, FilterByTimeStop=stop)
        overlap = self.run.boundary(90000) - start
        self.assertAlmostEqual(self._duration(out), (stop - start) - overlap, delta=1e-6)

    def test_window_inside_pause_raises(self):
        # both bounds in the middle third of the first pause
        first, last = self.run.boundary(60000), self.run.boundary(90000)
        width = last - first
        with self.assertRaisesRegex(RuntimeError, "IncludeRunPauses") as context:
            self._load(FilterByTimeStart=first + width / 3, FilterByTimeStop=first + 2 * width / 3)
        self.assertIn("time window", str(context.exception))

    def test_window_after_the_end_of_the_run_raises(self):
        # the window contains no paused time at all, so the error must not blame the pauses
        start = self.run.run_length + 100.0
        with self.assertRaisesRegex(RuntimeError, "outside the run") as context:
            self._load(FilterByTimeStart=start, FilterByTimeStop=start + 100.0)
        self.assertNotIn("paused", str(context.exception))

    def test_pause_log_before_the_run_start_only_raises(self):
        # the only unpaused interval is before the start of the run, so the whole run is paused
        run = PausedRun(self._directory, "before_run.nxs.h5", [], pause_log=[(-10.0, 0), (0.0, 1)])
        with self.assertRaisesRegex(RuntimeError, "whole run is paused"):
            self._load(run)

    def test_pause_log_entry_before_the_run_start_is_clipped(self):
        # an unpaused entry 10 s before the start of the run must not add to the duration
        pause_log = [(-10.0, 0), (self.run.boundary(60000), 1), (self.run.boundary(90000), 0)]
        run = PausedRun(self._directory, "entry_before_run.nxs.h5", [(60000, 90000)], pause_log=pause_log)
        out = self._load(run)
        expected = run.run_length - run.paused_time()
        self.assertAlmostEqual(self._duration(out), expected, delta=1e-6)
        self.assertAlmostEqual(out.run().getTimeROI().durationInSeconds(), expected, delta=1e-6)
        self.assertEqual(self._counts(out), run.event_count())

    def test_whole_run_paused_raises(self):
        run = PausedRun(self._directory, "all_paused.nxs.h5", [], pause_values=[1, 1])
        with self.assertRaisesRegex(RuntimeError, "IncludeRunPauses") as context:
            self._load(run)
        self.assertIn("whole run is paused", str(context.exception))

    def test_single_entry_pause_log(self):
        run = PausedRun(self._directory, "one_entry.nxs.h5", [], pause_values=[1])
        out = self._load(run)
        self.assertTrue(out.run().getTimeROI().useAll())
        self.assertEqual(self._counts(out), TOTAL_EVENTS)

    def test_no_pause_log(self):
        out = LoadEventAsWorkspace2D(Filename=FileFinder.getFullPath(BASE_FILE), OutputWorkspace="out", **self.LOAD_ARGS)
        self.assertTrue(out.run().getTimeROI().useAll())
        self.assertEqual(self._counts(out), TOTAL_EVENTS)

    def test_include_run_pauses(self):
        out = self._load(IncludeRunPauses=True)
        self.assertTrue(out.run().getTimeROI().useAll())
        self.assertEqual(self._counts(out), TOTAL_EVENTS)
        self.assertEqual(out.run().getLogData("pause").size(), len(self.run.pause_values))

    def test_pause_log_excluded_by_the_log_lists(self):
        # the pause log is not loaded, so the filter cannot be applied: the counts and the duration are the unfiltered ones
        self.assertLess(self._counts(self._load()), TOTAL_EVENTS)
        for lists in ({"LogBlockList": ["pause"]}, {"LogAllowList": ["proton_charge"]}):
            out = self._load(**lists)
            self.assertFalse(out.run().hasProperty("pause"))
            self.assertEqual(self._counts(out), TOTAL_EVENTS)
            self.assertTrue(out.run().getTimeROI().useAll())

    def test_proton_charge_without_the_proton_charge_log(self):
        # the total proton charge cannot be recomputed, so it keeps the value of the whole run
        # (the algorithm logs a warning)
        whole_run_charge = self._load(IncludeRunPauses=True, LogBlockList=["proton_charge"]).run().getProtonCharge()
        out = self._load(LogBlockList=["proton_charge"])
        self.assertFalse(out.run().hasProperty("proton_charge"))
        self.assertLess(self._counts(out), TOTAL_EVENTS)
        self.assertEqual(out.run().getProtonCharge(), whole_run_charge)

    def test_include_run_pauses_window_inside_pause(self):
        first, last = self.run.boundary(60000), self.run.boundary(90000)
        width = last - first
        start, stop = first + width / 3, first + 2 * width / 3
        out = self._load(IncludeRunPauses=True, FilterByTimeStart=start, FilterByTimeStop=stop)
        self.assertAlmostEqual(self._duration(out), stop - start, delta=1e-6)
        intervals = out.run().getTimeROI().toTimeIntervals()
        self.assertEqual(len(intervals), 1)
        self.assertAlmostEqual(intervals[0][1].totalNanoseconds() - intervals[0][0].totalNanoseconds(), (stop - start) * 1e9, delta=1e3)
        # the logs are trimmed to the window: one proton_charge entry per pulse in the window (a third of the
        # 30000 paused pulses) plus the entries at the boundaries, and only the boundary entries of the pause log
        self.assertAlmostEqual(out.run().getLogData("proton_charge").size(), (90000 - 60000) // 3, delta=3)
        self.assertLessEqual(out.run().getLogData("pause").size(), 2)

    def test_proton_charge(self):
        out = self._load()
        expected = self.run.kept_pulses() * self.run.charge_per_pulse * PICOCOULOMB_TO_MICROAMP_HOUR
        # the boundary pulses can shift the sum by one pulse
        self.assertAlmostEqual(out.run().getProtonCharge(), expected, delta=self.run.charge_per_pulse * PICOCOULOMB_TO_MICROAMP_HOUR)

    def test_parity_with_load_event_nexus(self):
        out = self._load()
        reference = LoadEventNexus(Filename=self.run.path, OutputWorkspace="reference")
        self.assertAlmostEqual(self._duration(out), self._duration(reference), delta=1e-6)
        roi, roi_reference = out.run().getTimeROI(), reference.run().getTimeROI()
        self.assertEqual(roi.numberOfRegions(), roi_reference.numberOfRegions())
        # the upper bound of the last interval is one nanosecond later, to include a pulse at the end of the run
        for interval, interval_reference in zip(roi.toTimeIntervals(), roi_reference.toTimeIntervals()):
            for time, time_reference in zip(interval, interval_reference):
                self.assertAlmostEqual(time.totalNanoseconds(), time_reference.totalNanoseconds(), delta=1)
        self.assertEqual(out.run().getLogData("pause").size(), reference.run().getLogData("pause").size())
        one_pulse = self.run.charge_per_pulse * PICOCOULOMB_TO_MICROAMP_HOUR
        self.assertAlmostEqual(out.run().getProtonCharge(), reference.run().getProtonCharge(), delta=one_pulse)
        self.assertEqual(self._counts(out), int(reference.getNumberEvents()))
        # the two empty-result cases are not compared with LoadEventNexus: it returns a workspace with no events
        # and a duration of -1, whereas LoadEventAsWorkspace2D raises an error


if __name__ == "__main__":
    unittest.main()
