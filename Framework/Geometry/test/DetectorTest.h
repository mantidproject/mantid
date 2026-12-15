// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/IDetector.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include <cmath>
#include <cxxtest/TestSuite.h>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class DetectorTest : public CxxTest::TestSuite {
public:
  void testNameConstructor() {
    auto const det = makeDetector(0);
    TS_ASSERT_EQUALS(det->getName(), "det");
    TS_ASSERT_EQUALS(det->getID(), 0);
    TS_ASSERT(det->isParametrized());
  }

  void test_a_view_of_a_base_instrument_is_not_parametrized() {
    auto const instrument = makeInstrument(0);
    TS_ASSERT(!instrument->getDetector(0)->isParametrized());
  }

  void testDetTopology() {
    V3D center;
    auto const det = makeDetector(0);
    TSM_ASSERT_EQUALS("single detector should have rectangular topology", rect, det->getTopology(center));
  }

  void testParent() {
    auto const det = makeDetector(0);
    TS_ASSERT(det->getParent());
    TS_ASSERT_EQUALS(det->getParent()->getName(), "Parent");
  }

  void testId() {
    int id1 = 41;
    auto const det = makeDetector(id1);
    TS_ASSERT_EQUALS(det->getID(), id1);
    // The ID is that in the beamline's DetectorInfo
    TS_ASSERT_EQUALS(det->detectorInfo().detectorIDs()[det->index()], id1);
  }

  void test_moving_a_detector_moves_it_in_the_DetectorInfo() {
    auto const det = makeDetector(0);
    det->setPos(1, 2, 3);
    TS_ASSERT_EQUALS(det->detectorInfo().position(det->index()), V3D(1, 2, 3));
  }

  void testType() {
    auto const det = makeDetector(0);
    TS_ASSERT_EQUALS(det->type(), "DetectorComponent");
  }

  void testGetNumberParameter() {
    auto const det = makeDetector(0);
    TS_ASSERT_EQUALS(det->getNumberParameter("testparam").size(), 0);
  }

  void testGetPositionParameter() {
    auto const det = makeDetector(0);
    TS_ASSERT_EQUALS(det->getPositionParameter("testparam").size(), 0);
  }

  void testGetRotationParameter() {
    auto const det = makeDetector(0);
    TS_ASSERT_EQUALS(det->getRotationParameter("testparam").size(), 0);
  }

  void testCalculateSignedTwoTheta() {
    auto const det = makeDetector(0);
    V3D observer(0, 1, 0);
    V3D axis(1, 0, 0);
    double theta = det->getTwoTheta(observer, axis);
    TS_ASSERT_DELTA(1.57, theta, 0.01);
  }

  void testCalculateTwoTheta() {
    auto const det = makeDetector(0);
    V3D observer(0, 0, 0); // sample
    V3D axis(1, 0, 0);
    V3D up(0, 0, 1);

    det->setPos(1, 0, 1);
    double theta = det->getTwoTheta(observer, axis);
    double signedTheta = det->getSignedTwoTheta(observer, axis, up);

    TSM_ASSERT_EQUALS("Absolute theta values should be identical", theta, std::abs(signedTheta));
    TSM_ASSERT_LESS_THAN("Defined to give a positive theta value", 0, signedTheta);

    det->setPos(1, 0, -1); // Move the detector round 180 degrees
    theta = det->getTwoTheta(observer, axis);
    signedTheta = det->getSignedTwoTheta(observer, axis, up);

    TSM_ASSERT_EQUALS("Absolute theta values should be identical", theta, std::abs(signedTheta));
    TSM_ASSERT_LESS_THAN("Defined to give a negative theta value", signedTheta, 0);
  }

  void testCalculateTwoThetaBoundaries() {
    auto const det = makeDetector(0);
    V3D observer(0, 0, 0); // sample
    V3D axis(1, 0, 0);
    V3D up(0, 0, 1);

    det->setPos(1, 1, 0);
    double twelveOClock = det->getSignedTwoTheta(observer, axis, up);

    det->setPos(1, 0.99, 0.01);
    double justPastHour = det->getSignedTwoTheta(observer, axis, up);

    det->setPos(1, 0.99, -0.01);
    double justBeforeHour = det->getSignedTwoTheta(observer, axis, up);

    det->setPos(1, -0.99, -0.01);
    double justGoneSix = det->getSignedTwoTheta(observer, axis, up);

    TS_ASSERT(twelveOClock > 0);
    TS_ASSERT(justPastHour > 0);
    TS_ASSERT(justBeforeHour < 0);
    TS_ASSERT(justGoneSix < 0);
  }

  void test_calculate_phi() {
    auto const det = makeDetector(0);

    V3D aboveOrigin(1, 0, 0); // phi = 0
    det->setPos(aboveOrigin);
    TS_ASSERT_EQUALS(0, det->getPhi());

    V3D leftOfOrigin(0, 1, 0); // phi = pi/2
    det->setPos(leftOfOrigin);
    TS_ASSERT_EQUALS(M_PI / 2, det->getPhi());

    V3D belowOrigin(-1, 0, 0); // phi = pi
    det->setPos(belowOrigin);
    TS_ASSERT_EQUALS(M_PI, det->getPhi());

    V3D rightOfOrigin(0, -1, 0); // phi = 3pi/2
    det->setPos(rightOfOrigin);
    TS_ASSERT_EQUALS(-M_PI / 2, det->getPhi());
  }

  // Compare results with phi
  void test_calculate_phi_with_zero_offset() {
    auto const det = makeDetector(0);
    const double offset = 0;

    V3D aboveOrigin(1, 0, 0); // phi = 0
    det->setPos(aboveOrigin);
    det->getPhiOffset(offset);
    TS_ASSERT_EQUALS(std::abs(det->getPhi()), std::abs(det->getPhiOffset(offset)));

    V3D leftOfOrigin(0, 1, 0); // phi = pi/2
    det->setPos(leftOfOrigin);
    TS_ASSERT_EQUALS(std::abs(det->getPhi()), std::abs(det->getPhiOffset(offset)));

    V3D belowOrigin(-1, 0, 0); // phi = pi
    det->setPos(belowOrigin);
    TS_ASSERT_EQUALS(std::abs(det->getPhi()), std::abs(det->getPhiOffset(offset)));

    V3D rightOfOrigin(0, -1, 0); // phi = 3pi/2
    det->setPos(rightOfOrigin);
    TS_ASSERT_EQUALS(std::abs(det->getPhi()), std::abs(det->getPhiOffset(offset)));
  }

  void test_phi_offset_with_phi_greater_than_zero() {
    auto const det = makeDetector(0);
    const double offset = M_PI;

    V3D leftOfOrigin(0, 1, 0); // phi = pi/2
    det->setPos(leftOfOrigin);
    TS_ASSERT_EQUALS(offset - det->getPhi(), det->getPhiOffset(offset));
  }

  void test_phi_offset_with_phi_less_than_zero() {
    auto const det = makeDetector(0);
    const double offset = M_PI;

    V3D rightOfOrigin(0, -1, 0); // phi = -pi/2
    det->setPos(rightOfOrigin);
    TS_ASSERT_EQUALS(-(offset + det->getPhi()), det->getPhiOffset(offset));
  }

private:
  /// An instrument with a detector named det of the given ID at the origin, in an assembly named Parent
  static Instrument_sptr makeInstrument(int const id) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const parent = builder.addAssembly(root, "Parent");
    builder.addDetector(parent, "det", id, V3D(), Quat(), nullptr);
    return Instrument::fromBeamline(builder.build());
  }

  /// A writable view of that detector, as of a workspace, so that it can be moved
  static std::shared_ptr<Detector> makeDetector(int const id) {
    auto const instrument = ComponentCreationHelper::writableCopy(*makeInstrument(id));
    auto const det =
        std::const_pointer_cast<Detector>(std::dynamic_pointer_cast<const Detector>(instrument->getDetector(id)));
    TS_ASSERT(det);
    return det;
  }
};
