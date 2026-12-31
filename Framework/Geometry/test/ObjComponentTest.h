// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ObjComponentView.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/Track.h"
#include "MantidGeometry/Surfaces/Cylinder.h"
#include "MantidGeometry/Surfaces/Plane.h"
#include "MantidGeometry/Surfaces/Quadratic.h"
#include "MantidGeometry/Surfaces/Sphere.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Material.h"
#include "MantidKernel/NeutronAtom.h"
#include <cxxtest/TestSuite.h>

#include <memory>

using namespace Mantid::Kernel;
using namespace Mantid::Geometry;

/** ObjComponentView, a view of a component with a shape. The geometry each placement gives is tested in
 * ParObjComponentTest.
 */
class ObjComponentTest : public CxxTest::TestSuite {
public:
  void test_material_of_a_parametrized_component_is_that_of_its_shape() {
    auto shape = ComponentCreationHelper::createCuboid(0.5);
    shape->setMaterial(Material("vanadium", Mantid::PhysicalConstants::getNeutronAtom(23, 0), 0.07));
    TS_ASSERT_EQUALS(placed(shape, V3D(), Quat(), true)->material().name(), "vanadium");
  }

  void testShape() {
    // The shape is the one the beamline holds
    IObject_const_sptr const shape(new CSGObject);
    TS_ASSERT_EQUALS(placed(shape, V3D(), Quat())->shape(), shape);
    // A component made without a shape has none
    TS_ASSERT(!placed(nullptr, V3D(), Quat())->shape());
  }

  void testType() { TS_ASSERT_EQUALS(placed(createCappedCylinder(), V3D(), Quat())->type(), "PhysicalComponent"); }

  void test_clone_is_a_view_of_the_same_component() {
    auto const original = placed(createCappedCylinder(), V3D(), Quat());
    std::unique_ptr<IComponent> const clone(original->clone());
    auto const *const view = dynamic_cast<ObjComponentView const *>(clone.get());
    TS_ASSERT(view);
    TS_ASSERT_EQUALS(clone->index(), original->index());
    TS_ASSERT_EQUALS(view->beamline(), original->beamline());
  }

  void test_makeComponentView_of_a_beamline_without_a_legacy_tree_gives_a_view_of_each_kind() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.addObjComponent(root, "finite", V3D(), Quat(), createCappedCylinder());
    builder.addObjComponent(root, "shapeless", V3D(), Quat(), nullptr);
    builder.addComponent(root, "generic");
    auto const beamline = std::make_shared<BeamlineRef>(builder.build());
    auto const &componentInfo = *beamline->componentInfo;

    TS_ASSERT(
        std::dynamic_pointer_cast<ObjComponentView>(makeComponentView(beamline, componentInfo.indexOfAny("finite"))));
    TS_ASSERT(std::dynamic_pointer_cast<ObjComponentView>(
        makeComponentView(beamline, componentInfo.indexOfAny("shapeless"))));
    auto const generic = makeComponentView(beamline, componentInfo.indexOfAny("generic"));
    TS_ASSERT(std::dynamic_pointer_cast<ComponentView>(generic));
    TS_ASSERT(!std::dynamic_pointer_cast<IObjComponent>(generic));
  }

  void test_a_move_is_seen_by_the_geometry() {
    auto const ocyl = placed(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), true);
    TS_ASSERT(ocyl->isValid(V3D(10, -2.5, 0)));
    ocyl->setPos(V3D(20, 0, 0));
    TS_ASSERT(!ocyl->isValid(V3D(10, -2.5, 0)));
    TS_ASSERT(ocyl->isValid(V3D(20, -2.5, 0)));
  }

  void testNAL_BoundingBoxCappedCylinder() {
    // Check that getBoundingBox transforms input guess to Object coordinates
    // and
    // result back to ObjComponent
    auto const A = placed(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));

    BoundingBox boundingBox;
    std::vector<V3D> ort(3);
    ort[0] = V3D(0, 0, 1); // x is now old Z
    ort[1] = V3D(1, 0, 0); // y is now old X
    ort[2] = V3D(0, 1, 0); // z is now old Y

    boundingBox.setBoxAlignment(V3D(10, 0, 0), ort);
    A->getBoundingBox(boundingBox);

    TS_ASSERT_DELTA(boundingBox.xMax(), 0.5, 1e-5);
    TS_ASSERT_DELTA(boundingBox.xMin(), -0.5, 1e-5);

    TS_ASSERT_DELTA(boundingBox.yMax(), 0.5, 1e-5);
    TS_ASSERT_DELTA(boundingBox.yMin(), -0.5, 1e-5);

    TS_ASSERT_DELTA(boundingBox.zMax(), 1.2, 1e-5);
    TS_ASSERT_DELTA(boundingBox.zMin(), -3.2, 1e-5);
  }

  void testIsValidWithScaleFactor() {
    auto const ocyl = makeWithScaleFactor(V3D(2.0, 1.0, 1.0));
    TS_ASSERT(ocyl->isValid(V3D(2.4, 0.0, 0.0)));
    TS_ASSERT(ocyl->isValid(V3D(-6.4, 0.0, 0.0)));
    TS_ASSERT(!ocyl->isValid(V3D(2.5, 0.0, 0.0)));
    TS_ASSERT(!ocyl->isValid(V3D(-6.5, 0.0, 0.0)));
    TS_ASSERT(ocyl->isValid(V3D(2.3, 0.0, 0.0)));
    TS_ASSERT(ocyl->isValid(V3D(-6.3, 0.0, 0.0)));
  }

  void testIsOnSideWithScaleFactor() {
    auto const ocyl = makeWithScaleFactor(V3D(2.0, 1.0, 1.0));
    TS_ASSERT(ocyl->isOnSide(V3D(2.4, 0.0, 0.0)));
    TS_ASSERT(ocyl->isOnSide(V3D(-6.4, 0.0, 0.0)));
    TS_ASSERT(!ocyl->isOnSide(V3D(2.5, 0.0, 0.0)));
    TS_ASSERT(!ocyl->isOnSide(V3D(-6.5, 0.0, 0.0)));
    TS_ASSERT(!ocyl->isOnSide(V3D(2.3, 0.0, 0.0)));
    TS_ASSERT(!ocyl->isOnSide(V3D(-6.3, 0.0, 0.0)));
  }

  void testInterceptSurfaceWithScaleFactor() {
    auto const ocyl = makeWithScaleFactor(V3D(2.0, 1.0, 3.0));

    Track trackScale(V3D(-6.5, 0, 0), V3D(1.0, 0, 0));
    TS_ASSERT_EQUALS(ocyl->interceptSurface(trackScale), 1);
    Track::LType::const_iterator itscale = trackScale.cbegin();
    TS_ASSERT_EQUALS(itscale->distFromStart, 8.9);
    TS_ASSERT_EQUALS(itscale->entryPoint, V3D(-6.4, 0.0, 0.0));
    TS_ASSERT_EQUALS(itscale->exitPoint, V3D(2.4, 0.0, 0.0));

    Track trackScaleY(V3D(0.0, -2, 0), V3D(0, 1.0, 0));
    TS_ASSERT_EQUALS(ocyl->interceptSurface(trackScaleY), 1);
    Track::LType::const_iterator itscaleY = trackScaleY.cbegin();
    TS_ASSERT_EQUALS(itscaleY->distFromStart, 2.5);
    TS_ASSERT_EQUALS(itscaleY->entryPoint, V3D(0.0, -0.5, 0.0));
    TS_ASSERT_EQUALS(itscaleY->exitPoint, V3D(0.0, 0.5, 0.0));

    Track trackScaleW(V3D(0, 0, -5), V3D(0, 0, 1));
    TS_ASSERT_EQUALS(ocyl->interceptSurface(trackScaleW), 1);
    Track::LType::const_iterator itscaleW = trackScaleW.cbegin();
    TS_ASSERT_DELTA(itscaleW->distFromStart, 6.5, 1e-6);
    TS_ASSERT_EQUALS(itscaleW->entryPoint, V3D(0, 0, -1.5));
    TS_ASSERT_EQUALS(itscaleW->exitPoint, V3D(0, 0, +1.5));
  }

  void testBoundingBoxWithScaleFactor() {
    auto const A = makeWithScaleFactor(V3D(2.0, 1.0, 1.0));
    BoundingBox bbox;
    A->getBoundingBox(bbox);
    TS_ASSERT_DELTA(bbox.xMax(), 2.4, 0.00001);
    TS_ASSERT_DELTA(bbox.xMin(), -6.4, 0.00001);
  }

  void testPointInObjectWithScaleFactor() {
    auto const A = makeWithScaleFactor(V3D(2.0, 1.0, 1.0));
    V3D scalept;
    TS_ASSERT_EQUALS(A->getPointInObject(scalept), 1);
    TS_ASSERT_DELTA(scalept.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(scalept.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(scalept.Z(), 0.0, 1e-6);
  }

  void testPointInObjectWithScaleFactor2() {
    auto const A = makeWithScaleFactor(V3D(2.0, 1.0, 1.0), V3D(), Quat(90.0, V3D(0, 0, 1)));
    V3D scalept(0, 0, 0);
    TS_ASSERT_EQUALS(A->getPointInObject(scalept), 1);
    TS_ASSERT_DELTA(scalept.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(scalept.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(scalept.Z(), 0.0, 1e-6);
  }

  void testPointInObjectWithScaleFactorAndWithOffset() {
    auto const A = makeWithScaleFactor(V3D(2.0, 1.0, 1.0), V3D(10, 0, 0));
    V3D scalept(0, 0, 0);
    TS_ASSERT_EQUALS(A->getPointInObject(scalept), 1);
    TS_ASSERT_DELTA(scalept.X(), 10.0, 1e-6);
    TS_ASSERT_DELTA(scalept.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(scalept.Z(), 0.0, 1e-6);
  }

  void testSolidAngleCappedCylinderWithScaleFactor() {
    auto const A = makeWithScaleFactor(V3D(2.0, 1.0, 1.0), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));
    double satol = 3e-3; // tolerance for solid angle

    // this point should be 0.5 above the cylinder on its axis of sym
    TS_ASSERT_DELTA(A->solidAngle(V3D(10, 2.9, 0)), 1.840302, satol);
    // Surface point on the edge of cylinder
    TS_ASSERT_DELTA(A->solidAngle(V3D(10, 2.4001, 0)), 2 * M_PI, 1e-2);
    // Internal point
    TS_ASSERT_DELTA(A->solidAngle(V3D(10, 0, 0)), 4 * M_PI, satol);

    // The same component under a parent at (0, 10, 0), with no rotation of its own
    auto const AWithParent =
        makeWithScaleFactor(V3D(2.0, 1.0, 1.0), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0));

    // See testSolidAngleCappedCylinder in ObjectTest - these tests are a subset
    // of them
    // assume this is the same position as above
    TS_ASSERT_DELTA(AWithParent->solidAngle(V3D(10, 12.9, 0)), 1.840302, satol);
    // internal point (should be 4pi)
    TS_ASSERT_DELTA(AWithParent->solidAngle(V3D(10, 10, 0)), 4 * M_PI, satol);

    // Calling on a component without a shape throws
    TS_ASSERT_THROWS(placed(nullptr, V3D(), Quat())->solidAngle(V3D(1, 2, 3)), const Exception::NullPointerException &)
  }

private:
  /// A view of a component with the given shape (none if null) at pos with rotation rot, under a parent at parentPos,
  /// with the given scale factor, in a beamline built for it: writable, as a workspace's, if isWritable.
  static std::shared_ptr<ObjComponentView> placed(std::shared_ptr<const IObject> const &shape, V3D const &pos,
                                                  Quat const &rot, bool const isWritable = false,
                                                  V3D const &parentPos = V3D(), V3D const &scale = V3D(1, 1, 1)) {
    BeamlineBuilder builder;
    auto const parent =
        builder.addAssembly(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "parent", parentPos);
    builder.setScaleFactor(builder.addObjComponent(parent, "ocyl", pos, rot, shape), scale);
    auto const beamline = std::make_shared<BeamlineRef>(builder.build());
    beamline->writable = isWritable;
    return std::make_shared<ObjComponentView>(beamline, beamline->componentInfo->indexOfAny("ocyl"));
  }

  /// A capped cylinder, scaled, at pos with rotation rot under a parent at parentPos
  std::shared_ptr<ObjComponentView> makeWithScaleFactor(const V3D &scale, const V3D &pos = V3D(),
                                                        const Quat &rot = Quat(), const V3D &parentPos = V3D()) {
    return placed(createCappedCylinder(), pos, rot, false, parentPos, scale);
  }

  std::shared_ptr<CSGObject> createCappedCylinder() {
    std::string C31 = "cx 0.5"; // cylinder x-axis radius 0.5
    std::string C32 = "px 1.2";
    std::string C33 = "px -3.2";

    // First create some surfaces
    std::map<int, std::shared_ptr<Surface>> CylSurMap;
    CylSurMap[31] = std::make_shared<Cylinder>();
    CylSurMap[32] = std::make_shared<Plane>();
    CylSurMap[33] = std::make_shared<Plane>();

    CylSurMap[31]->setSurface(C31);
    CylSurMap[32]->setSurface(C32);
    CylSurMap[33]->setSurface(C33);
    CylSurMap[31]->setName(31);
    CylSurMap[32]->setName(32);
    CylSurMap[33]->setName(33);

    // Capped cylinder (id 21)
    // using surface ids: 31 (cylinder) 32 (plane (top) ) and 33 (plane (base))
    std::string ObjCapCylinder = "-31 -32 33";

    auto retVal = std::make_shared<CSGObject>();
    retVal->setObject(21, ObjCapCylinder);
    retVal->populate(CylSurMap);

    return retVal;
  }

  std::shared_ptr<CSGObject> createCuboid(std::vector<std::string> &planes) {
    std::string C1 = planes[0];
    std::string C2 = planes[1];
    std::string C3 = planes[2];
    std::string C4 = planes[3];
    std::string C5 = planes[4];
    std::string C6 = planes[5];

    // Create surfaces
    std::map<int, std::shared_ptr<Surface>> CubeSurMap;
    CubeSurMap[1] = std::make_shared<Plane>();
    CubeSurMap[2] = std::make_shared<Plane>();
    CubeSurMap[3] = std::make_shared<Plane>();
    CubeSurMap[4] = std::make_shared<Plane>();
    CubeSurMap[5] = std::make_shared<Plane>();
    CubeSurMap[6] = std::make_shared<Plane>();

    CubeSurMap[1]->setSurface(C1);
    CubeSurMap[2]->setSurface(C2);
    CubeSurMap[3]->setSurface(C3);
    CubeSurMap[4]->setSurface(C4);
    CubeSurMap[5]->setSurface(C5);
    CubeSurMap[6]->setSurface(C6);
    CubeSurMap[1]->setName(1);
    CubeSurMap[2]->setName(2);
    CubeSurMap[3]->setName(3);
    CubeSurMap[4]->setName(4);
    CubeSurMap[5]->setName(5);
    CubeSurMap[6]->setName(6);

    // Cube (id 68)
    // using surface ids:  1-6
    std::string ObjCube = "1 -2 3 -4 5 -6";

    std::shared_ptr<CSGObject> retVal = std::make_shared<CSGObject>();
    retVal->setObject(68, ObjCube);
    retVal->populate(CubeSurMap);

    return retVal;
  }
};
