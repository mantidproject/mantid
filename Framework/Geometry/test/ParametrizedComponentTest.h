// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/IComponent.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <memory>
#include <string>

using namespace Mantid;
using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

/** This test used to refer to ParametrizedComponent, a
 * class that has (as of Nov 2010) been folded back into
 * Component.
 */
class ParametrizedComponentTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static ParametrizedComponentTest *createSuite() { return new ParametrizedComponentTest(); }
  static void destroySuite(ParametrizedComponentTest *suite) { delete suite; }

  ParametrizedComponentTest()
      : m_parentComp(nullptr), m_childOneComp(nullptr), m_childTwoComp(nullptr), m_paramMap(), m_strName("StringParam"),
        m_strValue("test-string"), m_dblName("DblParam"), m_dblValue(10.0), m_posName("PosParam"), m_posValue(1, 1, 1),
        m_quatName("QuatParam"), m_quatValue(2, 3, 4, 5) {}

  void test_a_component_outside_its_maps_instrument_cannot_be_parametrized() {
    Component q;
    ParameterMap_const_sptr pmap(new ParameterMap());
    TS_ASSERT_THROWS(Component(&q, pmap.get()), std::invalid_argument const &);

    createParameterizedTree();
    Component other("Other");
    TS_ASSERT_THROWS(Component(&other, m_paramMap.get()), std::invalid_argument const &);
    cleanUpComponent();
  }

  void testIsParametrized() {
    createParameterizedTree();
    Component pq(m_childTwoComp, m_paramMap.get());

    TS_ASSERT(!m_childTwoComp->isParametrized());
    TS_ASSERT(pq.isParametrized());
    cleanUpComponent();
  }

  void testNameLocationOrientationParentValueConstructor() {
    Instrument instrument("Instrument");
    auto *const parent = new Component("Parent", V3D(1, 1, 1), &instrument);
    instrument.add(parent);
    auto *const q = new Component("Child", V3D(5, 6, 7), Quat(1, 1, 1, 1), &instrument);
    instrument.add(q);
    ParameterMap pmap;
    pmap.setInstrument(&instrument);
    Component pq(q, &pmap);

    TS_ASSERT_EQUALS(pq.getName(), "Child");
    TS_ASSERT_EQUALS(pq.getFullName(), "Instrument/Child");
    // check the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), instrument.getName());
    TS_ASSERT(pq.isParentNamed("Instrument"));
    TS_ASSERT(!pq.isParentNamed("Parent"));

    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(pq.getPos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 1, 1, 1));
    TS_ASSERT(!pq.getSideBySideViewPos());
  }

  void test_a_parametrized_component_reads_its_instruments_beamline() {
    createParameterizedTree();
    Component grandchild(m_childTwoComp, m_paramMap.get());
    auto &componentInfo = m_paramMap->mutableComponentInfo();
    auto const index = m_childTwoComp->index();
    componentInfo.setPosition(index, V3D(7, 8, 9));
    componentInfo.setRotation(index, Quat(90, V3D(0, 0, 1)));
    componentInfo.setScaleFactor(index, V3D(2, 2, 2));

    TS_ASSERT_EQUALS(grandchild.getName(), "Child2");
    TS_ASSERT_EQUALS(grandchild.getFullName(), "Instrument/Parent/Child1/Child2");
    TS_ASSERT(grandchild.isParentNamed("Parent"));
    TS_ASSERT(!grandchild.isParentNamed("Parent", 1));
    TS_ASSERT_EQUALS(grandchild.getPos(), V3D(7, 8, 9));
    TS_ASSERT_EQUALS(grandchild.getRelativePos(), componentInfo.relativePosition(index));
    TS_ASSERT_EQUALS(grandchild.getRotation(), Quat(90, V3D(0, 0, 1)));
    TS_ASSERT_EQUALS(grandchild.getRelativeRot(), componentInfo.relativeRotation(index));
    TS_ASSERT_EQUALS(grandchild.getScaleFactor(), V3D(2, 2, 2));
    // The unparametrized component is unchanged
    TS_ASSERT_EQUALS(m_childTwoComp->getPos(), V3D(5, 5, 5));
    cleanUpComponent();
  }

  void test_a_parametrized_component_holds_its_own_index_and_beamline() {
    createParameterizedTree();
    Component const child(m_childOneComp, m_paramMap.get());

    TS_ASSERT_EQUALS(child.index(), m_childOneComp->index());
    TS_ASSERT(child.hasComponentInfo());
    TS_ASSERT(!m_childOneComp->hasComponentInfo());
    cleanUpComponent();
  }

  void test_moving_a_parametrized_component_writes_its_beamline_and_moves_its_children() {
    createParameterizedTree();
    Component parent(m_parentComp, m_paramMap.get());
    Component child(m_childOneComp, m_paramMap.get());
    Component const grandchild(m_childTwoComp, m_paramMap.get());
    auto const &componentInfo = m_paramMap->componentInfo();

    // Positions are relative to the parent, which is at (1, 1, 1)
    child.setPos(V3D(2, 2, 3));
    assertNear(child.getRelativePos(), V3D(2, 2, 3));
    assertNear(componentInfo.position(child.index()), V3D(3, 3, 4));
    assertNear(grandchild.getPos(), V3D(6, 5, 5));

    child.translate(0, 0, 1);
    assertNear(child.getRelativePos(), V3D(2, 2, 4));
    assertNear(child.getPos(), V3D(3, 3, 5));

    // Rotating the parent swings the child about it, keeping the child's relative position
    parent.setRot(Quat(90, V3D(0, 0, 1)));
    assertNear(child.getRelativePos(), V3D(2, 2, 4));
    assertNear(child.getPos(), V3D(-1, 3, 5));

    child.rotate(Quat(90, V3D(0, 0, 1)));
    TS_ASSERT_EQUALS(child.getRelativeRot(), Quat(90, V3D(0, 0, 1)));
    TS_ASSERT_EQUALS(child.getRotation(), Quat(180, V3D(0, 0, 1)));

    // The unparametrized tree is unchanged
    TS_ASSERT_EQUALS(m_childOneComp->getPos(), V3D(2, 3, 4));
    TS_ASSERT_EQUALS(m_parentComp->getRotation(), Quat());
    cleanUpComponent();
  }

  void test_a_view_of_the_physical_instrument_reads_but_cannot_write() {
    auto const neutronic = ComponentCreationHelper::createMinimalInstrument(V3D(0, 0, -10), V3D(0, 0, 0), V3D(0, 0, 1));
    neutronic->setPhysicalInstrument(std::make_unique<Instrument>(*neutronic));
    auto const physical = neutronic->getPhysicalInstrument();
    ParameterMap pmap;
    pmap.setInstrument(neutronic.get());

    auto const *const physicalSource = dynamic_cast<Component const *>(physical->getSource().get());
    Component view(physicalSource, &pmap);

    TS_ASSERT_EQUALS(view.getPos(), V3D(0, 0, -10));
    TS_ASSERT_THROWS(view.setPos(V3D(0, 0, -20)), Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_THROWS(view.setDescription("Moved"), Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_EQUALS(view.getPos(), V3D(0, 0, -10));
  }

  void test_structural_setters_throw_for_a_parametrized_component() {
    createParameterizedTree();
    Component child(m_childOneComp, m_paramMap.get());

    TS_ASSERT_THROWS(child.setName("Renamed"), Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_THROWS(child.setParent(m_parentComp), Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_THROWS(child.setSideBySideViewPos(Kernel::V2D(1, 2)), Kernel::Exception::NotImplementedError const &);
    TS_ASSERT_EQUALS(child.getName(), "Child1");
    cleanUpComponent();
  }

  void testGetParameterAndItsType() {
    Component *paramComp = createSingleParameterizedComponent();
    TS_ASSERT_EQUALS(paramComp->getStringParameter(m_strName).size(), 1);
    TS_ASSERT_EQUALS(paramComp->getStringParameter(m_strName)[0], m_strValue);
    TS_ASSERT_EQUALS(paramComp->getNumberParameter(m_dblName)[0], m_dblValue);
    TS_ASSERT_EQUALS(paramComp->getPositionParameter(m_posName)[0], m_posValue);
    TS_ASSERT_EQUALS(paramComp->getRotationParameter(m_quatName)[0], m_quatValue);

    std::string typeName;
    TS_ASSERT_THROWS_NOTHING(typeName = paramComp->getParameterType(m_strName));
    TS_ASSERT_EQUALS(ParameterMap::pString(), typeName);
    TS_ASSERT_THROWS_NOTHING(typeName = paramComp->getParameterType(m_dblName));
    TS_ASSERT_EQUALS(ParameterMap::pDouble(), typeName);
    TS_ASSERT_THROWS_NOTHING(typeName = paramComp->getParameterType(m_posName));
    TS_ASSERT_EQUALS(ParameterMap::pV3D(), typeName);
    TS_ASSERT_THROWS_NOTHING(typeName = paramComp->getParameterType(m_quatName));
    TS_ASSERT_EQUALS(ParameterMap::pQuat(), typeName);

    delete paramComp;
    cleanUpComponent();
  }

  void testThatNonRecursiveGetParameterOnlySearchesCurrentComponent() {
    createParameterizedTree();
    Component *grandchild = new Component(m_childTwoComp, m_paramMap.get());

    TS_ASSERT_EQUALS(grandchild->getStringParameter(m_strName, false).size(), 0);
    TS_ASSERT_EQUALS(grandchild->getNumberParameter(m_dblName, false).size(), 0);
    TS_ASSERT_EQUALS(grandchild->getPositionParameter(m_posName, false).size(), 0);
    TS_ASSERT_EQUALS(grandchild->getRotationParameter(m_quatName, false).size(), 0);

    std::vector<std::string> params = grandchild->getStringParameter(m_strName + "_child2", false);
    const size_t nParams = params.size();
    TS_ASSERT_EQUALS(nParams, 1);
    if (nParams > 0) {
      TS_ASSERT_EQUALS(params[0], m_strValue + "_child2");
    }

    delete grandchild;
    cleanUpComponent();
  }

  void testThatCorrectParametersAreListed() {
    Component *paramComp = createSingleParameterizedComponent();
    auto paramNames = paramComp->getParameterNames();

    TS_ASSERT_EQUALS(paramNames.size(), 4);
    checkBaseParameterNamesExist(paramNames);
    delete paramComp;
    cleanUpComponent();
  }

  void testThatRecursiveParameterSearchReturnsNamesOfAllParentParameters() {
    createParameterizedTree();
    Component *parent = new Component(m_parentComp, m_paramMap.get());
    Component *child = new Component(m_childOneComp, m_paramMap.get());
    Component *grandchild = new Component(m_childTwoComp, m_paramMap.get());

    // Parent
    auto paramNames = parent->getParameterNames();
    TS_ASSERT_EQUALS(paramNames.size(), 4);
    checkBaseParameterNamesExist(paramNames);
    // Child
    paramNames = child->getParameterNames();
    TS_ASSERT_EQUALS(paramNames.size(), 5);
    checkBaseParameterNamesExist(paramNames);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child1"), paramNames.end());
    // Grandchild
    paramNames = grandchild->getParameterNames();
    TS_ASSERT_EQUALS(paramNames.size(), 6);
    checkBaseParameterNamesExist(paramNames);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child1"), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child2"), paramNames.end());

    delete parent;
    delete child;
    delete grandchild;
    cleanUpComponent();
  }

  void testThatNonRecursiveParameterSearchReturnsOnlyComponentParameters() {
    createParameterizedTree();
    Component *child = new Component(m_childOneComp, m_paramMap.get());
    auto paramNames = child->getParameterNames(false);
    TS_ASSERT_EQUALS(paramNames.size(), 1);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child1"), paramNames.end());

    Component *grandchild = new Component(m_childTwoComp, m_paramMap.get());
    paramNames = grandchild->getParameterNames(false);
    TS_ASSERT_EQUALS(paramNames.size(), 1);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child2"), paramNames.end());

    delete child;
    delete grandchild;
    cleanUpComponent();
  }

  void testThatParComponentHasDefinedParameter() {
    createParameterizedTree();
    Component *child = new Component(m_childOneComp, m_paramMap.get());
    Component *grandchild = new Component(m_childTwoComp, m_paramMap.get());

    TS_ASSERT_EQUALS(child->hasParameter(m_strName + "_child1"), true);
    TS_ASSERT_EQUALS(grandchild->hasParameter(m_strName + "_child2"), true);

    // Non-recursive
    TS_ASSERT_EQUALS(grandchild->hasParameter(m_strName + "_child2", false), true);
    TS_ASSERT_EQUALS(grandchild->hasParameter(m_strName, false), false);

    delete child;
    delete grandchild;
    cleanUpComponent();
  }

private:
  static void assertNear(V3D const &actual, V3D const &expected) {
    TSM_ASSERT_DELTA(actual.toString() + " != " + expected.toString(), actual.distance(expected), 0.0, 1e-12);
  }

  void checkBaseParameterNamesExist(const std::set<std::string> &paramNames) {
    TS_ASSERT_DIFFERS(paramNames.find(m_strName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_dblName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_posName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_quatName), paramNames.end());
  }

  Component *createSingleParameterizedComponent() {
    createParameterizedTree();
    ParameterMap_const_sptr const_pmap = std::dynamic_pointer_cast<const ParameterMap>(m_paramMap);
    return new Component(m_parentComp, const_pmap.get());
  }

  /// An instrument holding Parent -> Child1 -> Child2, with a map attached to it. The parameters are written by
  /// component index: on Parent the four base parameters, and on each child one string parameter of its own.
  void createParameterizedTree() {
    m_instrument = std::make_shared<Instrument>("Instrument");
    auto *const parent = new CompAssembly("Parent", m_instrument.get());
    parent->setPos(V3D(1, 1, 1));
    auto *const childOne = new CompAssembly("Child1", parent);
    childOne->setPos(V3D(1, 2, 3));
    m_childTwoComp = new Component("Child2", V3D(3, 2, 1), childOne);
    childOne->add(m_childTwoComp);
    m_parentComp = parent;
    m_childOneComp = childOne;

    m_paramMap = std::make_shared<ParameterMap>();
    m_paramMap->setInstrument(m_instrument.get());
    auto &componentInfo = m_paramMap->mutableComponentInfo();
    auto const parentIndex = m_parentComp->index();
    componentInfo.addString(parentIndex, m_strName, m_strValue);
    componentInfo.addDouble(parentIndex, m_dblName, m_dblValue);
    componentInfo.addV3D(parentIndex, m_posName, m_posValue);
    componentInfo.addQuat(parentIndex, m_quatName, m_quatValue);
    componentInfo.addString(m_childOneComp->index(), m_strName + "_child1", m_strValue + "_child1");
    componentInfo.addString(m_childTwoComp->index(), m_strName + "_child2", m_strValue + "_child2");
  }

  /// The components are owned by the instrument
  void cleanUpComponent() {
    m_paramMap.reset();
    m_instrument.reset();
    m_parentComp = nullptr;
    m_childOneComp = nullptr;
    m_childTwoComp = nullptr;
  }

  std::shared_ptr<Instrument> m_instrument;
  Component *m_parentComp, *m_childOneComp, *m_childTwoComp;
  ParameterMap_sptr m_paramMap;

  const std::string m_strName;
  const std::string m_strValue;
  const std::string m_dblName;
  const double m_dblValue;
  const std::string m_posName;
  const V3D m_posValue;
  const std::string m_quatName;
  const Quat m_quatValue;
};
