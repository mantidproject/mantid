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
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

/** ObjCompAssembly is a view of an assembly with an outline shape, such as a tube of pixels.
 */
class ObjCompAssemblyTest : public CxxTest::TestSuite {
public:
  void testType() { TS_ASSERT_EQUALS(makeTube()->type(), "ObjCompAssembly"); }

  void test_a_view_of_an_outlined_assembly() {
    auto const tube = makeTube();
    TS_ASSERT_EQUALS(tube->getName(), "BankName");
    TS_ASSERT_EQUALS(tube->getParent()->getName(), "instrument");
    TS_ASSERT_EQUALS(tube->getPos(), V3D(1, 0, 0));
    TS_ASSERT_EQUALS(tube->nelements(), 3);
    auto const &children = tube->beamline()->componentInfo->children(tube->index());
    for (int i = 0; i < tube->nelements(); ++i) {
      TS_ASSERT_EQUALS((*tube)[i]->index(), children[i]);
    }
    TS_ASSERT_EQUALS((*tube)[0]->getName(), "Det1Name");
    TS_ASSERT_EQUALS((*tube)[2]->getPos(), V3D(1, 0.3, 0));
  }

  void test_getChildren_and_getComponentByName() {
    auto const tube = makeTube();
    std::vector<IComponent_const_sptr> children;
    tube->getChildren(children, true);
    TS_ASSERT_EQUALS(children.size(), 3);
    auto const det2 = tube->getComponentByName("Det2Name");
    TS_ASSERT(det2);
    TS_ASSERT_EQUALS(det2->getPos(), V3D(1, 0.1, 0));
    TS_ASSERT(!tube->getComponentByName("NoSuchName"));
  }

  void test_the_outline_is_the_shape_in_the_beamline() {
    auto const tube = makeTube();
    auto const &componentInfo = *tube->beamline()->componentInfo;
    TS_ASSERT_EQUALS(tube->shape(), componentInfo.sharedShape(tube->index()));
    BoundingBox box;
    tube->getBoundingBox(box);
    // The outline covers the three pixels of the tube
    TS_ASSERT_DELTA(box.yMin(), -0.1, 1e-6);
    TS_ASSERT_DELTA(box.yMax(), 0.5, 1e-6);
  }

  void test_moving_a_tube_of_a_workspace_moves_its_pixels() {
    auto const tube = makeTube(true);
    tube->translate(V3D(0, 0, 1));
    TS_ASSERT_EQUALS(tube->getPos(), V3D(1, 0, 1));
    TS_ASSERT_EQUALS((*tube)[2]->getPos(), V3D(1, 0.3, 1));
  }

  void testCreateOutlineCylinder() {
    std::vector<V3D> const positions{V3D(0, -0.1, 0), V3D(0, 0.1, 0), V3D(0, 0.3, 0)};
    auto const shape = ObjCompAssembly::createOutline(positions, stick());
    TS_ASSERT(shape);

    detail::ShapeInfo::GeometryShape otype;
    std::vector<V3D> vectors;
    double radius, height, innerRadius;
    shape->GetObjectGeom(otype, vectors, innerRadius, radius, height);

    TS_ASSERT_EQUALS(otype, detail::ShapeInfo::GeometryShape::CYLINDER);
    TS_ASSERT_EQUALS(radius, 0.1);
    TS_ASSERT_EQUALS(height, 0.6);
  }

  void test_an_outline_needs_positions_and_a_shape() {
    TS_ASSERT_THROWS(ObjCompAssembly::createOutline({}, nullptr),
                     Mantid::Kernel::Exception::InstrumentDefinitionError const &);
    TS_ASSERT_THROWS(ObjCompAssembly::createOutline({V3D(), V3D(0, 1, 0)}, nullptr),
                     Mantid::Kernel::Exception::InstrumentDefinitionError const &);
  }

  void test_fail_CreateOutline_for_wrong_component_type() {
    std::stringstream obj_str;
    obj_str << "<sphere id=\"A\">";
    obj_str << "<centre x=\"4.1\"  y=\"2.1\" z=\"8.1\" />";
    obj_str << "<radius val=\"0.1\" />";
    obj_str << "</sphere>";
    auto s = Mantid::Geometry::ShapeFactory().createShape(obj_str.str());
    std::vector<V3D> const positions{V3D(0, -0.1, 0), V3D(0, 0.1, 0), V3D(0, 0.3, 0)};

    TS_ASSERT_THROWS(ObjCompAssembly::createOutline(positions, s), const std::runtime_error &);
  }

private:
  /// A cylinder of radius 0.1 and height 0.2 along y
  static std::shared_ptr<IObject> stick() {
    std::stringstream obj_str;
    obj_str << "<cylinder id=\"stick\">";
    obj_str << "<centre-of-bottom-base ";
    obj_str << R"(x="0" y="0" z="0" />)";
    obj_str << R"(<axis x="0" y="1" z="0" /> )";
    obj_str << "<radius val=\"0.1\" />";
    obj_str << "<height val=\"0.2\" />";
    obj_str << "</cylinder>";
    return Mantid::Geometry::ShapeFactory().createShape(obj_str.str());
  }

  /// A tube named BankName at (1, 0, 0) of three stick pixels along y, outlined. Writable, as a workspace's, if asked.
  static std::shared_ptr<ObjCompAssembly> makeTube(bool const writable = false) {
    std::vector<V3D> const positions{V3D(0, -0.1, 0), V3D(0, 0.1, 0), V3D(0, 0.3, 0)};
    auto const pixel = stick();
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const tube = builder.addOutlineAssembly(root, "BankName", V3D(1, 0, 0), Quat(),
                                                 ObjCompAssembly::createOutline(positions, pixel));
    for (size_t i = 0; i < positions.size(); ++i) {
      builder.addDetector(tube, "Det" + std::to_string(i + 1) + "Name", static_cast<int>(i + 1), positions[i], Quat(),
                          pixel);
    }
    Instrument_const_sptr instrument = Instrument::fromBeamline(builder.build());
    if (writable) {
      instrument = ComponentCreationHelper::writableCopy(*instrument);
    }
    auto const assembly = std::const_pointer_cast<ObjCompAssembly>(
        std::dynamic_pointer_cast<const ObjCompAssembly>(instrument->getComponentByName("BankName")));
    TS_ASSERT(assembly);
    return assembly;
  }
};
