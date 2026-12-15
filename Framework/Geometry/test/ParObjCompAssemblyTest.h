// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ParObjCompAssemblyTest : public CxxTest::TestSuite {
public:
  void testNameValueConstructor() {
    ObjCompAssembly q("Name");

    ParameterMap_sptr pmap(new ParameterMap());
    ObjCompAssembly pq(&q, pmap.get());

    TS_ASSERT_EQUALS(pq.nelements(), 0);
    TS_ASSERT_THROWS(pq[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(pq.getName(), "Name");
    TS_ASSERT(!pq.getParent());
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as there is no parent GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testNameParentValueConstructor() {
    ObjCompAssembly *parent = new ObjCompAssembly("Parent");
    // name and parent
    ObjCompAssembly *q = new ObjCompAssembly("Child", parent);

    ParameterMap_sptr pmap(new ParameterMap());
    ObjCompAssembly pq(q, pmap.get());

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
    delete parent;
  }

  void testAdd() {
    // The bank sits in an instrument, which owns it, so that the map can be attached
    auto const instrument = std::make_shared<Instrument>("Instrument");
    ObjCompAssembly &bank = *new ObjCompAssembly("BankName", instrument.get());
    LegacyComponent *det1 = new ObjComponent("Det1Name");
    LegacyComponent *det2 = new ObjComponent("Det2Name");
    LegacyComponent *det3 = new ObjComponent("Det3Name");
    TS_ASSERT_EQUALS(bank.nelements(), 0);
    TS_ASSERT_THROWS(bank[0], const std::runtime_error &);
    bank.add(det1);
    bank.add(det2);
    bank.add(det3);

    ParameterMap_sptr pmap(new ParameterMap());
    pmap->setInstrument(instrument.get());
    ObjCompAssembly pbank(&bank, pmap.get());

    TS_ASSERT_EQUALS(pbank.nelements(), 3);
    std::shared_ptr<IComponent> det1copy;
    det1copy = pbank[0];

    TS_ASSERT_EQUALS(det1->getName(), det1copy->getName());
    // show that they are the same object
    det1->setName("ChangedName");
    TS_ASSERT_EQUALS(det1->getName(), det1copy->getName());

    auto &componentInfo = pmap->mutableComponentInfo();
    componentInfo.setPosition(det2->index(), V3D(1, 1, 1));
    std::shared_ptr<IComponent> det2copy;
    det2copy = pbank[1];
    TS_ASSERT_DIFFERS(det2->getPos(), det2copy->getPos());
  }

  void testGetParent() {
    LegacyComponent parent("Parent", V3D(1, 1, 1), Quat(1, 1, 1, 1));

    ObjCompAssembly q("Child", &parent);

    ParameterMap_sptr pmap(new ParameterMap());
    ObjCompAssembly pq(&q, pmap.get());

    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), parent.getName());
    TS_ASSERT_EQUALS(pq.getParent()->getPos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(pq.getParent()->getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void testType() {
    ObjCompAssembly comp("name");

    ParameterMap_sptr pmap(new ParameterMap());
    ObjCompAssembly pcomp(&comp, pmap.get());

    TS_ASSERT_EQUALS(pcomp.type(), "ObjCompAssembly");
  }
  void testCreateOutlineCylinder() {
    std::stringstream obj_str;
    obj_str << "<cylinder id=\"stick\">";
    obj_str << "<centre-of-bottom-base ";
    obj_str << R"(x="0" y="0" z="0" />)";
    obj_str << R"(<axis x="0" y="1" z="0" /> )";
    obj_str << "<radius val=\"0.1\" />";
    obj_str << "<height val=\"0.2\" />";
    obj_str << "</cylinder>";
    std::shared_ptr<IObject> s = Mantid::Geometry::ShapeFactory().createShape(obj_str.str());

    ObjCompAssembly bank("BankName");
    LegacyComponent *det1 = new ObjComponent("Det1Name", s);
    det1->setPos(V3D(0, -0.1, 0));
    LegacyComponent *det2 = new ObjComponent("Det2Name", s);
    det2->setPos(V3D(0, 0.1, 0));
    LegacyComponent *det3 = new ObjComponent("Det3Name", s);
    det3->setPos(V3D(0, 0.3, 0));

    bank.add(det1);
    bank.add(det2);
    bank.add(det3);

    std::shared_ptr<IObject> shape = bank.createOutline();
    TS_ASSERT(shape);

    detail::ShapeInfo::GeometryShape otype;
    std::vector<V3D> vectors;
    double radius, height, innerRadius;
    shape->GetObjectGeom(otype, vectors, innerRadius, radius, height);

    TS_ASSERT_EQUALS(otype, detail::ShapeInfo::GeometryShape::CYLINDER);
    TS_ASSERT_EQUALS(radius, 0.1);
    TS_ASSERT_EQUALS(height, 0.6);

    ParameterMap_sptr pmap(new ParameterMap());
    std::shared_ptr<ObjCompAssembly> pcomp(new ObjCompAssembly(&bank, pmap.get()));
    std::shared_ptr<LegacyComponent> ic = std::dynamic_pointer_cast<LegacyComponent>(pcomp);
    std::shared_ptr<ICompAssembly> ica = std::dynamic_pointer_cast<ICompAssembly>(ic);
  }
};
