// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/FrameworkManager.h"
#include "MantidAlgorithms/SmoothNeighbours.h"
#include "MantidDataObjects/EventWorkspace.h"
#include "MantidFrameworkTestHelpers/FakeObjects.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"
#include "MantidTypes/Event/TofEvent.h"

#include <cxxtest/TestSuite.h>

using namespace Mantid;
using namespace Mantid::Kernel;
using namespace Mantid::API;
using namespace Mantid::DataObjects;
using namespace Mantid::Algorithms;

class SmoothNeighboursTest : public CxxTest::TestSuite {

public:
  void doTestWithNumberOfNeighbours(const std::string &WeightedSum = "Flat") {
    MatrixWorkspace_sptr inWS = WorkspaceCreationHelper::create2DWorkspaceWithFullInstrument(100, 10);

    SmoothNeighbours alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());
    alg.setProperty("InputWorkspace", inWS);
    alg.setProperty("OutputWorkspace", "testMW");
    alg.setProperty("PreserveEvents", false);
    alg.setProperty("WeightedSum", WeightedSum);
    alg.setProperty("NumberOfNeighbours", 8);
    alg.setProperty("IgnoreMaskedDetectors", true);
    alg.setProperty("Radius", 1.2);
    alg.setProperty("RadiusUnits", "NumberOfPixels");
    TS_ASSERT_THROWS_NOTHING(alg.execute());
    TS_ASSERT(alg.isExecuted());

    MatrixWorkspace_sptr outWS;
    TS_ASSERT_THROWS_NOTHING(outWS = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>("testMW"));

    // Some basic checks
    TSM_ASSERT_EQUALS("Wrong number of histograms", inWS->getNumberHistograms(), outWS->getNumberHistograms());
    TSM_ASSERT_EQUALS("Wrong number of bins", inWS->x(0).size(), outWS->x(0).size());

    // Compare the workspaces
    for (size_t wi = 0; wi < inWS->getNumberHistograms(); wi++) {
      for (size_t j = 0; j < inWS->x(0).size(); j++) {
        TS_ASSERT_DELTA(inWS->x(wi)[j], outWS->x(wi)[j], 1e-5);
      }
      // Y is the same
      for (size_t j = 0; j < inWS->y(0).size(); j++) {
        TS_ASSERT_DELTA(inWS->y(wi)[j], outWS->y(wi)[j], 1e-5);
      }
      // Error has decreased due to adding step (improved statistics)
      // Therefore the output WS has lower errors than input:
      for (size_t j = 0; j < inWS->e(0).size(); j++) {
        TS_ASSERT_LESS_THAN(outWS->e(wi)[j], inWS->e(wi)[j]);
      }
      auto inDetIDs = inWS->getSpectrum(wi).getDetectorIDs();
      auto outDetIDs = outWS->getSpectrum(wi).getDetectorIDs();
      TS_ASSERT_EQUALS(inDetIDs, outDetIDs);
    }

    AnalysisDataService::Instance().remove("testMW");
  }

  void do_test_non_uniform(EventType type, double *expectedY, const std::string &WeightedSum = "Parabolic",
                           bool PreserveEvents = true, double Radius = 0.001, bool ConvertTo2D = false,
                           int numberOfNeighbours = 8) {
    EventWorkspace_sptr in_ws = WorkspaceCreationHelper::createEventWorkspaceWithNonUniformInstrument(1, false);

    if (type == WEIGHTED) {
      in_ws *= 2.0;
      in_ws *= 0.5;
    }
    if (type == WEIGHTED_NOTIME) {
      for (size_t i = 0; i < in_ws->getNumberHistograms(); i++) {
        EventList &el = in_ws->getSpectrum(i);
        el.compressEvents(0.0, &el);
      }
    }

    // Multiply by 2 the workspace at index 4
    EventList &el = in_ws->getSpectrum(4);
    el += el;

    // Register the workspace in the data service
    AnalysisDataService::Instance().addOrReplace("SmoothNeighboursTest_input", in_ws);

    if (ConvertTo2D) {
      FrameworkManager::Instance().exec("ConvertToMatrixWorkspace", 4, "InputWorkspace", "SmoothNeighboursTest_input",
                                        "OutputWorkspace", "SmoothNeighboursTest_input");
    }

    SmoothNeighbours alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());
    alg.setRethrows(true);
    alg.setPropertyValue("InputWorkspace", "SmoothNeighboursTest_input");
    alg.setProperty("OutputWorkspace", "testEW");
    alg.setProperty("PreserveEvents", PreserveEvents);
    alg.setProperty("WeightedSum", WeightedSum);
    alg.setProperty("Radius", Radius);
    alg.setProperty("NumberOfNeighbours", numberOfNeighbours);
    alg.execute();
    TS_ASSERT(alg.isExecuted());

    if (PreserveEvents) {
      EventWorkspace_sptr ws;
      TS_ASSERT_THROWS_NOTHING(ws = AnalysisDataService::Instance().retrieveWS<EventWorkspace>("testEW"));
      TS_ASSERT(ws);
      if (!ws)
        return;
      TS_ASSERT_LESS_THAN(in_ws->getNumberEvents(), ws->getNumberEvents());
    }

    // Result workspace
    MatrixWorkspace_sptr ws;

    TS_ASSERT_THROWS_NOTHING(ws = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>("testEW"));
    TS_ASSERT(ws);
    if (!ws)
      return;

    // Compare to expected values
    TS_ASSERT_DELTA(ws->y(0)[0], expectedY[0], 1e-4);
    TS_ASSERT_DELTA(ws->y(1)[0], expectedY[1], 1e-4);
    TS_ASSERT_DELTA(ws->y(2)[0], expectedY[2], 1e-4);
    TS_ASSERT_DELTA(ws->y(3)[0], expectedY[3], 1e-4);
    TS_ASSERT_DELTA(ws->y(4)[0], expectedY[4], 1e-4);
    TS_ASSERT_DELTA(ws->y(5)[0], expectedY[5], 1e-4);
    TS_ASSERT_DELTA(ws->y(6)[0], expectedY[6], 1e-4);
    TS_ASSERT_DELTA(ws->y(7)[0], expectedY[7], 1e-4);
    TS_ASSERT_DELTA(ws->y(8)[0], expectedY[8], 1e-4);

    AnalysisDataService::Instance().remove("testEW");
  }

  void do_test_rectangular(EventType type, double *expectedY, const std::string &WeightedSum = "Parabolic",
                           bool PreserveEvents = true, bool ConvertTo2D = false) {
    // Pixels will be spaced 0.008 apart.
    EventWorkspace_sptr in_ws = WorkspaceCreationHelper::createEventWorkspaceWithFullInstrument(1, 20, false);

    if (type == WEIGHTED) {
      in_ws *= 2.0;
      in_ws *= 0.5;
    }
    if (type == WEIGHTED_NOTIME) {
      for (size_t i = 0; i < in_ws->getNumberHistograms(); i++) {
        EventList &el = in_ws->getSpectrum(i);
        el.compressEvents(0.0, &el);
      }
    }

    // Multiply by 2 the workspace at index 4
    EventList &el = in_ws->getSpectrum(4);
    el += el;

    size_t nevents0 = in_ws->getNumberEvents();

    // Register the workspace in the data service
    AnalysisDataService::Instance().addOrReplace("SmoothNeighboursTest_input", in_ws);

    if (ConvertTo2D) {
      FrameworkManager::Instance().exec("ConvertToMatrixWorkspace", 4, "InputWorkspace", "SmoothNeighboursTest_input",
                                        "OutputWorkspace", "SmoothNeighboursTest_input");
    }

    SmoothNeighbours alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());
    alg.setRethrows(true);
    alg.setPropertyValue("InputWorkspace", "SmoothNeighboursTest_input");
    alg.setProperty("OutputWorkspace", "testEW");
    alg.setProperty("PreserveEvents", PreserveEvents);
    alg.setProperty("WeightedSum", WeightedSum);
    alg.setProperty("AdjX", 1);
    alg.setProperty("AdjY", 1);
    TS_ASSERT_THROWS_NOTHING(alg.execute(););
    TS_ASSERT(alg.isExecuted());

    if (PreserveEvents) {
      EventWorkspace_sptr ws;
      TS_ASSERT_THROWS_NOTHING(ws = AnalysisDataService::Instance().retrieveWS<EventWorkspace>("testEW"));
      TS_ASSERT(ws);
      if (!ws)
        return;
      size_t nevents = ws->getNumberEvents();
      TS_ASSERT_LESS_THAN(nevents0, nevents);
    }

    // Check the values
    MatrixWorkspace_sptr ws = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>("testEW");
    TS_ASSERT(ws);
    if (!ws)
      return;

    // Compare to expected values
    TS_ASSERT_DELTA(ws->y(0)[0], expectedY[0], 1e-4);
    TS_ASSERT_DELTA(ws->y(1)[0], expectedY[1], 1e-4);
    TS_ASSERT_DELTA(ws->y(2)[0], expectedY[2], 1e-4);
    TS_ASSERT_DELTA(ws->y(3)[0], expectedY[3], 1e-4);
    TS_ASSERT_DELTA(ws->y(4)[0], expectedY[4], 1e-4);
    TS_ASSERT_DELTA(ws->y(5)[0], expectedY[5], 1e-4);
    TS_ASSERT_DELTA(ws->y(6)[0], expectedY[6], 1e-4);
    TS_ASSERT_DELTA(ws->y(7)[0], expectedY[7], 1e-4);
    TS_ASSERT_DELTA(ws->y(8)[0], expectedY[8], 1e-4);

    AnalysisDataService::Instance().remove("testEW");
  }

  /*
   * Start test Radius Filter.
   */
  void testRadiusThrowsIfNegativeCutoff() { TS_ASSERT_THROWS(RadiusFilter(-1), const std::invalid_argument &); }

  void testRadiusFiltering() {
    SpectraDistanceMap input;
    input[0] = V3D(1, 0, 0);
    input[1] = V3D(2, 0, 0);
    input[3] = V3D(3, 0, 0);

    RadiusFilter filter(2);
    SpectraDistanceMap product = filter.apply(input);

    TSM_ASSERT_EQUALS("Should have kept all but one of the inputs", 2, product.size());
    TS_ASSERT_EQUALS(1, input[0][0]);
    TS_ASSERT_EQUALS(2, input[1][0]);
  }

  /*
   * End test radius filter
   */

  void testNoNMatrixWorkspaceInputNotAccepted() {
    SmoothNeighbours alg;
    alg.initialize();
    TSM_ASSERT_THROWS("Input workspace must be a subclass of MatrixWorkspace",
                      alg.setProperty("InputWorkspace", std::make_shared<FakeWorkspace>()),
                      const std::invalid_argument &);
  }

  void testWithUnsignedNumberOfNeighbours() {
    SmoothNeighbours alg;
    alg.initialize();
    TSM_ASSERT_THROWS("Cannot have number of neighbours < 1", alg.setProperty("NumberOfNeighbours", -1),
                      const std::invalid_argument &);
  }

  void testWithNonIntegerNumberOfNeighbours() {
    SmoothNeighbours alg;
    alg.initialize();
    TSM_ASSERT_THROWS("Cannot have non-integer number of neighbours", alg.setProperty("NumberOfNeighbours", 1.1),
                      const std::invalid_argument &);
  }

  void testWithValidNumberOfNeighbours() {
    SmoothNeighbours alg;
    alg.initialize();
    TSM_ASSERT_THROWS_NOTHING("A single neighbour is valid", alg.setProperty("NumberOfNeighbours", 1));
    int value = alg.getProperty("NumberOfNeighbours");
    TS_ASSERT_EQUALS(1, value);
  }

  void testWithNumberOfNeighboursAndFlatWeighting() { doTestWithNumberOfNeighbours("Flat"); }

  void testWithNumberOfNeighboursAndLinearWeighting() { doTestWithNumberOfNeighbours("Linear"); }

  void testWithNumberOfNeighboursAndParabolictWeighting() { doTestWithNumberOfNeighbours("Parabolic"); }

  void testWithNumberOfNeighboursAndGaussianWeighting() { doTestWithNumberOfNeighbours("Gaussian"); }

  void test_event_WEIGHTED() {
    double expectedY[9] = {2, 2, 2, 2.3636, 2.5454, 2.3636, 2, 2, 2};
    do_test_rectangular(WEIGHTED, expectedY);
  }

  void test_event_WEIGHTED_NOTIME() {
    double expectedY[9] = {2, 2, 2, 2.3636, 2.5454, 2.3636, 2, 2, 2};
    do_test_rectangular(WEIGHTED_NOTIME, expectedY);
  }

  void test_event_dont_PreserveEvents() {
    double expectedY[9] = {2, 2, 2, 2.3636, 2.5454, 2.3636, 2, 2, 2};
    do_test_rectangular(TOF, expectedY, "Parabolic");
  }

  void test_event() {
    double expectedY[9] = {2, 2, 2, 2.3636, 2.5454, 2.3636, 2, 2, 2};
    do_test_rectangular(TOF, expectedY);
  }

  void test_event_no_WeightedSum() {
    double expectedY[9] = {2, 2, 2, 2.3333, 2.3333, 2.3333, 2, 2, 2};
    do_test_rectangular(TOF, expectedY, "Flat", true /*PreserveEvents*/);
  }

  void test_event_Radius_no_WeightedSum() {
    double expectedY[9] = {2.5, 2.3333, 2.5, 2.3333, 2.2222, 2.3333, 2.5, 2.3333, 2.5};
    do_test_non_uniform(TOF, expectedY, "Flat", true /*PreserveEvents*/, 0.009 /* Radius */);
  }

  void test_event_Radius_WeightedSum() {
    double expectedY[9] = {2.2038, 2.3218, 2.2038, 2.3218, 2.5501, 2.3218, 2.2038, 2.3218, 2.2038};
    do_test_non_uniform(TOF, expectedY, "Linear", true /*PreserveEvents*/, 0.009 /* Radius */);
  }

  void test_workspace2D() {
    double expectedY[9] = {2, 2, 2, 2.3636, 2.5454, 2.3636, 2, 2, 2};
    do_test_rectangular(TOF, expectedY, "Parabolic", false /*PreserveEvents*/, true /*Convert2D*/);
  }

  void test_workspace2D_no_WeightedSum() {
    double expectedY[9] = {2, 2, 2, 2.3333, 2.3333, 2.3333, 2, 2, 2};
    do_test_rectangular(TOF, expectedY, "Flat", false /*PreserveEvents*/, true /*Convert2D*/);
  }

  void test_workspace2D_Radius_no_WeightedSum() {
    double expectedY[9] = {2.5, 2.3333, 2.5, 2.3333, 2.2222, 2.3333, 2.5, 2.3333, 2.5};
    do_test_non_uniform(TOF, expectedY, "Flat", false /*PreserveEvents*/, 0.009 /* Radius */, true /*Convert2D*/);
  }

  void test_workspace2D_Radius_WeightedSum() {
    double expectedY[9] = {2.2038, 2.3218, 2.2038, 2.3218, 2.5501, 2.3218, 2.2038, 2.3218, 2.2038};
    do_test_non_uniform(TOF, expectedY, "Linear", false /*PreserveEvents*/, 0.009 /* Radius */, true /*Convert2D*/);
  }

  void test_smoothing_without_expansion_preserves_intensity_centre() { check_intensity_centre(false); }

  void test_smoothing_with_expansion_preserves_intensity_centre() { check_intensity_centre(true); }

  void test_event_smoothing_without_expansion_preserves_intensity_centre() { check_intensity_centre(false, true); }

  void test_event_smoothing_with_expansion_preserves_intensity_centre() { check_intensity_centre(true, true); }

  void check_intensity_centre(const bool expand, const bool events = false) {
    MatrixWorkspace_sptr input;
    if (events) {
      auto eventInput = WorkspaceCreationHelper::createEventWorkspaceWithFullInstrument(1, 5);
      eventInput->getSpectrum(12).addEventQuickly(Types::Event::TofEvent(0.5));
      input = eventInput;
    } else {
      input = WorkspaceCreationHelper::create2DWorkspaceWithRectangularInstrument(1, 5, 1);
      for (size_t i = 0; i < input->getNumberHistograms(); ++i) {
        input->mutableY(i)[0] = 0.0;
        input->mutableE(i)[0] = 0.0;
      }
      input->mutableY(12)[0] = 1.0;
      input->mutableE(12)[0] = 1.0;
    }

    SmoothNeighbours alg;
    alg.initialize();
    alg.setChild(true);
    alg.setRethrows(true);
    alg.setProperty("InputWorkspace", input);
    alg.setPropertyValue("OutputWorkspace", "unused");
    alg.setProperty("PreserveEvents", events);
    alg.setProperty("ExpandSumAllPixels", expand);
    TS_ASSERT(alg.execute());
    MatrixWorkspace_sptr output = alg.getProperty("OutputWorkspace");

    TS_ASSERT_EQUALS(output->getNumberHistograms(), 25);
    // Event weights are stored as floats.
    const double tolerance = events ? 1e-8 : 1e-12;
    for (size_t x = 0; x < 5; ++x) {
      for (size_t y = 0; y < 5; ++y) {
        const size_t wi = x * 5 + y;
        const double expected = (x >= 1 && x <= 3 && y >= 1 && y <= 3) ? 1.0 / 9.0 : 0.0;
        TS_ASSERT_DELTA(output->y(wi)[0], expected, tolerance);
        TS_ASSERT_DELTA(output->e(wi)[0], expected, tolerance);
        TS_ASSERT_EQUALS(output->getSpectrum(wi).getDetectorIDs(), input->getSpectrum(wi).getDetectorIDs());
      }
    }
  }

  void test_nonuniform_smoothing_expansion_preserves_intensities() {
    auto input = WorkspaceCreationHelper::create2DWorkspaceWithFullInstrument(25, 1);
    for (size_t i = 0; i < input->getNumberHistograms(); ++i) {
      input->mutableY(i)[0] = i == 12 ? 1.0 : 0.0;
      input->mutableE(i)[0] = i == 12 ? 1.0 : 0.0;
    }

    SmoothNeighbours alg;
    alg.initialize();
    alg.setChild(true);
    alg.setRethrows(true);
    alg.setProperty("InputWorkspace", input);
    alg.setPropertyValue("OutputWorkspace", "unused");
    alg.setProperty("RadiusUnits", "NumberOfPixels");
    alg.setProperty("Radius", 2.0);
    TS_ASSERT(alg.execute());
    MatrixWorkspace_sptr unexpanded = alg.getProperty("OutputWorkspace");
    alg.setProperty("ExpandSumAllPixels", true);
    TS_ASSERT(alg.execute());
    MatrixWorkspace_sptr expanded = alg.getProperty("OutputWorkspace");

    TS_ASSERT_LESS_THAN(0.0, unexpanded->y(12)[0]);
    TS_ASSERT_EQUALS(expanded->getNumberHistograms(), input->getNumberHistograms());
    for (size_t wi = 0; wi < input->getNumberHistograms(); ++wi) {
      TS_ASSERT_EQUALS(unexpanded->getSpectrum(wi).getDetectorIDs(), input->getSpectrum(wi).getDetectorIDs());
      TS_ASSERT_DELTA(expanded->y(wi)[0], unexpanded->y(wi)[0], 1e-12);
      TS_ASSERT_DELTA(expanded->e(wi)[0], unexpanded->e(wi)[0], 1e-12);
      TS_ASSERT_EQUALS(expanded->getSpectrum(wi).getDetectorIDs(), input->getSpectrum(wi).getDetectorIDs());
    }
  }

  void test_summed_groups_are_expanded_to_their_pixels() {
    auto input = WorkspaceCreationHelper::create2DWorkspaceWithRectangularInstrument(1, 6, 1);
    for (size_t i = 0; i < input->getNumberHistograms(); ++i) {
      input->mutableY(i)[0] = 0.0;
      input->mutableE(i)[0] = 0.0;
    }
    input->mutableY(14)[0] = 1.0;
    input->mutableE(14)[0] = 1.0;

    SmoothNeighbours alg;
    alg.initialize();
    alg.setChild(true);
    alg.setRethrows(true);
    alg.setProperty("InputWorkspace", input);
    alg.setPropertyValue("OutputWorkspace", "unused");
    alg.setProperty("SumPixelsX", 2);
    alg.setProperty("SumPixelsY", 2);
    alg.setProperty("ExpandSumAllPixels", true);
    TS_ASSERT(alg.execute());
    MatrixWorkspace_sptr output = alg.getProperty("OutputWorkspace");

    TS_ASSERT_EQUALS(output->getNumberHistograms(), 36);
    for (size_t x = 0; x < 6; ++x) {
      for (size_t y = 0; y < 6; ++y) {
        const size_t wi = x * 6 + y;
        const double expected = (x >= 2 && x <= 3 && y >= 2 && y <= 3) ? 0.25 : 0.0;
        TS_ASSERT_DELTA(output->y(wi)[0], expected, 1e-12);
        TS_ASSERT_DELTA(output->e(wi)[0], expected, 1e-12);
        TS_ASSERT_EQUALS(output->getSpectrum(wi).getDetectorIDs(), input->getSpectrum(wi).getDetectorIDs());
      }
    }
  }

  void test_summed_groups_without_expansion_keep_grouped_detector_ids() {
    auto input = WorkspaceCreationHelper::create2DWorkspaceWithRectangularInstrument(1, 6, 1);
    SmoothNeighbours alg;
    alg.initialize();
    alg.setChild(true);
    alg.setRethrows(true);
    alg.setProperty("InputWorkspace", input);
    alg.setPropertyValue("OutputWorkspace", "unused");
    alg.setProperty("SumPixelsX", 2);
    alg.setProperty("SumPixelsY", 2);
    TS_ASSERT(alg.execute());
    MatrixWorkspace_sptr output = alg.getProperty("OutputWorkspace");

    TS_ASSERT_EQUALS(output->getNumberHistograms(), 9);
    for (size_t x = 0; x < 3; ++x) {
      for (size_t y = 0; y < 3; ++y) {
        std::set<detid_t> expected;
        for (size_t dx = 0; dx < 2; ++dx) {
          for (size_t dy = 0; dy < 2; ++dy) {
            const auto &ids = input->getSpectrum((2 * x + dx) * 6 + 2 * y + dy).getDetectorIDs();
            expected.insert(ids.begin(), ids.end());
          }
        }
        TS_ASSERT_EQUALS(output->getSpectrum(x * 3 + y).getDetectorIDs(), expected);
      }
    }
  }

  void test_properties_in_no_group() {
    SmoothNeighbours alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());

    // No Group
    Property *propWeightedSum = alg.getProperty("WeightedSum");
    Property *propIgnoreMaskedDetectors = alg.getProperty("IgnoreMaskedDetectors");
    Property *propSigma = alg.getProperty("Sigma");

    TS_ASSERT_EQUALS("", propWeightedSum->getGroup());
    TS_ASSERT_EQUALS("", propIgnoreMaskedDetectors->getGroup());
    TS_ASSERT_EQUALS("", propSigma->getGroup());
  }

  void test_properties_in_nonuniform_group() {
    SmoothNeighbours alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());

    // NonUniform detector arrangement group
    Property *propNumberOfNeighbours = alg.getProperty("NumberOfNeighbours");
    Property *propRadius = alg.getProperty("Radius");
    Property *propRadiusUnits = alg.getProperty("RadiusUnits");
    Property *propSumNumberOfNeighbours = alg.getProperty("SumNumberOfNeighbours");

    TS_ASSERT_EQUALS("NonUniform Detectors", propNumberOfNeighbours->getGroup());
    TS_ASSERT_EQUALS("NonUniform Detectors", propRadius->getGroup());
    TS_ASSERT_EQUALS("NonUniform Detectors", propRadiusUnits->getGroup());
    TS_ASSERT_EQUALS("NonUniform Detectors", propSumNumberOfNeighbours->getGroup());
  }

  void test_properties_in_rectangular_group() {
    SmoothNeighbours alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());

    // Uniform detector arrangement group
    Property *propAdjX = alg.getProperty("AdjX");
    Property *propAdjY = alg.getProperty("AdjY");
    Property *propSumPixelsX = alg.getProperty("SumPixelsX");
    Property *propSumPixelsY = alg.getProperty("SumPixelsY");
    Property *propZeroEdgePixels = alg.getProperty("ZeroEdgePixels");

    TS_ASSERT_EQUALS("Rectangular Detectors", propAdjX->getGroup());
    TS_ASSERT_EQUALS("Rectangular Detectors", propAdjY->getGroup());
    TS_ASSERT_EQUALS("Rectangular Detectors", propSumPixelsX->getGroup());
    TS_ASSERT_EQUALS("Rectangular Detectors", propSumPixelsY->getGroup());
    TS_ASSERT_EQUALS("Rectangular Detectors", propZeroEdgePixels->getGroup());
  }
};

class SmoothNeighboursTestPerformance : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static SmoothNeighboursTestPerformance *createSuite() { return new SmoothNeighboursTestPerformance(); }
  static void destroySuite(SmoothNeighboursTestPerformance *suite) {
    AnalysisDataService::Instance().clear();
    delete suite;
  }
  SmoothNeighboursTestPerformance() { FrameworkManager::Instance(); }

  void setUp() override { inWS = WorkspaceCreationHelper::create2DWorkspaceWithFullInstrument(500, 10); }

  void testNeighboursAndFlatWeighting() {
    // Test with number of neighbours and flat weighting

    SmoothNeighbours alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());
    alg.setProperty("InputWorkspace", inWS);
    alg.setProperty("OutputWorkspace", "testMW");
    alg.setProperty("PreserveEvents", false);
    alg.setProperty("WeightedSum", "Flat");
    alg.setProperty("NumberOfNeighbours", 200);
    alg.setProperty("IgnoreMaskedDetectors", true);
    alg.setProperty("Radius", 10.0);
    alg.setProperty("RadiusUnits", "NumberOfPixels");
    alg.execute();
  }

private:
  MatrixWorkspace_sptr inWS;
};
