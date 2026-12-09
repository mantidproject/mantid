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
#include "MantidGeometry/Instrument/StructuredDetector.h"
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

class StructuredDetectorTest : public CxxTest::TestSuite {
public:
  void test_getComponentByName_of_its_own_name_gives_a_view_of_itself() {
    auto const instrument = makeOnePixelInstrument();
    auto const det = instrument->getComponentByName("structured");
    auto const self = std::dynamic_pointer_cast<const ICompAssembly>(det)->getComponentByName("structured");
    TS_ASSERT(self);
    TS_ASSERT_EQUALS(self->index(), det->index());
  }

  void test_getBoundingBox() {
    auto const instrument = makeOnePixelInstrument();
    auto const det = instrument->getComponentByName("structured");
    BoundingBox box;
    TS_ASSERT_THROWS_NOTHING(det->getBoundingBox(box));
    TS_ASSERT_DELTA(box.xMin(), 0.0, 1e-9);
    TS_ASSERT_DELTA(box.xMax(), 1.0, 1e-9);
    TS_ASSERT_DELTA(box.yMin(), 0.0, 1e-9);
    TS_ASSERT_DELTA(box.yMax(), 1.0, 1e-9);
  }

  void test_the_bank_is_a_view_of_its_beamline() {
    auto const instrument = makeInstrument(V3D(1, 2, 3), V3D(1, 1, 1));
    auto const det = detectorOf(*instrument);

    TS_ASSERT_EQUALS(det->getName(), "MyStructuredDetector");
    TS_ASSERT_EQUALS(det->nelements(), 2);
    TS_ASSERT_EQUALS(det->getParent()->getName(), "parent");
    // 1,1,1 is added to (1,2,3)
    TS_ASSERT_EQUALS(det->getPos(), V3D(2, 3, 4));
    TS_ASSERT_EQUALS(det->getRelativeRot(), Quat(1, 0, 0, 0));
  }

  void testCorrectNameComparison() {
    // Test allowed names
    TS_ASSERT(StructuredDetector::compareName("StructuredDetector"));
    TS_ASSERT(StructuredDetector::compareName("structuredDetector"));
    TS_ASSERT(StructuredDetector::compareName("structureddetector"));
    TS_ASSERT(StructuredDetector::compareName("structured_detector"));

    // Test fail on incorrect names
    TS_ASSERT(!StructuredDetector::compareName("Structured Detector"));
    TS_ASSERT(!StructuredDetector::compareName("Structured"));
    TS_ASSERT(!StructuredDetector::compareName("Detector"));
  }

  void testFullConstructor() {
    auto const instrument = makeInstrument(V3D(), V3D(1000., 2000., 3000.));
    do_test_on(*detectorOf(*instrument));
    // A workspace's view of the same bank is the same until it is moved
    do_test_on(*detectorOf(*ComponentCreationHelper::writableCopy(*instrument)));
  }

  void testIncorrectVertexArraySize() {
    // Vertices of a 2 x 1 grid, not the 2 x 2 grid asked for
    TS_ASSERT_THROWS(makePixels({0, 1, 2, 0, 1, 2}, {0, 0, 0, 1, 1, 1}), const std::invalid_argument &);
    // Fewer x than y
    TS_ASSERT_THROWS(makePixels({0, 1, 2}, {0, 0, 0, 1, 1, 1}), const std::invalid_argument &);
    // None
    TS_ASSERT_THROWS(makePixels({}, {}), const std::invalid_argument &);
  }

  /** Test on a structured detector that will be
   * repeated on an un-moved writable view of it.
   */
  void do_test_on(StructuredDetector const &detector) {
    auto const *const det = &detector;
    TS_ASSERT_EQUALS(det->xPixels(), 2);
    TS_ASSERT_EQUALS(det->yPixels(), 2);

    auto size = (det->xPixels() + 1) * (det->yPixels() + 1);

    TS_ASSERT_EQUALS(det->getXValues().size(), size);
    TS_ASSERT_EQUALS(det->getYValues().size(), size);

    // Go out of bounds
    TS_ASSERT_THROWS(det->getAtXY(-1, 0), const std::runtime_error &);
    TS_ASSERT_THROWS(det->getAtXY(0, -1), const std::runtime_error &);
    TS_ASSERT_THROWS(det->getAtXY(5, 0), const std::runtime_error &);
    TS_ASSERT_THROWS(det->getAtXY(0, 6), const std::runtime_error &);

    // Check some ids
    TS_ASSERT_EQUALS(det->getAtXY(0, 0)->getID(), 0);
    TS_ASSERT_EQUALS(det->getAtXY(0, 1)->getID(), 1);
    TS_ASSERT_EQUALS(det->getAtXY(1, 1)->getID(), 3);

    std::pair<size_t, size_t> xy;
    size_t x;
    size_t y;

    TS_ASSERT_THROWS_NOTHING(xy = det->getXYForDetectorID(0));
    x = xy.first;
    y = xy.second;
    TS_ASSERT_EQUALS(x, 0);
    TS_ASSERT_EQUALS(y, 0);

    TS_ASSERT_THROWS_NOTHING(xy = det->getXYForDetectorID(1));
    x = xy.first;
    y = xy.second;
    TS_ASSERT_EQUALS(x, 0);
    TS_ASSERT_EQUALS(y, 1);

    TS_ASSERT_THROWS_NOTHING(xy = det->getXYForDetectorID(2));
    x = xy.first;
    y = xy.second;
    TS_ASSERT_EQUALS(x, 1);
    TS_ASSERT_EQUALS(y, 0);

    // Name
    TS_ASSERT_EQUALS(det->getAtXY(0, 1)->getName(), "MyStructuredDetector(0,1)");
    TS_ASSERT_EQUALS(det->getChild(1)->getName(), "MyStructuredDetector(x=1)");
  }

private:
  /// A bank of 2 x 2 pixels on a unit grid named MyStructuredDetector, numbered from 0 up y first, at `position` in
  /// an assembly named parent at `parentPosition`
  static Instrument_sptr makeInstrument(V3D const &parentPosition, V3D const &position) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "Instrument");
    auto const parent = builder.addAssembly(root, "parent", parentPosition);
    auto const bank = builder.addStructuredBank(parent, "MyStructuredDetector", position, Quat(),
                                                grid(2, 2, {0, 1, 2, 0, 1, 2, 0, 1, 2}, {0, 0, 0, 1, 1, 1, 2, 2, 2}));
    builder.addStructuredPixels(bank);
    return Instrument::fromBeamline(builder.build());
  }

  /// A bank of a single unit-square pixel with corners at (0, 0) and (1, 1), named structured
  static Instrument_sptr makeOnePixelInstrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "Instrument");
    auto const bank =
        builder.addStructuredBank(root, "structured", V3D(), Quat(), grid(1, 1, {0, 1, 0, 1}, {0, 0, 1, 1}));
    builder.addStructuredPixels(bank);
    return Instrument::fromBeamline(builder.build());
  }

  /// Adds the pixels of a 2 x 2 structured bank with these vertices
  static void makePixels(std::vector<double> x, std::vector<double> y) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "Instrument");
    builder.addStructuredPixels(
        builder.addStructuredBank(root, "MyStructuredDetector", V3D(), Quat(), grid(2, 2, std::move(x), std::move(y))));
  }

  static Mantid::Beamline::StructuredGridComponent grid(int const nX, int const nY, std::vector<double> x,
                                                        std::vector<double> y) {
    Mantid::Beamline::StructuredGridComponent grid;
    grid.nX = nX;
    grid.nY = nY;
    grid.xVertices = std::move(x);
    grid.yVertices = std::move(y);
    grid.idStart = 0;
    grid.idFillByFirstY = true;
    grid.idStepByRow = nY;
    grid.idStep = 1;
    return grid;
  }

  static std::shared_ptr<const StructuredDetector> detectorOf(Instrument const &instrument) {
    auto const det =
        std::dynamic_pointer_cast<const StructuredDetector>(instrument.getComponentByName("MyStructuredDetector"));
    TS_ASSERT(det);
    return det;
  }
};
