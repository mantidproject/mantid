// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidAPI/Algorithm.h"
#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/FrameworkManager.h"
#include "MantidAPI/Workspace.h"
#include "MantidDataHandling/MoveInstrumentComponent.h"
#include "MantidDataObjects/Workspace2D.h"
#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidKernel/Exception.h"
#include <vector>

using namespace Mantid::API;
using namespace Mantid::Kernel;
using namespace Mantid::Geometry;
using namespace Mantid::DataHandling;
using namespace Mantid::DataObjects;

class MoveInstrumentComponentTest : public CxxTest::TestSuite {
public:
  static MoveInstrumentComponentTest *createSuite() { return new MoveInstrumentComponentTest(); }
  static void destroySuite(MoveInstrumentComponentTest *suite) { delete suite; }

  MoveInstrumentComponentTest() {
    // initialise framework manager to allow logging
    // Mantid::API::FrameworkManager::Instance().initialize();

    wsName = "tst";
    instrument = createInstrument(false);

    WS.reset(new Workspace2D());
    WS->setInstrument(instrument);
    AnalysisDataService::Instance().add(wsName, WS);
  }
  void testRelative() {
    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("DetectorID", std::to_string(det_id));
    mover.setPropertyValue("X", "10");
    mover.setPropertyValue("Y", "20");
    mover.setPropertyValue("Z", "30");
    mover.execute();

    V3D expectedPos = det1Pos + V3D(10, 20, 30);
    checkExpectedDetectorPosition(expectedPos);
  }

  void testAbsolute() {
    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("DetectorID", std::to_string(det_id));
    mover.setPropertyValue("X", "10");
    mover.setPropertyValue("Y", "20");
    mover.setPropertyValue("Z", "30");
    mover.setPropertyValue("RelativePosition", "0");
    mover.execute();

    V3D expectedPos = V3D(10, 20, 30);
    checkExpectedDetectorPosition(expectedPos);
  }

  void testMoveByName() {
    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("ComponentName", det_name);
    mover.setPropertyValue("X", "10");
    mover.setPropertyValue("Y", "20");
    mover.setPropertyValue("Z", "30");
    mover.setPropertyValue("RelativePosition", "0");
    mover.execute();

    V3D expectedPos = V3D(10, 20, 30);
    checkExpectedDetectorPosition(expectedPos);
  }

  void testMoveByFullName() {
    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("ComponentName", (bank_name + "/" + det_name));
    mover.setPropertyValue("X", "10");
    mover.setPropertyValue("Y", "20");
    mover.setPropertyValue("Z", "30");
    mover.setPropertyValue("RelativePosition", "0");
    mover.execute();

    V3D expectedPos = V3D(10, 20, 30);
    checkExpectedDetectorPosition(expectedPos);
  }

  void testMoveByUnknownNameThrows() {
    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setRethrows(true);
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("ComponentName", bank_name + "/nonexistent");
    TS_ASSERT_THROWS(mover.execute(), std::runtime_error const &);
  }

  void testMoveByUnknownDetectorIDThrows() {
    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setRethrows(true);
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("DetectorID", "999999");
    TS_ASSERT_THROWS(mover.execute(), std::runtime_error const &);
  }

  void testMoveDetectorInStructuredBankIgnoredByDefault() {
    setupInstrumentWithRectangularDetector();

    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("DetectorID", std::to_string(det_id));
    mover.setPropertyValue("X", "10");
    mover.setPropertyValue("Y", "20");
    mover.setPropertyValue("Z", "30");
    mover.execute();

    V3D expectedPos = det1Pos;
    checkExpectedDetectorPosition(expectedPos);
  }

  void testMoveDetectorInStructuredBank() {
    setupInstrumentWithRectangularDetector();

    MoveInstrumentComponent mover;
    mover.initialize();
    mover.setPropertyValue("Workspace", wsName);
    mover.setPropertyValue("DetectorID", std::to_string(det_id));
    mover.setPropertyValue("X", "10");
    mover.setPropertyValue("Y", "20");
    mover.setPropertyValue("Z", "30");
    mover.setPropertyValue("RelativePosition", "0");
    mover.setPropertyValue("MoveFixedDetectors", "1");
    mover.execute();

    V3D expectedPos = V3D(10, 20, 30);
    checkExpectedDetectorPosition(expectedPos);
  }

private:
  std::string wsName;
  V3D det1Pos;
  const int det_id = 1;
  const std::string det_name = "det1";
  const std::string bank_name = "bank";
  std::shared_ptr<Instrument> instrument;
  MatrixWorkspace_sptr WS;

  void setupInstrumentWithRectangularDetector() {
    instrument = createInstrument(true);
    WS->setInstrument(instrument);
  }

  /// An instrument with a bank holding one detector, or with a rectangular bank of one pixel
  std::shared_ptr<Instrument> createInstrument(bool const rectangular) {
    Quat q(0.9, 0, 0, 0.2);
    q.normalize();
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "");
    if (rectangular) {
      ComponentCreationHelper::addRectangularBank(builder, root, det_id, 1, 0.008, "rectangular_detector",
                                                  V3D(1., 0, 1.), q);
    } else {
      auto const bank = builder.addAssembly(root, bank_name, V3D(1., 0, 1.), q);
      builder.addDetector(bank, det_name, det_id, V3D(1.0, 0.0, 0.0), Quat(), nullptr);
    }
    std::shared_ptr<Instrument> result = Instrument::fromBeamline(builder.build());
    det1Pos = result->getDetector(det_id)->getPos();
    return result;
  }

  void checkExpectedDetectorPosition(const V3D &expectedPos) {
    IComponent_const_sptr det = WS->getInstrument()->getDetector(det_id);
    TS_ASSERT_EQUALS(det->getPos(), expectedPos)
  }
};
