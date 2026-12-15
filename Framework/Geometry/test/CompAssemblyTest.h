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
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include <cmath>
#include <cxxtest/TestSuite.h>
#include <string>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V3D;

/** CompAssembly is a view of an assembly of a beamline. Its children are those of the assembly in the beamline's
 * ComponentInfo, as views made on demand.
 */
class CompAssemblyTest : public CxxTest::TestSuite {
public:
  void test_a_view_of_an_assembly() {
    auto const bank = setUpGetChildren();
    TS_ASSERT_EQUALS(bank->getName(), "BankName");
    TS_ASSERT_EQUALS(bank->type(), "CompAssembly");
    TS_ASSERT_EQUALS(bank->getParent()->getName(), "instrument");
    TS_ASSERT_EQUALS(bank->getPos(), V3D(1, 2, 3));
  }

  void test_getChild_gives_views_of_the_children() {
    auto const bank = setUpGetChildren();
    TS_ASSERT_EQUALS(bank->nelements(), 4);
    auto const &componentInfo = *bank->beamline()->componentInfo;
    auto const &children = componentInfo.children(bank->index());
    for (int i = 0; i < bank->nelements(); ++i) {
      TS_ASSERT_EQUALS(bank->getChild(i)->index(), children[i]);
      TS_ASSERT_EQUALS((*bank)[i]->index(), children[i]);
    }
    TS_ASSERT_EQUALS(bank->getChild(3)->getName(), "ChildBank");
    TS_ASSERT(std::dynamic_pointer_cast<const ICompAssembly>(bank->getChild(3)));
  }

  void test_GetChildren_NonRecursive() {
    auto const bank = setUpGetChildren();
    TS_ASSERT_EQUALS(bank->nelements(), 4);
    std::vector<IComponent_const_sptr> kids;
    bank->getChildren(kids, false);
    TS_ASSERT_EQUALS(kids.size(), 4);
    TS_ASSERT_EQUALS(kids[0]->getName(), "Det1Name");
  }

  void test_GetChildren_Recursive() {
    auto const bank = setUpGetChildren();
    TS_ASSERT_EQUALS(bank->nelements(), 4);
    std::vector<IComponent_const_sptr> kids;
    bank->getChildren(kids, true);
    TS_ASSERT_EQUALS(kids.size(), 9);
    TS_ASSERT_EQUALS(kids[0]->getName(), "Det1Name");
    TS_ASSERT_EQUALS(kids[8]->getName(), "ChildDet1Name");
  }

  void testGetComponentByName() {
    // put together a bare "deep" instrument
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "deep_instrument");
    auto const group1 = builder.addAssembly(root, "group1");
    for (int colnum = 1; colnum <= 5; ++colnum) {
      auto const column = builder.addAssembly(group1, "column" + std::to_string(colnum));
      for (int banknum = 5 * (colnum - 1) + 1; banknum <= 5 * (colnum); ++banknum) {
        builder.addAssembly(column, "bank" + std::to_string(banknum));
      }
    }
    Instrument_const_sptr const instr = Instrument::fromBeamline(builder.build());

    // look for each bank - recursing down three levels
    for (int i = 1; i < 26; ++i) {
      auto const bankname = "bank" + std::to_string(i);
      auto temp = instr->getComponentByName(bankname, 3);
      TS_ASSERT(bool(temp));
      TS_ASSERT_EQUALS(temp->getName(), bankname);
    }

    // look for bank13 - recursing all the way down the instrument tree
    std::string const bankname("bank13");
    auto temp = instr->getComponentByName(bankname);
    TS_ASSERT(bool(temp));
    TS_ASSERT_EQUALS(temp->getName(), bankname);

    // look for bank13 again - recursing just one level (should fail)
    temp = instr->getComponentByName(bankname, 1);
    TS_ASSERT(!bool(temp));
  }

  void test_getComponentByName_searches_past_a_structured_detector() {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "root");
    Mantid::Beamline::StructuredGridComponent grid;
    grid.nX = 1;
    grid.nY = 1;
    grid.xVertices = {0, 1, 0, 1};
    grid.yVertices = {0, 0, 1, 1};
    grid.idStart = 0;
    grid.idFillByFirstY = true;
    grid.idStepByRow = 1;
    grid.idStep = 1;
    builder.addStructuredPixels(builder.addStructuredBank(root, "structured", V3D(), Quat(), grid));
    auto const middle = builder.addAssembly(builder.addAssembly(root, "other"), "middle");
    builder.addComponent(middle, "target");
    Instrument_const_sptr const instrument = Instrument::fromBeamline(builder.build());

    auto const found = instrument->getComponentByName("target");
    TS_ASSERT(found);
    TS_ASSERT_EQUALS(found->getName(), "target");
  }

  void testClone() {
    auto const bank = setUpGetChildren();
    std::unique_ptr<IComponent> const clone(bank->clone());
    auto const *const assembly = dynamic_cast<CompAssembly const *>(clone.get());
    TS_ASSERT(assembly);
    TS_ASSERT_EQUALS(assembly->index(), bank->index());
    TS_ASSERT_EQUALS(assembly->nelements(), 4);
  }

  void testTranslate_moves_the_children() {
    auto const bank = setUpGetChildren(true);
    auto const child = bank->getChild(0);
    auto const before = child->getPos();
    bank->translate(V3D(5, 6, 7));
    TS_ASSERT_EQUALS(bank->getPos(), V3D(6, 8, 10));
    // A view made before the move reads the beamline, so sees it too
    TS_ASSERT_EQUALS(child->getPos(), before + V3D(5, 6, 7));
    TS_ASSERT_EQUALS(child->getRelativePos(), V3D());
  }

  void testRotate_turns_the_children() {
    auto const bank = setUpGetChildren(true);
    auto const childBank = bank->getChild(3);
    TS_ASSERT_EQUALS(childBank->getPos(), V3D(2, 2, 3));
    bank->setRot(Quat(90, V3D(0, 0, 1)));
    TS_ASSERT_EQUALS(childBank->getRelativePos(), V3D(1, 0, 0));
    TS_ASSERT_EQUALS(childBank->getPos(), V3D(1, 3, 3));
  }

  void test_an_assembly_of_a_base_instrument_cannot_be_moved() {
    auto const bank = setUpGetChildren();
    TS_ASSERT_THROWS(bank->translate(V3D(5, 6, 7)), std::logic_error const &);
  }

  void test_That_The_Bounding_Box_Is_The_Correct_Size_For_All_Of_The_Constituents() {
    std::shared_ptr<CompAssembly> bank = ComponentCreationHelper::createTestAssemblyOfFourCylinders();
    TS_ASSERT(bank);
    TS_ASSERT_EQUALS(bank->nelements(), 4);

    BoundingBox bbox;
    bank->getBoundingBox(bbox);
    TS_ASSERT_DELTA(bbox.xMin(), 0.5, 1e-08);
    TS_ASSERT_DELTA(bbox.xMax(), 4.5, 1e-08);
    TS_ASSERT_DELTA(bbox.yMin(), 0.0, 1e-08);
    TS_ASSERT_DELTA(bbox.yMax(), 1.5, 1e-08);
    TS_ASSERT_DELTA(bbox.zMin(), -0.5, 1e-08);
    TS_ASSERT_DELTA(bbox.zMax(), 0.5, 1e-08);
  }

  void testMultipleCompAssemblyRelativeTranslate() {
    V3D translate1(5, 6, 7);
    V3D translate2(-16, -17, -18);
    V3D translate3(2, 10, 3);
    V3D translate4(-1, -100, -8);

    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "Instrument");
    auto const parent = builder.addAssembly(root, "parent", V3D(100, 100, 100));
    auto const child = builder.addAssembly(parent, "child", V3D(6, 7, 8));
    builder.addComponent(child, "det1", V3D(-10, -10, -10));
    auto const instrument = ComponentCreationHelper::writableCopy(*Instrument::fromBeamline(builder.build()));

    auto const parentView = view("parent", *instrument);
    auto const childView = view("child", *instrument);
    auto const detView = view("det1", *instrument);
    V3D instPos = instrument->getPos();
    V3D parentPos = parentView->getPos();
    V3D childPos = childView->getPos();
    V3D detPos = detView->getPos();

    instrument->translate(translate1);
    parentView->translate(translate2);
    childView->translate(translate3);
    detView->translate(translate4);
    TS_ASSERT_EQUALS(instrument->getPos(), translate1 + instPos);
    TS_ASSERT_EQUALS(parentView->getPos(), translate1 + translate2 + parentPos);
    TS_ASSERT_EQUALS(childView->getPos(), translate1 + translate2 + translate3 + childPos);
    TS_ASSERT_EQUALS(detView->getPos(), translate1 + translate2 + translate3 + translate4 + detPos);
  }

  void test_get_component_by_name_with_rect_detectors() {
    BeamlineBuilder builder;
    auto const inst = builder.addAssembly(BeamlineBuilder::noParent, "inst");
    auto const monitors = builder.addAssembly(inst, "monitors");
    for (size_t i = 0; i < 5; i++) {
      builder.addComponent(monitors, "monitor " + std::to_string(i));
    }
    auto const detectors = builder.addAssembly(inst, "detectors");
    builder.addAssembly(detectors, "bank 1");
    builder.addAssembly(detectors, "bank 11");
    builder.addAssembly(detectors, "bank 111");

    // add some rectangular detectors
    auto const cuboidShape = ComponentCreationHelper::createCuboid(0.5);
    for (int i = 0; i < 15; i++) {
      Mantid::Beamline::PixelGridComponent grid;
      grid.nX = 4;
      grid.xStart = -2.0;
      grid.xStep = 1.0;
      grid.nY = 6;
      grid.yStart = -3.0;
      grid.yStep = 1.0;
      grid.idStart = 1000 * (i + 1);
      grid.idFillOrder = {'y', 'x', 'z'};
      grid.idStepByRow = 10;
      grid.idStep = 1;
      builder.addRectangularBank(detectors, "Rectangle bank " + std::to_string(i), V3D(), Quat(), grid, cuboidShape);
    }

    // and a couple more assemblies
    builder.addAssembly(detectors, "bank 12");
    builder.addAssembly(detectors, "bank 121");
    Instrument_const_sptr const instrument = Instrument::fromBeamline(builder.build());

    TS_ASSERT_EQUALS(instrument->getComponentByName("bank 1")->getFullName(), "inst/detectors/bank 1");
    TS_ASSERT_EQUALS(instrument->getComponentByName("inst/detectors/bank 1")->getFullName(), "inst/detectors/bank 1");
    TS_ASSERT_EQUALS(instrument->getComponentByName("monitor 2")->getFullName(), "inst/monitors/monitor 2");
    TS_ASSERT_EQUALS(instrument->getComponentByName("Rectangle bank 2")->getFullName(),
                     "inst/detectors/Rectangle bank 2");
    TS_ASSERT_EQUALS(instrument->getComponentByName("bank 12")->getFullName(), "inst/detectors/bank 12");
    TS_ASSERT_EQUALS(instrument->getComponentByName("bank 121")->getFullName(), "inst/detectors/bank 121");
    TS_ASSERT_EQUALS(instrument->getComponentByName("bank 11")->getFullName(), "inst/detectors/bank 11");
    TS_ASSERT_EQUALS(instrument->getComponentByName("bank 111")->getFullName(), "inst/detectors/bank 111");
    TS_ASSERT_EQUALS(instrument->getComponentByName("Rectangle bank 1(1,1)")->getFullName(),
                     "inst/detectors/Rectangle bank 1/Rectangle bank 1(x=1)/Rectangle bank "
                     "1(1,1)");
    TS_ASSERT_EQUALS(instrument->getComponentByName("Rectangle bank 11(1,1)")->getFullName(),
                     "inst/detectors/Rectangle bank 11/Rectangle bank 11(x=1)/Rectangle "
                     "bank 11(1,1)");
    TS_ASSERT_EQUALS(
        instrument->getComponentByName("inst/detectors/Rectangle bank 4/Rectangle bank 4(3,5)")->getFullName(),
        "inst/detectors/Rectangle bank 4/Rectangle bank 4(x=3)/Rectangle bank "
        "4(3,5)");
    TS_ASSERT_EQUALS(instrument->getComponentByName("Rectangle bank 11")->getFullName(),
                     "inst/detectors/Rectangle bank 11");
  }

private:
  /// An assembly named BankName at (1, 2, 3) holding three components named Det1Name, then an assembly named
  /// ChildBank at (1, 0, 0) relative holding five named ChildDet1Name. Writable, as a workspace's, if asked.
  static std::shared_ptr<CompAssembly> setUpGetChildren(bool const writable = false) {
    BeamlineBuilder builder;
    auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
    auto const bank = builder.addAssembly(root, "BankName", V3D(1, 2, 3));
    for (int i = 0; i < 3; i++) {
      builder.addComponent(bank, "Det1Name");
    }
    auto const childbank = builder.addAssembly(bank, "ChildBank", V3D(1, 0, 0));
    for (int i = 0; i < 5; i++) {
      builder.addComponent(childbank, "ChildDet1Name");
    }
    Instrument_const_sptr instrument = Instrument::fromBeamline(builder.build());
    if (writable) {
      instrument = ComponentCreationHelper::writableCopy(*instrument);
    }
    auto const assembly = std::const_pointer_cast<CompAssembly>(
        std::dynamic_pointer_cast<const CompAssembly>(instrument->getComponentByName("BankName")));
    TS_ASSERT(assembly);
    return assembly;
  }

  /// A view of the named component. Each view is an object of its own, so it may be had mutable.
  static std::shared_ptr<IComponent> view(std::string const &name, Instrument const &instrument) {
    return std::const_pointer_cast<IComponent>(instrument.getComponentByName(name));
  }
};
