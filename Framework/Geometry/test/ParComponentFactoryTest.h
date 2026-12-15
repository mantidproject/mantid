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
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/GridDetectorPixel.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include <cxxtest/TestSuite.h>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

/** makeComponentView and makeDetectorView make the view class that a component's type calls for.
 */
class ParComponentFactoryTest : public CxxTest::TestSuite {
public:
  ParComponentFactoryTest() : m_instrument(makeInstrument()) {}

  void test_the_root_is_an_instrument() { TS_ASSERT_EQUALS(type("instrument"), "Instrument"); }

  void test_a_component_without_a_shape_is_a_component() { TS_ASSERT_EQUALS(type("sample"), "LogicalComponent"); }

  void test_a_component_with_a_shape_is_an_ObjComponent() {
    TS_ASSERT_EQUALS(type("source"), "PhysicalComponent");
    TS_ASSERT(std::dynamic_pointer_cast<const ObjComponent>(view("source")));
  }

  void test_an_assembly_is_a_CompAssembly() {
    TS_ASSERT(std::dynamic_pointer_cast<const CompAssembly>(view("assembly")));
    TS_ASSERT(!std::dynamic_pointer_cast<const ObjCompAssembly>(view("assembly")));
  }

  void test_an_outlined_assembly_is_an_ObjCompAssembly() {
    TS_ASSERT(std::dynamic_pointer_cast<const ObjCompAssembly>(view("tube")));
  }

  void test_a_rectangular_bank_is_a_RectangularDetector() {
    TS_ASSERT(std::dynamic_pointer_cast<const RectangularDetector>(view("bank")));
  }

  void test_a_detector_is_a_Detector() {
    auto const detector = view("detector");
    TS_ASSERT(std::dynamic_pointer_cast<const Detector>(detector));
    TS_ASSERT(!std::dynamic_pointer_cast<const GridDetectorPixel>(detector));
  }

  void test_a_pixel_of_a_bank_is_a_GridDetectorPixel() {
    auto const &componentInfo = *m_instrument->beamline()->componentInfo;
    auto const bank = view("bank");
    auto const pixel = componentInfo.detectorsInSubtree(bank->index()).front();
    TS_ASSERT(std::dynamic_pointer_cast<GridDetectorPixel>(makeDetectorView(m_instrument->beamline(), pixel)));
    TS_ASSERT(std::dynamic_pointer_cast<GridDetectorPixel>(makeComponentView(m_instrument->beamline(), pixel)));
  }

  void test_a_view_holds_the_index_and_beamline_it_was_made_for() {
    auto const index = view("assembly")->index();
    auto const made = makeComponentView(m_instrument->beamline(), index);
    TS_ASSERT_EQUALS(made->index(), index);
    TS_ASSERT_EQUALS(std::dynamic_pointer_cast<Component>(made)->beamline(), m_instrument->beamline());
  }

  void test_a_detector_view_of_a_component_that_is_not_a_detector_throws() {
    TS_ASSERT_THROWS(makeDetectorView(m_instrument->beamline(), view("assembly")->index()),
                     std::invalid_argument const &);
  }

private:
  static Instrument_sptr makeInstrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const sphere = ComponentCreationHelper::createSphere(0.01);
    builder.setSource(builder.addObjComponent(root, "source", V3D(0, 0, -10), Quat(), sphere));
    builder.setSample(builder.addComponent(root, "sample"));
    auto const assembly = builder.addAssembly(root, "assembly", V3D(0, 0, 5));
    builder.addDetector(assembly, "detector", 1, V3D(), Quat(), sphere);
    std::vector<V3D> const positions{V3D(0, 0, 0), V3D(0, 0.02, 0)};
    auto const pixel = ComponentCreationHelper::createCappedCylinder(0.01, 0.02, V3D(), V3D(0, 1, 0), "pixel");
    auto const tube = builder.addOutlineAssembly(root, "tube", V3D(1, 0, 5), Quat(),
                                                 ObjCompAssembly::createOutline(positions, pixel));
    builder.addDetector(tube, "tubePixel1", 2, positions[0], Quat(), pixel);
    builder.addDetector(tube, "tubePixel2", 3, positions[1], Quat(), pixel);
    Mantid::Beamline::PixelGridComponent grid;
    grid.nX = 2;
    grid.xStart = -0.01;
    grid.xStep = 0.01;
    grid.nY = 2;
    grid.yStart = -0.01;
    grid.yStep = 0.01;
    grid.idStart = 100;
    grid.idFillOrder = {'y', 'x', 'z'};
    grid.idStepByRow = 2;
    grid.idStep = 1;
    builder.addRectangularBank(root, "bank", V3D(-1, 0, 5), Quat(), grid, ComponentCreationHelper::createCuboid(0.004));
    return Instrument::fromBeamline(builder.build());
  }

  std::shared_ptr<const IComponent> view(std::string const &name) const {
    auto const component = m_instrument->getComponentByName(name);
    TS_ASSERT(component);
    return component;
  }

  std::string type(std::string const &name) const { return view(name)->type(); }

  Instrument_sptr m_instrument;
};
