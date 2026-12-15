// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Objects/InstrumentRayTracer.h"
#include "MantidKernel/ConfigService.h"
#include <cxxtest/TestSuite.h>
#include <memory>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

//-------------------------------------------------------------
// Test suite
//-------------------------------------------------------------
class InstrumentRayTracerTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static InstrumentRayTracerTest *createSuite() { return new InstrumentRayTracerTest(); }
  static void destroySuite(InstrumentRayTracerTest *suite) { delete suite; }

  InstrumentRayTracerTest() : m_testInst() {
    // Start logging framework
    Mantid::Kernel::ConfigService::Instance();
  }

  void test_That_Constructor_Does_Not_Throw_On_Giving_A_Valid_Instrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "empty");
    builder.setSource(builder.addObjComponent(root, "moderator", V3D(), Quat(), nullptr));
    auto const testInst = Instrument::fromBeamline(builder.build());
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*testInst);
    TS_ASSERT_THROWS_NOTHING(InstrumentRayTracer(*compInfo, *detInfo));
  }

  void test_That_Constructor_Throws_Invalid_Argument_On_Giving_An_Instrument_With_No_Source() {
    BeamlineBuilder builder;
    builder.addAssembly(BeamlineBuilder::noParent, "empty");
    auto const testInst = Instrument::fromBeamline(builder.build());
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*testInst);
    TS_ASSERT_THROWS(InstrumentRayTracer(*compInfo, *detInfo), const std::invalid_argument &);
  }

  void test_That_A_Trace_For_A_Ray_That_Intersects_Many_Components_Gives_These_Components_As_A_Result() {
    Instrument_sptr testInst = setupInstrument();
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*testInst);
    InstrumentRayTracer tracker(*compInfo, *detInfo);
    tracker.trace(V3D(0., 0., 1));
    Links results = tracker.getResults();
    TS_ASSERT_EQUALS(results.size(), 2);
    // Check they are actually what we expect: 1 with the central detector
    IComponent_const_sptr centralPixelBank1 = testInst->getComponentByName("bank1/pixel-(0;0)");
    IComponent_const_sptr centralPixelBank2 = testInst->getComponentByName("bank2/pixel-(0;0)");

    if ((!centralPixelBank1) || (!centralPixelBank2)) {
      TS_FAIL("Test instrument has been changed, the instrument config has "
              "changed. Ray tracing tests need to be updated.");
      return;
    }
    Links::const_iterator resultItr = results.begin();
    Link firstIntersect = *resultItr;

    TS_ASSERT_DELTA(firstIntersect.distFromStart, 15.004, 1e-6);
    TS_ASSERT_DELTA(firstIntersect.distInsideObject, 0.008, 1e-6);
    TS_ASSERT_DELTA(firstIntersect.entryPoint.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(firstIntersect.entryPoint.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(firstIntersect.entryPoint.Z(), 4.996, 1e-6);
    TS_ASSERT_DELTA(firstIntersect.exitPoint.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(firstIntersect.exitPoint.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(firstIntersect.exitPoint.Z(), 5.004, 1e-6);
    TS_ASSERT_EQUALS(firstIntersect.componentIndex, centralPixelBank1->index());

    ++resultItr;
    Link secondIntersect = *resultItr;
    TS_ASSERT_DELTA(secondIntersect.distFromStart, 20.004, 1e-6);
    TS_ASSERT_DELTA(secondIntersect.distInsideObject, 0.008, 1e-6);
    TS_ASSERT_DELTA(secondIntersect.entryPoint.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(secondIntersect.entryPoint.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(secondIntersect.entryPoint.Z(), 9.996, 1e-6);
    TS_ASSERT_DELTA(secondIntersect.exitPoint.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(secondIntersect.exitPoint.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(secondIntersect.exitPoint.Z(), 10.004, 1e-6);
    TS_ASSERT_EQUALS(secondIntersect.componentIndex, centralPixelBank2->index());

    // Results vector should be empty after first getResults call
    results = tracker.getResults();
    TS_ASSERT_EQUALS(results.size(), 0);

    // Results vector should be empty after first getResults call
    results = tracker.getResults();
    TS_ASSERT_EQUALS(results.size(), 0);
  }

  void test_That_A_Ray_Which_Just_Intersects_One_Component_Gives_This_Component_Only() {
    Instrument_sptr testInst = setupInstrument();
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*testInst);
    InstrumentRayTracer tracker(*compInfo, *detInfo);
    V3D testDir(0.010, 0.0, 15.004);
    testDir.normalize();
    tracker.trace(testDir);
    Links results = tracker.getResults();
    TS_ASSERT_EQUALS(results.size(), 1);

    auto const interceptedPixel = testInst->getComponentByName("pixel-(1;0)");

    Link intersect = results.front();
    TS_ASSERT_DELTA(intersect.distFromStart, 15.003468, 1e-6);
    TS_ASSERT_DELTA(intersect.distInsideObject, 0.006931, 1e-6);
    TS_ASSERT_DELTA(intersect.entryPoint.X(), 0.009995, 1e-6);
    TS_ASSERT_DELTA(intersect.entryPoint.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(intersect.entryPoint.Z(), 4.996533, 1e-6);
    TS_ASSERT_DELTA(intersect.exitPoint.X(), 0.01, 1e-6);
    TS_ASSERT_DELTA(intersect.exitPoint.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(intersect.exitPoint.Z(), 5.003464, 1e-6);
    TS_ASSERT_EQUALS(intersect.componentIndex, interceptedPixel->index());

    // Results vector should be empty after first getResults call
    results = tracker.getResults();
    TS_ASSERT_EQUALS(results.size(), 0);

    // Results vector should be empty after first getResults call
    results = tracker.getResults();
    TS_ASSERT_EQUALS(results.size(), 0);
  }

  void test_getDetectorResult_returns_index_of_intersected_detector() {
    Instrument_sptr testInst = setupInstrument();
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*testInst);
    InstrumentRayTracer tracker(*compInfo, *detInfo);
    V3D testDir(0.010, 0.0, 15.004);
    testDir.normalize();
    tracker.trace(testDir);
    auto const detIndex = tracker.getDetectorResult();
    TS_ASSERT_DIFFERS(detIndex, ComponentInfo::invalidIndex);
    if (detIndex == ComponentInfo::invalidIndex)
      return;

    TS_ASSERT_EQUALS(compInfo->name(detIndex), "pixel-(1;0)");
    TS_ASSERT_EQUALS(detInfo->detid(detIndex),
                     std::dynamic_pointer_cast<const IDetector>(testInst->getComponentByName("pixel-(1;0)"))->getID());
  }

  void test_getDetectorResult_returns_invalidIndex_when_no_detector_is_intersected() {
    Instrument_sptr testInst = setupInstrument();
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*testInst);
    InstrumentRayTracer tracker(*compInfo, *detInfo);
    tracker.trace(V3D(0.0, 1.0, 0.0));
    TS_ASSERT_EQUALS(tracker.getDetectorResult(), ComponentInfo::invalidIndex);
  }

  void test_That_traceFromSample_throws_for_zero_dir() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentRectangular(1, 100);
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*inst);
    InstrumentRayTracer tracker(*compInfo, *detInfo);
    constexpr V3D testDir(0., 0., 0.);
    TS_ASSERT_THROWS_ANYTHING(tracker.traceFromSample(testDir));
  }

  /** Test ray tracing into a rectangular detector
   *
   * @param inst :: instrument with 1 rect
   * @param testDir :: direction of track
   * @param expectX :: expected x index, -1 if off
   * @param expectY :: expected y index, -1 if off
   */
  void doTestRectangularDetector(const std::string &message, const Instrument_sptr &inst, V3D testDir, int expectX,
                                 int expectY) {
    auto const [compInfo, detInfo] = ComponentCreationHelper::makeWrappers(*inst);
    InstrumentRayTracer tracker(*compInfo, *detInfo);
    testDir.normalize();
    tracker.traceFromSample(testDir);

    Links results = tracker.getResults();
    if (expectX == -1) { // Expect no intersection
      TSM_ASSERT_LESS_THAN(message, results.size(), 1);
      return;
    }

    TSM_ASSERT_EQUALS(message, results.size(), 1);
    if (results.size() < 1)
      return;

    // Get the first result
    Link res = *results.begin();
    IDetector_const_sptr det = inst->getDetector(detInfo->detectorIDs()[res.componentIndex]);
    // Parent bank
    RectangularDetector_const_sptr rect =
        std::dynamic_pointer_cast<const RectangularDetector>(det->getParent()->getParent());
    // Find the xy index from the detector ID
    std::pair<int, int> xy = rect->getXYForDetectorID(det->getID());
    TSM_ASSERT_EQUALS(message, xy.first, expectX);
    TSM_ASSERT_EQUALS(message, xy.second, expectY);
  }

  void test_RectangularDetector() {
    Instrument_sptr inst;
    inst = ComponentCreationHelper::createTestInstrumentRectangular(1, 100);

    // Towards the detector lower-left corner
    double w = 0.008;
    doTestRectangularDetector("Pixel (0,0)", inst, V3D(0.0, 0.0, 5.0), 0, 0);
    // Move over some pixels
    doTestRectangularDetector("Pixel (1,0)", inst, V3D(w * 1, w * 0, 5.0), 1, 0);
    doTestRectangularDetector("Pixel (1,2)", inst, V3D(w * 1, w * 2, 5.0), 1, 2);
    doTestRectangularDetector("Pixel (0.95, 0.95)", inst, V3D(w * 0.45, w * 0.45, 5.0), 0, 0);
    doTestRectangularDetector("Pixel (1.05, 2.05)", inst, V3D(w * 0.55, w * 1.55, 5.0), 1, 2);
    doTestRectangularDetector("Pixel (99,99)", inst, V3D(w * 99, w * 99, 5.0), 99, 99);

    doTestRectangularDetector("Off to left", inst, V3D(-w, 0, 5.0), -1, -1);
    doTestRectangularDetector("Off to bottom", inst, V3D(0, -w, 5.0), -1, -1);
    doTestRectangularDetector("Off to top", inst, V3D(0, w * 100, 5.0), -1, -1);
    doTestRectangularDetector("Off to right", inst, V3D(w * 100, w, 5.0), -1, -1);

    doTestRectangularDetector("Beam parallel to panel", inst, V3D(1.0, 0.0, 0.0), -1, -1);
    doTestRectangularDetector("Beam parallel to panel", inst, V3D(0.0, 1.0, 0.0), -1, -1);
  }

private:
  /// Setup the shared test instrument
  Instrument_sptr setupInstrument() {
    if (!m_testInst) {
      // 2 banks containing 9 cylindrical detectors each. Set up at different z
      // values
      m_testInst = ComponentCreationHelper::createTestInstrumentCylindrical(2);
    }
    return m_testInst;
  }

  /// Test instrument
  Instrument_sptr m_testInst;
};

//------------------------------------------------------------------------------------------------------
// PERFORMANCE TEST IS IN DataHandling/test/InstrumentRayTracerTest.h because it
// requires LoadInstrument
//------------------------------------------------------------------------------------------------------
