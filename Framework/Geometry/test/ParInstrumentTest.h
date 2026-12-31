// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidKernel/Exception.h"

#include <memory>

using namespace Mantid::Kernel;
using namespace Mantid::Geometry;
using ComponentCreationHelper::createMinimalComponent;
using ComponentCreationHelper::createMinimalObjComponent;

class ParInstrumentTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static ParInstrumentTest *createSuite() { return new ParInstrumentTest(); }
  static void destroySuite(ParInstrumentTest *suite) { delete suite; }

  ParInstrumentTest() {
    instrument.reset(new Instrument);
    ObjComponent *source = createMinimalObjComponent("source").release();
    source->setPos(0.0, 0.0, -10.0);
    instrument->add(source);
    instrument->markAsSource(source);
    Component *sample = createMinimalComponent("sample").release();
    instrument->add(sample);
    instrument->markAsSamplePos(sample);
    det = new Detector("det1", 1, nullptr);
    det->setPos(1.0, 0.0, 0.0);
    instrument->add(det);
    instrument->markAsDetector(det);
    det2 = new Detector("det2", 10, nullptr);
    instrument->add(det2);
    instrument->markAsDetector(det2);
    det3 = new Detector("det3", 11, nullptr);
    instrument->add(det3);
    instrument->markAsMonitor(det3);

    beamline = instrument->makeOwnedBeamline();
  }

  void test_Constructor_Throws_With_Invalid_Pointers() {
    TS_ASSERT_THROWS(Instrument(std::shared_ptr<Instrument>(), std::shared_ptr<BeamlineRef>()),
                     const std::invalid_argument &);
    TS_ASSERT_THROWS(Instrument(instrument, std::shared_ptr<BeamlineRef>()), const std::invalid_argument &);
    TS_ASSERT_THROWS(Instrument(instrument, std::make_shared<BeamlineRef>()), const std::invalid_argument &);
    TS_ASSERT_THROWS(Instrument(std::shared_ptr<Instrument>(), beamline), const std::invalid_argument &);
  }

  void test_getMonitors() {
    // testDetector injects a pointer into `instrument` that is deleted later.
    // Instrument::getMonitors will then cause a segmentation fault, so this
    // test must run before we have invalid pointers.
    Instrument pinstrument(instrument, beamline);
    TS_ASSERT_EQUALS(pinstrument.getMonitorIDs().size(), 1)
  }

  void testDetector() {
    Instrument pinstrument(instrument, beamline);
    TS_ASSERT_THROWS(pinstrument.getDetector(0), const Exception::NotFoundError &);
    TS_ASSERT_EQUALS(pinstrument.getDetector(1)->getID(), det->getID());
    TS_ASSERT_THROWS(pinstrument.getDetector(2), const Exception::NotFoundError &);

    TS_ASSERT(nullptr == pinstrument.getBaseDetector(0));
    Detector *d = new Detector("det", 2, nullptr);
    TS_ASSERT_THROWS_NOTHING(instrument->markAsDetector(d));
    TS_ASSERT_EQUALS(pinstrument.getDetector(2)->getID(), d->getID());

    TS_ASSERT_EQUALS(pinstrument.getBaseDetector(2)->getID(), d->getID());
    delete d;
  }

  void testCasts() {
    Instrument *pi = new Instrument(instrument, beamline);
    TS_ASSERT(dynamic_cast<ICompAssembly *>(pi));
    TS_ASSERT(dynamic_cast<Component *>(pi));
    delete pi;
  }

  void testIDs() {
    ComponentID id1 = det->getComponentID();
    TS_ASSERT_EQUALS(det->getName(), instrument->getComponentByID(id1)->getName());

    ComponentID id2 = det2->getComponentID();
    TS_ASSERT_EQUALS(det2->getName(), instrument->getComponentByID(id2)->getName());

    ComponentID id3 = det3->getComponentID();
    TS_ASSERT_EQUALS(det3->getName(), instrument->getComponentByID(id3)->getName());
  }

private:
  std::shared_ptr<Instrument> instrument;
  std::shared_ptr<BeamlineRef> beamline;
  Detector *det;
  Detector *det2;
  Detector *det3;
};
