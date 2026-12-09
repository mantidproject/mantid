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
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/InstrumentMetadata.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidKernel/DateAndTime.h"
#include "MantidKernel/EigenConversionHelpers.h"
#include "MantidKernel/Exception.h"
#include <cxxtest/BenchmarkUtil.h>
#include <cxxtest/TestSuite.h>
#include <functional>
#include <memory>

using namespace Mantid;
using namespace Mantid::Kernel;
using namespace Mantid::Geometry;
using Node = BeamlineBuilder::Node;

/** Instrument is a view of the root of a beamline.
 */
class InstrumentTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static InstrumentTest *createSuite() { return new InstrumentTest(); }
  static void destroySuite(InstrumentTest *suite) { delete suite; }

  InstrumentTest() : m_instrument(makeTestInstrument()) {}

  void testType() { TS_ASSERT_EQUALS(m_instrument->type(), "Instrument"); }

  void test_a_view_of_a_built_instrument() {
    TS_ASSERT_EQUALS(m_instrument->getName(), "TestInst");
    TS_ASSERT_EQUALS(m_instrument->nelements(), 5);
    TS_ASSERT_EQUALS(m_instrument->index(), m_instrument->beamline()->componentInfo->root());
    TS_ASSERT(m_instrument->hasSource());
    TS_ASSERT_EQUALS(m_instrument->getSource()->getName(), "source");
    TS_ASSERT_EQUALS(m_instrument->getSource()->getPos(), V3D(0, 0, -10));
    TS_ASSERT(m_instrument->hasSample());
    TS_ASSERT_EQUALS(m_instrument->getSample()->getName(), "sample");
    TS_ASSERT_EQUALS(m_instrument->getSample()->getPos(), V3D(0, 0, 0));
    TS_ASSERT(!m_instrument->isParametrized());
    TS_ASSERT_THROWS(m_instrument->baseInstrument(), const std::runtime_error &);
  }

  void test_an_instrument_without_a_source_or_sample() {
    BeamlineBuilder builder;
    builder.addAssembly(BeamlineBuilder::noParent, "anInstrument");
    auto const instrument = Instrument::fromBeamline(builder.build());
    TS_ASSERT_EQUALS(instrument->getName(), "anInstrument");
    TS_ASSERT(!instrument->hasSource());
    TS_ASSERT(!instrument->getSource());
    TS_ASSERT(!instrument->hasSample());
    TS_ASSERT(!instrument->getSample());
  }

  void test_only_the_first_source_and_sample_are_kept() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.setSource(builder.addComponent(root, "source"));
    builder.setSource(builder.addComponent(root, "source2"));
    builder.setSample(builder.addComponent(root, "sample"));
    builder.setSample(builder.addComponent(root, "sample2"));
    auto const instrument = Instrument::fromBeamline(builder.build());
    TS_ASSERT_EQUALS(instrument->getSource()->getName(), "source");
    TS_ASSERT_EQUALS(instrument->getSample()->getName(), "sample");
  }

  void testClone() {
    std::unique_ptr<IComponent> const copy(m_instrument->clone());
    auto const *const copyInstrument = dynamic_cast<Instrument *>(copy.get());
    TS_ASSERT(copyInstrument);
    TS_ASSERT_DIFFERS(copyInstrument, m_instrument.get());
    // A clone is another view of the same beamline
    TS_ASSERT_EQUALS(copyInstrument->beamline(), m_instrument->beamline());
    TS_ASSERT_EQUALS(copyInstrument->index(), m_instrument->index());
    TS_ASSERT_EQUALS(copyInstrument->getName(), m_instrument->getName());
    TS_ASSERT_EQUALS(copyInstrument->getDefaultView(), m_instrument->getDefaultView());
    TS_ASSERT_EQUALS(copyInstrument->getDefaultAxis(), m_instrument->getDefaultAxis());
  }

  void test_a_writable_copy_has_a_base_and_the_same_detectors() {
    auto const copy = ComponentCreationHelper::writableCopy(*m_instrument);
    TS_ASSERT(copy->isParametrized());
    TS_ASSERT_EQUALS(copy->baseInstrument()->beamline(), m_instrument->beamline());
    TS_ASSERT_EQUALS(copy->getName(), m_instrument->getName());
    TS_ASSERT_EQUALS(copy->getLogfileUnit(), m_instrument->getLogfileUnit());
    TS_ASSERT_EQUALS(copy->getMonitorIDs(), m_instrument->getMonitorIDs());
    TS_ASSERT_EQUALS(copy->getDefaultView(), m_instrument->getDefaultView());
    TS_ASSERT_EQUALS(copy->getValidFromDate(), m_instrument->getValidFromDate());
    TS_ASSERT_EQUALS(copy->getValidToDate(), m_instrument->getValidToDate());
    TS_ASSERT_EQUALS(copy->getSource()->getPos(), m_instrument->getSource()->getPos());

    detid2det_map baseDetectors, copyDetectors;
    m_instrument->getDetectors(baseDetectors);
    copy->getDetectors(copyDetectors);
    TS_ASSERT_EQUALS(copyDetectors.size(), baseDetectors.size());
    for (auto const &[id, detector] : baseDetectors) {
      TS_ASSERT_EQUALS(copyDetectors.at(id)->getName(), detector->getName());
      TS_ASSERT_EQUALS(copyDetectors.at(id)->getPos(), detector->getPos());
    }
  }

  void testBeamDirection() { TS_ASSERT_EQUALS(m_instrument->getBeamDirection(), V3D(0, 0, 1)); }

  void testNumberDetectors() {
    std::size_t const ndets(3);
    TS_ASSERT_EQUALS(m_instrument->getDetectorIDs(false).size(), ndets);
    TS_ASSERT_EQUALS(m_instrument->getNumberDetectors(false), ndets);
    TS_ASSERT_EQUALS(m_instrument->getNumberDetectors(true), ndets - 1); // skipMonitors
    TS_ASSERT_EQUALS(m_instrument->getMonitorIDs(), std::vector<detid_t>{11});
    TS_ASSERT(m_instrument->isMonitor(11));
    TS_ASSERT(!m_instrument->isMonitor(1));
  }

  void testDetector() {
    TS_ASSERT_THROWS(m_instrument->getDetector(0), const Exception::NotFoundError &);
    auto const detector = m_instrument->getDetector(1);
    TS_ASSERT_EQUALS(detector->getName(), "det1");
    TS_ASSERT_EQUALS(detector->getPos(), V3D(1, 0, 0));
    TS_ASSERT_EQUALS(detector->index(), m_instrument->detectorIndex(1));
    TS_ASSERT_THROWS(m_instrument->getDetector(2), const Exception::NotFoundError &);
  }

  void test_GetDetectors_With_All_Valid_IDs() {
    std::vector<detid_t> const detIDs{1, 10, 11};
    std::vector<IDetector_const_sptr> dets;
    TS_ASSERT_THROWS_NOTHING(dets = m_instrument->getDetectors(detIDs));
    TS_ASSERT_EQUALS(dets.size(), detIDs.size());
    for (size_t i = 0; i < detIDs.size(); ++i) {
      TS_ASSERT_EQUALS(dets[i]->getID(), detIDs[i]);
    }
  }

  void test_GetDetectors_Throws_With_Invalid_IDs() {
    std::set<detid_t> const detIDs{10000};
    TS_ASSERT_THROWS(m_instrument->getDetectors(detIDs), const Kernel::Exception::NotFoundError &);
  }

  void test_views_are_at_the_index_of_their_component() {
    auto const &componentInfo = *m_instrument->beamline()->componentInfo;
    for (auto const *const name : {"det1", "det2", "det3", "source", "sample"}) {
      auto const component = m_instrument->getComponentByName(name);
      TS_ASSERT(component);
      TS_ASSERT_EQUALS(componentInfo.name(component->index()), name);
      TS_ASSERT_EQUALS(component->getParent()->index(), m_instrument->index());
    }
  }

  void testGetByName() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "TestInstrument");
    Quat q(0.9, 0, 0, 0.2);
    q.normalize();
    auto const bank = builder.addAssembly(root, "bank", V3D(1., 0, 1.), q);
    builder.addDetector(bank, "det1", 1, V3D(1.0, 0.0, 0.0), Quat(), nullptr);
    auto const i = Instrument::fromBeamline(builder.build());

    // Instrument name
    TS_ASSERT(i->getComponentByName("TestInstrument"));
    // Bank
    TS_ASSERT(i->getComponentByName("bank"));
    // Det 1
    TS_ASSERT(i->getComponentByName("det1"));
    // Whole path
    TS_ASSERT(i->getComponentByName("TestInstrument/bank/det1"));
    // Path with 'bank' skipped
    TS_ASSERT(i->getComponentByName("TestInstrument/det1"));
    // Path starting from 'bank'
    TS_ASSERT(i->getComponentByName("bank/det1"));
    TS_ASSERT(!i->getComponentByName("nothing"));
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
    auto const dets = inst->getDetectorIDs();
    TS_ASSERT_EQUALS(dets.size(), 36 * 5);

    TS_ASSERT_EQUALS(inst->getNumberDetectors(false), 5 * 6 * 6);
    TS_ASSERT_EQUALS(inst->getNumberDetectors(true), 5 * 6 * 6); // skipMonitors
  }

  void test_getValidFromDate() {
    TS_ASSERT_EQUALS(m_instrument->getValidFromDate(), validFrom());
    TS_ASSERT_EQUALS(m_instrument->getValidToDate(), validTo());
    // A workspace's copy has the dates of its base
    auto const copy = ComponentCreationHelper::writableCopy(*m_instrument);
    TS_ASSERT_EQUALS(copy->getValidFromDate(), validFrom());
    TS_ASSERT_EQUALS(copy->getValidToDate(), validTo());
  }

  void test_getMinMaxDetectorIDs() {
    detid_t min = 0;
    detid_t max = 0;
    TS_ASSERT_THROWS_NOTHING(m_instrument->getMinMaxDetectorIDs(min, max));
    TS_ASSERT_EQUALS(min, 1);
    TS_ASSERT_EQUALS(max, 11);
  }

  void test_default_view() {
    // Without metadata
    BeamlineBuilder builder;
    builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const plain = Instrument::fromBeamline(builder.build());
    TS_ASSERT_EQUALS(plain->getDefaultView(), "3D");
    TS_ASSERT_EQUALS(plain->getDefaultAxis(), "Z+");

    TS_ASSERT_EQUALS(m_instrument->getDefaultView(), "CYLINDRICAL_Y");
    TS_ASSERT_EQUALS(m_instrument->getDefaultAxis(), "X-");

    InstrumentMetadata metadata(validFrom(), validTo(), "", "", "3D", "Z+");
    metadata.setDefaultView("spherical_y");
    TS_ASSERT_EQUALS(metadata.defaultView(), "SPHERICAL_Y");
    metadata.setDefaultView("inside-out");
    TS_ASSERT_EQUALS(metadata.defaultView(), "3D");
  }

  void test_logfile_units() {
    TS_ASSERT_EQUALS(m_instrument->getLogfileUnit().size(), 1);
    TS_ASSERT_EQUALS(m_instrument->getLogfileUnit().at("banana"), "yellow");
  }

  void testContainsRectDetectors() {
    TS_ASSERT_EQUALS(rectangularInstrument()->containsRectDetectors(), Instrument::ContainsState::Full);

    // Some non-rectangular component
    auto const partial = rectangularInstrument(
        [](BeamlineBuilder &builder, Node const root) { builder.addComponent(root, "Component"); });
    TS_ASSERT_EQUALS(partial->containsRectDetectors(), Instrument::ContainsState::Partial);

    auto const none = ComponentCreationHelper::createTestInstrumentCylindrical(5);
    TS_ASSERT_EQUALS(none->containsRectDetectors(), Instrument::ContainsState::None);
  }

  void testContainsRectDetectorsRecursive() {
    TS_ASSERT_EQUALS(rectangularInstrument(addNestedBanks)->containsRectDetectors(), Instrument::ContainsState::Full);

    auto const partial = rectangularInstrument([](BeamlineBuilder &builder, Node const root) {
      addNestedBanks(builder, root);
      builder.addComponent(root, "Component");
    });
    TS_ASSERT_EQUALS(partial->containsRectDetectors(), Instrument::ContainsState::Partial);
  }

  void testContainsRectDetectorsIgnoresSlits() {
    TS_ASSERT_EQUALS(withComponents({"slit1", "slitA"})->containsRectDetectors(), Instrument::ContainsState::Full);
  }

  void testContainsRectDetectorsWithMisnamedSlit() {
    // Slits are identified by the first 4 letters being "slit"; check it works ok with fewer letters than this.
    // If it's not identified as a slit, it will count as a non-rectangular
    TS_ASSERT_EQUALS(withComponents({"sli"})->containsRectDetectors(), Instrument::ContainsState::Partial);
  }

  void testContainsRectDetectorsIgnoresSupermirrors() {
    TS_ASSERT_EQUALS(withComponents({"supermirror"})->containsRectDetectors(), Instrument::ContainsState::Full);
  }

  void testContainsRectDetectorsWithMisnamedSupermirror() {
    // We currently look for an exact match on the text "supermirror"
    // If it's not identified as a supermirror it will count as non-rectangular
    TS_ASSERT_EQUALS(withComponents({"supermirror1"})->containsRectDetectors(), Instrument::ContainsState::Partial);
  }

  void testContainsRectDetectorsIgnoresMonitors() {
    Instrument_sptr instr = ComponentCreationHelper::createTestInstrumentRectangular(5, 3, 0.008, 5.0, true);
    TS_ASSERT_EQUALS(instr->containsRectDetectors(), Instrument::ContainsState::Full);
  }

  void testFindRectDetectors() {
    std::vector<std::string> const expected{"bank1", "bank2", "bank3"};
    TS_ASSERT_EQUALS(names(rectangularInstrument()->findRectDetectors()), expected);

    // Some non-rectangular component
    auto const partial = rectangularInstrument(
        [](BeamlineBuilder &builder, Node const root) { builder.addComponent(root, "Component"); });
    TS_ASSERT_EQUALS(names(partial->findRectDetectors()), expected);

    auto const none = ComponentCreationHelper::createTestInstrumentCylindrical(5);
    TS_ASSERT(none->findRectDetectors().empty());
  }

  void testFindRectDetectorsRecursive() {
    // Breadth first
    std::vector<std::string> const expected{"bank1", "bank2", "bank3", "Rect Detector 1", "Rect Detector 2"};
    auto const instr = rectangularInstrument([](BeamlineBuilder &builder, Node const root) {
      addNestedBanks(builder, root);
      builder.addComponent(root, "Component");
    });
    TS_ASSERT_EQUALS(names(instr->findRectDetectors()), expected);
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
    std::vector<std::string> const expected{"bank1", "bank2", "bank3", "bank4", "bank5"};
    TS_ASSERT_EQUALS(names(instr->findRectDetectors()), expected);
  }

  void test_a_writable_copy_has_the_indices_of_its_base() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(2, 2);
    auto const &detectorInfo = *instrument->beamline()->detectorInfo;
    auto const bank = instrument->getComponentByName("bank2");
    TS_ASSERT_EQUALS(instrument->beamline()->componentInfo->name(bank->index()), "bank2");
    TS_ASSERT_EQUALS(instrument->getDetector(detectorInfo.detectorIDs()[1])->index(), 1);

    auto const copy = ComponentCreationHelper::writableCopy(*instrument);
    TS_ASSERT(copy->beamline()->componentInfo->hasSameBase(*instrument->beamline()->componentInfo));
    TS_ASSERT_EQUALS(copy->getComponentByName("bank2")->index(), bank->index());
    TS_ASSERT_EQUALS(copy->getDetector(detectorInfo.detectorIDs()[1])->index(), 1);
  }

  void test_beamline_of_a_map_attached_elsewhere_has_the_same_base_and_no_parameters() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentRectangular2(2, 2);
    auto const [baseComponentInfo, baseDetectorInfo] = instrument->makeBaseBeamline();
    // A map with a parameter, attached to another instrument
    auto const other = ComponentCreationHelper::createTestInstrumentRectangular2(2, 2);
    ParameterMap pmap;
    pmap.setInstrument(other.get());
    auto &otherComponentInfo = pmap.mutableComponentInfo();
    otherComponentInfo.addDouble(otherComponentInfo.root(), "a", 1.0);

    auto const [componentInfo, detectorInfo] = instrument->makeBeamline(pmap);
    TS_ASSERT(componentInfo->hasSameBase(*baseComponentInfo));
    // None of the other instrument's parameters are for this one
    TS_ASSERT(pmap.empty());
  }

  void test_detectorIndex() {
    auto i = ComponentCreationHelper::createTestInstrumentRectangular(1, 2);
    TS_ASSERT_EQUALS(i->detectorIndex(4), 0);
    TS_ASSERT_EQUALS(i->detectorIndex(5), 1);
    TS_ASSERT_EQUALS(i->detectorIndex(6), 2);
    TS_ASSERT_EQUALS(i->detectorIndex(7), 3);
  }

  void test_a_base_instrument_has_only_its_own_parameters_as_legacy_parameters() {
    auto const instrument = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    TS_ASSERT(instrument->legacyParameters().empty());
  }

  void test_legacyParameters() {
    auto const instr =
        ComponentCreationHelper::writableCopy(*ComponentCreationHelper::createTestInstrumentCylindrical(3));
    const auto bank1 = instr->getComponentByName("bank1");
    const auto bank2 = instr->getComponentByName("bank2");
    const auto bank3 = instr->getComponentByName("bank3");
    const V3D bankOffset{0.1, 0.2, 0.3};
    const V3D bankEpsilon{5e-10, 5e-10, 5e-10};
    const V3D bankAxis{0, 0, 1};
    const Quat bankRot(90.0, bankAxis);
    const V3D bankScale{1, 2, 3};
    auto &detInfo = instr->beamline()->mutableDetectorInfo();
    auto &compInfo = instr->beamline()->mutableComponentInfo();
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

    const auto legacy = instr->legacyParameters();
    // 3 bank parameters + 2 det parameters + 1 scale parameter. The shifts by epsilon, of detectors 1 and 9 and the
    // rotation of detector 19, are below tolerance and give none.
    TS_ASSERT_EQUALS(legacy.size(), 6);
    // Bank positions and rotations, relative to the instrument. Epsilon in a bank is preserved.
    TS_ASSERT_EQUALS(legacyValue<V3D>(legacy, bank1Index, ParameterMap::pos()), bankOffset);
    TS_ASSERT_EQUALS(legacyValue<V3D>(legacy, bank2Index, ParameterMap::pos()), bankEpsilon);
    TS_ASSERT(
        toQuaterniond(legacyValue<Quat>(legacy, bank3Index, ParameterMap::rot())).isApprox(toQuaterniond(bankRot)));
    TS_ASSERT(toVector3d(legacyValue<V3D>(legacy, bank3Index, ParameterMap::scale()))
                  .isApprox(toVector3d(newScaleFactor), 1e-10));
    // Detector positions and rotations, relative to their banks
    TS_ASSERT(toVector3d(legacyValue<V3D>(legacy, 0, ParameterMap::pos()))
                  .isApprox(toVector3d(V3D(-0.008, -0.0002, 0.0) + detOffset), 1e-12));
    auto bankRotInverse = bankRot;
    bankRotInverse.inverse();
    TS_ASSERT(toQuaterniond(legacyValue<Quat>(legacy, 18, ParameterMap::rot()))
                  .isApprox(toQuaterniond(bankRotInverse * detRot * bankRot), 1e-10));
  }

  void test_legacyParameters_scaled_RectangularDetector() {
    auto const instr =
        ComponentCreationHelper::writableCopy(*ComponentCreationHelper::createTestInstrumentRectangular(1, 2));
    auto const bank1Index = instr->getComponentByName("bank1")->index();
    double scalex = 1.7;
    double scaley = 1.3;

    auto &detInfo = instr->beamline()->mutableDetectorInfo();
    auto &compInfo = instr->beamline()->mutableComponentInfo();
    compInfo.addDouble(bank1Index, "scalex", scalex);
    compInfo.addDouble(bank1Index, "scaley", scaley);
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

    const auto legacy = instr->legacyParameters();

    // Legacy instrument does not support positions in ParameterMap for
    // GridDetectorPixel (parameters ignored by
    // GridDetectorPixel::getRelativePos), so we cannot support this.
    detInfo.setPosition(3, detInfo.position(3) + detOffset);
    TS_ASSERT_THROWS(instr->legacyParameters(), const std::runtime_error &);

    // 2 bank parameters + 0 det parameters: the scaled pixels are where the scale factors put them
    TS_ASSERT_EQUALS(legacy.size(), 2);
    TS_ASSERT_EQUALS(legacyValue<double>(legacy, bank1Index, "scalex"), scalex);
    TS_ASSERT_EQUALS(legacyValue<double>(legacy, bank1Index, "scaley"), scaley);
  }

  void test_empty_Instrument() {
    BeamlineBuilder builder;
    builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    TS_ASSERT(Instrument::fromBeamline(builder.build())->isEmptyInstrument());
  }

  void test_not_empty_Instrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.addAssembly(root, "assembly");
    TS_ASSERT(!Instrument::fromBeamline(builder.build())->isEmptyInstrument());
  }

  void test_duplicate_detector_ids_throw() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.addDetector(root, "detector", 1, V3D(11, 0, 0), Quat(), nullptr);
    builder.addDetector(root, "invalid_detector", 1 /*DUPLICATE detector id*/, V3D(12, 0, 0), Quat(), nullptr);
    TSM_ASSERT_THROWS("Duplicate ID, should throw", builder.build(), std::runtime_error &);
  }

  void test_getMemorySize_nonzero() { TS_ASSERT_LESS_THAN(size_t{0}, m_instrument->getMemorySize()); }

  void test_getMemorySize_scales_with_instrument_size() {
    auto small = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto medium = ComponentCreationHelper::createTestInstrumentCylindrical(5);
    auto large = ComponentCreationHelper::createTestInstrumentCylindrical(10);
    // check the the memory size increases with the number of detectors
    TS_ASSERT_LESS_THAN(small->getMemorySize(), medium->getMemorySize());
    TS_ASSERT_LESS_THAN(medium->getMemorySize(), large->getMemorySize());
  }

private:
  using AddComponents = std::function<void(BeamlineBuilder &, Node const)>;

  static Types::Core::DateAndTime validFrom() { return Types::Core::DateAndTime("1900-01-31T23:59:59"); }
  static Types::Core::DateAndTime validTo() { return Types::Core::DateAndTime("2100-01-31 23:59:59"); }

  /// "TestInst": a source, a sample, detectors 1 and 10, and monitor 11. It has metadata and a logfile unit.
  static Instrument_sptr makeTestInstrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "TestInst");
    auto const pixel = ComponentCreationHelper::createSphere(0.01);
    builder.setSource(builder.addObjComponent(root, "source", V3D(0, 0, -10), Quat(), pixel));
    builder.setSample(builder.addComponent(root, "sample"));
    builder.addDetector(root, "det1", 1, V3D(1, 0, 0), Quat(), pixel);
    builder.addDetector(root, "det2", 10, V3D(0, 1, 0), Quat(), pixel);
    builder.addDetector(root, "det3", 11, V3D(0, 0, 1), Quat(), pixel, true);
    auto metadata = std::make_shared<InstrumentMetadata>(validFrom(), validTo(), "", "", "CYLINDRICAL_Y", "X-");
    metadata->setLogfileUnits({{"banana", "yellow"}});
    builder.setMetadata(std::move(metadata));
    return Instrument::fromBeamline(builder.build());
  }

  /// A rectangular bank of 2x2 pixels, numbered from firstID
  static void addBank(BeamlineBuilder &builder, Node const parent, std::string const &name, detid_t const firstID,
                      V3D const &position) {
    Mantid::Beamline::PixelGridComponent grid;
    grid.nX = 2;
    grid.xStart = -0.01;
    grid.xStep = 0.01;
    grid.nY = 2;
    grid.yStart = -0.01;
    grid.yStep = 0.01;
    grid.idStart = firstID;
    grid.idFillOrder = {'y', 'x', 'z'};
    grid.idStepByRow = 2;
    grid.idStep = 1;
    builder.addRectangularBank(parent, name, position, Quat(), grid, ComponentCreationHelper::createCuboid(0.004));
  }

  /// Two assemblies, one in the other, each holding a rectangular bank
  static void addNestedBanks(BeamlineBuilder &builder, Node const root) {
    auto const assembly1 = builder.addAssembly(root, "Assembly 1");
    addBank(builder, assembly1, "Rect Detector 1", 1000, V3D(0, 1, 5));
    auto const assembly2 = builder.addAssembly(assembly1, "Assembly 2");
    addBank(builder, assembly2, "Rect Detector 2", 2000, V3D(0, 2, 5));
  }

  /// A source, a sample and three rectangular banks, bank1 to bank3, then whatever else is added
  static Instrument_sptr rectangularInstrument(AddComponents const &addComponents = {}) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "basic_rect");
    auto const pixel = ComponentCreationHelper::createSphere(0.01);
    builder.setSource(builder.addObjComponent(root, "source", V3D(0, 0, -10), Quat(), pixel));
    builder.setSample(builder.addComponent(root, "sample"));
    for (int bank = 1; bank <= 3; ++bank) {
      addBank(builder, root, "bank" + std::to_string(bank), 100 * bank, V3D(bank, 0, 5));
    }
    if (addComponents) {
      addComponents(builder, root);
    }
    return Instrument::fromBeamline(builder.build());
  }

  /// rectangularInstrument with infinite shaped components of the given names
  static Instrument_sptr withComponents(std::vector<std::string> const &componentNames) {
    return rectangularInstrument([&componentNames](BeamlineBuilder &builder, Node const root) {
      for (auto const &componentName : componentNames) {
        builder.addObjComponent(root, componentName, V3D(), Quat(), nullptr);
      }
    });
  }

  static std::vector<std::string> names(std::vector<RectangularDetector_const_sptr> const &detectors) {
    std::vector<std::string> result;
    for (auto const &detector : detectors) {
      result.push_back(detector->getName());
    }
    return result;
  }

  void checkFindRectDetectorsIgnoresIrrelevantComponents(std::vector<std::string> const &componentNames) {
    std::vector<std::string> const expected{"bank1", "bank2", "bank3"};
    TS_ASSERT_EQUALS(names(withComponents(componentNames)->findRectDetectors()), expected);
  }

  /// The value of the named legacy parameter of a component. Fails the test if there is no such parameter.
  template <typename T>
  static T legacyValue(const std::vector<ParameterMap::Entry> &entries, size_t const index, const std::string &name) {
    for (auto const &[entryIndex, parameter] : entries) {
      if (entryIndex == index && parameter->name() == name) {
        return parameter->value<T>();
      }
    }
    TS_FAIL("No legacy parameter " + name + " on component " + std::to_string(index));
    return T{};
  }

  Instrument_sptr m_instrument;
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
    m_instrumentParameterized = ComponentCreationHelper::writableCopy(*m_instrumentNotParameterized);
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
