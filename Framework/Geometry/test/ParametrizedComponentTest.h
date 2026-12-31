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
#include "MantidGeometry/Instrument/ParameterInfo.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cxxtest/TestSuite.h>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

/** A parametrized component is a view of a component of a writable beamline, as a workspace has: its parameters and
 * its placement are read from that beamline.
 */
class ParametrizedComponentTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static ParametrizedComponentTest *createSuite() { return new ParametrizedComponentTest(); }
  static void destroySuite(ParametrizedComponentTest *suite) { delete suite; }

  void testEmptyConstructor() {
    // An unnamed component at the origin of an instrument
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "");
    auto const beamline = writable(builder);
    auto const &componentInfo = *beamline->componentInfo;
    ComponentView const pq(beamline, componentInfo.children(componentInfo.root()).front());

    TS_ASSERT_EQUALS(pq.getName(), "");
    // The instrument at the origin is the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), "Instrument");
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the parent is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testIsParametrized() {
    BeamlineBuilder builder;
    builder.addComponent(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "q");
    // A view of a base instrument's beamline is not parametrized, and one of a workspace's is
    TS_ASSERT(!view(base(builder), "q")->isParametrized());
    TS_ASSERT(view(writable(builder), "q")->isParametrized());
  }

  void testConstructorThrowsWithoutBeamline() {
    TS_ASSERT_THROWS(ComponentView(std::shared_ptr<BeamlineRef const>(), 0), const std::invalid_argument &);
    TS_ASSERT_THROWS(ComponentView(std::make_shared<BeamlineRef>(), 0), const std::invalid_argument &);
  }

  void testNameLocationOrientationParentValueConstructor() {
    BeamlineBuilder builder;
    auto const parent =
        builder.addAssembly(builder.addAssembly(BeamlineBuilder::noParent, "Instrument"), "Parent", V3D(1, 1, 1));
    builder.addComponent(parent, "Child", V3D(5, 6, 7), Quat(1, 1, 1, 1));
    auto const pq = view(writable(builder), "Child");

    TS_ASSERT_EQUALS(pq->getName(), "Child");
    // check the parent
    TS_ASSERT(pq->getParent());
    TS_ASSERT_EQUALS(pq->getParent()->getName(), "Parent");

    TS_ASSERT_EQUALS(pq->getRelativePos(), V3D(5, 6, 7));
    TS_ASSERT_EQUALS(pq->getPos(), V3D(6, 7, 8));
    TS_ASSERT_EQUALS(pq->getRelativeRot(), Quat(1, 1, 1, 1));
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

  /// A writable beamline of Instrument -> Parent -> Child1 -> Child2. The parameters are written by component index:
  /// on Parent the four base parameters, and on each child one string parameter of its own.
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

  /// A beamline of what the builder describes, which is not writable, as a base instrument's is
  static std::shared_ptr<BeamlineRef> base(BeamlineBuilder const &builder) {
    return std::make_shared<BeamlineRef>(builder.build());
  }

  /// A writable beamline of what the builder describes, as a workspace has
  static std::shared_ptr<BeamlineRef> writable(BeamlineBuilder const &builder) {
    auto beamline = base(builder);
    beamline->writable = true;
    return beamline;
  }

  /// A view of the named component
  static std::shared_ptr<ComponentView> view(std::shared_ptr<BeamlineRef> const &beamline, std::string const &name) {
    return std::make_shared<ComponentView>(beamline, beamline->componentInfo->indexOfAny(name));
  }

  std::string const m_strName{"StringParam"};
  std::string const m_strValue{"test-string"};
  std::string const m_dblName{"DblParam"};
  double const m_dblValue{10.0};
  std::string const m_posName{"PosParam"};
  V3D const m_posValue{1, 1, 1};
  std::string const m_quatName{"QuatParam"};
  Quat const m_quatValue{2, 3, 4, 5};
};
