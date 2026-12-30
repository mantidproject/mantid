// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidAPI/Algorithm.h"
#include "MantidAPI/AlgorithmManager.h"
#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/Run.h"
#include "MantidAPI/Workspace.h"
#include "MantidAPI/WorkspaceFactory.h"
#include "MantidDataObjects/Workspace2D.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/OptionalBool.h"

#include <vector>

using namespace Mantid::API;
using namespace Mantid::Kernel;
using namespace Mantid::Geometry;
using namespace Mantid::DataObjects;

class LoadParameterFileTest : public CxxTest::TestSuite {
public:
  void testExecIDF_for_unit_testing2() // IDF stands for Instrument Definition File
  {

    MatrixWorkspace_sptr output;

    // Create workspace wsName
    load_IDF2();
    TS_ASSERT_THROWS_NOTHING(output = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>(wsName));
    std::string descr;
    {
      auto const &componentInfo = output->componentInfo();
      descr = componentInfo.getParamDescription(componentInfo.indexOfAny("nickel-holder"), "fjols", false);
    }
    TS_ASSERT_EQUALS(descr, "test fjols description.");

    // load in additional parameters
    auto pLoaderPF = AlgorithmManager::Instance().create("LoadParameterFile");

    TS_ASSERT_THROWS_NOTHING(pLoaderPF->initialize());
    pLoaderPF->setPropertyValue("Filename", "unit_testing/IDF_for_UNIT_TESTING2_paramFile.xml");
    pLoaderPF->setPropertyValue("Workspace", wsName);
    TS_ASSERT_THROWS_NOTHING(pLoaderPF->execute());
    TS_ASSERT(pLoaderPF->isExecuted());

    // Get back the saved workspace
    TS_ASSERT_THROWS_NOTHING(output = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>(wsName));

    const auto &detectorInfo = output->detectorInfo();
    const auto &componentInfo = output->componentInfo();
    const auto &paramInfo = *componentInfo.sharedParameterInfo();
    const auto det1008Index = detectorInfo.indexOf(1008);
    TS_ASSERT_EQUALS(detectorInfo.detid(det1008Index), 1008);
    TS_ASSERT_EQUALS(componentInfo.name(det1008Index), "combined translation6");
    Parameter_sptr param = paramInfo.get(det1008Index, "fjols");
    TS_ASSERT_DELTA(param->value<double>(), 20.0, 0.0001);

    param = paramInfo.get(det1008Index, "nedtur");
    TS_ASSERT_DELTA(param->value<double>(), 77.0, 0.0001);
    param = paramInfo.get(det1008Index, "fjols-test-paramfile");
    TS_ASSERT_DELTA(param->value<double>(), 50.0, 0.0001);
    descr = param->getDescription();
    TS_ASSERT_EQUALS(descr, "test description. Full test description.");

    const auto det1301Index = detectorInfo.indexOf(1301);

    TS_ASSERT_EQUALS(detectorInfo.detid(det1301Index), 1301);
    TS_ASSERT_EQUALS(componentInfo.name(det1301Index), "pixel");
    param = paramInfo.get(det1301Index, "testDouble");
    TS_ASSERT_DELTA(param->value<double>(), 25.0, 0.0001);
    TS_ASSERT_EQUALS(componentInfo.getStringParameter(det1301Index, "testString", false),
                     std::vector<std::string>{"hello world"});

    param = paramInfo.get(det1301Index, "testString");
    TS_ASSERT_EQUALS(param->getShortDescription(), "its test hello word.");
    TS_ASSERT_EQUALS(param->getDescription(), "its test hello word.");
    TS_ASSERT_EQUALS(componentInfo.getParamDescription(det1301Index, "testString", false), "its test hello word.");

    auto const nickelHolder = componentInfo.indexOfAny("nickel-holder");
    std::vector<double> dummy = componentInfo.getNumberParameter(nickelHolder, "klovn", false);
    TS_ASSERT_DELTA(dummy[0], 1.0, 0.0001);
    dummy = componentInfo.getNumberParameter(nickelHolder, "pos", false);
    TS_ASSERT_EQUALS(dummy.size(), 0);
    dummy = componentInfo.getNumberParameter(nickelHolder, "rot", false);
    TS_ASSERT_EQUALS(dummy.size(), 0);
    dummy = componentInfo.getNumberParameter(nickelHolder, "taabe", false);
    TS_ASSERT_DELTA(dummy[0], 200.0, 0.0001);
    dummy = componentInfo.getNumberParameter(nickelHolder, "mistake", false);
    TS_ASSERT_EQUALS(dummy.size(), 0);

    dummy = componentInfo.getNumberParameter(nickelHolder, "fjols-test-paramfile", false);
    TS_ASSERT_DELTA(dummy[0], 2000.0, 0.0001);

    AnalysisDataService::Instance().remove(wsName);
  }

  void testExec_withIDFString() // Test use of string instead of file
  {

    // Create workspace
    load_IDF2();

    // Define parameter XML string
    std::string parameterXML = "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>"
                               "<parameter-file instrument=\"IDF_for_UNIT_TESTING2\" "
                               "valid-from=\"blah...\">"
                               "	<component-link name=\"nickel-holder\">"
                               "  <parameter name=\"fjols-test-paramfile\"> <value val=\"2010.0\" /> "
                               "</parameter>"
                               " </component-link>"
                               " <component-link name=\"IDF_for_UNIT_TESTING2.xml/combined "
                               "translation6\" >"
                               "  <parameter name=\"fjols-test-paramfile\"> <value val=\"52.0\" />"
                               "  <description is = \"test description2. Full test description2.\"/>"
                               "</parameter>"
                               "	</component-link>"
                               " <component-link id=\"1301\" >"
                               "  <parameter name=\"testDouble\"> <value val=\"27.0\" /> </parameter>"
                               "  <parameter name=\"testString\" type=\"string\"> <value "
                               "val=\"goodbye world\" />"
                               "  <description is = \"its test goodbye world.\"/>"
                               "</parameter>"
                               "	</component-link>"
                               "</parameter-file>";

    // load in additional parameters
    auto pLoaderPF = AlgorithmManager::Instance().create("LoadParameterFile");

    TS_ASSERT_THROWS_NOTHING(pLoaderPF->initialize());
    pLoaderPF->setPropertyValue("ParameterXML", parameterXML);
    pLoaderPF->setPropertyValue("Workspace", wsName);
    TS_ASSERT_THROWS_NOTHING(pLoaderPF->execute());
    TS_ASSERT(pLoaderPF->isExecuted());

    // Get back the saved workspace
    MatrixWorkspace_sptr output;
    TS_ASSERT_THROWS_NOTHING(output = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>(wsName));

    const auto &detectorInfo = output->detectorInfo();
    const auto &componentInfo = output->componentInfo();
    const auto &paramInfo = *componentInfo.sharedParameterInfo();
    const auto det1008Index = detectorInfo.indexOf(1008);
    TS_ASSERT_EQUALS(detectorInfo.detid(det1008Index), 1008);
    TS_ASSERT_EQUALS(componentInfo.name(det1008Index), "combined translation6");
    Parameter_sptr param = paramInfo.get(det1008Index, "fjols");
    TS_ASSERT_DELTA(param->value<double>(), 20.0, 0.0001);
    param = paramInfo.get(det1008Index, "nedtur");
    TS_ASSERT_DELTA(param->value<double>(), 77.0, 0.0001);
    param = paramInfo.get(det1008Index, "fjols-test-paramfile");
    TS_ASSERT_DELTA(param->value<double>(), 52.0, 0.0001);
    std::string descr = param->getDescription();
    TS_ASSERT_EQUALS(descr, "test description2. Full test description2.");

    const auto det1301Index = detectorInfo.indexOf(1301);
    TS_ASSERT_EQUALS(detectorInfo.detid(det1301Index), 1301);
    TS_ASSERT_EQUALS(componentInfo.name(det1301Index), "pixel");
    param = paramInfo.get(det1301Index, "testDouble");
    TS_ASSERT_DELTA(param->value<double>(), 27.0, 0.0001);
    TS_ASSERT_EQUALS(componentInfo.getStringParameter(det1301Index, "testString", false),
                     std::vector<std::string>{"goodbye world"});

    param = paramInfo.get(det1301Index, "testString");
    TS_ASSERT_EQUALS(param->getShortDescription(), "its test goodbye world.");
    TS_ASSERT_EQUALS(param->getDescription(), "its test goodbye world.");
    TS_ASSERT_EQUALS(componentInfo.getParamDescription(det1301Index, "testString", false), "its test goodbye world.");

    auto const nickelHolder = componentInfo.indexOfAny("nickel-holder");
    std::vector<double> dummy = componentInfo.getNumberParameter(nickelHolder, "klovn", false);
    TS_ASSERT_DELTA(dummy[0], 1.0, 0.0001);
    dummy = componentInfo.getNumberParameter(nickelHolder, "pos", false);
    TS_ASSERT_EQUALS(dummy.size(), 0);
    dummy = componentInfo.getNumberParameter(nickelHolder, "rot", false);
    TS_ASSERT_EQUALS(dummy.size(), 0);
    dummy = componentInfo.getNumberParameter(nickelHolder, "taabe", false);
    TS_ASSERT_DELTA(dummy[0], 200.0, 0.0001);
    dummy = componentInfo.getNumberParameter(nickelHolder, "mistake", false);
    TS_ASSERT_EQUALS(dummy.size(), 0);
    dummy = componentInfo.getNumberParameter(nickelHolder, "fjols-test-paramfile", false);
    TS_ASSERT_DELTA(dummy[0], 2010.0, 0.0001);

    AnalysisDataService::Instance().remove(wsName);
  }

  void test_failure_if_no_file_or_string() {

    // Create workspace
    load_IDF2();

    // Run algorithm without file or string properties set
    auto pLoaderPF = AlgorithmManager::Instance().create("LoadParameterFile");
    TS_ASSERT_THROWS_NOTHING(pLoaderPF->initialize());
    pLoaderPF->setPropertyValue("Workspace", wsName);
    TS_ASSERT_THROWS_NOTHING(pLoaderPF->execute());
    TS_ASSERT(!pLoaderPF->execute())
  }

  void test_parameters_are_loaded_into_the_given_workspace_only() {
    // Workspaces loaded from the same definition share one base instrument.
    loadIDF2Into("LoadParameterFileTestOther");
    const std::string targetName = "LoadParameterFileTestTarget";
    loadIDF2Into(targetName);
    const std::string parameterXML = "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>"
                                     "<parameter-file instrument=\"IDF_for_UNIT_TESTING2\" valid-from=\"blah...\">"
                                     " <component-link name=\"nickel-holder\">"
                                     "  <parameter name=\"only-in-one\"> <value val=\"2010.0\" /> </parameter>"
                                     " </component-link>"
                                     "</parameter-file>";
    auto loadParameterFile = AlgorithmManager::Instance().create("LoadParameterFile");
    loadParameterFile->initialize();
    loadParameterFile->setPropertyValue("ParameterXML", parameterXML);
    loadParameterFile->setPropertyValue("Workspace", targetName);
    TS_ASSERT_THROWS_NOTHING(loadParameterFile->execute());
    // A workspace given the same instrument afterwards.
    loadIDF2Into("LoadParameterFileTestLater");

    auto &ads = AnalysisDataService::Instance();
    auto const loaded = ads.retrieveWS<MatrixWorkspace>(targetName);
    auto const holderIndex = loaded->componentInfo().indexOfAny("nickel-holder");
    TS_ASSERT_EQUALS(loaded->componentInfo().getNumberParameter(holderIndex, "only-in-one").at(0), 2010.0);
    for (auto const &otherName : {"LoadParameterFileTestOther", "LoadParameterFileTestLater"}) {
      auto const other = ads.retrieveWS<MatrixWorkspace>(otherName);
      // Re-populating, as reloading logs does, must not pick the parameter up either.
      other->populateInstrumentParameters();
      TS_ASSERT(!other->componentInfo().hasParameter(holderIndex, "only-in-one"));
      ads.remove(otherName);
    }
    ads.remove(targetName);
  }

  void load_IDF2() {
    wsName = "LoadParameterFileTestIDF2";
    loadIDF2Into(wsName);
  }

  void loadIDF2Into(const std::string &name) {
    auto pLoadInstrument = AlgorithmManager::Instance().create("LoadInstrument");

    TS_ASSERT_THROWS_NOTHING(pLoadInstrument->initialize());

    // create a workspace with some sample data
    Workspace_sptr ws = WorkspaceFactory::Instance().create("Workspace2D", 1, 1, 1);
    Workspace2D_sptr ws2D = std::dynamic_pointer_cast<Workspace2D>(ws);

    // put this workspace in the data service
    TS_ASSERT_THROWS_NOTHING(AnalysisDataService::Instance().add(name, ws2D));

    // Path to test input file assumes Test directory checked out from git
    pLoadInstrument->setPropertyValue("Filename", "unit_testing/IDF_for_UNIT_TESTING2.xml");
    // inputFile = loaderIDF2.getPropertyValue("Filename");
    pLoadInstrument->setPropertyValue("Workspace", name);
    pLoadInstrument->setProperty("RewriteSpectraMap", Mantid::Kernel::OptionalBool(true));
    TS_ASSERT_THROWS_NOTHING(pLoadInstrument->execute());
    TS_ASSERT(pLoadInstrument->isExecuted());
  }

  void test_load_IPF_time_validity() {
    auto ws = AnalysisDataService::Instance().retrieve(wsName);
    Workspace2D_sptr ws2D = std::dynamic_pointer_cast<Workspace2D>(ws);

    // set a date for the experiment
    std::string start_time = "1900-01-01 00:00:00";
    ws2D->mutableRun().addProperty("run_start", start_time);

    // load in additional parameters
    auto pLoaderPF = AlgorithmManager::Instance().create("LoadParameterFile");

    TS_ASSERT_THROWS_NOTHING(pLoaderPF->initialize());
    pLoaderPF->setPropertyValue("Filename", "unit_testing/IDF_for_UNIT_TESTING2_paramFile_with_dates.xml");
    pLoaderPF->setPropertyValue("Workspace", wsName);
    TS_ASSERT_THROWS_NOTHING(pLoaderPF->execute());
    TS_ASSERT(pLoaderPF->isExecuted());
    MatrixWorkspace_sptr output;

    // Get back the saved workspace
    TS_ASSERT_THROWS_NOTHING(output = AnalysisDataService::Instance().retrieveWS<MatrixWorkspace>(wsName));
    const auto &detectorInfo = output->detectorInfo();
    const auto &componentInfo = output->componentInfo();
    const auto &paramInfo = *componentInfo.sharedParameterInfo();
    const auto det1008Index = detectorInfo.indexOf(1008);
    Parameter_sptr param;
    param = paramInfo.get(det1008Index, "date-most-recent");
    TS_ASSERT_EQUALS(param->value<double>(), 1);
    param = paramInfo.get(det1008Index, "date-within-bound");
    TS_ASSERT_EQUALS(param->value<double>(), 1);
    param = paramInfo.get(det1008Index, "date-no-bounds-vs-end");
    TS_ASSERT_EQUALS(param->value<double>(), 1);
    param = paramInfo.get(det1008Index, "date-same-start-no-end");
    TS_ASSERT_EQUALS(param->value<double>(), 1);
    param = paramInfo.get(det1008Index, "date-no-bounds-vs-start");
    TS_ASSERT_EQUALS(param->value<double>(), 1);
    param = paramInfo.get(det1008Index, "date-same-start");
    TS_ASSERT_EQUALS(param->value<double>(), 1);
    param = paramInfo.get(det1008Index, "date-no-bounds-vs-invalid");
    TS_ASSERT_EQUALS(param->value<double>(), 1);
  }

private:
  std::string inputFile;
  std::string wsName;
};
