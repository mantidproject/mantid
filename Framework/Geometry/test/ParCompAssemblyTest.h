// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid::Geometry;
using ComponentCreationHelper::createMinimalComponent;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ParCompAssemblyTest : public CxxTest::TestSuite {
public:
  void testEmptyConstructor() {
    // A parametrized component is a view of a beamline, so the assembly sits in an instrument, which owns it
    auto const instrument = std::make_shared<Instrument>();
    auto *q = new CompAssembly;
    instrument->add(q);
    auto const beamline = instrument->makeOwnedBeamline();
    CompAssembly pq(q, beamline);

    TS_ASSERT_EQUALS(pq.nelements(), 0);
    TS_ASSERT_THROWS(pq[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(pq.getName(), "");
    // The instrument at the origin is the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the parent is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testNameValueConstructor() {
    auto const instrument = std::make_shared<Instrument>();
    auto *q = new CompAssembly("Name");
    instrument->add(q);
    auto const beamline = instrument->makeOwnedBeamline();
    CompAssembly pq(q, beamline);

    TS_ASSERT_EQUALS(pq.nelements(), 0);
    TS_ASSERT_THROWS(pq[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(pq.getName(), "Name");
    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the parent is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testNameParentValueConstructor() {
    auto const instrument = std::make_shared<Instrument>();
    auto *parent = new CompAssembly("Parent");
    instrument->add(parent);
    // name and parent
    auto *q = new CompAssembly("Child", parent);
    auto const beamline = instrument->makeOwnedBeamline();
    CompAssembly pq(q, beamline);

    TS_ASSERT_EQUALS(pq.getName(), "Child");
    TS_ASSERT_EQUALS(pq.nelements(), 0);
    TS_ASSERT_THROWS(pq[0], const std::runtime_error &);
    // check the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), parent->getName());

    TS_ASSERT_EQUALS(pq.getPos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the parent is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testThrowsWithoutBeamline() {
    CompAssembly q("Name");
    TS_ASSERT_THROWS(CompAssembly(&q, std::shared_ptr<BeamlineRef const>()), const std::invalid_argument &);
    TS_ASSERT_THROWS(CompAssembly(&q, std::make_shared<BeamlineRef>()), const std::invalid_argument &);
  }

  void testAdd() {
    // The bank sits in an instrument, which owns it, so that the beamline can be made
    auto const instrument = std::make_shared<Instrument>("Instrument");
    CompAssembly &bank = *new CompAssembly("BankName", instrument.get());
    Component *det1 = createMinimalComponent("Det1Name").release();
    Component *det2 = createMinimalComponent("Det2Name").release();
    Component *det3 = createMinimalComponent("Det3Name").release();
    TS_ASSERT_EQUALS(bank.nelements(), 0);
    TS_ASSERT_THROWS(bank[0], const std::runtime_error &);
    bank.add(det1);
    bank.add(det2);
    bank.add(det3);

    auto const beamline = instrument->makeOwnedBeamline();
    CompAssembly pbank(&bank, beamline); // parametrized one

    TS_ASSERT_EQUALS(pbank.nelements(), 3);
    std::shared_ptr<IComponent> det1copy;
    det1copy = pbank[0];
    TS_ASSERT(det1copy);
    TS_ASSERT_EQUALS(det1->getName(), det1copy->getName());

    auto &componentInfo = beamline->mutableComponentInfo();
    componentInfo.setPosition(det2->index(), V3D(1, 1, 1));
    std::shared_ptr<IComponent> det2copy;
    TS_ASSERT_THROWS_NOTHING(det2copy = pbank[1]);
    TS_ASSERT_DIFFERS(det2->getPos(), det2copy->getPos());
  }

  void testGetParent() {
    // The parent must be an assembly in the instrument for the child to be in its beamline
    auto const instrument = std::make_shared<Instrument>();
    auto *parent = new CompAssembly("Parent");
    parent->setPos(V3D(1, 1, 1));
    parent->setRot(Quat(1, 1, 1, 1));
    instrument->add(parent);

    auto *q = new CompAssembly("Child", parent);

    auto const beamline = instrument->makeOwnedBeamline();
    CompAssembly pq(q, beamline);

    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), parent->getName());
    TS_ASSERT_EQUALS(pq.getParent()->getPos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(pq.getParent()->getRelativeRot(), Quat(1, 1, 1, 1));

    // Get the position again - this'll retrieve from the cache
    TS_ASSERT_EQUALS(pq.getParent()->getPos(), V3D(1, 1, 1));
  }

  void testType() {
    auto const instrument = std::make_shared<Instrument>();
    auto *comp = new CompAssembly;
    instrument->add(comp);
    auto const beamline = instrument->makeOwnedBeamline();
    CompAssembly pcomp(comp, beamline);

    TS_ASSERT_EQUALS(pcomp.type(), "CompAssembly");
  }
};
