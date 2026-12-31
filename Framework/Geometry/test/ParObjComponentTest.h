// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ObjComponentView.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/Track.h"
#include "MantidGeometry/Surfaces/Cylinder.h"
#include "MantidGeometry/Surfaces/Plane.h"
#include "MantidGeometry/Surfaces/Quadratic.h"
#include "MantidGeometry/Surfaces/Sphere.h"
#include "MantidKernel/Exception.h"
#include <cxxtest/TestSuite.h>

#include <memory>

using namespace Mantid::Kernel;
using namespace Mantid::Geometry;

class ParObjComponentTest : public CxxTest::TestSuite {
public:
  void testNameConstructor() {
    // A parametrized component is a view of a beamline, so the component sits in an instrument, which is its parent
    auto const placed = placedUnder(nullptr, V3D(), Quat(), V3D(), Quat(), "objComp1");
    ObjComponentView const pobjComp(placed.beamline, placed.index);

    TS_ASSERT_EQUALS(pobjComp.getName(), "objComp1");
    TS_ASSERT(pobjComp.getParent());
    TS_ASSERT_EQUALS(pobjComp.getParent()->getName(), "parent");
  }

  void testNameParentConstructor() {
    BeamlineBuilder builder;
    auto const parent = builder.addAssembly(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "Parent");
    builder.addObjComponent(parent, "objComp1", V3D(), Quat(), nullptr);
    auto const beamline = writable(builder);
    ObjComponentView const pobjComp(beamline, beamline->componentInfo->indexOfAny("objComp1"));

    TS_ASSERT_EQUALS(pobjComp.getName(), "objComp1");
    TS_ASSERT(pobjComp.getParent());
    TS_ASSERT_EQUALS(pobjComp.getParent()->getName(), "Parent");
  }

  void testThrowsWithoutBeamline() {
    TS_ASSERT_THROWS(ObjComponentView(std::shared_ptr<BeamlineRef const>(), 0), const std::invalid_argument &);
    TS_ASSERT_THROWS(ObjComponentView(std::make_shared<BeamlineRef>(), 0), const std::invalid_argument &);
  }

  void testType() {
    auto const placed = placedUnder(nullptr, V3D(), Quat(), V3D(), Quat(), "objComp");
    ObjComponentView const pobjComp(placed.beamline, placed.index);

    TS_ASSERT_EQUALS(pobjComp.type(), "PhysicalComponent");
  }

  // The geometry of a parametrized component is read from its beamline, so each placement is a new beamline rather
  // than a change to the base component.
  void testIsValid() {
    auto const placed = cylinderUnder(V3D(), Quat());
    ObjComponentView const pocyl(placed.beamline, placed.index);
    // Check centre point
    TS_ASSERT(pocyl.isValid(V3D(10, 0, 0)));
    // Check a point that wouldn't be inside if the cylinder isn't rotated
    // correctly
    TS_ASSERT(pocyl.isValid(V3D(10, -2.5, 0)));
    // Check that a point is not inside, that would be if no rotation
    TS_ASSERT(!pocyl.isValid(V3D(11, 0, 0)));
    // Now add a parent with a rotation of its own;
    auto const placedWithParent = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    ObjComponentView const pocylWithParent(placedWithParent.beamline, placedWithParent.index);
    // Check centre point
    TS_ASSERT(pocylWithParent.isValid(V3D(0, 10, -10)));
    // Check a point that wouldn't be inside if the cylinder isn't rotated
    // correctly
    TS_ASSERT(pocylWithParent.isValid(V3D(0, 11.1, -10.5)));
    TS_ASSERT(pocylWithParent.isValid(V3D(0.5, 7, -10)));
    // Check that a point is not inside, that would be if no rotation
    TS_ASSERT(!pocylWithParent.isValid(V3D(0, 10, -11.1)));
    TS_ASSERT(!pocylWithParent.isValid(V3D(1, 10, -10)));
    // Take out component's rotation - it should make no difference because it's
    // about the cylinder axis
    auto const placedUnrotated = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)), Quat(1, 0, 0, 0));
    ObjComponentView const pocylUnrotated(placedUnrotated.beamline, placedUnrotated.index);
    // and repeat tests above
    TS_ASSERT(pocylUnrotated.isValid(V3D(0, 10, -10)));
    TS_ASSERT(pocylUnrotated.isValid(V3D(0, 10.5, -11.1)));
    TS_ASSERT(pocylUnrotated.isValid(V3D(0.5, 10, -7)));
    TS_ASSERT(!pocylUnrotated.isValid(V3D(0, 11.1, -10)));
    TS_ASSERT(!pocylUnrotated.isValid(V3D(1, 10, -10)));

    // An ObjComponent without an associated geometric object is regarded as a
    // point
    auto const placedPoint = placedUnder(nullptr, V3D(1, 2, 3), Quat(), V3D(), Quat(), "noShape");
    ObjComponentView const pcomp(placedPoint.beamline, placedPoint.index);

    // Check the exact point passes
    TS_ASSERT(pcomp.isValid(V3D(1, 2, 3)));
    // But that slightly off fails
    TS_ASSERT(!pcomp.isValid(V3D(1.0001, 2, 3)));
  }

  void testIsOnSide() {
    auto const placed = cylinderUnder(V3D(), Quat());
    ObjComponentView const pocyl(placed.beamline, placed.index);

    TS_ASSERT(pocyl.isOnSide(V3D(10.5, 0, 0)));
    TS_ASSERT(pocyl.isOnSide(V3D(9.5, 0, 0)));
    TS_ASSERT(pocyl.isOnSide(V3D(10, 1, 0.5)));
    TS_ASSERT(pocyl.isOnSide(V3D(10, -3, -0.5)));
    TS_ASSERT(pocyl.isOnSide(V3D(9.7, 1.2, 0.3)));
    TS_ASSERT(pocyl.isOnSide(V3D(10, -3.2, 0)));
    TS_ASSERT(!pocyl.isOnSide(V3D(0, 0, 0)));
    // Now add a parent with a rotation of its own;
    auto const placedWithParent = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    ObjComponentView const pocylWithParent(placedWithParent.beamline, placedWithParent.index);
    TS_ASSERT(pocylWithParent.isOnSide(V3D(0.5, 10, -10)));
    TS_ASSERT(pocylWithParent.isOnSide(V3D(0, 9, -10.5)));
    TS_ASSERT(pocylWithParent.isOnSide(V3D(0, 11.2, -10)));
    TS_ASSERT(pocylWithParent.isOnSide(V3D(0.2, 6.8, -9.6)));
    TS_ASSERT(pocylWithParent.isOnSide(V3D(-0.5, 11.2, -10)));
    TS_ASSERT(pocylWithParent.isOnSide(V3D(0, 6.8, -9.5)));
    TS_ASSERT(!pocylWithParent.isOnSide(V3D(0, 0, 0)));
    // Take out component's rotation - it should make no difference because it's
    // about the cylinder axis
    auto const placedUnrotated = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)), Quat(1, 0, 0, 0));
    ObjComponentView const pocylUnrotated(placedUnrotated.beamline, placedUnrotated.index);
    // and repeat tests above
    TS_ASSERT(pocylUnrotated.isOnSide(V3D(0.5, 10, -10)));
    TS_ASSERT(pocylUnrotated.isOnSide(V3D(0, 10.5, -9)));
    TS_ASSERT(pocylUnrotated.isOnSide(V3D(0, 10, -11.2)));
    TS_ASSERT(pocylUnrotated.isOnSide(V3D(0.2, 9.6, -6.8)));
    TS_ASSERT(pocylUnrotated.isOnSide(V3D(-0.5, 10, -11.2)));
    TS_ASSERT(pocylUnrotated.isOnSide(V3D(0, 9.5, -6.8)));
    TS_ASSERT(!pocylUnrotated.isOnSide(V3D(0, 0, 0)));

    // An ObjComponent without an associated geometric object is regarded as a
    // point
    auto const placedPoint = placedUnder(nullptr, V3D(1, 2, 3), Quat(), V3D(), Quat(), "noShape");
    ObjComponentView const pcomp(placedPoint.beamline, placedPoint.index);

    // Check the exact point passes
    TS_ASSERT(pcomp.isOnSide(V3D(1, 2, 3)));
    // But that slightly off fails
    TS_ASSERT(!pcomp.isOnSide(V3D(1.0001, 2, 3)));
  }

  void testInterceptSurface() {
    auto const placed = cylinderUnder(V3D(), Quat());
    ObjComponentView const pocyl(placed.beamline, placed.index);
    Track track(V3D(0, 0, 0), V3D(1, 0, 0));

    TS_ASSERT_EQUALS(pocyl.interceptSurface(track), 1);
    Track::LType::const_iterator it = track.cbegin();
    if (it == track.cend())
      return;
    TS_ASSERT_EQUALS(it->distFromStart, 10.5);
    TS_ASSERT_DELTA(it->distInsideObject, 1, 0.0001);
    TS_ASSERT_EQUALS(it->entryPoint, V3D(9.5, 0, 0));
    TS_ASSERT_EQUALS(it->exitPoint, V3D(10.5, 0, 0));
    // Now add a parent with a rotation of its own;
    auto const placedWithParent = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    ObjComponentView const pocylWithParent(placedWithParent.beamline, placedWithParent.index);
    // Check original track misses
    TS_ASSERT_EQUALS(pocylWithParent.interceptSurface(track), 0);
    // Create a new test track going from the origin down the line z = -y
    V3D dir(0, 1., -1.);
    dir.normalize();
    Track track2(V3D(0, 0, 0), dir);
    TS_ASSERT_EQUALS(pocylWithParent.interceptSurface(track2), 1);
    Track::LType::const_iterator it2 = track2.cbegin();
    if (it2 == track2.cend())
      return;
    TS_ASSERT_DELTA(it2->distFromStart, sqrt(2 * 10.5 * 10.5), 0.0001);
    TS_ASSERT_DELTA(it2->distInsideObject, M_SQRT2, 0.0001);
    TS_ASSERT_EQUALS(it2->entryPoint, V3D(0, 9.5, -9.5));
    TS_ASSERT_EQUALS(it2->exitPoint, V3D(0, 10.5, -10.5));

    // Calling on an ObjComponent without an associated geometric object will
    // throw
    auto const placedNoShape = placedUnder(nullptr, V3D(), Quat(), V3D(), Quat(), "noShape");
    ObjComponentView const pcomp(placedNoShape.beamline, placedNoShape.index);

    TS_ASSERT_THROWS(pcomp.interceptSurface(track), const Exception::NullPointerException &);
  }

  void testSolidAngleCappedCylinder() {
    double satol = 2e-2; // tolerance for solid angle

    auto const placed = cylinderUnder(V3D(), Quat());
    ObjComponentView const pA(placed.beamline, placed.index);

    TS_ASSERT_DELTA(pA.solidAngle(V3D(10, 1.7, 0)), 1.840302, satol);
    // Surface point
    TS_ASSERT_DELTA(pA.solidAngle(V3D(10, -1, 0.5)), 2 * M_PI, satol);

    // Add a parent with a rotation of its own;
    auto const placedWithParent = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    ObjComponentView const pAWithParent(placedWithParent.beamline, placedWithParent.index);

    // See testSolidAngleCappedCylinder in ObjectTest - these tests are a subset
    // of them
    TS_ASSERT_DELTA(pAWithParent.solidAngle(V3D(0, 11.7, -10)), 1.840302, satol);
    TS_ASSERT_DELTA(pAWithParent.solidAngle(V3D(0, 6.13333333, -10)), 1.25663708, satol);
    // internal point (should be 4pi)
    TS_ASSERT_DELTA(pAWithParent.solidAngle(V3D(0, 10, -10)), 4 * M_PI, satol);
    // surface point
    TS_ASSERT_DELTA(pAWithParent.solidAngle(V3D(0.5, 10, -10)), 2 * M_PI, satol);

    // Calling on an ObjComponent without an associated geometric object will
    // throw
    auto const placedNoShape = placedUnder(nullptr, V3D(), Quat(), V3D(), Quat(), "noShape");
    ObjComponentView const pB(placedNoShape.beamline, placedNoShape.index);

    TS_ASSERT_THROWS(pB.solidAngle(V3D(1, 2, 3)), const Exception::NullPointerException &);
  }

  void testBoundingBoxCappedCylinder() {
    // Check that getBoundingBox transforms input guess to Object coordinates
    // and
    // result back to ObjComponent
    // The cylinder sits at (10, 0, 0), rotated, and is then moved to (11, 0, 0) through ComponentInfo
    auto const placed = cylinderUnder(V3D(), Quat());
    auto &componentInfo = placed.beamline->mutableComponentInfo();
    componentInfo.setPosition(placed.index, V3D(11, 0, 0));
    ObjComponentView const pA(placed.beamline, placed.index);

    BoundingBox absoluteBox;
    pA.getBoundingBox(absoluteBox);
    TS_ASSERT_DELTA(absoluteBox.xMin(), 10.5, 1e-5);
    TS_ASSERT_DELTA(absoluteBox.xMax(), 11.5, 1e-5);
    // The same, under a parent with a rotation of its own. The move to (11, 0, 0) relative to the parent puts the
    // cylinder at (0, 10, -11).
    auto const placedWithParent = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    auto &componentInfoWithParent = placedWithParent.beamline->mutableComponentInfo();
    componentInfoWithParent.setPosition(placedWithParent.index, V3D(0, 10, -11));
    ObjComponentView const pAWithParent(placedWithParent.beamline, placedWithParent.index);
    pAWithParent.getBoundingBox(absoluteBox);
    TS_ASSERT_DELTA(absoluteBox.zMax(), -10.5, 1e-08);
    TS_ASSERT_DELTA(absoluteBox.zMin(), -11.5, 1e-08);
  }

  void testgetPointInObject() {
    // Check that getPointInObject transforms result back to ObjComponent
    auto const placed = cylinderUnder(V3D(), Quat());
    ObjComponentView const pA(placed.beamline, placed.index);

    V3D point;
    TS_ASSERT_EQUALS(pA.getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 10.0, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(point.Z(), 0.0, 1e-6);
    // Add a parent with a rotation/translation of its own;
    auto const placedWithParent = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    ObjComponentView const pAWithParent(placedWithParent.beamline, placedWithParent.index);
    TS_ASSERT_EQUALS(pAWithParent.getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 10.0, 1e-6);
    TS_ASSERT_DELTA(point.Z(), -10.0, 1e-6);
    // Cuboid not on principle axes
    std::vector<std::string> planes{"px 0.5", "px 1.5", "py -22", "py -21", "pz -0.5", "pz 0.5"};
    auto const placedCube =
        placedUnder(createCuboid(planes), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(), Quat(), "ocube");
    ObjComponentView const pD(placedCube.beamline, placedCube.index);

    TS_ASSERT_EQUALS(pD.getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 31.5, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 1.0, 1e-6);
    TS_ASSERT_DELTA(point.Z(), 0.0, 1e-6);
    // Add a parent with a rotation/translation of its own;
    auto const placedCubeWithParent = placedUnder(createCuboid(planes), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)),
                                                  V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)), "ocube");
    ObjComponentView const pDWithParent(placedCubeWithParent.beamline, placedCubeWithParent.index);
    TS_ASSERT_EQUALS(pDWithParent.getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 0, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 11, 1e-6);
    TS_ASSERT_DELTA(point.Z(), -31.5, 1e-6);
  }

private:
  struct PlacedComponent {
    std::shared_ptr<BeamlineRef> beamline;
    size_t index;
  };

  /// A writable beamline of what the builder describes, as a workspace has
  static std::shared_ptr<BeamlineRef> writable(BeamlineBuilder const &builder) {
    auto beamline = std::make_shared<BeamlineRef>(builder.build());
    beamline->writable = true;
    return beamline;
  }

  /// A writable beamline holding a component with the given shape (none if null) at pos with rotation rot, under a
  /// parent at parentPos with rotation parentRot, and the component's index in it.
  PlacedComponent placedUnder(std::shared_ptr<const IObject> const &shape, V3D const &pos, Quat const &rot,
                              V3D const &parentPos, Quat const &parentRot, std::string const &name) {
    BeamlineBuilder builder;
    auto const parent = builder.addAssembly(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "parent",
                                            parentPos, parentRot);
    builder.addObjComponent(parent, name, pos, rot, shape);
    auto const beamline = writable(builder);
    return {beamline, beamline->componentInfo->indexOfAny(name)};
  }

  /// A capped cylinder at (10, 0, 0) with rotation rot (by default 90 degrees about z), under a parent at parentPos
  /// with rotation parentRot.
  PlacedComponent cylinderUnder(V3D const &parentPos, Quat const &parentRot,
                                Quat const &rot = Quat(90.0, V3D(0, 0, 1))) {
    return placedUnder(createCappedCylinder(), V3D(10, 0, 0), rot, parentPos, parentRot, "ocyl");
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
