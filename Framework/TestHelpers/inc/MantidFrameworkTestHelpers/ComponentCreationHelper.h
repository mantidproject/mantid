// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2010 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
/*********************************************************************************
 *  PLEASE READ THIS!!!!!!!
 *
 *  This header MAY NOT be included in any test from a package below Geometry
 *    (e.g. Kernel).
 *  Conversely, this file (and its cpp) MAY NOT be modified to use anything from
 *a
 *  package higher than Geometry (e.g. API, DataObjects, ...)
 *********************************************************************************/
#pragma once

#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V3D.h"
#include "MantidKernel/WarningSuppressions.h"
#include <memory>

// Forward declarations
namespace Mantid {
namespace Kernel {
class Quat;
}
namespace Geometry {
class CompAssembly;
class ComponentVisitor;
class ObjComponent;
class DetectorGroup;
class DetectorsRing;
class IDetector;
class Instrument;
} // namespace Geometry
} // namespace Mantid

namespace ComponentCreationHelper {

/**
A set of helper functions for creating various component structures for the unit
tests.
*/

//----------------------------------------------------------------------------------------------

/// The smallest legacy component that can be made: Component is abstract, and this child adds nothing to it.
class MinimalComponent final : public Mantid::Geometry::Component {
public:
  using Component::Component;
  Mantid::Geometry::IComponent *clone() const override;
  size_t registerContents(Mantid::Geometry::ComponentVisitor &componentVisitor) const override;
};

/// Make a minimal legacy component, owned by the caller
std::unique_ptr<Mantid::Geometry::Component>
createMinimalComponent(std::string const &name, Mantid::Kernel::V3D const &position = Mantid::Kernel::V3D(),
                       Mantid::Kernel::Quat const &rotation = Mantid::Kernel::Quat(),
                       Mantid::Geometry::IComponent *parent = nullptr);

/// The smallest legacy ObjComponent that can be made: ObjComponent is abstract, and this child adds nothing to it.
class MinimalObjComponent final : public Mantid::Geometry::ObjComponent {
public:
  using ObjComponent::ObjComponent;
  Mantid::Geometry::IComponent *clone() const override;
  size_t registerContents(Mantid::Geometry::ComponentVisitor &componentVisitor) const override;
};

/// Make a minimal legacy ObjComponent, owned by the caller
std::unique_ptr<Mantid::Geometry::ObjComponent>
createMinimalObjComponent(std::string const &name, std::shared_ptr<const Mantid::Geometry::IObject> shape = nullptr,
                          Mantid::Geometry::IComponent *parent = nullptr);

/// Add a sample to an instrument being built, moving the instrument's root to samplePos.
void addSampleToInstrument(Mantid::Geometry::BeamlineBuilder &builder, Mantid::Geometry::BeamlineBuilder::Node root,
                           const Mantid::Kernel::V3D &samplePos);

/// Add a source with given name and sourcePos under `parent` of an instrument being built
void addSourceToInstrument(Mantid::Geometry::BeamlineBuilder &builder, Mantid::Geometry::BeamlineBuilder::Node parent,
                           const Mantid::Kernel::V3D &sourcePos, const std::string &name = "moderator");

/**
 * Return the appropriate XML for the requested cylinder
 */
std::string cappedCylinderXML(double radius, double height, const Mantid::Kernel::V3D &baseCentre,
                              const Mantid::Kernel::V3D &axis, const std::string &id);

/**
 * Create a capped cylinder object
 */
std::shared_ptr<Mantid::Geometry::CSGObject> createCappedCylinder(double radius, double height,
                                                                  const Mantid::Kernel::V3D &baseCentre,
                                                                  const Mantid::Kernel::V3D &axis,
                                                                  const std::string &id);
/**
 * Return the XML for a hollow cylinder
 */
std::string hollowCylinderXML(double innerRadius, double outerRadius, double height,
                              const Mantid::Kernel::V3D &baseCentre, const Mantid::Kernel::V3D &axis,
                              const std::string &id);
/**
 * Create a hollow cylinder object
 */
std::shared_ptr<Mantid::Geometry::CSGObject> createHollowCylinder(double innerRadius, double outerRadius, double height,
                                                                  const Mantid::Kernel::V3D &baseCentre,
                                                                  const Mantid::Kernel::V3D &axis,
                                                                  const std::string &id);
/**
 * Return the XML for a sphere.
 */
std::string sphereXML(double radius, const Mantid::Kernel::V3D &centre, const std::string &id);
/**
 * Create a sphere object
 */
std::shared_ptr<Mantid::Geometry::CSGObject>
createSphere(double radius, const Mantid::Kernel::V3D &centre = Mantid::Kernel::V3D(), const std::string &id = "sp-1");
std::string cuboidXML(double xHalfLength, double yHalfLength = -1.0, double zHalfLength = -1.0,
                      const Mantid::Kernel::V3D &centre = {0.0, 0.0, 0.0}, const std::string &id = "detector-shape");
/** Create a cuboid shape*/
std::shared_ptr<Mantid::Geometry::CSGObject> createCuboid(double xHalfLength, double yHalfLength = -1.0,
                                                          double zHalfLength = -1.0,
                                                          const Mantid::Kernel::V3D &centre = {0.0, 0.0, 0.0},
                                                          const std::string &id = "detector-shape");
/**
 * Create a rotated cuboid shape
 */
std::shared_ptr<Mantid::Geometry::CSGObject> createCuboid(double xHalfLength, double yHalfLength, double zHalfLength,
                                                          double angle, const Mantid::Kernel::V3D &axis);
/**
 * Create a component assembly at the origin made up of 4 cylindrical detectors
 */
std::shared_ptr<Mantid::Geometry::CompAssembly> createTestAssemblyOfFourCylinders();
/**
 * Create a hollow shell, i.e. the intersection of two spheres or radius r1 and
 * r2
 */
std::shared_ptr<Mantid::Geometry::CSGObject>
createHollowShell(double innerRadius, double outerRadius, const Mantid::Kernel::V3D &centre = Mantid::Kernel::V3D());

// allow DetectorGroup in the below functions
GNU_DIAG_OFF("deprecated-declarations")
MSVC_DIAG_OFF(4996)
/**
 * Create a detector group containing 5 detectors
 */
[[deprecated("DetectorGroup has been deprecated in Mantid 7.1; this helper only remains to test it")]]
std::shared_ptr<Mantid::Geometry::DetectorGroup> createDetectorGroupWith5CylindricalDetectors();
/**
 * Create a detector group containing n detectors with gaps
 */
[[deprecated("DetectorGroup has been deprecated in Mantid 7.1; this helper only remains to test it")]]
std::shared_ptr<Mantid::Geometry::DetectorGroup>
createDetectorGroupWithNCylindricalDetectorsWithGaps(unsigned int nDet = 4, double gap = 0.01);
/**
 * Create a detector group containing detectors ring
 * R_min -- min radius of the ring
 * R_max -- max radius of the ring, center has to be in 0 position,
 * z     -- axial z-coordinate of the detectors position;
  The detectors are the cylinders with 1.5cm height and 0.5 cm radius
 */
[[deprecated("DetectorGroup has been deprecated in Mantid 7.1; this helper only remains to test it")]]
std::shared_ptr<Mantid::Geometry::DetectorGroup>
createRingOfCylindricalDetectors(const double R_min = 4.5, const double R_max = 5, const double z0 = 4);

MSVC_DIAG_ON(4996)
GNU_DIAG_ON("deprecated-declarations")
// end allow DetectorGroup

/**
 * Create a detector vector containing detectors ring
 * R_min -- min radius of the ring
 * R_max -- max radius of the ring, center has to be in 0 position,
 * z     -- axial z-coordinate of the detectors position;
  The detectors are the cylinders with 1.5cm height and 0.5 cm radius
 */
std::vector<std::shared_ptr<Mantid::Geometry::IDetector const>>
createVectorOfCylindricalDetectors(const double R_min = 4.5, const double R_max = 5, const double z0 = 4);

/**
 * Creates a single flat bank with cylindrical (tubes) of detectors. Vertical y
 * offsets can be used to vertically offset individual tubes.
 * @param nTubes :: number of tubes in the bank
 * @param verticalOffsets :: vertical offsets vector one element per tube. Fixed
 * size to the number of tubes.
 * @param nDetsPerTube :: number of detector pixels per tube
 * @param xMin :: x-min for bank
 * @param xMax :: x-max for bank
 * @param yMin :: y-min for bank (use offsets to shift individual tubes)
 * @param yMax :: y-max for bank (use offsets to shift individual tubes)
 * @return Instrument with single bank as described by parameters.
 */
Mantid::Geometry::Instrument_sptr
createCylInstrumentWithVerticalOffsetsSpecified(size_t nTubes, const std::vector<double> &verticalOffsets,
                                                size_t nDetsPerTube, double xMin, double xMax, double yMin,
                                                double yMax);

/** create instrument with cylindrical detectors located in specific angular
 * positions */
Mantid::Geometry::Instrument_sptr
createCylInstrumentWithDetInGivenPositions(const std::vector<double> &L2, const std::vector<double> &polar,
                                           const std::vector<double> &azim,
                                           const std::string &instrumentName = "processed");
/**
 * Create an test instrument with n panels of 9 cylindrical detectors, a source
 * and a sample position.
 * Detectors have IDs assigned as follows:
 * 7 8 9
 * 4 5 6
 * 1 2 3
 * @param num_banks :: number of 9-cylinder banks to create
 * @param sourcePos :: Position of the source component
 * @param samplePos :: Position of the sample component.
 * @param cylRadius :: radius of each detector
 * @param cylHeight :: height of each detector
 * @param instrumentName :: the name of the new instrument
 * @return Created instrument
 */
Mantid::Geometry::Instrument_sptr createTestInstrumentCylindrical(
    int num_banks, const Mantid::Kernel::V3D &sourcePos = Mantid::Kernel::V3D(0.0, 0.0, -10.),
    const Mantid::Kernel::V3D &samplePos = Mantid::Kernel::V3D(), const double cylRadius = 0.004,
    const double cylHeight = 0.0002, const std::string &instrumentName = "basic");

/// Adds a rectangular bank of capped-cylinder pixels under `parent` of an instrument being built.
void addRectangularBank(Mantid::Geometry::BeamlineBuilder &builder, Mantid::Geometry::BeamlineBuilder::Node parent,
                        int idStart, int pixels, double pixelSpacing, const std::string &bankName,
                        const Mantid::Kernel::V3D &bankPos, const Mantid::Kernel::Quat &bankRot);

/// The instrument a builder describes, made as a legacy tree over the built arrays. The tree must not be edited
/// afterwards: its arrays are already cached.
Mantid::Geometry::Instrument_sptr instrumentFrom(Mantid::Geometry::BeamlineBuilder const &builder);

/// The instrument createTestInstrumentRectangular makes, still to be built, so that more can be added to it. Its
/// root is node 0.
Mantid::Geometry::BeamlineBuilder rectangularInstrumentBuilder(int num_banks, int pixels, double pixelSpacing = 0.008,
                                                               double bankDistanceFromSample = 5.0,
                                                               bool addMonitor = false,
                                                               const std::string &instrumentName = "basic_rect");

/// Create a test instrument with n panels of rectangular detectors,
/// pixels*pixels in size, a source and spherical sample shape.
Mantid::Geometry::Instrument_sptr createTestInstrumentRectangular(int num_banks, int pixels,
                                                                  double pixelSpacing = 0.008,
                                                                  double bankDistanceFromSample = 5.0,
                                                                  bool addMonitor = false,
                                                                  const std::string &instrumentName = "basic_rect");

Mantid::Geometry::Instrument_sptr createTestInstrumentRectangular2(int num_banks, int pixels,
                                                                   double pixelSpacing = 0.008,
                                                                   const std::string &instrumentName = "basic_rect");

/// createTestInstrumentRectangular, plus an "extended-detector-space" component of the given shape at the origin,
/// for predicting peaks that miss the detectors.
Mantid::Geometry::Instrument_sptr createTestInstrumentRectangularWithExtendedDetectorSpace(
    int num_banks, int pixels, std::shared_ptr<const Mantid::Geometry::IObject> extendedSpace);

Mantid::Geometry::Instrument_sptr createTestUnnamedRectangular2(int num_banks, int pixels, double pixelSpacing = 0.008);

/// Creates a geometrically nonsensical virtual instrument to be populated with detectors later
Mantid::Geometry::Instrument_sptr createEmptyInstrument();

/// A ComponentInfo and DetectorInfo of the instrument, with a parameter store of their own
std::pair<std::unique_ptr<Mantid::Geometry::ComponentInfo>, std::unique_ptr<Mantid::Geometry::DetectorInfo>>
makeWrappers(Mantid::Geometry::Instrument const &instrument);

/// Creates a mimimal valid virtual instrument.
Mantid::Geometry::Instrument_sptr createMinimalInstrument(const Mantid::Kernel::V3D &sourcePos,
                                                          const Mantid::Kernel::V3D &samplePos,
                                                          const Mantid::Kernel::V3D &detectorPos);

Mantid::Geometry::Instrument_sptr createMinimalInstrumentWithMonitor(const Mantid::Kernel::V3D &monitorPos,
                                                                     const Mantid::Kernel::Quat &monitorRot);

// creates a minimal instrument with optional source, sample, and detector.
Mantid::Geometry::Instrument_sptr createInstrumentWithOptionalComponents(bool haveSource, bool haveSample,
                                                                         bool haveDetector);

Mantid::Geometry::Instrument_sptr createSimpleInstrumentWithRotation(
    const Mantid::Kernel::V3D &sourcePos, const Mantid::Kernel::V3D &samplePos, const Mantid::Kernel::V3D &detectorPos,
    const Mantid::Kernel::Quat &relativeBankRotation, const Mantid::Kernel::Quat &relativeDetRotation,
    const Mantid::Kernel::V3D &detOffset = Mantid::Kernel::V3D(0, 0, 0));

Mantid::Geometry::Instrument_sptr
createInstrumentWithSourceRotation(const Mantid::Kernel::V3D &sourcePos, const Mantid::Kernel::V3D &samplePos,
                                   const Mantid::Kernel::V3D &detectorPos,
                                   const Mantid::Kernel::Quat &relativeSourceRotation);

Mantid::Geometry::Instrument_sptr sansInstrument(const Mantid::Kernel::V3D &sourcePos,
                                                 const Mantid::Kernel::V3D &samplePos,
                                                 const Mantid::Kernel::V3D &trolley1Pos,
                                                 const Mantid::Kernel::V3D &trolley2Pos);

Mantid::Geometry::Instrument_sptr
createInstrumentWithPSDTubes(const size_t nTubes = 3, const size_t nPixelsPerTube = 50, const bool mirrorTubes = false);
} // namespace ComponentCreationHelper
