// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/SpectrumInfo.h"
#include "MantidDataObjects/ReflectometryTransform.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/ReferenceFrame.h"
#include <cxxtest/TestSuite.h>
#include <memory>

using namespace Mantid::Geometry;
using namespace Mantid::DataObjects;

namespace {
/// A copy of the workspace's instrument in another reference frame
Instrument_sptr withReferenceFrame(Mantid::API::MatrixWorkspace const &workspace,
                                   std::shared_ptr<const ReferenceFrame> const &frame) {
  auto const &componentInfo = workspace.componentInfo();
  auto const &detectorInfo = workspace.detectorInfo();
  auto const root = componentInfo.root();
  BeamlineBuilder builder;
  auto const copyRoot = builder.addAssembly(BeamlineBuilder::noParent, componentInfo.name(root),
                                            componentInfo.position(root), componentInfo.rotation(root));
  builder.setReferenceFrame(frame);
  for (auto const child : componentInfo.children(root)) {
    auto const copy = builder.addCopy(copyRoot, componentInfo, detectorInfo, child);
    if (componentInfo.hasSource() && child == componentInfo.source()) {
      builder.setSource(copy);
    }
    if (componentInfo.hasSample() && child == componentInfo.sample()) {
      builder.setSample(copy);
    }
  }
  return Instrument::fromBeamline(builder.build());
}
} // namespace

class ReflectometryTransformTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static ReflectometryTransformTest *createSuite() { return new ReflectometryTransformTest(); }
  static void destroySuite(ReflectometryTransformTest *suite) { delete suite; }

  void test_cache_calculation_when_y_is_up() {

    // Creates a detector with dimensions x=0.02, y=0.04, z=0.06
    auto reflWS = WorkspaceCreationHelper::create2DWorkspaceWithReflectometryInstrument();

    // Replace the instrument with a copy in another reference frame
    reflWS->setInstrument(
        withReferenceFrame(*reflWS, std::make_shared<ReferenceFrame>(Y /*up*/, X /*along beam*/, Left, "0,0,0")));

    const auto &spectrumInfo = reflWS->spectrumInfo();
    const auto l2 = spectrumInfo.l2(0);

    DetectorAngularCache cache = initAngularCaches(reflWS.get());

    TS_ASSERT_DELTA(0.04, cache.detectorHeights[0], 1e-6);

    auto calculatedTwoThetaW = 2.0 * std::fabs(std::atan((cache.detectorHeights[0] / 2) / l2)) * 180.0 / M_PI;

    TSM_ASSERT_DELTA("Calculated theta width should agree with detector height calculation", cache.twoThetaWidths[0],
                     calculatedTwoThetaW, 1e-6)
  }

  void test_cache_calculation_when_x_is_up() {

    // Creates a detector with dimensions x=0.02, y=0.04, z=0.06
    auto reflWS = WorkspaceCreationHelper::create2DWorkspaceWithReflectometryInstrument();

    // Replace the instrument with a copy in another reference frame
    reflWS->setInstrument(
        withReferenceFrame(*reflWS, std::make_shared<ReferenceFrame>(X /*up*/, Y /*along beam*/, Left, "0,0,0")));

    DetectorAngularCache cache = initAngularCaches(reflWS.get());

    TS_ASSERT_DELTA(0.02, cache.detectorHeights[0], 1e6);
  }

  void test_cache_calculation_when_z_is_up() {

    // Creates a detector with dimensions x=0.02, y=0.04, z=0.06
    auto reflWS = WorkspaceCreationHelper::create2DWorkspaceWithReflectometryInstrument();

    // Replace the instrument with a copy in another reference frame
    reflWS->setInstrument(
        withReferenceFrame(*reflWS, std::make_shared<ReferenceFrame>(Z /*up*/, X /*along beam*/, Left, "0,0,0")));

    DetectorAngularCache cache = initAngularCaches(reflWS.get());

    TS_ASSERT_DELTA(0.06, cache.detectorHeights[0], 1e6);
  }
};
