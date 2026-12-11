// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2011 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once
#include "MantidBeamline/PixelGridComponent.h"
#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/IObjComponent.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Objects/IObject.h"
#include <string>
#include <tuple>
#include <vector>

namespace Mantid {
namespace Geometry {

/**
 *  GridDetector is a type of CompAssembly, an assembly of components.
 *  It is designed to be an easy way to specify a 3D grid (XYZ) array of
 *  Detector pixels. Ragged grids are not allowed, pixels are uniform in each
 *  dimension.
 *
 * @class GridDetector
 * @brief Assembly of Detector objects in a 3D grid shape
 * @author Lamar Moore, ISIS
 * @date 2018-Jul-24
 */

class MANTID_GEOMETRY_DLL GridDetector : public CompAssembly, public IObjComponent {
public:
  /// String description of the type of component
  std::string type() const override { return "GridDetector"; }

  /// A view of the bank at the given index of the beamline
  GridDetector(std::shared_ptr<BeamlineRef> beamline, std::size_t index);

  /// Matches name to Structured Detector
  static bool compareName(const std::string &proposedMatch);

  //! Make a clone of the present component
  GridDetector *clone() const override;

  detid_t getDetectorIDAtXYZ(const int x, const int y, const int z) const;
  std::tuple<int, int, int> getXYZForDetectorID(const detid_t detectorID) const;

  int xpixels() const;
  int ypixels() const;
  int zpixels() const;

  double xstep() const;
  double ystep() const;
  double zstep() const;
  double xstart() const;
  double ystart() const;
  double zstart() const;
  double xsize() const;
  double ysize() const;
  double zsize() const;

  int idstart() const;
  int idstepbyrow() const;
  int idstep() const;
  bool idfillbyfirst_y() const;

  Kernel::V3D getRelativePosAtXYZ(int const x, int const y, int const z) const;
  detid_t minDetectorID() const;
  detid_t maxDetectorID() const;
  std::shared_ptr<const IComponent> getComponentByName(const std::string &cname, int nlevels = 0) const override;
  Kernel::V3D getPosAtXYZ(int const x, int const y, int const z) const;

  // This should inherit the getBoundingBox implementation from  CompAssembly
  // but
  // the multiple inheritance seems to confuse it so we'll explicityly tell it
  // that here
  using CompAssembly::getBoundingBox;

  void testIntersectionWithChildren(Track &testRay, std::deque<IComponent_const_sptr> &searchQueue) const override;

  // ------------ IObjComponent methods ----------------
  bool isValid(const Kernel::V3D &point) const override;
  bool isOnSide(const Kernel::V3D &point) const override;
  int interceptSurface(Track &track) const override;
  double solidAngle(const Geometry::SolidAngleParams &params) const override;
  void getBoundingBox(BoundingBox &assemblyBox) const override;
  void getBoundingBoxAtXYZ(int const x, int const y, int const z, BoundingBox &box) const;
  int getPointInObject(Kernel::V3D &point) const override;
  // Rendering member functions
  void draw() const override;
  void drawObject() const override;
  void initDraw() const override;
  /// Returns the shape of the Object
  const std::shared_ptr<const IObject> shape() const override;
  /// Returns the material of the detector
  const Kernel::Material material() const override;

  std::array<char, 3UL> idFillOrder() const;
  bool inBoundsXYZ(const int x, const int y, const int z) const;

protected:
  /// Return a view of the pixel at x,y,z
  std::shared_ptr<Detector> getAtXYZ(const int x, const int y, const int z) const;
  /// The component index of the pixel at x,y,z
  size_t pixelIndexAtXYZ(const int x, const int y, const int z) const;

private:
  /// The grid record of the bank
  Beamline::PixelGridComponent grid() const;
  /// The bank's "scalex", "scaley" or "scalez" parameter, or 1
  double scale(char const axis) const;
};

MANTID_GEOMETRY_DLL std::ostream &operator<<(std::ostream &, const GridDetector &);

using GridDetector_sptr = std::shared_ptr<GridDetector>;
using GridDetector_const_sptr = std::shared_ptr<const GridDetector>;

} // Namespace Geometry
} // Namespace Mantid
