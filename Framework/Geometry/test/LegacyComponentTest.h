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
#include "MantidGeometry/Instrument/LegacyComponent.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class LegacyComponentTest : public CxxTest::TestSuite {
public:
  void test_getParameterType_of_an_unparametrized_component_is_empty() {
    LegacyComponent component("unparametrized");
    TS_ASSERT_EQUALS(component.getParameterType("anything"), "");
    TS_ASSERT_EQUALS(component.getParameterType("anything", false), "");
  }

  void testEmptyConstructor() {
    LegacyComponent q;
    TS_ASSERT_EQUALS(q.getName(), "");
    TS_ASSERT(!q.getParent());
    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q.getRelativePos(), q.getPos());
  }

  void testNameValueConstructor() {
    LegacyComponent q("Name");
    TS_ASSERT_EQUALS(q.getName(), "Name");
    TS_ASSERT(!q.getParent());
    TS_ASSERT_EQUALS(q.getPos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q.getRelativePos(), q.getPos());
  }

  void testNameParentValueConstructor() {
    LegacyComponent parent("Parent");
    // name and parent
    LegacyComponent q("Child", &parent);
    TS_ASSERT_EQUALS(q.getName(), "Child");
    // check the parent
    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());

    TS_ASSERT_EQUALS(q.getPos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the parent is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q.getRelativePos(), q.getPos());
  }

  void testNameLocationParentValueConstructor() {
    LegacyComponent parent("Parent", V3D(1, 1, 1));
    // name and parent
    LegacyComponent q("Child", V3D(5, 6, 7), &parent);
    TS_ASSERT_EQUALS(q.getName(), "Child");
    // check the parent
    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());

    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(q.getPos(), V3D(6, 7, 8));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
  }

  void testNameLocationOrientationParentValueConstructor() {
    LegacyComponent parent("Parent", V3D(1, 1, 1));
    // name and parent
    LegacyComponent q("Child", V3D(5, 6, 7), Quat(1, 1, 1, 1), &parent);
    TS_ASSERT_EQUALS(q.getName(), "Child");
    // check the parent
    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());

    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(q.getPos(), V3D(6, 7, 8));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void testCopyConstructor() {
    LegacyComponent parent("Parent", V3D(1, 1, 1));
    // name and parent
    LegacyComponent q("Child", V3D(5, 6, 7), Quat(1, 1, 1, 1), &parent);
    LegacyComponent copy = q;
    TS_ASSERT_EQUALS(q.getName(), copy.getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), copy.getParent()->getName());
    TS_ASSERT_EQUALS(q.getRelativePos(), copy.getRelativePos());
    TS_ASSERT_EQUALS(q.getPos(), copy.getPos());
    TS_ASSERT_EQUALS(q.getRelativeRot(), copy.getRelativeRot());
  }

  void testCloneConstructor() {
    LegacyComponent parent("Parent", V3D(1, 1, 1));
    // name and parent
    LegacyComponent q("Child", V3D(5, 6, 7), Quat(1, 1, 1, 1), &parent);
    IComponent *copy = q.clone();
    TS_ASSERT_EQUALS(q.getName(), copy->getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), copy->getParent()->getName());
    TS_ASSERT_EQUALS(q.getRelativePos(), copy->getRelativePos());
    TS_ASSERT_EQUALS(q.getPos(), copy->getPos());
    TS_ASSERT_EQUALS(q.getRelativeRot(), copy->getRelativeRot());
    delete copy;
  }

  void testGetParent() {
    LegacyComponent parent("Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1));

    LegacyComponent q("Child", V3D(5, 6, 7), &parent);

    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());
    TS_ASSERT_EQUALS(q.getParent()->getPos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(q.getParent()->getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void test_isParentNamed() {
    LegacyComponent grandParent("GrandParent", V3D(1, 1, 1), Quat(1, 1, 1, 1));
    LegacyComponent parent("Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1), &grandParent);
    LegacyComponent q("Child", V3D(5, 6, 7), &parent);

    TS_ASSERT(q.isParentNamed("Parent"));
    TS_ASSERT(q.isParentNamed("GrandParent"));
    TS_ASSERT(!q.isParentNamed("GrandParent", 1)); // not deep enough
    TS_ASSERT(q.isParentNamed("GrandParent", 2));  // that reaches it
    TS_ASSERT(!q.isParentNamed("DeadbeatDad"));
    TS_ASSERT(!q.isParentNamed("Child"));
  }

  void testGetAncestors() {
    LegacyComponent parent("Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1));
    LegacyComponent q("Child", V3D(5, 6, 7), &parent);

    std::vector<std::shared_ptr<const IComponent>> ancs = q.getAncestors();
    TS_ASSERT(ancs.size() == 1);
    TS_ASSERT_EQUALS(ancs[0]->getName(), parent.getName());
  }

  void testGetAncestors_Parametrized() {
    LegacyComponent parent("Parent", V3D(1, 1, 1));
    // name and parent
    LegacyComponent q("Child", V3D(5, 6, 7), Quat(1, 1, 1, 1), &parent);
    ParameterMap_const_sptr pmap(new ParameterMap());
    LegacyComponent pq(&q, pmap.get());

    TS_ASSERT_EQUALS(pq.getName(), "Child");
    TS_ASSERT(pq.isParametrized());
    // check the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT(pq.getParent()->isParametrized());

    std::vector<std::shared_ptr<const IComponent>> ancs = pq.getAncestors();
    TS_ASSERT(ancs.size() == 1);
    TS_ASSERT_EQUALS(ancs[0]->getName(), parent.getName());
    TS_ASSERT(ancs[0]->isParametrized());
  }
  void testDescription() {
    // An instrument holding Parent -> Child, so that the map can be attached
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const parentAssembly = new CompAssembly("Parent", instrument.get());
    parentAssembly->setPos(V3D(1, 1, 1));
    auto &parent = *parentAssembly;
    // name and parent
    auto *const child = new LegacyComponent("Child", V3D(5, 6, 7), Quat(1, 1, 1, 1), parentAssembly);
    parentAssembly->add(child);
    auto &q = *child;

    TS_ASSERT_THROWS(parent.setDescription("descr"), const Mantid::Kernel::Exception::NotImplementedError &);

    ParameterMap_sptr pmap(new ParameterMap());
    pmap->setInstrument(instrument.get());
    auto &componentInfo = pmap->mutableComponentInfo();
    componentInfo.addString(q.index(), "ChildMessage", "Message from a child");
    LegacyComponent pq(&q, pmap.get());

    TS_ASSERT_EQUALS(pq.getName(), "Child");
    TS_ASSERT(pq.isParametrized());
    // check the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT(pq.getParent()->isParametrized());

    TS_ASSERT_THROWS_NOTHING(pq.setDescription("This is child description. This is long child description."));

    TS_ASSERT_EQUALS(parent.getShortDescription(), "");
    TS_ASSERT_EQUALS(pq.getShortDescription(), "This is child description.");
    TS_ASSERT_EQUALS(pq.getParamShortDescription("Child"), "This is child description.");

    TS_ASSERT_EQUALS(pq.getDescription(), "This is child description. This is long child description.");
  }

  void testGetFullName() {
    LegacyComponent parent("Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1));
    LegacyComponent q("Child", V3D(5, 6, 7), &parent);

    TS_ASSERT_EQUALS(parent.getFullName(), "Parent");
    TS_ASSERT_EQUALS(q.getFullName(), "Parent/Child");
  }

  void testSetParent() {
    LegacyComponent parent("Parent", V3D(1, 1, 1));
    LegacyComponent parent2("Parent2", V3D(10, 10, 10));

    LegacyComponent q("Child", V3D(5, 6, 7), Quat(1, 0, 0, 0), &parent);

    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());
    TS_ASSERT_EQUALS(q.getPos(), V3D(6, 7, 8));
    q.setParent(&parent2);
    TS_ASSERT_DIFFERS(q.getParent()->getName(), parent.getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent2.getName());
    // check that the absolute pos has moved
    TS_ASSERT_EQUALS(q.getPos(), V3D(15, 16, 17));
  }

  void testSetName() {
    LegacyComponent q("fred");
    TS_ASSERT_EQUALS(q.getName(), "fred");
    q.setName("bertie");
    TS_ASSERT_EQUALS(q.getName(), "bertie");
  }

  void testSetPos() {
    V3D pos1(0, 0, 0);
    V3D pos2(5, 6, 7);
    V3D pos3(-999999, 999999, 999999);
    V3D pos4(0.31, -0.000000000000000001, 999999999999.8);
    LegacyComponent q("testSetPos", pos1);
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
    LegacyComponent q("testSetRot", V3D(1, 1, 1), rot1);
    TS_ASSERT_EQUALS(q.getRelativeRot(), rot1);
    q.setRot(rot2);
    TS_ASSERT_EQUALS(q.getRelativeRot(), rot2);
    q.setRot(rot3);
    TS_ASSERT_EQUALS(q.getRelativeRot(), rot3);
  }

  void testTranslate() {
    V3D pos1(1, 1, 1);
    V3D translate1(5, 6, 7);
    V3D pos2(6, 7, 8);
    V3D translate2(-16, -17, -18);
    V3D pos3(-10, -10, -10);

    LegacyComponent q("testTranslate", pos1);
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

    LegacyComponent parent("testTranslate", parentPos);
    LegacyComponent child("testTranslate", pos1, &parent);
    TS_ASSERT_EQUALS(child.getPos(), pos1 + parentPos);
    TS_ASSERT_EQUALS(child.getRelativePos(), pos1);
    child.translate(translate1);
    TS_ASSERT_EQUALS(child.getPos(), pos2 + parentPos);
    TS_ASSERT_EQUALS(child.getRelativePos(), pos2);
    child.translate(translate2.X(), translate2.Y(), translate2.Z());
    TS_ASSERT_EQUALS(child.getPos(), pos3 + parentPos);
    TS_ASSERT_EQUALS(child.getRelativePos(), pos3);
  }

  void testRotate() {
    Quat rot1(1, 1, 1, 1);
    Quat rot2(-1, 2, 1, 3);
    LegacyComponent comp("testSetRot", V3D(1, 1, 1), rot1);
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1);
    comp.rotate(rot2);
    Quat rot12 = rot1 * rot2;
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot12);

    // Rotate by angle+axis not implemented yet. Check for exception throw
    TS_ASSERT_THROWS(comp.rotate(45, V3D(1, 1, 1)), const Mantid::Kernel::Exception::NotImplementedError &);
  }

  void testRelativeRotate() {
    Quat rot1(1, 1, 1, 1);
    Quat rot2(-1, 2, 1, 3);
    Quat parentRot(90.0, V3D(0, 0, 1));
    LegacyComponent comp("testSetRot", V3D(1, 1, 1), rot1);
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1);
    comp.rotate(rot2);
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1 * rot2);
    // Get the location of the component
    V3D beforeParentPos = comp.getPos();
    // assign a parent
    LegacyComponent parent("parent", V3D(0, 0, 0), parentRot);
    comp.setParent(&parent);
    // check relative values have not moved
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1 * rot2);
    TS_ASSERT_EQUALS(comp.getRelativePos(), beforeParentPos);
    // but the absolute pos should have changed due to the parent's rotation
    // (the parent is centered on the origin)
    TS_ASSERT_DIFFERS(comp.getPos(), beforeParentPos);
    TS_ASSERT_EQUALS(comp.getPos(), V3D(-1, 1, 1));
  }

  void testRotation() {
    // Very simple test here, not sure my brain can handle anything more
    // complicated!
    Quat rot1(45, V3D(1, 0, 0));
    Quat rot2(45, V3D(1, 0, 0));
    LegacyComponent parent("c1", V3D(2, 0, 0), rot1);
    LegacyComponent child("c2", V3D(1, 0, 0), rot2, &parent);
    TS_ASSERT_EQUALS(child.getRotation(), Quat(90, V3D(1, 0, 0)));
    // Check we get back just the child's rotation if we set the parent's to
    // none
    parent.setRot(Quat(1, 0, 0, 0));
    TS_ASSERT_EQUALS(child.getRotation(), rot2);
    TS_ASSERT_EQUALS(child.getRotation(), child.getRelativeRot());
    // Or indeed remove the parent completely
    child.setParent(nullptr);
    TS_ASSERT_EQUALS(child.getRotation(), rot2);
    TS_ASSERT_EQUALS(child.getRotation(), child.getRelativeRot());
  }

  void testGetDistance() {
    V3D origin(0, 0, 0);
    V3D pos1(10, 0, 0);
    V3D pos2(0, -10, 0);
    V3D pos3(0, 3, 4);
    V3D pos4(-10, -10, -10);

    LegacyComponent compOrigin("origin", origin);
    LegacyComponent comp1("comp1", pos1);
    LegacyComponent comp2("comp2", pos2);
    LegacyComponent comp3("comp3", pos3);
    LegacyComponent comp4("comp4", pos4);
    TS_ASSERT_EQUALS(compOrigin.getDistance(comp1), 10);
    TS_ASSERT_EQUALS(compOrigin.getDistance(comp2), 10);
    TS_ASSERT_EQUALS(compOrigin.getDistance(comp3), 5);
    TS_ASSERT_DELTA(compOrigin.getDistance(comp4), 17.3205, 0.001);
    TS_ASSERT_DELTA(comp1.getDistance(comp2), 14.1421, 0.001);
  }

  void testGetParameterVisibile() {
    V3D origin(0, 0, 0);

    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const comp = new LegacyComponent("origin", origin);
    instrument->add(comp);
    ParameterMap_sptr pmap(new ParameterMap());
    pmap->setInstrument(instrument.get());
    auto &componentInfo = pmap->mutableComponentInfo();
    auto const index = comp->index();
    componentInfo.addString(index, "Hidden string parameter", "hidden values", nullptr, "false");
    componentInfo.addDouble(index, "Hidden double parameter", 0.0, nullptr, "false");

    LegacyComponent const parametrized(comp, pmap.get());
    auto const names = parametrized.getParameterNames(false);
    TS_ASSERT_EQUALS(names.size(), 2);
    for (auto const &name : names) {
      TS_ASSERT_EQUALS(parametrized.getParameterVisible(name, false), false);
    }
  }

  void testType() {
    LegacyComponent comp;
    TS_ASSERT_EQUALS(comp.type(), "LogicalComponent");
  }
};
