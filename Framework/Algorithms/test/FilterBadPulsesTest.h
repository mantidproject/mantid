// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/AlgorithmManager.h"
#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/Run.h"
#include "MantidAlgorithms/FilterBadPulses.h"
#include "MantidDataObjects/EventWorkspace.h"
#include "MantidDataObjects/WorkspaceCreation.h"
#include "MantidKernel/TimeROI.h"
#include <cxxtest/TestSuite.h>
#include <string>
#include <utility>
#include <vector>

using namespace Mantid::API;
using namespace Mantid::Algorithms;
using namespace Mantid::DataObjects;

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

class FilterBadPulsesTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static FilterBadPulsesTest *createSuite() { return new FilterBadPulsesTest(); }
  static void destroySuite(FilterBadPulsesTest *suite) { delete suite; }

  FilterBadPulsesTest() : inputWS("testInput"), outputWS("testOutput") {}

  void testInit() {
    TS_ASSERT_THROWS_NOTHING(alg.initialize());
    TS_ASSERT(alg.isInitialized());
  }

  void setUp_Event() { loadEvents(inputWS); }

  void loadEvents(const std::string &name) {
    auto loader = AlgorithmManager::Instance().create("LoadEventNexus");
    loader->initialize();
    loader->setPropertyValue("Filename", "CNCS_7860_event.nxs");
    loader->setPropertyValue("OutputWorkspace", name);
    loader->execute();
    TS_ASSERT(loader->isExecuted());
  }

  void testExec() {
    // Retrieve Workspace
    this->setUp_Event();
    WS = AnalysisDataService::Instance().retrieveWS<EventWorkspace>(inputWS);
    TS_ASSERT(WS); // workspace is loaded

    // DEBUG: remove these lines
    auto l0 = WS->run().getProperty("proton_charge");
    std::string s0 = l0->units();
    auto tempWS = Mantid::DataObjects::create<EventWorkspace>(*WS);
    auto l1 = tempWS->run().getProperty("proton_charge");
    std::string s1 = l1->units();
    auto l2 = tempWS->mutableRun().getProperty("proton_charge");
    std::string s2 = l2->units();

    size_t start_num_events = WS->getNumberEvents();
    double start_proton_charge = WS->run().getProtonCharge();
    size_t num_sample_logs = WS->run().getProperties().size();
    TS_ASSERT_EQUALS(start_num_events, 112266);
    TS_ASSERT_DELTA(start_proton_charge, 26.4589, 0.0001);
    alg.setPropertyValue("InputWorkspace", inputWS);
    alg.setPropertyValue("OutputWorkspace", outputWS);
    alg.execute();
    TS_ASSERT(alg.isExecuted());

    // Retrieve Workspace changed
    EventWorkspace_sptr outWS;
    outWS = AnalysisDataService::Instance().retrieveWS<EventWorkspace>(outputWS);
    TS_ASSERT(outWS); // workspace is loaded

    // Things that haven't changed
    TS_ASSERT_EQUALS(outWS->blocksize(), WS->blocksize());
    TS_ASSERT_EQUALS(outWS->getNumberHistograms(), WS->getNumberHistograms());

    // There should be some events
    TS_ASSERT_LESS_THAN(0, outWS->getNumberEvents());

    TS_ASSERT_LESS_THAN(outWS->getNumberEvents(), start_num_events);
    TS_ASSERT_DELTA(outWS->getNumberEvents(), 83434, 100);

    // Proton charge is lower
    TS_ASSERT_EQUALS(outWS->run().getProperties().size(), num_sample_logs);
    TS_ASSERT_DELTA(outWS->run().getProtonCharge(), 20.576, 0.001);

    AnalysisDataService::Instance().remove(inputWS);
    AnalysisDataService::Instance().remove(outputWS);
  }

  void test_inPlace_matches_copy() {
    auto &ads = AnalysisDataService::Instance();
    const std::string inPlaceName("filterBadPulsesInPlace"), copyInputName("filterBadPulsesCopyInput"),
        copyOutputName("filterBadPulsesCopyOutput");
    RemoveFromADS cleanup({inPlaceName, copyInputName, copyOutputName});
    this->loadEvents(inPlaceName);
    auto inPlaceInput = ads.retrieveWS<EventWorkspace>(inPlaceName);
    // the copy run starts from a clone of the loaded workspace, so the file is read once
    ads.addOrReplace(copyInputName, EventWorkspace_sptr(inPlaceInput->clone()));
    const size_t startNumEvents = inPlaceInput->getNumberEvents();

    FilterBadPulses inPlaceAlg;
    inPlaceAlg.initialize();
    inPlaceAlg.setPropertyValue("InputWorkspace", inPlaceName);
    inPlaceAlg.setPropertyValue("OutputWorkspace", inPlaceName);
    TS_ASSERT_THROWS_NOTHING(inPlaceAlg.execute());
    TS_ASSERT(inPlaceAlg.isExecuted());
    FilterBadPulses copyAlg;
    copyAlg.initialize();
    copyAlg.setPropertyValue("InputWorkspace", copyInputName);
    copyAlg.setPropertyValue("OutputWorkspace", copyOutputName);
    TS_ASSERT_THROWS_NOTHING(copyAlg.execute());
    TS_ASSERT(copyAlg.isExecuted());

    EventWorkspace_sptr inPlaceOutput, copyOutput;
    TS_ASSERT_THROWS_NOTHING(inPlaceOutput = ads.retrieveWS<EventWorkspace>(inPlaceName));
    TS_ASSERT_THROWS_NOTHING(copyOutput = ads.retrieveWS<EventWorkspace>(copyOutputName));
    if (!inPlaceOutput || !copyOutput)
      return;
    // the events are filtered in the input workspace itself
    TS_ASSERT_EQUALS(inPlaceOutput.get(), inPlaceInput.get());
    TS_ASSERT_LESS_THAN(inPlaceOutput->getNumberEvents(), startNumEvents);
    // the result is the same as the one written to a new workspace
    TS_ASSERT_EQUALS(inPlaceOutput->getNumberEvents(), copyOutput->getNumberEvents());
    TS_ASSERT(inPlaceOutput->run().getTimeROI() == copyOutput->run().getTimeROI());
    TS_ASSERT_EQUALS(inPlaceOutput->run().getProtonCharge(), copyOutput->run().getProtonCharge());
    const auto &inPlaceLogs = inPlaceOutput->run().getProperties();
    TS_ASSERT_EQUALS(inPlaceLogs.size(), copyOutput->run().getProperties().size());
    for (const auto *log : inPlaceLogs) {
      TSM_ASSERT(log->name(), copyOutput->run().hasProperty(log->name()));
      TSM_ASSERT_EQUALS(log->name(), log->value(), copyOutput->run().getProperty(log->name())->value());
    }
  }

private:
  std::string inputWS;
  std::string outputWS;
  FilterBadPulses alg;
  EventWorkspace_sptr WS;
};
