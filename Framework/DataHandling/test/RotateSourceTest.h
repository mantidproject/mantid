// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidAPI/AlgorithmManager.h"
#include "MantidAPI/FrameworkManager.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/ReferenceFrame.h"
#include "MantidKernel/V3D.h"

using namespace Mantid::API;
using namespace Mantid::DataObjects;
using namespace Mantid::Geometry;
using namespace Mantid::Kernel;

class RotateSourceTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static RotateSourceTest *createSuite() { return new RotateSourceTest(); }
  static void destroySuite(RotateSourceTest *suite) { delete suite; }

  void testInit() {
    IAlgorithm_sptr alg = AlgorithmManager::Instance().create("RotateSource");
    alg->initialize();
    TS_ASSERT(alg->isInitialized())
  }

  void testRotateClockwise() {

    // The instrument
    Instrument_sptr const instr = makeInstrument(Left, V3D(0, 0, 1), V3D(0, 0, 0));

    // The workspace
    auto ws = WorkspaceCreationHelper::create2DWorkspace123(1, 1);
    ws->setInstrument(instr);
    // The angle
    double theta = 90.;

    auto alg = AlgorithmManager::Instance().create("RotateSource");
    alg->setChild(true);
    alg->setProperty("Workspace", ws);
    alg->setProperty("Angle", theta);

    TS_ASSERT_THROWS_NOTHING(alg->execute());

    auto newPos = ws->getInstrument()->getSource()->getPos();

    TS_ASSERT_DELTA(newPos.X(), 0.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Y(), 1.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Z(), 0.0, 1E-5);
  }

  void testRotateCounterClockwise() {

    // The instrument
    Instrument_sptr const instr = makeInstrument(Left, V3D(0, 0, 1), V3D(0, 0, 0));

    // The workspace
    auto ws = WorkspaceCreationHelper::create2DWorkspace123(1, 1);
    ws->setInstrument(instr);
    // The angle
    double theta = -90.;

    auto alg = AlgorithmManager::Instance().create("RotateSource");
    alg->setChild(true);
    alg->setProperty("Workspace", ws);
    alg->setProperty("Angle", theta);

    TS_ASSERT_THROWS_NOTHING(alg->execute());

    auto newPos = ws->getInstrument()->getSource()->getPos();

    TS_ASSERT_DELTA(newPos.X(), 0.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Y(), -1.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Z(), 0.0, 1E-5);
  }

  void testRotateClockwiseSampleAt001() {

    // The instrument
    Instrument_sptr const instr = makeInstrument(Right, V3D(0, 0, 2), V3D(0, 0, 1));

    // The workspace
    auto ws = WorkspaceCreationHelper::create2DWorkspace123(1, 1);
    ws->setInstrument(instr);
    // The angle
    double theta = 90.;

    auto alg = AlgorithmManager::Instance().create("RotateSource");
    alg->setChild(true);
    alg->setProperty("Workspace", ws);
    alg->setProperty("Angle", theta);

    TS_ASSERT_THROWS_NOTHING(alg->execute());

    auto newPos = ws->getInstrument()->getSource()->getPos();

    TS_ASSERT_DELTA(newPos.X(), 0.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Y(), -1.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Z(), 1.0, 1E-5);
  }

  void testRotateClockwiseSampleAt111() {

    // The instrument
    Instrument_sptr const instr = makeInstrument(Right, V3D(1, 1, 2), V3D(1, 1, 1));

    // The workspace
    auto ws = WorkspaceCreationHelper::create2DWorkspace123(1, 1);
    ws->setInstrument(instr);
    // The angle
    double theta = 90.;

    auto alg = AlgorithmManager::Instance().create("RotateSource");
    alg->setChild(true);
    alg->setProperty("Workspace", ws);
    alg->setProperty("Angle", theta);

    TS_ASSERT_THROWS_NOTHING(alg->execute());

    auto newPos = ws->getInstrument()->getSource()->getPos();

    TS_ASSERT_DELTA(newPos.X(), 1.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Y(), 0.0, 1E-5);
    TS_ASSERT_DELTA(newPos.Z(), 1.0, 1E-5);
  }

private:
  /// An instrument with a source and a sample, in a frame with Y up and Z along the beam
  static Instrument_sptr makeInstrument(Handedness const handedness, V3D const &sourcePos, V3D const &samplePos) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "");
    builder.setReferenceFrame(std::make_shared<ReferenceFrame>(Y, Z, handedness, ""));
    builder.setSource(builder.addObjComponent(root, "source", sourcePos, Quat(), nullptr));
    builder.setSample(builder.addComponent(root, "sample", samplePos));
    return Instrument::fromBeamline(builder.build());
  }
};
