// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ParCompAssemblyTest : public CxxTest::TestSuite {
public:
  void testEmptyConstructor() {
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const q = new CompAssembly("", instrument.get());
    auto const pmap = attachedMap(*instrument);
    CompAssembly pq(q, pmap.get());

    TS_ASSERT_EQUALS(pq.nelements(), 0);
    TS_ASSERT_THROWS(pq[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(pq.getName(), "");
    TS_ASSERT_EQUALS(pq.getParent()->getName(), "Instrument");
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the instrument is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testNameValueConstructor() {
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const q = new CompAssembly("Name", instrument.get());
    auto const pmap = attachedMap(*instrument);
    CompAssembly pq(q, pmap.get());

    TS_ASSERT_EQUALS(pq.nelements(), 0);
    TS_ASSERT_THROWS(pq[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(pq.getName(), "Name");
    TS_ASSERT_EQUALS(pq.getParent()->getName(), "Instrument");
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the instrument is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testNameParentValueConstructor() {
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const parent = new CompAssembly("Parent", instrument.get());
    // name and parent
    auto *const q = new CompAssembly("Child", parent);
    auto const pmap = attachedMap(*instrument);
    CompAssembly pq(q, pmap.get());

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

  void testAdd() {
    // The bank sits in an instrument, which owns it, so that the map can be attached
    auto const instrument = std::make_shared<Instrument>("Instrument");
    CompAssembly &bank = *new CompAssembly("BankName", instrument.get());
    Component *det1 = new Component("Det1Name");
    Component *det2 = new Component("Det2Name");
    Component *det3 = new Component("Det3Name");
    TS_ASSERT_EQUALS(bank.nelements(), 0);
    TS_ASSERT_THROWS(bank[0], const std::runtime_error &);
    bank.add(det1);
    bank.add(det2);
    bank.add(det3);

    ParameterMap_sptr pmap(new ParameterMap());
    pmap->setInstrument(instrument.get());
    CompAssembly pbank(&bank, pmap.get()); // parametrized one

    TS_ASSERT_EQUALS(pbank.nelements(), 3);
    std::shared_ptr<IComponent> det1copy;
    det1copy = pbank[0];
    TS_ASSERT(det1copy);
    TS_ASSERT_EQUALS(det1->getName(), det1copy->getName());
    // the view reads its name from the beamline, so renaming the base component does not reach it
    det1->setName("ChangedName");
    TS_ASSERT_EQUALS(det1copy->getName(), "Det1Name");

    auto &componentInfo = pmap->mutableComponentInfo();
    componentInfo.setPosition(det2->index(), V3D(1, 1, 1));
    std::shared_ptr<IComponent> det2copy;
    TS_ASSERT_THROWS_NOTHING(det2copy = pbank[1]);
    TS_ASSERT_DIFFERS(det2->getPos(), det2copy->getPos());
  }

  void testGetParent() {
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const parent = new CompAssembly("Parent", instrument.get());
    parent->setPos(V3D(1, 1, 1));
    parent->setRot(Quat(90, V3D(0, 0, 1)));
    auto *const q = new CompAssembly("Child", parent);
    auto const pmap = attachedMap(*instrument);
    CompAssembly pq(q, pmap.get());

    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), parent->getName());
    TS_ASSERT_EQUALS(pq.getParent()->getPos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(pq.getParent()->getRelativeRot(), Quat(90, V3D(0, 0, 1)));
  }

  void testType() {
    auto const instrument = std::make_shared<Instrument>("Instrument");
    auto *const comp = new CompAssembly("name", instrument.get());
    auto const pmap = attachedMap(*instrument);
    CompAssembly pcomp(comp, pmap.get());

    TS_ASSERT_EQUALS(pcomp.type(), "CompAssembly");
  }

  // void test_That_The_Bounding_Box_Is_In_The_Correct_Position()
  //{
  //  CompAssembly *bank = createTestParAssembly();
  //}

  // private:

  //  CompAssembly * createTestParAssembly()
  //  {
  //    std::shared_ptr<CompAssembly> bank =
  //    std::make_shared<CompAssembly>("Bank");
  //    m_det1 = std::make_shared<Component>("Det1Name");
  //    m_det2 = std::make_shared<Component>("Det2Name");
  //    m_det3 = std::make_shared<Component>("Det3Name");
  //    bank->add(det1.get());
  //    bank->add(det2.get());
  //    bank->add(det3.get());
  //  }
  //  // Keep references to detectors alive
  //  std::shared_ptr<Component> m_det1, m_det2, m_det3

private:
  /// Attaches a map to the instrument, which owns the components under test
  static ParameterMap_sptr attachedMap(Instrument const &instrument) {
    auto pmap = std::make_shared<ParameterMap>();
    pmap->setInstrument(&instrument);
    return pmap;
  }
};
