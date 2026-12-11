// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2016 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidBeamline/StructuredGridComponent.h"
#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/IObjComponent.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include <string>
#include <vector>

namespace Mantid {
namespace Geometry {
/**
*  StructuredDetector is a type of CompAssembly, an assembly of components.
*  It is designed to be a more efficient way of defining instruments which
*  are topologically regular but geometrically irregular.
*
* @class StructuredDetector
* @brief Assembly of Detector objects with topological regularity and
geometrical irregularity
* @author Lamar Moore, ISIS
* @date 07-March-2016
*/
class MANTID_GEOMETRY_DLL StructuredDetector : public CompAssembly, public IObjComponent {
public:
  /// String description of the type of component
  std::string type() const override { return "StructuredDetector"; }

  /// Matches name to Structured Detector
  static bool compareName(const std::string &proposedMatch);

  /// A view of the bank at the given index of the beamline
  StructuredDetector(std::shared_ptr<BeamlineRef> beamline, std::size_t index);

  //! Make a clone of the present component
  IComponent *clone() const override;

  std::shared_ptr<Detector> getAtXY(const size_t x, const size_t y) const;

  detid_t getDetectorIDAtXY(const size_t X, const size_t Y) const;
  std::pair<size_t, size_t> getXYForDetectorID(const detid_t detectorID) const;

  std::vector<double> getXValues() const;
  std::vector<double> getYValues() const;

  size_t xPixels() const;
  size_t yPixels() const;
  detid_t idStart() const;
  bool idFillByFirstY() const;
  int idStepByRow() const;
  int idStep() const;

  /// minimum detector id
  detid_t minDetectorID() const;
  /// maximum detector id
  detid_t maxDetectorID() const;

  std::shared_ptr<const IComponent> getComponentByName(const std::string &cname, int nlevels = 0) const override;

  // This should inherit the getBoundingBox implementation from  CompAssembly
  // but
  // the multiple inheritance seems to confuse it so we'll explicityly tell it
  // that here
  using CompAssembly::getBoundingBox;

  // ------------ IObjComponent methods ----------------

  /// Does the point given lie within this object component?
  bool isValid(const Kernel::V3D &point) const override;

  /// Does the point given lie on the surface of this object component?
  bool isOnSide(const Kernel::V3D &point) const override;

  /// Checks whether the track given will pass through this Component.
  int interceptSurface(Track &track) const override;

  /// Finds the approximate solid angle covered by the component when viewed
  /// from the point given
  double solidAngle(const Geometry::SolidAngleParams &params) const override;
  /// Retrieve the cached bounding box
  void getBoundingBox(BoundingBox &assemblyBox) const override;

  /// Try to find a point that lies within (or on) the object
  int getPointInObject(Kernel::V3D &point) const override;

  // Rendering member functions
  /// Draws the objcomponent.
  void draw() const override;

  /// Draws the Object.
  void drawObject() const override;

  /// Initializes the ObjComponent for rendering, this function should be called
  /// before rendering.
  void initDraw() const override;

  /// Returns the shape of the Object
  const std::shared_ptr<const IObject> shape() const override;
  /// Returns the material of the detector
  const Kernel::Material material() const override;

  // ------------ End of IObjComponent methods ----------------
private:
  /// The grid record of the bank
  Beamline::StructuredGridComponent grid() const;
};

MANTID_GEOMETRY_DLL std::ostream &operator<<(std::ostream &, const StructuredDetector &);

using StructuredDetector_sptr = std::shared_ptr<StructuredDetector>;
using StructuredDetector_const_sptr = std::shared_ptr<const StructuredDetector>;
} // namespace Geometry
} // namespace Mantid
