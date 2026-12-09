// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Objects/BoundingBox.h"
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

  void test_the_bank_is_a_view_of_its_beamline() {
    auto const instrument = makeInstrument(V3D(1, 2, 3), V3D(1, 1, 1));
    auto const det = bankOf(*instrument);

    TS_ASSERT_EQUALS(det->getName(), "MyRectangle");
    TS_ASSERT_EQUALS(det->nelements(), 100);
    TS_ASSERT_EQUALS(det->getParent()->getName(), "parent");
    // 1,1,1 is added to (1,2,3)
    TS_ASSERT_EQUALS(det->getPos(), V3D(2, 3, 4));
    TS_ASSERT_EQUALS(det->getRelativePos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(det->getRelativeRot(), Quat(1, 0, 0, 0));
    TS_ASSERT_EQUALS(det->index(), instrument->getComponentByName("MyRectangle")->index());
  }

  void test_getComponentByName_of_its_own_name_gives_a_view_of_itself() {
    auto const instrument = makeInstrument(V3D(), V3D());
    auto const det = bankOf(*instrument);
    auto const self = det->getComponentByName("MyRectangle");
    TS_ASSERT(self);
    TS_ASSERT_EQUALS(self->index(), det->index());
  }

  void testFullConstructor() {
    auto const instrument = makeInstrument(V3D(), V3D(1000., 2000., 3000.));
    do_test_on(*bankOf(*instrument));
    // A workspace's view of the same bank is the same until it is moved
    auto const workspace = ComponentCreationHelper::writableCopy(*instrument);
    do_test_on(*bankOf(*workspace));
  }

  /** Test on a rectangular detector, repeated on an un-moved writable view of it.
   */
  void do_test_on(RectangularDetector const &det) {
    TS_ASSERT_EQUALS(det.xpixels(), 100);
    TS_ASSERT_EQUALS(det.xstart(), -50);
    TS_ASSERT_EQUALS(det.xstep(), 1.0);
    TS_ASSERT_EQUALS(det.xsize(), 100.0);
    TS_ASSERT_EQUALS(det.ypixels(), 200);
    TS_ASSERT_EQUALS(det.ystart(), -100);
    TS_ASSERT_EQUALS(det.ystep(), 1.0);
    TS_ASSERT_EQUALS(det.ysize(), 200.0);

    // Out-of-bounds coordinates return false (inBoundsXY is a predicate, not a guard)
    TS_ASSERT_EQUALS(det.inBoundsXY(-1, 0), false);
    TS_ASSERT_EQUALS(det.inBoundsXY(0, -1), false);
    TS_ASSERT_EQUALS(det.inBoundsXY(100, 0), false);
    TS_ASSERT_EQUALS(det.inBoundsXY(0, 205), false);

    // Out-of-bounds coordinates throw for getDetectorIDAtXY and getPosAtXY
    TS_ASSERT_THROWS(det.getDetectorIDAtXY(-1, 0), std::out_of_range const &);
    TS_ASSERT_THROWS(det.getDetectorIDAtXY(0, -1), std::out_of_range const &);
    TS_ASSERT_THROWS(det.getDetectorIDAtXY(100, 0), std::out_of_range const &);
    TS_ASSERT_THROWS(det.getDetectorIDAtXY(0, 205), std::out_of_range const &);

    // Check some ids
    TS_ASSERT_EQUALS(det.getDetectorIDAtXY(0, 0), 1000000);
    TS_ASSERT_EQUALS(det.getDetectorIDAtXY(0, 12), 1000012);
    TS_ASSERT_EQUALS(det.getDetectorIDAtXY(0, 112), 1000112);
    TS_ASSERT_EQUALS(det.getDetectorIDAtXY(1, 12), 1001012);

    std::pair<int, int> xy;
    TS_ASSERT_THROWS_NOTHING(xy = det.getXYForDetectorID(1000000));
    TS_ASSERT_EQUALS(xy, std::make_pair(0, 0));
    TS_ASSERT_THROWS_NOTHING(xy = det.getXYForDetectorID(1000000 + 12));
    TS_ASSERT_EQUALS(xy, std::make_pair(0, 12));
    TS_ASSERT_THROWS_NOTHING(xy = det.getXYForDetectorID(1000000 + 112));
    TS_ASSERT_EQUALS(xy, std::make_pair(0, 112));
    TS_ASSERT_THROWS_NOTHING(xy = det.getXYForDetectorID(1000000 + 3012));
    TS_ASSERT_EQUALS(xy, std::make_pair(3, 12));

    // Check some positions
    TS_ASSERT_EQUALS(det.getPosAtXY(0, 0), V3D(1000 - 50., 2000 - 100., 3000.));
    TS_ASSERT_EQUALS(det.getPosAtXY(1, 0), V3D(1000 - 50. + 1., 2000 - 100., 3000.));
    TS_ASSERT_EQUALS(det.getPosAtXY(1, 1), V3D(1000 - 50. + 1., 2000 - 100. + 1., 3000.));
    TS_ASSERT_EQUALS(det.getAtXY(1, 1)->getPos(), det.getPosAtXY(1, 1));

    // Name
    TS_ASSERT_EQUALS(det.getAtXY(1, 2)->getName(), "MyRectangle(1,2)");
    TS_ASSERT_EQUALS(det.getChild(1)->getName(), "MyRectangle(x=1)");

    BoundingBox box;
    det.getBoundingBox(box);
    TS_ASSERT_DELTA(box.xMin(), 949.5, 1e-08);
    TS_ASSERT_DELTA(box.yMin(), 1899.5, 1e-08);
    TS_ASSERT_DELTA(box.zMin(), 2999.5, 1e-08);
    TS_ASSERT_DELTA(box.xMax(), 1049.5, 1e-08);
    TS_ASSERT_DELTA(box.yMax(), 2099.5, 1e-08);
    TS_ASSERT_DELTA(box.zMax(), 3000.5, 1e-08);

    // Pull out a component and check that
    auto const pixelDet = det.getAtXY(1, 2);
    box = BoundingBox();
    pixelDet->getBoundingBox(box);
    TS_ASSERT_DELTA(box.xMin(), 950.5, 1e-08);
    TS_ASSERT_DELTA(box.yMin(), 1901.5, 1e-08);
    TS_ASSERT_DELTA(box.zMin(), 2999.5, 1e-08);
    TS_ASSERT_DELTA(box.xMax(), 951.5, 1e-08);
    TS_ASSERT_DELTA(box.yMax(), 1902.5, 1e-08);
    TS_ASSERT_DELTA(box.zMax(), 3000.5, 1e-08);
  }

  /** A workspace's view of a RectangularDetector with parameters that resize it.
   */
  void testResizingParameter() {
    auto const workspace = ComponentCreationHelper::writableCopy(*makeInstrument(V3D(), V3D(1000., 2000., 3000.)));
    auto const det = bankOf(*workspace);
    auto &componentInfo = workspace->beamline()->mutableComponentInfo();
    componentInfo.addDouble(det->index(), "scalex", 12);
    componentInfo.addDouble(det->index(), "scaley", 23);

    // Sizes and steps are scaled by these factors
    TS_ASSERT_DELTA(det->xstep(), 12, 1e-5);
    TS_ASSERT_DELTA(det->ystep(), 23, 1e-5);
    TS_ASSERT_DELTA(det->xstart(), -50 * 12, 1e-5);
    TS_ASSERT_DELTA(det->ystart(), -100 * 23, 1e-5);
    TS_ASSERT_DELTA(det->xsize(), 100 * 12, 1e-5);
    TS_ASSERT_DELTA(det->ysize(), 200 * 23, 1e-5);

    V3D pos = det->getRelativePosAtXY(1, 1);
    TS_ASSERT_EQUALS(pos, V3D((-50 + 1) * 12., (-100 + 1) * 23., 0.));

    // Check some positions
    TS_ASSERT_EQUALS(det->getPosAtXY(0, 0), V3D(1000 - (50) * 12., 2000 - (100 * 23.), 3000.));
    TS_ASSERT_EQUALS(det->getPosAtXY(1, 0), V3D(1000 + (-50. + 1) * 12., 2000 - (100 * 23.), 3000.));
    TS_ASSERT_EQUALS(det->getPosAtXY(1, 1), V3D(1000 + (-50. + 1) * 12., 2000 + (-100. + 1) * 23., 3000.));
  }

  void test_moving_the_bank_of_a_workspace_moves_its_pixels() {
    auto const workspace = ComponentCreationHelper::writableCopy(*makeInstrument(V3D(), V3D(1000., 2000., 3000.)));
    auto const det = bankOf(*workspace);
    det->translate(V3D(1, 0, 0));
    TS_ASSERT_EQUALS(det->getPos(), V3D(1001., 2000., 3000.));
    TS_ASSERT_EQUALS(det->getAtXY(0, 0)->getPos(), V3D(1001 - 50., 2000 - 100., 3000.));
  }

  void test_the_bank_of_a_base_instrument_cannot_be_moved() {
    auto const det = bankOf(*makeInstrument(V3D(), V3D(1000., 2000., 3000.)));
    TS_ASSERT_THROWS(det->translate(V3D(1, 0, 0)), std::logic_error const &);
  }

private:
  /// A 100 x 200 bank of 1 x 1 x 1 pixels named MyRectangle, at `position` in an assembly named parent at
  /// `parentPosition`, numbered from 1000000 up y first, 1000 per column
  static Instrument_sptr makeInstrument(V3D const &parentPosition, V3D const &position) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "Instrument");
    auto const parent = builder.addAssembly(root, "parent", parentPosition);
    Mantid::Beamline::PixelGridComponent grid;
    grid.nX = 100;
    grid.xStart = -50.0;
    grid.xStep = 1.0;
    grid.nY = 200;
    grid.yStart = -100.0;
    grid.yStep = 1.0;
    grid.idStart = 1000000;
    grid.idFillOrder = {'y', 'x', 'z'};
    grid.idStepByRow = 1000;
    grid.idStep = 1;
    builder.addRectangularBank(parent, "MyRectangle", position, Quat(), grid,
                               ComponentCreationHelper::createCuboid(0.5));
    return Instrument::fromBeamline(builder.build());
  }

  /// A view of the bank. Each view is an object of its own, so a mutable one may be had of a const instrument.
  static std::shared_ptr<RectangularDetector> bankOf(Instrument const &instrument) {
    auto const bank = std::const_pointer_cast<RectangularDetector>(
        std::dynamic_pointer_cast<const RectangularDetector>(instrument.getComponentByName("MyRectangle")));
    TS_ASSERT(bank);
    return bank;
  }
};
