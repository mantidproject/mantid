// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/DetectorInfoItem.h"
#include "MantidGeometry/Instrument/DetectorInfoIterator.h"
#include <cxxtest/TestSuite.h>
#include <iterator>
#include <type_traits>
#include <typeinfo>

using namespace ComponentCreationHelper;
using namespace Mantid::Geometry;

/** DetectorInfoIteratorTest

Test class for testing the iterator behaviour for DetectorInfoIterator.

@author Bhuvan Bezawada, STFC
@date 2018
*/

class DetectorInfoIteratorTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static DetectorInfoIteratorTest *createSuite() { return new DetectorInfoIteratorTest(); }
  static void destroySuite(DetectorInfoIteratorTest *suite) { delete suite; }

  DetectorInfoIteratorTest() {};

  std::unique_ptr<Mantid::Geometry::DetectorInfo> create_detector_info_object() {

    // A source, a sample and 11 detectors along the beam
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "");
    builder.setSource(builder.addObjComponent(root, "source", V3D(0, 0, 0), Mantid::Kernel::Quat(),
                                              createSphere(0.01, V3D(0, 0, 0), "1")));
    builder.setSample(builder.addComponent(root, "some-surface-holder", V3D(10, 0, 0)));
    builder.addDetector(root, "point-detector", 1, V3D(11, 0, 0), Mantid::Kernel::Quat(),
                        createSphere(0.01, V3D(0, 0, 0), "1"));

    // Total number of detectors will be 11
    for (int i = 2; i < 12; i++) {
      builder.addDetector(root, "point-detector", i, V3D(10 + i, 0, 0), Mantid::Kernel::Quat(),
                          createSphere(0.01 /*1cm*/, V3D(0, 0, 0), std::to_string(i)));
    }
    auto const visitee = Instrument::fromBeamline(builder.build());

    return ComponentCreationHelper::makeWrappers(*visitee, nullptr).second;
  }

  void test_iterator_cbegin() {
    // Get the DetectorInfo object
    auto detectorInfo = create_detector_info_object();
    auto iter = detectorInfo->cbegin();
    // Check we start at the correct place
    TS_ASSERT(iter != detectorInfo->cend());
  }

  void test_iterator_cend() {
    // Get the DetectorInfo object
    auto detectorInfo = create_detector_info_object();
    auto iter = detectorInfo->cend();

    // Check we start at the correct place
    TS_ASSERT(iter != detectorInfo->cbegin());
  }

  void test_iterator_increment_and_positions() {
    // Get the DetectorInfo object
    auto detectorInfo = create_detector_info_object();
    auto iter = detectorInfo->cbegin();

    // Check that we start at the beginning
    TS_ASSERT(iter == detectorInfo->cbegin());

    // Doubles for values in the V3D position object
    double xValue = 0.0;
    double zero = 0.0;

    // Increment the iterator and check positions
    for (int i = 0; i < 11; ++i) {
      // Store expected X as double
      xValue = 11.0 + (double)i;

      // Assertions
      TS_ASSERT_EQUALS(iter->position().X(), xValue);
      TS_ASSERT(iter->position().Y() == zero);
      TS_ASSERT(iter->position().Z() == zero);

      // Increment the iterator
      ++iter;
    }

    // Check we've reached the end
    TS_ASSERT(iter == detectorInfo->cend());
  }

  void test_iterator_decrement_and_positions() {
    // Get the DetectorInfo object
    auto detectorInfo = create_detector_info_object();
    auto iter = detectorInfo->cend();

    // Check that we start at the end
    TS_ASSERT(iter == detectorInfo->cend());

    // Doubles for values in the V3D position object
    double xValue = 0.0;
    double zero = 0.0;

    // Increment the iterator and check positions
    for (int i = 11; i > 0; --i) {
      // Decrement the iterator
      --iter;

      // Store expected X as double
      xValue = 10.0 + (double)i;

      // Assertions
      TS_ASSERT_EQUALS(iter->position().X(), xValue);
      TS_ASSERT(iter->position().Y() == zero);
      TS_ASSERT(iter->position().Z() == zero);
    }

    // Check we've reached the beginning
    TS_ASSERT(iter == detectorInfo->cbegin());
  }

  void test_iterator_catagory() {
    // Characterisation tests
    using ItTag = typename std::iterator_traits<DetectorInfoConstIt>::iterator_category;
    using InputItTag = std::input_iterator_tag;
    using BidirectionalItTag = std::bidirectional_iterator_tag;
    const static bool inputit = std::is_convertible<ItTag, InputItTag>::value;
    const static bool bidirectionalit = std::is_convertible<ItTag, BidirectionalItTag>::value;
    TSM_ASSERT("Iterator expected to be treated as input_iterator", inputit);
    // Assert below. Iterator not bidirectional. This is why decrement via
    // std::advance is not supported. Iterator reference must be true reference
    // to support this.
    TSM_ASSERT("Iterator expected not to be treated as legacy bidirectional iterator", !bidirectionalit);

    // see https://en.cppreference.com/w/cpp/iterator/advance
  }

  void test_iterator_advance_and_positions() {
    // Get the DetectorInfo object
    auto detectorInfo = create_detector_info_object();
    auto iter = detectorInfo->cbegin();

    // Store the expected X value
    double xValue = 0.0;

    // Advance 6 places
    xValue = 17.0;
    std::advance(iter, 6);
    TS_ASSERT_EQUALS(iter->position().X(), xValue)

    // Go backwards 2 places
    xValue = 15.0;
    iter -= 2;
    TS_ASSERT_EQUALS(iter->position().X(), xValue)

    // Go to the start
    iter -= 4;
    TS_ASSERT_EQUALS(iter, detectorInfo->cbegin());
  }

  void test_copy_iterator_and_positions() {
    // Get the DetectorInfo object
    auto detectorInfo = create_detector_info_object();
    auto iter = detectorInfo->cbegin();

    // Create a copy
    auto iterCopy = DetectorInfoConstIt(iter);

    // Check
    TS_ASSERT_EQUALS(iter->position().X(), 11.0);
    TS_ASSERT_EQUALS(iterCopy->position().X(), 11.0);

    // Increment
    ++iter;
    ++iterCopy;

    // Check again
    TS_ASSERT_EQUALS(iter->position().X(), 12.0);
    TS_ASSERT_EQUALS(iterCopy->position().X(), 12.0);
  }

  void test_non_const() {
    auto detectorInfo = create_detector_info_object();
    auto it = detectorInfo->begin();
    it->setMasked(true);
    TS_ASSERT(it->isMasked());
  }
};
