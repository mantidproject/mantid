// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/IObjComponent.h"
#include "MantidGeometry/Instrument/ComponentView.h"

#include <memory>
#include <string>

namespace Mantid {
namespace Geometry {

/** @class ObjComponentView ObjComponentView.h Geometry/Instrument/ObjComponentView.h

An ObjComponentView is what a workspace gives for an ObjComponent of its instrument: a component with a shape.
ObjComponent remains the class that legacy trees and detectors are built from; code given either should rely only on
IObjComponent.

As a ComponentView, it holds only its index in the beamline's ComponentInfo and the beamline. Its shape is the one the
beamline holds at that index, which may be null for a component made without one, and it is placed where the beamline
places it.
*/
class MANTID_GEOMETRY_DLL ObjComponentView : public ComponentView, public virtual IObjComponent {
public:
  /// @return the name of this type
  std::string typeName() const override { return "ObjComponent"; }
  /// type string
  std::string type() const override { return "PhysicalComponent"; }

  /// A view of the component at the given index of the beamline
  ObjComponentView(std::shared_ptr<BeamlineRef const> beamline, std::size_t index);

  IComponent *clone() const override;

  bool isValid(const Kernel::V3D &point) const override;
  bool isOnSide(const Kernel::V3D &point) const override;
  int interceptSurface(Track &track) const override;
  double solidAngle(const Geometry::SolidAngleParams &params) const override;
  /// The bounding box of the shape, scaled, rotated and moved to where the beamline puts it
  void getBoundingBox(BoundingBox &absoluteBB) const override;
  /// get Height (Y-dimension) value for component
  double getHeight() const;
  /// get Width (X-dimension) value for component
  double getWidth() const;
  /// get Depth (Z-dimension) value for component
  double getDepth() const;

  int getPointInObject(Kernel::V3D &point) const override;
  // Rendering member functions
  void draw() const override;
  void drawObject() const override;
  void initDraw() const override;

  /// The shape the beamline holds for the component: null for one made without a shape
  const std::shared_ptr<const IObject> shape() const override;
  /// Return the material this component is made from
  const Kernel::Material material() const override;

  size_t registerContents(ComponentVisitor &componentVisitor) const override;

private:
  /// The point in the shape's coordinates: the component's position and rotation taken out
  Kernel::V3D factorOutComponentPosition(const Kernel::V3D &point) const;
  /// Rotates a point by the reverse of the component's rotation
  Kernel::V3D takeOutRotation(Kernel::V3D point) const;
};

} // namespace Geometry
} // namespace Mantid
