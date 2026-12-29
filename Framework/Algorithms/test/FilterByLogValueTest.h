// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidAPI/AlgorithmManager.h"
#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/Run.h"
#include "MantidAlgorithms/FilterByLogValue.h"
#include "MantidDataObjects/EventWorkspace.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"
#include "MantidKernel/DateAndTime.h"
#include "MantidKernel/ITimeSeriesProperty.h"
#include "MantidKernel/TimeROI.h"
#include "MantidKernel/TimeSeriesProperty.h"

#include <string>
#include <utility>
#include <vector>

using namespace Mantid::Algorithms;
using namespace Mantid::DataObjects;
using namespace Mantid::Kernel;
using namespace Mantid::API;
using Mantid::Types::Core::DateAndTime;

/// Removes the named workspaces from the analysis data service when it goes out of scope, also if a test fails early
struct RemoveFromADS {
  explicit RemoveFromADS(std::vector<std::string> names) : m_names(std::move(names)) {}
  ~RemoveFromADS() {
    auto &ads = Mantid::API::AnalysisDataService::Instance();
    for (const auto &name : m_names)
      if (ads.doesExist(name))
        ads.remove(name);
  }

private:
  std::vector<std::string> m_names;
};

class FilterByLogValueTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static FilterByLogValueTest *createSuite() { return new FilterByLogValueTest(); }
  static void destroySuite(FilterByLogValueTest *suite) { delete suite; }

  FilterByLogValueTest() {}

  void test_validators() {
    FilterByLogValue alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());

    // InputWorkspace has to be an EventWorkspace
    TS_ASSERT_THROWS(alg.setProperty("InputWorkspace", WorkspaceCreationHelper::create2DWorkspace(1, 1)),
                     const std::invalid_argument &);
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("InputWorkspace", WorkspaceCreationHelper::createEventWorkspace()));

    // LogName must not be empty
    TS_ASSERT_THROWS(alg.setProperty("LogName", ""), const std::invalid_argument &);

    // TimeTolerance cannot be negative
    TS_ASSERT_THROWS(alg.setProperty("TimeTolerance", -0.1), const std::invalid_argument &);
    // ... but it can be zero
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("TimeTolerance", 0.0));

    // LogBoundary must be one of "Centre" and "Left"
    TS_ASSERT_THROWS(alg.setProperty("LogBoundary", ""), const std::invalid_argument &);
    TS_ASSERT_THROWS(alg.setProperty("LogBoundary", "Middle"), const std::invalid_argument &);
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("LogBoundary", "Left"));
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("LogBoundary", "Centre"));
  }

  void test_validateInputs() {
    // Create and event workspace. We don't care what data is in it.
    EventWorkspace_sptr ws = WorkspaceCreationHelper::createEventWorkspace();
    // Add a single-number log
    ws->mutableRun().addProperty("SingleValue", 5);
    // Add a time-series property
    auto tsp = new TimeSeriesProperty<double>("TSP");
    tsp->addValue(DateAndTime::getCurrentTime(), 9.9);
    ws->mutableRun().addLogData(tsp);

    FilterByLogValue alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("InputWorkspace", ws));

    // Check protest when non-existent log is set
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("LogName", "NotThere"));
    auto errorMap = alg.validateInputs();
    TS_ASSERT_EQUALS(errorMap.size(), 1);
    TS_ASSERT_EQUALS(errorMap.begin()->first, "LogName");

    // Check protest when single-value log is set
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("LogName", "SingleValue"));
    errorMap = alg.validateInputs();
    TS_ASSERT_EQUALS(errorMap.size(), 1);
    TS_ASSERT_EQUALS(errorMap.begin()->first, "LogName");

    // Check protest when tsp log given, but min value greate than max
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("LogName", "TSP"));
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("MinimumValue", 2.0));
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("MaximumValue", 1.0));
    errorMap = alg.validateInputs();
    TS_ASSERT_EQUALS(errorMap.size(), 2);
    TS_ASSERT_EQUALS(errorMap.begin()->first, "MaximumValue");
    TS_ASSERT_EQUALS(errorMap.rbegin()->first, "MinimumValue");

    // Check it's happy when that's been remedied
    TS_ASSERT_THROWS_NOTHING(alg.setProperty("MaximumValue", 3.0));
    errorMap = alg.validateInputs();
    TS_ASSERT(errorMap.empty());
  }

  /** Create a workspace with:
   * events at times 0,1,2,...99
   * LOGS:
   *  temp = 10 C at 10 sec up to 50C at 50 sec, every 10 seconds
   *  press = -10 seconds to +150 seconds, every 10 seconds
   *
   * @param add_proton_charge
   */
  EventWorkspace_sptr createInputWS(bool add_proton_charge = true) {
    // Default Event Workspace with times from 0-99
    EventWorkspace_sptr ew = WorkspaceCreationHelper::createEventWorkspace2();

    DateAndTime run_start("2010-01-01T00:00:00"); // NOTE This run_start is
                                                  // hard-coded in
                                                  // WorkspaceCreationHelper.

    TimeSeriesProperty<double> *temp;
    temp = new TimeSeriesProperty<double>("temp"); // Temperature log
    // 10C at 10 seconds up to 50C at 50 seconds
    for (double i = 10; i <= 50; i += 10)
      temp->addValue(run_start + i, i);
    ew->mutableRun().addProperty(temp);

    // Log that goes before and after the pulse times
    TimeSeriesProperty<double> *press;
    press = new TimeSeriesProperty<double>("press");
    for (double i = -10; i <= 150; i += 10)
      press->addValue(run_start + i, i);
    ew->mutableRun().addProperty(press);

    if (add_proton_charge) {
      TimeSeriesProperty<double> *pc = new TimeSeriesProperty<double>("proton_charge");
      pc->setUnits("picoCoulomb");
      for (double i = 0; i < 100; i++)
        pc->addValue(run_start + i, 1.0);
      ew->mutableRun().addProperty(pc);
    }

    // add run duration based on proton charge log
    bool overwriteValue{true};
    ew->mutableRun().addProperty("duration", 100.0, "seconds", overwriteValue);

    TimeSeriesProperty<double> *single;

    // Single-entry logs with points at different places
    single = new TimeSeriesProperty<double>("single_middle");
    single->addValue(run_start + 30.0, 1.0);
    ew->mutableRun().addProperty(single);

    single = new TimeSeriesProperty<double>("single_before");
    single->addValue(run_start - 15.0, 1.0);
    ew->mutableRun().addProperty(single);

    single = new TimeSeriesProperty<double>("single_after");
    single->addValue(run_start + 200.0, 1.0);
    ew->mutableRun().addProperty(single);

    // Finalize the needed stuff
    WorkspaceCreationHelper::eventWorkspace_Finalize(ew);

    return ew;
  }

  /** Run the algorithm on a workspace generated by createInputWS()
   *
   * @param log_name
   * @param min
   * @param max
   * @param seconds_kept
   * @param add_proton_charge
   * @param do_in_place
   * @param PulseFilter :: PulseFilter parameter
   */
  void do_test_fake(const std::string &log_name, double min, double max, int seconds_kept,
                    bool add_proton_charge = true, bool do_in_place = false, bool PulseFilter = false) {
    EventWorkspace_sptr ew = createInputWS(add_proton_charge);
    std::string inputName = "input_filtering";
    AnalysisDataService::Instance().addOrReplace(inputName, std::dynamic_pointer_cast<MatrixWorkspace>(ew));

    // Save some of the starting values
    size_t start_blocksize = ew->blocksize();
    size_t num_events = ew->getNumberEvents();
    const double CURRENT_CONVERSION = 1.e-6 / 3600.;
    double start_proton_charge = ew->run().getProtonCharge() / CURRENT_CONVERSION;
    size_t num_sample_logs = ew->run().getProperties().size();
    TS_ASSERT_EQUALS(num_events, 100 * 2 * ew->getNumberHistograms());
    if (add_proton_charge) {
      TS_ASSERT_EQUALS(start_proton_charge, 100.0);
    }

    // Do the filtering now.
    FilterByLogValue alg;
    alg.initialize();
    alg.setPropertyValue("InputWorkspace", inputName);

    std::string outputWS = "output_filtering";
    if (do_in_place)
      outputWS = inputName;

    alg.setPropertyValue("OutputWorkspace", outputWS);
    alg.setPropertyValue("LogName", log_name);
    // We set the minimum high enough to cut out some real charge too, not just
    // zeros.
    alg.setProperty("MinimumValue", min);
    alg.setProperty("MaximumValue", max);
    alg.setPropertyValue("TimeTolerance", "3e-3");
    alg.setProperty("PulseFilter", PulseFilter);
    alg.execute();
    TS_ASSERT(alg.isExecuted());

    // Retrieve Workspace changed
    EventWorkspace_sptr outWS;
    outWS = AnalysisDataService::Instance().retrieveWS<EventWorkspace>(outputWS);
    TS_ASSERT(outWS); // workspace is loaded
    if (!outWS)
      return;

    // The events match the expected number
    TS_ASSERT_EQUALS(outWS->getNumberEvents(), seconds_kept * 2 * outWS->getNumberHistograms());

    // Things that haven't changed
    TS_ASSERT_EQUALS(outWS->blocksize(), start_blocksize);
    TS_ASSERT_EQUALS(outWS->getNumberHistograms(), 50);
    TS_ASSERT_EQUALS(outWS->run().getProperties().size(), num_sample_logs);

    // Proton charge is lower
    if (add_proton_charge) {
      TS_ASSERT_EQUALS(outWS->run().getProtonCharge() / CURRENT_CONVERSION, seconds_kept * 1.0);
    }

    AnalysisDataService::Instance().remove(outputWS);
  }

  void test_filter_InPlace() {
    // Keep a 11 second block (20 to 30 inclusively)
    // But do it in place on the event workspace
    do_test_fake("temp", 19.5, 30.5, 11, true, true);
    do_test_fake("press", 19.5, 30.5, 11, true, true);
  }

  /*** The next tests will be done off-place **/

  void test_filter_keep_part_of_a_log() {
    // Keep a 11 second block (20 to 30 inclusively)
    do_test_fake("temp", 19.5, 30.5, 11, true, false);
    do_test_fake("press", 19.5, 30.5, 11, true, false);
  }

  void test_filter_beginning_value_is_implied() {
    // Log starts at 10 C at second=10; We assume temp constant at 10 before
    // that time.
    // 0-30 secs inclusive = 31 seconds
    do_test_fake("temp", 5, 30.5, 31);
    // But this one was 0 at 0 seconds, so no implied constancy is used
    // Therefore, 10-30 seconds inclusive
    do_test_fake("press", 5, 30.5, 21);
  }

  void test_filter_beginning_value_but_no_proton_charge() {
    // Same as previous test but there is no proton_charge to give the start and
    // end times.
    // This time, it starts at the first point (10) and ends at (30) giving 21
    // points
    do_test_fake("temp", 5, 30.5, 21, false);
  }

  void test_filter_ending_value_is_implied() {
    // Log starts at 10 C at second=10; We assume temp constant at 10 before
    // that time.
    // 30-99 secs inclusive = 70 secs
    do_test_fake("temp", 29.5, 150, 70);
  }

  /** Single values are to be considered constant through all time
   * Therefore, all these tests should keep all events:
   */
  void test_filter_single_value_in_the_middle() { do_test_fake("single_middle", 0, 2.0, 100); }

  void test_filter_single_value_before() { do_test_fake("single_before", 0, 2.0, 100); }

  void test_filter_single_value_after() { do_test_fake("single_after", 0, 2.0, 100); }

  /** This test will not keep any events because you are outside the specified
   * range.
   */
  void test_filter_single_value_outside_range1() {
    do_test_fake("single_middle", 2.0, 4.0, 0);
    do_test_fake("single_before", 2.0, 4.0, 0);
    do_test_fake("single_after", 2.0, 4.0, 0);
  }

  void test_pulseFilter() {
    // We filter out exactly the times of the temp log.
    // It has 5 entries, leaving 95 seconds of events
    do_test_fake("temp", 0, 0, 95, true, true /* in place*/, true /*PulseFilter*/);
    do_test_fake("temp", 0, 0, 95, true, false /* not in place*/, true /*PulseFilter*/);
    // Filter on an entry with only one point
    do_test_fake("single_middle", 0, 0, 99, true, false /* not in place*/, true /*PulseFilter*/);
  }

  /// The workspace of createInputWS() with a time ROI of [10 s, 70 s] on its run
  EventWorkspace_sptr createInputWSWithTimeROI() {
    EventWorkspace_sptr ew = createInputWS();
    const DateAndTime run_start("2010-01-01T00:00:00");
    ew->mutableRun().setTimeROI(TimeROI(run_start + 10.0, run_start + 70.0));
    return ew;
  }

  void filterByPulseFilter(const std::string &inputName, const std::string &outputName) {
    FilterByLogValue alg;
    alg.initialize();
    alg.setPropertyValue("InputWorkspace", inputName);
    alg.setPropertyValue("OutputWorkspace", outputName);
    alg.setPropertyValue("LogName", "temp");
    alg.setPropertyValue("TimeTolerance", "3e-3");
    alg.setProperty("PulseFilter", true);
    alg.execute();
    TS_ASSERT(alg.isExecuted());
  }

  void test_inPlace_matches_copy_with_pulseFilter() {
    auto &ads = AnalysisDataService::Instance();
    RemoveFromADS cleanup({"fblv_in_place", "fblv_copy_input", "fblv_copy_output"});
    EventWorkspace_sptr inPlaceInput = createInputWSWithTimeROI();
    ads.addOrReplace("fblv_in_place", inPlaceInput);
    ads.addOrReplace("fblv_copy_input", createInputWSWithTimeROI());

    filterByPulseFilter("fblv_in_place", "fblv_in_place");
    filterByPulseFilter("fblv_copy_input", "fblv_copy_output");

    EventWorkspace_sptr inPlaceWS, copyWS;
    TS_ASSERT_THROWS_NOTHING(inPlaceWS = ads.retrieveWS<EventWorkspace>("fblv_in_place"));
    TS_ASSERT_THROWS_NOTHING(copyWS = ads.retrieveWS<EventWorkspace>("fblv_copy_output"));
    if (!inPlaceWS || !copyWS)
      return;
    // the in-place output is the input workspace itself
    TS_ASSERT_EQUALS(inPlaceWS.get(), inPlaceInput.get());
    TS_ASSERT_EQUALS(inPlaceWS->getNumberEvents(), copyWS->getNumberEvents());
    // The events are filtered with the time intervals of the filter, before the intersection with the input time ROI,
    // so the events outside the input time ROI of [10 s, 70 s] are not removed.
    TS_ASSERT_EQUALS(inPlaceWS->getNumberEvents(), 95 * 2 * inPlaceWS->getNumberHistograms());

    // The time ROI is the intersection of the filter with the input ROI: 60 s minus the notches of the "temp" log.
    // The notch at 10 s is cut by the start of the input ROI, so it removes only 3 ms; the other four remove 6 ms each.
    TS_ASSERT(inPlaceWS->run().getTimeROI() == copyWS->run().getTimeROI());
    TS_ASSERT_DELTA(inPlaceWS->run().getTimeROI().durationInSeconds(), 59.973, 1.e-6);

    // The sample logs are the same, and are trimmed to the time ROI
    const auto &inPlaceLogs = inPlaceWS->run().getProperties();
    TS_ASSERT_EQUALS(inPlaceLogs.size(), copyWS->run().getProperties().size());
    for (const auto *log : inPlaceLogs) {
      TSM_ASSERT(log->name(), copyWS->run().hasProperty(log->name()));
      const auto *copyLog = copyWS->run().getProperty(log->name());
      TSM_ASSERT_EQUALS(log->name(), log->value(), copyLog->value());
      const auto *series = dynamic_cast<const ITimeSeriesProperty *>(log);
      const auto *copySeries = dynamic_cast<const ITimeSeriesProperty *>(copyLog);
      TSM_ASSERT_EQUALS(log->name(), series == nullptr, copySeries == nullptr);
      if (series && copySeries) {
        TSM_ASSERT_EQUALS(log->name(), series->realSize(), copySeries->realSize());
        TSM_ASSERT(log->name(), series->timesAsVector() == copySeries->timesAsVector());
      }
    }
    // "press" has 17 entries from -10 s to 150 s before trimming
    const auto *press = dynamic_cast<const ITimeSeriesProperty *>(inPlaceWS->run().getProperty("press"));
    TS_ASSERT(press);
    if (press)
      TS_ASSERT_LESS_THAN(press->realSize(), 17);
  }

  /// Histograms read before filtering in place must not be returned from the cache after the events are removed
  void test_inPlace_histograms_are_not_stale() {
    auto &ads = AnalysisDataService::Instance();
    RemoveFromADS cleanup({"fblv_stale_in_place", "fblv_stale_copy_input", "fblv_stale_copy_output"});
    EventWorkspace_sptr inPlaceInput = createInputWSWithTimeROI();
    ads.addOrReplace("fblv_stale_in_place", inPlaceInput);
    ads.addOrReplace("fblv_stale_copy_input", createInputWSWithTimeROI());

    // fill the histogram cache of every spectrum before the events are removed
    const std::size_t numSpectra = inPlaceInput->getNumberHistograms();
    std::vector<std::vector<double>> yBefore;
    for (std::size_t i = 0; i < numSpectra; ++i)
      yBefore.emplace_back(inPlaceInput->y(i).rawData());

    filterByPulseFilter("fblv_stale_in_place", "fblv_stale_in_place");
    filterByPulseFilter("fblv_stale_copy_input", "fblv_stale_copy_output");

    EventWorkspace_sptr copyWS;
    TS_ASSERT_THROWS_NOTHING(copyWS = ads.retrieveWS<EventWorkspace>("fblv_stale_copy_output"));
    if (!copyWS)
      return;
    TS_ASSERT_EQUALS(inPlaceInput->getNumberEvents(), copyWS->getNumberEvents());
    for (std::size_t i = 0; i < numSpectra; ++i) {
      TSM_ASSERT_EQUALS(i, inPlaceInput->y(i).rawData(), copyWS->y(i).rawData());
      TSM_ASSERT_EQUALS(i, inPlaceInput->e(i).rawData(), copyWS->e(i).rawData());
    }
    // the histograms read before the filtering are different from the filtered ones
    TS_ASSERT_DIFFERS(yBefore[0], inPlaceInput->y(0).rawData());
  }

  /// Times of a time series log of the run, in seconds from the run start
  template <typename T> std::vector<double> secondsFromRunStart(const Run &run, const std::string &name) {
    const DateAndTime run_start("2010-01-01T00:00:00");
    std::vector<double> seconds;
    for (const auto &time : run.getTimeSeriesProperty<T>(name)->timesAsVector())
      seconds.emplace_back(DateAndTime::secondsFromDuration(time - run_start));
    return seconds;
  }

  /** Filter in place by the "pause" log with the same settings as LoadEventNexus::filterDuringPause, and check
   * how the different kinds of sample logs are trimmed to the resulting time ROI of [0 s, 20 s) and [60 s, 80 s).
   */
  void test_inPlace_pause_filter_trims_logs() {
    const DateAndTime run_start("2010-01-01T00:00:00");
    EventWorkspace_sptr ew = WorkspaceCreationHelper::createEventWorkspace2();
    auto &run = ew->mutableRun();

    auto *pause = new TimeSeriesProperty<int>("pause");
    pause->addValue(run_start, 0);
    pause->addValue(run_start + 20.0, 1);
    pause->addValue(run_start + 60.0, 0);
    pause->addValue(run_start + 80.0, 1);
    run.addProperty(pause);
    // numeric time series with varying values
    auto *temp = new TimeSeriesProperty<double>("temp");
    for (double t = 5.0; t < 100.0; t += 10.0)
      temp->addValue(run_start + t, t);
    run.addProperty(temp);
    // numeric time series with a constant value
    auto *constant = new TimeSeriesProperty<double>("const_temp");
    for (double t = 5.0; t < 100.0; t += 20.0)
      constant->addValue(run_start + t, 7.0);
    run.addProperty(constant);
    // string time series with a single value
    auto *status = new TimeSeriesProperty<std::string>("status");
    status->addValue(run_start + 10.0, "running");
    run.addProperty(status);
    // proton_charge is constant but is not reduced to its first value
    auto *pc = new TimeSeriesProperty<double>("proton_charge");
    pc->setUnits("picoCoulomb");
    for (double t = 0.0; t < 100.0; t += 1.0)
      pc->addValue(run_start + t, 1.0);
    run.addProperty(pc);
    // logs that are not time series
    run.addProperty("duration", 100.0, "seconds", true);
    run.addProperty("sample_mass", 2.5, "g", true);
    run.addProperty("run_title", std::string("pause test"), true);
    WorkspaceCreationHelper::eventWorkspace_Finalize(ew);
    const size_t numLogs = run.getProperties().size();

    auto &ads = AnalysisDataService::Instance();
    RemoveFromADS cleanup({"fblv_pause"});
    ads.addOrReplace("fblv_pause", ew);
    FilterByLogValue alg;
    alg.initialize();
    alg.setPropertyValue("InputWorkspace", "fblv_pause");
    alg.setPropertyValue("OutputWorkspace", "fblv_pause");
    alg.setPropertyValue("LogName", "pause");
    alg.setProperty("MinimumValue", 0.0);
    alg.setProperty("MaximumValue", 0.0);
    alg.setPropertyValue("LogBoundary", "Left");
    alg.execute();
    TS_ASSERT(alg.isExecuted());

    EventWorkspace_sptr outWS;
    TS_ASSERT_THROWS_NOTHING(outWS = ads.retrieveWS<EventWorkspace>("fblv_pause"));
    if (!outWS)
      return;
    TS_ASSERT_EQUALS(outWS.get(), ew.get());
    // the pulses from 0 s to 19 s and from 60 s to 79 s are kept
    TS_ASSERT_EQUALS(outWS->getNumberEvents(), 40 * 2 * outWS->getNumberHistograms());
    const auto &outRun = outWS->run();
    const auto intervals = outRun.getTimeROI().toTimeIntervals();
    TS_ASSERT_EQUALS(intervals.size(), 2);
    if (intervals.size() != 2)
      return;
    TS_ASSERT(intervals[0].start() == run_start);
    TS_ASSERT(intervals[0].stop() == run_start + 20.0);
    TS_ASSERT(intervals[1].start() == run_start + 60.0);
    TS_ASSERT(intervals[1].stop() == run_start + 80.0);
    TS_ASSERT_EQUALS(outRun.getProperties().size(), numLogs);

    // The entries inside each interval are kept, plus the entries just before and after each interval
    const std::vector<double> tempSeconds{5.0, 15.0, 25.0, 55.0, 65.0, 75.0, 85.0};
    TS_ASSERT_EQUALS(secondsFromRunStart<double>(outRun, "temp"), tempSeconds);
    TS_ASSERT_EQUALS(outRun.getTimeSeriesProperty<double>("temp")->valuesAsVector(), tempSeconds);
    // every entry of the pause log is in or next to an interval
    const std::vector<double> pauseSeconds{0.0, 20.0, 60.0, 80.0};
    TS_ASSERT_EQUALS(secondsFromRunStart<int>(outRun, "pause"), pauseSeconds);
    // a log with all values equal is reduced to its first value
    TS_ASSERT_EQUALS(secondsFromRunStart<double>(outRun, "const_temp"), std::vector<double>{5.0});
    TS_ASSERT_EQUALS(outRun.getTimeSeriesProperty<double>("const_temp")->valuesAsVector(), std::vector<double>{7.0});
    // a log with a single value is unchanged
    TS_ASSERT_EQUALS(secondsFromRunStart<std::string>(outRun, "status"), std::vector<double>{10.0});
    TS_ASSERT_EQUALS(outRun.getTimeSeriesProperty<std::string>("status")->valuesAsVector(),
                     std::vector<std::string>{"running"});
    // proton_charge is trimmed like the other logs: 0 s to 21 s and 59 s to 81 s
    std::vector<double> pcSeconds;
    for (double t = 0.0; t <= 21.0; t += 1.0)
      pcSeconds.emplace_back(t);
    for (double t = 59.0; t <= 81.0; t += 1.0)
      pcSeconds.emplace_back(t);
    TS_ASSERT_EQUALS(secondsFromRunStart<double>(outRun, "proton_charge"), pcSeconds);
    const double CURRENT_CONVERSION = 1.e-6 / 3600.;
    TS_ASSERT_DELTA(outRun.getProtonCharge() / CURRENT_CONVERSION, 40.0, 1.e-9);
    // "duration" is updated by Run::setTimeROI to the duration of the time ROI
    TS_ASSERT_EQUALS(outRun.getPropertyAsSingleValue("duration"), 40.0);
    // the other logs that are not time series are not changed
    TS_ASSERT_EQUALS(outRun.getPropertyAsSingleValue("sample_mass"), 2.5);
    TS_ASSERT_EQUALS(outRun.getProperty("run_title")->value(), "pause test");
  }

  std::size_t min_max_helper(bool useMin, bool useMax, double min, double max) {
    FilterByLogValue alg;
    alg.initialize();
    alg.setChild(true);
    alg.setProperty("InputWorkspace", createInputWS());
    alg.setProperty("OutputWorkspace", "dontmatter");
    alg.setProperty("LogName", "press");
    alg.setProperty("LogBoundary", "Left");
    if (useMin)
      alg.setProperty("MinimumValue", min);
    if (useMax)
      alg.setProperty("MaximumValue", max);

    TS_ASSERT(alg.execute());

    EventWorkspace_const_sptr outWS = alg.getProperty("OutputWorkspace");
    return outWS->getNumberEvents();
  }

  // Test that leaving one or both of MinimumValue & MaximumValue properties
  // empty does the right thing
  void test_default_min_max() {
    // Test that leaving both empty gives back an unchanged workspace
    TS_ASSERT_EQUALS(min_max_helper(false, false, 0.0, 0.0), 10000);
    // Test that setting min higher that max value in log wipes out all events
    TS_ASSERT_EQUALS(min_max_helper(true, false, 200.0, 0.0), 0);
    // Test that setting max lower that min value in log wipes out all events
    TS_ASSERT_EQUALS(min_max_helper(false, true, 0.0, -20.0), 0);
    // Test that default max on it's own works for an in-range min
    TS_ASSERT_EQUALS(min_max_helper(true, false, 70.0, 0.0), 3000);
    // Test that default min on it's own works for an in-range max
    TS_ASSERT_EQUALS(min_max_helper(false, true, 0.0, 70.0), 8000);
  }

private:
  EventWorkspace_sptr WS;
};
