// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/ObjComponentView.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ComponentVisitor.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidGeometry/Objects/IObject.h"
#include "MantidGeometry/Objects/Track.h"
#include "MantidGeometry/Rendering/GeometryHandler.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Material.h"

#include <utility>

namespace Mantid::Geometry {

using Kernel::Quat;
using Kernel::V3D;

ObjComponentView::ObjComponentView(std::shared_ptr<BeamlineRef const> beamline, std::size_t index)
    : ComponentView(std::move(beamline), index) {}

IComponent *ObjComponentView::clone() const { return new ObjComponentView(beamline(), index()); }

const std::shared_ptr<const IObject> ObjComponentView::shape() const { return componentInfo().sharedShape(index()); }

const Kernel::Material ObjComponentView::material() const {
  auto const objectShape = shape();
  return objectShape ? objectShape->material() : Kernel::Material();
}

/// Does the point given lie within this object component?
bool ObjComponentView::isValid(const V3D &point) const {
  auto const objectShape = shape();
  // If the form of this component is not defined, just treat as a point
  if (!objectShape)
    return getPos() == point;
  return objectShape->isValid(factorOutComponentPosition(point) / getScaleFactor()) != 0;
}

/// Does the point given lie on the surface of this object component?
bool ObjComponentView::isOnSide(const V3D &point) const {
  auto const objectShape = shape();
  // If the form of this component is not defined, just treat as a point
  if (!objectShape)
    return getPos() == point;
  return objectShape->isOnSide(factorOutComponentPosition(point) / getScaleFactor()) != 0;
}

/** Checks whether the track given will pass through this component.
 *  @param track :: The Track to test (N.B. Will be modified if hits are found)
 *  @returns The number of track segments added
 *  @throw NullPointerException if the component has no shape
 */
int ObjComponentView::interceptSurface(Track &track) const {
  auto const objectShape = shape();
  if (!objectShape)
    throw Kernel::Exception::NullPointerException("ObjComponent::interceptSurface", "shape");

  Track probeTrack(factorOutComponentPosition(track.startPoint()), takeOutRotation(track.direction()));
  const int intercepts = objectShape->interceptSurface(probeTrack);

  auto const rotation = getRotation();
  auto const scaleFactor = getScaleFactor();
  auto const position = getPos();
  for (auto const &link : probeTrack) {
    V3D in = link.entryPoint;
    rotation.rotate(in);
    in *= scaleFactor;
    in += position;
    V3D out = link.exitPoint;
    rotation.rotate(out);
    out *= scaleFactor;
    out += position;
    track.addLink(in, out, out.distance(track.startPoint()), *objectShape, index());
  }
  return intercepts;
}

/** Finds the approximate solid angle covered by the component when viewed from the point given
 *  @param params :: The position from which the component is being viewed, and number of cylinder slices
 *  @returns The solid angle in steradians
 *  @throw NullPointerException if the component has no shape
 */
double ObjComponentView::solidAngle(const Geometry::SolidAngleParams &params) const {
  if (!shape())
    throw Kernel::Exception::NullPointerException("ObjComponent::solidAngle", "shape");
  return componentInfo().solidAngle(index(), params);
}

/** The bounding box of the component, as the beamline gives it.
 * @param absoluteBB :: [InOut] The bounding box is stored here. If it is not axis aligned, its coordinate system is
 * the one the result is aligned to.
 */
void ObjComponentView::getBoundingBox(BoundingBox &absoluteBB) const {
  absoluteBB = componentInfo().boundingBox(index(), &absoluteBB);
}

/// Gets the height of the object by querying its bounding box
double ObjComponentView::getHeight() const {
  const BoundingBox &bbox = shape()->getBoundingBox();
  return (bbox.yMax() - bbox.yMin()) / getScaleFactor().Y();
}

/// Gets the width of the object by querying its bounding box
double ObjComponentView::getWidth() const {
  const BoundingBox &bbox = shape()->getBoundingBox();
  return (bbox.xMax() - bbox.xMin()) / getScaleFactor().X();
}

/// Gets the depth of the object by querying its bounding box
double ObjComponentView::getDepth() const {
  const BoundingBox &bbox = shape()->getBoundingBox();
  return (bbox.zMax() - bbox.zMin()) / getScaleFactor().Z();
}

/**
 * Try to find a point that lies within (or on) the object
 * @param point :: On exit, set to the point value (if found)
 * @return 1 if point found, 0 otherwise
 * @throw NullPointerException if the component has no shape
 */
int ObjComponentView::getPointInObject(V3D &point) const {
  auto const objectShape = shape();
  if (!objectShape)
    throw Kernel::Exception::NullPointerException("ObjComponent::getPointInObject", "shape");
  // The shape gives a point in its own coordinates
  int const result = objectShape->getPointInObject(point);
  if (result) {
    point *= getScaleFactor();
    getRotation().rotate(point);
    point += getPos();
  }
  return result;
}

V3D ObjComponentView::factorOutComponentPosition(const V3D &point) const { return takeOutRotation(point - getPos()); }

V3D ObjComponentView::takeOutRotation(V3D point) const {
  Quat unRotate = getRotation();
  unRotate.inverse();
  unRotate.rotate(point);
  return point;
}

/// Draws the component. Does nothing if there is no handler.
void ObjComponentView::draw() const {
  if (Handle() == nullptr)
    return;
  Handle()->render();
}

/// Draws the shape
void ObjComponentView::drawObject() const {
  if (auto const objectShape = shape())
    objectShape->draw();
}

/// Initializes the component for rendering. Call it before rendering.
void ObjComponentView::initDraw() const {
  if (Handle() == nullptr)
    return;
  if (auto const objectShape = shape())
    objectShape->initDraw();
  Handle()->initialize();
}

size_t ObjComponentView::registerContents(ComponentVisitor &componentVisitor) const {
  auto const objectShape = shape();
  if (objectShape && objectShape->isFiniteGeometry())
    return componentVisitor.registerGenericObjComponent(*this);
  return componentVisitor.registerInfiniteObjComponent(*this);
}

} // namespace Mantid::Geometry
