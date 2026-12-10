// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/Axis.h"
#include "MantidAlgorithms/HRPDSlabCanAbsorption.h"
#include "MantidDataObjects/Workspace2D.h"
#include "MantidDataObjects/WorkspaceCreation.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidHistogramData/LinearGenerator.h"
#include "MantidIndexing/IndexInfo.h"
#include "MantidKernel/UnitFactory.h"

using namespace Mantid::Geometry;
using namespace Mantid::DataObjects;
using namespace Mantid::HistogramData;
using Mantid::API::MatrixWorkspace_sptr;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class HRPDSlabCanAbsorptionTest : public CxxTest::TestSuite {
public:
  void testName() { TS_ASSERT_EQUALS(atten.name(), "HRPDSlabCanAbsorption"); }

  void testVersion() { TS_ASSERT_EQUALS(atten.version(), 1); }

  void testInit() {
    TS_ASSERT_THROWS_NOTHING(atten.initialize());
    TS_ASSERT(atten.isInitialized());
  }

  void testExec() {
    if (!atten.isInitialized())
      atten.initialize();

    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "testInst");

    // Define a source and sample position
    builder.setSource(builder.addObjComponent(root, "moderator", V3D(0.0, 0.0, -95.0), Quat(), nullptr));
    builder.setSample(builder.addComponent(root, "samplePos"));

    // Add three detectors - one for each bank of HRPD
    builder.addDetector(root, "2101", 1, V3D(0.04528, 0.04528, -0.887693), Quat(), nullptr);
    builder.addDetector(root, "911000", 2, V3D(-1.60016, 0.770105, 0.293987), Quat(), nullptr);
    builder.addDetector(root, "10101", 3, V3D(1.98194, 0.0990971, 3.19728), Quat(), nullptr);
    Instrument_sptr const testInst = Instrument::fromBeamline(builder.build());

    auto testWS = create<Workspace2D>(testInst, Mantid::Indexing::IndexInfo(3),
                                      Histogram(BinEdges(11, LinearGenerator(0.25, 0.5)), Counts(10, 2.0)));
    // Needs to have units of wavelength
    testWS->getAxis(0)->unit() = Mantid::Kernel::UnitFactory::Instance().create("Wavelength");

    TS_ASSERT_THROWS_NOTHING(atten.setProperty<MatrixWorkspace_sptr>("InputWorkspace", std::move(testWS)));
    std::string outputWS("factors");
    TS_ASSERT_THROWS_NOTHING(atten.setPropertyValue("OutputWorkspace", outputWS));
    TS_ASSERT_THROWS_NOTHING(atten.setPropertyValue("Thickness", "1.5"));
    TS_ASSERT_THROWS_NOTHING(atten.setPropertyValue("SampleAttenuationXSection", "6.52"));
    TS_ASSERT_THROWS_NOTHING(atten.setPropertyValue("SampleScatteringXSection", "19.876"));
    TS_ASSERT_THROWS_NOTHING(atten.setPropertyValue("SampleNumberDensity", "0.0093"));
    TS_ASSERT_THROWS_NOTHING(atten.setPropertyValue("NumberOfWavelengthPoints", "3"));
    TS_ASSERT_THROWS_NOTHING(atten.setPropertyValue("ExpMethod", "Normal"));
    TS_ASSERT_THROWS_NOTHING(atten.execute());
    TS_ASSERT(atten.isExecuted());

    Mantid::API::MatrixWorkspace_sptr result;
    TS_ASSERT_THROWS_NOTHING(result = std::dynamic_pointer_cast<Mantid::API::MatrixWorkspace>(
                                 Mantid::API::AnalysisDataService::Instance().retrieve(outputWS)));
    TS_ASSERT_DELTA(result->y(0).front(), 0.7414214086, 0.0001);
    TS_ASSERT_DELTA(result->y(0)[1], 0.7234730095, 0.0001);
    TS_ASSERT_DELTA(result->y(0).back(), 0.5952857186, 0.0001);
    TS_ASSERT_DELTA(result->y(1).front(), 0.7033, 0.0001);
    TS_ASSERT_DELTA(result->y(1)[5], 0.5939, 0.0001);
    TS_ASSERT_DELTA(result->y(1).back(), 0.5192, 0.0001);
    TS_ASSERT_DELTA(result->y(2).front(), 0.7337, 0.0001);
    TS_ASSERT_DELTA(result->y(2)[5], 0.6404, 0.0001);
    TS_ASSERT_DELTA(result->y(2).back(), 0.5741, 0.0001);

    Mantid::API::AnalysisDataService::Instance().remove(outputWS);
  }

private:
  Mantid::Algorithms::HRPDSlabCanAbsorption atten;
};
