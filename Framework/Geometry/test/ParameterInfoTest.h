// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
// makeWrappers() returns a unique_ptr<DetectorInfo>, so the complete type is needed here.
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/FitParameter.h"
#include "MantidGeometry/Instrument/InstrumentVisitor.h"
#include "MantidGeometry/Instrument/ParameterFactory.h"
#include "MantidGeometry/Instrument/ParameterInfo.h"

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"

#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace Mantid::Geometry;

class ParameterInfoTest : public CxxTest::TestSuite {
public:
  static ParameterInfoTest *createSuite() { return new ParameterInfoTest(); }
  static void destroySuite(ParameterInfoTest *suite) { delete suite; }

  void test_get_returns_null_for_absent_component_and_absent_name() {
    ParameterInfo parameters;
    TS_ASSERT(!parameters.get(0, "anything"));
    parameters.add(0, makeDouble("present", 1.0));
    TS_ASSERT(!parameters.get(0, "absent"));
    TS_ASSERT(!parameters.get(1, "present"));
  }

  void test_add_and_get_roundtrip() {
    ParameterInfo parameters;
    parameters.add(3, makeDouble("height", 1.5));
    auto const parameter = parameters.get(3, "height");
    TS_ASSERT(parameter);
    TS_ASSERT_EQUALS(parameter->value<double>(), 1.5);
    TS_ASSERT(parameters.contains(3, "height"));
    TS_ASSERT(parameters.contains(3, "height", "double"));
    TS_ASSERT(!parameters.contains(3, "height", "string"));
  }

  /// Legacy ParameterMap matches parameter names with strcasecmp throughout, so the store must
  /// too -- a case-sensitive comparator would silently break IDFs that rely on this.
  void test_name_lookup_is_case_insensitive() {
    ParameterInfo parameters;
    parameters.add(0, makeDouble("Efixed", 25.0));

    TS_ASSERT(parameters.contains(0, "Efixed"));
    TS_ASSERT(parameters.contains(0, "efixed"));
    TS_ASSERT(parameters.contains(0, "EFIXED"));
    TS_ASSERT_EQUALS(parameters.get(0, "eFiXeD")->value<double>(), 25.0);
  }

  /// add() is add-or-replace, and its deduplication is case-insensitive for the same reason.
  void test_add_replaces_an_existing_parameter_regardless_of_case() {
    ParameterInfo parameters;
    parameters.add(0, makeDouble("Efixed", 25.0));
    parameters.add(0, makeDouble("efixed", 50.0));

    TS_ASSERT_EQUALS(parameters.size(), 1);
    TS_ASSERT_EQUALS(parameters.get(0, "Efixed")->value<double>(), 50.0);
  }

  /// The invariant a non-multi map would break: two functions on one component may each declare
  /// a parameter of the same short name, and both must survive.
  void test_two_fitting_parameters_sharing_a_name_both_survive() {
    ParameterInfo parameters;
    parameters.addFittingParameter(0, makeFitParameter("Alpha0", "IkedaCarpenterPV", 1.0), "IkedaCarpenterPV");
    parameters.addFittingParameter(0, makeFitParameter("Alpha0", "IkedaCarpenterMD", 2.0), "IkedaCarpenterMD");

    TS_ASSERT_EQUALS(parameters.size(), 2);
    TS_ASSERT_EQUALS(parameters.parameters(0).count("Alpha0"), 2);
    // names() deduplicates, matching legacy ParameterMap::names().
    TS_ASSERT_EQUALS(parameters.names(0).size(), 1);
  }

  void test_addFittingParameter_replaces_only_the_matching_function() {
    ParameterInfo parameters;
    parameters.addFittingParameter(0, makeFitParameter("Alpha0", "IkedaCarpenterPV", 1.0), "IkedaCarpenterPV");
    parameters.addFittingParameter(0, makeFitParameter("Alpha0", "IkedaCarpenterMD", 2.0), "IkedaCarpenterMD");
    parameters.addFittingParameter(0, makeFitParameter("Alpha0", "IkedaCarpenterPV", 9.0), "IkedaCarpenterPV");

    TS_ASSERT_EQUALS(parameters.size(), 2);
  }

  /// insert() is the rekeying path and must NOT deduplicate, or it would collapse the pair above.
  void test_insert_does_not_deduplicate() {
    ParameterInfo parameters;
    parameters.insert(0, makeDouble("thing", 1.0));
    parameters.insert(0, makeDouble("thing", 2.0));
    TS_ASSERT_EQUALS(parameters.size(), 2);
  }

  void test_parameters_returns_an_empty_container_for_an_unknown_component() {
    ParameterInfo const parameters;
    TS_ASSERT(parameters.parameters(42).empty());
  }

  void test_parameters_are_ordered_by_name_case_insensitively() {
    ParameterInfo parameters;
    parameters.add(0, makeDouble("zebra", 1.0));
    parameters.add(0, makeDouble("Apple", 2.0));
    parameters.add(0, makeDouble("mango", 3.0));

    std::vector<std::string> names;
    for (auto const &[name, parameter] : parameters.parameters(0)) {
      static_cast<void>(parameter);
      names.emplace_back(name);
    }
    std::vector<std::string> const expected{"Apple", "mango", "zebra"};
    TS_ASSERT_EQUALS(names, expected);
  }

  void test_getByType_matches_type_case_insensitively() {
    ParameterInfo parameters;
    parameters.add(0, makeDouble("height", 1.0));
    TS_ASSERT(parameters.getByType(0, "double"));
    TS_ASSERT(parameters.getByType(0, "DOUBLE"));
    TS_ASSERT(!parameters.getByType(0, "string"));
  }

  void test_clearParametersByName() {
    ParameterInfo parameters;
    parameters.add(0, makeDouble("keep", 1.0));
    parameters.add(0, makeDouble("drop", 2.0));
    parameters.add(1, makeDouble("drop", 3.0));

    parameters.clearParametersByName("drop");
    TS_ASSERT_EQUALS(parameters.size(), 1);
    TS_ASSERT(parameters.contains(0, "keep"));
    // The component that ended up empty is removed, keeping the store sparse.
    TS_ASSERT(parameters.parameters(1).empty());
  }

  void test_clearParametersByName_for_one_component_only() {
    ParameterInfo parameters;
    parameters.add(0, makeDouble("shared", 1.0));
    parameters.add(1, makeDouble("shared", 2.0));

    parameters.clearParametersByName(0, "shared");
    TS_ASSERT(!parameters.contains(0, "shared"));
    TS_ASSERT(parameters.contains(1, "shared"));
  }

  /// Recursion walks ComponentInfo::parent(), so it needs a real hierarchy.
  void test_getRecursive_walks_up_the_component_hierarchy() {
    auto instrument = ComponentCreationHelper::createTestInstrumentRectangular2(1, 4);
    auto wrappers = InstrumentVisitor::makeWrappers(*instrument);
    auto const &componentInfo = *std::get<0>(wrappers);

    size_t const bankIndex = componentInfo.root() - 3;
    size_t const detectorIndex = componentInfo.children(componentInfo.children(bankIndex)[0])[0];

    ParameterInfo parameters;
    parameters.add(bankIndex, makeDouble("bank_level", 7.0));

    TS_ASSERT(!parameters.get(detectorIndex, "bank_level"));
    auto const found = parameters.getRecursive(componentInfo, detectorIndex, "bank_level");
    TS_ASSERT(found);
    TS_ASSERT_EQUALS(found->value<double>(), 7.0);

    // A name nowhere in the ancestry terminates at the root rather than looping.
    TS_ASSERT(!parameters.getRecursive(componentInfo, detectorIndex, "nowhere"));
  }

  void test_getRecursive_prefers_the_nearest_ancestor() {
    auto instrument = ComponentCreationHelper::createTestInstrumentRectangular2(1, 4);
    auto wrappers = InstrumentVisitor::makeWrappers(*instrument);
    auto const &componentInfo = *std::get<0>(wrappers);

    size_t const bankIndex = componentInfo.root() - 3;
    size_t const detectorIndex = componentInfo.children(componentInfo.children(bankIndex)[0])[0];

    ParameterInfo parameters;
    parameters.add(componentInfo.root(), makeDouble("shadowed", 1.0));
    parameters.add(bankIndex, makeDouble("shadowed", 2.0));

    TS_ASSERT_EQUALS(parameters.getRecursive(componentInfo, detectorIndex, "shadowed")->value<double>(), 2.0);
  }

  void test_getRecursiveFittingParameter_disambiguates_by_function() {
    auto instrument = ComponentCreationHelper::createTestInstrumentRectangular2(1, 4);
    auto wrappers = InstrumentVisitor::makeWrappers(*instrument);
    auto const &componentInfo = *std::get<0>(wrappers);
    size_t const bankIndex = componentInfo.root() - 3;

    ParameterInfo parameters;
    parameters.addFittingParameter(bankIndex, makeFitParameter("Alpha0", "IkedaCarpenterPV", 1.0), "IkedaCarpenterPV");
    parameters.addFittingParameter(bankIndex, makeFitParameter("Alpha0", "IkedaCarpenterMD", 2.0), "IkedaCarpenterMD");

    auto const md = parameters.getRecursiveFittingParameter(componentInfo, bankIndex, "Alpha0", "IkedaCarpenterMD");
    TS_ASSERT(md);
    TS_ASSERT_EQUALS(md->value<FitParameter>().getFunction(), "IkedaCarpenterMD");

    TS_ASSERT(!parameters.getRecursiveFittingParameter(componentInfo, bankIndex, "Alpha0", "NoSuchFunction"));
  }

  void test_names_of_the_legacy_parameters_and_types() {
    // This should be the only test to use the string values explicitly
    TS_ASSERT_EQUALS(ParameterInfo::pDouble(), "double");
    TS_ASSERT_EQUALS(ParameterInfo::pInt(), "int");
    TS_ASSERT_EQUALS(ParameterInfo::pBool(), "bool");
    TS_ASSERT_EQUALS(ParameterInfo::pString(), "string");
    TS_ASSERT_EQUALS(ParameterInfo::pV3D(), "V3D");
    TS_ASSERT_EQUALS(ParameterInfo::pQuat(), "Quat");

    TS_ASSERT_EQUALS(ParameterInfo::pos(), "pos");
    TS_ASSERT_EQUALS(ParameterInfo::posx(), "x");
    TS_ASSERT_EQUALS(ParameterInfo::posy(), "y");
    TS_ASSERT_EQUALS(ParameterInfo::posz(), "z");

    TS_ASSERT_EQUALS(ParameterInfo::rot(), "rot");
    TS_ASSERT_EQUALS(ParameterInfo::rotx(), "rotx");
    TS_ASSERT_EQUALS(ParameterInfo::roty(), "roty");
    TS_ASSERT_EQUALS(ParameterInfo::rotz(), "rotz");

    TS_ASSERT_EQUALS(ParameterInfo::scale(), "sca");
  }

  void test_entries_are_empty_for_an_empty_store() {
    ParameterInfo const parameters;
    TS_ASSERT(parameters.entries().empty());
  }

  void test_entries_give_every_parameter_with_its_component_index_in_index_order() {
    ParameterInfo parameters;
    parameters.add(5, makeDouble("b", 2.0));
    parameters.add(2, makeDouble("a", 1.0));
    parameters.add(5, makeDouble("a", 3.0));

    auto const entries = parameters.entries();
    TS_ASSERT_EQUALS(entries.size(), 3);
    TS_ASSERT_EQUALS(entries[0].first, 2);
    TS_ASSERT_EQUALS(entries[0].second->name(), "a");
    // Within a component, ordered by name
    TS_ASSERT_EQUALS(entries[1].first, 5);
    TS_ASSERT_EQUALS(entries[1].second->name(), "a");
    TS_ASSERT_EQUALS(entries[1].second->value<double>(), 3.0);
    TS_ASSERT_EQUALS(entries[2].first, 5);
    TS_ASSERT_EQUALS(entries[2].second->name(), "b");
  }

  void test_entries_of_a_beamline_give_component_indices() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const beamline = instrument->makeOwnedBeamline();
    auto const comp = instrument->getChild(0);
    beamline->mutableComponentInfo().addInt(comp->index(), "P", 3);

    auto const entries = beamline->componentInfo->sharedParameterInfo()->entries();
    TS_ASSERT_EQUALS(entries.size(), 1);
    TS_ASSERT_EQUALS(entries[0].first, comp->index());
    TS_ASSERT_EQUALS(entries[0].second->value<int>(), 3);
  }

  void test_parameter_filenames_are_kept_in_load_order() {
    ParameterInfo parameters;
    TS_ASSERT(parameters.parameterFilenames().empty());
    parameters.addParameterFilename("first.xml");
    parameters.addParameterFilename("second.xml");

    std::vector<std::string> const expected{"first.xml", "second.xml"};
    TS_ASSERT_EQUALS(parameters.parameterFilenames(), expected);
    // They are not parameters
    TS_ASSERT(parameters.empty());
    // ...and are copied with the store
    ParameterInfo const copy(parameters);
    TS_ASSERT_EQUALS(copy.parameterFilenames(), expected);
  }

  void test_parameter_filenames_through_ComponentInfo() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const beamline = instrument->makeOwnedBeamline();
    beamline->mutableComponentInfo().addParameterFilename("params.xml");

    std::vector<std::string> const expected{"params.xml"};
    TS_ASSERT_EQUALS(beamline->componentInfo->parameterFilenames(), expected);
    TS_ASSERT_EQUALS(beamline->componentInfo->sharedParameterInfo()->parameterFilenames(), expected);
  }

  void test_asStringEntry() {
    auto const parameter = ParameterFactory::create(ParameterInfo::pString(), "S");
    parameter->fromString("hello");
    TS_ASSERT_EQUALS(ParameterInfo::asStringEntry("a-component", *parameter),
                     "a-component;string;S;hello;visible:true|");
    parameter->setVisible(false);
    TS_ASSERT_EQUALS(ParameterInfo::asStringEntry("a-component", *parameter),
                     "a-component;string;S;hello;visible:false|");
  }

  void test_asString_names_detectors_by_id_and_other_components_by_full_name() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const beamline = instrument->makeOwnedBeamline();
    auto &componentInfo = beamline->mutableComponentInfo();
    auto const &detectorInfo = *beamline->detectorInfo;
    auto const bank = instrument->getChild(0);
    size_t const detectorIndex = 0;
    componentInfo.addInt(bank->index(), "P", 5);
    componentInfo.addString(detectorIndex, "S", "hello", nullptr, "false");

    auto const &store = *componentInfo.sharedParameterInfo();
    auto const detectorEntry =
        "detID:" + std::to_string(detectorInfo.detectorIDs()[detectorIndex]) + ";string;S;hello;visible:false|";
    auto const bankEntry = bank->getFullName() + ";int;P;5;visible:true|";
    TS_ASSERT_EQUALS(componentInfo.fullName(bank->index()), bank->getFullName());
    // In component-index order: detectors have the lowest indices
    TS_ASSERT_EQUALS(ParameterInfo::asString(store.entries(), componentInfo, detectorInfo), detectorEntry + bankEntry);
    TS_ASSERT_EQUALS(ParameterInfo::asString({}, componentInfo, detectorInfo), "");
  }

  void test_asString_for_doubles() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const beamline = instrument->makeOwnedBeamline();
    auto &componentInfo = beamline->mutableComponentInfo();
    auto const root = componentInfo.root();
    componentInfo.addDouble(root, "d", 0.123456789012345);
    componentInfo.addV3D(root, "v", Mantid::Kernel::V3D(0.123456789012345, 0.123456789012345, 0.123456789012345));
    TS_ASSERT_EQUALS(componentInfo.parameter(root, "d")->asString(), "0.123456789012345");
    TS_ASSERT_EQUALS(componentInfo.parameter(root, "v")->asString(),
                     "[0.123456789012345,0.123456789012345,0.123456789012345]");
  }

  void test_diff_of_equal_beamlines_is_empty() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const lhs = instrument->makeOwnedBeamline();
    auto const rhs = instrument->makeOwnedBeamline();
    // Empty
    TS_ASSERT_EQUALS(ParameterInfo::diff(*lhs->componentInfo, *rhs->componentInfo), "");
    TS_ASSERT_EQUALS(ParameterInfo::diff(*lhs->componentInfo, *lhs->componentInfo), "");

    lhs->mutableComponentInfo().addDouble(lhs->componentInfo->root(), "TestName", 5.1);
    rhs->mutableComponentInfo().addDouble(rhs->componentInfo->root(), "TestName", 5.1);
    TS_ASSERT_EQUALS(ParameterInfo::diff(*lhs->componentInfo, *rhs->componentInfo), "");
  }

  void test_diff_matches_components_by_full_name_across_instruments() {
    auto const lhsInstrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const rhsInstrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const lhs = lhsInstrument->makeOwnedBeamline();
    auto const rhs = rhsInstrument->makeOwnedBeamline();
    lhs->mutableComponentInfo().addInt(lhsInstrument->getChild(0)->index(), "P", 1);
    rhs->mutableComponentInfo().addInt(rhsInstrument->getChild(0)->index(), "P", 1);
    TS_ASSERT_EQUALS(ParameterInfo::diff(*lhs->componentInfo, *rhs->componentInfo), "");

    // The same parameter on another component differs
    auto const other = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const otherBeamline = other->makeOwnedBeamline();
    otherBeamline->mutableComponentInfo().addInt(otherBeamline->componentInfo->root(), "P", 1);
    auto const result = ParameterInfo::diff(*lhs->componentInfo, *otherBeamline->componentInfo);
    TS_ASSERT_DIFFERS(result.find("No matching RHS component name"), std::string::npos);
  }

  void test_diff_reports_a_different_value() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const lhs = instrument->makeOwnedBeamline();
    auto const rhs = instrument->makeOwnedBeamline();
    auto const root = lhs->componentInfo->root();
    lhs->mutableComponentInfo().addDouble(root, "TestName", 5.1);
    rhs->mutableComponentInfo().addDouble(root, "TestName", 5.2);

    auto const result = ParameterInfo::diff(*lhs->componentInfo, *rhs->componentInfo);
    TS_ASSERT_DIFFERS(result, "");
    TS_ASSERT_DIFFERS(result.find("Parameter name is: TestName"), std::string::npos);
    TS_ASSERT_DIFFERS(result.find("RHS param with same name has value: 5.2"), std::string::npos);

    // A parameter of another name on the same component
    auto const renamed = instrument->makeOwnedBeamline();
    renamed->mutableComponentInfo().addDouble(root, "OtherName", 5.1);
    TS_ASSERT_DIFFERS(ParameterInfo::diff(*lhs->componentInfo, *renamed->componentInfo)
                          .find("Found matching RHS component name but not parameter name"),
                      std::string::npos);

    // A parameter of the same value but another type
    auto const retyped = instrument->makeOwnedBeamline();
    retyped->mutableComponentInfo().addInt(root, "TestName", 5);
    TS_ASSERT_DIFFERS(ParameterInfo::diff(*lhs->componentInfo, *retyped->componentInfo), "");
  }

  void test_diff_compares_doubles_within_the_tolerance() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const lhs = instrument->makeOwnedBeamline();
    auto const rhs = instrument->makeOwnedBeamline();
    auto const root = lhs->componentInfo->root();
    lhs->mutableComponentInfo().addDouble(root, "TestName", 100.0);
    rhs->mutableComponentInfo().addDouble(root, "TestName", 100.5);
    auto const &lhsInfo = *lhs->componentInfo;
    auto const &rhsInfo = *rhs->componentInfo;

    // Absolute tolerance
    TS_ASSERT_DIFFERS(ParameterInfo::diff(lhsInfo, rhsInfo), "");
    TS_ASSERT_DIFFERS(ParameterInfo::diff(lhsInfo, rhsInfo, false, false, 0.1), "");
    TS_ASSERT_EQUALS(ParameterInfo::diff(lhsInfo, rhsInfo, false, false, 1.0), "");
    // Relative tolerance: the difference is 0.5% of the values
    TS_ASSERT_DIFFERS(ParameterInfo::diff(lhsInfo, rhsInfo, false, true, 0.001), "");
    TS_ASSERT_EQUALS(ParameterInfo::diff(lhsInfo, rhsInfo, false, true, 0.01), "");
  }

  void test_diff_reports_a_different_number_of_parameters() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const lhs = instrument->makeOwnedBeamline();
    auto const rhs = instrument->makeOwnedBeamline();
    lhs->mutableComponentInfo().addDouble(lhs->componentInfo->root(), "TestName", 5.1);

    TS_ASSERT_EQUALS(ParameterInfo::diff(*lhs->componentInfo, *rhs->componentInfo),
                     "Number of parameters does not match: 1 not equal to 0");
  }

  void test_diff_firstDiffOnly_stops_at_the_first_difference() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const lhs = instrument->makeOwnedBeamline();
    auto const rhs = instrument->makeOwnedBeamline();
    auto const root = lhs->componentInfo->root();
    lhs->mutableComponentInfo().addDouble(root, "TestName", 5.1);
    rhs->mutableComponentInfo().addDouble(root, "TestName", 5.2);
    lhs->mutableComponentInfo().addDouble(root, "TestName2", 5.1);
    rhs->mutableComponentInfo().addDouble(root, "TestName2", 5.3);

    std::string const mismatch = "Parameter mismatch";
    auto const all = ParameterInfo::diff(*lhs->componentInfo, *rhs->componentInfo);
    auto const first = ParameterInfo::diff(*lhs->componentInfo, *rhs->componentInfo, true);
    TS_ASSERT_EQUALS(countOf(all, mismatch), 2);
    TS_ASSERT_EQUALS(countOf(first, mismatch), 1);
  }

private:
  static size_t countOf(std::string const &text, std::string const &pattern) {
    size_t count = 0;
    for (auto position = text.find(pattern); position != std::string::npos;
         position = text.find(pattern, position + pattern.size())) {
      ++count;
    }
    return count;
  }

  static std::shared_ptr<Parameter> makeDouble(std::string const &name, double const value) {
    auto parameter = ParameterFactory::create("double", name);
    parameter->fromString(std::to_string(value));
    return parameter;
  }

  static std::shared_ptr<Parameter> makeFitParameter(std::string const &name, std::string const &function,
                                                     double const value) {
    auto parameter = ParameterFactory::create("fitting", name);
    // FitParameter's string form is a comma separated "value, function, name" followed by
    // optional entries; see operator>>(std::istream &, FitParameter &).
    std::ostringstream serialised;
    serialised << value << " , " << function << " , " << name;
    parameter->fromString(serialised.str());
    return parameter;
  }
};
