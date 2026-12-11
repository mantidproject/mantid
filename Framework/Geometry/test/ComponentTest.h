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
#include "MantidGeometry/Instrument/ParComponentFactory.h"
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

/** Component is a view of one component of a beamline: its index in the beamline's ComponentInfo and the beamline.
 */
class ComponentTest : public CxxTest::TestSuite {
public:
  static ComponentTest *createSuite() { return new ComponentTest(); }
  static void destroySuite(ComponentTest *suite) { delete suite; }

  ComponentTest() : m_instrument(makeInstrument()) {}

  void test_a_view_needs_a_beamline() { TS_ASSERT_THROWS(Component(nullptr, 0), std::invalid_argument const &); }

  void test_a_view_needs_an_index_in_its_beamline() {
    auto const &beamline = m_instrument->beamline();
    TS_ASSERT_THROWS(Component(beamline, beamline->componentInfo->size()), std::out_of_range const &);
  }

  void test_a_view_holds_its_index_and_beamline() {
    auto const &beamline = m_instrument->beamline();
    auto const index = beamline->componentInfo->indexOfAny("child");
    Component const view(beamline, index);
    TS_ASSERT_EQUALS(view.index(), index);
    TS_ASSERT_EQUALS(view.beamline(), beamline);
    TS_ASSERT_EQUALS(view.getName(), "child");
  }

  void test_views_are_made_on_demand() {
    auto const first = m_instrument->getComponentByName("child");
    auto const second = m_instrument->getComponentByName("child");
    // Different objects, of the same component
    TS_ASSERT_DIFFERS(first.get(), second.get());
    TS_ASSERT_EQUALS(first->index(), second->index());
  }

  void test_clone_is_a_view_of_the_same_component() {
    auto const view = component("child");
    std::unique_ptr<IComponent> const clone(view->clone());
    TS_ASSERT_EQUALS(clone->index(), view->index());
    TS_ASSERT_EQUALS(clone->getName(), "child");
    TS_ASSERT_EQUALS(clone->getPos(), view->getPos());
  }

  void test_getParameterType_of_a_component_without_parameters_is_empty() {
    TS_ASSERT_EQUALS(component("child")->getParameterType("no_such_parameter"), "");
  }

  void test_a_view_of_a_base_instrument_is_not_parametrized() {
    TS_ASSERT(!component("child")->isParametrized());
    TS_ASSERT(component("child", *writable())->isParametrized());
  }

  void testGetParent() {
    auto const q = component("child");
    TS_ASSERT(q->getParent());
    TS_ASSERT_EQUALS(q->getParent()->getName(), "parent");
    TS_ASSERT_EQUALS(q->getParent()->getPos(), V3D(100, 100, 100));
    TS_ASSERT(!m_instrument->getParent());
  }

  void test_isParentNamed() {
    auto const q = component("child");
    TS_ASSERT(q->isParentNamed("parent"));
    TS_ASSERT(q->isParentNamed("instrument"));
    TS_ASSERT(!q->isParentNamed("instrument", 1)); // not deep enough
    TS_ASSERT(q->isParentNamed("instrument", 2));  // that reaches it
    TS_ASSERT(!q->isParentNamed("DeadbeatDad"));
    TS_ASSERT(!q->isParentNamed("child"));
  }

  void testGetAncestors() {
    auto const ancestors = component("child")->getAncestors();
    TS_ASSERT_EQUALS(ancestors.size(), 2);
    TS_ASSERT_EQUALS(ancestors[0]->getName(), "parent");
    TS_ASSERT_EQUALS(ancestors[1]->getName(), "instrument");
  }

  void testGetAncestors_of_a_writable_view_are_writable() {
    auto const ancestors = component("child", *writable())->getAncestors();
    TS_ASSERT_EQUALS(ancestors.size(), 2);
    TS_ASSERT(ancestors[0]->isParametrized());
  }

  void testDescription() {
    auto const instrument = writable();
    auto const parent = component("parent", *instrument);
    auto const q = component("child", *instrument);
    instrument->beamline()->mutableComponentInfo().addString(q->index(), "ChildMessage", "Message from a child");

    TS_ASSERT_THROWS_NOTHING(q->setDescription("This is child description. This is long child description."));

    TS_ASSERT_EQUALS(parent->getShortDescription(), "");
    TS_ASSERT_EQUALS(q->getShortDescription(), "This is child description.");
    TS_ASSERT_EQUALS(q->getParamShortDescription("child"), "This is child description.");
    TS_ASSERT_EQUALS(q->getDescription(), "This is child description. This is long child description.");
  }

  void test_setDescription_of_a_base_instrument_throws() {
    TS_ASSERT_THROWS(component("child")->setDescription("descr"), std::logic_error const &);
  }

  void testGetFullName() {
    TS_ASSERT_EQUALS(component("parent")->getFullName(), "instrument/parent");
    TS_ASSERT_EQUALS(component("child")->getFullName(), "instrument/parent/child");
  }

  void test_the_structure_is_fixed() {
    auto const q = component("child", *writable());
    TS_ASSERT_THROWS(q->setParent(nullptr), Mantid::Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_THROWS(q->setName("bertie"), Mantid::Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_THROWS(q->setSideBySideViewPos(Mantid::Kernel::V2D(1, 2)),
                     Mantid::Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_EQUALS(q->getName(), "child");
  }

  void test_side_by_side_view_position_is_unset_by_default() { TS_ASSERT(!component("child")->getSideBySideViewPos()); }

  void test_scale_factor_is_one_by_default() { TS_ASSERT_EQUALS(component("child")->getScaleFactor(), V3D(1, 1, 1)); }

  void test_a_base_instrument_cannot_be_moved() {
    auto const q = component("origin");
    TS_ASSERT_THROWS(q->setPos(V3D(1, 2, 3)), std::logic_error const &);
    TS_ASSERT_THROWS(q->setRot(Quat(90, V3D(0, 0, 1))), std::logic_error const &);
    TS_ASSERT_THROWS(q->translate(V3D(1, 2, 3)), std::logic_error const &);
    TS_ASSERT_THROWS(q->rotate(Quat(90, V3D(0, 0, 1))), std::logic_error const &);
    TS_ASSERT_EQUALS(q->getPos(), V3D(0, 0, 0));
  }

  void testSetPos() {
    V3D pos2(5, 6, 7);
    V3D pos3(-999999, 999999, 999999);
    V3D pos4(0.31, -0.000000000000000001, 999999999999.8);
    auto const instrument = writable();
    auto const q = component("origin", *instrument);
    TS_ASSERT_EQUALS(q->getPos(), V3D(0, 0, 0));
    q->setPos(pos2);
    TS_ASSERT_EQUALS(q->getPos(), pos2);
    q->setPos(pos3);
    TS_ASSERT_EQUALS(q->getPos(), pos3);
    q->setPos(pos4.X(), pos4.Y(), pos4.Z());
    TS_ASSERT_EQUALS(q->getPos(), pos4);
    // The write is to the beamline, so every view sees it
    TS_ASSERT_EQUALS(component("origin", *instrument)->getPos(), pos4);
    TS_ASSERT_EQUALS(instrument->beamline()->componentInfo->position(q->index()), pos4);
    // ...but not the base instrument
    TS_ASSERT_EQUALS(component("origin")->getPos(), V3D(0, 0, 0));
  }

  void test_setPos_is_relative_to_the_parent() {
    auto const instrument = writable();
    auto const q = component("child", *instrument);
    q->setPos(V3D(1, 2, 3));
    TS_ASSERT_EQUALS(q->getRelativePos(), V3D(1, 2, 3));
    TS_ASSERT_EQUALS(q->getPos(), V3D(101, 102, 103));
  }

  void testSetRot() {
    Quat rot2(90, V3D(0, 0, 1));
    Quat rot3(30, V3D(1, 0, 0));
    auto const instrument = writable();
    auto const q = component("origin", *instrument);
    TS_ASSERT_EQUALS(q->getRelativeRot(), Quat(1, 0, 0, 0));
    q->setRot(rot2);
    TS_ASSERT_EQUALS(q->getRelativeRot(), rot2);
    q->setRot(rot3);
    TS_ASSERT_EQUALS(q->getRelativeRot(), rot3);
  }

  void testTranslate() {
    V3D translate1(5, 6, 7);
    V3D translate2(-16, -17, -18);
    auto const instrument = writable();
    auto const q = component("comp1", *instrument);
    TS_ASSERT_EQUALS(q->getPos(), V3D(10, 0, 0));
    q->translate(translate1);
    TS_ASSERT_EQUALS(q->getPos(), V3D(15, 6, 7));
    q->translate(translate2.X(), translate2.Y(), translate2.Z());
    TS_ASSERT_EQUALS(q->getPos(), V3D(-1, -11, -11));
  }

  void testRelativeTranslate() {
    V3D parentPos(100, 100, 100);
    V3D pos1(1, 1, 1);
    V3D translate1(5, 6, 7);
    V3D pos2(6, 7, 8);
    V3D translate2(-16, -17, -18);
    V3D pos3(-10, -10, -10);

    auto const instrument = writable();
    auto const child = component("child", *instrument);
    TS_ASSERT_EQUALS(child->getPos(), pos1 + parentPos);
    TS_ASSERT_EQUALS(child->getRelativePos(), pos1);
    child->translate(translate1);
    TS_ASSERT_EQUALS(child->getPos(), pos2 + parentPos);
    TS_ASSERT_EQUALS(child->getRelativePos(), pos2);
    child->translate(translate2.X(), translate2.Y(), translate2.Z());
    TS_ASSERT_EQUALS(child->getPos(), pos3 + parentPos);
    TS_ASSERT_EQUALS(child->getRelativePos(), pos3);
  }

  void test_children_move_with_their_parent() {
    auto const instrument = writable();
    component("parent", *instrument)->translate(V3D(1, 0, 0));
    auto const child = component("child", *instrument);
    TS_ASSERT_EQUALS(child->getPos(), V3D(102, 101, 101));
    TS_ASSERT_EQUALS(child->getRelativePos(), V3D(1, 1, 1));
  }

  void testRotate() {
    Quat rot1(45, V3D(1, 0, 0));
    Quat rot2(30, V3D(0, 1, 0));
    auto const instrument = writable();
    auto const comp = component("origin", *instrument);
    comp->setRot(rot1);
    comp->rotate(rot2);
    auto const rot12 = rot1 * rot2;
    TS_ASSERT_EQUALS(comp->getRelativeRot(), rot12);

    // Rotate by angle+axis not implemented yet. Check for exception throw
    TS_ASSERT_THROWS(comp->rotate(45, V3D(1, 1, 1)), const Mantid::Kernel::Exception::NotImplementedError &);
  }

  void test_a_parents_rotation_turns_its_children() {
    auto const instrument = writable();
    auto const parent = component("parent", *instrument);
    parent->setRot(Quat(90.0, V3D(0, 0, 1)));
    auto const child = component("child", *instrument);
    // relative values have not moved
    TS_ASSERT_EQUALS(child->getRelativePos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(child->getRelativeRot(), Quat());
    // but the absolute position has, about the parent
    TS_ASSERT_EQUALS(child->getPos(), V3D(99, 101, 101));
    TS_ASSERT_EQUALS(child->getRotation(), Quat(90.0, V3D(0, 0, 1)));
  }

  void testRotation() {
    auto const child = component("rotatedChild");
    TS_ASSERT_EQUALS(child->getRotation(), Quat(90, V3D(1, 0, 0)));
    TS_ASSERT_EQUALS(child->getRelativeRot(), Quat(45, V3D(1, 0, 0)));
    // Check we get back just the child's rotation if we set the parent's to none
    auto const instrument = writable();
    component("rotated", *instrument)->setRot(Quat(1, 0, 0, 0));
    auto const unrotated = component("rotatedChild", *instrument);
    TS_ASSERT_EQUALS(unrotated->getRotation(), Quat(45, V3D(1, 0, 0)));
    TS_ASSERT_EQUALS(unrotated->getRotation(), unrotated->getRelativeRot());
  }

  void testGetDistance() {
    auto const compOrigin = component("origin");
    TS_ASSERT_EQUALS(compOrigin->getDistance(*component("comp1")), 10);
    TS_ASSERT_EQUALS(compOrigin->getDistance(*component("comp2")), 10);
    TS_ASSERT_EQUALS(compOrigin->getDistance(*component("comp3")), 5);
    TS_ASSERT_DELTA(compOrigin->getDistance(*component("comp4")), 17.3205, 0.001);
    TS_ASSERT_DELTA(component("comp1")->getDistance(*component("comp2")), 14.1421, 0.001);
  }

  void test_parameters_are_read_from_the_beamline() {
    auto const instrument = writable();
    auto &componentInfo = instrument->beamline()->mutableComponentInfo();
    auto const parent = component("parent", *instrument);
    auto const child = component("child", *instrument);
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

  void testGetParameterVisibile() {
    auto const instrument = writable();
    auto const origin = component("origin", *instrument);
    auto &componentInfo = instrument->beamline()->mutableComponentInfo();
    componentInfo.addString(origin->index(), "Hidden string parameter", "hidden values", nullptr, "false");
    componentInfo.addDouble(origin->index(), "Hidden double parameter", 0.0, nullptr, "false");

    auto const names = origin->getParameterNames(false);
    TS_ASSERT_EQUALS(names.size(), 2);
    for (auto const &name : names) {
      TS_ASSERT_EQUALS(origin->getParameterVisible(name, false), false);
    }
  }

  void test_printSelf_names_the_component_and_its_parent() {
    std::ostringstream os;
    component("child")->printSelf(os);
    TS_ASSERT(os.str().find("Name : child") != std::string::npos);
    TS_ASSERT(os.str().find("Parent: parent") != std::string::npos);
  }

  void testType() { TS_ASSERT_EQUALS(component("origin")->type(), "LogicalComponent"); }

private:
  /// instrument
  ///   parent at (100, 100, 100)
  ///     child at (1, 1, 1) relative
  ///   rotated at (2, 0, 0), 45 degrees about x
  ///     rotatedChild at (1, 0, 0) relative, 45 degrees about x relative
  ///   origin at (0, 0, 0); comp1 to comp4 elsewhere
  static Instrument_sptr makeInstrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const parent = builder.addAssembly(root, "parent", V3D(100, 100, 100));
    builder.addComponent(parent, "child", V3D(1, 1, 1));
    auto const rotated = builder.addAssembly(root, "rotated", V3D(2, 0, 0), Quat(45, V3D(1, 0, 0)));
    builder.addComponent(rotated, "rotatedChild", V3D(1, 0, 0), Quat(45, V3D(1, 0, 0)));
    builder.addComponent(root, "origin", V3D(0, 0, 0));
    builder.addComponent(root, "comp1", V3D(10, 0, 0));
    builder.addComponent(root, "comp2", V3D(0, -10, 0));
    builder.addComponent(root, "comp3", V3D(0, 3, 4));
    builder.addComponent(root, "comp4", V3D(-10, -10, -10));
    return Instrument::fromBeamline(builder.build());
  }

  /// A writable view of a copy of the instrument, as a workspace has
  Instrument_sptr writable() const { return ComponentCreationHelper::writableCopy(*m_instrument); }

  /// A view of the named component. Each view is an object of its own, so it may be had mutable.
  static std::shared_ptr<Component> component(std::string const &name, Instrument const &instrument) {
    auto const view = std::const_pointer_cast<Component>(
        std::dynamic_pointer_cast<const Component>(instrument.getComponentByName(name)));
    TS_ASSERT(view);
    return view;
  }

  std::shared_ptr<Component> component(std::string const &name) const { return component(name, *m_instrument); }

  Instrument_sptr m_instrument;
};
