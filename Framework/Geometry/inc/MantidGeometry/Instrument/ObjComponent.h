// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2007 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/IObjComponent.h"
#include "MantidGeometry/Instrument/Component.h"

#ifdef _WIN32
#pragma warning(disable : 4250)
#endif

namespace Mantid {
namespace Geometry {
class Objects;
//----------------------------------------------------------------------
// Forward Declaration
//----------------------------------------------------------------------

/** Object Component class, this class brings together the physical attributes
   of the component
    to the positioning and geometry tree.

    @author Laurent C Chapon, ISIS, RAL
    @date 26/09/2007
    @author Russell Taylor, Tessella Support Services plc
    @date 26/06/2008
*/
class MANTID_GEOMETRY_DLL ObjComponent : public virtual IObjComponent, public Component {
public:
  /// type string
  std::string type() const override { return "PhysicalComponent"; }

  /// A view of the component at the given index of the beamline
  ObjComponent(std::shared_ptr<BeamlineRef> beamline, std::size_t index);

  IComponent *clone() const override { return new ObjComponent(beamline(), index()); }

  bool isValid(const Kernel::V3D &point) const override;
  bool isOnSide(const Kernel::V3D &point) const override;
  int interceptSurface(Track &track) const override;
  double solidAngle(const Geometry::SolidAngleParams &params) const override;
  ///@todo This should go in favour of just the class related one.
  void boundingBox(double &xmax, double &ymax, double &zmax, double &xmin, double &ymin, double &zmin) const;
  /// get bounding box, which may or may not be axis aligned;
  void getBoundingBox(BoundingBox &absoluteBB) const override;
  /// get Height (Y-dimension) value for component
  virtual double getHeight() const;
  /// get Width (X-dimension) value for component
  virtual double getWidth() const;
  /// get Depth (Z-dimension) value for component
  virtual double getDepth() const;

  int getPointInObject(Kernel::V3D &point) const override;
  // Rendering member functions
  void draw() const override;
  void drawObject() const override;
  void initDraw() const override;

  /// Return the shape of the component
  const std::shared_ptr<const IObject> shape() const override;
  /// Return the material this component is made from
  const Kernel::Material material() const override;

protected:
  const Kernel::V3D factorOutComponentPosition(const Kernel::V3D &point) const;
  const Kernel::V3D takeOutRotation(Kernel::V3D point) const;
};

} // namespace Geometry
} // namespace Mantid
