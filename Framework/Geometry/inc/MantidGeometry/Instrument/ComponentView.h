// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2007 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/IComponent.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidKernel/Quat.h"
#include "MantidKernel/V2D.h"
#include "MantidKernel/V3D.h"

#include <memory>
#include <string>
#include <vector>

namespace Poco {
namespace XML {
class XMLWriter;
} // namespace XML
} // namespace Poco

namespace Mantid {
namespace Geometry {
class ComponentInfo;
class DetectorInfo;

/** @class ComponentView ComponentView.h Geometry/Instrument/ComponentView.h

A ComponentView is what a workspace gives for a generic Component of its instrument. Component remains the class that
legacy trees are built from; code given either should rely only on IComponent.

A ComponentView is a view of one component of a beamline: it holds only its index in the beamline's ComponentInfo and
the beamline. Every getter reads the beamline, and the setters that move a component (setPos, setRot, translate,
rotate) and setDescription write to it, which needs a writable beamline. Children move with their parent. The
structure of a beamline is fixed when it is built, so setName, setParent and setSideBySideViewPos throw.

Views are made on demand, so two views of the same component are different objects. Compare
components by index() and beamline, not by address.
*/
class MANTID_GEOMETRY_DLL ComponentView : public virtual IComponent {
public:
  /// @return the name of this type
  virtual std::string typeName() const { return "Component"; }

  /// A view of the component at the given index of the beamline
  ComponentView(std::shared_ptr<BeamlineRef const> beamline, std::size_t index);

  IComponent *clone() const override;

  //! The ComponentID of the component of the beamline's legacy tree at this index, as a parametrized legacy component
  //! gives its base's. A view of a beamline without a legacy tree is its own.
  ComponentID getComponentID() const override;

  size_t index() const override;

  //! Structure is fixed by the beamline: throws
  void setParent(IComponent *) override;

  //! The component of the beamline's legacy tree at this index. A view of a beamline without a legacy tree, such as
  //! the view a legacy tree made from a beamline holds, is its own base.
  IComponent const *getBaseComponent() const override;
  //! Null, as for a parametrized legacy component: getParent() gives the parent
  IComponent const *getBareParent() const override;
  std::size_t registerContents(ComponentVisitor &component) const override;

  //! Return the parent, as made by makeComponentView, or null for the root
  std::shared_ptr<const IComponent> getParent() const override;
  //! Return an array of all ancestors
  std::vector<std::shared_ptr<const IComponent>> getAncestors() const override;

  bool isParentNamed(const std::string &expectedName, int maxDepth = -1) const;

  //! Names are fixed by the beamline: throws
  void setName(const std::string &) override;

  //! Get the IComponent name
  std::string getName() const override;

  //! Get the full pathname
  std::string getFullName() const override;

  //! Set the IComponent position, x, y, z respective to parent (if present)
  // otherwise absolute
  void setPos(double, double, double) override;
  void setPos(const Kernel::V3D &) override;

  //! The side-by-side view position is fixed by the beamline: throws
  void setSideBySideViewPos(const Kernel::V2D &) override;

  //! Set the orientation Kernel::Quaternion relative to parent (if present)
  // otherwise absolute
  void setRot(const Kernel::Quat &) override;

  //! Translate the IComponent (vector form). This is relative to parent if
  // present.
  void translate(const Kernel::V3D &) override;

  //! Translate the IComponent (x,y,z form). This is relative to parent if
  // present.
  void translate(const double, const double, const double) override;

  //! Rotate the IComponent. This is relative to parent.
  void rotate(const Kernel::Quat &) override;

  //! Rotate the IComponent by an angle in degrees with respect to an axis.
  void rotate(double, const Kernel::V3D &) override;

  //! Get the position relative to the parent IComponent (absolute if no parent)
  Kernel::V3D getRelativePos() const override;

  //! Get the position of the IComponent
  Kernel::V3D getPos() const override;

  std::optional<Kernel::V2D> getSideBySideViewPos() const override;

  //! Get the relative Orientation
  Kernel::Quat getRelativeRot() const override;

  //! Get the absolute orientation of the IComponent
  Kernel::Quat getRotation() const override;

  //! Get the distance to another IComponent
  double getDistance(const IComponent &) const override;

  /// Get the bounding box for this component and store it in the given argument
  void getBoundingBox(BoundingBox &boundingBox) const override;

  /** @name Parameter access */
  //@{
  /// Return the parameter names
  std::set<std::string> getParameterNames(bool recursive = true) const override;
  /// Returns a boolean indicating if the component has the named parameter
  bool hasParameter(const std::string &name, bool recursive = true) const override;
  /// Get a parameter's type, or an empty string if it is not found
  std::string getParameterType(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter defined as a double: a list of size 0 or 1
  std::vector<double> getNumberParameter(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter defined as an int: a list of size 0 or 1
  std::vector<int> getIntParameter(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter defined as a bool: a list of size 0 or 1
  std::vector<bool> getBoolParameter(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter defined as a Kernel::V3D: a list of size 0 or 1
  std::vector<Kernel::V3D> getPositionParameter(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter defined as a Kernel::Quat: a list of size 0 or 1
  std::vector<Kernel::Quat> getRotationParameter(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter defined as a string: a list of size 0 or 1
  std::vector<std::string> getStringParameter(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter's value as a string, whatever its type; empty if it is not found
  std::string getParameterAsString(const std::string &pname, bool recursive = true) const override;
  /// Get a parameter's visibility attribute; false if it is not found
  bool getParameterVisible(const std::string &p_name, bool recursive = true) const override;
  //@}

  /** Get this component parameter's description -- no recursive search within
   * children*/
  std::string getDescription() const;
  /** Get description of a parameter attached to this component  */
  std::string getParamDescription(const std::string &pname, bool recursive = true) const;
  /** Get a component's parameter short description */
  std::string getParamShortDescription(const std::string &pname, bool recursive = true) const;
  /** Get a components's short description*/
  std::string getShortDescription() const;
  /** Set the component's description */
  void setDescription(const std::string &descr);

  /// Get fitting parameter
  double getFittingParameter(const std::string &pname, double xvalue) const;

  void printSelf(std::ostream &) const override;

  /// Returns the ScaleFactor
  Kernel::V3D getScaleFactor() const override;

  virtual void writeXML(Poco::XML::XMLWriter &writer) const;
  virtual void appendXML(std::ostream &xmlStream) const;

  /// Whether this is a view of a writable beamline, such as a workspace's
  bool isParametrized() const override;

  /// The beamline this is a view of
  std::shared_ptr<BeamlineRef const> const &beamline() const;

protected:
  /// The beamline's ComponentInfo
  ComponentInfo const &componentInfo() const;
  /// The beamline's DetectorInfo
  DetectorInfo const &detectorInfo() const;
  /// The beamline's ComponentInfo, for writing. Throws if the beamline is read-only.
  ComponentInfo &mutableComponentInfo() const;

private:
  void setViewPosition(Kernel::V3D const &relativePosition);
  void setViewRotation(Kernel::Quat const &relativeRotation);

  /// Index of the component in the beamline's ComponentInfo
  std::size_t m_index;
  /// The beamline
  std::shared_ptr<BeamlineRef const> m_beamline;
};

} // namespace Geometry
} // namespace Mantid
