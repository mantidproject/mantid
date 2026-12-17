// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid;
using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class RectangularDetectorTest : public CxxTest::TestSuite {
public:
  void test_getComponentByName_of_its_own_name_does_not_take_ownership() {
    auto det = std::make_unique<RectangularDetector>("bank");
    det->initialize(ComponentCreationHelper::createCuboid(0.5), 2, 0.0, 1.0, 2, 0.0, 1.0, 0, true, 2);
    {
      auto const self = det->getComponentByName("bank");
      TS_ASSERT_EQUALS(self.get(), det.get());
    }
    // The returned pointer has gone; the detector must still be alive.
    TS_ASSERT_EQUALS(det->getName(), "bank");
    TS_ASSERT_EQUALS(det->nelements(), 2);
  }

  void testNameValueConstructor() {
    RectangularDetector q("Name");
    TS_ASSERT_EQUALS(q.nelements(), 0);
    TS_ASSERT_THROWS(q[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(q.getName(), "Name");
    TS_ASSERT(!q.getParent());
    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q.getRelativePos(), q.getPos());
  }

  void testNameParentValueConstructor() {
    // The parent sits in an instrument, which owns it, so that a beamline can be made for the parametrized version
    auto const instrument = std::make_shared<Instrument>("Instrument");
    CompAssembly *parent = new CompAssembly("Parent");
    parent->setPos(1, 2, 3);
    instrument->add(parent);

    // name and parent
    RectangularDetector *q = new RectangularDetector("Child", parent);
    q->setPos(1, 1, 1);

    TS_ASSERT_EQUALS(q->getName(), "Child");
    TS_ASSERT_EQUALS(q->nelements(), 0);
    TS_ASSERT_THROWS((*q)[0], const std::runtime_error &);
    // check the parent
    TS_ASSERT(q->getParent());
    TS_ASSERT_EQUALS(q->getParent()->getName(), parent->getName());

    // 1,1,1 is added to (1,2,3)
    TS_ASSERT_EQUALS(q->getPos(), V3D(2, 3, 4));
    TS_ASSERT_EQUALS(q->getRelativeRot(), Quat(1, 0, 0, 0));

    // Now test the parametrized version of that
    auto const beamline = instrument->makeOwnedBeamline();
    RectangularDetector pq(q, beamline);
    TS_ASSERT_EQUALS(pq.getPos(), V3D(2, 3, 4));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
  }

  void testCorrectNameComparison() {
    // Test allowed names
    TS_ASSERT(RectangularDetector::compareName("RectangularDetector"));
    TS_ASSERT(RectangularDetector::compareName("rectangularDetector"));
    TS_ASSERT(RectangularDetector::compareName("rectangulardetector"));
    TS_ASSERT(RectangularDetector::compareName("rectangular_detector"));

    // Test fail on incorrect names
    TS_ASSERT(!RectangularDetector::compareName("Rectangular Detector"));
    TS_ASSERT(!RectangularDetector::compareName("Rectangular"));
    TS_ASSERT(!RectangularDetector::compareName("Detector"));
  }

  void testFullConstructor() {
    auto cuboidShape = ComponentCreationHelper::createCuboid(0.5);

    auto const instrument = std::make_shared<Instrument>("Instrument");
    RectangularDetector *det = new RectangularDetector("MyRectangle");
    det->setPos(1000., 2000., 3000.);

    // Initialize with these parameters
    det->initialize(cuboidShape, 100, -50.0, 1.0, 200, -100.0, 1.0, 1000000, true, 1000);

    do_test_on(det);

    // --- Now make a parametrized version ----
    // The instrument takes ownership of the bank
    auto const beamline = attachedBeamline(*instrument, det);
    auto const parDet = std::make_unique<RectangularDetector>(det, beamline);

    do_test_on(parDet.get());
  }

  /** Test on a rectangular detector that will be
   * repeated on an un-moved pGridDetectorPixelarametrized version.
   */
  void do_test_on(RectangularDetector *det) {
    TS_ASSERT_EQUALS(det->xpixels(), 100);
    TS_ASSERT_EQUALS(det->xstart(), -50);
    TS_ASSERT_EQUALS(det->xstep(), 1.0);
    TS_ASSERT_EQUALS(det->xsize(), 100.0);
    TS_ASSERT_EQUALS(det->ypixels(), 200);
    TS_ASSERT_EQUALS(det->ystart(), -100);
    TS_ASSERT_EQUALS(det->ystep(), 1.0);
    TS_ASSERT_EQUALS(det->ysize(), 200.0);

    // Out-of-bounds coordinates return false (inBoundsXY is a predicate, not a guard)
    TS_ASSERT_EQUALS(det->inBoundsXY(-1, 0), false);
    TS_ASSERT_EQUALS(det->inBoundsXY(0, -1), false);
    TS_ASSERT_EQUALS(det->inBoundsXY(100, 0), false);
    TS_ASSERT_EQUALS(det->inBoundsXY(0, 205), false);

    // Out-of-bounds coordinates throw for getDetectorIDAtXY and getPosAtXY
    TS_ASSERT_THROWS(det->getDetectorIDAtXY(-1, 0), std::out_of_range const &);
    TS_ASSERT_THROWS(det->getDetectorIDAtXY(0, -1), std::out_of_range const &);
    TS_ASSERT_THROWS(det->getDetectorIDAtXY(100, 0), std::out_of_range const &);
    TS_ASSERT_THROWS(det->getDetectorIDAtXY(0, 205), std::out_of_range const &);

    // Check some ids
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(0, 0) - 1000000, 0);
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(0, 12) - 1000000, 12);
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(0, 112) - 1000000, 112);
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(1, 12) - 1000000, 1012);
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(0, 0), 1000000);
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(0, 12), 1000012);
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(0, 112), 1000112);
    TS_ASSERT_EQUALS(det->getDetectorIDAtXY(1, 12), 1001012);

    std::pair<int, int> xy;
    int x;
    int y;

    TS_ASSERT_THROWS_NOTHING(xy = det->getXYForDetectorID(1000000));
    x = xy.first;
    y = xy.second;
    TS_ASSERT_EQUALS(x, 0);
    TS_ASSERT_EQUALS(y, 0);

    TS_ASSERT_THROWS_NOTHING(xy = det->getXYForDetectorID(1000000 + 12));
    x = xy.first;
    y = xy.second;
    TS_ASSERT_EQUALS(x, 0);
    TS_ASSERT_EQUALS(y, 12);

    TS_ASSERT_THROWS_NOTHING(xy = det->getXYForDetectorID(1000000 + 112));
    x = xy.first;
    y = xy.second;
    TS_ASSERT_EQUALS(x, 0);
    TS_ASSERT_EQUALS(y, 112);

    TS_ASSERT_THROWS_NOTHING(xy = det->getXYForDetectorID(1000000 + 3012));
    x = xy.first;
    y = xy.second;
    TS_ASSERT_EQUALS(x, 3);
    TS_ASSERT_EQUALS(y, 12);

    // Check some positions
    TS_ASSERT_EQUALS(det->getPosAtXY(0, 0), V3D(1000 - 50., 2000 - 100., 3000.));
    TS_ASSERT_EQUALS(det->getPosAtXY(1, 0), V3D(1000 - 50. + 1., 2000 - 100., 3000.));
    TS_ASSERT_EQUALS(det->getPosAtXY(1, 1), V3D(1000 - 50. + 1., 2000 - 100. + 1., 3000.));

    // Name
    TS_ASSERT_EQUALS(det->getAtXY(1, 2)->getName(), "MyRectangle(1,2)");
    TS_ASSERT_EQUALS(det->getChild(1)->getName(), "MyRectangle(x=1)");

    BoundingBox box;
    det->getBoundingBox(box);
    TS_ASSERT_DELTA(box.xMin(), 949.5, 1e-08);
    TS_ASSERT_DELTA(box.yMin(), 1899.5, 1e-08);
    TS_ASSERT_DELTA(box.zMin(), 2999.5, 1e-08);
    TS_ASSERT_DELTA(box.xMax(), 1049.5, 1e-08);
    TS_ASSERT_DELTA(box.yMax(), 2099.5, 1e-08);
    TS_ASSERT_DELTA(box.zMax(), 3000.5, 1e-08);

    // Pull out a component and check that
    std::shared_ptr<Detector> pixelDet = det->getAtXY(1, 2);
    box = BoundingBox();
    pixelDet->getBoundingBox(box);
    TS_ASSERT_DELTA(box.xMin(), 950.5, 1e-08);
    TS_ASSERT_DELTA(box.yMin(), 1901.5, 1e-08);
    TS_ASSERT_DELTA(box.zMin(), 2999.5, 1e-08);
    TS_ASSERT_DELTA(box.xMax(), 951.5, 1e-08);
    TS_ASSERT_DELTA(box.yMax(), 1902.5, 1e-08);
    TS_ASSERT_DELTA(box.zMax(), 3000.5, 1e-08);
  }

  /** Create a parametrized RectangularDetector with a parameter that
   * resizes it.
   */
  void testResizingParameter() {
    auto cuboidShape = ComponentCreationHelper::createCuboid(0.5);

    auto const instrument = std::make_shared<Instrument>("Instrument");
    RectangularDetector *det = new RectangularDetector("MyRectangle");
    det->setPos(1000., 2000., 3000.);
    det->initialize(cuboidShape, 100, -50.0, 1.0, 200, -100.0, 1.0, 1000000, true, 1000);
    auto const beamline = attachedBeamline(*instrument, det);

    // --- Now make a parametrized version ----
    auto const parDet = std::make_unique<RectangularDetector>(det, beamline);
    auto &componentInfo = beamline->mutableComponentInfo();
    auto const detIndex = det->index();
    componentInfo.addDouble(detIndex, "scalex", 12);
    componentInfo.addDouble(detIndex, "scaley", 23);

    // Sizes and steps are scaled by these factors
    TS_ASSERT_DELTA(parDet->xstep(), 12, 1e-5);
    TS_ASSERT_DELTA(parDet->ystep(), 23, 1e-5);
    TS_ASSERT_DELTA(parDet->xstart(), -50 * 12, 1e-5);
    TS_ASSERT_DELTA(parDet->ystart(), -100 * 23, 1e-5);
    TS_ASSERT_DELTA(parDet->xsize(), 100 * 12, 1e-5);
    TS_ASSERT_DELTA(parDet->ysize(), 200 * 23, 1e-5);

    V3D pos = parDet->getRelativePosAtXY(1, 1);
    TS_ASSERT_EQUALS(pos, V3D((-50 + 1) * 12., (-100 + 1) * 23., 0.));

    // Check some positions
    TS_ASSERT_EQUALS(parDet->getPosAtXY(0, 0), V3D(1000 - (50) * 12., 2000 - (100 * 23.), 3000.));
    TS_ASSERT_EQUALS(parDet->getPosAtXY(1, 0), V3D(1000 + (-50. + 1) * 12., 2000 - (100 * 23.), 3000.));
    TS_ASSERT_EQUALS(parDet->getPosAtXY(1, 1), V3D(1000 + (-50. + 1) * 12., 2000 + (-100. + 1) * 23., 3000.));
  }

private:
  /// Adds the bank to the instrument, which takes ownership of it, registers its pixels as detectors and makes a
  /// beamline for the instrument
  static std::shared_ptr<BeamlineRef> attachedBeamline(Instrument &instrument, ICompAssembly *bank) {
    instrument.add(bank);
    std::vector<IComponent_const_sptr> children;
    bank->getChildren(children, true);
    for (auto const &child : children) {
      if (auto const *pixel = dynamic_cast<const IDetector *>(child.get())) {
        instrument.markAsDetectorIncomplete(pixel);
      }
    }
    instrument.markAsDetectorFinalize();
    return instrument.makeOwnedBeamline();
  }
};
