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
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ObjComponentView.h"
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
using ComponentCreationHelper::createMinimalComponent;
using ComponentCreationHelper::createMinimalObjComponent;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ObjCompAssemblyTest : public CxxTest::TestSuite {
public:
  void testNameValueConstructor() {
    ObjCompAssembly q("Name");
    TS_ASSERT_EQUALS(q.nelements(), 0);
    TS_ASSERT_THROWS(q[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(q.getName(), "Name");
    TS_ASSERT(!q.getParent());
    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q.getRelativePos(), q.getPos());
  }

  void testNameParentValueConstructor() {
    ObjCompAssembly *parent = new ObjCompAssembly("Parent");
    // name and parent
    ObjCompAssembly *q = new ObjCompAssembly("Child", parent);
    TS_ASSERT_EQUALS(q->getName(), "Child");
    TS_ASSERT_EQUALS(q->nelements(), 0);
    TS_ASSERT_THROWS((*q)[0], const std::runtime_error &);
    // check the parent
    TS_ASSERT(q->getParent());
    TS_ASSERT_EQUALS(q->getParent()->getName(), parent->getName());

    TS_ASSERT_EQUALS(q->getPos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q->getRelativeRot(), Quat(1, 0, 0, 0));
    // as the parent is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q->getRelativePos(), q->getPos());
    delete parent;
  }

  void testAddBad() {
    ObjCompAssembly bank("BankName");
    auto const det1 = createMinimalComponent("Det1Name");
    TS_ASSERT_THROWS(bank.add(det1.get()), const Mantid::Kernel::Exception::InstrumentDefinitionError &);
  }

  void test_a_tree_made_from_a_beamline_holds_views_of_the_components_with_a_shape() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const tube = builder.addOutlineAssembly(root, "tube", V3D(), Quat(), nullptr);
    builder.addObjComponent(tube, "piece", V3D(0, 1, 0), Quat(), ComponentCreationHelper::createCuboid(0.5));
    auto const instrument = ComponentCreationHelper::instrumentFrom(builder);

    auto const assembly = std::dynamic_pointer_cast<ObjCompAssembly const>(instrument->getComponentByName("tube"));
    TS_ASSERT(assembly);
    TS_ASSERT_EQUALS(assembly->nelements(), 1);
    auto const piece = std::dynamic_pointer_cast<ObjComponentView const>((*assembly)[0]);
    TS_ASSERT(piece);
    TS_ASSERT_EQUALS(piece->getName(), "piece");
    TS_ASSERT_EQUALS(piece->getPos(), V3D(0, 1, 0));
    TS_ASSERT_EQUALS(piece->getParent()->getName(), "tube");
  }

  void testAdd() {
    ObjCompAssembly bank("BankName");
    Component *det1 = createMinimalObjComponent("Det1Name").release();
    Component *det2 = createMinimalObjComponent("Det2Name").release();
    Component *det3 = createMinimalObjComponent("Det3Name").release();
    TS_ASSERT_EQUALS(bank.nelements(), 0);
    TS_ASSERT_THROWS(bank[0], const std::runtime_error &);
    bank.add(det1);
    bank.add(det2);
    bank.add(det3);
    TS_ASSERT_EQUALS(bank.nelements(), 3);
    std::shared_ptr<IComponent> det1copy;
    TS_ASSERT_THROWS_NOTHING(det1copy = bank[0]);
    TS_ASSERT_EQUALS(det1->getName(), det1copy->getName());
    // show that they are the same object
    det1->setName("ChangedName");
    TS_ASSERT_EQUALS(det1->getName(), det1copy->getName());
  }

  void testAddCopy() {
    ObjCompAssembly bank("BankName");
    auto const det1 = createMinimalObjComponent("Det1Name");
    auto const det2 = createMinimalObjComponent("Det2Name");
    auto const det3 = createMinimalObjComponent("Det3Name");
    TS_ASSERT_EQUALS(bank.nelements(), 0);
    TS_ASSERT_THROWS(bank[0], const std::runtime_error &);
    bank.addCopy(det1.get());
    bank.addCopy(det2.get());
    bank.addCopy(det3.get(), "ChangedDet3Name");
    TS_ASSERT_EQUALS(bank.nelements(), 3);
    std::shared_ptr<IComponent> detcopy;
    TS_ASSERT_THROWS_NOTHING(detcopy = bank[0]);
    TS_ASSERT_EQUALS(det1->getName(), detcopy->getName());
    // show that they are NOT the same object
    det1->setName("ChangedName");
    TS_ASSERT_DIFFERS(det1->getName(), detcopy->getName());

    // check out the in process rename made to det3 on input
    TS_ASSERT_THROWS_NOTHING(detcopy = bank[0]);
    TS_ASSERT_DIFFERS(det1->getName(), detcopy->getName());
  }

  void testCopyConstructor() {
    auto parent = createMinimalComponent("Parent", V3D(1, 1, 1));
    // name and parent
    ObjCompAssembly q("Child", parent.get());
    q.setPos(V3D(5, 6, 7));
    q.setRot(Quat(1, 1, 1, 1));
    auto const gc1 = createMinimalObjComponent("Grandchild1");
    q.addCopy(gc1.get());
    ObjComponent *gc2 = createMinimalObjComponent("Grandchild2").release();
    q.add(gc2);
    auto const gc3 = createMinimalObjComponent("Grandchild3");
    q.addCopy(gc3.get());
    TS_ASSERT_EQUALS(q.nelements(), 3);
    ObjCompAssembly copy(q);
    TS_ASSERT_EQUALS(q.getName(), copy.getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), copy.getParent()->getName());
    TS_ASSERT_EQUALS(q.nelements(), copy.nelements());
    TS_ASSERT_EQUALS(q[0]->getName(), copy[0]->getName());
    TS_ASSERT_EQUALS(q[2]->getName(), copy[2]->getName());
    TS_ASSERT_EQUALS(q.getRelativePos(), copy.getRelativePos());
    TS_ASSERT_EQUALS(q.getPos(), copy.getPos());
    TS_ASSERT_EQUALS(q.getRelativeRot(), copy.getRelativeRot());
  }

  void testCopyAssignmentOperator() {
    auto parent = createMinimalComponent("Parent", V3D(1, 1, 1));
    // name and parent
    ObjCompAssembly q("Child", parent.get());
    q.setPos(V3D(5, 6, 7));
    q.setRot(Quat(1, 1, 1, 1));
    auto const gc1 = createMinimalObjComponent("Grandchild1");
    q.addCopy(gc1.get());
    ObjComponent *gc2 = createMinimalObjComponent("Grandchild2").release();
    q.add(gc2);
    auto const gc3 = createMinimalObjComponent("Grandchild3");
    q.addCopy(gc3.get());
    TS_ASSERT_EQUALS(q.nelements(), 3);
    ObjCompAssembly copy = q;
    TS_ASSERT_EQUALS(q.getName(), copy.getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), copy.getParent()->getName());
    TS_ASSERT_EQUALS(q.nelements(), copy.nelements());
    TS_ASSERT_EQUALS(q[0]->getName(), copy[0]->getName());
    TS_ASSERT_EQUALS(q[2]->getName(), copy[2]->getName());
    TS_ASSERT_EQUALS(q.getRelativePos(), copy.getRelativePos());
    TS_ASSERT_EQUALS(q.getPos(), copy.getPos());
    TS_ASSERT_EQUALS(q.getRelativeRot(), copy.getRelativeRot());
  }

  void testClone() {
    Component *parent = createMinimalComponent("Parent", V3D(1, 1, 1)).release();
    // name and parent
    ObjCompAssembly q("Child", parent);
    q.setPos(V3D(5, 6, 7));
    q.setRot(Quat(1, 1, 1, 1));
    auto const gc1 = createMinimalObjComponent("Grandchild1");
    q.addCopy(gc1.get());
    ObjComponent *gc2 = createMinimalObjComponent("Grandchild2").release();
    q.add(gc2);
    auto const gc3 = createMinimalObjComponent("Grandchild3");
    q.addCopy(gc3.get());
    TS_ASSERT_EQUALS(q.nelements(), 3);
    IComponent *copyAsComponent = q.clone();
    ObjCompAssembly *copy = dynamic_cast<ObjCompAssembly *>(copyAsComponent);
    TS_ASSERT_EQUALS(q.getName(), copy->getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), copy->getParent()->getName());
    TS_ASSERT_EQUALS(q.nelements(), copy->nelements());
    TS_ASSERT_EQUALS(q[0]->getName(), (*copy)[0]->getName());
    TS_ASSERT_EQUALS(q[2]->getName(), (*copy)[2]->getName());
    TS_ASSERT_EQUALS(q.getRelativePos(), copy->getRelativePos());
    TS_ASSERT_EQUALS(q.getPos(), copy->getPos());
    TS_ASSERT_EQUALS(q.getRelativeRot(), copy->getRelativeRot());
    delete copyAsComponent;
    delete parent;
  }

  void testGetParent() {
    auto const parent = createMinimalComponent("Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1));

    ObjCompAssembly q("Child", parent.get());

    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent->getName());
    TS_ASSERT_EQUALS(q.getParent()->getPos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(q.getParent()->getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void testSetParent() {
    auto const parent = createMinimalComponent("Parent", V3D(1, 1, 1));
    auto const parent2 = createMinimalComponent("Parent2", V3D(10, 10, 10));

    ObjCompAssembly q("Child", parent.get());
    q.setPos(V3D(5, 6, 7));
    q.setRot(Quat(1, 0, 0, 0));
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent->getName());
    TS_ASSERT_EQUALS(q.getPos(), V3D(6, 7, 8));
    q.setParent(parent2.get());
    TS_ASSERT_DIFFERS(q.getParent()->getName(), parent->getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent2->getName());
    // check that the absolute pos has moved
    TS_ASSERT_EQUALS(q.getPos(), V3D(15, 16, 17));
  }

  void t1estSetName() {
    ObjCompAssembly q("fred");
    TS_ASSERT_EQUALS(q.getName(), "fred");
    q.setName("bertie");
    TS_ASSERT_EQUALS(q.getName(), "bertie");
  }

  void testSetPos() {
    V3D pos1(0, 0, 0);
    V3D pos2(5, 6, 7);
    V3D pos3(-999999, 999999, 999999);
    V3D pos4(0.31, -0.000000000000000001, 999999999999.8);
    ObjCompAssembly q("testSetPos");
    q.setPos(pos1);
    TS_ASSERT_EQUALS(q.getPos(), pos1);
    q.setPos(pos2);
    TS_ASSERT_EQUALS(q.getPos(), pos2);
    q.setPos(pos3);
    TS_ASSERT_EQUALS(q.getPos(), pos3);
    q.setPos(pos4.X(), pos4.Y(), pos4.Z());
    TS_ASSERT_EQUALS(q.getPos(), pos4);
  }

  void testSetRot() {
    Quat rot1(1, 0, 0, 0);
    Quat rot2(-1, 0.01, -0.01, 9999);
    Quat rot3(-999999, 999999, 999999, -9999999);
    ObjCompAssembly q("testSetRot");
    q.setPos(V3D(1, 1, 1));
    q.setRot(rot1);
    TS_ASSERT_EQUALS(q.getRelativeRot(), rot1);
    q.setRot(rot2);
    TS_ASSERT_EQUALS(q.getRelativeRot(), rot2);
    q.setRot(rot3);
    TS_ASSERT_EQUALS(q.getRelativeRot(), rot3);
  }

  //  void testCopyRot() //CopyRot is unused
  //  {
  //    Quat rot1(1, 0, 0, 0);
  //    Quat rot2(-1, 0.01, -0.01, 9999);
  //    ObjCompAssembly p("testSetRot");
  //    p.setPos(V3D(1, 1, 1));
  //    p.setRot(rot1);
  //    ObjCompAssembly q("testCopyRot2");
  //    q.setPos(V3D(2, 2, 2));
  //    q.setRot(rot2);
  //    TS_ASSERT_EQUALS(p.getRelativeRot(), rot1);
  //    TS_ASSERT_EQUALS(q.getRelativeRot(), rot2);
  //    q.copyRot(p);
  //    TS_ASSERT_EQUALS(p.getRelativeRot(), rot1);
  //    TS_ASSERT_EQUALS(q.getRelativeRot(), rot1);
  //    //check it just copied the rotation and not everything else
  //    TS_ASSERT_EQUALS(q.getPos(), V3D(2, 2, 2));
  //    TS_ASSERT_EQUALS(q.getName(), "testCopyRot2");
  //  }

  void testTranslate() {
    V3D pos1(1, 1, 1);
    V3D translate1(5, 6, 7);
    V3D pos2(6, 7, 8);
    V3D translate2(-16, -17, -18);
    V3D pos3(-10, -10, -10);

    ObjCompAssembly q("testTranslate");
    q.setPos(pos1);
    TS_ASSERT_EQUALS(q.getPos(), pos1);
    q.translate(translate1);
    TS_ASSERT_EQUALS(q.getPos(), pos2);
    q.translate(translate2.X(), translate2.Y(), translate2.Z());
    TS_ASSERT_EQUALS(q.getPos(), pos3);
  }

  void testRelativeTranslate() {
    V3D parentPos(100, 100, 100);
    V3D pos1(1, 1, 1);
    V3D translate1(5, 6, 7);
    V3D pos2(6, 7, 8);
    V3D translate2(-16, -17, -18);
    V3D pos3(-10, -10, -10);

    ObjCompAssembly *parent = new ObjCompAssembly("testTranslate");
    parent->setPos(parentPos);
    ObjCompAssembly *child = new ObjCompAssembly("testTranslate", parent);
    child->setPos(pos1);
    TS_ASSERT_EQUALS(child->getPos(), pos1 + parentPos);
    TS_ASSERT_EQUALS(child->getRelativePos(), pos1);
    child->translate(translate1);
    TS_ASSERT_EQUALS(child->getPos(), pos2 + parentPos);
    TS_ASSERT_EQUALS(child->getRelativePos(), pos2);
    child->translate(translate2.X(), translate2.Y(), translate2.Z());
    TS_ASSERT_EQUALS(child->getPos(), pos3 + parentPos);
    TS_ASSERT_EQUALS(child->getRelativePos(), pos3);
    delete parent;
  }

  void testRotate() {
    Quat rot1(1, 1, 1, 1);
    Quat rot2(-1, 2, 1, 3);
    ObjCompAssembly comp("testSetRot");
    comp.setPos(V3D(1, 1, 1));
    comp.setRot(rot1);
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1);
    comp.rotate(rot2);
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1 * rot2);
  }

  void testRelativeRotate() {
    Quat rot1(1, 1, 1, 1);
    Quat rot2(-1, 2, 1, 3);
    Quat parentRot(90.0, V3D(0, 0, 1));
    ObjCompAssembly comp("testSetRot");
    comp.setPos(V3D(1, 1, 1));
    comp.setRot(rot1);
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1);
    comp.rotate(rot2);
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1 * rot2);
    // Get the location of the ObjCompAssembly
    V3D beforeParentPos = comp.getPos();
    // assign a parent
    auto const parent = createMinimalComponent("parent", V3D(0, 0, 0), parentRot);
    comp.setParent(parent.get());
    // check relative values have not moved
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1 * rot2);
    TS_ASSERT_EQUALS(comp.getRelativePos(), beforeParentPos);
    // but the absolute pos should have changed due to the parents roatation
    // (the parent is centered on the origin)
    TS_ASSERT_DIFFERS(comp.getPos(), beforeParentPos);
    TS_ASSERT_EQUALS(comp.getPos(), V3D(-1, 1, 1));
  }

  void testGetDistance() {
    V3D origin(0, 0, 0);
    V3D pos1(10, 0, 0);
    V3D pos2(0, -10, 0);
    V3D pos3(0, 3, 4);
    V3D pos4(-10, -10, -10);

    ObjCompAssembly compOrigin("origin");
    compOrigin.setPos(origin);
    ObjCompAssembly comp1("comp1");
    comp1.setPos(pos1);
    auto const comp2 = createMinimalComponent("comp2", pos2);
    auto const comp3 = createMinimalComponent("comp3", pos3);
    auto const comp4 = createMinimalComponent("comp4", pos4);
    TS_ASSERT_EQUALS(compOrigin.getDistance(comp1), 10);
    TS_ASSERT_EQUALS(compOrigin.getDistance(*comp2), 10);
    TS_ASSERT_EQUALS(compOrigin.getDistance(*comp3), 5);
    TS_ASSERT_DELTA(compOrigin.getDistance(*comp4), 17.3205, 0.001);
    TS_ASSERT_DELTA(comp1.getDistance(*comp2), 14.1421, 0.001);
  }

  void testType() {
    ObjCompAssembly comp("name");
    TS_ASSERT_EQUALS(comp.type(), "ObjCompAssembly");
  }

  void testCreateOutlineCylinder() {
    std::stringstream obj_str;
    obj_str << "<cylinder id=\"stick\">";
    obj_str << "<centre-of-bottom-base ";
    obj_str << R"(x="0" y="0" z="0" />)";
    obj_str << R"(<axis x="0" y="1" z="0" /> )";
    obj_str << "<radius val=\"0.1\" />";
    obj_str << "<height val=\"0.2\" />";
    obj_str << "</cylinder>";
    auto s = Mantid::Geometry::ShapeFactory().createShape(obj_str.str());

    ObjCompAssembly bank("BankName");
    Component *det1 = createMinimalObjComponent("Det1Name", s).release();
    det1->setPos(V3D(0, -0.1, 0));
    Component *det2 = createMinimalObjComponent("Det2Name", s).release();
    det2->setPos(V3D(0, 0.1, 0));
    Component *det3 = createMinimalObjComponent("Det3Name", s).release();
    det3->setPos(V3D(0, 0.3, 0));

    bank.add(det1);
    bank.add(det2);
    bank.add(det3);

    std::shared_ptr<IObject> shape = bank.createOutline();
    TS_ASSERT(shape);

    detail::ShapeInfo::GeometryShape otype;
    std::vector<V3D> vectors;
    double radius, height, innerRadius;
    shape->GetObjectGeom(otype, vectors, innerRadius, radius, height);

    TS_ASSERT_EQUALS(otype, detail::ShapeInfo::GeometryShape::CYLINDER);
    TS_ASSERT_EQUALS(radius, 0.1);
    TS_ASSERT_EQUALS(height, 0.6);
  }

  void test_an_outline_can_be_made_from_positions_alone() {
    std::stringstream obj_str;
    obj_str << "<cylinder id=\"stick\">";
    obj_str << "<centre-of-bottom-base ";
    obj_str << R"(x="0" y="0" z="0" />)";
    obj_str << R"(<axis x="0" y="1" z="0" /> )";
    obj_str << "<radius val=\"0.1\" />";
    obj_str << "<height val=\"0.2\" />";
    obj_str << "</cylinder>";
    auto s = Mantid::Geometry::ShapeFactory().createShape(obj_str.str());
    std::vector<V3D> const positions{V3D(0, -0.1, 0), V3D(0, 0.1, 0), V3D(0, 0.3, 0)};

    ObjCompAssembly bank("BankName");
    for (auto const &position : positions) {
      Component *det = createMinimalObjComponent("DetName", s).release();
      det->setPos(position);
      bank.add(det);
    }
    auto const expected = bank.createOutline();
    auto const shape = ObjCompAssembly::createOutline(positions, s);
    TS_ASSERT(shape);
    TS_ASSERT_EQUALS(shape->getBoundingBox().minPoint(), expected->getBoundingBox().minPoint());
    TS_ASSERT_EQUALS(shape->getBoundingBox().maxPoint(), expected->getBoundingBox().maxPoint());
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

    ObjCompAssembly bank("BankName");
    Component *det1 = createMinimalObjComponent("Det1Name", s).release();
    det1->setPos(V3D(0, -0.1, 0));
    Component *det2 = createMinimalObjComponent("Det2Name", s).release();
    det2->setPos(V3D(0, 0.1, 0));
    Component *det3 = createMinimalObjComponent("Det3Name", s).release();
    det3->setPos(V3D(0, 0.3, 0));

    bank.add(det1);
    bank.add(det2);
    bank.add(det3);

    TS_ASSERT_THROWS(std::shared_ptr<IObject> shape = bank.createOutline(), const std::runtime_error &);
  }
};
