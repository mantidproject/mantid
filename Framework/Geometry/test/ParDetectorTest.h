// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include <cxxtest/TestSuite.h>

using namespace Mantid::Geometry;

class ParDetectorTest : public CxxTest::TestSuite {
public:
  void testNameConstructor() {
    // A parametrized detector is a view of a beamline, so the detector sits in an instrument, which is its parent
    auto const [instrument, det, beamline] = attachedDetector("det1", 0);
    std::shared_ptr<Detector> pdet(det->cloneParameterized(beamline));

    TS_ASSERT_EQUALS(pdet->getName(), "det1");
    TS_ASSERT(pdet->getParent());
    TS_ASSERT_EQUALS(pdet->getParent()->getName(), "Instrument");
    TS_ASSERT_EQUALS(pdet->getID(), 0);
  }

  void testNameParentConstructor() {
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const parent = new CompAssembly("Parent");
    instrument->add(parent);
    auto *const det = new Detector("det1", 0, parent);
    parent->add(det);
    instrument->markAsDetector(det);
    auto const beamline = instrument->makeOwnedBeamline();
    std::shared_ptr<Detector> pdet(det->cloneParameterized(beamline));

    TS_ASSERT_EQUALS(pdet->getName(), "det1");
    TS_ASSERT(pdet->getParent());
    TS_ASSERT_EQUALS(pdet->getParent()->getName(), "Parent");
    TS_ASSERT_EQUALS(pdet->getID(), 0);
  }

  void testThrowsWithoutBeamline() {
    Detector det("det1", 0, nullptr);
    TS_ASSERT_THROWS(det.cloneParameterized(nullptr), const std::invalid_argument &);
    TS_ASSERT_THROWS(det.cloneParameterized(std::make_shared<BeamlineRef>()), const std::invalid_argument &);
  }

  void testId() {
    int const id1 = 41;
    auto const [instrument, det, beamline] = attachedDetector("det1", id1);
    std::shared_ptr<Detector> pdet(det->cloneParameterized(beamline));

    TS_ASSERT_EQUALS(pdet->getID(), id1);
  }

  void testType() {
    auto const [instrument, det, beamline] = attachedDetector();
    std::shared_ptr<Detector> pdet(det->cloneParameterized(beamline));

    TS_ASSERT_EQUALS(pdet->type(), "DetectorComponent");
  }

  void testGetNumberParameter() {
    auto const [instrument, det, beamline] = attachedDetector();
    auto &componentInfo = beamline->mutableComponentInfo();
    componentInfo.addDouble(det->index(), "testparam", 5.0);
    std::shared_ptr<Detector> pdet(det->cloneParameterized(beamline));
    IDetector *idet = static_cast<IDetector *>(pdet.get());

    TS_ASSERT_EQUALS(idet->getNumberParameter("testparam").size(), 1);
    TS_ASSERT_DELTA(idet->getNumberParameter("testparam")[0], 5.0, 1e-08);
  }

  void testGetPositionParameter() {
    auto const [instrument, det, beamline] = attachedDetector();
    auto &componentInfo = beamline->mutableComponentInfo();
    componentInfo.addV3D(det->index(), "testparam", Mantid::Kernel::V3D(0.5, 1.0, 1.5));
    std::shared_ptr<Detector> pdet(det->cloneParameterized(beamline));
    IDetector *idet = static_cast<IDetector *>(pdet.get());

    std::vector<Mantid::Kernel::V3D> pos = idet->getPositionParameter("testparam");

    TS_ASSERT_EQUALS(pos.size(), 1);
    TS_ASSERT_DELTA(pos[0].X(), 0.5, 1e-08);
    TS_ASSERT_DELTA(pos[0].Y(), 1.0, 1e-08);
    TS_ASSERT_DELTA(pos[0].Z(), 1.5, 1e-08);
  }

  void testGetRotationParameter() {
    auto const [instrument, det, beamline] = attachedDetector();
    auto &componentInfo = beamline->mutableComponentInfo();
    componentInfo.addQuat(det->index(), "testparam", Mantid::Kernel::Quat(1.0, 0.25, 0.5, 0.75));
    std::shared_ptr<Detector> pdet(det->cloneParameterized(beamline));
    IDetector *idet = static_cast<IDetector *>(pdet.get());

    std::vector<Mantid::Kernel::Quat> rot = idet->getRotationParameter("testparam");

    TS_ASSERT_EQUALS(rot.size(), 1);
    TS_ASSERT_DELTA(rot[0].real(), 1.0, 1e-08);
    TS_ASSERT_DELTA(rot[0].imagI(), 0.25, 1e-08);
    TS_ASSERT_DELTA(rot[0].imagJ(), 0.5, 1e-08);
    TS_ASSERT_DELTA(rot[0].imagK(), 0.75, 1e-08);
  }

private:
  struct AttachedDetector {
    std::shared_ptr<Instrument> instrument;
    Detector *det;
    std::shared_ptr<BeamlineRef> beamline;
  };
  /// An instrument holding a single detector, which it owns, and a beamline made for it
  static AttachedDetector attachedDetector(std::string const &name = "det", int const id = 0) {
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const det = new Detector(name, id, nullptr);
    instrument->add(det);
    instrument->markAsDetector(det);
    auto const beamline = instrument->makeOwnedBeamline();
    return {instrument, det, beamline};
  }
};
