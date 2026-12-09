// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/GridDetector.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/GridDetectorPixel.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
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

namespace Mantid::Geometry {

using Kernel::Matrix;
using Kernel::V3D;

GridDetector::GridDetector(std::shared_ptr<BeamlineRef> beamline, std::size_t index)
    : CompAssembly(std::move(beamline), index), IObjComponent(nullptr) {
  setGeometryHandler(new GeometryHandler(this));
}

Beamline::PixelGridComponent GridDetector::grid() const { return componentInfo().pixelGridComponent(index()); }

double GridDetector::scale(char const axis) const {
  auto const value = componentInfo().getNumberParameter(index(), std::string("scale") + axis, false);
  return value.empty() ? 1.0 : value.front();
}

bool GridDetector::compareName(const std::string &proposedMatch) {
  static const boost::regex exp("grid_?detector", boost::regex::icase);
  return boost::regex_match(proposedMatch, exp);
}

/** Clone method
 *  Make a copy of the component assembly
 *  @return new(*this)
 */
GridDetector *GridDetector::clone() const { return new GridDetector(beamline(), index()); }

bool GridDetector::inBoundsXYZ(const int x, const int y, const int z) const {
  if ((xpixels() <= 0) || (ypixels() <= 0))
    throw std::runtime_error("GridDetector::inBoundsXYZ: invalid X or Y "
                             "width set in the object.");
  if ((x < 0) || (x >= xpixels()))
    return false;
  if ((y < 0) || (y >= ypixels()))
    return false;
  if (zpixels() > 0) {
    if ((z < 0) || (z >= zpixels()))
      return false;
  }
  return true;
}

//-------------------------------------------------------------------------------------------------
/** Return a pointer to the component in the assembly at the
 * (X,Y) pixel position.
 *
 * @param x :: index from 0..m_xpixels-1
 * @param y :: index from 0..m_ypixels-1
 * @param z :: index from 0..m_zpixels-1
 * @return a pointer to the component in the assembly at the (x,y,z) pixel
 *position
 * @throw runtime_error if the x/y/z pixel width is not set, or x/y/z are out of
 *range
 */
size_t GridDetector::pixelIndexAtXYZ(const int x, const int y, const int z) const {
  if ((xpixels() <= 0) || (ypixels() <= 0))
    throw std::runtime_error("GridDetector::getAtXY: invalid X or Y "
                             "width set in the object.");
  if ((x < 0) || (x >= xpixels()))
    throw std::runtime_error("GridDetector::getAtXYZ: x specified is out of range.");
  if ((y < 0) || (y >= ypixels()))
    throw std::runtime_error("GridDetector::getAtXYZ: y specified is out of range.");
  if (zpixels() > 0) {
    if ((z < 0) || (z >= zpixels()))
      throw std::runtime_error("GridDetector::getAtXYZ: z specified is out of range.");
  }
  auto const &info = componentInfo();
  auto const layer = zpixels() > 0 ? info.children(index())[z] : index();
  auto const column = info.children(layer)[x];
  return info.children(column)[y];
}

std::shared_ptr<Detector> GridDetector::getAtXYZ(const int x, const int y, const int z) const {
  return std::dynamic_pointer_cast<Detector>(makeDetectorView(beamline(), pixelIndexAtXYZ(x, y, z)));
}

namespace {
int const &orderXYZ(char const order, int const &x, int const &y, int const &z) {
  switch (order) {
  case 'x':
    return x;
  case 'y':
    return y;
  case 'z':
    return z;
  default:
    throw std::runtime_error("Not a dimensional label: " + std::to_string(order));
  }
}

int pixelsXYZ(char const order, GridDetector const *const me) {
  switch (order) {
  case 'x':
    return me->xpixels();
  case 'y':
    return me->ypixels();
  case 'z':
    return me->zpixels();
  default:
    throw std::runtime_error(std::string("Not a dimensional label: ") + order);
  }
}
} // namespace

//-------------------------------------------------------------------------------------------------
/** Return the detector ID corresponding to the component in the assembly at the
 * (X,Y) pixel position. No bounds check is made!
 *
 * @param x :: index from 0..m_xpixels-1
 * @param y :: index from 0..m_ypixels-1
 * @param z :: index from 0..m_zpixels-1
 * @return detector ID int
 * @throw runtime_error if the x/y/z pixel width is not set, or X/Y are out of
 *range
 */
detid_t GridDetector::getDetectorIDAtXYZ(const int x, const int y, const int z) const {
  if (!inBoundsXYZ(x, y, z))
    throw std::out_of_range("GridDetector::getDetectorIDAtXYZ: pixel indices are out of range.");

  auto order = idFillOrder();

  int const &first = orderXYZ(order[0], x, y, z);
  int const &second = orderXYZ(order[1], x, y, z);
  int const &third = orderXYZ(order[2], x, y, z);

  return idstart() + first * idstep() + second * idstepbyrow() + third * (pixelsXYZ(order[1], this) * idstepbyrow());
}

namespace {
std::tuple<int, int, int> getXYZFillFirstZ(const GridDetector *me, int col, int id) {
  if (me->idFillOrder()[1] == 'y') {
    int row = (id / me->idstepbyrow()) % me->ypixels();
    auto layer = (id / me->idstepbyrow()) / me->ypixels();
    return std::tuple<int, int, int>(layer, row, col);
  } else {
    int row = (id / me->idstepbyrow()) % me->xpixels();
    auto layer = (id / me->idstepbyrow()) / me->xpixels();
    return std::tuple<int, int, int>(row, layer, col);
  }
}

std::tuple<int, int, int> getXYZFillFirstY(const GridDetector *me, int col, int id) {
  if (me->idFillOrder()[1] == 'z') {
    int row = (id / me->idstepbyrow()) % me->zpixels();
    auto layer = (id / me->idstepbyrow()) / me->zpixels();
    return std::tuple<int, int, int>(layer, col, row);
  } else {
    int row = (id / me->idstepbyrow()) % me->xpixels();
    auto layer = (id / me->idstepbyrow()) / me->xpixels();
    return std::tuple<int, int, int>(row, col, layer);
  }
}

std::tuple<int, int, int> getXYZFillFirstX(const GridDetector *me, int col, int id) {
  if (me->idFillOrder()[1] == 'y') {
    int row = (id / me->idstepbyrow()) % me->ypixels();
    auto layer = (id / me->idstepbyrow()) / me->ypixels();
    return std::tuple<int, int, int>(col, row, layer);
  } else {
    int row = (id / me->idstepbyrow()) % me->zpixels();
    auto layer = (id / me->idstepbyrow()) / me->zpixels();
    return std::tuple<int, int, int>(col, layer, row);
  }
}
} // end namespace

//-------------------------------------------------------------------------------------------------
/** Given a detector ID, return the X,Y,Z coords into the grid detector
 *
 * @param detectorID :: detectorID
 * @return tuple of (x,y,z)
 */
std::tuple<int, int, int> GridDetector::getXYZForDetectorID(const detid_t detectorID) const {
  auto const record = grid();
  int id = detectorID - record.idStart;
  if ((record.idStepByRow == 0) || (record.idStep == 0))
    return std::tuple<int, int, int>(-1, -1, -1);
  int col = (id % record.idStepByRow) / record.idStep;

  if (record.idFillOrder[0] == 'z')
    return getXYZFillFirstZ(this, col, id);
  else if (record.idFillOrder[0] == 'y')
    return getXYZFillFirstY(this, col, id);
  else
    return getXYZFillFirstX(this, col, id);
}

//-------------------------------------------------------------------------------------------------
/// Returns the number of pixels in the X direction.
/// @return number of X pixels
int GridDetector::xpixels() const { return grid().nX; }

//-------------------------------------------------------------------------------------------------
/// Returns the number of pixels in the Y direction.
/// @return number of y pixels
int GridDetector::ypixels() const { return grid().nY; }

//-------------------------------------------------------------------------------------------------
/// Returns the number of pixels in the Z direction.
/// @return number of z pixels
int GridDetector::zpixels() const { return grid().nZ; }

//-------------------------------------------------------------------------------------------------
/// Returns the step size in the X direction
double GridDetector::xstep() const { return grid().xStep * scale('x'); }

//-------------------------------------------------------------------------------------------------
/// Returns the step size in the Y direction
double GridDetector::ystep() const { return grid().yStep * scale('y'); }

//-------------------------------------------------------------------------------------------------
/// Returns the step size in the Z direction
double GridDetector::zstep() const { return grid().zStep * scale('z'); }

//-------------------------------------------------------------------------------------------------
/// Returns the start position in the X direction
double GridDetector::xstart() const { return grid().xStart * scale('x'); }

//-------------------------------------------------------------------------------------------------
/// Returns the start position in the Y direction
double GridDetector::ystart() const { return grid().yStart * scale('y'); }

//-------------------------------------------------------------------------------------------------
/// Returns the start position in the Z direction
double GridDetector::zstart() const { return grid().zStart * scale('z'); }

//-------------------------------------------------------------------------------------------------
/// Returns the size in the X direction
double GridDetector::xsize() const { return xpixels() * xstep(); }

//-------------------------------------------------------------------------------------------------
/// Returns the size in the Y direction
double GridDetector::ysize() const { return ypixels() * ystep(); }

//-------------------------------------------------------------------------------------------------
/// Returns the size in the Z direction
double GridDetector::zsize() const { return zpixels() * zstep(); }

//-------------------------------------------------------------------------------------------------
/// Returns the idstart
int GridDetector::idstart() const { return grid().idStart; }

//-------------------------------------------------------------------------------------------------
/// Returns the idfillbyfirst_y
bool GridDetector::idfillbyfirst_y() const { return grid().idFillOrder[0] == 'y'; }

/// Returns the id fill order
std::array<char, 3UL> GridDetector::idFillOrder() const { return grid().idFillOrder; }

//-------------------------------------------------------------------------------------------------
/// Returns the idstepbyrow
int GridDetector::idstepbyrow() const { return grid().idStepByRow; }

//-------------------------------------------------------------------------------------------------
/// Returns the idstep
int GridDetector::idstep() const { return grid().idStep; }

//-------------------------------------------------------------------------------------------------
/** Returns the position of the center of the pixel at x,y, relative to the
 * center
 * of the GridDetector, in the plain X,Y coordinates of the
 * pixels (i.e. unrotated).
 * @param x :: x pixel integer
 * @param y :: y pixel integer
 * @param z :: z pixel integer
 * @return a V3D vector of the relative position
 */
V3D GridDetector::getPosAtXYZ(int x, int y, int z) const {
  if (!inBoundsXYZ(x, y, z))
    throw std::out_of_range("GridDetector::getPosAtXYZ: pixel indices are out of range.");
  V3D relPos = getRelativePosAtXYZ(x, y, z);
  this->getRotation().rotate(relPos);
  return this->getPos() + relPos;
}

//-------------------------------------------------------------------------------------------------
/** Returns the position of the center of the pixel at x,y, relative to the
 * center
 * of the GridDetector, in the plain X,Y coordinates of the
 * pixels (i.e. unrotated).
 * @param x :: x pixel integer
 * @param y :: y pixel integer
 * @param z :: z pixel integer
 * @return a V3D vector of the relative position
 */
V3D GridDetector::getRelativePosAtXYZ(int x, int y, int z) const {
  auto const record = grid();
  return V3D(record.xStart + record.xStep * x, record.yStart + record.yStep * y, record.zStart + record.zStep * z) *
         V3D(scale('x'), scale('y'), scale('z'));
}

//-------------------------------------------------------------------------------------------------
/** Returns the minimum detector id
 * @return minimum detector id
 */
detid_t GridDetector::minDetectorID() const { return grid().minDetectorID; }

//-------------------------------------------------------------------------------------------------
/** Returns the maximum detector id
 * @return maximum detector id
 */
detid_t GridDetector::maxDetectorID() const { return grid().maxDetectorID; }

//-------------------------------------------------------------------------------------------------
/// @copydoc Mantid::Geometry::CompAssembly::getComponentByName
std::shared_ptr<const IComponent> GridDetector::getComponentByName(const std::string &cname, int nlevels) const {
  // exact matches
  if (cname == this->getName())
    return makeComponentView(beamline(), index());

  // cache the detector's name as all the other names are longer
  // The extra ( is because all children of this have that as the next character
  // and this prevents Bank11 matching Bank 1
  const std::string MEMBER_NAME = this->getName() + "(";

  // check that the searched for name starts with the detector's
  // name as they are generated
  if (!cname.starts_with(MEMBER_NAME)) {
    return std::shared_ptr<const IComponent>();
  } else {
    return CompAssembly::getComponentByName(cname, nlevels);
  }
}

//------------------------------------------------------------------------------------------------
/** Test the intersection of the ray with the children of the component
 *assembly, for InstrumentRayTracer.
 * Uses the knowledge of the GridDetector shape to significantly speed up
 *tracking.
 *
 * @param testRay :: Track under test. The results are stored here.
 * @param searchQueue :: If a child is a sub-assembly then it is appended for
 *later searching. Unused.
 */
void GridDetector::testIntersectionWithChildren(Track &testRay,
                                                std::deque<IComponent_const_sptr> & /*searchQueue*/) const {
  /// Base point (x,y,z) = position of pixel 0,0
  V3D const basePoint = getRelativePosAtXYZ(0, 0, 0);

  /// Vertical (y-axis) basis vector of the detector
  V3D const vertical = getRelativePosAtXYZ(0, ypixels() - 1, 0) - basePoint;

  /// Horizontal (x-axis) basis vector of the detector
  V3D horizontal = getRelativePosAtXYZ(xpixels() - 1, 0, 0) - basePoint;

  // The beam direction
  V3D const beam = testRay.direction() * (-1.0);

  // From: http://en.wikipedia.org/wiki/Line-plane_intersection (taken on May 4,
  // 2011),
  // We build a matrix to solve the linear equation:
  Matrix<double> mat(3, 3);
  mat.setColumn(0, beam);
  mat.setColumn(1, horizontal);
  mat.setColumn(2, vertical);
  mat.Invert();

  // Multiply by the inverted matrix to find t,u,v
  V3D const tuv = mat * (testRay.startPoint() - basePoint);
  //  std::cout << tuv << "\n";

  // Intersection point
  V3D const intersec = beam * (tuv[0] * -1.0);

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

  // All pixels share the same pixel shape stored on the detector.
  // The parametrized form delegates to the base detector's shape.
  auto const pixelShape = componentInfo().sharedShape(pixelIndexAtXYZ(0, 0, 0));

  testRay.addLink(intersec, intersec, 0.0, *pixelShape, pixelIndexAtXYZ(xIndex, yIndex, 0));
}

//-------------------------------------------------------------------------------------------------
// ------------ IObjComponent methods ----------------

//-------------------------------------------------------------------------------------------------
/// Does the point given lie within this object component?
bool GridDetector::isValid(const V3D & /*point*/) const {
  throw Kernel::Exception::NotImplementedError("GridDetector::isValid() is not implemented.");
}

//-------------------------------------------------------------------------------------------------
/// Does the point given lie on the surface of this object component?
bool GridDetector::isOnSide(const V3D & /*point*/) const {
  throw Kernel::Exception::NotImplementedError("GridDetector::isOnSide() is not implemented.");
}

//-------------------------------------------------------------------------------------------------
/// Checks whether the track given will pass through this Component.
int GridDetector::interceptSurface(Track & /*track*/) const {
  throw Kernel::Exception::NotImplementedError("GridDetector::interceptSurface() is not implemented.");
}

//-------------------------------------------------------------------------------------------------
/// Finds the approximate solid angle covered by the component when viewed from
/// the point given
double GridDetector::solidAngle(const Geometry::SolidAngleParams & /*params*/) const {
  throw Kernel::Exception::NotImplementedError("GridDetector::solidAngle() is not implemented.");
}

//-------------------------------------------------------------------------------------------------
/// Try to find a point that lies within (or on) the object
int GridDetector::getPointInObject(V3D & /*point*/) const {
  throw Kernel::Exception::NotImplementedError("GridDetector::getPointInObject() is not implemented.");
}

void GridDetector::getBoundingBoxAtXYZ(int const x, int const y, int const z, BoundingBox &box) const {
  // Compute the pixel bounding box analytically, replicating ObjComponent::getBoundingBox
  // without needing an actual child Detector object.  Each pixel shares the same shape
  // (m_shape) and inherits the GridDetector's rotation with no additional per-pixel rotation.

  // For a parametrized detector the shape lives on the base.
  auto const pixelShape = componentInfo().sharedShape(pixelIndexAtXYZ(0, 0, 0));
  if (!pixelShape || !pixelShape->hasValidShape()) {
    box = BoundingBox();
    return;
  }

  const BoundingBox &shapeBox = pixelShape->getBoundingBox();
  if (shapeBox.isNull()) {
    box = BoundingBox();
    return;
  }

  // 1. Copy the shape's axis-aligned bounding box in the local (pixel) frame.
  box = BoundingBox(shapeBox);

  // 1a. For parametrized detectors, scale the shape extents by scalex/scaley/scalez
  //     so the per-pixel box matches the scaled pixel size (consistent with getPosAtXYZ).
  {
    double const scalex = scale('x'), scaley = scale('y'), scalez = scale('z');
    box.xMin() *= scalex;
    box.xMax() *= scalex;
    box.yMin() *= scaley;
    box.yMax() *= scaley;
    box.zMin() *= scalez;
    box.zMax() *= scalez;
  }

  // 2. Rotate: pixels have the same orientation as the parent GridDetector; there
  //    is no additional per-pixel rotation, so we apply the detector's own rotation.
  this->getRotation().rotateBB(box.xMin(), box.yMin(), box.zMin(), box.xMax(), box.yMax(), box.zMax());

  // 3. Translate to the pixel's absolute position in the instrument frame.
  Kernel::V3D const pixelPos = getPosAtXYZ(x, y, z);
  box.xMin() += pixelPos.X();
  box.xMax() += pixelPos.X();
  box.yMin() += pixelPos.Y();
  box.yMax() += pixelPos.Y();
  box.zMin() += pixelPos.Z();
  box.zMax() += pixelPos.Z();
}

//-------------------------------------------------------------------------------------------------
/**
 * Get the bounding box and store it in the given object. This is cached after
 * the first call.
 * @param assemblyBox :: A BoundingBox object that will be overwritten
 */
void GridDetector::getBoundingBox(BoundingBox &assemblyBox) const {
  assemblyBox = componentInfo().boundingBox(index(), &assemblyBox);
}

/**
 * Draws the objcomponent, If the handler is not set then this function does
 * nothing.
 */
void GridDetector::draw() const {
  if (Handle() == nullptr)
    return;
  Handle()->render();
}

/**
 * Draws the Object
 */
void GridDetector::drawObject() const { draw(); }

/**
 * Initializes the ObjComponent for rendering, this function should be called
 * before rendering.
 */
void GridDetector::initDraw() const {
  if (Handle() == nullptr)
    return;
  Handle()->initialize();
}

//-------------------------------------------------------------------------------------------------
/// Returns the shape of the Object
const std::shared_ptr<const IObject> GridDetector::shape() const {
  // --- Create a cuboid shape for your pixels ----
  double szX = xpixels();
  double szY = ypixels();
  double szZ = zpixels() == 0 ? 0.5 : zpixels();
  std::ostringstream xmlShapeStream;
  xmlShapeStream << " <cuboid id=\"detector-shape\"> "
                 << "<left-front-bottom-point x=\"" << szX << "\" y=\"" << -szY << "\" z=\"" << -szZ << "\"  /> "
                 << "<left-front-top-point  x=\"" << szX << "\" y=\"" << -szY << "\" z=\"" << szZ << "\"  /> "
                 << "<left-back-bottom-point  x=\"" << -szX << "\" y=\"" << -szY << "\" z=\"" << -szZ << "\"  /> "
                 << "<right-front-bottom-point  x=\"" << szX << "\" y=\"" << szY << "\" z=\"" << -szZ << "\"  /> "
                 << "</cuboid>";

  std::string xmlCuboidShape(xmlShapeStream.str());
  Geometry::ShapeFactory shapeCreator;
  std::shared_ptr<Geometry::IObject> cuboidShape = shapeCreator.createShape(xmlCuboidShape);

  return cuboidShape;
}

const Kernel::Material GridDetector::material() const { return Kernel::Material(); }

//-------------------------------------------------------------------------------------------------
// ------------ END OF IObjComponent methods ----------------
//-------------------------------------------------------------------------------------------------

/** Print information about elements in the assembly to a stream
 *  Overload the operator <<
 * @param os :: output stream
 * @param ass :: component assembly
 * @return stream representation of grid detector
 *
 *  Loops through all components in the assembly
 *  and call printSelf(os).
 *  Also output the number of children
 */
std::ostream &operator<<(std::ostream &os, const GridDetector &ass) {
  ass.printSelf(os);
  os << "************************\n";
  os << "Number of children :" << ass.nelements() << '\n';
  ass.printChildren(os);
  return os;
}

} // namespace Mantid::Geometry
