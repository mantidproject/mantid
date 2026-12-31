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
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ComponentView.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/ObjComponentView.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidKernel/Timer.h"
#include <cxxtest/TestSuite.h>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ParComponentFactoryTest : public CxxTest::TestSuite {
public:
  void test_createDetector() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    IDetector_const_sptr idet = inst->getDetector(1);
    const Detector *det = std::dynamic_pointer_cast<const Detector>(idet).get();
    auto const beamline = inst->makeOwnedBeamline();

    std::shared_ptr<IDetector> pdet;
    TS_ASSERT_THROWS_NOTHING(pdet = ParComponentFactory::createDetector(det, beamline));
    TS_ASSERT(pdet);
  }

  void test_createInstrument() {
    Instrument_sptr inst = ComponentCreationHelper::createTestInstrumentCylindrical(1);
    auto const beamline = inst->makeOwnedBeamline();

    Instrument_sptr pinst;
    TS_ASSERT_THROWS_NOTHING(pinst = ParComponentFactory::createInstrument(inst, beamline));
    TS_ASSERT(pinst);
  }

  void test_create_makes_a_view_of_a_generic_component() {
    auto const instrument = makeInstrument();
    auto const beamline = instrument->makeOwnedBeamline();
    auto const *const base = genericOf(*instrument);

    auto const component =
        ParComponentFactory::create(std::shared_ptr<IComponent const>(base, Mantid::NoDeleting()), beamline);

    auto const view = std::dynamic_pointer_cast<ComponentView const>(component);
    TS_ASSERT(view);
    TS_ASSERT_EQUALS(view->index(), base->index());
    TS_ASSERT_EQUALS(view->getName(), "generic");
    TS_ASSERT_EQUALS(view->getPos(), V3D(1, 0, 1));
  }

  void test_create_keeps_classes_not_yet_converted_legacy() {
    auto const instrument = makeInstrument();
    auto const beamline = instrument->makeOwnedBeamline();
    auto const bank = instrument->getComponentByName("bank");

    auto const component = ParComponentFactory::create(bank, beamline);

    TS_ASSERT(std::dynamic_pointer_cast<CompAssembly const>(component));
    TS_ASSERT(!std::dynamic_pointer_cast<ComponentView const>(component));
  }

  void test_a_tree_made_from_a_beamline_holds_a_view_of_a_generic_component() {
    auto const instrument = makeInstrument();
    auto const *const base = genericOf(*instrument);

    auto const *const view = dynamic_cast<ComponentView const *>(base);
    TS_ASSERT(view);
    TS_ASSERT(!base->isParametrized());
    // It is the base component, and so its own
    TS_ASSERT_EQUALS(base->getComponentID(), base);
    TS_ASSERT_EQUALS(base->getBaseComponent(), base);
    TS_ASSERT_EQUALS(base->getPos(), V3D(1, 0, 1));
    TS_ASSERT_EQUALS(instrument->legacyComponent(base->index()), base);
  }

  void test_a_view_answers_as_its_base_component() {
    auto const instrument = makeInstrument();
    auto const beamline = instrument->makeOwnedBeamline();
    auto const *const base = genericOf(*instrument);
    auto const view =
        ParComponentFactory::create(std::shared_ptr<IComponent const>(base, Mantid::NoDeleting()), beamline);

    TS_ASSERT_EQUALS(view->getComponentID(), base->getComponentID());
    TS_ASSERT_EQUALS(view->getBaseComponent(), base);
    TS_ASSERT_EQUALS(view->getBareParent(), base->getBareParent());
    TS_ASSERT(view->isParametrized());
    TS_ASSERT_EQUALS(view->getFullName(), base->getFullName());
    TS_ASSERT_EQUALS(view->getPos(), base->getPos());

    // The parent is a parametrized CompAssembly of the base tree's bank, then the Instrument
    auto const viewParent = view->getParent();
    TS_ASSERT(std::dynamic_pointer_cast<CompAssembly const>(viewParent));
    TS_ASSERT_EQUALS(viewParent->getComponentID(), instrument->getComponentByName("bank")->getComponentID());
    TS_ASSERT(viewParent->isParametrized());

    auto const viewAncestors = view->getAncestors();
    TS_ASSERT_EQUALS(viewAncestors.size(), 2);
    TS_ASSERT(std::dynamic_pointer_cast<Instrument const>(viewAncestors.back()));
    TS_ASSERT_EQUALS(viewAncestors.back()->getComponentID(), instrument->getComponentID());
  }

  void test_makeComponentView_gives_each_component_of_the_beamline() {
    auto const instrument = makeInstrument();
    auto const beamline = instrument->makeOwnedBeamline();
    auto const &componentInfo = *beamline->componentInfo;

    for (size_t index = 0; index < componentInfo.size(); ++index) {
      auto const component = makeComponentView(beamline, index);
      TS_ASSERT_EQUALS(component->index(), index);
      TS_ASSERT_EQUALS(component->getName(), componentInfo.name(index));
      TS_ASSERT_EQUALS(component->getBaseComponent(), instrument->legacyComponent(index));
    }
    TS_ASSERT(std::dynamic_pointer_cast<Instrument const>(makeComponentView(beamline, componentInfo.root())));
    TS_ASSERT(std::dynamic_pointer_cast<ComponentView const>(
        makeComponentView(beamline, componentInfo.indexOfAny("generic"))));
    TS_ASSERT(std::dynamic_pointer_cast<ObjComponentView const>(
        makeComponentView(beamline, componentInfo.indexOfAny("source"))));
  }

  void test_makeComponentView_of_a_beamline_without_a_legacy_tree_gives_a_view() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const sample = builder.addComponent(root, "sample");
    builder.setSample(sample);
    auto const beamline = std::make_shared<BeamlineRef const>(builder.build());

    auto const component = makeComponentView(beamline, beamline->componentInfo->sample());

    TS_ASSERT(std::dynamic_pointer_cast<ComponentView const>(component));
    TS_ASSERT_EQUALS(component->getName(), "sample");
    // There is no legacy component to identify it by, so it is its own
    TS_ASSERT_EQUALS(component->getComponentID(), component.get());
    TS_ASSERT_EQUALS(component->getBaseComponent(), component.get());
  }

  void test_a_parametrized_instrument_gives_a_view_of_a_generic_sample() {
    auto const instrument = makeInstrument();
    auto const parametrized = ParComponentFactory::createInstrument(instrument, instrument->makeOwnedBeamline());

    auto const sample = parametrized->getSample();

    TS_ASSERT(std::dynamic_pointer_cast<ComponentView const>(sample));
    TS_ASSERT_EQUALS(sample->getComponentID(), instrument->getSample()->getComponentID());
    TS_ASSERT(std::dynamic_pointer_cast<ObjComponentView const>(parametrized->getSource()));
  }

private:
  /// An instrument with a bank holding a generic component, a generic sample and a source with a shape
  static std::shared_ptr<Instrument> makeInstrument() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    builder.setSource(builder.addObjComponent(root, "source", V3D(0, 0, -10), Quat(), nullptr));
    builder.setSample(builder.addComponent(root, "sample"));
    builder.addComponent(builder.addAssembly(root, "bank", V3D(1, 0, 0)), "generic", V3D(0, 0, 1));
    return ComponentCreationHelper::instrumentFrom(builder);
  }

  /// The generic component in the bank of makeInstrument()
  static IComponent const *genericOf(Instrument const &instrument) {
    return instrument.getComponentByName("generic").get();
  }
};
