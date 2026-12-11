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
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <sstream>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ComponentTest : public CxxTest::TestSuite {
public:
  static ComponentTest *createSuite() { return new ComponentTest(); }
  static void destroySuite(ComponentTest *suite) { delete suite; }

  ComponentTest() : m_instrument(makeInstrument()) {}

  void test_getParameterType_of_an_unparametrized_component_is_empty() {
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "unparametrized");
    auto const instrument = build(builder);
    Component const component = *view(*instrument, "unparametrized");
    TS_ASSERT_EQUALS(component.getParameterType("anything"), "");
    TS_ASSERT_EQUALS(component.getParameterType("anything", false), "");
  }

  void testEmptyConstructor() {
    BeamlineBuilder builder;
    builder.addAssembly(BeamlineBuilder::noParent, "");
    auto const instrument = build(builder);
    auto const &q = *instrument;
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
    auto const instrument = build(builder);
    auto const &q = *instrument;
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
    auto const instrument = build(builder);
    auto const &parent = *instrument;
    Component const q = *view(*instrument, "Child");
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
    auto const instrument = build(builder);
    auto const &parent = *instrument;
    Component const q = *view(*instrument, "Child");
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
    auto const instrument = build(builder);
    auto const &parent = *instrument;
    Component const q = *view(*instrument, "Child");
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
    auto const instrument = build(builder);
    Component const q = *view(*instrument, "Child");
    Component copy = q;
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
    auto const instrument = build(builder);
    Component const q = *view(*instrument, "Child");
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
    auto const instrument = build(builder);
    auto const &parent = *instrument;
    Component const q = *view(*instrument, "Child");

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
    auto const instrument = build(builder);
    Component const q = *view(*instrument, "Child");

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
    auto const instrument = build(builder);
    auto const &parent = *instrument;
    Component const q = *view(*instrument, "Child");

    std::vector<std::shared_ptr<const IComponent>> ancs = q.getAncestors();
    TS_ASSERT(ancs.size() == 1);
    TS_ASSERT_EQUALS(ancs[0]->getName(), parent.getName());
  }

  void testGetAncestors_Parametrized() {
    BeamlineBuilder builder;
    // name and parent
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Parent", V3D(1, 1, 1)), "Child", V3D(5, 6, 7),
                         Quat(1, 1, 1, 1));
    auto const instrument = build(builder);
    auto const &parent = *instrument;
    auto const parametrized = ComponentCreationHelper::writableCopy(*instrument);
    Component const pq = *view(*parametrized, "Child");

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
    auto const instrument = build(builder);
    Component parent = *view(*instrument, "Parent");
    Component const q = *view(*instrument, "Child");

    TS_ASSERT_THROWS(parent.setDescription("descr"), const std::logic_error &);

    auto const parametrized = ComponentCreationHelper::writableCopy(*instrument);
    auto &componentInfo = parametrized->beamline()->mutableComponentInfo();
    componentInfo.addString(q.index(), "ChildMessage", "Message from a child");
    Component pq = *view(*parametrized, "Child");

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
    auto const instrument = build(builder);
    auto const &parent = *instrument;
    Component const q = *view(*instrument, "Child");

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
    auto const instrument = ComponentCreationHelper::writableCopy(*build(builder));
    Component q = *view(*instrument, "testSetPos");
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
    auto const instrument = ComponentCreationHelper::writableCopy(*build(builder));
    Component q = *view(*instrument, "testSetRot");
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
    auto const instrument = ComponentCreationHelper::writableCopy(*build(builder));
    Component q = *view(*instrument, "testTranslate");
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
    auto const instrument = ComponentCreationHelper::writableCopy(*build(builder));
    Component child = *view(*instrument, "testTranslate");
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
    auto const instrument = ComponentCreationHelper::writableCopy(*build(builder));
    Component comp = *view(*instrument, "testSetRot");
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
    auto const instrument = ComponentCreationHelper::writableCopy(*build(builder));
    Component parent = *view(*instrument, "c1");
    Component const child = *view(*instrument, "c2");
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
    auto const instrument = build(builder);
    Component const compOrigin = *view(*instrument, "origin");
    Component const comp1 = *view(*instrument, "comp1");
    Component const comp2 = *view(*instrument, "comp2");
    Component const comp3 = *view(*instrument, "comp3");
    Component const comp4 = *view(*instrument, "comp4");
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
    auto const instrument = ComponentCreationHelper::writableCopy(*build(builder));
    auto &componentInfo = instrument->beamline()->mutableComponentInfo();
    auto const index = view(*instrument, "origin")->index();
    componentInfo.addString(index, "Hidden string parameter", "hidden values", nullptr, "false");
    componentInfo.addDouble(index, "Hidden double parameter", 0.0, nullptr, "false");

    Component const parametrized = *view(*instrument, "origin");
    auto const names = parametrized.getParameterNames(false);
    TS_ASSERT_EQUALS(names.size(), 2);
    for (auto const &name : names) {
      TS_ASSERT_EQUALS(parametrized.getParameterVisible(name, false), false);
    }
  }

  void testType() {
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "instrument"), "comp");
    auto const instrument = build(builder);
    Component const comp = *view(*instrument, "comp");
    TS_ASSERT_EQUALS(comp.type(), "LogicalComponent");
  }

  // Component is a view of one component of a beamline: its index in the beamline's ComponentInfo and the beamline.

  void test_a_view_needs_a_beamline() { TS_ASSERT_THROWS(Component(nullptr, 0), std::invalid_argument const &); }

  void test_a_view_needs_an_index_in_its_beamline() {
    auto const &beamline = m_instrument->beamline();
    TS_ASSERT_THROWS(Component(beamline, beamline->componentInfo->size()), std::out_of_range const &);
  }

  void test_a_view_holds_its_index_and_beamline() {
    auto const &beamline = m_instrument->beamline();
    auto const index = beamline->componentInfo->indexOfAny("child");
    Component const component(beamline, index);
    TS_ASSERT_EQUALS(component.index(), index);
    TS_ASSERT_EQUALS(component.beamline(), beamline);
    TS_ASSERT_EQUALS(component.getName(), "child");
  }

  void test_views_are_made_on_demand() {
    auto const first = m_instrument->getComponentByName("child");
    auto const second = m_instrument->getComponentByName("child");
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
    TS_ASSERT(view(*writable(), "child")->isParametrized());
  }

  void test_the_structure_is_fixed() {
    auto const q = view(*writable(), "child");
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
    auto const instrument = writable();
    view(*instrument, "origin")->setPos(V3D(5, 6, 7));
    TS_ASSERT_EQUALS(view(*instrument, "origin")->getPos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(view("origin")->getPos(), V3D(0, 0, 0));
  }

  void test_setPos_is_relative_to_the_parent() {
    auto const instrument = writable();
    auto const q = view(*instrument, "child");
    q->setPos(V3D(1, 2, 3));
    TS_ASSERT_EQUALS(q->getRelativePos(), V3D(1, 2, 3));
    TS_ASSERT_EQUALS(q->getPos(), V3D(101, 102, 103));
  }

  void test_children_move_with_their_parent() {
    auto const instrument = writable();
    view(*instrument, "parent")->translate(V3D(1, 0, 0));
    auto const child = view(*instrument, "child");
    TS_ASSERT_EQUALS(child->getPos(), V3D(102, 101, 101));
    TS_ASSERT_EQUALS(child->getRelativePos(), V3D(1, 1, 1));
  }

  void test_a_parents_rotation_turns_its_children() {
    auto const instrument = writable();
    view(*instrument, "parent")->setRot(Quat(90.0, V3D(0, 0, 1)));
    auto const child = view(*instrument, "child");
    // relative values have not moved
    TS_ASSERT_EQUALS(child->getRelativePos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(child->getRelativeRot(), Quat());
    // but the absolute position has, about the parent
    TS_ASSERT_EQUALS(child->getPos(), V3D(99, 101, 101));
    TS_ASSERT_EQUALS(child->getRotation(), Quat(90.0, V3D(0, 0, 1)));
  }

  void test_parameters_are_read_from_the_beamline() {
    auto const instrument = writable();
    auto &componentInfo = instrument->beamline()->mutableComponentInfo();
    auto const parent = view(*instrument, "parent");
    auto const child = view(*instrument, "child");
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

private:
  static Instrument_sptr build(BeamlineBuilder const &builder) { return Instrument::fromBeamline(builder.build()); }

  /// A view of the named component. Each view is an object of its own, so it may be had mutable.
  static std::shared_ptr<Component> view(Instrument const &instrument, std::string const &name) {
    auto const component = std::const_pointer_cast<Component>(
        std::dynamic_pointer_cast<const Component>(instrument.getComponentByName(name)));
    TS_ASSERT(component);
    return component;
  }

  /// instrument
  ///   parent at (100, 100, 100)
  ///     child at (1, 1, 1) relative
  ///   origin at (0, 0, 0)
  static Instrument_sptr makeInstrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.addComponent(builder.addAssembly(root, "parent", V3D(100, 100, 100)), "child", V3D(1, 1, 1));
    builder.addComponent(root, "origin", V3D(0, 0, 0));
    return build(builder);
  }

  /// A writable view of a copy of the instrument, as a workspace has
  Instrument_sptr writable() const { return ComponentCreationHelper::writableCopy(*m_instrument); }

  std::shared_ptr<Component> view(std::string const &name) const { return view(*m_instrument, name); }

  Instrument_sptr m_instrument;
};
