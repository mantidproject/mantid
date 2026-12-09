// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/AlgorithmFactory.h"
#include "MantidAPI/Axis.h"
#include "MantidCrystal/CentroidPeaks.h"
#include "MantidDataHandling/LoadInstrument.h"
#include "MantidDataObjects/EventWorkspace.h"
#include "MantidDataObjects/PeaksWorkspace.h"
#include "MantidDataObjects/WorkspaceCreation.h"
#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidFrameworkTestHelpers/FacilityHelper.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidHistogramData/LinearGenerator.h"
#include "MantidKernel/OptionalBool.h"
#include "MantidKernel/Timer.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <iomanip>
#include <random>

using namespace Mantid;
using namespace Mantid::Crystal;
using namespace Mantid::Kernel;
using namespace Mantid::API;
using namespace Mantid::DataObjects;
using namespace Mantid::DataHandling;
using namespace Mantid::Geometry;
using namespace Mantid::HistogramData;
using Mantid::Types::Core::DateAndTime;
using Mantid::Types::Event::TofEvent;

class CentroidPeaksTest : public CxxTest::TestSuite {
public:
  /** Create an EventWorkspace containing fake data
   * of single-crystal diffraction.
   *
   * @return EventWorkspace_sptr
   */
  EventWorkspace_sptr createDiffractionEventWorkspace(int numEvents) {
    FacilityHelper::ScopedFacilities loadTESTFacility("unit_testing/UnitTestFacilities.xml", "TEST");

    int numPixels = 10000;
    int numBins = 16;
    double binDelta = 10.0;
    std::mt19937 rng(1);
    std::uniform_real_distribution<double> flat(-1.0, 1.0);

    std::shared_ptr<EventWorkspace> retVal =
        create<EventWorkspace>(numPixels, BinEdges(numBins, LinearGenerator(0.0, binDelta)));

    // --------- Load the instrument -----------
    LoadInstrument *loadInst = new LoadInstrument();
    loadInst->initialize();
    loadInst->setPropertyValue("Filename", "unit_testing/MINITOPAZ_Definition.xml");
    loadInst->setProperty("Workspace", retVal);
    loadInst->setProperty("RewriteSpectraMap", Mantid::Kernel::OptionalBool(true));
    loadInst->execute();
    delete loadInst;
    // Populate the instrument parameters in this workspace - this works around
    // a bug
    retVal->populateInstrumentParameters();

    DateAndTime run_start("2010-01-01T00:00:00");

    for (int pix = 0; pix < numPixels; ++pix) {
      auto &el = retVal->getSpectrum(pix);
      // Background
      for (int i = 0; i < numBins; i++) {
        // Two events per bin
        el += TofEvent((i + 0.5) * binDelta, run_start + double(i));
        el += TofEvent((i + 0.5) * binDelta, run_start + double(i));
      }

      // Peak
      int r = static_cast<int>(
          numEvents / std::sqrt((pix / 100 - 50.5) * (pix / 100 - 50.5) + (pix % 100 - 50.5) * (pix % 100 - 50.5)));
      for (int i = 0; i < r; i++) {
        el += TofEvent(5844. + 10. * ((flat(rng) + flat(rng) + flat(rng)) * 2. - 3.), run_start + double(i));
      }
    }

    // Some sanity checks
    TS_ASSERT_EQUALS(retVal->getInstrumentName(), "MINITOPAZ");
    std::map<int, Geometry::IDetector_const_sptr> dets;
    retVal->getInstrument()->getDetectors(dets);
    TS_ASSERT_EQUALS(dets.size(), 100 * 100 + 2);

    return retVal;
  }

  /** Build a small tube instrument:
   * - one bank ("bank1")
   * - containing nTubes tubes ("tubeNNN")
   * - of nPixelsPerTube pixels ("pixelNNNN") each.
   * This follows WISH's nesting convention
   */
  Instrument_sptr createTestInstrumentTubes(int nTubes, int nPixelsPerTube) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "TestTubes");

    auto pixelShape = ComponentCreationHelper::createCappedCylinder(0.01, 0.03, V3D(0.0, -0.015, 0.0),
                                                                    V3D(0.0, 1.0, 0.0), "pixel-shape");

    auto const bankGroup = builder.addAssembly(root, "1");
    auto const bank = builder.addAssembly(bankGroup, "bank1", V3D(0.0, 0.0, 1.0));
    int detID = 1;
    for (int col = 1; col <= nTubes; ++col) {
      std::ostringstream tubeName;
      tubeName << "tube" << std::setw(3) << std::setfill('0') << col;
      auto const tube = builder.addAssembly(bank, tubeName.str(), V3D((col - 1) * 0.02, 0.0, 0.0));
      for (int row = 1; row <= nPixelsPerTube; ++row) {
        std::ostringstream pixelName;
        pixelName << "pixel" << std::setw(4) << std::setfill('0') << row;
        builder.addDetector(tube, pixelName.str(), detID, V3D(0.0, (row - 1) * 0.03, 0.0), Mantid::Kernel::Quat(),
                            pixelShape);
        ++detID;
      }
    }

    ComponentCreationHelper::addSourceToInstrument(builder, root, V3D(0.0, 0.0, -10.0), "moderator");
    ComponentCreationHelper::addSampleToInstrument(builder, root, V3D(0.0, 0.0, 0.0));
    Instrument_sptr const testInst = Instrument::fromBeamline(builder.build());

    return testInst;
  }

  void test_non_rectangular_detector() {
    const int nTubes = 2;
    const int nPixelsPerTube = 3;
    auto instrument = createTestInstrumentTubes(nTubes, nPixelsPerTube);

    const int numPixels = nTubes * nPixelsPerTube;
    const int numBins = 10;
    const double binDelta = 10.0;
    EventWorkspace_sptr ws = create<EventWorkspace>(numPixels, BinEdges(numBins, LinearGenerator(0.0, binDelta)));
    ws->setInstrument(instrument);
    ws->rebuildSpectraMapping();
    ws->getAxis(0)->setUnit("TOF");

    // The "true" peak is at tube 2 (col=2), pixel 2 (row=2), i.e. detector ID 5.
    const detid_t targetID = 5;
    const int targetBin = numBins / 2;
    for (int pix = 0; pix < numPixels; ++pix) {
      auto &el = ws->getSpectrum(pix);
      // Background in every bin, every pixel, so intensity is never zero.
      for (int i = 0; i < numBins; ++i) {
        el += TofEvent((i + 0.5) * binDelta, 0);
      }
      if (pix == targetID - 1) {
        // A strong excess at the target pixel's bin, so the centroid pulls in.
        for (int i = 0; i < 100; ++i) {
          el += TofEvent((targetBin + 0.5) * binDelta, 0);
        }
      }
    }

    MatrixWorkspace_sptr inputW = std::dynamic_pointer_cast<MatrixWorkspace>(ws);

    PeaksWorkspace_sptr peaksWS(new PeaksWorkspace());
    Peak peakObj(instrument, targetID, 2.0);
    peakObj.setRunNumber(1);
    peaksWS->addPeak(peakObj);
    AnalysisDataService::Instance().addOrReplace("GenericTubes", peaksWS);
    inputW->mutableRun().addProperty("run_number", 1);

    CentroidPeaks alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize())
    alg.setProperty("InputWorkspace", inputW);
    alg.setProperty("InPeaksWorkspace", "GenericTubes");
    alg.setProperty("OutPeaksWorkspace", "GenericTubes");
    alg.setProperty("PeakRadius", 5);
    alg.setProperty("EdgePixels", 0);
    TS_ASSERT_THROWS_NOTHING(alg.execute());
    TS_ASSERT(alg.isExecuted());

    PeaksWorkspace_sptr result;
    TS_ASSERT_THROWS_NOTHING(result = AnalysisDataService::Instance().retrieveWS<PeaksWorkspace>("GenericTubes"));
    TS_ASSERT(result);
    if (!result)
      return;
    Peak &resultPeak = result->getPeak(0);
    TS_ASSERT_EQUALS(resultPeak.getBankName(), "bank1");
    TS_ASSERT_EQUALS(resultPeak.getCol(), 2);
    TS_ASSERT_EQUALS(resultPeak.getRow(), 2);
    TS_ASSERT_EQUALS(resultPeak.getDetectorID(), targetID);

    AnalysisDataService::Instance().remove("GenericTubes");
  }

  void test_Init() {
    CentroidPeaks alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize())
    TS_ASSERT(alg.isInitialized())
  }

  void do_test_MINITOPAZ(bool ev) {
    int numEventsPer = 100;
    MatrixWorkspace_sptr inputW = createDiffractionEventWorkspace(numEventsPer);
    EventWorkspace_sptr in_ws = std::dynamic_pointer_cast<EventWorkspace>(inputW);
    inputW->getAxis(0)->setUnit("TOF");
    // Register the workspace in the data service

    // Create the peaks workspace
    PeaksWorkspace_sptr pkws(new PeaksWorkspace());
    // pkws->setName("TOPAZ");

    // Create two peaks on that particular detector
    // First peak is at edge to check EdgePixels option
    Peak PeakObj(in_ws->getInstrument(), 0, 2., V3D(1, 1, 1));
    PeakObj.setRunNumber(3007);
    pkws->addPeak(PeakObj);
    Peak PeakObj2(in_ws->getInstrument(), 5050, 2., V3D(1, 1, 1));
    PeakObj2.setRunNumber(3007);
    pkws->addPeak(PeakObj2);
    AnalysisDataService::Instance().addOrReplace("TOPAZ", pkws);

    inputW->mutableRun().addProperty("run_number", 3007);

    std::shared_ptr<Mantid::API::Algorithm> algu =
        Mantid::API::AlgorithmFactory::Instance().create(std::string("LoadIsawUB"), 1);
    algu->initialize();
    algu->setProperty<Workspace_sptr>("InputWorkspace", inputW);
    algu->setPropertyValue("Filename", "TOPAZ_3007.mat");
    algu->execute();

    if (ev) {
      std::shared_ptr<Mantid::API::Algorithm> algb =
          Mantid::API::AlgorithmFactory::Instance().create(std::string("Rebin"), 1);
      algb->initialize();
      algb->setProperty<MatrixWorkspace_sptr>("InputWorkspace", inputW);
      algb->setPropertyValue("OutputWorkspace", "RebinResult");
      algb->setPropertyValue("Params", "5760.,10.0,5920.");
      algb->setProperty("PreserveEvents", ev);
      algb->execute();
      inputW = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>("RebinResult");
    }

    CentroidPeaks alg;
    TS_ASSERT_THROWS_NOTHING(alg.initialize())
    TS_ASSERT(alg.isInitialized())
    alg.setProperty("InputWorkspace", inputW);
    alg.setProperty("InPeaksWorkspace", "TOPAZ");
    alg.setProperty("OutPeaksWorkspace", "TOPAZ");
    alg.setProperty("PeakRadius", 5);
    alg.setProperty("EdgePixels", 24);
    TS_ASSERT_THROWS_NOTHING(alg.execute();)
    TS_ASSERT(alg.isExecuted())

    PeaksWorkspace_sptr ws;
    TS_ASSERT_THROWS_NOTHING(ws = AnalysisDataService::Instance().retrieveWS<PeaksWorkspace>("TOPAZ"));
    TS_ASSERT(ws);
    if (!ws)
      return;
    Peak &peak = ws->getPeak(0);

    double row = peak.getRow();
    TS_ASSERT_DELTA(row, 50, 1.0);

    double col = peak.getCol();
    TS_ASSERT_DELTA(col, 50, 1.0);

    double tof = peak.getTOF();
    TS_ASSERT_DELTA(tof, 5814, 1.0);

    AnalysisDataService::Instance().remove("TOPAZ");
  }

  void test_MINITOPAZ() {
    do_test_MINITOPAZ(true);
    do_test_MINITOPAZ(false);
  }
};
