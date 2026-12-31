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
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid::Geometry;
using ComponentCreationHelper::createMinimalObjComponent;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

class ParObjCompAssemblyTest : public CxxTest::TestSuite {
public:
  void testNameValueConstructor() {
    // A parametrized component is a view of a beamline, so the assembly sits in an instrument, which owns it
    auto const instrument = std::make_shared<Instrument>();
    auto *q = new ObjCompAssembly("Name");
    instrument->add(q);
    auto const beamline = instrument->makeOwnedBeamline();
    ObjCompAssembly pq(q, beamline);

    TS_ASSERT_EQUALS(pq.nelements(), 0);
    TS_ASSERT_THROWS(pq[0], const std::runtime_error &);

    TS_ASSERT_EQUALS(pq.getName(), "Name");
    // The instrument at the origin is the parent
    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getRelativePos(), V3D(0, 0, 0));
    TS_ASSERT_EQUALS(pq.getRelativeRot(), Quat(1, 0, 0, 0));
    // as the parent is at 0,0,0 GetPos should equal getRelativePos
    TS_ASSERT_EQUALS(pq.getRelativePos(), pq.getPos());
  }

  void testNameParentValueConstructor() {
    // An ObjCompAssembly can only hold ObjComponents, so the parent is a CompAssembly in an instrument
    auto const instrument = std::make_shared<Instrument>();
    auto *parent = new CompAssembly("Parent");
    instrument->add(parent);
    // name and parent
    auto *q = new ObjCompAssembly("Child", parent);
    auto const beamline = instrument->makeOwnedBeamline();
    ObjCompAssembly pq(q, beamline);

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
    // The bank sits in an instrument, which owns it, so that the beamline can be made
    auto const instrument = std::make_shared<Instrument>("Instrument");
    ObjCompAssembly &bank = *new ObjCompAssembly("BankName", instrument.get());
    Component *det1 = createMinimalObjComponent("Det1Name").release();
    Component *det2 = createMinimalObjComponent("Det2Name").release();
    Component *det3 = createMinimalObjComponent("Det3Name").release();
    TS_ASSERT_EQUALS(bank.nelements(), 0);
    TS_ASSERT_THROWS(bank[0], const std::runtime_error &);
    bank.add(det1);
    bank.add(det2);
    bank.add(det3);

    auto const beamline = instrument->makeOwnedBeamline();
    ObjCompAssembly pbank(&bank, beamline);

    TS_ASSERT_EQUALS(pbank.nelements(), 3);
    std::shared_ptr<IComponent> det1copy;
    det1copy = pbank[0];

    TS_ASSERT_EQUALS(det1->getName(), det1copy->getName());

    auto &componentInfo = beamline->mutableComponentInfo();
    componentInfo.setPosition(det2->index(), V3D(1, 1, 1));
    std::shared_ptr<IComponent> det2copy;
    det2copy = pbank[1];
    TS_ASSERT_DIFFERS(det2->getPos(), det2copy->getPos());
  }

  void testGetParent() {
    // The parent must be an assembly in the instrument for the child to be in its beamline
    auto const instrument = std::make_shared<Instrument>();
    auto *parent = new CompAssembly("Parent");
    parent->setPos(V3D(1, 1, 1));
    parent->setRot(Quat(1, 1, 1, 1));
    instrument->add(parent);

    auto *q = new ObjCompAssembly("Child", parent);

    auto const beamline = instrument->makeOwnedBeamline();
    ObjCompAssembly pq(q, beamline);

    TS_ASSERT(pq.getParent());
    TS_ASSERT_EQUALS(pq.getParent()->getName(), parent->getName());
    TS_ASSERT_EQUALS(pq.getParent()->getPos(), V3D(1, 1, 1));
    TS_ASSERT_EQUALS(pq.getParent()->getRelativeRot(), Quat(1, 1, 1, 1));
  }

  void testType() {
    auto const instrument = std::make_shared<Instrument>();
    auto *comp = new ObjCompAssembly("name");
    instrument->add(comp);
    auto const beamline = instrument->makeOwnedBeamline();
    ObjCompAssembly pcomp(comp, beamline);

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

    auto const instrument = std::make_shared<Instrument>();
    ObjCompAssembly &bank = *new ObjCompAssembly("BankName");
    instrument->add(&bank);
    Component *det1 = createMinimalObjComponent("Det1Name", s).release();
    det1->setPos(V3D(0, -0.1, 0));
    Component *det2 = createMinimalObjComponent("Det2Name", s).release();
    det2->setPos(V3D(0, 0.1, 0));
    Component *det3 = createMinimalObjComponent("Det3Name", s).release();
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

    auto const beamline = instrument->makeOwnedBeamline();
    auto const pcomp = std::make_shared<ObjCompAssembly>(&bank, beamline);
    std::shared_ptr<Component> ic = std::dynamic_pointer_cast<Component>(pcomp);
    std::shared_ptr<ICompAssembly> ica = std::dynamic_pointer_cast<ICompAssembly>(ic);
  }
};
