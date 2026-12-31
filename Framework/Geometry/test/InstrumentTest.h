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
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ComponentView.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/InstrumentMetadata.h"
#include "MantidGeometry/Instrument/ParameterInfo.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument/XMLInstrumentParameter.h"
#include "MantidKernel/DateAndTime.h"
#include "MantidKernel/EigenConversionHelpers.h"
#include "MantidKernel/Exception.h"
#include <algorithm>
#include <cxxtest/BenchmarkUtil.h>
#include <cxxtest/TestSuite.h>
#include <iterator>
#include <memory>
#include <ranges>

using namespace Mantid;
using namespace Mantid::Kernel;
using namespace Mantid::Geometry;
using ComponentCreationHelper::createMinimalComponent;
using ComponentCreationHelper::createMinimalObjComponent;

class InstrumentTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static InstrumentTest *createSuite() { return new InstrumentTest(); }
  static void destroySuite(InstrumentTest *suite) { delete suite; }

  InstrumentTest() {
    instrument.setName("TestInst");
    ObjComponent *source = createMinimalObjComponent("source").release();
    source->setPos(0.0, 0.0, -10.0);
    instrument.add(source);
    instrument.markAsSource(source);
    Component *sample = createMinimalComponent("sample").release();
    instrument.add(sample);
    instrument.markAsSamplePos(sample);
    det = new Detector("det1", 1, nullptr);
    det->setPos(1.0, 0.0, 0.0);
    instrument.add(det);
    instrument.markAsDetector(det);
    det2 = new Detector("det2", 10, nullptr);
    det2->setPos(0.0, 1.0, 0.0);
    instrument.add(det2);
    instrument.markAsDetector(det2);
    det3 = new Detector("det3", 11, nullptr);
    det->setPos(0.0, 0.0, 1.0);
    instrument.add(det3);
    instrument.markAsMonitor(det3);

    // instrument.setDefaultViewAxis("X-");
    instrument.getLogfileCache().insert(
        std::make_pair(std::make_pair("apple", det3), std::shared_ptr<XMLInstrumentParameter>()));
    instrument.getLogfileUnit()["banana"] = "yellow";
  }

  void testType() { TS_ASSERT_EQUALS(instrument.type(), "Instrument"); }

  void testConstructor() {
    Instrument i;
    TS_ASSERT(!i.getSource());
    TS_ASSERT(!i.getSample());
    TS_ASSERT(!i.isParametrized());
    TS_ASSERT_THROWS(i.baseInstrument(), const std::runtime_error &);
    TS_ASSERT_THROWS(i.beamline(), const std::logic_error &);

    Instrument ii("anInstrument");
    TS_ASSERT(!ii.getSource());
    TS_ASSERT(!ii.getSample());
    TS_ASSERT_EQUALS(ii.getName(), "anInstrument");
  }

  void testCopyConstructor() {
    Instrument i = instrument;
    TS_ASSERT_EQUALS(i.getName(), instrument.getName());
    TS_ASSERT_EQUALS(i.nelements(), instrument.nelements());
    TS_ASSERT_EQUALS(i.getLogfileCache(), instrument.getLogfileCache());
    TS_ASSERT_EQUALS(i.getLogfileUnit(), instrument.getLogfileUnit());
    TS_ASSERT_EQUALS(i.getMonitorIDs(), instrument.getMonitorIDs());
    TS_ASSERT_EQUALS(i.getDefaultView(), instrument.getDefaultView());
    TS_ASSERT_EQUALS(i.getDefaultAxis(), instrument.getDefaultAxis());
    // Should not be parameterized - there's a different constructor for that
    TS_ASSERT_THROWS(i.baseInstrument(), const std::runtime_error &);
    TS_ASSERT_THROWS(i.beamline(), const std::logic_error &);
    TS_ASSERT_EQUALS(i.getValidFromDate(), instrument.getValidFromDate());
    TS_ASSERT_EQUALS(i.getValidToDate(), instrument.getValidToDate());

    // Check source and sample copied correctly, but different objects
    TS_ASSERT_EQUALS(i.getSource()->getName(), instrument.getSource()->getName());
    TS_ASSERT_EQUALS(i.getSource()->getPos(), instrument.getSource()->getPos());
    TS_ASSERT_DIFFERS(i.getSource(), instrument.getSource());
    TS_ASSERT_EQUALS(i.getSample()->getName(), instrument.getSample()->getName());
    TS_ASSERT_EQUALS(i.getSample()->getPos(), instrument.getSample()->getPos());
    TS_ASSERT_DIFFERS(i.getSample(), instrument.getSample());

    // Ditto for the detectors
    detid2det_map origMap, copyMap;
    instrument.getDetectors(origMap);
    i.getDetectors(copyMap);
    TS_ASSERT_EQUALS(copyMap.size(), origMap.size());
    for (const auto &[orig, copy] : std::views::zip(origMap, copyMap)) {
      TS_ASSERT_EQUALS(copy.first, orig.first);
      TS_ASSERT_DIFFERS(copy.second.get(), orig.second.get());
      TS_ASSERT_EQUALS(copy.second->getName(), orig.second->getName());
      TS_ASSERT_EQUALS(copy.second->getPos(), orig.second->getPos());
    }
  }

  void testClone() {
    Instrument *instr = new Instrument("Inst");
    instr->setDefaultViewAxis("Y");
    IComponent *inst = instr;
    IComponent *copy(nullptr);
    TS_ASSERT_THROWS_NOTHING(copy = inst->clone());
    TS_ASSERT_DIFFERS(&*copy, &*inst);
    TS_ASSERT_EQUALS(copy->getName(), inst->getName());
    Instrument *copyI = dynamic_cast<Instrument *>(copy);
    TS_ASSERT(copyI);
    TS_ASSERT_EQUALS(instr->getDefaultView(), copyI->getDefaultView());
    TS_ASSERT_EQUALS(instr->getDefaultAxis(), copyI->getDefaultAxis());
    delete instr;
    delete copy;
  }

  void testSource() {
    Instrument i;
    TS_ASSERT(!i.getSource());
    ObjComponent *s = createMinimalObjComponent("").release();
    // Cannot have an unnamed source
    TS_ASSERT_THROWS(i.markAsSource(s), const Exception::InstrumentDefinitionError &);
    s->setName("source");
    TS_ASSERT_THROWS_NOTHING(i.markAsSource(s));
    TS_ASSERT_EQUALS(i.getSource().get(), s);
    ObjComponent *ss = createMinimalObjComponent("source2").release();
    // Trying to add source a second time does nothing
    TS_ASSERT_THROWS_NOTHING(i.markAsSource(ss));
    TS_ASSERT_EQUALS(i.getSource().get(), s);
    delete s;
    delete ss;
  }

  void testSamplePos() {
    Instrument i;
    TS_ASSERT(!i.getSample());
    Component *s = createMinimalComponent("").release();
    // Cannot have an unnamed source
    TS_ASSERT_THROWS(i.markAsSamplePos(s), const Exception::InstrumentDefinitionError &);
    s->setName("sample");
    TS_ASSERT_THROWS_NOTHING(i.markAsSamplePos(s));
    TS_ASSERT_EQUALS(i.getSample().get(), s);
    Component *ss = createMinimalComponent("sample2").release();
    // Trying to add sample a second time does nothing
    TS_ASSERT_THROWS_NOTHING(i.markAsSamplePos(ss));
    TS_ASSERT_EQUALS(i.getSample().get(), s);
    // Try adding a component that supports a shape
    ObjComponent *sss = createMinimalObjComponent("").release();
    TS_ASSERT_THROWS(i.markAsSamplePos(sss), const std::runtime_error &);
    delete s;
    delete ss;
    delete sss;
  }

  void testBeamDirection() { TS_ASSERT_EQUALS(instrument.getBeamDirection(), V3D(0, 0, 1)); }

  void testNumberDetectors() { // THIS MUST BE RUN BEFORE testDetector!!!!!!!
    // that test adds a detector to the instrument
    std::size_t ndets(3);
    TS_ASSERT_EQUALS(instrument.getDetectorIDs(false).size(), ndets);
    TS_ASSERT_EQUALS(instrument.getNumberDetectors(false), ndets);
    TS_ASSERT_EQUALS(instrument.getNumberDetectors(true),
                     ndets - 1); // skipMonitors
  }

  void testDetector() {
    TS_ASSERT_THROWS(instrument.getDetector(0), const Exception::NotFoundError &);
    TS_ASSERT_EQUALS(instrument.getDetector(1).get(), det);
    TS_ASSERT_THROWS(instrument.getDetector(2), const Exception::NotFoundError &);
    Detector *d = new Detector("det", 2, nullptr);
    TS_ASSERT_THROWS_NOTHING(instrument.markAsDetector(d));
    TS_ASSERT_EQUALS(instrument.getDetector(2).get(), d);
    delete d;
  }

  void testRemoveDetector() {
    Instrument i;
    Detector *d = new Detector("det", 1, &i);
    TS_ASSERT_THROWS_NOTHING(i.markAsDetector(d));
    TS_ASSERT_EQUALS(i.getDetector(1).get(), d);
    // Next 2 lines demonstrate what can happen if detector cache and
    // CompAssembly tree are inconsistent
    // Unfortunately, the way things were written means that this can happen
    TS_ASSERT_THROWS(i.removeDetector(d), const std::runtime_error &);
    TS_ASSERT_THROWS(i.getDetector(1), const Exception::NotFoundError &);
    // Now make the 2 calls necessary to do it properly
    TS_ASSERT_THROWS_NOTHING(i.add(d));
    TS_ASSERT_THROWS_NOTHING(i.markAsDetector(d));
    TS_ASSERT_EQUALS(i.getDetectorIDs(false).size(), 1);
    TS_ASSERT_EQUALS(i.nelements(), 1);
    TS_ASSERT_THROWS_NOTHING(i.removeDetector(d));
    TS_ASSERT_THROWS(i.getDetector(1), const Exception::NotFoundError &);
    TS_ASSERT_EQUALS(i.nelements(), 0);

    // Now check it does the right thing for a monitor as well
    Detector *m = new Detector("mon", 1, &i);
    TS_ASSERT_THROWS_NOTHING(i.add(m));
    TS_ASSERT_THROWS_NOTHING(i.markAsMonitor(m));
    TS_ASSERT_EQUALS(i.getMonitorIDs().size(), 1);
    TS_ASSERT_THROWS_NOTHING(i.removeDetector(m));
    TS_ASSERT(i.getMonitorIDs().empty());
    TS_ASSERT(i.getDetectorIDs(false).empty());
  }

  void testRemoveDetectorIncomplete() {
    Instrument i;
    Detector *d = new Detector("det", 1, &i);
    TS_ASSERT_THROWS_NOTHING(i.add(d));
    TS_ASSERT_THROWS_NOTHING(i.markAsDetector(d));
    TS_ASSERT_EQUALS(i.getDetector(1).get(), d);
    TS_ASSERT_EQUALS(i.getDetectorIDs(false).size(), 1);
    TS_ASSERT_EQUALS(i.nelements(), 1);
    // Remove the detector incomplete; verify Instrument is set to unfinalized state
    TS_ASSERT_THROWS_NOTHING(i.removeDetectorIncomplete(d));
    TS_ASSERT_THROWS(i.getDetector(1), std::runtime_error const &);
    // NOTE: getDetectorIDs will still return the ID, and nelements will still return 1, until the instrument is
    // finalized Finalize the instrument; ensure the detector is gone
    TS_ASSERT_THROWS_NOTHING(i.removeDetectorFinalize());
    TS_ASSERT_THROWS(i.getDetector(1), Exception::NotFoundError const &);
    TS_ASSERT(i.getDetectorIDs(false).empty());
    // NOTE removeDetectorFinalize does not change the CompAssembly tree, so still one element
    // This is because removeDetectorIncomplete is used when entire banks are being deleted,
    // which will have the effect of removing all form the component tree in bulk.
    TS_ASSERT_EQUALS(i.nelements(), 1);
  }

  void test_GetDetectors_With_All_Valid_IDs() {
    const size_t ndets(3);
    std::vector<detid_t> detIDs(ndets);
    detIDs[0] = 1;
    detIDs[1] = 10;
    detIDs[2] = 11;

    std::vector<IDetector_const_sptr> dets;
    TS_ASSERT_THROWS_NOTHING(dets = instrument.getDetectors(detIDs));
    TS_ASSERT_EQUALS(dets.size(), ndets);
    for (size_t i = 0; i < ndets; ++i) {
      TS_ASSERT_EQUALS(dets[i]->getID(), detIDs[i]);
    }
  }

  void test_GetDetectors_Throws_With_Invalid_IDs() {
    std::set<detid_t> detIDs{10000};

    std::vector<IDetector_const_sptr> dets;
    TS_ASSERT_THROWS(dets = instrument.getDetectors(detIDs), const Kernel::Exception::NotFoundError &);
  }

  void testCasts() {
    Instrument *i = new Instrument;
    TS_ASSERT(dynamic_cast<CompAssembly *>(i));
    TS_ASSERT(dynamic_cast<Component *>(i));
    delete i;
  }

  void testIDs() {
    ComponentID id1 = det->getComponentID();
    TS_ASSERT_EQUALS(det->getName(), instrument.getComponentByID(id1)->getName());

    ComponentID id2 = det2->getComponentID();
    TS_ASSERT_EQUALS(det2->getName(), instrument.getComponentByID(id2)->getName());

    ComponentID id3 = det3->getComponentID();
    TS_ASSERT_EQUALS(det3->getName(), instrument.getComponentByID(id3)->getName());
  }

  void testGetByName() {
    Instrument *i = new Instrument;
    i->setName("TestInstrument");

    CompAssembly *bank = new CompAssembly("bank");
    bank->setPos(1., 0, 1.);
    Quat q(0.9, 0, 0, 0.2);
    q.normalize();
    bank->setRot(q);
    i->add(bank);

    Detector *det = new Detector("det1", 1, nullptr);
    det->setPos(1.0, 0.0, 0.0);
    bank->add(det);
    i->markAsDetector(det);

    // Instrument name
    TS_ASSERT(i->getComponentByName("TestInstrument").get());
    // Bank
    TS_ASSERT(i->getComponentByName("bank").get());
    // Det 1
    TS_ASSERT(i->getComponentByName("det1").get());
    // Whole path
    TS_ASSERT(i->getComponentByName("TestInstrument/bank/det1").get());
    // Path with 'bank' skipped
    TS_ASSERT(i->getComponentByName("TestInstrument/det1").get());
    // Path starting from 'bank'
    TS_ASSERT(i->getComponentByName("bank/det1").get());

    delete i;
  }

  void test_getDetectorsInBank() {
    // 5 banks with 6x6 pixels in them.
    Instrument_const_sptr inst = ComponentCreationHelper::createTestInstrumentRectangular(5, 6);
    std::vector<IDetector_const_sptr> dets;
    inst->getDetectorsInBank(dets, "bank2");
    TS_ASSERT_EQUALS(dets.size(), 36);
    TS_ASSERT_EQUALS(dets[0]->getID(), 36 * 2);
  }

  void test_getDetectorsInBank2() {
    // 5 banks with 9 pixels each
    Instrument_const_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(5);
    std::vector<IDetector_const_sptr> dets;
    inst->getDetectorsInBank(dets, "bank2");
    TS_ASSERT_EQUALS(dets.size(), 9);
  }

  void test_getDetectorsInBank_throwsIfBankNotFound() {
    Instrument_const_sptr inst = ComponentCreationHelper::createTestInstrumentRectangular(5, 6);
    std::vector<IDetector_const_sptr> dets;
    TS_ASSERT_THROWS(inst->getDetectorsInBank(dets, "bank_in_the_dark_side"), const Exception::NotFoundError &)
  }

  void test_getDetectors() {
    // 5 banks with 6x6 pixels in them.
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentRectangular(5, 6);
    detid2det_map dets;
    inst->getDetectors(dets);
    TS_ASSERT_EQUALS(dets.size(), 36 * 5);
  }

  void test_getDetectorIDs() {
    // 5 banks with 6x6 pixels in them.
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentRectangular(5, 6);
    std::vector<detid_t> dets;
    dets = inst->getDetectorIDs();
    TS_ASSERT_EQUALS(dets.size(), 36 * 5);

    TS_ASSERT_EQUALS(inst->getNumberDetectors(false), 5 * 6 * 6);
    TS_ASSERT_EQUALS(inst->getNumberDetectors(true), 5 * 6 * 6); // skipMonitors
  }

  void test_getValidFromDate() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentRectangular(5, 6);
    Types::Core::DateAndTime validFrom("1900-01-31T23:59:59");
    Types::Core::DateAndTime validTo("2100-01-31 23:59:59");
    inst->setValidFromDate(validFrom);
    inst->setValidToDate(validTo);
    TS_ASSERT_EQUALS(inst->getValidFromDate(), validFrom);
    TS_ASSERT_EQUALS(inst->getValidToDate(), validTo);
    // Try the parametrized copy constructor
    Instrument const inst2(inst, inst->makeOwnedBeamline());
    TS_ASSERT_EQUALS(inst2.getValidFromDate(), validFrom);
    TS_ASSERT_EQUALS(inst2.getValidToDate(), validTo);
  }

  void test_getMinMaxDetectorIDs() {
    detid_t min = 0;
    detid_t max = 0;
    TS_ASSERT_THROWS_NOTHING(instrument.getMinMaxDetectorIDs(min, max));
    TS_ASSERT_EQUALS(min, 1);
    TS_ASSERT_EQUALS(max, 11);
  }

  void test_default_view() {
    Instrument i;
    TS_ASSERT_EQUALS(i.getDefaultView(), "3D");
    TS_ASSERT_EQUALS(i.getDefaultAxis(), "Z+");

    i.setDefaultView("CYLINDRICAL_Y");
    TS_ASSERT_EQUALS(i.getDefaultView(), "CYLINDRICAL_Y");
    i.setDefaultView("spherical_y");
    TS_ASSERT_EQUALS(i.getDefaultView(), "SPHERICAL_Y");
    i.setDefaultView("inside-out");
    TS_ASSERT_EQUALS(i.getDefaultView(), "3D");
  }

  void testContainsRectDetectors() {
    Instrument_sptr instrFull = ComponentCreationHelper::createTestInstrumentRectangular(5, 3);

    TS_ASSERT_EQUALS(instrFull->containsRectDetectors(), Instrument::ContainsState::Full);

    auto builder = ComponentCreationHelper::rectangularInstrumentBuilder(5, 3);
    // Add some non-rectangular component
    builder.addComponent(rootNode, "Component");
    Instrument_sptr instrPartial = ComponentCreationHelper::instrumentFrom(builder);

    TS_ASSERT_EQUALS(instrPartial->containsRectDetectors(), Instrument::ContainsState::Partial);

    Instrument_sptr instrNone = ComponentCreationHelper::createTestInstrumentCylindrical(5);

    TS_ASSERT_EQUALS(instrNone->containsRectDetectors(), Instrument::ContainsState::None);
  }

  void testContainsRectDetectorsRecursive() {
    auto builder = rectangularInstrumentBuilderWithNestedBanks();

    TS_ASSERT_EQUALS(ComponentCreationHelper::instrumentFrom(builder)->containsRectDetectors(),
                     Instrument::ContainsState::Full);

    builder.addComponent(rootNode, "Component");

    TS_ASSERT_EQUALS(ComponentCreationHelper::instrumentFrom(builder)->containsRectDetectors(),
                     Instrument::ContainsState::Partial);
  }

  void testContainsRectDetectorsIgnoresSlits() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3);
    instr->add(createMinimalObjComponent("slit1").release());
    instr->add(createMinimalObjComponent("slitA").release());
    TS_ASSERT_EQUALS(instr->containsRectDetectors(), Instrument::ContainsState::Full);
  }

  void testContainsRectDetectorsWithMisnamedSlit() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3);
    // Slits are identified by the first 4 letters being "slit"; check it works ok with fewer letters than this.
    instr->add(createMinimalObjComponent("sli").release());
    // If it's not identified as a slit, it will count as a non-rectangular
    TS_ASSERT_EQUALS(instr->containsRectDetectors(), Instrument::ContainsState::Partial);
  }

  void testContainsRectDetectorsIgnoresSupermirrors() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3);
    instr->add(createMinimalObjComponent("supermirror").release());
    TS_ASSERT_EQUALS(instr->containsRectDetectors(), Instrument::ContainsState::Full);
  }

  void testContainsRectDetectorsWithMisnamedSupermirror() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3);
    // We currently look for an exact match on the text "supermirror"
    instr->add(createMinimalObjComponent("supermirror1").release());
    // If it's not identified as a supermirror it will count as non-rectangular
    TS_ASSERT_EQUALS(instr->containsRectDetectors(), Instrument::ContainsState::Partial);
  }

  void testContainsRectDetectorsIgnoresMonitors() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3, 0.008, 5.0, true);
    TS_ASSERT_EQUALS(instr->containsRectDetectors(), Instrument::ContainsState::Full);
  }

  void testFindRectDetectors() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3);

    std::vector<RectangularDetector_const_sptr> expectedDetectors{
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(0)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(1)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(2)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(3)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(4))};
    TS_ASSERT_EQUALS(instr->findRectDetectors(), expectedDetectors);

    // With some non-rectangular component added
    auto builder = ComponentCreationHelper::rectangularInstrumentBuilder(5, 3);
    builder.addComponent(rootNode, "Component");
    TS_ASSERT_EQUALS(namesOf(ComponentCreationHelper::instrumentFrom(builder)->findRectDetectors()),
                     namesOf(expectedDetectors));

    Instrument_sptr instrNone = ComponentCreationHelper::createTestInstrumentCylindrical(5);

    std::vector<RectangularDetector_const_sptr> expected{};
    TS_ASSERT_EQUALS(instrNone->findRectDetectors(), expected);
  }

  void testFindRectDetectorsRecursive() {
    auto builder = rectangularInstrumentBuilderWithNestedBanks();
    Instrument_sptr instr = ComponentCreationHelper::instrumentFrom(builder);

    std::vector<std::string> const expectedNames{"bank1", "bank2",           "bank3",          "bank4",
                                                 "bank5", "Rect Detector 1", "Rect Detector 2"};
    TS_ASSERT_EQUALS(instr->findRectDetectors().size(), 7);
    TS_ASSERT_EQUALS(namesOf(instr->findRectDetectors()), expectedNames);

    builder.addComponent(rootNode, "Component");
    instr = ComponentCreationHelper::instrumentFrom(builder);

    TS_ASSERT_EQUALS(instr->findRectDetectors().size(), 7);
    TS_ASSERT_EQUALS(namesOf(instr->findRectDetectors()), expectedNames);
  }

  void testFindRectDetectorsIgnoresSlits() { checkFindRectDetectorsIgnoresIrrelevantComponents({"slit1", "slitA"}); }

  void testFindRectDetectorsWithMisnamedSlit() {
    // Slits are identified by the first 4 letters being "slit"; check it works ok with fewer letters than this.
    checkFindRectDetectorsIgnoresIrrelevantComponents({"sli"});
  }

  void testFindRectDetectorsIgnoresSupermirrors() {
    checkFindRectDetectorsIgnoresIrrelevantComponents({"supermirror"});
  }

  void testFindRectDetectorsWithMisnamedSupermirror() {
    // We currently look for an exact match on the text "supermirror"
    checkFindRectDetectorsIgnoresIrrelevantComponents({"supermirror1"});
  }

  void testFindRectDetectorsIgnoresMonitors() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3, 0.008, 5.0, true);
    std::vector<RectangularDetector_const_sptr> expectedDetectors{
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(0)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(1)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(2)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(3)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(4))};
    TS_ASSERT_EQUALS(instr->findRectDetectors(), expectedDetectors);
  }

  void test_component_index_is_set_when_the_beamline_is_cached() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(2, 2);
    auto const [componentInfo, detectorInfo] = instrument->makeBaseBeamline();

    auto const bank = instrument->getComponentByName("bank2");
    TS_ASSERT_EQUALS(componentInfo->name(bank->index()), "bank2");
    auto const detector = instrument->getDetector(detectorInfo->detectorIDs()[1]);
    TS_ASSERT_EQUALS(detector->index(), 1);

    // A parametrized component has the index of its base component
    auto const parametrized = std::make_shared<Instrument>(instrument, instrument->makeOwnedBeamline());
    TS_ASSERT_EQUALS(parametrized->getComponentByName("bank2")->index(), bank->index());
    TS_ASSERT_EQUALS(parametrized->getDetector(detectorInfo->detectorIDs()[1])->index(), 1);
  }

  void test_owned_beamline_has_the_same_base_and_only_this_instruments_logfile_parameters() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(2, 2);
    auto const [baseComponentInfo, baseDetectorInfo] = instrument->makeBaseBeamline();
    auto const bank = instrument->getComponentByName("bank1");
    instrument->getLogfileCache().emplace(std::make_pair("own", bank.get()), nullptr);
    // A logfile parameter of a component of another instrument has no index in this one's beamline
    auto const other = ComponentCreationHelper::createTestInstrumentRectangular2(2, 2);
    instrument->getLogfileCache().emplace(std::make_pair("other", other->getComponentByName("bank1").get()), nullptr);

    auto const beamline = instrument->makeOwnedBeamline();
    TS_ASSERT(beamline->writable);
    TS_ASSERT(beamline->componentInfo->hasSameBase(*baseComponentInfo));
    TS_ASSERT(beamline->componentInfo->sharedParameterInfo()->empty());
    auto const &logfileParameters = beamline->componentInfo->sharedParameterInfo()->logfileParameters();
    TS_ASSERT_EQUALS(logfileParameters.size(), 1);
    TS_ASSERT_EQUALS(logfileParameters.count({bank->index(), "own"}), 1);
  }

  void test_owned_beamline_keeps_a_logfile_parameter_of_a_component_without_a_shape() {
    // A component without a shape is held in a tree made from a beamline as a view of that beamline
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const sample = builder.addComponent(root, "sample", V3D(0, 0, 0));
    builder.setSample(sample);
    std::string penaltyFactor;
    auto const parameter = std::make_shared<XMLInstrumentParameter>(
        /*logfileID*/ "log", /*value*/ "", std::make_shared<Mantid::Kernel::Interpolation>(), /*formula*/ "",
        /*formulaUnit*/ "", /*resultUnit*/ "", /*paramName*/ "height", /*type*/ "double", /*tie*/ "",
        std::vector<std::string>(2, ""), penaltyFactor, /*fitFunc*/ "", /*extractSingleValueAs*/ "", /*eq*/ "",
        /*comp*/ nullptr, /*angleConvertConst*/ 1.0, /*description*/ "", /*visible*/ "true");
    builder.addLogfileParameter(sample, "height", parameter);
    auto const instrument = ComponentCreationHelper::instrumentFrom(builder);
    TS_ASSERT(std::dynamic_pointer_cast<ComponentView const>(instrument->getSample()));

    auto const beamline = instrument->makeOwnedBeamline();
    auto const &logfileParameters = beamline->componentInfo->sharedParameterInfo()->logfileParameters();
    TS_ASSERT_EQUALS(logfileParameters.size(), 1);
    TS_ASSERT_EQUALS(logfileParameters.count({beamline->componentInfo->sample(), "height"}), 1);
  }

  void test_owned_beamlines_do_not_share_parameters() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(1, 2);
    auto const first = instrument->makeOwnedBeamline();
    auto const second = instrument->makeOwnedBeamline();
    auto const root = first->componentInfo->root();
    first->mutableComponentInfo().addDouble(root, "a", 1.0);

    TS_ASSERT(first->componentInfo->hasParameter(root, "a"));
    TS_ASSERT(!second->componentInfo->hasParameter(root, "a"));
  }

  void test_cloneBeamline_copies_the_parameters_deeply() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(1, 2);
    auto const source = instrument->makeOwnedBeamline();
    auto const root = source->componentInfo->root();
    source->mutableComponentInfo().addDouble(root, "a", 1.0);

    auto const clone = instrument->cloneBeamline(*source);
    TS_ASSERT(clone->writable);
    TS_ASSERT_EQUALS(clone->metadata, source->metadata);
    TS_ASSERT_EQUALS(clone->componentInfo->getNumberParameter(root, "a").at(0), 1.0);
    // A write through either is not seen by the other
    clone->mutableComponentInfo().addDouble(root, "a", 2.0);
    clone->mutableComponentInfo().addDouble(root, "b", 3.0);
    TS_ASSERT_EQUALS(source->componentInfo->getNumberParameter(root, "a").at(0), 1.0);
    TS_ASSERT(!source->componentInfo->hasParameter(root, "b"));
  }

  void test_physical_instrument_carries_no_parameters_of_the_neutronic_instrument() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    instrument->setPhysicalInstrument(std::make_unique<Instrument>(*instrument));
    auto const beamline = instrument->makeOwnedBeamline();
    auto &componentInfo = beamline->mutableComponentInfo();
    componentInfo.addDouble(componentInfo.root(), "P", 1.5);
    componentInfo.addInt(instrument->getChild(0)->index(), "Q", 2);

    TS_ASSERT(beamline->metadata->hasPhysicalInstrument());
    auto const &physicalComponentInfo = beamline->metadata->physicalComponentInfo();
    for (size_t index = 0; index < physicalComponentInfo.size(); ++index) {
      TS_ASSERT(physicalComponentInfo.parameters(index).empty());
    }
    TS_ASSERT_EQUALS(componentInfo.getNumberParameter(componentInfo.root(), "P", false), std::vector<double>{1.5});

    // The parametrized instrument's physical instrument is a view of the physical beamline
    Instrument const parametrized(instrument, beamline);
    auto const physical = parametrized.getPhysicalInstrument();
    TS_ASSERT(physical);
    TS_ASSERT(physical->isParametrized());
    TS_ASSERT_EQUALS(physical->beamline().componentInfo.get(), &physicalComponentInfo);
    TS_ASSERT(!physical->hasParameter("P"));
  }

  void test_makeOwnedBeamline_and_cloneBeamline_need_the_base_instrument() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(1, 2);
    auto const beamline = instrument->makeOwnedBeamline();
    Instrument const parametrized(instrument, beamline);

    TS_ASSERT_THROWS(parametrized.makeOwnedBeamline(), const std::logic_error &);
    TS_ASSERT_THROWS(parametrized.cloneBeamline(*beamline), const std::logic_error &);
  }

  void test_ignored_mark_as_source_keeps_the_cached_beamline() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(2, 2);
    auto const [componentInfo, detectorInfo] = instrument->makeBaseBeamline();
    // The source is already marked, so this is ignored
    instrument->markAsSource(instrument->getSource().get());
    TS_ASSERT(instrument->makeBaseBeamline().first->hasSameBase(*componentInfo));
  }

  void test_detectorIndex() {
    auto i = ComponentCreationHelper::createTestInstrumentRectangular(1, 2);
    TS_ASSERT_EQUALS(i->detectorIndex(4), 0);
    TS_ASSERT_EQUALS(i->detectorIndex(5), 1);
    TS_ASSERT_EQUALS(i->detectorIndex(6), 2);
    TS_ASSERT_EQUALS(i->detectorIndex(7), 3);
  }

  void test_legacyParameters() {
    const auto &baseInstrument = ComponentCreationHelper::createTestInstrumentCylindrical(3);
    const auto bank1 = baseInstrument->getComponentByName("bank1");
    const auto bank2 = baseInstrument->getComponentByName("bank2");
    const auto bank3 = baseInstrument->getComponentByName("bank3");
    const V3D bankOffset{0.1, 0.2, 0.3};
    const V3D bankEpsilon{5e-10, 5e-10, 5e-10};
    const V3D bankAxis{0, 0, 1};
    const Quat bankRot(90.0, bankAxis);
    const V3D bankScale{1, 2, 3};
    auto const beamline = baseInstrument->makeOwnedBeamline();
    auto const instr = std::make_shared<Instrument>(baseInstrument, beamline);
    auto &detInfo = beamline->mutableDetectorInfo();
    auto &compInfo = beamline->mutableComponentInfo();
    // The instrument is at the origin, unrotated, so absolute and relative bank positions coincide
    auto const bank1Index = bank1->index();
    auto const bank2Index = bank2->index();
    auto const bank3Index = bank3->index();
    compInfo.setPosition(bank1Index, bankOffset);
    compInfo.setPosition(bank2Index, bankEpsilon);
    compInfo.setRotation(bank3Index, bankRot);
    compInfo.setScaleFactor(bank3Index, bankScale);

    // bank 1
    TS_ASSERT(toVector3d(detInfo.position(0)).isApprox(toVector3d(bankOffset + V3D{-0.008, -0.0002, 0.0}), 1e-12));
    TS_ASSERT(toVector3d(detInfo.position(2)).isApprox(toVector3d(bankOffset + V3D{0.008, -0.0002, 0.0}), 1e-12));
    // bank 2
    TS_ASSERT(toVector3d(detInfo.position(9)).isApprox(toVector3d(bankEpsilon + V3D{-0.008, -0.0002, 0.0}), 1e-12));
    // bank 3
    TS_ASSERT(toVector3d(detInfo.position(18)).isApprox(Eigen::Vector3d(0.0002, -0.008, 15.0), 1e-12));
    TS_ASSERT_EQUALS(compInfo.scaleFactor(bank3Index), bankScale);

    const V3D detOffset{0.2, 0.3, 0.4};
    const V3D detEpsilon{5e-10, 5e-10, 5e-10};
    const V3D detAxis{0.2, 0.4, 13.3};
    const Quat detRot(42.0, detAxis);
    const Quat detRotEps(1e-11, detAxis);

    detInfo.setPosition(0, detInfo.position(0) + detOffset);
    detInfo.setRotation(18, detRot * detInfo.rotation(18));
    // Shifts/rotations by epsilon below tolerance, should not generate
    // parameter from this:
    detInfo.setPosition(1, detInfo.position(1) + detEpsilon);
    detInfo.setPosition(9, detInfo.position(9) + detEpsilon);
    detInfo.setRotation(19, detRotEps * detInfo.rotation(19));
    // Set a new scale factor
    const V3D newScaleFactor{2, 2, 2};
    compInfo.setScaleFactor(bank3Index, newScaleFactor);

    // Positions, rotations and scale factors are not stored as parameters
    TS_ASSERT(compInfo.sharedParameterInfo()->empty());

    const auto legacy = instr->legacyParameters();
    // 3 bank parameters + 2 det parameters + 1 scale parameter. The shifts by epsilon, of detectors 1 and 9 and the
    // rotation of detector 19, are below tolerance and give none.
    TS_ASSERT_EQUALS(legacy.size(), 6);
    // Bank positions and rotations, relative to the instrument. Epsilon in a bank is preserved.
    TS_ASSERT_EQUALS(legacyValue<V3D>(legacy, bank1Index, ParameterInfo::pos()), bankOffset);
    TS_ASSERT_EQUALS(legacyValue<V3D>(legacy, bank2Index, ParameterInfo::pos()), bankEpsilon);
    TS_ASSERT(
        toQuaterniond(legacyValue<Quat>(legacy, bank3Index, ParameterInfo::rot())).isApprox(toQuaterniond(bankRot)));
    TS_ASSERT(toVector3d(legacyValue<V3D>(legacy, bank3Index, ParameterInfo::scale()))
                  .isApprox(toVector3d(newScaleFactor), 1e-10));
    // Detector positions and rotations, relative to their banks
    TS_ASSERT(toVector3d(legacyValue<V3D>(legacy, 0, ParameterInfo::pos()))
                  .isApprox(toVector3d(V3D(-0.008, -0.0002, 0.0) + detOffset), 1e-12));
    auto bankRotInverse = bankRot;
    bankRotInverse.inverse();
    TS_ASSERT(toQuaterniond(legacyValue<Quat>(legacy, 18, ParameterInfo::rot()))
                  .isApprox(toQuaterniond(bankRotInverse * detRot * bankRot), 1e-10));
  }

  void test_legacyParameters_needs_a_parametrized_instrument() {
    auto const baseInstrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    TS_ASSERT_THROWS(baseInstrument->legacyParameters(), const std::runtime_error &);
  }

  void test_legacyParameters_include_the_stored_parameters() {
    auto const baseInstrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const beamline = baseInstrument->makeOwnedBeamline();
    auto const instr = std::make_shared<Instrument>(baseInstrument, beamline);
    auto const bankIndex = baseInstrument->getComponentByName("bank1")->index();
    beamline->mutableComponentInfo().addDouble(bankIndex, "a_double", 1.5);
    beamline->mutableDetectorInfo().setMasked(0, true);

    auto const legacy = instr->legacyParameters();
    TS_ASSERT_EQUALS(legacy.size(), 2);
    TS_ASSERT_EQUALS(legacyValue<double>(legacy, bankIndex, "a_double"), 1.5);
    TS_ASSERT(legacyValue<bool>(legacy, 0, "masked"));
    // The stored parameters are copied, not changed
    TS_ASSERT_EQUALS(beamline->componentInfo->sharedParameterInfo()->size(), 1);
  }

  void test_legacyParameters_scaled_RectangularDetector() {
    const auto &baseInstrument = ComponentCreationHelper::createTestInstrumentRectangular(1, 2);
    const auto bank1 = baseInstrument->getComponentByName("bank1");
    double scalex = 1.7;
    double scaley = 1.3;

    auto const beamline = baseInstrument->makeOwnedBeamline();
    auto const instr = std::make_shared<Instrument>(baseInstrument, beamline);
    auto &detInfo = beamline->mutableDetectorInfo();
    auto &compInfo = beamline->mutableComponentInfo();
    compInfo.addDouble(bank1->index(), "scalex", scalex);
    compInfo.addDouble(bank1->index(), "scaley", scaley);
    // Scale the pixel positions as ExperimentInfo does for these parameters. The bank is centred on the beam axis.
    for (size_t i = 0; i < detInfo.size(); ++i) {
      auto const position = detInfo.position(i);
      detInfo.setPosition(i, V3D(position.X() * scalex, position.Y() * scaley, position.Z()));
    }

    // bank 1
    double pitch = 0.008;
    TS_ASSERT(toVector3d(detInfo.position(0)).isApprox(toVector3d(V3D{0.0, 0.0, 5.0}), 1e-12));
    TS_ASSERT(toVector3d(detInfo.position(1)).isApprox(toVector3d(V3D{0.0, scaley * pitch, 5.0}), 1e-12));
    TS_ASSERT(toVector3d(detInfo.position(2)).isApprox(toVector3d(V3D{scalex * pitch, 0.0, 5.0}), 1e-12));
    TS_ASSERT(toVector3d(detInfo.position(3)).isApprox(toVector3d(V3D{scalex * pitch, scaley * pitch, 5.0}), 1e-12));

    const V3D detOffset{0.2, 0.3, 0.4};
    const V3D detEpsilon{5e-10, 5e-10, 5e-10};

    detInfo.setPosition(2, detInfo.position(2) + detEpsilon);
    // 2 bank parameters, det pos/rot is in DetectorInfo
    TS_ASSERT_EQUALS(compInfo.sharedParameterInfo()->size(), 2);

    const auto legacy = instr->legacyParameters();

    // Legacy instrument does not support position parameters for
    // GridDetectorPixel (parameters ignored by
    // GridDetectorPixel::getRelativePos), so we cannot support this.
    detInfo.setPosition(3, detInfo.position(3) + detOffset);
    TS_ASSERT_THROWS(instr->legacyParameters(), const std::runtime_error &);

    // 2 bank parameters + 0 det parameters: the scaled pixels are where the scale factors put them
    TS_ASSERT_EQUALS(legacy.size(), 2);
    auto const bank1Index = bank1->index();
    TS_ASSERT_EQUALS(legacyValue<double>(legacy, bank1Index, "scalex"), scalex);
    TS_ASSERT_EQUALS(legacyValue<double>(legacy, bank1Index, "scaley"), scaley);
  }

  void test_empty_Instrument() {
    Instrument emptyInstrument{};
    TS_ASSERT(emptyInstrument.isEmptyInstrument());
  }

  void test_not_empty_Instrument() {

    Instrument instrument{};
    TS_ASSERT(instrument.isEmptyInstrument());
    instrument.add(new CompAssembly{});
    TS_ASSERT(!instrument.isEmptyInstrument());
  }

  void test_duplicate_detectors_throw_via_mark_as_detector() {

    // Create a very basic instrument to visit
    auto instrument =
        ComponentCreationHelper::createMinimalInstrument(V3D(0, 0, 0) /*source pos*/, V3D(10, 0, 0) /*sample pos*/
                                                         ,
                                                         V3D(11, 0, 0) /*detector position*/);

    // Create an add a duplicate detector
    Detector *det = new Detector("invalid_detector", 1 /*DUPLICATE detector id*/, nullptr);
    instrument->add(det);
    TSM_ASSERT_THROWS("Duplicate ID, should throw", instrument->markAsDetector(det), std::runtime_error &);
  }

  void test_duplicate_detectors_throw_via_mark_as_detector_finalize() {

    // Create a very basic instrument to visit
    auto instrument =
        ComponentCreationHelper::createMinimalInstrument(V3D(0, 0, 0) /*source pos*/, V3D(10, 0, 0) /*sample pos*/
                                                         ,
                                                         V3D(11, 0, 0) /*detector position*/);

    // Create an add a duplicate detector
    Detector *det = new Detector("invalid_detector", 1 /*DUPLICATE detector id*/, nullptr);
    instrument->add(det);
    instrument->markAsDetectorIncomplete(det);
    TSM_ASSERT_THROWS("Duplicate ID, should throw", instrument->markAsDetectorFinalize(), std::runtime_error &);
  }

  void test_getMemorySize_nonzero() { TS_ASSERT_LESS_THAN(size_t{0}, instrument.getMemorySize()); }

  void test_getMemorySize_scales_with_instrument_size() {
    auto small = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto medium = ComponentCreationHelper::createTestInstrumentCylindrical(5);
    auto large = ComponentCreationHelper::createTestInstrumentCylindrical(10);
    // check the the memory size increases with the number of detectors
    TS_ASSERT_LESS_THAN(small->getMemorySize(), medium->getMemorySize());
    TS_ASSERT_LESS_THAN(medium->getMemorySize(), large->getMemorySize());
  }

  void test_getMemorySize_parametrized_larger_than_base() {
    auto base = ComponentCreationHelper::createTestInstrumentCylindrical(5);
    auto const parametrized = std::make_shared<Instrument>(base, base->makeOwnedBeamline());
    TS_ASSERT_LESS_THAN(base->getMemorySize(), parametrized->getMemorySize());
  }

private:
  /// The root of the instrument ComponentCreationHelper::rectangularInstrumentBuilder describes
  static constexpr BeamlineBuilder::Node rootNode = 0;

  /// The test rectangular instrument, plus an assembly holding a rectangular bank and an assembly holding another
  static BeamlineBuilder rectangularInstrumentBuilderWithNestedBanks() {
    auto builder = ComponentCreationHelper::rectangularInstrumentBuilder(5, 3);
    auto const assembly1 = builder.addAssembly(rootNode, "Assembly 1");
    ComponentCreationHelper::addRectangularBank(builder, assembly1, 1000, 3, 0.008, "Rect Detector 1", V3D(), Quat());
    auto const assembly2 = builder.addAssembly(assembly1, "Assembly 2");
    ComponentCreationHelper::addRectangularBank(builder, assembly2, 2000, 3, 0.008, "Rect Detector 2", V3D(), Quat());
    return builder;
  }

  /// The names of the banks, in order: each build of a builder makes new objects, so banks are compared by name
  static std::vector<std::string> namesOf(std::vector<RectangularDetector_const_sptr> const &banks) {
    std::vector<std::string> names;
    std::transform(banks.cbegin(), banks.cend(), std::back_inserter(names),
                   [](auto const &bank) { return bank->getName(); });
    return names;
  }
  /// The value of the named legacy parameter of a component. Fails the test if there is no such parameter.
  template <typename T>
  static T legacyValue(std::vector<ParameterInfo::Entry> const &entries, size_t const index, const std::string &name) {
    for (auto const &[entryIndex, parameter] : entries) {
      if (entryIndex == index && parameter->name() == name) {
        return parameter->value<T>();
      }
    }
    TS_FAIL("No legacy parameter " + name + " on component " + std::to_string(index));
    return T{};
  }

  Instrument_sptr createInstrumentWithSource() {
    using Mantid::Kernel::V3D;
    Instrument_sptr instr(new Instrument);
    ObjComponent *source = createMinimalObjComponent("source").release();
    source->setPos(V3D(0., 0., -10.));
    instr->add(source);
    instr->markAsSource(source);

    return instr;
  }

  void checkFindRectDetectorsIgnoresIrrelevantComponents(std::vector<std::string> const &componentNames) {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3);
    std::vector<RectangularDetector_const_sptr> expectedDetectors{
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(0)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(1)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(2)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(3)),
        std::dynamic_pointer_cast<const RectangularDetector>(instr->getChild(4))};
    for (auto const &componentName : componentNames) {
      instr->add(createMinimalObjComponent(componentName).release());
    }
    // If it's not identified as a supermirror it will count as non-rectangular
    TS_ASSERT_EQUALS(instr->findRectDetectors(), expectedDetectors);
  }

  Instrument instrument;
  Detector *det, *det2, *det3;
};

class InstrumentTestPerformance : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static InstrumentTestPerformance *createSuite() { return new InstrumentTestPerformance(); }
  static void destroySuite(InstrumentTestPerformance *suite) { delete suite; }

  InstrumentTestPerformance() {
    Mantid::Kernel::V3D sourcePos(0, 0, 0);
    Mantid::Kernel::V3D samplePos(0, 0, 1);
    Mantid::Kernel::V3D trolley1Pos(0, 0, 3);
    Mantid::Kernel::V3D trolley2Pos(0, 0, 6);

    m_instrumentNotParameterized =
        ComponentCreationHelper::sansInstrument(sourcePos, samplePos, trolley1Pos, trolley2Pos);

    m_instrumentParameterized =
        std::make_shared<Instrument>(m_instrumentNotParameterized, m_instrumentNotParameterized->makeOwnedBeamline());
  }

  void test_access_pos_non_parameterized() {
    const detid_t nPixels = 100 * 100 * 6;
    double pos_x = 0;
    for (detid_t i = 1; i <= nPixels; i++) {
      pos_x += m_instrumentNotParameterized->getDetector(i)->getPos().X();
      CxxTest::doNotOptimize(&pos_x);
    }
  }

  void test_access_pos_parameterized() {

    const detid_t nPixels = 100 * 100 * 6;
    double pos_x = 0;
    for (detid_t i = 1; i <= nPixels; i++) {
      pos_x += m_instrumentParameterized->getDetector(i)->getPos().X();
      CxxTest::doNotOptimize(&pos_x);
    }
  }

  void test_access_rotate_non_parameterized() {

    const detid_t nPixels = 100 * 100 * 6;
    Kernel::Quat rot;
    for (detid_t i = 1; i <= nPixels; i++) {
      rot += m_instrumentNotParameterized->getDetector(i)->getRotation();
      CxxTest::doNotOptimize(&rot);
    }
  }

  void test_access_rotate_parameterized() {

    const detid_t nPixels = 100 * 100 * 6;
    Kernel::Quat rot;
    for (detid_t i = 1; i <= nPixels; i++) {
      rot += m_instrumentParameterized->getDetector(i)->getRotation();
      CxxTest::doNotOptimize(&rot);
    }
  }

private:
  Instrument_sptr m_instrumentParameterized;
  Instrument_sptr m_instrumentNotParameterized;
};
