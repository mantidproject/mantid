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
#include "MantidGeometry/Instrument/ObjComponent.h"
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

#include "MantidKernel/Timer.h"

#include <memory>

using namespace Mantid::Kernel;
using namespace Mantid::Geometry;

class ObjComponentTest : public CxxTest::TestSuite {
public:
  void test_material_is_that_of_its_shape() {
    auto shape = ComponentCreationHelper::createCuboid(0.5);
    shape->setMaterial(Material("vanadium", Mantid::PhysicalConstants::getNeutronAtom(23, 0), 0.07));
    TS_ASSERT_EQUALS(makeObj(shape)->material().name(), "vanadium");
    TS_ASSERT_EQUALS(makeObj(shape, V3D(), Quat(), V3D(), Quat(), V3D(2, 1, 1))->material().name(), "vanadium");
  }

  void testName() {
    auto const objComp = makeObj(createCappedCylinder());
    TS_ASSERT_EQUALS(objComp->getName(), "ocyl");
    TS_ASSERT(objComp->getParent());
    TS_ASSERT_EQUALS(objComp->getParent()->getName(), "parent");
  }

  void testType() { TS_ASSERT_EQUALS(makeObj(createCappedCylinder())->type(), "PhysicalComponent"); }

  void testShape() {
    // The shape is the one the beamline holds
    auto const shape = createCappedCylinder();
    auto const objComp = makeObj(shape);
    TS_ASSERT_EQUALS(objComp->shape(), shape);
    TS_ASSERT_EQUALS(objComp->shape(), objComp->beamline()->componentInfo->sharedShape(objComp->index()));
  }

  void testIsValid() {
    auto ocyl = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));
    // Check centre point
    TS_ASSERT(ocyl->isValid(V3D(10, 0, 0)));
    // Check a point that wouldn't be inside if the cylinder isn't rotated
    // correctly
    TS_ASSERT(ocyl->isValid(V3D(10, -2.5, 0)));
    // Check that a point is not inside, that would be if no rotation
    TS_ASSERT(!ocyl->isValid(V3D(11, 0, 0)));
    // Now under a parent with a rotation of its own;
    ocyl = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0),
                   Quat(90.0, V3D(0, 1, 0)));

    // Check centre point
    TS_ASSERT(ocyl->isValid(V3D(0, 10, -10)));
    // Check a point that wouldn't be inside if the cylinder isn't rotated
    // correctly
    TS_ASSERT(ocyl->isValid(V3D(0, 11.1, -10.5)));
    TS_ASSERT(ocyl->isValid(V3D(0.5, 7, -10)));
    // Check that a point is not inside, that would be if no rotation
    TS_ASSERT(!ocyl->isValid(V3D(0, 10, -11.1)));
    TS_ASSERT(!ocyl->isValid(V3D(1, 10, -10)));
    // Take out component's rotation - it should make no difference because it's
    // about the cylinder axis
    ocyl->setRot(Quat(1, 0, 0, 0));
    // and repeat tests above
    TS_ASSERT(ocyl->isValid(V3D(0, 10, -10)));
    TS_ASSERT(ocyl->isValid(V3D(0, 10.5, -11.1)));
    TS_ASSERT(ocyl->isValid(V3D(0.5, 10, -7)));
    TS_ASSERT(!ocyl->isValid(V3D(0, 11.1, -10)));
    TS_ASSERT(!ocyl->isValid(V3D(1, 10, -10)));
  }

  void testIsOnSide() {
    auto ocyl = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));
    TS_ASSERT(ocyl->isOnSide(V3D(10.5, 0, 0)));
    TS_ASSERT(ocyl->isOnSide(V3D(9.5, 0, 0)));
    TS_ASSERT(ocyl->isOnSide(V3D(10, 1, 0.5)));
    TS_ASSERT(ocyl->isOnSide(V3D(10, -3, -0.5)));
    TS_ASSERT(ocyl->isOnSide(V3D(9.7, 1.2, 0.3)));
    TS_ASSERT(ocyl->isOnSide(V3D(10, -3.2, 0)));
    TS_ASSERT(!ocyl->isOnSide(V3D(0, 0, 0)));
    // Now under a parent with a rotation of its own;
    ocyl = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0),
                   Quat(90.0, V3D(0, 1, 0)));
    TS_ASSERT(ocyl->isOnSide(V3D(0.5, 10, -10)));
    TS_ASSERT(ocyl->isOnSide(V3D(0, 9, -10.5)));
    TS_ASSERT(ocyl->isOnSide(V3D(0, 11.2, -10)));
    TS_ASSERT(ocyl->isOnSide(V3D(0.2, 6.8, -9.6)));
    TS_ASSERT(ocyl->isOnSide(V3D(-0.5, 11.2, -10)));
    TS_ASSERT(ocyl->isOnSide(V3D(0, 6.8, -9.5)));
    TS_ASSERT(!ocyl->isOnSide(V3D(0, 0, 0)));
    // Take out component's rotation - it should make no difference because it's
    // about the cylinder axis
    ocyl->setRot(Quat(1, 0, 0, 0));
    // and repeat tests above
    TS_ASSERT(ocyl->isOnSide(V3D(0.5, 10, -10)));
    TS_ASSERT(ocyl->isOnSide(V3D(0, 10.5, -9)));
    TS_ASSERT(ocyl->isOnSide(V3D(0, 10, -11.2)));
    TS_ASSERT(ocyl->isOnSide(V3D(0.2, 9.6, -6.8)));
    TS_ASSERT(ocyl->isOnSide(V3D(-0.5, 10, -11.2)));
    TS_ASSERT(ocyl->isOnSide(V3D(0, 9.5, -6.8)));
    TS_ASSERT(!ocyl->isOnSide(V3D(0, 0, 0)));
  }

  void testInterceptSurface() {
    auto ocyl = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));
    Track track(V3D(0, 0, 0), V3D(1, 0, 0));

    TS_ASSERT_EQUALS(ocyl->interceptSurface(track), 1);
    Track::LType::const_iterator it = track.cbegin();
    if (it == track.cend())
      return;
    TS_ASSERT_EQUALS(it->distFromStart, 10.5);
    TS_ASSERT_DELTA(it->distInsideObject, 1, 0.0001);
    TS_ASSERT_EQUALS(it->entryPoint, V3D(9.5, 0, 0));
    TS_ASSERT_EQUALS(it->exitPoint, V3D(10.5, 0, 0));
    // Now under a parent with a rotation of its own;
    ocyl = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0),
                   Quat(90.0, V3D(0, 1, 0)));
    // Check original track misses
    Track track1(V3D(0, 0, 0), V3D(1, 0, 0));
    TS_ASSERT_EQUALS(ocyl->interceptSurface(track1), 0);
    // Create a new test track going from the origin down the line z = -y
    V3D dir(0., 1., -1.);
    dir.normalize();
    Track track2(V3D(0, 0, 0), dir);
    TS_ASSERT_EQUALS(ocyl->interceptSurface(track2), 1);
    Track::LType::const_iterator it2 = track2.cbegin();
    if (it2 == track2.cend())
      return;
    TS_ASSERT_DELTA(it2->distFromStart, sqrt(2 * 10.5 * 10.5), 0.0001);
    TS_ASSERT_DELTA(it2->distInsideObject, M_SQRT2, 0.0001);
    TS_ASSERT_EQUALS(it2->entryPoint, V3D(0, 9.5, -9.5));
    TS_ASSERT_EQUALS(it2->exitPoint, V3D(0, 10.5, -10.5));
  }

  void testSolidAngleCappedCylinder() {
    auto A = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));
    double satol = 2e-2; // tolerance for solid angle

    TS_ASSERT_DELTA(A->solidAngle(V3D(10, 1.7, 0)), 1.840302, satol);
    // Surface point
    TS_ASSERT_DELTA(A->solidAngle(V3D(10, -1, 0.5)), 2 * M_PI, satol);

    // Under a parent with a rotation of its own;
    A = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0),
                Quat(90.0, V3D(0, 1, 0)));

    // See testSolidAngleCappedCylinder in ObjectTest - these tests are a subset
    // of them
    TS_ASSERT_DELTA(A->solidAngle(V3D(0, 11.7, -10)), 1.840302, satol);
    TS_ASSERT_DELTA(A->solidAngle(V3D(0, 6.13333333, -10)), 1.25663708, satol);
    // internal point (should be 4pi)
    TS_ASSERT_DELTA(A->solidAngle(V3D(0, 10, -10)), 4 * M_PI, satol);
    // surface point
    TS_ASSERT_DELTA(A->solidAngle(V3D(0.5, 10, -10)), 2 * M_PI, satol);
  }

  void testBoundingBoxCappedCylinder() {
    // Check that getBoundingBox transforms input guess to Object coordinates
    // and result back to ObjComponent
    auto A = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));

    BoundingBox boundingBox;
    A->getBoundingBox(boundingBox);
    TS_ASSERT_DELTA(boundingBox.xMax(), 10.5, 1e-5);
    TS_ASSERT_DELTA(boundingBox.yMax(), 1.2, 1e-5);
    TS_ASSERT_DELTA(boundingBox.zMax(), 0.5, 1e-5);
    TS_ASSERT_DELTA(boundingBox.xMin(), 9.5, 1e-5);
    TS_ASSERT_DELTA(boundingBox.yMin(), -3.2, 1e-5);
    TS_ASSERT_DELTA(boundingBox.zMin(), -0.5, 1e-5);

    // Under a parent with a rotation of its own;
    A = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0),
                Quat(90.0, V3D(0, 1, 0)));
    boundingBox = BoundingBox();
    A->getBoundingBox(boundingBox);
    // consistent with the solid angle results
    TS_ASSERT_DELTA(boundingBox.zMax(), -9.5, 1e-5);
    TS_ASSERT_DELTA(boundingBox.zMin(), -10.5, 1e-5);
  }

  void testNAL_BoundingBoxCappedCylinder() {
    // Check that getBoundingBox transforms input guess to Object coordinates
    // and result back to ObjComponent
    auto const A = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));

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

  void testgetPointInObject() {
    // Check that getPointInObject transforms result back to ObjComponent
    auto A = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));
    V3D point;
    TS_ASSERT_EQUALS(A->getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 10.0, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 0.0, 1e-6);
    TS_ASSERT_DELTA(point.Z(), 0.0, 1e-6);
    // Under a parent with a rotation/translation of its own;
    A = makeObj(createCappedCylinder(), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0),
                Quat(90.0, V3D(0, 1, 0)));
    TS_ASSERT_EQUALS(A->getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 0.0, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 10.0, 1e-6);
    TS_ASSERT_DELTA(point.Z(), -10.0, 1e-6);
    // Cuboid not on principle axes
    std::vector<std::string> planes{"px 0.5", "px 1.5", "py -22", "py -21", "pz -0.5", "pz 0.5"};
    auto D = makeObj(createCuboid(planes), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)));
    TS_ASSERT_EQUALS(D->getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 31.5, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 1.0, 1e-6);
    TS_ASSERT_DELTA(point.Z(), 0.0, 1e-6);
    // Under a parent with a rotation/translation of its own;
    D = makeObj(createCuboid(planes), V3D(10, 0, 0), Quat(90.0, V3D(0, 0, 1)), V3D(0, 10, 0), Quat(90.0, V3D(0, 1, 0)));
    TS_ASSERT_EQUALS(D->getPointInObject(point), 1);
    TS_ASSERT_DELTA(point.X(), 0, 1e-6);
    TS_ASSERT_DELTA(point.Y(), 11., 1e-6);
    TS_ASSERT_DELTA(point.Z(), -31.5, 1e-6);
  }

  /// A capped cylinder of a workspace, scaled through ComponentInfo
  std::shared_ptr<ObjComponent> makeWithScaleFactor(const V3D &scale, const V3D &pos = V3D(), const Quat &rot = Quat(),
                                                    const V3D &parentPos = V3D()) {
    return makeObj(createCappedCylinder(), pos, rot, parentPos, Quat(), scale);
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
  }

private:
  /// A view of an ObjComponent named ocyl of the given shape, at `pos` with rotation `rot` relative to an assembly
  /// named parent at `parentPos` with rotation `parentRot`. Writable, as a workspace's, so that it can be moved and
  /// scaled; scaled by `scale`.
  static std::shared_ptr<ObjComponent> makeObj(std::shared_ptr<const IObject> shape, V3D const &pos = V3D(),
                                               Quat const &rot = Quat(), V3D const &parentPos = V3D(),
                                               Quat const &parentRot = Quat(), V3D const &scale = V3D(1, 1, 1)) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "Instrument");
    auto const parent = builder.addAssembly(root, "parent", parentPos, parentRot);
    builder.addObjComponent(parent, "ocyl", pos, rot, std::move(shape));
    auto const instrument = ComponentCreationHelper::writableCopy(*Instrument::fromBeamline(builder.build()));
    auto const obj = std::const_pointer_cast<ObjComponent>(
        std::dynamic_pointer_cast<const ObjComponent>(instrument->getComponentByName("ocyl")));
    TS_ASSERT(obj);
    if (scale != V3D(1, 1, 1)) {
      instrument->beamline()->mutableComponentInfo().setScaleFactor(obj->index(), scale);
    }
    return obj;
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

  std::shared_ptr<CSGObject> createCappedCylinder2() {
    std::string C31 = "cx 0.5"; // cylinder x-axis radius 0.5
    std::string C32 = "px -1.0";
    std::string C33 = "px -3.0";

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

    std::shared_ptr<CSGObject> retVal = std::make_shared<CSGObject>();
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
