// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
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
    auto const [instrument, pmap, objComp] = placedUnder("objComp1", nullptr, V3D(), Quat(), V3D(), Quat());
    ObjComponent pobjComp(objComp, pmap.get());

    TS_ASSERT_EQUALS(pobjComp.getName(), "objComp1");
    TS_ASSERT_EQUALS(pobjComp.getFullName(), "Instrument/parent/objComp1");
  }

  void testNameParentConstructor() {
    auto const [instrument, pmap, objComp] = placedUnder("objComp1", nullptr, V3D(), Quat(), V3D(), Quat());
    ObjComponent pobjComp(objComp, pmap.get());

    TS_ASSERT_EQUALS(pobjComp.getName(), "objComp1");
    TS_ASSERT(pobjComp.getParent());
    TS_ASSERT_EQUALS(pobjComp.getParent()->getName(), "parent");
  }

  void testType() {
    auto const [instrument, pmap, objComp] = placedUnder("objComp", nullptr, V3D(), Quat(), V3D(), Quat());
    ObjComponent pobjComp(objComp, pmap.get());

    TS_ASSERT_EQUALS(pobjComp.type(), "PhysicalComponent");
  }

  void testIsValid() {
    {
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(), Quat());
      ObjComponent pocyl(ocyl, pmap.get());
      // Check centre point
      TS_ASSERT(pocyl.isValid(V3D(10, 0, 0)));
      // Check a point that wouldn't be inside if the cylinder isn't rotated
      // correctly
      TS_ASSERT(pocyl.isValid(V3D(10, -2.5, 0)));
      // Check that a point is not inside, that would be if no rotation
      TS_ASSERT(!pocyl.isValid(V3D(11, 0, 0)));
    }
    {
      // Under a parent with a rotation of its own
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
      ObjComponent pocyl(ocyl, pmap.get());
      // Check centre point
      TS_ASSERT(pocyl.isValid(V3D(0, 10, -10)));
      // Check a point that wouldn't be inside if the cylinder isn't rotated
      // correctly
      TS_ASSERT(pocyl.isValid(V3D(0, 11.1, -10.5)));
      TS_ASSERT(pocyl.isValid(V3D(0.5, 7, -10)));
      // Check that a point is not inside, that would be if no rotation
      TS_ASSERT(!pocyl.isValid(V3D(0, 10, -11.1)));
      TS_ASSERT(!pocyl.isValid(V3D(1, 10, -10)));
    }
    {
      // Without the component's rotation, which is about the cylinder axis, so it makes no difference
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)), Quat());
      ObjComponent pocyl(ocyl, pmap.get());
      TS_ASSERT(pocyl.isValid(V3D(0, 10, -10)));
      TS_ASSERT(pocyl.isValid(V3D(0, 10.5, -11.1)));
      TS_ASSERT(pocyl.isValid(V3D(0.5, 10, -7)));
      TS_ASSERT(!pocyl.isValid(V3D(0, 11.1, -10)));
      TS_ASSERT(!pocyl.isValid(V3D(1, 10, -10)));
    }

    // An ObjComponent without an associated geometric object is regarded as a
    // point
    auto const [instrument, pmap, comp] = placedUnder("noShape", nullptr, V3D(1, 2, 3), Quat(), V3D(), Quat());
    ObjComponent pcomp(comp, pmap.get());

    // Check the exact point passes
    TS_ASSERT(pcomp.isValid(V3D(1, 2, 3)));
    // But that slightly off fails
    TS_ASSERT(!pcomp.isValid(V3D(1.0001, 2, 3)));
  }

  void testIsOnSide() {
    {
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(), Quat());
      ObjComponent pocyl(ocyl, pmap.get());
      TS_ASSERT(pocyl.isOnSide(V3D(10.5, 0, 0)));
      TS_ASSERT(pocyl.isOnSide(V3D(9.5, 0, 0)));
      TS_ASSERT(pocyl.isOnSide(V3D(10, 1, 0.5)));
      TS_ASSERT(pocyl.isOnSide(V3D(10, -3, -0.5)));
      TS_ASSERT(pocyl.isOnSide(V3D(9.7, 1.2, 0.3)));
      TS_ASSERT(pocyl.isOnSide(V3D(10, -3.2, 0)));
      TS_ASSERT(!pocyl.isOnSide(V3D(0, 0, 0)));
    }
    {
      // Under a parent with a rotation of its own
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
      ObjComponent pocyl(ocyl, pmap.get());
      TS_ASSERT(pocyl.isOnSide(V3D(0.5, 10, -10)));
      TS_ASSERT(pocyl.isOnSide(V3D(0, 9, -10.5)));
      TS_ASSERT(pocyl.isOnSide(V3D(0, 11.2, -10)));
      TS_ASSERT(pocyl.isOnSide(V3D(0.2, 6.8, -9.6)));
      TS_ASSERT(pocyl.isOnSide(V3D(-0.5, 11.2, -10)));
      TS_ASSERT(pocyl.isOnSide(V3D(0, 6.8, -9.5)));
      TS_ASSERT(!pocyl.isOnSide(V3D(0, 0, 0)));
    }
    {
      // Without the component's rotation, which is about the cylinder axis, so it makes no difference
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)), Quat());
      ObjComponent pocyl(ocyl, pmap.get());
      TS_ASSERT(pocyl.isOnSide(V3D(0.5, 10, -10)));
      TS_ASSERT(pocyl.isOnSide(V3D(0, 10.5, -9)));
      TS_ASSERT(pocyl.isOnSide(V3D(0, 10, -11.2)));
      TS_ASSERT(pocyl.isOnSide(V3D(0.2, 9.6, -6.8)));
      TS_ASSERT(pocyl.isOnSide(V3D(-0.5, 10, -11.2)));
      TS_ASSERT(pocyl.isOnSide(V3D(0, 9.5, -6.8)));
      TS_ASSERT(!pocyl.isOnSide(V3D(0, 0, 0)));
    }

    // An ObjComponent without an associated geometric object is regarded as a
    // point
    auto const [instrument, pmap, comp] = placedUnder("noShape", nullptr, V3D(1, 2, 3), Quat(), V3D(), Quat());
    ObjComponent pcomp(comp, pmap.get());

    // Check the exact point passes
    TS_ASSERT(pcomp.isOnSide(V3D(1, 2, 3)));
    // But that slightly off fails
    TS_ASSERT(!pcomp.isOnSide(V3D(1.0001, 2, 3)));
  }

  void testInterceptSurface() {
    Track track(V3D(0, 0, 0), V3D(1, 0, 0));
    {
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(), Quat());
      ObjComponent pocyl(ocyl, pmap.get());

      TS_ASSERT_EQUALS(pocyl.interceptSurface(track), 1);
      Track::LType::const_iterator it = track.cbegin();
      if (it == track.cend())
        return;
      TS_ASSERT_EQUALS(it->distFromStart, 10.5);
      TS_ASSERT_DELTA(it->distInsideObject, 1, 0.0001);
      TS_ASSERT_EQUALS(it->entryPoint, V3D(9.5, 0, 0));
      TS_ASSERT_EQUALS(it->exitPoint, V3D(10.5, 0, 0));
    }
    {
      // Under a parent with a rotation of its own
      auto const [instrument, pmap, ocyl] = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
      ObjComponent pocyl(ocyl, pmap.get());
      // Check original track misses
      Track track1(V3D(0, 0, 0), V3D(1, 0, 0));
      TS_ASSERT_EQUALS(pocyl.interceptSurface(track1), 0);
      // Create a new test track going from the origin down the line z = -y
      V3D dir(0, 1., -1.);
      dir.normalize();
      Track track2(V3D(0, 0, 0), dir);
      TS_ASSERT_EQUALS(pocyl.interceptSurface(track2), 1);
      Track::LType::const_iterator it2 = track2.cbegin();
      if (it2 == track2.cend())
        return;
      TS_ASSERT_DELTA(it2->distFromStart, sqrt(2 * 10.5 * 10.5), 0.0001);
      TS_ASSERT_DELTA(it2->distInsideObject, M_SQRT2, 0.0001);
      TS_ASSERT_EQUALS(it2->entryPoint, V3D(0, 9.5, -9.5));
      TS_ASSERT_EQUALS(it2->exitPoint, V3D(0, 10.5, -10.5));
    }

    // Calling on an ObjComponent without an associated geometric object will
    // throw
    auto const [instrument, pmap, comp] = placedUnder("noShape", nullptr, V3D(), Quat(), V3D(), Quat());
    ObjComponent pcomp(comp, pmap.get());

    TS_ASSERT_THROWS(pcomp.interceptSurface(track), const Exception::NullPointerException &);
  }

  void testSolidAngleCappedCylinder() {
    double satol = 2e-2; // tolerance for solid angle
    {
      auto const [instrument, pmap, A] = cylinderUnder(V3D(), Quat());
      ObjComponent pA(A, pmap.get());

      TS_ASSERT_DELTA(pA.solidAngle(V3D(10, 1.7, 0)), 1.840302, satol);
      // Surface point
      TS_ASSERT_DELTA(pA.solidAngle(V3D(10, -1, 0.5)), 2 * M_PI, satol);
    }
    {
      // Under a parent with a rotation of its own
      auto const [instrument, pmap, A] = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
      ObjComponent pA(A, pmap.get());

      // See testSolidAngleCappedCylinder in ObjectTest - these tests are a subset
      // of them
      TS_ASSERT_DELTA(pA.solidAngle(V3D(0, 11.7, -10)), 1.840302, satol);
      TS_ASSERT_DELTA(pA.solidAngle(V3D(0, 6.13333333, -10)), 1.25663708, satol);
      // internal point (should be 4pi)
      TS_ASSERT_DELTA(pA.solidAngle(V3D(0, 10, -10)), 4 * M_PI, satol);
      // surface point
      TS_ASSERT_DELTA(pA.solidAngle(V3D(0.5, 10, -10)), 2 * M_PI, satol);
    }

    // Calling on an ObjComponent without an associated geometric object will
    // throw
    auto const [instrument, pmap, B] = placedUnder("noShape", nullptr, V3D(), Quat(), V3D(), Quat());
    ObjComponent pB(B, pmap.get());

    TS_ASSERT_THROWS(pB.solidAngle(V3D(1, 2, 3)), const Exception::NullPointerException &);
  }

  void testBoundingBoxCappedCylinder() {
    // Check that getBoundingBox transforms input guess to Object coordinates
    // and
    // result back to ObjComponent
    // The cylinder sits at (10, 0, 0), rotated, and is then moved to (11, 0, 0) through ComponentInfo
    auto const [instrument, pmap, A] = cylinderUnder(V3D(), Quat());
    auto &componentInfo = pmap->mutableComponentInfo();
    componentInfo.setPosition(A->index(), V3D(11, 0, 0));
    ObjComponent pA(A, pmap.get());

    BoundingBox absoluteBox;
    pA.getBoundingBox(absoluteBox);
    TS_ASSERT_DELTA(absoluteBox.xMin(), 10.5, 1e-5);
    TS_ASSERT_DELTA(absoluteBox.xMax(), 11.5, 1e-5);
    // The same, under a parent with a rotation of its own. The move to (11, 0, 0) relative to the parent puts the
    // cylinder at (0, 10, -11).
    auto const [instrumentWithParent, pmapWithParent, AWithParent] =
        cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    auto &componentInfoWithParent = pmapWithParent->mutableComponentInfo();
    componentInfoWithParent.setPosition(AWithParent->index(), V3D(0, 10, -11));
    ObjComponent pAWithParent(AWithParent, pmapWithParent.get());
    pAWithParent.getBoundingBox(absoluteBox);
    TS_ASSERT_DELTA(absoluteBox.zMax(), -10.5, 1e-08);
    TS_ASSERT_DELTA(absoluteBox.zMin(), -11.5, 1e-08);
  }

  void testgetPointInObject() {
    // Check that getPointInObject transforms result back to ObjComponent
    V3D point;
    {
      auto const [instrument, pmap, A] = cylinderUnder(V3D(), Quat());
      ObjComponent pA(A, pmap.get());
      TS_ASSERT_EQUALS(pA.getPointInObject(point), 1);
      TS_ASSERT_DELTA(point.X(), 10.0, 1e-6);
      TS_ASSERT_DELTA(point.Y(), 0.0, 1e-6);
      TS_ASSERT_DELTA(point.Z(), 0.0, 1e-6);
    }
    {
      // Under a parent with a rotation/translation of its own
      auto const [instrument, pmap, A] = cylinderUnder(V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
      ObjComponent pA(A, pmap.get());
      TS_ASSERT_EQUALS(pA.getPointInObject(point), 1);
      TS_ASSERT_DELTA(point.X(), 0.0, 1e-6);
      TS_ASSERT_DELTA(point.Y(), 10.0, 1e-6);
      TS_ASSERT_DELTA(point.Z(), -10.0, 1e-6);
    }
    // Cuboid not on principle axes
    std::vector<std::string> planes{"px 0.5", "px 1.5", "py -22", "py -21", "pz -0.5", "pz 0.5"};
    {
      auto const [instrument, pmap, D] =
          placedUnder("ocube", createCuboid(planes), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(), Quat());
      ObjComponent pD(D, pmap.get());
      TS_ASSERT_EQUALS(pD.getPointInObject(point), 1);
      TS_ASSERT_DELTA(point.X(), 31.5, 1e-6);
      TS_ASSERT_DELTA(point.Y(), 1.0, 1e-6);
      TS_ASSERT_DELTA(point.Z(), 0.0, 1e-6);
    }
    {
      // Under a parent with a rotation/translation of its own
      auto const [instrument, pmap, D] = placedUnder("ocube", createCuboid(planes), V3D(10, 0, 0),
                                                     Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
      ObjComponent pD(D, pmap.get());
      TS_ASSERT_EQUALS(pD.getPointInObject(point), 1);
      TS_ASSERT_DELTA(point.X(), 0, 1e-6);
      TS_ASSERT_DELTA(point.Y(), 11, 1e-6);
      TS_ASSERT_DELTA(point.Z(), -31.5, 1e-6);
    }
  }

private:
  struct Placed {
    std::shared_ptr<Instrument> instrument;
    ParameterMap_sptr pmap;
    ObjComponent *component;
  };
  /// An instrument holding a component with the given shape (none if null) at pos with rotation rot, under a parent at
  /// parentPos with rotation parentRot. The instrument owns the components and has a map attached to it.
  Placed placedUnder(std::string const &name, std::shared_ptr<IObject> const &shape, const V3D &pos, const Quat &rot,
                     const V3D &parentPos, const Quat &parentRot) {
    auto instrument = std::make_shared<Instrument>("Instrument");
    auto *const parent = new CompAssembly("parent", instrument.get());
    parent->setPos(parentPos);
    parent->setRot(parentRot);
    auto *const component = shape ? new ObjComponent(name, shape, parent) : new ObjComponent(name, parent);
    parent->add(component);
    component->setPos(pos);
    component->setRot(rot);
    auto pmap = std::make_shared<ParameterMap>();
    pmap->setInstrument(instrument.get());
    return {instrument, pmap, component};
  }

  /// A capped cylinder at (10, 0, 0) with rotation rot, by default 90 degrees about z, under a parent at parentPos
  /// with rotation parentRot. See placedUnder.
  Placed cylinderUnder(const V3D &parentPos, const Quat &parentRot, const Quat &rot = Quat(90.0, V3D(0, 0, 1))) {
    return placedUnder("ocyl", createCappedCylinder(), V3D(10, 0, 0), rot, parentPos, parentRot);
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
