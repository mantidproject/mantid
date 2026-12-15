// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/IObject.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidGeometry/Objects/Track.h"
#include "MantidGeometry/Rendering/GeometryHandler.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Material.h"
#include "MantidKernel/Matrix.h"
#include <algorithm>
#include <boost/regex.hpp>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace {
/**
 * Return the number of pixels to make a texture in, given the
 * desired pixel size. A texture has to have 2^n pixels per side.
 * @param desired :: the requested pixel size
 * @return number of pixels for texture
 */
int getOneTextureSize(int desired) {
  int size = 2;
  while (desired > size) {
    size = size * 2;
  }
  return size;
}
} // namespace

namespace Mantid::Geometry {

using Kernel::Matrix;
using Kernel::V3D;

RectangularDetector::RectangularDetector(std::shared_ptr<BeamlineRef> beamline, std::size_t index)
    : GridDetector(std::move(beamline), index) {}

bool RectangularDetector::compareName(const std::string &proposedMatch) {
  static const boost::regex exp("RectangularDetector|rectangularDetector|"
                                "rectangulardetector|rectangular_detector");

  return boost::regex_match(proposedMatch, exp);
}

/** Clone method
 *  Make a copy of the component assembly
 *  @return new(*this)
 */
RectangularDetector *RectangularDetector::clone() const { return new RectangularDetector(beamline(), index()); }

//-------------------------------------------------------------------------------------------------
/** Return a pointer to the component in the assembly at the
 * (X,Y) pixel position.
 *
 * @param X :: index from 0..m_xpixels-1
 * @param Y :: index from 0..m_ypixels-1
 * @return a pointer to the component in the assembly at the (X,Y) pixel
 *position
 * @throw runtime_error if the x/y pixel width is not set, or X/Y are out of
 *range
 */
std::shared_ptr<Detector> RectangularDetector::getAtXY(const int X, const int Y) const {
  return GridDetector::getAtXYZ(X, Y, 0);
}

//-------------------------------------------------------------------------------------------------
/** Return the detector ID corresponding to the component in the assembly at the
 * (X,Y) pixel position. No bounds check is made!
 *
 * @param X :: index from 0..m_xpixels-1
 * @param Y :: index from 0..m_ypixels-1
 * @return detector ID int
 * @throw runtime_error if the x/y pixel width is not set, or X/Y are out of
 *range
 */
detid_t RectangularDetector::getDetectorIDAtXY(const int X, const int Y) const {
  return GridDetector::getDetectorIDAtXYZ(X, Y, 0);
}

//-------------------------------------------------------------------------------------------------
/** Given a detector ID, return the X,Y coords into the rectangular detector
 *
 * @param detectorID :: detectorID
 * @return pair of (x,y)
 */
std::pair<int, int> RectangularDetector::getXYForDetectorID(const int detectorID) const {
  auto xyz = GridDetector::getXYZForDetectorID(detectorID);
  return std::pair<int, int>(std::get<0>(xyz), std::get<1>(xyz));
}

V3D RectangularDetector::getPosAtXY(const int x, const int y) const { return GridDetector::getPosAtXYZ(x, y, 0); }

//-------------------------------------------------------------------------------------------------
/** Returns the position of the center of the pixel at x,y, relative to the
 * center
 * of the RectangularDetector, in the plain X,Y coordinates of the
 * pixels (i.e. unrotated).
 * @param x :: x pixel integer
 * @param y :: y pixel integer
 * @return a V3D vector of the relative position
 */
V3D RectangularDetector::getRelativePosAtXY(int x, int y) const { return GridDetector::getRelativePosAtXYZ(x, y, 0); }

void RectangularDetector::getBoundingBoxAtXY(const int x, const int y, BoundingBox &box) const {
  GridDetector::getBoundingBoxAtXYZ(x, y, 0, box);
}

bool RectangularDetector::inBoundsXY(int x, int y) const { return GridDetector::inBoundsXYZ(x, y, 0); }

//-------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------
/** Test the intersection of the ray with the children of the component
 *assembly, for InstrumentRayTracer.
 * Uses the knowledge of the RectangularDetector shape to significantly speed up
 *tracking.
 *
 * @param testRay :: Track under test. The results are stored here.
 * @param searchQueue :: If a child is a sub-assembly then it is appended for
 *later searching. Unused.
 */
void RectangularDetector::testIntersectionWithChildren(Track &testRay,
                                                       std::deque<IComponent_const_sptr> & /*searchQueue*/) const {
  /// Base point (x,y,z) = position of pixel 0,0
  V3D basePoint = getPosAtXY(0, 0);

  /// Vertical (y-axis) basis vector of the detector
  V3D vertical = getPosAtXY(0, ypixels() - 1) - basePoint;

  /// Horizontal (x-axis) basis vector of the detector
  V3D horizontal = getPosAtXY(xpixels() - 1, 0) - basePoint;

  // The beam direction
  V3D beam = testRay.direction();

  // From: http://en.wikipedia.org/wiki/Line-plane_intersection (taken on May 4,
  // 2011),
  // We build a matrix to solve the linear equation:
  Matrix<double> mat(3, 3);
  mat.setColumn(0, beam * -1.0);
  mat.setColumn(1, horizontal);
  mat.setColumn(2, vertical);
  mat.Invert();

  // Multiply by the inverted matrix to find t,u,v
  V3D tuv = mat * (testRay.startPoint() - basePoint);
  //  std::cout << tuv << "\n";

  // Intersection point
  V3D intersec = beam;
  intersec *= tuv[0];

  // t = coordinate along the line
  // u,v = coordinates along horizontal, vertical
  // (and correct for it being between 0, xpixels-1).  The +0.5 is because the
  // base point is at the CENTER of pixel 0,0.
  double u = (double(xpixels() - 1) * tuv[1] + 0.5);
  double v = (double(ypixels() - 1) * tuv[2] + 0.5);

  //  std::cout << u << ", " << v << "\n";

  // In indices
  auto xIndex = int(u);
  auto yIndex = int(v);

  // Out of range?
  if (xIndex < 0)
    return;
  if (yIndex < 0)
    return;
  if (xIndex >= xpixels())
    return;
  if (yIndex >= ypixels())
    return;

  // TODO: Do I need to put something smart here for the first 3 parameters?
  auto const pixel = pixelIndexAtXYZ(xIndex, yIndex, 0);
  testRay.addLink(intersec, intersec, 0.0, *componentInfo().sharedShape(pixel), pixel);
}

/**
 * Return the number of pixels to make a texture in, given the
 * desired pixel size. A texture has to have 2^n pixels per side.
 * @param xsize :: pixel texture size in x direction
 * @param ysize :: pixel texture size in y direction
 */
void RectangularDetector::getTextureSize(int &xsize, int &ysize) const {
  xsize = getOneTextureSize(this->xpixels());
  ysize = getOneTextureSize(this->ypixels());
}

const Kernel::Material RectangularDetector::material() const { return Kernel::Material(); }

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
// ------------ END OF IObjComponent methods ----------------
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------

/** Print information about elements in the assembly to a stream
 *  Overload the operator <<
 * @param os :: output stream
 * @param ass :: component assembly
 * @return stream representation of rectangular detector
 *
 *  Loops through all components in the assembly
 *  and call printSelf(os).
 *  Also output the number of children
 */
std::ostream &operator<<(std::ostream &os, const RectangularDetector &ass) {
  ass.printSelf(os);
  os << "************************\n";
  os << "Number of children :" << ass.nelements() << '\n';
  ass.printChildren(os);
  return os;
}

} // namespace Mantid::Geometry
