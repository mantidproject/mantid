// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once
#include "MantidAPI/ExperimentInfo.h"
#include "MantidAPI/Run.h"
#include "MantidAPI/Sample.h"
#include "MantidAPI/SpectrumInfo.h"
#include "MantidGeometry/Crystal/OrientedLattice.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/FitParameter.h"
#include "MantidGeometry/Instrument/InstrumentMetadata.h"
#include "MantidGeometry/Instrument/ParameterInfo.h"
#include "MantidGeometry/Instrument/ReferenceFrame.h"
#include "MantidGeometry/Instrument/XMLInstrumentParameter.h"
#include "MantidKernel/ConfigService.h"
#include "MantidKernel/DateAndTime.h"
#include "MantidKernel/Interpolation.h"
#include "MantidKernel/Matrix.h"
#include "MantidKernel/SingletonHolder.h"
#include "MantidKernel/TimeSeriesProperty.h"

#include "MantidAPI/FileFinder.h"
#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidFrameworkTestHelpers/NexusTestHelper.h"
#include "PropertyManagerHelper.h"

#include "MantidNexus/NexusException.h"
#include "MantidNexus/NexusFile.h"

#include <Poco/DirectoryIterator.h>
#include <Poco/File.h>
#include <Poco/Path.h>

#include <boost/regex.hpp>
#include <cxxtest/TestSuite.h>

#include <optional>
#include <set>
#include <unordered_map>

using namespace Mantid::API;
using namespace Mantid::Kernel;
using namespace Mantid::Geometry;
using Mantid::Types::Core::DateAndTime;

class ExperimentInfoTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static ExperimentInfoTest *createSuite() { return new ExperimentInfoTest(); }
  static void destroySuite(ExperimentInfoTest *suite) { delete suite; }

  ExperimentInfoTest() { ConfigService::Instance().updateFacilities(); }

  void test_GetInstrument_default() {
    ExperimentInfo ws;
    std::shared_ptr<const Instrument> i = ws.getInstrument();
    TSM_ASSERT("ExperimentInfo gets a default, empty Instrument.", i);
    TS_ASSERT(i->isEmptyInstrument());
    TS_ASSERT_EQUALS(ws.getInstrument()->type(), "Instrument");

    // Should be set even though we have just an empty instrument: the instrument is a view of this experiment's
    // beamline.
    auto const &beamline = i->beamline();
    TS_ASSERT(beamline.detectorInfo);
    TS_ASSERT_EQUALS(beamline.componentInfo.get(), &ws.componentInfo());
  }

  void test_GetSetInstrument_default() {
    ExperimentInfo ws;
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    ws.setInstrument(inst1);

    // Instruments don't point to the same base place since you get back a
    // parameterized one
    std::shared_ptr<const Instrument> inst2 = ws.getInstrument();
    TS_ASSERT_EQUALS(inst2->getName(), "MyTestInst");

    // But the base instrument does!
    const auto &baseComponentInfo = ws.baseComponentInfo();
    TS_ASSERT(baseComponentInfo.hasSameBase(*inst1->makeBaseBeamline().first));
    TS_ASSERT_EQUALS(baseComponentInfo.name(baseComponentInfo.root()), "MyTestInst");
  }

  void test_GetInstrumentMetadata() {
    ExperimentInfo ws;
    auto inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    inst1->setFilename("/some/path/MyTestInst_Definition.xml");
    inst1->setXmlText("<instrument/>");
    const DateAndTime validFrom("2020-01-01T00:00:00");
    inst1->setValidFromDate(validFrom);
    inst1->setDefaultView("3D");
    inst1->setDefaultViewAxis("Z-");
    ws.setInstrument(inst1);

    const auto &metadata = ws.instrumentMetadata();
    TS_ASSERT_EQUALS(metadata.filename(), "/some/path/MyTestInst_Definition.xml");
    TS_ASSERT_EQUALS(metadata.xmlText(), "<instrument/>");
    TS_ASSERT_EQUALS(metadata.validFromDate(), validFrom);
    TS_ASSERT_EQUALS(metadata.defaultView(), "3D");
    TS_ASSERT_EQUALS(metadata.defaultAxis(), "Z-");
    TSM_ASSERT("No physical instrument was set", !metadata.hasPhysicalInstrument());
    TS_ASSERT_THROWS(metadata.physicalComponentInfo(), const std::runtime_error &);
    TS_ASSERT_THROWS(metadata.physicalDetectorInfo(), const std::runtime_error &);
  }

  void test_GetInstrumentMetadata_physicalInstrument() {
    ExperimentInfo ws;
    auto inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    auto physInst = std::make_unique<Instrument>();
    physInst->setName("MyPhysicalInst");
    inst1->setPhysicalInstrument(std::move(physInst));
    ws.setInstrument(inst1);

    const auto &metadata = ws.instrumentMetadata();
    TSM_ASSERT("Physical instrument should be present", metadata.hasPhysicalInstrument());
    const auto &physicalComponentInfo = metadata.physicalComponentInfo();
    TS_ASSERT_EQUALS(physicalComponentInfo.name(physicalComponentInfo.root()), "MyPhysicalInst");
    TS_ASSERT_EQUALS(metadata.physicalDetectorInfo().size(), 0);
  }

  void test_GetInstrumentMetadata_physicalInstrument_leaves_neutronic_parameters_intact() {
    ExperimentInfo ws;
    auto inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    auto physInst = std::make_unique<Instrument>();
    physInst->setName("MyPhysicalInst");
    inst1->setPhysicalInstrument(std::move(physInst));
    ws.setInstrument(inst1);
    auto &componentInfo = ws.mutableComponentInfo();
    componentInfo.addDouble(componentInfo.root(), "neutronicParam", 1.5);

    // Building the physical wrappers must not have rekeyed the workspace's own parameters
    // into the physical instrument's index domain
    TS_ASSERT(ws.instrumentMetadata().hasPhysicalInstrument());
    TS_ASSERT_EQUALS(componentInfo.parameters(componentInfo.root()).count("neutronicParam"), 1);
    TS_ASSERT_EQUALS(componentInfo.getNumberParameter(componentInfo.indexOfAny("MyTestInst"), "neutronicParam", false),
                     std::vector<double>{1.5});

    // A copy shares the read-only metadata of its source
    ExperimentInfo copy(ws);
    TS_ASSERT_EQUALS(&copy.instrumentMetadata(), &ws.instrumentMetadata());
  }

  void test_GetSetSample() {
    ExperimentInfo ws;
    ws.mutableSample().setName("test");
    TS_ASSERT_EQUALS(ws.sample().getName(), "test");
  }

  void test_GetSetRun() {
    ExperimentInfo ws;
    ws.mutableRun().setProtonCharge(1.234);
    TS_ASSERT_DELTA(ws.run().getProtonCharge(), 1.234, 0.001);
  }

  void test_GetLog_Throws_If_No_Log_Or_Instrument_Parameter_Exists() {
    ExperimentInfo expt;

    TS_ASSERT_THROWS(expt.getLog("__NOTALOG__"), const std::invalid_argument &);
  }

  void test_GetLog_Throws_If_Instrument_Contains_LogName_Parameter_But_Log_Does_Not_Exist() {
    ExperimentInfo expt;
    const std::string instPar = "temperature_log";
    const std::string actualLogName = "SAMPLE_TEMP";
    addInstrumentWithParameter(expt, instPar, actualLogName);

    TS_ASSERT_THROWS(expt.getLog(instPar), const Mantid::Kernel::Exception::NotFoundError &);
  }

  void test_GetLog_Returns_Value_Of_Log_Named_In_Instrument_Parameter_If_It_Exists_And_Actual_Log_Entry_Exists() {
    ExperimentInfo expt;
    const std::string instPar = "temperature_log";
    const std::string actualLogName = "SAMPLE_TEMP";
    const double logValue(7.4);
    addRunWithLog(expt, actualLogName, logValue);
    addInstrumentWithParameter(expt, instPar, actualLogName);

    Property *log = nullptr;
    TS_ASSERT_THROWS_NOTHING(log = expt.getLog(instPar));
    if (log)
      TS_ASSERT_EQUALS(log->name(), actualLogName);
  }

  void test_GetLog_Picks_Run_Log_Over_Instrument_Parameter_Of_Same_Name() {
    ExperimentInfo expt;
    const std::string actualLogName = "SAMPLE_TEMP";
    const double logValue(7.4);
    addRunWithLog(expt, actualLogName, logValue);
    addInstrumentWithParameter(expt, actualLogName, "some  value");

    Property *log = nullptr;
    TS_ASSERT_THROWS_NOTHING(log = expt.getLog(actualLogName));
    if (log)
      TS_ASSERT_EQUALS(log->name(), actualLogName);
  }

  void test_GetLogAsSingleValue_Throws_If_No_Log_Or_Instrument_Parameter_Exists() {
    ExperimentInfo expt;

    TS_ASSERT_THROWS(expt.getLogAsSingleValue("__NOTALOG__"), const std::invalid_argument &);
  }

  void test_GetLogAsSingleValue_Throws_If_Instrument_Contains_LogName_Parameter_But_Log_Does_Not_Exist() {
    ExperimentInfo expt;
    const std::string instPar = "temperature_log";
    const std::string actualLogName = "SAMPLE_TEMP";
    addInstrumentWithParameter(expt, instPar, actualLogName);

    TS_ASSERT_THROWS(expt.getLogAsSingleValue(instPar), const Mantid::Kernel::Exception::NotFoundError &);
  }

  void
  test_GetLogAsSingleValue_Returns_Value_Of_Log_Named_In_Instrument_Parameter_If_It_Exists_And_Actual_Log_Entry_Exists() {
    ExperimentInfo expt;
    const std::string instPar = "temperature_log";
    const std::string actualLogName = "SAMPLE_TEMP";
    const double logValue(9.10);
    addRunWithLog(expt, actualLogName, logValue);
    addInstrumentWithParameter(expt, instPar, actualLogName);

    double value(-1.0);
    TS_ASSERT_THROWS_NOTHING(value = expt.getLogAsSingleValue(instPar));
    TS_ASSERT_DELTA(value, logValue, 1e-12);
  }

  void test_GetLogAsSingleValue_Picks_Run_Log_Over_Instrument_Parameter_Of_Same_Name() {
    ExperimentInfo expt;
    const std::string actualLogName = "SAMPLE_TEMP";
    const double logValue(11.5);
    addInstrumentWithParameter(expt, actualLogName, "some  value");
    addRunWithLog(expt, actualLogName, logValue);

    double value(-1.0);
    TS_ASSERT_THROWS_NOTHING(value = expt.getLogAsSingleValue(actualLogName));
    TS_ASSERT_DELTA(value, logValue, 1e-12);
  }

  void do_compare_ExperimentInfo(ExperimentInfo &ws, ExperimentInfo &ws2) {
    TS_ASSERT_EQUALS(ws2.sample().getName(), "test");
    TS_ASSERT_DELTA(ws2.sample().getOrientedLattice().a(), 1.0, 1e-4);
    TS_ASSERT_DELTA(ws2.sample().getOrientedLattice().b(), 2.0, 1e-4);
    TS_ASSERT_DELTA(ws2.sample().getOrientedLattice().c(), 3.0, 1e-4);
    TS_ASSERT_DELTA(ws2.run().getProtonCharge(), 1.234, 0.001);
    TS_ASSERT_EQUALS(ws2.getInstrumentName(), "MyTestInst");

    // Changing stuff in the original workspace...
    ws.mutableSample().setName("test1");
    ws.mutableRun().setProtonCharge(2.345);

    // ... does not change the copied one.
    TS_ASSERT_EQUALS(ws2.sample().getName(), "test");
    TS_ASSERT_DELTA(ws2.run().getProtonCharge(), 1.234, 0.001);

    // The original oriented lattice is ok
    TS_ASSERT_DELTA(ws.sample().getOrientedLattice().a(), 1.0, 1e-4);
    TS_ASSERT_DELTA(ws.sample().getOrientedLattice().b(), 2.0, 1e-4);
    TS_ASSERT_DELTA(ws.sample().getOrientedLattice().c(), 3.0, 1e-4);
  }

  void test_copyExperimentInfoFrom() {
    ExperimentInfo ws;
    ws.mutableRun().setProtonCharge(1.234);
    ws.mutableSample().setName("test");
    ws.mutableSample().setOrientedLattice(std::make_unique<OrientedLattice>(1, 2, 3, 90, 90, 90));
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    ws.setInstrument(inst1);

    ExperimentInfo ws2;
    ws2.copyExperimentInfoFrom(&ws);
    do_compare_ExperimentInfo(ws, ws2);
  }

  void test_clone() {
    ExperimentInfo ws;
    ws.mutableRun().setProtonCharge(1.234);
    ws.mutableSample().setName("test");
    ws.mutableSample().setOrientedLattice(std::make_unique<OrientedLattice>(1, 2, 3, 90, 90, 90));
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    ws.setInstrument(inst1);

    ExperimentInfo *ws2 = ws.cloneExperimentInfo();
    do_compare_ExperimentInfo(ws, *ws2);
    delete ws2;
  }

  /** Copy-on-write of the instrument geometry.
   *
   * A clone must be able to move its detectors without disturbing the original.
   *
   * The existing clone tests above use a bare Instrument with no detectors, so none of them
   * exercise this. */
  void test_clone_does_not_share_detector_positions_with_original() {
    ExperimentInfo original;
    original.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));

    constexpr size_t detectorIndex = 0;
    const auto positionBefore = original.detectorInfo().position(detectorIndex);

    const std::unique_ptr<ExperimentInfo> clone(original.cloneExperimentInfo());
    TS_ASSERT_EQUALS(clone->detectorInfo().position(detectorIndex), positionBefore);

    const V3D movedTo = positionBefore + V3D(1.0, 2.0, 3.0);
    clone->mutableDetectorInfo().setPosition(detectorIndex, movedTo);

    TS_ASSERT_EQUALS(clone->detectorInfo().position(detectorIndex), movedTo);
    TS_ASSERT_EQUALS(original.detectorInfo().position(detectorIndex), positionBefore);
  }

  /// As above, but through ComponentInfo and for a non-detector component.
  void test_clone_does_not_share_component_positions_with_original() {
    ExperimentInfo original;
    original.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));

    const size_t sampleIndex = original.componentInfo().sample();
    const auto positionBefore = original.componentInfo().position(sampleIndex);

    const std::unique_ptr<ExperimentInfo> clone(original.cloneExperimentInfo());
    const V3D movedTo = positionBefore + V3D(0.0, 0.0, 0.5);
    clone->mutableComponentInfo().setPosition(sampleIndex, movedTo);

    TS_ASSERT_EQUALS(clone->componentInfo().position(sampleIndex), movedTo);
    TS_ASSERT_EQUALS(original.componentInfo().position(sampleIndex), positionBefore);
  }

  void test_componentInfo_has_the_instruments_reference_frame() {
    auto instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto frame = std::make_shared<ReferenceFrame>(X, Y, Left, "source");
    instrument->setReferenceFrame(frame);
    ExperimentInfo expInfo;
    expInfo.setInstrument(instrument);

    TS_ASSERT_EQUALS(expInfo.getReferenceFrame(), frame);
    TS_ASSERT_EQUALS(expInfo.baseComponentInfo().referenceFrame(), frame);
    // and of a clone, which copies the parametrized instrument
    std::unique_ptr<ExperimentInfo> const clone(expInfo.cloneExperimentInfo());
    TS_ASSERT_EQUALS(clone->getReferenceFrame(), frame);
  }

  void test_baseComponentInfo_matches_componentInfo_before_any_move() {
    ExperimentInfo expInfo;
    expInfo.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));

    auto const &componentInfo = expInfo.componentInfo();
    auto const &baseComponentInfo = expInfo.baseComponentInfo();
    TS_ASSERT_EQUALS(baseComponentInfo.size(), componentInfo.size());
    for (size_t index = 0; index < componentInfo.size(); ++index) {
      TS_ASSERT_EQUALS(baseComponentInfo.name(index), componentInfo.name(index));
      TS_ASSERT_EQUALS(baseComponentInfo.position(index), componentInfo.position(index));
      TS_ASSERT_EQUALS(baseComponentInfo.rotation(index), componentInfo.rotation(index));
    }
  }

  void test_workspaces_of_one_instrument_share_its_base() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    ExperimentInfo first;
    first.setInstrument(instrument);
    ExperimentInfo second;
    second.setInstrument(instrument);
    ExperimentInfo other;
    other.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));

    TS_ASSERT(first.componentInfo().hasSameBase(second.componentInfo()));
    TS_ASSERT(first.componentInfo().hasSameBase(first.baseComponentInfo()));
    TS_ASSERT(!first.componentInfo().hasSameBase(other.componentInfo()));
  }

  void test_baseComponentInfo_is_unaffected_by_moves_and_rotations() {
    ExperimentInfo expInfo;
    expInfo.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));
    size_t const sampleIndex = expInfo.componentInfo().sample();
    constexpr size_t detectorIndex = 0;
    V3D const samplePositionBefore = expInfo.componentInfo().position(sampleIndex);
    V3D const detectorPositionBefore = expInfo.componentInfo().position(detectorIndex);
    auto const detectorRotationBefore = expInfo.componentInfo().rotation(detectorIndex);
    // build the base before moving, to check that it is not shared with the parametrized ComponentInfo
    TS_ASSERT_EQUALS(expInfo.baseComponentInfo().position(sampleIndex), samplePositionBefore);

    V3D const sampleMovedTo = samplePositionBefore + V3D(0.0, 0.0, 0.5);
    expInfo.mutableComponentInfo().setPosition(sampleIndex, sampleMovedTo);
    expInfo.mutableDetectorInfo().setPosition(detectorIndex, detectorPositionBefore + V3D(1.0, 2.0, 3.0));
    expInfo.mutableComponentInfo().setRotation(detectorIndex, Quat(90.0, V3D(0.0, 1.0, 0.0)));

    TS_ASSERT_EQUALS(expInfo.componentInfo().position(sampleIndex), sampleMovedTo);
    auto const &baseComponentInfo = expInfo.baseComponentInfo();
    TS_ASSERT_EQUALS(baseComponentInfo.position(sampleIndex), samplePositionBefore);
    TS_ASSERT_EQUALS(baseComponentInfo.position(detectorIndex), detectorPositionBefore);
    TS_ASSERT_EQUALS(baseComponentInfo.rotation(detectorIndex), detectorRotationBefore);
  }

  void test_baseComponentInfo_follows_setInstrument() {
    ExperimentInfo expInfo;
    expInfo.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));
    size_t const sizeOneBank = expInfo.baseComponentInfo().size();

    expInfo.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(2));
    TS_ASSERT_EQUALS(expInfo.baseComponentInfo().size(), expInfo.componentInfo().size());
    TS_ASSERT_DIFFERS(expInfo.baseComponentInfo().size(), sizeOneBank);
  }

  void test_baseComponentInfo_of_clone_ignores_moves_made_before_cloning() {
    ExperimentInfo original;
    original.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));
    size_t const sampleIndex = original.componentInfo().sample();
    V3D const samplePositionBefore = original.componentInfo().position(sampleIndex);
    original.mutableComponentInfo().setPosition(sampleIndex, samplePositionBefore + V3D(0.0, 0.0, 0.5));

    std::unique_ptr<ExperimentInfo> const clone(original.cloneExperimentInfo());
    TS_ASSERT_EQUALS(clone->baseComponentInfo().position(sampleIndex), samplePositionBefore);
    TS_ASSERT_EQUALS(original.baseComponentInfo().position(sampleIndex), samplePositionBefore);
  }

  /// The parameter store must be copied too, not shared, or a parameter added to the clone
  /// would appear on the original.
  void test_clone_does_not_share_parameters_with_original() {
    ExperimentInfo original;
    original.setInstrument(ComponentCreationHelper::createTestInstrumentCylindrical(1));
    auto const bankIndex = original.componentInfo().indexOfAny("bank1");

    const std::unique_ptr<ExperimentInfo> clone(original.cloneExperimentInfo());
    clone->mutableComponentInfo().addDouble(bankIndex, "only_on_the_clone", 1.0);

    TS_ASSERT(clone->componentInfo().hasParameter(bankIndex, "only_on_the_clone", false));
    TS_ASSERT(!original.componentInfo().hasParameter(bankIndex, "only_on_the_clone", false));
  }

  void test_clone_then_copy() {
    ExperimentInfo ws;
    ws.mutableRun().setProtonCharge(1.234);
    ws.mutableSample().setName("test");
    ws.mutableSample().setOrientedLattice(std::make_unique<OrientedLattice>(1, 2, 3, 90, 90, 90));
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    ws.setInstrument(inst1);

    ExperimentInfo *ws2 = ws.cloneExperimentInfo();

    ExperimentInfo ws3;
    ws3.copyExperimentInfoFrom(ws2);

    do_compare_ExperimentInfo(ws, ws3);

    delete ws2;
  }

  void test_copy_assignment_operator() {
    ExperimentInfo ws;
    ws.mutableRun().setProtonCharge(1.234);
    ws.mutableSample().setName("test");
    ws.mutableSample().setOrientedLattice(std::make_unique<OrientedLattice>(1, 2, 3, 90, 90, 90));
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName("MyTestInst");
    ws.setInstrument(inst1);

    ExperimentInfo copiedWs = ws;

    do_compare_ExperimentInfo(ws, copiedWs);
  }

  void test_default_emode_is_elastic() {
    ExperimentInfo exptInfo;

    TS_ASSERT_EQUALS(exptInfo.getEMode(), Mantid::Kernel::DeltaEMode::Elastic);
  }

  void test_runlog_with_emode_returns_correct_mode() {
    ExperimentInfo_sptr exptInfo = createTestInfoWithDirectEModeLog();

    TS_ASSERT_EQUALS(exptInfo->getEMode(), Mantid::Kernel::DeltaEMode::Direct);
  }

  void test_runlog_with_emode_overrides_instrument_emode() {
    ExperimentInfo_sptr exptInfo = createTestInfoWithDirectEModeLog();
    addInstrumentWithIndirectEmodeParameter(exptInfo);

    TS_ASSERT_EQUALS(exptInfo->getEMode(), Mantid::Kernel::DeltaEMode::Direct);
  }

  void test_runlog_with_only_instrument_emode_uses_this() {
    ExperimentInfo_sptr exptInfo(new ExperimentInfo);
    addInstrumentWithIndirectEmodeParameter(exptInfo);

    TS_ASSERT_EQUALS(exptInfo->getEMode(), Mantid::Kernel::DeltaEMode::Indirect);
  }

  void test_getEFixed_throws_exception_if_detID_does_not_exist() {
    ExperimentInfo_sptr exptInfo = createTestInfoWithDirectEModeLog();

    TS_ASSERT_THROWS(exptInfo->getEFixed(1), const Mantid::Kernel::Exception::NotFoundError &);
  }

  void test_correct_efixed_value_is_returned_for_direct_run() {
    ExperimentInfo_sptr exptInfo = createTestInfoWithDirectEModeLog();
    const double test_ei(15.1);
    exptInfo->mutableRun().addProperty("Ei", test_ei);

    TS_ASSERT_EQUALS(exptInfo->getEFixed(), test_ei);
  }

  void test_getEfixed_throws_for_indirect_mode_and_no_detector_passed() {
    ExperimentInfo_sptr exptInfo(new ExperimentInfo);
    Instrument_sptr inst = addInstrumentWithIndirectEmodeParameter(exptInfo);

    TS_ASSERT_THROWS(exptInfo->getEFixed(), const std::runtime_error &);
  }

  void test_getEfixed_throws_for_indirect_mode_when_passed_a_detector_without_parameter() {
    ExperimentInfo_sptr exptInfo(new ExperimentInfo);
    addInstrumentWithIndirectEmodeParameter(exptInfo);
    IDetector_const_sptr det = exptInfo->getInstrument()->getDetector(3);

    TS_ASSERT_THROWS(exptInfo->getEFixed(det), const std::runtime_error &);
  }

  void test_getEfixed_in_indirect_mode_returns_detector_level_EFixed_parameter() {
    ExperimentInfo_sptr exptInfo(new ExperimentInfo);
    Instrument_sptr inst = addInstrumentWithIndirectEmodeParameter(exptInfo);
    const double test_ef(32.7);
    const Mantid::detid_t test_id = 3;
    IDetector_const_sptr det = exptInfo->getInstrument()->getDetector(test_id);
    auto &componentInfo = exptInfo->mutableComponentInfo();
    componentInfo.addDouble(exptInfo->detectorInfo().indexOf(test_id), "Efixed", test_ef);

    TS_ASSERT_EQUALS(exptInfo->getEFixed(det), test_ef);
    TS_ASSERT_EQUALS(exptInfo->getEFixed(test_id), test_ef);
  }

  void test_getEfixed_in_indirect_mode_looks_recursively_for_Efixed_parameter() {
    ExperimentInfo_sptr exptInfo(new ExperimentInfo);
    addInstrumentWithIndirectEmodeParameter(exptInfo);
    const double test_ef(32.7);
    const Mantid::detid_t test_id = 3;
    auto &componentInfo = exptInfo->mutableComponentInfo();
    componentInfo.addDouble(componentInfo.root(), "Efixed", test_ef);
    IDetector_const_sptr det = exptInfo->getInstrument()->getDetector(test_id);

    TS_ASSERT_EQUALS(exptInfo->getEFixed(det), test_ef);
    TS_ASSERT_EQUALS(exptInfo->getEFixed(test_id), test_ef);
  }

  void test_accessing_SpectrumInfo_creates_default_grouping() {
    using namespace Mantid;
    ExperimentInfo_sptr exptInfo(new ExperimentInfo);
    addInstrumentWithParameter(*exptInfo, "a", "b");

    const auto &spectrumInfo = exptInfo->spectrumInfo();
    TS_ASSERT(spectrumInfo.hasUniqueDetector(0));
    TS_ASSERT_EQUALS(spectrumInfo.firstDetectorID(0), 1);
  }

  void test_nexus() {
    std::string filename = "ExperimentInfoTest1.nxs";
    NexusTestHelper th(true);
    th.createFile(filename);
    ExperimentInfo ws;
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName("GEM");
    inst1->setFilename("GEM_Definition.xml");
    inst1->setXmlText("");
    ws.setInstrument(inst1);

    TS_ASSERT_THROWS_NOTHING(ws.saveExperimentInfoNexus(th.file.get()););

    // ------------------------ Re-load the contents ----------------------
    ExperimentInfo ws2;
    std::string parameterStr;
    th.reopenFile();
    TS_ASSERT_THROWS_NOTHING(ws2.loadExperimentInfoNexus(filename, th.file.get(), parameterStr));
    Instrument_const_sptr inst = ws2.getInstrument();
    TS_ASSERT_EQUALS(ws2.getInstrumentName(), "GEM");
    TS_ASSERT(inst->getFilename().contains("GEM_Definition.xml"));
    TS_ASSERT_EQUALS(parameterStr, "");
  }

  void test_nexus_empty_instrument() {
    std::string filename = "ExperimentInfoTest2.nxs";
    NexusTestHelper th(true);
    th.createFile(filename);
    ExperimentInfo ws;
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName("");
    inst1->setFilename("");
    inst1->setXmlText("");
    ws.setInstrument(inst1);

    TS_ASSERT_THROWS_NOTHING(ws.saveExperimentInfoNexus(th.file.get()););

    // ------------------------ Re-load the contents ----------------------
    ExperimentInfo ws2;
    std::string parameterStr;
    th.reopenFile();
    TS_ASSERT_THROWS_NOTHING(ws2.loadExperimentInfoNexus(filename, th.file.get(), parameterStr));
    TS_ASSERT_EQUALS(ws2.getInstrumentName(), "");
    TS_ASSERT_EQUALS(parameterStr, "");
  }

  void testNexus_W_matrix() {
    std::string filename = "ExperimentInfoWMatrixTest.nxs";
    NexusTestHelper th(true);
    th.createFile(filename);
    ExperimentInfo ei;

    DblMatrix WTransf(3, 3, true);
    // let's add some tricky stuff to w-transf
    WTransf[0][1] = 0.5;
    WTransf[0][2] = 2.5;
    WTransf[1][0] = 10.5;
    WTransf[1][2] = 12.5;
    WTransf[2][0] = 20.5;
    WTransf[2][1] = 21.5;

    auto wTrVector = WTransf.getVector();

    // this occurs in ConvertToMD, copy methadata
    ei.mutableRun().addProperty("W_MATRIX", wTrVector, true);

    TS_ASSERT_THROWS_NOTHING(ei.saveExperimentInfoNexus(th.file.get()));

    th.reopenFile();

    ExperimentInfo other;
    std::string InstrParameters;
    TS_ASSERT_THROWS_NOTHING(other.loadExperimentInfoNexus(filename, th.file.get(), InstrParameters));

    std::vector<double> wMatrRestored = other.run().getPropertyValueAsType<std::vector<double>>("W_MATRIX");

    for (int i = 0; i < 9; i++) {
      TS_ASSERT_DELTA(wTrVector[i], wMatrRestored[i], 1.e-9);
    }
  }

  void test_nexus_instrument_info() {
    ExperimentInfo ei;

    // We get an instrument group from a test file in the form that would occur
    // in an ISIS Nexus file
    // with an embedded instrument definition and parameters

    // Create the root Nexus class
    std::string testFile = "LOQinstrument.h5";
    std::string path = FileFinder::Instance().getFullPath(testFile).string();

    // Get nexus file for this.
    Mantid::Nexus::File nxFile(path, NXaccess::READ);

    // Load the Nexus IDF info
    std::string params;
    TS_ASSERT_THROWS_NOTHING(ei.loadInstrumentInfoNexus(testFile, &nxFile, params));
    TS_ASSERT_EQUALS(ei.getInstrumentName(), "LOQ"); // Check instrument name
    TS_ASSERT_EQUALS(params.size(), 613);            // Check size of parameter string
  }

  void test_nexus_parameters() {
    ExperimentInfo ei;

    // We get an instrument group from a test file in the form that would occur
    // in an ISIS Nexus file
    // with an embedded instrument definition and parameters

    // Create the root Nexus class
    std::string testFile = "LOQinstrument.h5";
    std::string path = FileFinder::Instance().getFullPath(testFile).string();

    // Get nexus file for this.
    Mantid::Nexus::File nxFile(path, NXaccess::READ);
    // Open instrument group
    nxFile.openGroup("instrument", "NXinstrument");

    // Load the Nexus IDF info
    std::string params;
    TS_ASSERT_THROWS_NOTHING(ei.loadInstrumentParametersNexus(&nxFile, params));
    TS_ASSERT_EQUALS(params.size(), 613); // Check size of parameter string
  }

  /**
   * Test declaring an ExperimentInfo property and retrieving as const or
   * non-const
   */
  void testGetProperty_const_sptr() {
    const std::string eiName = "InputEi";
    ExperimentInfo_sptr eiInput(new ExperimentInfo());
    PropertyManagerHelper manager;
    manager.declareProperty(eiName, eiInput, Mantid::Kernel::Direction::Input);

    // Check property can be obtained as const_sptr or sptr
    ExperimentInfo_const_sptr eiConst;
    ExperimentInfo_sptr eiNonConst;
    TS_ASSERT_THROWS_NOTHING(eiConst = manager.getValue<ExperimentInfo_const_sptr>(eiName));
    TS_ASSERT(eiConst != nullptr);
    TS_ASSERT_THROWS_NOTHING(eiNonConst = manager.getValue<ExperimentInfo_sptr>(eiName));
    TS_ASSERT(eiNonConst != nullptr);
    TS_ASSERT_EQUALS(eiConst, eiNonConst);

    // Check TypedValue can be cast to const_sptr or to sptr
    PropertyManagerHelper::TypedValue val(manager, eiName);
    ExperimentInfo_const_sptr eiCastConst;
    ExperimentInfo_sptr eiCastNonConst;
    TS_ASSERT_THROWS_NOTHING(eiCastConst = (ExperimentInfo_const_sptr)val);
    TS_ASSERT(eiCastConst != nullptr);
    TS_ASSERT_THROWS_NOTHING(eiCastNonConst = (ExperimentInfo_sptr)val);
    TS_ASSERT(eiCastNonConst != nullptr);
    TS_ASSERT_EQUALS(eiCastConst, eiCastNonConst);
  }

  void test_getInstrument_setInstrument_copies_masking() {
    auto inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    ExperimentInfo source;
    ExperimentInfo target;
    source.setInstrument(inst);
    target.setInstrument(inst);

    source.mutableDetectorInfo().setMasked(0, true);
    TS_ASSERT(!target.detectorInfo().isMasked(0));
    target.setInstrument(source.getInstrument());
    TS_ASSERT(target.detectorInfo().isMasked(0));
  }

  void test_getInstrument_setInstrument_copy_on_write_not_broken() {
    auto inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    ExperimentInfo source;
    ExperimentInfo target;
    source.setInstrument(inst);
    target.setInstrument(inst);

    TS_ASSERT(!target.detectorInfo().isMasked(0));
    target.setInstrument(source.getInstrument());
    source.mutableDetectorInfo().setMasked(0, true);
    TS_ASSERT(!target.detectorInfo().isMasked(0));
  }

  void test_create_componentInfo() {

    const int nPixels = 10;
    auto inst = ComponentCreationHelper::createTestInstrumentRectangular(
        1 /*n banks*/, nPixels /*10 by 10 dets in bank*/, 1 /*sample-bank distance*/);

    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    const Mantid::Geometry::ComponentInfo &compInfo = expInfo.componentInfo();

    size_t nComponents = nPixels * nPixels;
    nComponents += nPixels; // One additional CompAssembly per row.
    nComponents += 1;       // Rectangular Detector (bank)
    nComponents += 1;       // source
    nComponents += 1;       // sample
    nComponents += 1;       // Instrument itself
    TS_ASSERT_EQUALS(compInfo.size(), nComponents);
  }

  void test_component_info_detector_indices_for_assembly_component_types() {

    const int nPixels = 10;
    auto inst = ComponentCreationHelper::createTestInstrumentRectangular(
        1 /*n banks*/, nPixels /*10 by 10 dets in bank*/, 1 /*sample-bank distance*/);

    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    const auto &compInfo = expInfo.componentInfo();
    const auto &detInfo = expInfo.detectorInfo();
    // Test the single bank
    auto bank = inst->getComponentByName("bank1");
    auto bankID = bank->getComponentID();
    auto allBankDetectorIndexes = compInfo.detectorsInSubtree(bankID->index());

    TSM_ASSERT_EQUALS("Should have all detectors under this bank", allBankDetectorIndexes.size(),
                      detInfo.size()); //

    // Test one of the bank rows
    auto bankRowID =
        std::dynamic_pointer_cast<const Mantid::Geometry::ICompAssembly>(bank)->getChild(0)->getComponentID();
    auto allRowDetectorIndexes = compInfo.detectorsInSubtree(bankRowID->index());

    TSM_ASSERT_EQUALS("Should have all detectors under this row", allRowDetectorIndexes.size(),
                      10); //
  }
  void test_component_info_detector_indices_for_detector_component_types() {

    const int nPixels = 10;
    auto inst = ComponentCreationHelper::createTestInstrumentRectangular(
        1 /*n banks*/, nPixels /*10 by 10 dets in bank*/, 1 /*sample-bank distance*/);

    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    const auto &compInfo = expInfo.componentInfo();
    // Test one of the detectors
    const auto targetDetectorIndex = 0;
    TSM_ASSERT_EQUALS("Detector should report the detector index of itself",
                      compInfo.detectorsInSubtree(targetDetectorIndex).size(), 1);
    TS_ASSERT_EQUALS(compInfo.detectorsInSubtree(targetDetectorIndex)[0], targetDetectorIndex);

    size_t detectorIndex = 0; // interchangeable as either component or detector index
    TSM_ASSERT_EQUALS("Gurantee violated of detectorindex == componentIndex",
                      compInfo.detectorsInSubtree(detectorIndex), std::vector<size_t>{detectorIndex});

    detectorIndex = 99; // interchangeable as either component or detector index
    TSM_ASSERT_EQUALS("Gurantee violated of detectorindex == componentIndex",
                      compInfo.detectorsInSubtree(detectorIndex), std::vector<size_t>{detectorIndex});
  }

  void test_component_info_detector_indices_for_generic_component_types() {
    const int nPixels = 10;
    auto inst = ComponentCreationHelper::createTestInstrumentRectangular(
        1 /*n banks*/, nPixels /*10 by 10 dets in bank*/, 1 /*sample-bank distance*/);

    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    const Mantid::Geometry::ComponentInfo &compInfo = expInfo.componentInfo();

    // Test non-detector, non-assembly components
    auto sampleId = inst->getComponentByName("sample")->getComponentID();
    TSM_ASSERT_EQUALS("Sample should not report any nested detector indexes",
                      compInfo.detectorsInSubtree(sampleId->index()).size(), 0);

    auto sourceId = inst->getComponentByName("source")->getComponentID();
    TSM_ASSERT_EQUALS("Source should not report any nested detector indexes",
                      compInfo.detectorsInSubtree(sourceId->index()).size(), 0);
  }

  void test_component_info_source_sample_l1() {

    auto inst = ComponentCreationHelper::createMinimalInstrument(V3D{-2, 0, 0} /*source*/, V3D{10, 0, 0} /*sample*/,
                                                                 V3D{12, 0, 0} /*detector*/);

    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    const Mantid::Geometry::ComponentInfo &compInfo = expInfo.componentInfo();

    TS_ASSERT_EQUALS((V3D{-2, 0, 0}), compInfo.sourcePosition());

    TS_ASSERT_EQUALS((V3D{10, 0, 0}), compInfo.samplePosition());

    TS_ASSERT_DELTA(12, compInfo.l1(), 1e-12);
  }

  void test_component_info_component_index_tree() {

    const int nPixels = 10;
    auto inst = ComponentCreationHelper::createTestInstrumentRectangular(
        1 /*n banks*/, nPixels /*10 by 10 dets in bank*/, 1 /*sample-bank distance*/);

    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    const Mantid::Geometry::ComponentInfo &compInfo = expInfo.componentInfo();

    // Test non-detector, non-assembly components
    auto sampleId = inst->getComponentByName("sample")->getComponentID();
    TS_ASSERT_EQUALS(compInfo.componentsInSubtree(sampleId->index()).size(), 1);

    auto sourceId = inst->getComponentByName("source")->getComponentID();
    TS_ASSERT_EQUALS(compInfo.componentsInSubtree(sourceId->index()).size(), 1);

    auto bankId = inst->getComponentByName("bank1")->getComponentID();
    TSM_ASSERT_EQUALS("Bank should yield entire sub-tree of component indices",
                      compInfo.componentsInSubtree(bankId->index()).size(), (nPixels * nPixels) + nPixels + 1);

    auto instrumentId = inst->getComponentID();
    size_t nComponents = nPixels * nPixels;
    nComponents += nPixels; // One additional CompAssembly per row.
    nComponents += 1;       // Rectangular Detector (bank)
    nComponents += 1;       // source
    nComponents += 1;       // sample
    nComponents += 1;       // self
    TSM_ASSERT_EQUALS("Instrument should yield entire tree of component indices",
                      compInfo.componentsInSubtree(instrumentId->index()).size(), nComponents);

    TS_ASSERT_EQUALS(inst->index(), compInfo.parent(bankId->index()));
  }

  void test_readParameterMap_semicolons_in_value() {
    auto inst = ComponentCreationHelper::createMinimalInstrument(V3D{-2, 0, 0} /*source*/, V3D{10, 0, 0} /*sample*/,
                                                                 V3D{12, 0, 0} /*detector*/);
    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    expInfo.readParameterMap("detID:1;string;par;11;22;33;44");
    auto const &componentInfo = expInfo.componentInfo();
    auto const detIndex = expInfo.detectorInfo().indexOf(1);
    auto const value = componentInfo.getParameterAsString(detIndex, "par", false);
    TS_ASSERT_EQUALS(componentInfo.parameter(detIndex, "par", "", false)->visible(), true);
    TS_ASSERT_EQUALS(value, "11;22;33;44");
  }

  void test_readParameterMap_visibility_key() {
    auto inst = ComponentCreationHelper::createMinimalInstrument(V3D{-2, 0, 0} /*source*/, V3D{10, 0, 0} /*sample*/,
                                                                 V3D{12, 0, 0} /*detector*/);
    ExperimentInfo expInfo;
    expInfo.setInstrument(inst);
    expInfo.readParameterMap("detID:1;string;par;11;22;33;44;visible:false");
    auto const detIndex = expInfo.detectorInfo().indexOf(1);
    TS_ASSERT_EQUALS(expInfo.componentInfo().parameter(detIndex, "par", "", false)->visible(), false);
    TS_ASSERT_EQUALS(expInfo.componentInfo().getParameterAsString(detIndex, "par", false), "11;22;33;44");

    expInfo.readParameterMap("detID:1;string;par;11;22;33;44;visible:true");
    TS_ASSERT_EQUALS(expInfo.componentInfo().parameter(detIndex, "par", "", false)->visible(), true);
    TS_ASSERT_EQUALS(expInfo.componentInfo().getParameterAsString(detIndex, "par", false), "11;22;33;44");
  }

  void test_populateInstrumentParameters_handles_two_fitting_functions_sharing_parameter_name() {
    // Regression test for the IDF parse bug: two functions on the same component declaring the
    // same parameter short name (e.g. Bk2BkExpConvPV:Gamma and IkedaCarpenterPV:Gamma) used to
    // collide in the IDF cache; the fix function-qualifies the cache key, while the runtime
    // ParameterInfo still stores entries under the short name "Gamma".
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);

    const auto comp = inst->getChild(0).get();
    auto makeXMLParam = [&](const std::string &fittingFunction, const std::string &value) {
      auto interp = std::make_shared<Mantid::Kernel::Interpolation>();
      std::string penaltyFactor;
      // populateWithParameter indexes m_constraint at [0] and [1]; mirror the IDF parser, which
      // always passes a 2-element vector.
      std::vector<std::string> constraint(2, "");
      return std::make_shared<XMLInstrumentParameter>(
          /*logfileID*/ "", /*value*/ value, interp, /*formula*/ "", /*formulaUnit*/ "", /*resultUnit*/ "",
          /*paramName*/ "Gamma", /*type*/ "fitting", /*tie*/ "", constraint, penaltyFactor,
          /*fitFunc*/ fittingFunction, /*extractSingleValueAs*/ "", /*eq*/ "", comp, /*angleConvertConst*/ 1.0,
          /*description*/ "", /*visible*/ "true");
    };

    // Insert into the cache under function-qualified keys, mirroring what InstrumentDefinitionParser
    // now does. The parser fills the cache before the instrument is given to any workspace.
    auto &cache = inst->getLogfileCache();
    cache.insert({{"Bk2BkExpConvPV:Gamma", comp}, makeXMLParam("Bk2BkExpConvPV", "1.5")});
    cache.insert({{"IkedaCarpenterPV:Gamma", comp}, makeXMLParam("IkedaCarpenterPV", "2.5")});
    ExperimentInfo expt;
    expt.setInstrument(inst);

    expt.populateInstrumentParameters();

    auto const &componentInfo = expt.componentInfo();
    auto const &parameterInfo = *componentInfo.sharedParameterInfo();
    auto const compIndex = comp->index();

    // Both entries must be present in the runtime ParameterInfo.
    auto const bk2bk = parameterInfo.getRecursiveFittingParameter(componentInfo, compIndex, "Gamma", "Bk2BkExpConvPV");
    TS_ASSERT(bk2bk);
    TS_ASSERT_EQUALS(bk2bk->value<FitParameter>().getFunction(), "Bk2BkExpConvPV");
    TS_ASSERT_DELTA(bk2bk->value<FitParameter>().getValue(), 1.5, 1e-12);

    auto const ikedaPV =
        parameterInfo.getRecursiveFittingParameter(componentInfo, compIndex, "Gamma", "IkedaCarpenterPV");
    TS_ASSERT(ikedaPV);
    TS_ASSERT_EQUALS(ikedaPV->value<FitParameter>().getFunction(), "IkedaCarpenterPV");
    TS_ASSERT_DELTA(ikedaPV->value<FitParameter>().getValue(), 2.5, 1e-12);

    // Backwards-compat: short-name lookup must still find a fitting parameter (callers like
    // NormaliseByDetector that don't supply a function name should keep working).
    auto const byShortName = componentInfo.parameter(compIndex, "Gamma", "fitting", true);
    TS_ASSERT(byShortName);
    const auto &fp = byShortName->value<FitParameter>();
    TS_ASSERT(fp.getFunction() == "Bk2BkExpConvPV" || fp.getFunction() == "IkedaCarpenterPV");
  }

  void test_logfile_parameters_are_taken_from_the_instrument_by_component_index() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto comp = inst->getChild(0).get();
    inst->getLogfileCache().insert({{"a-double", comp}, makeLogfileParameter("a-double", "1.5", comp)});
    ExperimentInfo expt;
    expt.setInstrument(inst);

    const auto &componentInfo = expt.componentInfo();
    const auto compIndex = comp->index();
    const auto &logfileParameters = componentInfo.logfileParameters();
    TS_ASSERT_EQUALS(logfileParameters.size(), 1);
    TS_ASSERT_EQUALS(logfileParameters.begin()->first, std::make_pair(compIndex, std::string("a-double")));

    expt.populateInstrumentParameters();
    TS_ASSERT_EQUALS(componentInfo.getNumberParameter(compIndex, "a-double", false).at(0), 1.5);
  }

  void test_logfile_parameter_with_missing_log_uses_default() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto comp = inst->getChild(0).get();
    inst->getLogfileCache().insert(
        {{"roty", comp}, makeLogfileParameter("roty", "", comp, "missing_arc", "180.0+value", 90.0)});
    inst->getLogfileCache().insert(
        {{"r-position", comp}, makeLogfileParameter("r-position", "", comp, "missing_lin", "0.5+value", 0.0)});
    inst->getLogfileCache().insert(
        {{"t-position", comp}, makeLogfileParameter("t-position", "", comp, "missing_arc", "", 90.0)});
    ExperimentInfo expt;
    expt.setInstrument(inst);

    expt.populateInstrumentParameters();

    // r = 0.5 at theta = 90 degrees puts the component on the +x axis, turned by 270 degrees about y
    const auto &componentInfo = expt.componentInfo();
    const auto position = componentInfo.position(comp->index());
    TS_ASSERT_DELTA(position.X(), 0.5, 1e-12);
    TS_ASSERT_DELTA(position.Y(), 0.0, 1e-12);
    TS_ASSERT_DELTA(position.Z(), 0.0, 1e-12);
    V3D beam(0, 0, 1);
    componentInfo.rotation(comp->index()).rotate(beam);
    TS_ASSERT_DELTA(beam.X(), -1.0, 1e-12);
    TS_ASSERT_DELTA(beam.Y(), 0.0, 1e-12);
    TS_ASSERT_DELTA(beam.Z(), 0.0, 1e-12);
  }

  void test_logfile_parameter_with_missing_log_and_no_default_is_not_set() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto comp = inst->getChild(0).get();
    for (const std::string name : {"vertical gap", "r-position", "z", "roty"})
      inst->getLogfileCache().insert({{name, comp}, makeLogfileParameter(name, "", comp, "missing_log", "0.5+value")});
    ExperimentInfo expt;
    expt.setInstrument(inst);
    const auto positionBefore = expt.componentInfo().position(comp->index());
    const auto rotationBefore = expt.componentInfo().rotation(comp->index());

    expt.populateInstrumentParameters();

    // reflectometry code relies on the parameter being absent, rather than zero
    const auto &componentInfo = expt.componentInfo();
    TS_ASSERT(componentInfo.getNumberParameter(comp->index(), "vertical gap", false).empty());
    TS_ASSERT_EQUALS(componentInfo.position(comp->index()), positionBefore);
    TS_ASSERT_EQUALS(componentInfo.rotation(comp->index()), rotationBefore);
  }

  void test_logfile_parameter_ignores_default_when_log_present() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto comp = inst->getChild(0).get();
    inst->getLogfileCache().insert(
        {{"a-double", comp}, makeLogfileParameter("a-double", "", comp, "present_log", "180.0+value", 90.0)});
    ExperimentInfo expt;
    expt.setInstrument(inst);
    auto log = std::make_unique<TimeSeriesProperty<double>>("present_log");
    log->addValue("2000-11-30T01:01:01", 10.0);
    expt.mutableRun().addProperty(std::move(log));

    expt.populateInstrumentParameters();

    TS_ASSERT_DELTA(expt.componentInfo().getNumberParameter(comp->index(), "a-double", false).at(0), 190.0, 1e-12);
  }

  void test_logfile_parameters_added_to_one_workspace_are_not_seen_by_another_sharing_its_instrument() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto comp = inst->getChild(0).get();
    ExperimentInfo withParameter;
    withParameter.setInstrument(inst);
    ExperimentInfo without;
    without.setInstrument(inst);
    const auto compIndex = comp->index();

    withParameter.mutableComponentInfo().addLogfileParameter(compIndex, "a-double",
                                                             makeLogfileParameter("a-double", "1.5", comp));
    withParameter.populateInstrumentParameters();
    without.populateInstrumentParameters();

    TS_ASSERT(withParameter.componentInfo().hasParameter(compIndex, "a-double", false));
    TS_ASSERT(!without.componentInfo().hasParameter(compIndex, "a-double", false));
    TS_ASSERT(without.componentInfo().logfileParameters().empty());
    // The instrument itself is untouched, so a workspace given it later does not see the parameter either.
    TS_ASSERT(inst->getLogfileCache().empty());
  }

  void test_logfile_parameters_are_copied_with_the_workspace() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    const auto comp = inst->getChild(0).get();
    ExperimentInfo original;
    original.setInstrument(inst);
    const auto compIndex = comp->index();
    original.mutableComponentInfo().addLogfileParameter(compIndex, "a-double",
                                                        makeLogfileParameter("a-double", "1.5", comp));

    auto const copy = original.cloneExperimentInfo();
    TS_ASSERT_EQUALS(copy->componentInfo().logfileParameters().size(), 1);
    copy->populateInstrumentParameters();
    TS_ASSERT_EQUALS(copy->componentInfo().getNumberParameter(compIndex, "a-double", false).at(0), 1.5);

    // ...and independently: adding to the copy does not add to the original.
    copy->mutableComponentInfo().addLogfileParameter(compIndex, "another-double",
                                                     makeLogfileParameter("another-double", "2.5", comp));
    TS_ASSERT_EQUALS(original.componentInfo().logfileParameters().size(), 1);
  }

  void test_getInstrumentName_NoInstrument() {
    ExperimentInfo expInfo;
    auto inst = expInfo.getInstrument();
    TS_ASSERT(inst->isEmptyInstrument());
    TS_ASSERT(inst->getName().empty())
    TS_ASSERT(expInfo.getInstrumentName().empty());
  }

  void test_getInstrumentName_WithInstrument() {
    std::string instrName = "MyTestInst";
    ExperimentInfo expInfo;
    std::shared_ptr<Instrument> inst1 = std::make_shared<Instrument>();
    inst1->setName(instrName);
    expInfo.setInstrument(inst1);
    TS_ASSERT_EQUALS(expInfo.getInstrumentName(), instrName);
  }

private:
  /// A double-valued logfile parameter with a fixed value, as the instrument definition parser makes them.
  static std::shared_ptr<XMLInstrumentParameter>
  makeLogfileParameter(const std::string &name, const std::string &value, const IComponent *comp,
                       const std::string &logfileID = "", const std::string &eq = "",
                       const std::optional<double> logfileDefault = std::nullopt) {
    std::string penaltyFactor;
    auto parameter = std::make_shared<XMLInstrumentParameter>(
        logfileID, value, std::make_shared<Mantid::Kernel::Interpolation>(), /*formula*/ "", /*formulaUnit*/ "",
        /*resultUnit*/ "", name, /*type*/ "double", /*tie*/ "", std::vector<std::string>(2, ""), penaltyFactor,
        /*fitFunc*/ "", /*extractSingleValueAs*/ "mean", eq, comp, /*angleConvertConst*/ 1.0,
        /*description*/ "", /*visible*/ "true");
    parameter->m_logfileDefault = logfileDefault;
    return parameter;
  }

  void addInstrumentWithParameter(ExperimentInfo &expt, const std::string &name, const std::string &value) {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    expt.setInstrument(inst);
    auto &componentInfo = expt.mutableComponentInfo();
    componentInfo.addString(componentInfo.root(), name, value);
  }

  void addRunWithLog(ExperimentInfo &expt, const std::string &name, const double value) {
    expt.mutableRun().addProperty(name, value);
  }

  ExperimentInfo_sptr createTestInfoWithDirectEModeLog() {
    ExperimentInfo_sptr exptInfo(new ExperimentInfo);
    exptInfo->mutableRun().addProperty("deltaE-mode", std::string("direct"));
    return exptInfo;
  }

  Instrument_sptr addInstrumentWithIndirectEmodeParameter(const ExperimentInfo_sptr &exptInfo) {
    Instrument_sptr inst = addInstrument(exptInfo);
    auto &componentInfo = exptInfo->mutableComponentInfo();
    componentInfo.addString(componentInfo.root(), "deltaE-mode", "indirect");
    return inst;
  }

  Instrument_sptr addInstrument(const ExperimentInfo_sptr &exptInfo) {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    exptInfo->setInstrument(inst);
    return inst;
  }
};

class ExperimentInfoTestPerformance : public CxxTest::TestSuite {
private:
  std::shared_ptr<Mantid::Geometry::Instrument> m_bareInstrument;
  std::shared_ptr<const Mantid::Geometry::Instrument> m_provisionedInstrument;

public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static ExperimentInfoTestPerformance *createSuite() { return new ExperimentInfoTestPerformance(); }
  static void destroySuite(ExperimentInfoTestPerformance *suite) { delete suite; }

  ExperimentInfoTestPerformance() {

    const int nPixels = 1000;
    m_bareInstrument =
        ComponentCreationHelper::createTestInstrumentRectangular(1 /*n banks*/, nPixels, 1 /*sample-bank distance*/);

    ExperimentInfo tmp;
    tmp.setInstrument(m_bareInstrument);
    m_provisionedInstrument = tmp.getInstrument();
  }

  void test_setInstrument_when_instrument_lacks_detectorInfo_and_componentInfo() {
    /*
     * This is similar to what will happen during LoadEmptyInstrument
     */
    ExperimentInfo expInfo;
    expInfo.setInstrument(m_bareInstrument);
  }
  void test_setInstrument_when_new_instrument_is_fully_provisioned() {
    /*
     * This should be the case for any workspaces after they have initially had
     * an instrument
     * set upon them via setInstrument.
     */
    ExperimentInfo expInfo;
    expInfo.setInstrument(m_provisionedInstrument);
  }

  void test_getBoundingBox_once() {
    BoundingBox box;
    m_provisionedInstrument->getBoundingBox(box);
  }

  void test_getBoundingBox_twice() {
    BoundingBox box;
    m_provisionedInstrument->getBoundingBox(box);
  }
};
