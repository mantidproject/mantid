// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
/*********************************************************************************
 *  PLEASE READ THIS!!!!!!!
 *
 *  This collection of functions MAY NOT be used in any test from a package
 *below
 *  Geometry (e.g. Kernel).
 *  Conversely, this file MAY NOT be modified to use anything from a package
 *  higher than Geometry (e.g. API, DataObjects, ...)
 *********************************************************************************/
//------------------------------------------------------------------------------
// Includes
//------------------------------------------------------------------------------
#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/IDetector.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/DetectorGroup.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument/ReferenceFrame.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidKernel/ConfigService.h"
#include "MantidKernel/DateAndTime.h"
#include "MantidKernel/FloatingPointComparison.h"
#include "MantidKernel/Matrix.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/UnitFactory.h"
#include "MantidKernel/V2D.h"
#include "MantidKernel/WarningSuppressions.h"

#include <Poco/Path.h>
#include <algorithm>
#include <memory>

using namespace Mantid::Geometry;
using Mantid::Kernel::Quat;
using Mantid::Kernel::V2D;
using Mantid::Kernel::V3D;

namespace ComponentCreationHelper {
//----------------------------------------------------------------------------------------------

/**
 * Return the XML for a capped cylinder
 */
std::string cappedCylinderXML(double radius, double height, const Mantid::Kernel::V3D &baseCentre,
                              const Mantid::Kernel::V3D &axis, const std::string &id) {
  std::ostringstream xml;
  xml << "<cylinder id=\"" << id << "\">"
      << "<centre-of-bottom-base x=\"" << baseCentre.X() << "\" y=\"" << baseCentre.Y() << "\" z=\"" << baseCentre.Z()
      << "\"/>"
      << "<axis x=\"" << axis.X() << "\" y=\"" << axis.Y() << "\" z=\"" << axis.Z() << "\"/>"
      << "<radius val=\"" << radius << "\" />"
      << "<height val=\"" << height << "\" />"
      << "</cylinder>";
  return xml.str();
}

/**
 * Create a capped cylinder object
 */
std::shared_ptr<CSGObject> createCappedCylinder(double radius, double height, const V3D &baseCentre, const V3D &axis,
                                                const std::string &id) {
  return ShapeFactory().createShape(cappedCylinderXML(radius, height, baseCentre, axis, id));
}

void addSourceToInstrument(Instrument_sptr &instrument, const V3D &sourcePos, const std::string &name) {
  ObjComponent *source = new ObjComponent(name, IObject_sptr(new CSGObject), instrument.get());
  source->setPos(sourcePos);
  instrument->add(source);
  instrument->markAsSource(source);
}

void addSourceToInstrument(BeamlineBuilder &builder, BeamlineBuilder::Node const parent, const V3D &sourcePos,
                           const std::string &name) {
  builder.setSource(builder.addObjComponent(parent, name, sourcePos, Quat(), std::make_shared<CSGObject>()));
}
//----------------------------------------------------------------------------------------------

/**
 * Return the XML for a hollow cylinder
 */
std::string hollowCylinderXML(double innerRadius, double outerRadius, double height,
                              const Mantid::Kernel::V3D &baseCentre, const Mantid::Kernel::V3D &axis,
                              const std::string &id) {
  std::ostringstream xml;
  xml << "<hollow-cylinder id=\"" << id << "\">"
      << "<centre-of-bottom-base x=\"" << baseCentre.X() << "\" y=\"" << baseCentre.Y() << "\" z=\"" << baseCentre.Z()
      << "\"/>"
      << "<axis x=\"" << axis.X() << "\" y=\"" << axis.Y() << "\" z=\"" << axis.Z() << "\"/>"
      << "<inner-radius val=\"" << innerRadius << "\" />"
      << "<outer-radius val=\"" << outerRadius << "\" />"
      << "<height val=\"" << height << "\" />"
      << "</hollow-cylinder>";
  return xml.str();
}

/**
 * Create a hollow cylinder object
 */
std::shared_ptr<CSGObject> createHollowCylinder(double innerRadius, double outerRadius, double height,
                                                const V3D &baseCentre, const V3D &axis, const std::string &id) {
  return ShapeFactory().createShape(hollowCylinderXML(innerRadius, outerRadius, height, baseCentre, axis, id));
}

void addSampleToInstrument(Instrument_sptr &instrument, const V3D &samplePos) {
  Component *sample = new Component("sample", instrument.get());
  instrument->setPos(samplePos);
  instrument->add(sample);
  instrument->markAsSamplePos(sample);
}

void addSampleToInstrument(BeamlineBuilder &builder, BeamlineBuilder::Node const root, const V3D &samplePos) {
  // As this helper always has, it moves the instrument rather than the sample
  builder.setRelativePosition(root, samplePos);
  builder.setSample(builder.addComponent(root, "sample"));
}

//----------------------------------------------------------------------------------------------

/**
 * Return the XML for a sphere.
 */
std::string sphereXML(double radius, const V3D &centre, const std::string &id) {
  std::ostringstream xml;
  xml << "<sphere id=\"" << id << "\">"
      << "<centre x=\"" << centre.X() << "\"  y=\"" << centre.Y() << "\" z=\"" << centre.Z() << "\" />"
      << "<radius val=\"" << radius << "\" />"
      << "</sphere>";
  return xml.str();
}

/**
 * Create a sphere object
 */
std::shared_ptr<CSGObject> createSphere(double radius, const V3D &centre, const std::string &id) {
  ShapeFactory shapeMaker;
  return shapeMaker.createShape(sphereXML(radius, centre, id));
}

std::string cuboidXML(double xHalfLength, double yHalfLength, double zHalfLength, const V3D &centrePos,
                      const std::string &id) {
  const double szX = xHalfLength;
  const double szY = (yHalfLength == -1.0 ? szX : yHalfLength);
  const double szZ = (zHalfLength == -1.0 ? szX : zHalfLength);

  // top\bottom along z
  V3D leftFrontBottom{szX, -szY, -szZ};
  V3D leftFrontTop{szX, -szY, szZ};
  V3D leftBackBottom{-szX, -szY, -szZ};
  V3D rightFrontBottom{szX, szY, -szZ};

  leftFrontBottom += centrePos;
  leftFrontTop += centrePos;
  leftBackBottom += centrePos;
  rightFrontBottom += centrePos;

  std::ostringstream xmlShapeStream;
  xmlShapeStream << " <cuboid id=\"" << id << "\"> "
                 << "<left-front-bottom-point x=\"" << leftFrontBottom.X() << "\" y=\"" << leftFrontBottom.Y()
                 << "\" z=\"" << leftFrontBottom.Z() << "\"  /> "
                 << "<left-front-top-point  x=\"" << leftFrontTop.X() << "\" y=\"" << leftFrontTop.Y() << "\" z=\""
                 << leftFrontTop.Z() << "\"  /> "
                 << "<left-back-bottom-point  x=\"" << leftBackBottom.X() << "\" y=\"" << leftBackBottom.Y()
                 << "\" z=\"" << leftBackBottom.Z() << "\"  /> "
                 << "<right-front-bottom-point  x=\"" << rightFrontBottom.X() << "\" y=\"" << rightFrontBottom.Y()
                 << "\" z=\"" << rightFrontBottom.Z() << "\"  /> "
                 << "</cuboid>";

  return xmlShapeStream.str();
}

//----------------------------------------------------------------------------------------------
/** Create a cuboid shape for your pixels */
std::shared_ptr<CSGObject> createCuboid(double xHalfLength, double yHalfLength, double zHalfLength,
                                        const V3D &centrePos, const std::string &id) {
  ShapeFactory shapeCreator;
  return shapeCreator.createShape(cuboidXML(xHalfLength, yHalfLength, zHalfLength, centrePos, id));
}

/**
 * Create a cuboid shape rotated around supplied axis and centered at the
 * origin.
 * @param xHalfLength thickness
 * @param yHalfLength width
 * @param zHalfLength height
 * @param angle rotation angle in radians
 * @param axis the axis to rotate around
 * @return a pointer to the cuboid shape
 */
std::shared_ptr<CSGObject> createCuboid(double xHalfLength, double yHalfLength, double zHalfLength, double angle,
                                        const Mantid::Kernel::V3D &axis) {
  // top\bottom along z
  V3D leftFrontBottom{xHalfLength, -yHalfLength, -zHalfLength};
  V3D leftFrontTop{xHalfLength, -yHalfLength, zHalfLength};
  V3D leftBackBottom{-xHalfLength, -yHalfLength, -zHalfLength};
  V3D rightFrontBottom{xHalfLength, yHalfLength, -zHalfLength};
  Quat rotation(angle, axis);
  auto rotMatrix = Mantid::Kernel::DblMatrix(rotation.getRotation());
  leftFrontBottom.rotate(rotMatrix);
  leftFrontTop.rotate(rotMatrix);
  leftBackBottom.rotate(rotMatrix);
  rightFrontBottom.rotate(rotMatrix);
  std::ostringstream xmlShapeStream;
  xmlShapeStream << " <cuboid id=\"detector-shape\"> "
                 << "<left-front-bottom-point x=\"" << leftFrontBottom.X() << "\" y=\"" << leftFrontBottom.Y()
                 << "\" z=\"" << leftFrontBottom.Z() << "\"  /> "
                 << "<left-front-top-point  x=\"" << leftFrontTop.X() << "\" y=\"" << leftFrontTop.Y() << "\" z=\""
                 << leftFrontTop.Z() << "\"  /> "
                 << "<left-back-bottom-point  x=\"" << leftBackBottom.X() << "\" y=\"" << leftBackBottom.Y()
                 << "\" z=\"" << leftBackBottom.Z() << "\"  /> "
                 << "<right-front-bottom-point  x=\"" << rightFrontBottom.X() << "\" y=\"" << rightFrontBottom.Y()
                 << "\" z=\"" << rightFrontBottom.Z() << "\"  /> "
                 << "</cuboid>";

  std::string xmlCuboidShape(xmlShapeStream.str());
  ShapeFactory shapeCreator;
  auto cuboidShape = shapeCreator.createShape(xmlCuboidShape);
  return cuboidShape;
}

//----------------------------------------------------------------------------------------------
/**
 * Create a component assembly at the origin made up of 4 cylindrical detectors
 */
std::shared_ptr<CompAssembly> createTestAssemblyOfFourCylinders() {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
  auto const bank = builder.addAssembly(root, "BankName");
  // One object
  auto pixelShape =
      ComponentCreationHelper::createCappedCylinder(0.5, 1.5, V3D(0.0, 0.0, 0.0), V3D(0., 1.0, 0.), "tube");
  // Four object components
  for (size_t i = 1; i < 5; ++i) {
    builder.addObjComponent(bank, "pixel", V3D(static_cast<double>(i), 0.0, 0.0), Quat(), pixelShape);
  }
  auto const instrument = Instrument::fromBeamline(builder.build());
  return std::dynamic_pointer_cast<CompAssembly>(
      std::const_pointer_cast<IComponent>(instrument->getComponentByName("BankName")));
}

/**
 * Create a hollow shell, i.e. the intersection of two spheres or radius r1 and
 * r2
 */
std::shared_ptr<CSGObject> createHollowShell(double innerRadius, double outerRadius, const V3D &centre) {
  std::string wholeXML = sphereXML(innerRadius, centre, "inner") + "\n" + sphereXML(outerRadius, centre, "outer") +
                         "\n" + "<algebra val=\"(outer (# inner))\" />";

  ShapeFactory shapeMaker;
  return shapeMaker.createShape(wholeXML);
}

// allow DetectorGroup in the below
GNU_DIAG_OFF("deprecated-declarations")
MSVC_DIAG_OFF(4996)

namespace {
/// Every detector of an instrument with the given detectors as children of its root
std::vector<std::shared_ptr<IDetector const>> detectorsOf(BeamlineBuilder const &builder) {
  std::shared_ptr<Instrument const> const instrument = Instrument::fromBeamline(builder.build());
  auto const detectorIDs = instrument->getDetectorIDs();
  std::vector<std::shared_ptr<IDetector const>> detectors;
  detectors.reserve(detectorIDs.size());
  // The instrument owns its detectors, so each shares ownership of the instrument
  std::transform(detectorIDs.cbegin(), detectorIDs.cend(), std::back_inserter(detectors),
                 [&instrument](auto const detectorID) {
                   return std::shared_ptr<IDetector const>(instrument, instrument->getDetector(detectorID).get());
                 });
  return detectors;
}

std::shared_ptr<DetectorGroup> groupOf(std::vector<std::shared_ptr<IDetector const>> const &detectors) {
  return std::make_shared<DetectorGroup>(detectors);
}
} // namespace

//----------------------------------------------------------------------------------------------
/**
 * Create a detector group containing 5 detectors
 */
std::shared_ptr<DetectorGroup> createDetectorGroupWith5CylindricalDetectors() {
  const int ndets = 5;
  auto detShape = ComponentCreationHelper::createCappedCylinder(0.5, 1.5, V3D(0.0, 0.0, 0.0), V3D(0., 1.0, 0.), "tube");
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
  for (int i = 0; i < ndets; ++i) {
    builder.addDetector(root, "d" + std::to_string(i), i + 1, V3D(static_cast<double>(i + 1), 2.0, 2.0), Quat(),
                        detShape);
  }
  return groupOf(detectorsOf(builder));
}

//----------------------------------------------------------------------------------------------
/**
 * Create a detector group containing N cylindrical detectors with gaps
 */
std::shared_ptr<DetectorGroup> createDetectorGroupWithNCylindricalDetectorsWithGaps(unsigned int nDet, double gap) {
  auto detShape = ComponentCreationHelper::createCappedCylinder(0.5, 1.5, V3D(0.0, 0.0, 0.0), V3D(0., 1.0, 0.), "tube");
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
  for (unsigned int i = 0; i < nDet; ++i) {
    builder.addDetector(root, "d" + std::to_string(i), static_cast<Mantid::detid_t>(i + 1),
                        V3D(double(-0.5 * nDet + i) + gap, 2.0, 2.0), Quat(), detShape);
  }
  return groupOf(detectorsOf(builder));
}

std::vector<std::shared_ptr<IDetector const>> createVectorOfCylindricalDetectors(const double R_min, const double R_max,
                                                                                 const double z0) {
  // One object
  double R0 = 0.5;
  double h = 1.5;
  auto detShape = ComponentCreationHelper::createCappedCylinder(R0, h, V3D(0.0, 0.0, 0.0), V3D(0., 1.0, 0.), "tube");

  auto NY = int(ceil(2 * R_max / h) + 1);
  auto NX = int(ceil(2 * R_max / R0) + 1);
  double y_bl = NY * h;
  double x_bl = NX * R0;

  double Rmin2(R_min * R_min), Rmax2(R_max * R_max);

  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument");
  int ic(0);
  for (int j = 0; j < NY; j++) {
    double y = -0.5 * y_bl + j * h;
    for (int i = 0; i < NX; i++) {
      double x = -0.5 * x_bl + i * R0;
      double Rsq = x * x + y * y;
      if (Rsq >= Rmin2 && Rsq < Rmax2) {
        builder.addDetector(root, "d" + std::to_string(ic), ic + 1, V3D(x, y, z0), Quat(), detShape);
      }

      ic++;
    }
  }
  return detectorsOf(builder);
}

//----------------------------------------------------------------------------------------------
/**
 * Create a group of detectors arranged in a ring;
 */
std::shared_ptr<DetectorGroup> createRingOfCylindricalDetectors(const double R_min, const double R_max,
                                                                const double z0) {

  return groupOf(createVectorOfCylindricalDetectors(R_min, R_max, z0));
}

MSVC_DIAG_ON(4996)
GNU_DIAG_ON("deprecated-declarations")
// end allow DetectorGroup

namespace {
using Node = BeamlineBuilder::Node;

/// The instrument a builder describes, made as a legacy tree over the built arrays. The tree must not be edited
/// afterwards: its arrays are already cached.
Instrument_sptr instrumentFrom(BeamlineBuilder const &builder) { return Instrument::fromBeamline(builder.build()); }

/// A source as addSourceToInstrument adds one: a shapeless ObjComponent.
void addSource(BeamlineBuilder &builder, Node const root, V3D const &position, std::string const &name = "moderator") {
  builder.setSource(builder.addObjComponent(root, name, position, Quat(), std::make_shared<CSGObject>()));
}

/// A sample as addSampleToInstrument adds one. That moves the instrument itself to the sample position, so callers
/// place the root there and the sample at its origin.
void addSample(BeamlineBuilder &builder, Node const root) { builder.setSample(builder.addComponent(root, "sample")); }

/// The pixel shape of the rectangular test banks.
std::shared_ptr<CSGObject> rectangularPixelShape(double const pixelSpacing) {
  double const cylHeight(0.0002);
  return createCappedCylinder(pixelSpacing / 2, cylHeight, V3D(0.0, -cylHeight / 2.0, 0.0), V3D(0., 1.0, 0.),
                              "pixel-shape");
}

/// A square grid of pixels with IDs filled along y first, as the rectangular test banks are initialized.
Mantid::Beamline::PixelGridComponent squareGrid(int const pixels, double const start, double const pixelSpacing,
                                                int const idStart) {
  Mantid::Beamline::PixelGridComponent grid;
  grid.nX = pixels;
  grid.nY = pixels;
  grid.xStart = start;
  grid.yStart = start;
  grid.xStep = pixelSpacing;
  grid.yStep = pixelSpacing;
  grid.idStart = idStart;
  grid.idStep = 1;
  grid.idStepByRow = pixels;
  grid.idFillOrder = {'y', 'x', 'z'};
  return grid;
}

/// The outline ObjCompAssembly::createOutline gives a tube of pixels at these positions relative to the tube.
std::shared_ptr<IObject> tubeOutline(std::shared_ptr<CSGObject> const &pixelShape,
                                     std::vector<V3D> const &pixelPositions) {
  return ObjCompAssembly::createOutline(pixelPositions, pixelShape);
}

/// A bank of width x height spherical pixels, numbered on from earlier calls, as sansInstrument has always made them.
void addSansBank(BeamlineBuilder &builder, Node const parent, size_t const width, size_t const height) {
  static int bankNo = 1;
  static size_t id = 1;
  auto const bank =
      builder.addAssembly(parent, "Bank" + std::to_string(bankNo++), V3D{double(width) / 2, double(height) / 2, 0});
  for (size_t i = 0; i < width; ++i) {
    for (size_t j = 0; j < height; ++j) {
      builder.addDetector(bank, "pixel", int(id++), V3D{double(i), double(j), double(0)}, Quat(),
                          createSphere(0.01 /*1cm*/, V3D(0, 0, 0), "1"));
    }
  }
}
} // namespace

Instrument_sptr createTestInstrumentCylindrical(int num_banks, const Mantid::Kernel::V3D &sourcePos,
                                                const Mantid::Kernel::V3D &samplePos, const double cylRadius,
                                                const double cylHeight, const std::string &instrumentName) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, instrumentName, samplePos);

  // One object
  auto pixelShape = ComponentCreationHelper::createCappedCylinder(cylRadius, cylHeight, V3D(0.0, -cylHeight / 2.0, 0.0),
                                                                  V3D(0., 1.0, 0.), "pixel-shape");

  // Just increment pixel IDs
  int pixelID = 1;

  for (int banknum = 1; banknum <= num_banks; banknum++) {
    auto const bank = builder.addAssembly(root, "bank" + std::to_string(banknum), V3D(0.0, 0.0, 5.0 * banknum));
    // Nine object components
    for (int i = -1; i < 2; ++i) {
      for (int j = -1; j < 2; ++j) {
        std::ostringstream lexer;
        lexer << "pixel-(" << j << ";" << i << ")";
        const double xpos = j * (cylRadius * 2.0);
        const double ypos = i * cylHeight;
        builder.addDetector(bank, lexer.str(), pixelID++, V3D(xpos, ypos, 0.0), Quat(), pixelShape);
      }
    }
  }

  addSource(builder, root, sourcePos);
  addSample(builder, root);
  return instrumentFrom(builder);
}

Mantid::Geometry::Instrument_sptr
createCylInstrumentWithVerticalOffsetsSpecified(size_t nTubes, const std::vector<double> &verticalOffsets,
                                                size_t nDetsPerTube, double xMin, double xMax, double yMin,
                                                double yMax) {
  // Pixel shape
  const double ySpan = (yMax - yMin);
  const double xSpan = (xMax - xMin);
  const double tubeDiameter = xSpan / static_cast<double>(nTubes); // No gaps between tubes
  const double cylRadius = tubeDiameter / 2;                       // No gaps between tubes
  const double cylHeight = ySpan / static_cast<double>(nDetsPerTube);
  const double bankZPos = 2;
  const double sourceZPos = -10;
  const double sampleZPos = 0;

  auto pixelShape = ComponentCreationHelper::createCappedCylinder(cylRadius, cylHeight, V3D(0.0, 0.0, 0.0),
                                                                  V3D(0., 1.0, 0.), "pixel-shape");
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "instrument_with_tubes", V3D(0, 0, sampleZPos));
  builder.setReferenceFrame(
      std::make_shared<ReferenceFrame>(Mantid::Geometry::Y /*up*/, Mantid::Geometry::Z /*along*/, Left, "0,0,0"));
  auto const bank = builder.addAssembly(root, "sixteenpack", V3D(0, 0, bankZPos));
  std::vector<V3D> pixelPositions(nDetsPerTube);
  for (size_t j = 0; j < nDetsPerTube; ++j) {
    pixelPositions[j] = V3D(0, static_cast<double>(j) * cylHeight, 0);
  }
  for (size_t i = 0; i < nTubes; ++i) {
    // Each tube has its own outline, as createOutline() gives
    auto const tube = builder.addOutlineAssembly(
        bank, "tube" + std::to_string(i),
        V3D(xMin + static_cast<double>(i) * tubeDiameter, -ySpan / 2 + verticalOffsets[i], 0), Quat(),
        tubeOutline(pixelShape, pixelPositions));
    for (size_t j = 0; j < nDetsPerTube; ++j) {
      auto id = static_cast<int>(i * nDetsPerTube + j);
      builder.addDetector(tube, "det-" + std::to_string(id), id, pixelPositions[j], Quat(), pixelShape);
    }
  }
  addSource(builder, root, V3D(0, 0, sourceZPos));
  addSample(builder, root);
  return instrumentFrom(builder);
}

/** create instrument with cylindrical detectors located in specific positions
 *
 *
 */
bool double_cmprsn(double x1, double x2) {
  const double TOL(1.e-4);
  return Mantid::Kernel::withinRelativeDifference(x1, x2, TOL);
}
Mantid::Geometry::Instrument_sptr createCylInstrumentWithDetInGivenPositions(const std::vector<double> &L2,
                                                                             const std::vector<double> &polar,
                                                                             const std::vector<double> &azim,
                                                                             const std::string &instrumentName) {
  // find characteristic sizes of the detectors;
  double dAzi_min(FLT_MAX);
  double dPol_min(FLT_MAX);
  double L2_min(FLT_MAX);
  double dAzi, dPol;
  std::vector<double> az(azim);
  std::vector<double> po(polar);
  std::sort(az.begin(), az.end());
  std::sort(po.begin(), po.end());
  // very crude identification of interdetector distance; no need in more
  // accurate caluclations for example;
  for (size_t i = 0; i < L2.size(); i++) {
    if (L2[i] < L2_min)
      L2_min = L2[i];
    for (size_t j = i + 1; j < L2.size(); j++) {
      if (!double_cmprsn(az[i], az[j])) {
        dAzi = std::fabs(az[i] - az[j]);
        if (dAzi < dAzi_min)
          dAzi_min = dAzi;
      }
      if (!double_cmprsn(po[i], po[j])) {
        dPol = std::fabs(po[i] - po[j]);
        if (dPol < dPol_min)
          dPol_min = dPol;
      }
    }
  }
  double cylRadius = L2_min * sin(dAzi_min * 0.5);
  double cylHeight = 2 * L2_min * sin(dPol_min * 0.5);

  // One object
  auto pixelShape = ComponentCreationHelper::createCappedCylinder(cylRadius, cylHeight, V3D(0.0, -cylHeight / 2.0, 0.0),
                                                                  V3D(0., 1.0, 0.), "pixel-shape");
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, instrumentName);
  // one bank
  auto const bank = builder.addAssembly(root, "det_ass");
  // Just increment pixel ID's
  int pixelID = 1;
  for (size_t i = 0; i < azim.size(); i++) {
    double zpos = L2[i] * cos(polar[i]);
    double xpos = L2[i] * sin(polar[i]) * cos(azim[i]);
    double ypos = L2[i] * sin(polar[i]) * sin(azim[i]);
    builder.addDetector(bank, "det" + std::to_string(i), pixelID++, V3D(xpos, ypos, zpos), Quat(), pixelShape);
  }

  addSource(builder, root, V3D(0.0, 0.0, -L2_min));
  addSample(builder, root);
  return instrumentFrom(builder);
}

//----------------------------------------------------------------------------------------------

/// Adds a rectangular bank to a legacy tree, for tests that build one by hand.
void addRectangularBank(Instrument &testInstrument, int idStart, int pixels, double pixelSpacing,
                        const std::string &bankName, const V3D &bankPos, const Quat &bankRot) {

  const double cylRadius(pixelSpacing / 2);
  const double cylHeight(0.0002);
  // One object
  auto pixelShape = ComponentCreationHelper::createCappedCylinder(cylRadius, cylHeight, V3D(0.0, -cylHeight / 2.0, 0.0),
                                                                  V3D(0., 1.0, 0.), "pixel-shape");

  auto *bank = new RectangularDetector(bankName);
  bank->initialize(pixelShape, pixels, 0.0, pixelSpacing, pixels, 0.0, pixelSpacing, idStart, true, pixels);

  // Mark them all as detectors
  for (int x = 0; x < pixels; x++)
    for (int y = 0; y < pixels; y++) {
      std::shared_ptr<Detector> detector = bank->getAtXY(x, y);
      if (detector)
        // Mark it as a detector (add to the instrument cache)
        testInstrument.markAsDetector(detector.get());
    }

  testInstrument.add(bank);
  bank->setPos(bankPos);
  bank->setRot(bankRot);
}

/// Adds a rectangular bank of capped-cylinder pixels to an instrument being built.
void addRectangularBank(BeamlineBuilder &builder, BeamlineBuilder::Node const parent, int idStart, int pixels,
                        double pixelSpacing, const std::string &bankName, const V3D &bankPos, const Quat &bankRot) {
  builder.addRectangularBank(parent, bankName, bankPos, bankRot, squareGrid(pixels, 0.0, pixelSpacing, idStart),
                             rectangularPixelShape(pixelSpacing));
}

namespace {
/// The instrument createTestInstrumentRectangular makes, still to be built.
BeamlineBuilder rectangularBuilder(int num_banks, int pixels, double pixelSpacing, double bankDistanceFromSample,
                                   bool addMonitor, const std::string &instrumentName) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, instrumentName);
  for (int banknum = 1; banknum <= num_banks; banknum++) {
    // Each bank has its own pixel shape, as addRectangularBank gives
    builder.addRectangularBank(root, "bank" + std::to_string(banknum), V3D(0.0, 0.0, bankDistanceFromSample * banknum),
                               Quat(), squareGrid(pixels, 0.0, pixelSpacing, banknum * pixels * pixels),
                               rectangularPixelShape(pixelSpacing));
  }

  if (addMonitor) {
    builder.addDetector(root, "test-monitor", 2 /*detector id*/, V3D(), Quat(), nullptr, /*isMonitor*/ true);
  }

  addSource(builder, root, V3D(0.0, 0.0, -10.0), "source");
  addSample(builder, root);
  return builder;
}
} // namespace

//----------------------------------------------------------------------------------------------
/**
 * Create an test instrument with n panels of rectangular detectors,
 * pixels*pixels in size, a source and spherical sample shape.
 *
 * Banks' lower-left corner is at position (0,0,5*banknum) and they go up to
 * (pixels*0.008, pixels*0.008, Z)
 * Pixels are 4 mm wide.
 *
 * @param num_banks :: number of rectangular banks to create
 * @param pixels :: number of pixels in each direction.
 * @param pixelSpacing :: padding between pixels
 * @param bankDistanceFromSample :: How far the bank is from the sample
 * @param addMonitor :: whether to add a monitor detector to the instrument
 * @param instrumentName :: the name of the new instrument
 */
Instrument_sptr createTestInstrumentRectangular(int num_banks, int pixels, double pixelSpacing,
                                                double bankDistanceFromSample, bool addMonitor,
                                                const std::string &instrumentName) {
  return instrumentFrom(
      rectangularBuilder(num_banks, pixels, pixelSpacing, bankDistanceFromSample, addMonitor, instrumentName));
}

Instrument_sptr createTestInstrumentRectangularWithExtendedDetectorSpace(int num_banks, int pixels,
                                                                         std::shared_ptr<const IObject> extendedSpace) {
  auto builder = rectangularBuilder(num_banks, pixels, 0.008, 5.0, false, "basic_rect");
  builder.addObjComponent(0 /*the root*/, "extended-detector-space", V3D(0.0, 0.0, 0.0), Quat(),
                          std::move(extendedSpace));
  return instrumentFrom(builder);
}

namespace {
/// Rectangular banks centred at (banknum, 0, 0), turned 90 degrees about the vertical to face the sample.
Instrument_sptr createFacingRectangularBanks(std::string const &instrumentName, std::string const &bankPrefix,
                                             bool const numberBanks, int const num_banks, int const pixels,
                                             double const pixelSpacing) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, instrumentName);
  auto const pixelShape = rectangularPixelShape(pixelSpacing);
  for (int banknum = 1; banknum <= num_banks; banknum++) {
    auto const bankName = numberBanks ? bankPrefix + std::to_string(banknum) : bankPrefix;
    builder.addRectangularBank(
        root, bankName, V3D(1.0 * banknum, 0.0, 0.0), Quat(90.0, V3D(0, 1, 0)),
        squareGrid(pixels, -pixels * pixelSpacing / 2.0, pixelSpacing, (banknum - 1) * pixels * pixels), pixelShape);
  }
  addSource(builder, root, V3D(0.0, 0.0, -10.0));
  addSample(builder, root);
  return instrumentFrom(builder);
}
} // namespace

//----------------------------------------------------------------------------------------------
/**
 * Create an test instrument with n panels of rectangular detectors,
 * pixels*pixels in size, a source and spherical sample shape.
 *
 * Banks are centered at (1*banknum, 0, 0) and are facing 0,0.
 * Pixels are 4 mm wide.
 *
 * @param num_banks: number of rectangular banks to create
 * @param pixels : number of pixels in each direction.
 * @param pixelSpacing : padding between pixels
 * @param instrumentName : the name of the new instrument
 */
Instrument_sptr createTestInstrumentRectangular2(int num_banks, int pixels, double pixelSpacing,
                                                 const std::string &instrumentName) {
  return createFacingRectangularBanks(instrumentName, "bank", true, num_banks, pixels, pixelSpacing);
}

/**
 * Create an test instrument with multiple nameless banks. Used for testing
 * behaviour of name handling implementation in saveInstrument
 *
 * Banks are centered at (1*banknum, 0, 0) and are facing 0,0.
 * Pixels are 4 mm wide.
 *
 * @param num_banks: number of rectangular banks to create
 * @param pixels :: number of pixels in each direction.
 * @param pixelSpacing :: padding between pixels
 */
Instrument_sptr createTestUnnamedRectangular2(int num_banks, int pixels, double pixelSpacing) {
  return createFacingRectangularBanks("", "", false, num_banks, pixels, pixelSpacing);
}

std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>> makeWrappers(Instrument const &instrument,
                                                                                      ParameterMap *pmap) {
  if (!pmap) {
    return instrument.makeBaseBeamline();
  }
  pmap->setInstrument(&instrument);
  auto const [componentInfo, detectorInfo] = instrument.cachedBeamline();
  return instrument.makeWrappers(*pmap, *componentInfo, *detectorInfo);
}

Instrument_sptr writableCopy(Instrument const &instrument) {
  if (instrument.isParametrized()) {
    throw std::invalid_argument("writableCopy: needs a base instrument");
  }
  auto const &beamline = instrument.beamline();
  // As a workspace's beamline is made: through a parameter map attached to the instrument
  ParameterMap pmap;
  auto [componentInfo, detectorInfo] = instrument.makeBeamline(pmap);
  auto copy = makeBeamlineRef(std::move(componentInfo), std::move(detectorInfo), beamline->metadata);
  copy.writable = true;
  copy.base = beamline;
  return std::make_shared<Instrument>(std::make_shared<BeamlineRef>(std::move(copy)));
}

/**
 * createEmptyInstrument, creates a geometrically nonsensical instrument
 * specifically to be populated with detectors. Components are added to
 * satisfy basic checks in algorithms.
 */
Instrument_sptr createEmptyInstrument() {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "");
  // A source
  builder.setSource(
      builder.addObjComponent(root, "place_holder", V3D(0, 0, 0), Quat(), createSphere(0.01, V3D(0, 0, 0), "1")));
  // A sample
  builder.setSample(builder.addComponent(root, "place_holder"));
  return instrumentFrom(builder);
}

namespace {
/// The source, sample and point detector shared by the minimal instruments, beam along `along`.
void addMinimalComponents(BeamlineBuilder &builder, Node const root, V3D const &sourcePos, V3D const &samplePos,
                          Quat const &sourceRot = Quat()) {
  builder.setSource(
      builder.addObjComponent(root, "source", sourcePos, sourceRot, createSphere(0.01 /*1cm*/, V3D(0, 0, 0), "1")));
  builder.setSample(builder.addComponent(root, "some-surface-holder", samplePos));
}

std::shared_ptr<ReferenceFrame> upYLeftHanded(PointingAlong const along) {
  return std::make_shared<ReferenceFrame>(Mantid::Geometry::Y /*up*/, along, Left, "0,0,0");
}
} // namespace

/**
 * createMinimalInstrument, creates the most simple possible definition of
 * an instrument in which we can extract a valid L1 and L2 distance for unit
 * calculations.
 *
 * Beam direction is along X,
 * Up direction is Y
 *
 * @param sourcePos : V3D position
 * @param samplePos : V3D sample position
 * @param detectorPos : V3D detector position
 * @return Instrument generated.
 */
Instrument_sptr createMinimalInstrument(const Mantid::Kernel::V3D &sourcePos, const Mantid::Kernel::V3D &samplePos,
                                        const Mantid::Kernel::V3D &detectorPos) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "");
  builder.setReferenceFrame(upYLeftHanded(Mantid::Geometry::X));
  addMinimalComponents(builder, root, sourcePos, samplePos);
  builder.addDetector(root, "point-detector", 1 /*detector id*/, detectorPos, Quat(),
                      createSphere(0.01 /*1cm*/, V3D(0, 0, 0), "1"));
  return instrumentFrom(builder);
}

/**
 * createMinimalInstrumentWithMonitor, creates the most simple possible
 * definition of an instrument with a Monitor.
 *
 * Beam direction is along X,
 * Up direction is Y
 *
 * @param monitorPos : V3D monitor position
 * @param monitorRot : V3D monitor rotation
 * @return Instrument generated.
 */
Instrument_sptr createMinimalInstrumentWithMonitor(const Mantid::Kernel::V3D &monitorPos,
                                                   const Mantid::Kernel::Quat &monitorRot) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "test-instrument-with-monitor");
  builder.setReferenceFrame(upYLeftHanded(Mantid::Geometry::X));
  addMinimalComponents(builder, root, V3D(-10, 0, 0), V3D(0, 0, 0));
  builder.addDetector(root, "point-detector", 1 /*detector id*/, V3D(0, 0, 10), Quat(),
                      createSphere(0.01 /*1cm*/, V3D(0, 0, 0), "1"));
  builder.addDetector(root, "test-monitor", 2 /*detector id*/, monitorPos, monitorRot,
                      createSphere(0.01 /*1cm*/, V3D(0, 0, 0), "1"), /*isMonitor*/ true);
  return instrumentFrom(builder);
}

/*
An instrument creation helper allowing you to include/omit
source/sample for unit test of exception handling.
*
* @param haveSource : bool option to have source in instrument
* @param haveSample : bool option to have sample in instrument
* @param haveDetector : bool option to have detector in instrument
*/
Instrument_sptr createInstrumentWithOptionalComponents(bool haveSource, bool haveSample, bool haveDetector) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "");
  if (haveSource) {
    builder.setSource(builder.addObjComponent(root, "source", V3D(), Quat(), nullptr));
  }
  if (haveSample) {
    builder.setSample(builder.addComponent(root, "some-sample"));
  }
  if (haveDetector) {
    builder.addDetector(root, "point-detector", 1 /*detector id*/, V3D(), Quat(), nullptr);
  }
  return instrumentFrom(builder);
}

/**
 * createSimpleInstrumentWithRotation, creates the most simple possible
 * definition of an instrument in which we can extract a valid L1 and L2
 * distance for unit calculations.
 *
 * Beam direction is along Z,
 * Up direction is Y
 *
 * @param sourcePos : V3D position
 * @param samplePos : V3D sample position
 * @param detectorPos : V3D detector bank position
 * @param relativeBankRotation : Quat relative bank rotation
 * @param relativeDetRotation : Quat relative detector rotation
 * @param detOffset : V3D offset of detector from bank
 * @return Instrument generated.
 */
Instrument_sptr createSimpleInstrumentWithRotation(const Mantid::Kernel::V3D &sourcePos,
                                                   const Mantid::Kernel::V3D &samplePos,
                                                   const Mantid::Kernel::V3D &detectorPos,
                                                   const Mantid::Kernel::Quat &relativeBankRotation,
                                                   const Mantid::Kernel::Quat &relativeDetRotation,
                                                   const Mantid::Kernel::V3D &detOffset) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "test-instrument-with-detector-rotations");
  builder.setReferenceFrame(upYLeftHanded(Mantid::Geometry::Z));
  addMinimalComponents(builder, root, sourcePos, samplePos);
  auto const stage = builder.addOutlineAssembly(root, "detector-stage", detectorPos, relativeBankRotation, nullptr);
  builder.addDetector(stage, "point-detector", 1 /*detector id*/, detOffset, relativeDetRotation,
                      createSphere(0.01 /*1cm*/, V3D(0, 0, 0), "1"));
  return instrumentFrom(builder);
}

/**
 * createInstrumentWithSourceRotation, from
 * createSimpleInstrumentWithRotation. Rotate source and sample.
 *
 * Beam direction is along Z,
 * Up direction is Y
 *
 * @param sourcePos : V3D position
 * @param samplePos : V3D sample position
 * @param detectorPos : V3D detector position
 * @param relativeSourceRotation : Quat relative source rotation
 * @return Instrument generated.
 */
Instrument_sptr createInstrumentWithSourceRotation(const Mantid::Kernel::V3D &sourcePos,
                                                   const Mantid::Kernel::V3D &samplePos,
                                                   const Mantid::Kernel::V3D &detectorPos,
                                                   const Mantid::Kernel::Quat &relativeSourceRotation) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "test-instrument");
  builder.setReferenceFrame(upYLeftHanded(Mantid::Geometry::Z));
  addMinimalComponents(builder, root, sourcePos, samplePos, relativeSourceRotation);
  // No offset relative to the stage
  auto const stage = builder.addOutlineAssembly(root, "detector-stage", detectorPos, Quat(), nullptr);
  builder.addDetector(stage, "point-detector", 1 /*detector id*/, V3D(0, 0, 0), Quat(),
                      createSphere(0.01 /*1cm*/, V3D(0, 0, 0), "1"));
  return instrumentFrom(builder);
}

Instrument_sptr sansInstrument(const Mantid::Kernel::V3D &sourcePos, const Mantid::Kernel::V3D &samplePos,
                               const Mantid::Kernel::V3D &trolley1Pos, const Mantid::Kernel::V3D &trolley2Pos) {

  /*
  This has been generated for comparison with newer Instrument designs. It is
  therefore not
  an exact representation of an instrument one might expect to create for SANS.
   */
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "", samplePos);
  builder.setReferenceFrame(upYLeftHanded(Mantid::Geometry::Z));

  addSource(builder, root, sourcePos);
  addSample(builder, root);

  size_t width = 100;
  size_t height = 100;

  auto const trolley1 = builder.addAssembly(root, "Trolley1", trolley1Pos);
  auto const trolley2 = builder.addAssembly(root, "Trolley2", trolley2Pos);
  // N, E, S and W
  for (int bank = 0; bank < 4; ++bank) {
    addSansBank(builder, trolley1, width, height);
  }
  // The left and right curtains
  for (int bank = 0; bank < 2; ++bank) {
    addSansBank(builder, trolley2, width, height);
  }
  return instrumentFrom(builder);
}

Mantid::Geometry::Instrument_sptr createInstrumentWithPSDTubes(const size_t nTubes, const size_t nPixelsPerTube,
                                                               bool mirrorTubes) {
  // Need a tube based instrument.
  //
  // Pixels will be numbered simply from 1->nTubes*nPixelsPerTube with a 1:1
  // mapping
  //
  // Tubes will be located at 1 m from the sample (0, 0, 0) from 0 -> 90 deg
  // If mirror is set to true they will go from 0 -> -90 deg
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "PSDTubeInst");
  int xDirection(1);
  if (mirrorTubes)
    xDirection = -1;

  builder.setReferenceFrame(
      std::make_shared<ReferenceFrame>(Mantid::Geometry::Y, Mantid::Geometry::Z, Mantid::Geometry::X, Right, "0,0,0"));

  // Pixel shape
  const double pixelRadius(0.01);
  const double pixelHeight(0.003);
  const double radius(1.0);
  const auto pixelShape = ComponentCreationHelper::createCappedCylinder(
      pixelRadius, pixelHeight, V3D(0.0, -0.5 * pixelHeight, 0.0), V3D(0.0, 1.0, 0.0), "pixelShape");

  const auto tubeShape = ComponentCreationHelper::createCappedCylinder(
      pixelRadius, pixelHeight, V3D(0.0, -0.5 * pixelHeight * (double)nPixelsPerTube, 0.0), V3D(0.0, 1.0, 0.0),
      "tubeShape");

  for (size_t i = 0; i < nTubes; ++i) {
    const auto theta = (M_PI / 2.0) * double(i) / (double(nTubes) - 1);
    auto x = xDirection * radius * sin(theta);
    // A small correction to make testing easier where the instrument is
    // mirrored
    if (i == 0 && xDirection < 0)
      x = -1e-32;
    const auto z = radius * cos(theta);
    auto const tube = builder.addOutlineAssembly(root, "tube-" + std::to_string(i), V3D(x, 0.0, z), Quat(), tubeShape);
    for (size_t j = 0; j < nPixelsPerTube; ++j) {
      const double ypos = double(j) * pixelHeight;
      builder.addDetector(tube, "pixel-" + std::to_string(i * nPixelsPerTube + j), int(i * nPixelsPerTube + j + 1),
                          V3D(0.0, ypos, 0.0), Quat(), pixelShape);
    }
  }
  addSource(builder, root, V3D(0.0, 0.0, -1.0));
  addSample(builder, root);
  return instrumentFrom(builder);
}
} // namespace ComponentCreationHelper
