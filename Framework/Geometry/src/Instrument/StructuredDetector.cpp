// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/StructuredDetector.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidGeometry/Rendering/GeometryHandler.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Material.h"
#include "MantidKernel/Matrix.h"
#include <algorithm>
#include <array>
#include <boost/regex.hpp>
#include <memory>
#include <ostream>
#include <stdexcept>

namespace Mantid::Geometry {

using Kernel::V3D;

namespace {
/// IDs are linear in x and y, so the extreme IDs are at the corners
std::array<detid_t, 4> cornerDetectorIDs(StructuredDetector const &bank) {
  auto const x = bank.xPixels() - 1;
  auto const y = bank.yPixels() - 1;
  return {bank.getDetectorIDAtXY(0, 0), bank.getDetectorIDAtXY(x, 0), bank.getDetectorIDAtXY(0, y),
          bank.getDetectorIDAtXY(x, y)};
}
} // namespace

StructuredDetector::StructuredDetector(std::shared_ptr<BeamlineRef> beamline, std::size_t index)
    : CompAssembly(std::move(beamline), index), IObjComponent(nullptr) {
  setGeometryHandler(new GeometryHandler(this));
}

Beamline::StructuredGridComponent StructuredDetector::grid() const {
  return componentInfo().structuredGridComponent(index());
}

bool StructuredDetector::compareName(const std::string &proposedMatch) {
  static const boost::regex exp("StructuredDetector|structuredDetector|"
                                "structureddetector|structured_detector");

  return boost::regex_match(proposedMatch, exp);
}

/** Clone method
 *  Make a copy of the component assembly
 *  @return new(*this)
 */
IComponent *StructuredDetector::clone() const { return new StructuredDetector(beamline(), index()); }

//-------------------------------------------------------------------------------------------------
/** Return a pointer to the component in the assembly at the
 * (X,Y) pixel position.
 *
 * @param x :: index from 0..m_xPixels-1
 * @param y :: index from 0..m_yPixels-1
 * @return a pointer to the component in the assembly at the (X,Y) pixel
 *position
 * @throw runtime_error if the x/y pixel width is not set, or X/Y are out of
 *range
 */
std::shared_ptr<Detector> StructuredDetector::getAtXY(const size_t x, const size_t y) const {
  if (x >= xPixels())
    throw std::runtime_error("StructuredDetector::getAtXY: X specified is out of range.");
  if (y >= yPixels())
    throw std::runtime_error("StructuredDetector::getAtXY: Y specified is out of range.");

  // Get to column
  ICompAssembly_sptr xCol = std::dynamic_pointer_cast<ICompAssembly>(this->getChild(static_cast<int>(x)));
  if (!xCol)
    throw std::runtime_error("StructuredDetector::getAtXY: X specified is out of range.");
  return std::dynamic_pointer_cast<Detector>(xCol->getChild(static_cast<int>(y)));
}

/** Return the detector ID corresponding to the component in the assembly at the
 * (X,Y) pixel position. No bounds check is made!
 *
 * @param x :: index from 0..m_xPixels-1
 * @param y :: index from 0..m_yPixels-1
 * @return detector ID int
 * @throw runtime_error if the x/y pixel width is not set, or X/Y are out of
 *range
 */
detid_t StructuredDetector::getDetectorIDAtXY(const size_t x, const size_t y) const {
  auto const record = grid();
  if (record.idFillByFirstY)
    return static_cast<detid_t>(record.idStart + x * record.idStepByRow + y * record.idStep);
  else
    return static_cast<detid_t>(record.idStart + y * record.idStepByRow + x * record.idStep);
}

/** Given a detector ID, return the X,Y coords into the structured detector
 *
 * @param detectorID :: detectorID
 * @return pair of (x,y)
 */
std::pair<size_t, size_t> StructuredDetector::getXYForDetectorID(const detid_t detectorID) const {
  auto const record = grid();
  int id = detectorID - record.idStart;

  if ((record.idStepByRow == 0) || (record.idStep == 0))
    return std::pair<int, int>(-1, -1);

  int row = id / record.idStepByRow;
  int col = (id % record.idStepByRow) / record.idStep;

  if (record.idFillByFirstY) // x is the fast-changing axis
    return std::pair<int, int>(row, col);
  else
    return std::pair<int, int>(col, row);
}

/// Returns the number of pixels in the X direction.
/// @return number of X pixels
size_t StructuredDetector::xPixels() const { return static_cast<size_t>(grid().nX); }

/// Returns the red color channel for detector colors
/// @return red color channel

/// Returns the green color channel for detector colors
/// @return green color channel

/// Returns the blue color channel for detector colors
/// @return blue color channel

/// Returns the number of pixels in the Y direction.
/// @return number of Y pixels
size_t StructuredDetector::yPixels() const { return static_cast<size_t>(grid().nY); }

/// Returns the idStart
detid_t StructuredDetector::idStart() const { return grid().idStart; }

/// Returns the idFillByFirstY
bool StructuredDetector::idFillByFirstY() const { return grid().idFillByFirstY; }

/// Returns the idStepByRow
int StructuredDetector::idStepByRow() const { return grid().idStepByRow; }

/// Returns the idStep
int StructuredDetector::idStep() const { return grid().idStep; }

std::vector<double> StructuredDetector::getXValues() const { return grid().xVertices; }

std::vector<double> StructuredDetector::getYValues() const { return grid().yVertices; }

/** Returns the minimum detector id
 * @return minimum detector id
 */
detid_t StructuredDetector::minDetectorID() const {
  auto const corners = cornerDetectorIDs(*this);
  return *std::ranges::min_element(corners);
}

//-------------------------------------------------------------------------------------------------
/** Returns the maximum detector id
 * @return maximum detector id
 */
detid_t StructuredDetector::maxDetectorID() const {
  auto const corners = cornerDetectorIDs(*this);
  return *std::ranges::max_element(corners);
}

std::shared_ptr<const IComponent> StructuredDetector::getComponentByName(const std::string &cname, int nlevels) const {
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

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
// ------------ IObjComponent methods ----------------
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------

//-------------------------------------------------------------------------------------------------
/// Does the point given lie within this object component?
bool StructuredDetector::isValid(const V3D & /*point*/) const {
  throw Kernel::Exception::NotImplementedError("StructuredDetector::isValid() is not implemented.");
}

/// Does the point given lie on the surface of this object component?
bool StructuredDetector::isOnSide(const V3D & /*point*/) const {
  throw Kernel::Exception::NotImplementedError("StructuredDetector::isOnSide() is not implemented.");
}

/// Checks whether the track given will pass through this Component.
int StructuredDetector::interceptSurface(Track & /*track*/) const {
  throw Kernel::Exception::NotImplementedError("StructuredDetector::interceptSurface() is not implemented.");
}

/// Finds the approximate solid angle covered by the component when viewed from
/// the point given
double StructuredDetector::solidAngle(const Geometry::SolidAngleParams & /*params*/) const {
  throw Kernel::Exception::NotImplementedError("StructuredDetector::solidAngle() is not implemented.");
}

/// Try to find a point that lies within (or on) the object
int StructuredDetector::getPointInObject(V3D & /*point*/) const {
  throw Kernel::Exception::NotImplementedError("StructuredDetector::getPointInObject() is not implemented.");
}

/**
 * Get the bounding box and store it in the given object. This is cached after
 * the first call.
 * @param assemblyBox :: A BoundingBox object that will be overwritten
 */
void StructuredDetector::getBoundingBox(BoundingBox &assemblyBox) const {
  assemblyBox = componentInfo().boundingBox(index(), &assemblyBox);
}

/**
 * Draws the objcomponent, If the handler is not set then this function does
 * nothing.
 */
void StructuredDetector::draw() const {
  if (Handle() == nullptr)
    return;
  // Render the ObjComponent and then render the object
  Handle()->render();
}

/**
 * Draws the Object
 */
void StructuredDetector::drawObject() const {}

/**
 * Initializes the ObjComponent for rendering, this function should be called
 * before rendering.
 */
void StructuredDetector::initDraw() const {
  if (Handle() == nullptr)
    return;

  Handle()->initialize();
}

/// Returns the shape of the Object
const std::shared_ptr<const IObject> StructuredDetector::shape() const {
  // --- Create a hexahedral shape for your pixels ----
  auto const record = grid();
  auto const &xValues = record.xVertices;
  auto const &yValues = record.yVertices;
  auto const nX = static_cast<size_t>(record.nX);
  auto const nY = static_cast<size_t>(record.nY);
  auto w = nX + 1;
  auto xlb = xValues[0];
  auto xlf = xValues[w * nY];
  auto xrf = xValues[(w * nY) + nX];
  auto xrb = xValues[w];
  auto ylb = yValues[0];
  auto ylf = yValues[(w * nY)];
  auto yrf = yValues[(w * nY) + nX];
  auto yrb = yValues[w];

  std::ostringstream xmlShapeStream;

  xmlShapeStream << "<hexahedron id=\"detector-shape\" >"
                 << "<left-back-bottom-point x=\"" << xlb << "\""
                 << " y=\"" << ylb << "\""
                 << " z=\"0\" />"
                 << "<left-front-bottom-point x=\"" << xlf << "\""
                 << " y=\"" << ylf << "\""
                 << " z=\"0\" />"
                 << "<right-front-bottom-point x=\"" << xrf << "\""
                 << " y=\"" << yrf << "\""
                 << " z=\"0\" />"
                 << "<right-back-bottom-point x=\"" << xrb << "\""
                 << " y=\"" << yrb << "\""
                 << " z=\"0\" />"
                 << "<left-back-top-point x=\"" << xlb << "\""
                 << " y=\"" << ylb << "\""
                 << " z=\"0.5\" />"
                 << "<left-front-top-point x=\"" << xlf << "\""
                 << " y=\"" << ylf << "\""
                 << " z=\"0.5\" />"
                 << "<right-front-top-point x=\"" << xrf << "\""
                 << " y=\"" << yrf << "\""
                 << " z=\"0.5\" />"
                 << "<right-back-top-point x=\"" << xrb << "\""
                 << " y=\"" << yrb << "\""
                 << " z=\"0.5\" />"
                 << "</hexahedron>";

  std::string xmlHexahedralShape(xmlShapeStream.str());
  Geometry::ShapeFactory shapeCreator;

  return shapeCreator.createShape(xmlHexahedralShape);
}

const Kernel::Material StructuredDetector::material() const { return Kernel::Material(); }

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
// ------------ END OF IObjComponent methods ----------------
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------

/** Print information about elements in the assembly to a stream
 *  Overload the operator <<
 * @param os :: output stream
 * @param ass :: component assembly
 * @return stream representation of structured detector
 *
 *  Loops through all components in the assembly
 *  and call printSelf(os).
 *  Also output the number of children
 */
std::ostream &operator<<(std::ostream &os, const StructuredDetector &ass) {
  ass.printSelf(os);
  os << "************************\n";
  os << "Number of children :" << ass.nelements() << '\n';
  ass.printChildren(os);
  return os;
}

} // namespace Mantid::Geometry
