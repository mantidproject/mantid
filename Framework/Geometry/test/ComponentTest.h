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
#include "MantidGeometry/Instrument/ComponentView.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <memory>
#include <sstream>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ComponentTest : public CxxTest::TestSuite {
public:
  static ComponentTest *createSuite() { return new ComponentTest(); }
  static void destroySuite(ComponentTest *suite) { delete suite; }

  ComponentTest() : m_beamline(build(makeBuilder())) {}

  void test_getParameterType_of_an_unparametrized_component_is_empty() {
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "unparametrized");
    auto const beamline = build(builder);
    ComponentView const component = *view(beamline, "unparametrized");
    TS_ASSERT_EQUALS(component.getParameterType("anything"), "");
    TS_ASSERT_EQUALS(component.getParameterType("anything", false), "");
  }

  void testEmptyConstructor() {
    BeamlineBuilder builder;
    builder.addAssembly(BeamlineBuilder::noParent, "");
    auto const beamline = build(builder);
    ComponentView const q = *rootView(beamline);
    TS_ASSERT_EQUALS(q.getName(), "");
    TS_ASSERT(!q.getParent());
    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q.getRelativePos(), q.getPos());
  }

  void testNameValueConstructor() {
    BeamlineBuilder builder;
    builder.addAssembly(BeamlineBuilder::noParent, "Name");
    auto const beamline = build(builder);
    ComponentView const q = *rootView(beamline);
    TS_ASSERT_EQUALS(q.getName(), "Name");
    TS_ASSERT(!q.getParent());
    TS_ASSERT_EQUALS(q.getPos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(q.getRelativePos(), q.getPos());
  }

  void testNameParentValueConstructor() {
    BeamlineBuilder builder;
    // name and parent
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent"), "Child");
    auto const beamline = build(builder);
    ComponentView const parent = *rootView(beamline);
    ComponentView const q = *view(beamline, "Child");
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
    BeamlineBuilder builder;
    // name and parent
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1)), "Child", V3D(5, 6, 7));
    auto const beamline = build(builder);
    ComponentView const parent = *rootView(beamline);
    ComponentView const q = *view(beamline, "Child");
    TS_ASSERT_EQUALS(q.getName(), "Child");
    // check the parent
    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());

    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(q.getPos(), V3D(6, 7, 8));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 0, 0, 0));
  }

  void testNameLocationOrientationParentValueConstructor() {
    BeamlineBuilder builder;
    // name and parent
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1)), "Child", V3D(5, 6, 7),
                         Quat(1, 1, 1, 1));
    auto const beamline = build(builder);
    ComponentView const parent = *rootView(beamline);
    ComponentView const q = *view(beamline, "Child");
    TS_ASSERT_EQUALS(q.getName(), "Child");
    // check the parent
    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());

    TS_ASSERT_EQUALS(q.getRelativePos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(q.getPos(), V3D(6, 7, 8));
    TS_ASSERT_EQUALS(q.getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void testCopyConstructor() {
    BeamlineBuilder builder;
    // name and parent
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1)), "Child", V3D(5, 6, 7),
                         Quat(1, 1, 1, 1));
    auto const beamline = build(builder);
    ComponentView const q = *view(beamline, "Child");
    ComponentView copy = q;
    TS_ASSERT_EQUALS(q.getName(), copy.getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), copy.getParent()->getName());
    TS_ASSERT_EQUALS(q.getRelativePos(), copy.getRelativePos());
    TS_ASSERT_EQUALS(q.getPos(), copy.getPos());
    TS_ASSERT_EQUALS(q.getRelativeRot(), copy.getRelativeRot());
  }

  void testCloneConstructor() {
    BeamlineBuilder builder;
    // name and parent
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1)), "Child", V3D(5, 6, 7),
                         Quat(1, 1, 1, 1));
    auto const beamline = build(builder);
    ComponentView const q = *view(beamline, "Child");
    IComponent *copy = q.clone();
    TS_ASSERT_EQUALS(q.getName(), copy->getName());
    TS_ASSERT_EQUALS(q.getParent()->getName(), copy->getParent()->getName());
    TS_ASSERT_EQUALS(q.getRelativePos(), copy->getRelativePos());
    TS_ASSERT_EQUALS(q.getPos(), copy->getPos());
    TS_ASSERT_EQUALS(q.getRelativeRot(), copy->getRelativeRot());
    delete copy;
  }

  void testGetParent() {
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1)),
                         "Child", V3D(5, 6, 7));
    auto const beamline = build(builder);
    ComponentView const parent = *rootView(beamline);
    ComponentView const q = *view(beamline, "Child");

    TS_ASSERT(q.getParent());
    TS_ASSERT_EQUALS(q.getParent()->getName(), parent.getName());
    TS_ASSERT_EQUALS(q.getParent()->getPos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(q.getParent()->getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void test_isParentNamed() {
    BeamlineBuilder builder;
    auto const grandParent =
        builder.addAssembly(BeamlineBuilder::noParent, "GrandParent", V3D(1, 1, 1), Quat(1, 1, 1, 1));
    auto const parent = builder.addAssembly(grandParent, "Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1));
    builder.addComponent(parent, "Child", V3D(5, 6, 7));
    auto const beamline = build(builder);
    ComponentView const q = *view(beamline, "Child");

    TS_ASSERT(q.isParentNamed("Parent"));
    TS_ASSERT(q.isParentNamed("GrandParent"));
    TS_ASSERT(!q.isParentNamed("GrandParent", 1)); // not deep enough
    TS_ASSERT(q.isParentNamed("GrandParent", 2));  // that reaches it
    TS_ASSERT(!q.isParentNamed("DeadbeatDad"));
    TS_ASSERT(!q.isParentNamed("Child"));
  }

  void testGetAncestors() {
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1)),
                         "Child", V3D(5, 6, 7));
    auto const beamline = build(builder);
    ComponentView const parent = *rootView(beamline);
    ComponentView const q = *view(beamline, "Child");

    std::vector<std::shared_ptr<const IComponent>> ancs = q.getAncestors();
    TS_ASSERT(ancs.size() == 1);
    TS_ASSERT_EQUALS(ancs[0]->getName(), parent.getName());
  }

  void testGetAncestors_Parametrized() {
    BeamlineBuilder builder;
    // name and parent
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1)), "Child", V3D(5, 6, 7),
                         Quat(1, 1, 1, 1));
    auto const beamline = build(builder);
    ComponentView const parent = *rootView(beamline);
    auto const parametrized = writable(builder);
    ComponentView const pq = *view(parametrized, "Child");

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
    // An instrument holding Parent -> Child
    BeamlineBuilder builder;
    auto const parentAssembly =
        builder.addAssembly(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "Parent", V3D(1, 1, 1));
    // name and parent
    builder.addComponent(parentAssembly, "Child", V3D(5, 6, 7), Quat(1, 1, 1, 1));
    auto const beamline = build(builder);
    ComponentView parent = *view(beamline, "Parent");
    ComponentView const q = *view(beamline, "Child");

    TS_ASSERT_THROWS(parent.setDescription("descr"), const std::logic_error &);

    auto const parametrized = writable(builder);
    auto &componentInfo = parametrized->mutableComponentInfo();
    componentInfo.addString(q.index(), "ChildMessage", "Message from a child");
    ComponentView pq = *view(parametrized, "Child");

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
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1)),
                         "Child", V3D(5, 6, 7));
    auto const beamline = build(builder);
    ComponentView const parent = *rootView(beamline);
    ComponentView const q = *view(beamline, "Child");

    TS_ASSERT_EQUALS(parent.getFullName(), "Parent");
    TS_ASSERT_EQUALS(q.getFullName(), "Parent/Child");
  }

  void testSetPos() {
    V3D pos1(0, 0, 0);
    V3D pos2(5, 6, 7);
    V3D pos3(-999999, 999999, 999999);
    V3D pos4(0.31, -0.000000000000000001, 999999999999.8);
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "testSetPos", pos1);
    auto const beamline = writable(builder);
    ComponentView q = *view(beamline, "testSetPos");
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
    // A beamline holds rotations, which are unit quaternions
    rot2.normalize();
    rot3.normalize();
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "testSetRot", V3D(1, 1, 1),
                         rot1);
    auto const beamline = writable(builder);
    ComponentView q = *view(beamline, "testSetRot");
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

    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "testTranslate", pos1);
    auto const beamline = writable(builder);
    ComponentView q = *view(beamline, "testTranslate");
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

    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "parent", parentPos), "testTranslate", pos1);
    auto const beamline = writable(builder);
    ComponentView child = *view(beamline, "testTranslate");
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
    // A beamline holds rotations, which are unit quaternions
    rot1.normalize();
    rot2.normalize();
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "testSetRot", V3D(1, 1, 1),
                         rot1);
    auto const beamline = writable(builder);
    ComponentView comp = *view(beamline, "testSetRot");
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot1);
    comp.rotate(rot2);
    Quat rot12 = rot1 * rot2;
    TS_ASSERT_EQUALS(comp.getRelativeRot(), rot12);

    // Rotate by angle+axis not implemented yet. Check for exception throw
    TS_ASSERT_THROWS(comp.rotate(45, V3D(1, 1, 1)), const Mantid::Kernel::Exception::NotImplementedError &);
  }

  void testRotation() {
    // Very simple test here, not sure my brain can handle anything more
    // complicated!
    Quat rot1(45, V3D(1, 0, 0));
    Quat rot2(45, V3D(1, 0, 0));
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "c1", V3D(2, 0, 0), rot1), "c2", V3D(1, 0, 0),
                         rot2);
    auto const beamline = writable(builder);
    ComponentView parent = *view(beamline, "c1");
    ComponentView const child = *view(beamline, "c2");
    TS_ASSERT_EQUALS(child.getRotation(), Quat(90, V3D(1, 0, 0)));
    // Check we get back just the child's rotation if we set the parent's to
    // none
    parent.setRot(Quat(1, 0, 0, 0));
    TS_ASSERT_EQUALS(child.getRotation(), rot2);
    TS_ASSERT_EQUALS(child.getRotation(), child.getRelativeRot());
  }

  void testGetDistance() {
    V3D origin(0, 0, 0);
    V3D pos1(10, 0, 0);
    V3D pos2(0, -10, 0);
    V3D pos3(0, 3, 4);
    V3D pos4(-10, -10, -10);

    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.addComponent(root, "origin", origin);
    builder.addComponent(root, "comp1", pos1);
    builder.addComponent(root, "comp2", pos2);
    builder.addComponent(root, "comp3", pos3);
    builder.addComponent(root, "comp4", pos4);
    auto const beamline = build(builder);
    ComponentView const compOrigin = *view(beamline, "origin");
    ComponentView const comp1 = *view(beamline, "comp1");
    ComponentView const comp2 = *view(beamline, "comp2");
    ComponentView const comp3 = *view(beamline, "comp3");
    ComponentView const comp4 = *view(beamline, "comp4");
    TS_ASSERT_EQUALS(compOrigin.getDistance(comp1), 10);
    TS_ASSERT_EQUALS(compOrigin.getDistance(comp2), 10);
    TS_ASSERT_EQUALS(compOrigin.getDistance(comp3), 5);
    TS_ASSERT_DELTA(compOrigin.getDistance(comp4), 17.3205, 0.001);
    TS_ASSERT_DELTA(comp1.getDistance(comp2), 14.1421, 0.001);
  }

  void testGetParameterVisibile() {
    V3D origin(0, 0, 0);

    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "origin", origin);
    auto const beamline = writable(builder);
    auto &componentInfo = beamline->mutableComponentInfo();
    auto const index = view(beamline, "origin")->index();
    componentInfo.addString(index, "Hidden string parameter", "hidden values", nullptr, "false");
    componentInfo.addDouble(index, "Hidden double parameter", 0.0, nullptr, "false");

    ComponentView const parametrized = *view(beamline, "origin");
    auto const names = parametrized.getParameterNames(false);
    TS_ASSERT_EQUALS(names.size(), 2);
    for (auto const &name : names) {
      TS_ASSERT_EQUALS(parametrized.getParameterVisible(name, false), false);
    }
  }

  void testType() {
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "comp");
    auto const beamline = build(builder);
    ComponentView const comp = *view(beamline, "comp");
    TS_ASSERT_EQUALS(comp.type(), "LogicalComponent");
  }

  // ComponentView is a view of one component of a beamline: its index in the beamline's ComponentInfo and the beamline.

  void test_a_view_needs_a_beamline() { TS_ASSERT_THROWS(ComponentView(nullptr, 0), std::invalid_argument const &); }

  void test_a_view_needs_an_index_in_its_beamline() {
    auto const &beamline = m_beamline;
    TS_ASSERT_THROWS(ComponentView(beamline, beamline->componentInfo->size()), std::out_of_range const &);
  }

  void test_a_view_holds_its_index_and_beamline() {
    auto const &beamline = m_beamline;
    auto const index = beamline->componentInfo->indexOfAny("child");
    ComponentView const component(beamline, index);
    TS_ASSERT_EQUALS(component.index(), index);
    TS_ASSERT_EQUALS(component.beamline(), beamline);
    TS_ASSERT_EQUALS(component.getName(), "child");
  }

  void test_views_are_made_on_demand() {
    auto const first = view("child");
    auto const second = view("child");
    // Different objects, of the same component
    TS_ASSERT_DIFFERS(first.get(), second.get());
    TS_ASSERT_EQUALS(first->index(), second->index());
  }

  void test_clone_is_a_view_of_the_same_component() {
    auto const original = view("child");
    std::unique_ptr<IComponent> const clone(original->clone());
    TS_ASSERT_EQUALS(clone->index(), original->index());
  }

  void test_a_view_of_a_base_instrument_is_not_parametrized() {
    TS_ASSERT(!view("child")->isParametrized());
    TS_ASSERT(view(writable(), "child")->isParametrized());
  }

  void test_the_structure_is_fixed() {
    auto const q = view(writable(), "child");
    TS_ASSERT_THROWS(q->setParent(nullptr), Mantid::Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_THROWS(q->setName("bertie"), Mantid::Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_THROWS(q->setSideBySideViewPos(Mantid::Kernel::V2D(1, 2)),
                     Mantid::Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_EQUALS(q->getName(), "child");
  }

  void test_side_by_side_view_position_is_unset_by_default() { TS_ASSERT(!view("child")->getSideBySideViewPos()); }

  void test_scale_factor_is_one_by_default() { TS_ASSERT_EQUALS(view("child")->getScaleFactor(), V3D(1, 1, 1)); }

  void test_a_base_instrument_cannot_be_moved() {
    auto const q = view("origin");
    TS_ASSERT_THROWS(q->setPos(V3D(1, 2, 3)), std::logic_error const &);
    TS_ASSERT_THROWS(q->setRot(Quat(90, V3D(0, 0, 1))), std::logic_error const &);
    TS_ASSERT_THROWS(q->translate(V3D(1, 2, 3)), std::logic_error const &);
    TS_ASSERT_THROWS(q->rotate(Quat(90, V3D(0, 0, 1))), std::logic_error const &);
    TS_ASSERT_EQUALS(q->getPos(), V3D(0, 0, 0));
  }

  void test_a_move_is_seen_by_every_view_of_the_instrument_but_not_the_base() {
    auto const beamline = writable();
    view(beamline, "origin")->setPos(V3D(5, 6, 7));
    TS_ASSERT_EQUALS(view(beamline, "origin")->getPos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(view("origin")->getPos(), V3D(0, 0, 0));
  }

  void test_setPos_is_relative_to_the_parent() {
    auto const beamline = writable();
    auto const q = view(beamline, "child");
    q->setPos(V3D(1, 2, 3));
    TS_ASSERT_EQUALS(q->getRelativePos(), V3D(1, 2, 3));
    TS_ASSERT_EQUALS(q->getPos(), V3D(101, 102, 103));
  }

  void test_children_move_with_their_parent() {
    auto const beamline = writable();
    view(beamline, "parent")->translate(V3D(1, 0, 0));
    auto const child = view(beamline, "child");
    TS_ASSERT_EQUALS(child->getPos(), V3D(102, 101, 101));
    TS_ASSERT_EQUALS(child->getRelativePos(), V3D(1, 1, 1));
  }

  void test_a_parents_rotation_turns_its_children() {
    auto const beamline = writable();
    view(beamline, "parent")->setRot(Quat(90.0, V3D(0, 0, 1)));
    auto const child = view(beamline, "child");
    // relative values have not moved
    TS_ASSERT_EQUALS(child->getRelativePos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(child->getRelativeRot(), Quat());
    // but the absolute position has, about the parent
    TS_ASSERT_EQUALS(child->getPos(), V3D(99, 101, 101));
    TS_ASSERT_EQUALS(child->getRotation(), Quat(90.0, V3D(0, 0, 1)));
  }

  void test_parameters_are_read_from_the_beamline() {
    auto const beamline = writable();
    auto &componentInfo = beamline->mutableComponentInfo();
    auto const parent = view(beamline, "parent");
    auto const child = view(beamline, "child");
    componentInfo.addDouble(parent->index(), "parent_double", 1.5);
    componentInfo.addString(child->index(), "child_string", "hello");

    TS_ASSERT_EQUALS(child->getNumberParameter("parent_double"), std::vector<double>{1.5});
    TS_ASSERT(child->getNumberParameter("parent_double", false).empty());
    TS_ASSERT(child->hasParameter("parent_double"));
    TS_ASSERT(!child->hasParameter("parent_double", false));
    TS_ASSERT_EQUALS(child->getParameterType("child_string"), "string");
    TS_ASSERT_EQUALS(child->getStringParameter("child_string"), std::vector<std::string>{"hello"});
    TS_ASSERT_EQUALS(child->getParameterAsString("parent_double"), "1.5");
    auto const names = child->getParameterNames();
    TS_ASSERT_EQUALS(names.count("parent_double"), 1);
    TS_ASSERT_EQUALS(names.count("child_string"), 1);
    TS_ASSERT_EQUALS(child->getParameterNames(false).count("parent_double"), 0);
  }

  void test_printSelf_names_the_component_and_its_parent() {
    std::ostringstream os;
    view("child")->printSelf(os);
    TS_ASSERT(os.str().find("Name : child") != std::string::npos);
    TS_ASSERT(os.str().find("Parent: parent") != std::string::npos);
  }

  void testGetParameterAndItsType() {
    auto const parent = view(parameterizedTree(), "Parent");
    TS_ASSERT_EQUALS(parent->getStringParameter(m_strName).size(), 1);
    TS_ASSERT_EQUALS(parent->getStringParameter(m_strName)[0], m_strValue);
    TS_ASSERT_EQUALS(parent->getNumberParameter(m_dblName)[0], m_dblValue);
    TS_ASSERT_EQUALS(parent->getPositionParameter(m_posName)[0], m_posValue);
    TS_ASSERT_EQUALS(parent->getRotationParameter(m_quatName)[0], m_quatValue);

    std::string typeName;
    TS_ASSERT_THROWS_NOTHING(typeName = parent->getParameterType(m_strName));
    TS_ASSERT_EQUALS(ParameterInfo::pString(), typeName);
    TS_ASSERT_THROWS_NOTHING(typeName = parent->getParameterType(m_dblName));
    TS_ASSERT_EQUALS(ParameterInfo::pDouble(), typeName);
    TS_ASSERT_THROWS_NOTHING(typeName = parent->getParameterType(m_posName));
    TS_ASSERT_EQUALS(ParameterInfo::pV3D(), typeName);
    TS_ASSERT_THROWS_NOTHING(typeName = parent->getParameterType(m_quatName));
    TS_ASSERT_EQUALS(ParameterInfo::pQuat(), typeName);
  }

  void testThatNonRecursiveGetParameterOnlySearchesCurrentComponent() {
    auto const grandchild = view(parameterizedTree(), "Child2");

    TS_ASSERT_EQUALS(grandchild->getStringParameter(m_strName, false).size(), 0);
    TS_ASSERT_EQUALS(grandchild->getNumberParameter(m_dblName, false).size(), 0);
    TS_ASSERT_EQUALS(grandchild->getPositionParameter(m_posName, false).size(), 0);
    TS_ASSERT_EQUALS(grandchild->getRotationParameter(m_quatName, false).size(), 0);

    auto const params = grandchild->getStringParameter(m_strName + "_child2", false);
    TS_ASSERT_EQUALS(params.size(), 1);
    if (!params.empty()) {
      TS_ASSERT_EQUALS(params[0], m_strValue + "_child2");
    }
  }

  void testThatCorrectParametersAreListed() {
    auto const paramNames = view(parameterizedTree(), "Parent")->getParameterNames();
    TS_ASSERT_EQUALS(paramNames.size(), 4);
    checkBaseParameterNamesExist(paramNames);
  }

  void testThatRecursiveParameterSearchReturnsNamesOfAllParentParameters() {
    auto const beamline = parameterizedTree();
    // Child1
    auto paramNames = view(beamline, "Child1")->getParameterNames();
    TS_ASSERT_EQUALS(paramNames.size(), 5);
    checkBaseParameterNamesExist(paramNames);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child1"), paramNames.end());
    // Child2
    paramNames = view(beamline, "Child2")->getParameterNames();
    TS_ASSERT_EQUALS(paramNames.size(), 6);
    checkBaseParameterNamesExist(paramNames);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child1"), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child2"), paramNames.end());
  }

  void testThatNonRecursiveParameterSearchReturnsOnlyComponentParameters() {
    auto const beamline = parameterizedTree();
    auto paramNames = view(beamline, "Child1")->getParameterNames(false);
    TS_ASSERT_EQUALS(paramNames.size(), 1);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child1"), paramNames.end());

    paramNames = view(beamline, "Child2")->getParameterNames(false);
    TS_ASSERT_EQUALS(paramNames.size(), 1);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child2"), paramNames.end());
  }

  void testThatParComponentHasDefinedParameter() {
    auto const beamline = parameterizedTree();
    auto const child = view(beamline, "Child1");
    auto const grandchild = view(beamline, "Child2");

    TS_ASSERT(child->hasParameter(m_strName + "_child1"));
    TS_ASSERT(grandchild->hasParameter(m_strName + "_child2"));

    // Non-recursive
    TS_ASSERT(grandchild->hasParameter(m_strName + "_child2", false));
    TS_ASSERT(!grandchild->hasParameter(m_strName, false));
  }

private:
  void checkBaseParameterNamesExist(std::set<std::string> const &paramNames) const {
    TS_ASSERT_DIFFERS(paramNames.find(m_strName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_dblName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_posName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_quatName), paramNames.end());
  }

  /// A writable beamline of Instrument -> Parent -> Child1 -> Child2. On Parent are the four base parameters, and on
  /// each child one string parameter of its own.
  std::shared_ptr<BeamlineRef> parameterizedTree() const {
    BeamlineBuilder builder;
    auto const parentNode =
        builder.addAssembly(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "Parent", V3D(1, 1, 1));
    builder.addComponent(builder.addAssembly(parentNode, "Child1", V3D(1, 2, 3)), "Child2", V3D(3, 2, 1));
    auto const beamline = writable(builder);
    auto &componentInfo = beamline->mutableComponentInfo();
    // The builder's handles are not component indices
    auto const parent = componentInfo.indexOfAny("Parent");
    auto const childOne = componentInfo.indexOfAny("Child1");
    auto const childTwo = componentInfo.indexOfAny("Child2");
    componentInfo.addString(parent, m_strName, m_strValue);
    componentInfo.addDouble(parent, m_dblName, m_dblValue);
    componentInfo.addV3D(parent, m_posName, m_posValue);
    componentInfo.addQuat(parent, m_quatName, m_quatValue);
    componentInfo.addString(childOne, m_strName + "_child1", m_strValue + "_child1");
    componentInfo.addString(childTwo, m_strName + "_child2", m_strValue + "_child2");
    return beamline;
  }
  /// A beamline of what the builder describes. Each call builds a beamline of its own, so a writable one may be
  /// changed without touching any other.
  static std::shared_ptr<BeamlineRef> build(BeamlineBuilder const &builder, bool const isWritable = false) {
    auto beamline = std::make_shared<BeamlineRef>(builder.build());
    beamline->writable = isWritable;
    return beamline;
  }

  /// A writable beamline of its own, as a workspace has
  static std::shared_ptr<BeamlineRef> writable(BeamlineBuilder const &builder) { return build(builder, true); }

  /// A view of the named component. Each view is an object of its own, so it may be had mutable.
  static std::shared_ptr<ComponentView> view(std::shared_ptr<BeamlineRef> const &beamline, std::string const &name) {
    return std::make_shared<ComponentView>(beamline, beamline->componentInfo->indexOfAny(name));
  }

  /// A view of the root of the beamline
  static std::shared_ptr<ComponentView> rootView(std::shared_ptr<BeamlineRef> const &beamline) {
    return std::make_shared<ComponentView>(beamline, beamline->componentInfo->root());
  }

  /// instrument
  ///   parent at (100, 100, 100)
  ///     child at (1, 1, 1) relative
  ///   origin at (0, 0, 0)
  static BeamlineBuilder makeBuilder() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.addComponent(builder.addAssembly(root, "parent", V3D(100, 100, 100)), "child", V3D(1, 1, 1));
    builder.addComponent(root, "origin", V3D(0, 0, 0));
    return builder;
  }

  /// A writable beamline of the fixture's instrument, apart from m_beamline and every other
  static std::shared_ptr<BeamlineRef> writable() { return writable(makeBuilder()); }

  std::shared_ptr<ComponentView> view(std::string const &name) const { return view(m_beamline, name); }

  /// The fixture's base beamline, which is not writable
  std::shared_ptr<BeamlineRef> m_beamline;

  std::string const m_strName{"StringParam"};
  std::string const m_strValue{"test-string"};
  std::string const m_dblName{"DblParam"};
  double const m_dblValue{10.0};
  std::string const m_posName{"PosParam"};
  V3D const m_posValue{1, 1, 1};
  std::string const m_quatName{"QuatParam"};
  Quat const m_quatValue{2, 3, 4, 5};
};
