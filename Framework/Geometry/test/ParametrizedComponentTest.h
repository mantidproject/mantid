// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/IComponent.h"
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

  void testEmptyConstructor() {
    LegacyComponent q;

    ParameterMap_const_sptr pmap(new ParameterMap());
    LegacyComponent pq(&q, pmap.get());

    TS_ASSERT_EQUALS(pq.getName(), "");
    TS_ASSERT(!pq.getParent());
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testIsParametrized() {
    LegacyComponent q;
    ParameterMap_const_sptr pmap(new ParameterMap());
    LegacyComponent pq(&q, pmap.get());

    TS_ASSERT(!q.isParametrized());
    TS_ASSERT(pq.isParametrized());
  }

  void testNameLocationOrientationParentValueConstructor() {
    LegacyComponent parent("Parent", V3D(1, 1, 1));
    // name and parent
    LegacyComponent q("Child", V3D(5, 6, 7), Quat(1, 1, 1, 1), &parent);
    ParameterMap_const_sptr pmap(new ParameterMap());
    LegacyComponent pq(&q, pmap.get());

    TS_ASSERT_EQUALS(pq.getName(), "Child");
    // check the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), parent.getName());

    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(pq.getPos(), V3D(6, 7, 8));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void testGetParameterAndItsType() {
    LegacyComponent *paramComp = createSingleParameterizedComponent();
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
    LegacyComponent *grandchild = new LegacyComponent(m_childTwoComp, m_paramMap.get());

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
    LegacyComponent *paramComp = createSingleParameterizedComponent();
    auto paramNames = paramComp->getParameterNames();

    TS_ASSERT_EQUALS(paramNames.size(), 4);
    checkBaseParameterNamesExist(paramNames);
    delete paramComp;
    cleanUpComponent();
  }

  void testThatRecursiveParameterSearchReturnsNamesOfAllParentParameters() {
    createParameterizedTree();
    LegacyComponent *parent = new LegacyComponent(m_parentComp, m_paramMap.get());
    LegacyComponent *child = new LegacyComponent(m_childOneComp, m_paramMap.get());
    LegacyComponent *grandchild = new LegacyComponent(m_childTwoComp, m_paramMap.get());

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
    LegacyComponent *child = new LegacyComponent(m_childOneComp, m_paramMap.get());
    auto paramNames = child->getParameterNames(false);
    TS_ASSERT_EQUALS(paramNames.size(), 1);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child1"), paramNames.end());

    LegacyComponent *grandchild = new LegacyComponent(m_childTwoComp, m_paramMap.get());
    paramNames = grandchild->getParameterNames(false);
    TS_ASSERT_EQUALS(paramNames.size(), 1);
    TS_ASSERT_DIFFERS(paramNames.find(m_strName + "_child2"), paramNames.end());

    delete child;
    delete grandchild;
    cleanUpComponent();
  }

  void testThatParComponentHasDefinedParameter() {
    createParameterizedTree();
    LegacyComponent *child = new LegacyComponent(m_childOneComp, m_paramMap.get());
    LegacyComponent *grandchild = new LegacyComponent(m_childTwoComp, m_paramMap.get());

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
  void checkBaseParameterNamesExist(const std::set<std::string> &paramNames) {
    TS_ASSERT_DIFFERS(paramNames.find(m_strName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_dblName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_posName), paramNames.end());
    TS_ASSERT_DIFFERS(paramNames.find(m_quatName), paramNames.end());
  }

  LegacyComponent *createSingleParameterizedComponent() {
    createParameterizedTree();
    ParameterMap_const_sptr const_pmap = std::dynamic_pointer_cast<const ParameterMap>(m_paramMap);
    return new LegacyComponent(m_parentComp, const_pmap.get());
  }

  /// An instrument holding Parent -> Child1 -> Child2, with a map attached to it. The parameters are written by
  /// component index: on Parent the four base parameters, and on each child one string parameter of its own.
  void createParameterizedTree() {
    m_instrument = std::make_shared<Instrument>("Instrument");
    auto *const parent = new CompAssembly("Parent", m_instrument.get());
    parent->setPos(V3D(1, 1, 1));
    auto *const childOne = new CompAssembly("Child1", parent);
    childOne->setPos(V3D(1, 2, 3));
    m_childTwoComp = new LegacyComponent("Child2", V3D(3, 2, 1), childOne);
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
  LegacyComponent *m_parentComp, *m_childOneComp, *m_childTwoComp;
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
