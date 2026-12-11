// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidBeamline/ComponentInfo.h"
#include "MantidBeamline/DetectorInfo.h"
#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/FitParameter.h"
#include "MantidGeometry/Instrument/InstrumentMetadata.h"
#include "MantidGeometry/Instrument/Parameter.h"
#include "MantidGeometry/Instrument/ParameterFactory.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidKernel/V3D.h"
#include <cxxtest/TestSuite.h>

#include <functional>
#include <memory>

using Mantid::Geometry::IComponent;
using Mantid::Geometry::IComponent_sptr;
using Mantid::Geometry::Instrument;
using Mantid::Geometry::Instrument_sptr;
using Mantid::Geometry::Parameter_sptr;
using Mantid::Geometry::ParameterMap;
using Mantid::Geometry::ParameterMap_sptr;

class ParameterMapTest : public CxxTest::TestSuite {
public:
  static ParameterMapTest *createSuite() { return new ParameterMapTest(); }
  static void destroySuite(ParameterMapTest *suite) { delete suite; }

  ParameterMapTest() { m_testInstrument = ComponentCreationHelper::createTestInstrumentCylindrical(1); }

  void testConstructor_Does_Not_Throw() { TS_ASSERT_THROWS_NOTHING(ParameterMap()); }

  void testParameter_Name_Functions() {
    // This should be the only test to explicitly use the string values
    // Other tests can use the functions tested here.
    TS_ASSERT_EQUALS(ParameterMap::pDouble(), "double");
    TS_ASSERT_EQUALS(ParameterMap::pInt(), "int");
    TS_ASSERT_EQUALS(ParameterMap::pBool(), "bool");
    TS_ASSERT_EQUALS(ParameterMap::pString(), "string");
    TS_ASSERT_EQUALS(ParameterMap::pV3D(), "V3D");
    TS_ASSERT_EQUALS(ParameterMap::pQuat(), "Quat");

    TS_ASSERT_EQUALS(ParameterMap::pos(), "pos");
    TS_ASSERT_EQUALS(ParameterMap::posx(), "x");
    TS_ASSERT_EQUALS(ParameterMap::posy(), "y");
    TS_ASSERT_EQUALS(ParameterMap::posz(), "z");

    TS_ASSERT_EQUALS(ParameterMap::rot(), "rot");
    TS_ASSERT_EQUALS(ParameterMap::rotx(), "rotx");
    TS_ASSERT_EQUALS(ParameterMap::roty(), "roty");
    TS_ASSERT_EQUALS(ParameterMap::rotz(), "rotz");
  }

  void test_Equality_Operator() {
    const std::string name("TestName");
    const double value(5.1);

    auto pmapA = attachedMap();
    auto pmapB = attachedMap();
    auto pmapG = attachedMap();
    // Empty
    TS_ASSERT(*pmapA == *pmapB);

    pmapA->addDouble(m_testInstrument.get(), name, value);
    // Map equals itself
    TS_ASSERT(*pmapA == *pmapA);
    // Differs from other
    TS_ASSERT(*pmapA != *pmapB);
    TS_ASSERT(*pmapA != *pmapG);

    auto par = pmapA->getRecursive(m_testInstrument.get(), name);
    pmapG->add(m_testInstrument.get(), par);
    TS_ASSERT(*pmapA == *pmapG);

    // Same name/value/component
    pmapB->addDouble(m_testInstrument.get(), name, value);
    // Now equal
    TS_ASSERT(*pmapA == *pmapB);
    TS_ASSERT(*pmapA == *pmapG);

    //---  C
    auto pmapC = attachedMap();
    auto pmapC1 = attachedMap();
    // Same name/value different component
    IComponent_sptr comp = m_testInstrument->getChild(0);
    pmapC->addDouble(comp.get(), name, value);
    auto par1 = pmapC->getRecursive(comp.get(), name);
    pmapC1->add(comp.get(), par1);
    // Differs from other
    TS_ASSERT(*pmapA != *pmapC);
    // Equal
    TS_ASSERT(*pmapC == *pmapC1);

    //---  D
    // Same name/component different value
    auto pmapD = attachedMap();
    pmapD->addDouble(m_testInstrument.get(), name, value + 1.0);
    // Differs from other
    TS_ASSERT(*pmapA != *pmapD);
    // Adding the same replaces the same par
    pmapD->add(m_testInstrument.get(), par1);
    // Equal
    TS_ASSERT(*pmapA == *pmapD);

    //---  E
    // Same value/component different name
    auto pmapE = attachedMap();
    pmapE->addDouble(m_testInstrument.get(), name + "_differ", value);
    // Differs from other
    TS_ASSERT(*pmapA != *pmapE);

    //---  F
    // Different type
    auto pmapF = attachedMap();
    pmapF->addInt(m_testInstrument.get(), name, 5);
    // Differs from other
    TS_ASSERT(*pmapA != *pmapF);
    // Adding the same replaces the same par regardless of type
    pmapF->add(m_testInstrument.get(), par1);
    // Equal
    TS_ASSERT(*pmapA == *pmapF);
  }

  void test_Diff_Method() {
    const std::string name("TestName");
    const double value(5.1);

    auto pmapA = attachedMap();
    auto pmapB = attachedMap();
    // Empty
    TS_ASSERT_EQUALS(pmapA->diff(*pmapB), "");
    TS_ASSERT_EQUALS(pmapA->diff(*pmapA), "");

    pmapA->addDouble(m_testInstrument.get(), name, value);
    TS_ASSERT_DIFFERS(pmapA->diff(*pmapB), "");

    pmapB->addDouble(m_testInstrument.get(), name, value);
    TS_ASSERT_EQUALS(pmapA->diff(*pmapB), "");

    pmapA->addDouble(m_testInstrument.get(), name, value);
    pmapB->addDouble(m_testInstrument.get(), name, 5.2);
    pmapA->addDouble(m_testInstrument.get(), name + "2", value);
    pmapB->addDouble(m_testInstrument.get(), name + "2", 5.3);
    TS_ASSERT_DIFFERS(pmapA->diff(*pmapB), "");
    TS_ASSERT_DIFFERS(pmapA->diff(*pmapB), "");
  }

  void testClone() {
    const double value(5.1);

    auto pmapA = attachedMap();

    auto pmapB = attachedMap();

    pmapA->addDouble(m_testInstrument.get(), "testDouble", value);
    pmapA->addV3D(m_testInstrument.get(), "testV3D", Mantid::Kernel::V3D(1, 2, 3));

    auto parD = pmapA->getRecursive(m_testInstrument.get(), "testDouble");
    auto parV3 = pmapA->getRecursive(m_testInstrument.get(), "testV3D");

    Mantid::Geometry::Parameter *pParD = parD->clone();
    Mantid::Geometry::Parameter *pParV = parV3->clone();

    TS_ASSERT_EQUALS(pParD->asString(), parD->asString())
    TS_ASSERT_EQUALS(pParV->asString(), parV3->asString())

    pmapB->add(m_testInstrument.get(), Parameter_sptr(pParD));
    pmapB->add(m_testInstrument.get(), Parameter_sptr(pParV));

    TS_ASSERT(*pmapA == *pmapB);
  }

  void testHelpString() {
    auto pmapA = attachedMap();
    std::string descr("Test description");
    pmapA->addDouble(m_testInstrument.get(), "testDouble", 4.2, &descr);
    auto parD = pmapA->getRecursive(m_testInstrument.get(), "testDouble");
    TS_ASSERT_EQUALS(parD->getDescription(), descr);
    TS_ASSERT_EQUALS(parD->getShortDescription(), "Test description");

    parD->setDescription("Short description. LongDescription.");
    TS_ASSERT_EQUALS(parD->getDescription(), "Short description. LongDescription.");
    TS_ASSERT_EQUALS(parD->getShortDescription(), "Short description.");

    descr = pmapA->getDescription("basic", "testDouble");
    TS_ASSERT_EQUALS(descr, "Short description. LongDescription.");
    descr = pmapA->getShortDescription("basic", "testDouble");
    TS_ASSERT_EQUALS(descr, "Short description.");
  }

  void test_add_string_with_spaces() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    auto const comp = m_testInstrument.get();
    pmap.add("string", comp, "name", std::string("A B C"));
    auto value = pmap.get(comp, "name");
    TS_ASSERT_EQUALS(value->value<std::string>(), "A B C");
  }

  void testAdding_A_Parameter_That_Is_Not_Present_Puts_The_Parameter_In() {
    // Add a parameter for the first component of the instrument
    IComponent_sptr comp = m_testInstrument->getChild(0);
    const std::string name("TestName");
    const double value(5.1);
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    TS_ASSERT_EQUALS(pmap.size(), 0);
    TSM_ASSERT("Newly created parameter map should be empty", pmap.empty())
    pmap.addDouble(comp.get(), name, value);
    TS_ASSERT_EQUALS(pmap.size(), 1);
    TSM_ASSERT("Populated parameter map should not be empty", !pmap.empty())
    // Check that the correct one went in
    Parameter_sptr fetchedValue = pmap.get(comp.get(), name);
    TS_ASSERT(fetchedValue);
    TS_ASSERT_DELTA(value, fetchedValue->value<double>(), DBL_EPSILON);
  }

  void testAdding_A_Parameter_Of_Same_Name_Overwrites_The_First() {
    // Add a parameter for the first component of the instrument
    IComponent_sptr comp = m_testInstrument->getChild(0);
    const std::string name("TestName");
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addDouble(comp.get(), name, 5.1);
    TS_ASSERT_EQUALS(pmap.size(), 1);
    const double finalValue(10.1);
    pmap.addDouble(comp.get(), name, finalValue);
    // Should have overwritten
    TS_ASSERT_EQUALS(pmap.size(), 1);
    Parameter_sptr stored = pmap.get(comp.get(), name);
    TS_ASSERT(stored);
    TS_ASSERT_DELTA(finalValue, stored->value<double>(), DBL_EPSILON);
  }

  void test_Replacing_Existing_Parameter_On_A_Copy_Does_Not_Update_Original_Value_Using_Generic_Add() {
    using namespace Mantid::Kernel;

    // -- General templated function --
    doCopyAndUpdateTestUsingGenericAdd<double>("double", 5.0, 3.5); // no need to check other types
  }

  void test_Replacing_Existing_Parameter_On_A_Copy_Does_Not_Update_Original_Value_Using_AddHelpers() {
    using namespace Mantid::Kernel;
    // -- Specialized Helper Functions --

    // double
    std::function<void(ParameterMap *, const IComponent *, const std::string &, double, const std::string *const,
                       const std::string &)>
        faddDouble;
    faddDouble = (void (ParameterMap::*)(const IComponent *, const std::string &, double, const std::string *const,
                                         const std::string &))&ParameterMap::addDouble;
    doCopyAndUpdateTestUsingAddHelpers(faddDouble, "name", 5.0, 4.0);

    // int
    std::function<void(ParameterMap *, const IComponent *, const std::string &, int, const std::string *const,
                       const std::string &)>
        faddInt;
    faddInt = (void (ParameterMap::*)(const IComponent *, const std::string &, int, const std::string *const,
                                      const std::string &))&ParameterMap::addInt;
    doCopyAndUpdateTestUsingAddHelpers(faddInt, "name", 3, 5);

    // bool
    std::function<void(ParameterMap *, const IComponent *, const std::string &, bool, const std::string *const,
                       const std::string &)>
        faddBool;
    faddBool = (void (ParameterMap::*)(const IComponent *, const std::string &, bool, const std::string *const,
                                       const std::string &))&ParameterMap::addBool;
    doCopyAndUpdateTestUsingAddHelpers(faddBool, "name", true, false);

    // string
    std::function<void(ParameterMap *, const IComponent *, const std::string &, const std::string &,
                       const std::string *const, const std::string &)>
        faddStr;
    faddStr = (void (ParameterMap::*)(const IComponent *, const std::string &, const std::string &,
                                      const std::string *const, const std::string &))&ParameterMap::addString;
    doCopyAndUpdateTestUsingAddHelpers(faddStr, "name", std::string("first"), std::string("second"));

    // V3D
    std::function<void(ParameterMap *, const IComponent *, const std::string &, const V3D &, const std::string *const)>
        faddV3D;
    faddV3D = (void (ParameterMap::*)(const IComponent *, const std::string &, const V3D &,
                                      const std::string *const))&ParameterMap::addV3D;
    doCopyAndUpdateTestUsingAddHelpersPositions(faddV3D, "V3D", V3D(1, 2, 3), V3D(4, 5, 6));

    // Quat
    std::function<void(ParameterMap *, const IComponent *, const std::string &, const Quat &, const std::string *const)>
        faddQuat;
    faddQuat = (void (ParameterMap::*)(const IComponent *, const std::string &, const Quat &,
                                       const std::string *const))&ParameterMap::addQuat;
    doCopyAndUpdateTestUsingAddHelpersPositions(faddQuat, "Quat", Quat(), Quat(45.0, V3D(0, 0, 1)));
  }

  void test_Replacing_Existing_Parameter_On_A_Copy_Does_Not_Update_Original_Value_Using_AddHelpers_As_Strings() {
    // -- Specialized Helper Functions --

    using AddFuncHelper = std::function<void(ParameterMap *, const IComponent *, const std::string &,
                                             const std::string &, const std::string *const, const std::string &)>;

    // double
    AddFuncHelper faddDouble;
    faddDouble = (void (ParameterMap::*)(const IComponent *, const std::string &, const std::string &,
                                         const std::string *const, const std::string &))&ParameterMap::addDouble;
    doCopyAndUpdateTestUsingAddHelpersAsStrings<AddFuncHelper, double>(faddDouble, "name", 5.0, 4.0);

    // int
    AddFuncHelper faddInt;
    faddInt = (void (ParameterMap::*)(const IComponent *, const std::string &, const std::string &,
                                      const std::string *const, const std::string &))&ParameterMap::addInt;
    doCopyAndUpdateTestUsingAddHelpersAsStrings<AddFuncHelper, int>(faddInt, "name", 3, 5);

    // bool
    AddFuncHelper faddBool;
    faddBool = (void (ParameterMap::*)(const IComponent *, const std::string &, const std::string &,
                                       const std::string *const, const std::string &))&ParameterMap::addBool;
    doCopyAndUpdateTestUsingAddHelpersAsStrings<AddFuncHelper, bool>(faddBool, "name", true, false);
  }

  void test_Replacing_Existing_Parameter_On_A_Copy_Does_Not_Update_Original_Value_Using_AddPosition_Helper() {
    using namespace Mantid::Kernel;

    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    V3D origValue(1, 2, 3);
    pmap.addV3D(m_testInstrument.get(), ParameterMap::pos(), origValue);

    ParameterMap copy(pmap); // invoke copy constructor

    TS_ASSERT_EQUALS(1, copy.size());
    auto parameter = copy.get(m_testInstrument.get(), ParameterMap::pos());
    TS_ASSERT_EQUALS(origValue, parameter->value<V3D>());
    // change the value on the copy and it should NOT update on the original
    copy.addPositionCoordinate(m_testInstrument.get(), ParameterMap::posy(), 5.0);

    V3D newValue(1, 5, 3);
    auto copyParameter = copy.get(m_testInstrument.get(), ParameterMap::pos());
    TS_ASSERT_EQUALS(newValue, copyParameter->value<V3D>());
    auto origParameter = pmap.get(m_testInstrument.get(), ParameterMap::pos());
    TS_ASSERT_EQUALS(origValue, origParameter->value<V3D>());
  }

  void test_Replacing_Existing_Parameter_On_A_Copy_Does_Not_Update_Original_Value_Using_AddRotation_Helper() {
    using namespace Mantid::Kernel;

    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    Quat origValue(45.0, V3D(0, 0, 1));
    pmap.addQuat(m_testInstrument.get(), ParameterMap::rot(), origValue);

    ParameterMap copy(pmap); // invoke copy constructor

    TS_ASSERT_EQUALS(1, copy.size());
    auto parameter = copy.get(m_testInstrument.get(), ParameterMap::rot());
    TS_ASSERT_EQUALS(origValue, parameter->value<Quat>());
    // change the value on the copy and it should NOT update on the original
    copy.addRotationParam(m_testInstrument.get(), ParameterMap::roty(), 30.0);

    Quat newValue = origValue;
    newValue.setAngleAxis(30.0, V3D(0, 1, 0));

    auto copyParameter = copy.get(m_testInstrument.get(), ParameterMap::rot());
    TS_ASSERT_EQUALS(newValue, copyParameter->value<Quat>());
    auto origParameter = pmap.get(m_testInstrument.get(), ParameterMap::rot());
    TS_ASSERT_EQUALS(origValue, origParameter->value<Quat>());
  }

  void testMap_Contains_Newly_Added_Value_For_Correct_Component() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    const std::string name("NewValue");
    pmap.addInt(m_testInstrument.get(), name, 1);
    TS_ASSERT_EQUALS(pmap.contains(m_testInstrument.get(), name), true);
    IComponent_sptr parametrized = m_testInstrument->getChild(0);
    TS_ASSERT_EQUALS(pmap.contains(parametrized.get(), name), false);
  }

  void testMap_Contains_Newly_Added_Value_For_Correct_Component_Of_Correct_Type() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    const std::string name("MyValue");
    const std::string type(ParameterMap::pInt());
    const int value(1);
    pmap.add<int>(type, m_testInstrument.get(), name, value);
    TS_ASSERT_EQUALS(pmap.contains(m_testInstrument.get(), name, ParameterMap::pInt()), true);
    TS_ASSERT_EQUALS(pmap.contains(m_testInstrument.get(), name, ParameterMap::pDouble()), false);
  }

  void testMap_Contains_Parameter() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    const std::string name("NewValue");
    pmap.addInt(m_testInstrument.get(), name, 1);
    auto param = pmap.get(m_testInstrument.get(), name);

    TS_ASSERT(pmap.contains(m_testInstrument.get(), *param));
    auto empty = Mantid::Geometry::ParameterFactory::create("int", "testparam");
    TS_ASSERT(!pmap.contains(m_testInstrument.get(), *empty));
  }

  void testParameter_Name_Matching_Is_Case_Insensitive() {
    IComponent_sptr parametrized = m_testInstrument->getChild(0);
    const std::string camelCase("TestCase");
    const double value(10.01);
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addDouble(parametrized.get(), camelCase, value);
    Parameter_sptr fetched = pmap.get(parametrized.get(), "TESTCASE");
    TSM_ASSERT("The parameter should be found by a case insensitive search", fetched);
  }

  void testRecursive_Parameter_Search_Moves_Up_The_Instrument_Tree() {
    // Attach 2 parameters to the instrument
    const std::string topLevel1("top1"), topLevel2("top2");
    const int value1(2), value2(3);
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addInt(m_testInstrument.get(), topLevel1, value1);
    pmap.addInt(m_testInstrument.get(), topLevel2, value2);
    // Ask for the parameter on a child
    IComponent_sptr comp = m_testInstrument->getChild(0);
    // Non-recursive should not find the parameter
    Parameter_sptr fetched = pmap.get(comp.get(), topLevel1);
    TS_ASSERT_EQUALS(fetched, Parameter_sptr());

    fetched = pmap.getRecursive(comp.get(), topLevel1);
    TS_ASSERT(fetched);
    TS_ASSERT_EQUALS(fetched->value<int>(), value1);

    // Check that the correct parameter name is found even after a first call
    // that
    // would be cache the previous one
    fetched = pmap.getRecursive(comp.get(), topLevel2);
    TS_ASSERT(fetched);
    TS_ASSERT_EQUALS(fetched->value<int>(), value2);
  }

  void testClearByName_Only_Removes_Named_Parameter() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addDouble(m_testInstrument.get(), "first", 5.4);
    pmap.addDouble(m_testInstrument.get(), "second", 10.3);
    TS_ASSERT_EQUALS(pmap.size(), 2);
    pmap.clearParametersByName("first");
    TS_ASSERT_EQUALS(pmap.size(), 1);
    // Has the correct one gone?
    Parameter_sptr stored = pmap.get(m_testInstrument.get(), "second");
    TSM_ASSERT("Parameter called second should still exist", stored);
    stored = pmap.get(m_testInstrument.get(), "first");
    TSM_ASSERT_EQUALS("Parameter called first should not exist", stored, Parameter_sptr());
  }

  void testClearByName_Only_Removes_Named_Parameter_for_Cmpt() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addDouble(m_testInstrument.get(), "first", 5.4);
    pmap.addDouble(m_testInstrument.get(), "second", 10.3);
    IComponent_sptr comp = m_testInstrument->getChild(0);
    pmap.addDouble(comp.get(), "first", 5.4);
    TS_ASSERT_EQUALS(pmap.size(), 3);
    pmap.clearParametersByName("first", m_testInstrument.get());
    TS_ASSERT_EQUALS(pmap.size(), 2);
    // Has the correct one gone?
    Parameter_sptr stored = pmap.get(m_testInstrument.get(), "second");
    TSM_ASSERT("Parameter called second should still exist", stored);
    stored = pmap.get(comp.get(), "first");
    TSM_ASSERT("Parameter called first for child should still exist", stored);
    stored = pmap.get(m_testInstrument.get(), "first");
    TSM_ASSERT_EQUALS("Parameter called first for inst should not exist", stored, Parameter_sptr());
  }

  void testClear_Results_In_Empty_Map() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addInt(m_testInstrument.get(), "P1", 1);
    pmap.addInt(m_testInstrument.get(), "P2", 2);
    TS_ASSERT_EQUALS(pmap.size(), 2);
    pmap.clear();
    TS_ASSERT_EQUALS(pmap.size(), 0);
    TSM_ASSERT("Cleared parameter map should be empty", pmap.empty())
  }

  void testClear_Keeps_Index_Domain_Shared_With_ComponentInfo() {
    ParameterMap pmap;
    const auto comp = m_testInstrument->getChild(0);
    auto [componentInfo, detectorInfo] = ComponentCreationHelper::makeWrappers(*m_testInstrument, &pmap);
    const auto index = comp->index();
    componentInfo->addInt(index, "P1", 1);
    pmap.clear();
    TS_ASSERT(pmap.empty());

    // A write by component index after clearing must still be visible through the component
    componentInfo->addInt(index, "P2", 2);
    const auto parameter = pmap.get(comp.get(), "P2");
    TS_ASSERT(parameter);
    if (parameter)
      TS_ASSERT_EQUALS(parameter->value<int>(), 2);
  }

  void test_attached_map_writes_by_component_at_its_component_index() {
    ParameterMap pmap;
    auto [componentInfo, detectorInfo] = ComponentCreationHelper::makeWrappers(*m_testInstrument, &pmap);
    const auto comp = m_testInstrument->getChild(0);
    pmap.addInt(comp.get(), "P", 3);

    TS_ASSERT_EQUALS(componentInfo->getIntParameter(comp->index(), "P", false), std::vector<int>{3});
  }

  void test_attached_map_rejects_components_of_another_instrument() {
    // Another instrument built the same way, such as the physical instrument, has a beamline of its own
    ParameterMap pmap;
    auto [componentInfo, detectorInfo] = ComponentCreationHelper::makeWrappers(*m_testInstrument, &pmap);
    auto const other = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto comp = m_testInstrument->getChild(0);
    const auto copyComp = other->getChild(0);
    pmap.addInt(comp.get(), "P", 1);

    TS_ASSERT_THROWS(pmap.addInt(copyComp.get(), "P", 2), const std::invalid_argument &);
    TS_ASSERT(!pmap.get(copyComp.get(), "P"));
    TS_ASSERT_EQUALS(pmap.get(comp.get(), "P")->value<int>(), 1);
  }

  void test_physical_instrument_metadata_carries_no_parameters_of_the_neutronic_instrument() {
    auto const neutronic = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    // The same instrument, with a copy of itself as its physical instrument
    auto physical = neutronic->makeBaseBeamline();
    auto beamline = *neutronic->beamline();
    beamline.metadata = std::make_shared<Mantid::Geometry::InstrumentMetadata>(
        Mantid::Types::Core::DateAndTime(), Mantid::Types::Core::DateAndTime(), "", "", "3D", "Z+",
        std::shared_ptr<const Mantid::Geometry::ComponentInfo>(std::move(physical.first)),
        std::shared_ptr<const Mantid::Geometry::DetectorInfo>(std::move(physical.second)));
    Instrument_sptr const instrument = Instrument::fromBeamline(beamline);
    ParameterMap pmap;
    pmap.setInstrument(instrument.get());
    auto &componentInfo = pmap.mutableComponentInfo();
    componentInfo.addDouble(componentInfo.root(), "P", 1.5);
    componentInfo.addInt(instrument->getChild(0)->index(), "Q", 2);

    const auto &metadata = pmap.instrumentMetadata();
    TS_ASSERT(metadata.hasPhysicalInstrument());
    const auto &physicalComponentInfo = metadata.physicalComponentInfo();
    for (size_t index = 0; index < physicalComponentInfo.size(); ++index) {
      TS_ASSERT(physicalComponentInfo.parameters(index).empty());
    }
    TS_ASSERT_EQUALS(componentInfo.getNumberParameter(componentInfo.root(), "P", false), std::vector<double>{1.5});
  }

  void test_entries_of_an_attached_map_give_component_indices() {
    ParameterMap pmap;
    auto [componentInfo, detectorInfo] = ComponentCreationHelper::makeWrappers(*m_testInstrument, &pmap);
    const auto comp = m_testInstrument->getChild(0);
    pmap.addInt(comp.get(), "P", 3);

    const auto entries = pmap.entries();
    TS_ASSERT_EQUALS(entries.size(), 1);
    TS_ASSERT_EQUALS(entries[0].first, comp->index());
    TS_ASSERT_EQUALS(entries[0].second->value<int>(), 3);
  }

  void test_writing_to_a_detached_map_throws() {
    ParameterMap pmap;
    TS_ASSERT_THROWS(pmap.addInt(m_testInstrument->getChild(0).get(), "P", 3), const std::logic_error &);
    size_t const index = 0;
    std::string const name("P"), value("3");
    TS_ASSERT_THROWS(pmap.add(ParameterMap::pInt(), index, name, value), const std::logic_error &);
    TS_ASSERT_THROWS(pmap.addFittingParameter(index, name, "Gaussian", value), const std::logic_error &);
    TS_ASSERT(pmap.empty());
  }

  void test_entries_of_a_detached_map_are_empty() {
    ParameterMap const pmap;
    TS_ASSERT(pmap.entries().empty());
  }

  void test_map_attached_from_cached_beamline_shares_its_index_domain() {
    auto instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    ParameterMap pmap;
    // An empty map takes a copy of the cached beamline rather than walking the tree
    auto [componentInfo, detectorInfo] = instrument->makeBeamline(pmap);
    const auto comp = instrument->getChild(0);
    pmap.addInt(comp.get(), "P", 4);

    TS_ASSERT_EQUALS(componentInfo->getIntParameter(comp->index(), "P", false), std::vector<int>{4});
  }

  void test_asString_names_components_of_an_attached_map() {
    auto const pmap = attachedMap();
    const auto comp = m_testInstrument->getChild(0);
    pmap->addInt(comp.get(), "P", 5);

    TS_ASSERT_EQUALS(pmap->asString(), comp->getFullName() + ";int;P;5;visible:true|");
  }

  void test_lookup_via_type_returns_null_if_fails() {
    // Add a parameter for the first component of the instrument
    IComponent_sptr comp = m_testInstrument->getChild(0);
    // Create the parameter map with a single boolean type.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    TS_ASSERT_EQUALS(pmap.size(), 0);
    pmap.addBool(comp.get(), "A", true);
    TS_ASSERT_EQUALS(pmap.size(), 1);
    // Try to find double type parameters, of which there should be none.
    Parameter_sptr fetchedValue = pmap.getByType(comp.get(), ParameterMap::pDouble());
    TSM_ASSERT("Should not be able to find a double type parameter", fetchedValue == nullptr);
  }

  void test_lookup_via_type() {
    // Add a parameter for the first component of the instrument
    IComponent_sptr comp = m_testInstrument->getChild(0);
    // Create the parameter map and add some new parameters.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    TS_ASSERT_EQUALS(pmap.size(), 0);
    pmap.addDouble(comp.get(), "A", 1.2);
    pmap.addBool(comp.get(), "B", true);
    TS_ASSERT_EQUALS(pmap.size(), 2);

    // Test the ability to correctly fetch the double argument by type.
    Parameter_sptr fetchedValue1 = pmap.getByType(comp.get(), ParameterMap::pDouble());
    TS_ASSERT(fetchedValue1);
    TS_ASSERT_EQUALS("A", fetchedValue1->name());
    TS_ASSERT_DELTA(1.2, fetchedValue1->value<double>(), DBL_EPSILON);

    // Test the ability to correctly fetch the bool argument by type.
    Parameter_sptr fetchedValue2 = pmap.getByType(comp.get(), ParameterMap::pBool());
    TS_ASSERT(fetchedValue2);
    TS_ASSERT_EQUALS("B", fetchedValue2->name());
    TS_ASSERT_EQUALS(true, fetchedValue2->value<bool>());
  }

  void test_lookup_recursive_by_type_finds_on_current() {
    IComponent_sptr component = m_testInstrument;

    // Add something to the parent component ONLY.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addBool(component.get(), "A", true);

    // Find it via the component
    Parameter_sptr fetchedValue = pmap.getRecursiveByType(component.get(), ParameterMap::pBool());
    TS_ASSERT(fetchedValue != nullptr);
    TS_ASSERT_EQUALS("A", fetchedValue->name());
    TS_ASSERT_EQUALS(ParameterMap::pBool(), fetchedValue->type());
    TS_ASSERT_EQUALS(true, fetchedValue->value<bool>());
  }

  void test_lookup_recursive_by_type_finds_on_parent_if_not_on_current() {
    IComponent_sptr childComponent = m_testInstrument->getChild(0);
    IComponent_sptr parentComponent = m_testInstrument;

    // Add something to the parent component ONLY.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addBool(parentComponent.get(), "A", true);

    // Find it via the child
    Parameter_sptr fetchedValue = pmap.getRecursiveByType(childComponent.get(), ParameterMap::pBool());
    TS_ASSERT(fetchedValue != nullptr);
    TS_ASSERT_EQUALS("A", fetchedValue->name());
    TS_ASSERT_EQUALS(ParameterMap::pBool(), fetchedValue->type());
    TS_ASSERT_EQUALS(true, fetchedValue->value<bool>());
  }

  void test_lookup_recursive_by_type_finds_on_current_in_preference_to_parent() {
    IComponent_sptr childComponent = m_testInstrument->getChild(0);
    IComponent_sptr parentComponent = m_testInstrument;

    // Add something to the child component.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    pmap.addBool(childComponent.get(), "A", false);

    // Add something with the SAME TYPE TO THE PARENT TOO.
    pmap.addBool(parentComponent.get(), "B", true);

    // Find it via the child
    Parameter_sptr fetchedValue = pmap.getRecursiveByType(childComponent.get(), ParameterMap::pBool());
    TS_ASSERT(fetchedValue != nullptr);
    TSM_ASSERT_EQUALS("Has not searched through parameters with the correct priority", "A", fetchedValue->name());
    TSM_ASSERT_EQUALS("Has not searched through parameters with the correct priority", ParameterMap::pBool(),
                      fetchedValue->type());
    TSM_ASSERT_EQUALS("Has not searched through parameters with the correct priority", false,
                      fetchedValue->value<bool>());
  }

  void test_add_not_visible_parameter() {
    // Add a parameter for the first component of the instrument with visible attribute
    IComponent_sptr comp = m_testInstrument->getChild(0);
    // Create the parameter map with a single boolean type.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    TS_ASSERT_EQUALS(pmap.size(), 0);
    std::string descr("Test description");
    pmap.addDouble(comp.get(), "A", 2.71, &descr, "false");
    TS_ASSERT_EQUALS(pmap.size(), 1);
    Parameter_sptr fetchedValue = pmap.getByType(comp.get(), ParameterMap::pDouble());
    TS_ASSERT_EQUALS(fetchedValue->value<double>(), 2.71);
    TS_ASSERT_EQUALS(fetchedValue->visible(), false);
  }

  void test_copy_from_old_pmap_to_new_pmap_with_new_component() {

    IComponent_sptr oldComp = m_testInstrument->getChild(0);
    IComponent_sptr newComp = m_testInstrument->getChild(1);

    auto const oldPMapHolder = attachedMap();
    auto &oldPMap = *oldPMapHolder;
    oldPMap.addBool(oldComp.get(), "A", false);
    oldPMap.addDouble(oldComp.get(), "B", 1.2);

    auto const newPMapHolder = attachedMap();
    auto &newPMap = *newPMapHolder;

    TS_ASSERT_DIFFERS(oldPMap, newPMap);

    newPMap.copyFromParameterMap(oldComp.get(), newComp.get(), &oldPMap);

    TS_ASSERT_EQUALS(newPMap.contains(newComp.get(), "A", ParameterMap::pBool()), true);
    TS_ASSERT_EQUALS(newPMap.contains(newComp.get(), "B", ParameterMap::pDouble()), true);

    Parameter_sptr a = newPMap.get(newComp.get(), "A");
    TS_ASSERT_EQUALS(a->value<bool>(), false);

    // change value on new and ensure it is not changed on the old
    newPMap.addBool(oldComp.get(), "A", true);
    a = newPMap.get(oldComp.get(), "A");
    TS_ASSERT_EQUALS(a->value<bool>(), true);
    auto oldA = oldPMap.get(oldComp.get(), "A");
    TS_ASSERT_EQUALS(oldA->value<bool>(), false);
  }

  void test_asString_for_doubles() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    auto comp = m_testInstrument.get();
    pmap.addDouble(comp, "d", 0.123456789012345);
    pmap.addV3D(comp, "v", Mantid::Kernel::V3D(0.123456789012345, 0.123456789012345, 0.123456789012345));
    TS_ASSERT_EQUALS(pmap.get(comp, "d")->asString(), "0.123456789012345");
    TS_ASSERT_EQUALS(pmap.get(comp, "v")->asString(), "[0.123456789012345,0.123456789012345,0.123456789012345]");
  }

  void test_addFittingParameter_keeps_entries_for_different_functions() {
    // Two functions on the same component declare a parameter with the same short name
    // (e.g. Bk2BkExpConvPV:Gamma and IkedaCarpenterPV:Gamma). addFittingParameter must
    // dedupe by (name, function), so both entries should coexist.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    IComponent_sptr comp = m_testInstrument->getChild(0);
    pmap.addFittingParameter(comp.get(), "Gamma", "Bk2BkExpConvPV", "1.5 , Bk2BkExpConvPV , Gamma");
    pmap.addFittingParameter(comp.get(), "Gamma", "IkedaCarpenterPV", "2.5 , IkedaCarpenterPV , Gamma");

    TS_ASSERT_EQUALS(pmap.size(), 2);

    auto bk2bk = pmap.getRecursiveFittingParameter(comp.get(), "Gamma", "Bk2BkExpConvPV");
    TS_ASSERT(bk2bk);
    TS_ASSERT_EQUALS(bk2bk->value<Mantid::Geometry::FitParameter>().getFunction(), "Bk2BkExpConvPV");
    TS_ASSERT_DELTA(bk2bk->value<Mantid::Geometry::FitParameter>().getValue(), 1.5, 1e-12);

    auto ikedaPV = pmap.getRecursiveFittingParameter(comp.get(), "Gamma", "IkedaCarpenterPV");
    TS_ASSERT(ikedaPV);
    TS_ASSERT_EQUALS(ikedaPV->value<Mantid::Geometry::FitParameter>().getFunction(), "IkedaCarpenterPV");
    TS_ASSERT_DELTA(ikedaPV->value<Mantid::Geometry::FitParameter>().getValue(), 2.5, 1e-12);

    // Lookup for a function that was never registered yields nothing.
    TS_ASSERT(!pmap.getRecursiveFittingParameter(comp.get(), "Gamma", "IkedaCarpenterMD"));
  }

  void test_addFittingParameter_replaces_only_same_function_entry() {
    // A second add for the SAME (name, function) must replace, not duplicate.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    IComponent_sptr comp = m_testInstrument->getChild(0);
    pmap.addFittingParameter(comp.get(), "Gamma", "Bk2BkExpConvPV", "1.5 , Bk2BkExpConvPV , Gamma");
    pmap.addFittingParameter(comp.get(), "Gamma", "IkedaCarpenterPV", "2.5 , IkedaCarpenterPV , Gamma");

    pmap.addFittingParameter(comp.get(), "Gamma", "Bk2BkExpConvPV", "9.9 , Bk2BkExpConvPV , Gamma");

    // Still two entries — the IkedaCarpenterPV one is untouched, Bk2BkExpConvPV one is overwritten.
    TS_ASSERT_EQUALS(pmap.size(), 2);

    auto bk2bk = pmap.getRecursiveFittingParameter(comp.get(), "Gamma", "Bk2BkExpConvPV");
    TS_ASSERT(bk2bk);
    TS_ASSERT_DELTA(bk2bk->value<Mantid::Geometry::FitParameter>().getValue(), 9.9, 1e-12);

    auto ikedaPV = pmap.getRecursiveFittingParameter(comp.get(), "Gamma", "IkedaCarpenterPV");
    TS_ASSERT(ikedaPV);
    TS_ASSERT_DELTA(ikedaPV->value<Mantid::Geometry::FitParameter>().getValue(), 2.5, 1e-12);
  }

  void test_getRecursiveFittingParameter_walks_up_component_tree() {
    // Parameter declared on the parent should be visible from a child component.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    IComponent_sptr parent = m_testInstrument; // the instrument itself
    IComponent_sptr child = m_testInstrument->getChild(0);
    pmap.addFittingParameter(parent.get(), "Gamma", "IkedaCarpenterPV", "3.3 , IkedaCarpenterPV , Gamma");

    auto found = pmap.getRecursiveFittingParameter(child.get(), "Gamma", "IkedaCarpenterPV");
    TS_ASSERT(found);
    TS_ASSERT_DELTA(found->value<Mantid::Geometry::FitParameter>().getValue(), 3.3, 1e-12);
  }

  void test_getRecursive_still_finds_one_entry_after_addFittingParameter() {
    // Backwards-compat: callers that don't care which function the param belongs to should
    // still get a hit from the plain getRecursive("Gamma", "fitting") path.
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    IComponent_sptr comp = m_testInstrument->getChild(0);
    pmap.addFittingParameter(comp.get(), "Gamma", "Bk2BkExpConvPV", "1.5 , Bk2BkExpConvPV , Gamma");
    pmap.addFittingParameter(comp.get(), "Gamma", "IkedaCarpenterPV", "2.5 , IkedaCarpenterPV , Gamma");

    auto found = pmap.getRecursive(comp.get(), "Gamma", "fitting");
    TS_ASSERT(found);
    // Both entries have type "fitting" with name "Gamma", so getRecursive returns whichever the
    // multimap iterates first — we don't assert which, but we assert the FitParameter is valid.
    const auto &fp = found->value<Mantid::Geometry::FitParameter>();
    TS_ASSERT(fp.getFunction() == "Bk2BkExpConvPV" || fp.getFunction() == "IkedaCarpenterPV");
  }

private:
  /// A map attached to m_testInstrument, so that its components have names to compare by
  std::shared_ptr<ParameterMap> attachedMap() const {
    auto pmap = std::make_shared<ParameterMap>();
    pmap->setInstrument(m_testInstrument.get());
    return pmap;
  }

  template <typename ValueType>
  void doCopyAndUpdateTestUsingGenericAdd(const std::string &type, const ValueType &origValue,
                                          const ValueType &newValue) {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    const std::string name = "Parameter";
    pmap.add<ValueType>(type, m_testInstrument.get(), name, origValue, nullptr);

    ParameterMap copy(pmap); // invoke copy constructor

    TS_ASSERT_EQUALS(1, copy.size());
    auto parameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origValue, parameter->value<ValueType>());
    // change the value on the copy and it should NOT update on the original
    copy.add<ValueType>(type, m_testInstrument.get(), name, newValue);

    auto copyParameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(newValue, copyParameter->value<ValueType>());
    auto origParameter = pmap.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origValue, origParameter->value<ValueType>());
  }

  template <typename FuncType, typename ValueType>
  void doCopyAndUpdateTestUsingAddHelpers(const FuncType &addFunc, const std::string &name, const ValueType &origValue,
                                          const ValueType &newValue) {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    addFunc(&pmap, m_testInstrument.get(), name, origValue, NULL, "true");
    ParameterMap copy(pmap); // invoke copy constructor

    TS_ASSERT_EQUALS(1, copy.size());
    auto parameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origValue, parameter->value<ValueType>());
    // change the value on the copy and it should NOT update on the original
    addFunc(&copy, m_testInstrument.get(), name, newValue, NULL, "true");

    auto copyParameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(newValue, copyParameter->value<ValueType>());
    auto origParameter = pmap.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origValue, origParameter->value<ValueType>());
  }

  template <typename FuncType, typename ValueType>
  void doCopyAndUpdateTestUsingAddHelpersPositions(const FuncType &addFunc, const std::string &name,
                                                   const ValueType &origValue, const ValueType &newValue) {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    addFunc(&pmap, m_testInstrument.get(), name, origValue, NULL);
    ParameterMap copy(pmap); // invoke copy constructor

    TS_ASSERT_EQUALS(1, copy.size());
    auto parameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origValue, parameter->value<ValueType>());
    // change the value on the copy and it should NOT update on the original
    addFunc(&copy, m_testInstrument.get(), name, newValue, NULL);

    auto copyParameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(newValue, copyParameter->value<ValueType>());
    auto origParameter = pmap.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origValue, origParameter->value<ValueType>());
  }

  template <typename FuncType, typename ValueType>
  void doCopyAndUpdateTestUsingAddHelpersAsStrings(const FuncType &addFunc, const std::string &name,
                                                   const ValueType &origTypedValue, const ValueType &newTypedValue) {
    std::string origValue = boost::lexical_cast<std::string>(origTypedValue);
    std::string newValue = boost::lexical_cast<std::string>(newTypedValue);

    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    addFunc(&pmap, m_testInstrument.get(), name, origValue, NULL, "true");

    ParameterMap copy(pmap); // invoke copy constructor

    TS_ASSERT_EQUALS(1, copy.size());
    auto parameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origTypedValue, parameter->value<ValueType>());
    // change the value on the copy and it should NOT update on the original
    addFunc(&copy, m_testInstrument.get(), name, newValue, NULL, "true");

    auto copyParameter = copy.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(newTypedValue, copyParameter->value<ValueType>());
    auto origParameter = pmap.get(m_testInstrument.get(), name);
    TS_ASSERT_EQUALS(origTypedValue, origParameter->value<ValueType>());
  }

public:
  void test_getMemorySize_nonzero() {
    const ParameterMap empty;
    TS_ASSERT_LESS_THAN(static_cast<size_t>(0), empty.getMemorySize());
  }

  void test_getMemorySize_grows_with_parameters() {
    auto const pmapHolder = attachedMap();
    auto &pmap = *pmapHolder;
    const size_t before = pmap.getMemorySize();
    auto comp = m_testInstrument->getChild(0);
    pmap.addDouble(comp.get(), "testparam", 3.14);
    TS_ASSERT_LESS_THAN(before, pmap.getMemorySize());
  }

private:
  Instrument_sptr m_testInstrument;
};

//---------------------------------- Performance Tests
//----------------------------------------
class ParameterMapTestPerformance : public CxxTest::TestSuite {
public:
  static ParameterMapTestPerformance *createSuite() { return new ParameterMapTestPerformance(); }
  static void destroySuite(ParameterMapTestPerformance *suite) { delete suite; }

  ParameterMapTestPerformance() {
    using namespace Mantid::Geometry;
    using namespace Mantid::Kernel;

    // One object
    const double cylRadius(0.004), cylHeight(0.0002);
    IObject_sptr pixelShape = ComponentCreationHelper::createCappedCylinder(
        cylRadius, cylHeight, V3D(0.0, -cylHeight / 2.0, 0.0), V3D(0., 1.0, 0.), "pixel-shape");

    // Create a hierarchy
    // Inst
    //   -- topbank
    //   -- subbank_1
    //     -- subbank_2
    //       -- leaf
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "basic");
    auto const subbank1 = builder.addAssembly(root, "subbank_1");
    auto const subbank2 = builder.addAssembly(subbank1, "subbank_2");
    builder.addDetector(subbank2, "pixel-00", 1, V3D(), Quat(), pixelShape); // position irrelevant here
    builder.addAssembly(root, "topbank");
    m_testInst = Instrument::fromBeamline(builder.build());
    m_leaf = m_testInst->getDetector(1);

    // Attach the map to the finished instrument, then add a double parameter at the top level
    m_pmap.setInstrument(m_testInst.get());
    auto &componentInfo = m_pmap.mutableComponentInfo();
    componentInfo.addDouble(componentInfo.root(), "instlevel", 10.0);
    // and at leaf level
    componentInfo.addDouble(m_pmap.detectorInfo().indexOf(m_leaf->getID()), "leaflevel", 11.0);
  }

  void test_Inst_Par_Lookup_Via_GetRecursive_And_Leaf_Component() {
    // Look for the top level instrument parameter via a leaf component

    Mantid::Geometry::Parameter_sptr par_sptr;

    for (size_t i = 0; i < 10000; ++i) {
      par_sptr = m_pmap.getRecursive(m_leaf.get(), "instlevel");
    }
    // Use it to ensure the compiler doesn't optimise the loop away
    TS_ASSERT_DELTA(10.0, par_sptr->value<double>(), 1e-12);
  }

  void test_Leaf_Par_Lookup_Via_GetRecursive_And_Leaf_Component() {
    Mantid::Geometry::Parameter_sptr par_sptr;

    for (size_t i = 0; i < 10000; ++i) {
      par_sptr = m_pmap.getRecursive(m_leaf.get(), "leaflevel");
    }
    // Use it to ensure the compiler doesn't optimise the loop away
    TS_ASSERT_DELTA(11.0, par_sptr->value<double>(), 1e-12);
  }

  void test_Leaf_Par_Lookup_Via_Get_And_Leaf_Component() {
    Mantid::Geometry::Parameter_sptr par_sptr;

    for (size_t i = 0; i < 10000; ++i) {
      par_sptr = m_pmap.get(m_leaf.get(), "leaflevel");
    }
    // Use it to ensure the compiler doesn't optimise the loop away
    TS_ASSERT_DELTA(11.0, par_sptr->value<double>(), 1e-12);
  }

private:
  Mantid::Geometry::Instrument_sptr m_testInst;
  Mantid::Geometry::ParameterMap m_pmap;
  Mantid::Geometry::IDetector_const_sptr m_leaf;
};
