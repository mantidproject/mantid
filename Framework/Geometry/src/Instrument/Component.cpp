// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/IComponent.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ComponentVisitor.h"
#include "MantidGeometry/Instrument/FitParameter.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidKernel/EigenConversionHelpers.h"
#include "MantidKernel/Exception.h"

#include <Poco/SAX/AttributesImpl.h>
#include <Poco/XML/XMLWriter.h>

#include <utility>

namespace Mantid::Geometry {

using Kernel::Quat;
using Kernel::V2D;
using Kernel::V3D;

namespace {
/** The beamline a parametrized component of `base` is a view of.
 * @param base :: The unparametrized component
 * @param map :: The map parametrizing it
 * @return The beamline that the map gives for the base component's instrument
 * @throws std::invalid_argument if the map gives no beamline for that instrument, or the base component is not in it
 */
BeamlineRef viewedBeamline(Component const &base, ParameterMap const &map) {
  IComponent const *root = &base;
  while (auto const *const parent = root->getBareParent()) {
    root = parent;
  }
  auto beamline = map.beamlineOf(dynamic_cast<Instrument const *>(root));
  if (!beamline.componentInfo || base.index() >= beamline.componentInfo->size()) {
    throw std::invalid_argument("Component::Component() - A parametrized component must belong to the instrument its "
                                "parameter map is attached to.");
  }
  return beamline;
}
} // namespace

/** Constructor for a parametrized Component.
 * @param base :: a Component that is the base (un-parametrized) component
 * @param map :: a ParameterMap to parameterize the component
 */
Component::Component(const IComponent *base, const ParameterMap *map)
    : m_parent(nullptr), m_base(dynamic_cast<const Component *>(base)), m_map(map) {
  if (!m_base) {
    throw std::invalid_argument("Component::Component() - Cannot construct a "
                                "parameterized component from an invalid base component.");
  }
  if (m_map) {
    m_beamline = viewedBeamline(*m_base, *m_map);
    m_index = m_base->m_index;
  }
}

/** Empty constructor
 *  Create a component with null parent
 */
Component::Component() : m_parent(nullptr), m_base(nullptr), m_map(nullptr), m_name(), m_pos(), m_rot() {}

/** Constructor by value
 *  @param name :: Component name
 *  @param parent :: parent Component (optional)
 */
Component::Component(std::string name, IComponent *parent)
    : m_parent(parent), m_base(nullptr), m_map(nullptr), m_name(std::move(name)), m_pos(), m_rot() {}

/** Constructor by value
 *  @param name :: Component name
 *  @param position :: position
 *  absolute or relative if the parent is defined
 *  @param parent :: parent Component
 */
Component::Component(std::string name, const V3D &position, IComponent *parent)
    : m_parent(parent), m_base(nullptr), m_map(nullptr), m_name(std::move(name)), m_pos(position), m_rot() {}

/** Constructor
 *  @param name :: Component name
 *  @param position :: position (relative to parent, if present)
 *  @param rotation :: orientation quaternion (relative to parent, if present)
 *  @param parent :: parent Component (optional)
 */
Component::Component(std::string name, const V3D &position, const Quat &rotation, IComponent *parent)
    : m_parent(parent), m_base(nullptr), m_map(nullptr), m_name(std::move(name)), m_pos(position), m_rot(rotation) {}

//------------------------------------------------------------------------------------------------
/** Return true if the Component is, in fact, parametrized
 *  (that is - it has a valid parameter map)
 */
bool Component::isParametrized() const { return (m_map != nullptr); }

/** Clone method
 *  Make a copy of the Component
 *  @return new(*this)
 */
IComponent *Component::clone() const {
  // TODO : overload to copy the new pmap
  // Create a new one with pmap parameter
  /// if pmap not present throw
  return new Component(*this);
}

/**  Get the component's ID (pointer address)
 *   @return ID
 */
ComponentID Component::getComponentID() const {
  if (m_map)
    return ComponentID(const_cast<Component *>(m_base));
  else
    return ComponentID(const_cast<Component *>(this));
}

const IComponent *Component::getBaseComponent() const {
  if (m_map)
    return const_cast<const Component *>(m_base);
  else
    return const_cast<const Component *>(this);
}

//-------------------------------------------------------------------------------
/** Set the parent. Previous parenting is lost.
 *  @param comp :: the parent Component
 */
void Component::setParent(IComponent *comp) {
  if (m_map)
    throw Kernel::Exception::NotImplementedError("Component::setParent (for Parametrized Component)");
  m_parent = comp;
}

//--------------------------------------------------------------------------------------------
/** Get a pointer to the parent.
 *  @return this.parent
 */
std::shared_ptr<const IComponent> Component::getParent() const {
  if (this->m_map) {
    std::shared_ptr<const IComponent> parent = m_base->getParent();
    return ParComponentFactory::create(parent, m_map);
  } else
    return std::shared_ptr<const IComponent>(m_parent, NoDeleting());
}

//--------------------------------------------------------------------------------------------
/** Return true if one of the parents of this component is named something
 *
 * @param expectedName :: case-sensitive name to look for.
 * @param maxDepth :: levels of recursion to look into, -1 for no limit
 *(default)
 * @return true if a parent matches, false otherwise
 */
bool Component::isParentNamed(const std::string &expectedName, int maxDepth) const {
  if (m_map) {
    auto const &componentInfo = *m_beamline.componentInfo;
    auto ancestor = index();
    for (int depth = 0; componentInfo.hasParent(ancestor) && (depth < maxDepth || maxDepth < 0); ++depth) {
      ancestor = componentInfo.parent(ancestor);
      if (componentInfo.name(ancestor) == expectedName)
        return true;
    }
    return false;
  }
  int depth = 0;
  const IComponent *parent = m_parent;
  while (parent && (depth < maxDepth || maxDepth < 0)) {
    // Correct name? stop searching
    if (parent->getName() == expectedName)
      return true;
    parent = parent->getBareParent();
    depth++;
  }
  return false;
}

//--------------------------------------------------------------------------------------------
/** Returns an array of all ancestors of this component,
 *  starting with the direct parent and moving up
 *  @return An array of pointers to ancestor components
 */
std::vector<std::shared_ptr<const IComponent>> Component::getAncestors() const {
  std::vector<std::shared_ptr<const IComponent>> ancs;

  std::shared_ptr<const IComponent> current = this->getParent();
  while (current) {
    ancs.emplace_back(current);
    current = current->getParent();
  }
  return ancs;
}

//--------------------------------------------------------------------------------------------
/** Set the name of the Component (currently does nothing)
 *  @param s :: name string
 */
void Component::setName(const std::string &s) {
  if (!m_map)
    this->m_name = s;
  else
    throw Kernel::Exception::NotImplementedError("Component::setName (for Parametrized Component)");
}

//--------------------------------------------------------------------------------------------
/** Get the name of the Component
 *  @return this.name
 */
std::string Component::getName() const {
  if (m_map)
    return m_beamline.componentInfo->name(index());
  else
    return m_name;
}

/** Get the full path name of the Component
 *  @return full path name
 */
std::string Component::getFullName() const {
  if (m_map) {
    return m_beamline.componentInfo->fullName(index());
  }
  std::vector<std::shared_ptr<const IComponent>> ancestors = this->getAncestors();
  if (ancestors.empty()) {
    return this->getName();
  } else {
    std::ostringstream oss;
    std::vector<std::shared_ptr<const IComponent>>::reverse_iterator rit;
    for (rit = ancestors.rbegin(); rit < ancestors.rend(); ++rit) {
      oss << (*rit)->getName() << "/";
    }
    oss << this->getName();
    return oss.str();
  }
}

/** The ComponentInfo that a parametrized component writes to: the beamline it views, which must be its map's own.
 * @param method :: The name of the calling method, for the error message
 * @return The map's ComponentInfo
 * @throws NotImplementedError if the component views a beamline its map does not own, e.g. the physical instrument's
 */
ComponentInfo &Component::writableComponentInfo(std::string const &method) const {
  // The views of a map are made from a pointer to const, but writing through them is how they forward their
  // mutators, so the cast lives here and only here.
  auto &map = const_cast<ParameterMap &>(*m_map);
  auto &componentInfo = map.mutableComponentInfo();
  if (m_beamline.componentInfo.get() != &componentInfo) {
    throw Kernel::Exception::NotImplementedError("Component::" + method +
                                                 " (for a Parametrized Component of a beamline its map does not own)");
  }
  return componentInfo;
}

/** Move a parametrized component, and its children with it, to a position relative to its parent
 * @param relativePosition :: The position in the parent's frame, or the absolute position for a root
 */
void Component::setViewPosition(V3D const &relativePosition) {
  auto &componentInfo = writableComponentInfo("setPos");
  auto const componentIndex = index();
  if (!componentInfo.hasParent(componentIndex)) {
    componentInfo.setPosition(componentIndex, relativePosition);
    return;
  }
  auto const parentIndex = componentInfo.parent(componentIndex);
  auto offset = relativePosition;
  componentInfo.rotation(parentIndex).rotate(offset);
  componentInfo.setPosition(componentIndex, componentInfo.position(parentIndex) + offset);
}

/** Rotate a parametrized component, and its children with it, to a rotation relative to its parent
 * @param relativeRotation :: The rotation in the parent's frame, or the absolute rotation for a root
 */
void Component::setViewRotation(Quat const &relativeRotation) {
  auto &componentInfo = writableComponentInfo("setRot");
  auto const componentIndex = index();
  if (!componentInfo.hasParent(componentIndex)) {
    componentInfo.setRotation(componentIndex, relativeRotation);
    return;
  }
  componentInfo.setRotation(componentIndex,
                            componentInfo.rotation(componentInfo.parent(componentIndex)) * relativeRotation);
}

/** Set the position of the Component
 *  The position is with respect to the parent Component
 *  @param x :: x position
 *  @param y :: y position
 *   @param z :: z position
 */
void Component::setPos(double x, double y, double z) { setPos(V3D(x, y, z)); }

/** Set the position of the Component
 *  The position is with respect to the parent Component
 *  @param v :: vector position
 */
void Component::setPos(const V3D &v) {
  if (!m_map)
    m_pos = v;
  else
    setViewPosition(v);
}

/** Set the position of the Component in the side-by-side instrument view, relative to its parent's
 *  @param pos :: The position
 *  @throws NotImplementedError for a parametrized component, whose position comes from the instrument definition
 */
void Component::setSideBySideViewPos(const Kernel::V2D &pos) {
  if (m_map)
    throw Kernel::Exception::NotImplementedError("Component::setSideBySideViewPos (for Parametrized Component)");
  m_sidebysideviewpos = pos;
}

/** Set the orientation of the Component
 *  The position is with respect to the parent Component
 *  @param q :: rotation quaternion
 */
void Component::setRot(const Quat &q) {
  if (!m_map)
    m_rot = q;
  else
    setViewRotation(q);
}

/** Translate the Component relative to the parent Component
 *  @param x :: translation on the x-axis
 *   @param y :: translation on the y-axis
 *  @param z :: translation on the z-axis
 */
void Component::translate(const double x, const double y, const double z) { translate(V3D(x, y, z)); }

/** Translate the Component relative to the parent Component
 *  @param v :: translation vector
 */
void Component::translate(const V3D &v) {
  if (!m_map)
    m_pos += v;
  else
    setViewPosition(getRelativePos() + v);
}

/** Rotate the Component relative to the parent Component
 *  @param r :: translation vector
 */
void Component::rotate(const Quat &r) {
  if (!m_map)
    m_rot = m_rot * r;
  else
    setViewRotation(getRelativeRot() * r);
}

/** Rotate the Component by an angle in degrees with respect to an axis.
 * @param angle :: the number of degrees to rotate
 * @param axis :: The Vector to rotate around
 */
void Component::rotate(double angle, const V3D &axis) {
  (void)angle; // Avoid compiler warning
  (void)axis;  // Avoid compiler warning
  throw Kernel::Exception::NotImplementedError("Rotate(double angle, const V3D& axis) has not been implemented");
}

/** Get ScaleFactor of detector.  Looks at the "sca" parameter in the parameter
 *map.
 *
 * @returns A vector of the scale factors (1,1,1) if not set
 */
V3D Component::getScaleFactor() const {
  if (m_map) {
    return m_beamline.componentInfo->scaleFactor(index());
  }
  return V3D(1, 1, 1);
}

/// Returns the index of the component, or ComponentInfo::invalidIndex if the instrument has not been cached
size_t Component::index() const { return (m_base && !m_map) ? m_base->m_index : m_index; }

bool Component::hasComponentInfo() const { return static_cast<bool>(m_beamline.componentInfo); }

/// Return the relative position to the parent Component
Kernel::V3D Component::getRelativePos() const {
  if (m_map) {
    return m_beamline.componentInfo->relativePosition(index());
  }
  return m_pos;
}

/// Return the absolute position of the Component
Kernel::V3D Component::getPos() const {
  if (m_map) {
    return m_beamline.componentInfo->position(index());
  }
  if (!m_parent) {
    return m_pos;
  }
  V3D absPos(m_pos);
  m_parent->getRotation().rotate(absPos);
  return absPos + m_parent->getPos();
}

/// Return the position of the component required on the instrument side by side view
std::optional<Kernel::V2D> Component::getSideBySideViewPos() const {
  if (m_map) {
    // The beamline holds the absolute position, as the base component gives it
    auto const &componentInfo = *m_beamline.componentInfo;
    if (!componentInfo.hasSideBySideViewPosition(index())) {
      return std::nullopt;
    }
    return componentInfo.sideBySideViewPosition(index());
  } else if (!m_parent) {
    return m_sidebysideviewpos;
  } else {
    if ((!m_sidebysideviewpos) && (!m_parent->getSideBySideViewPos()))
      return std::nullopt;
    else {
      V2D absPos = m_sidebysideviewpos ? *m_sidebysideviewpos : V2D{0., 0.};
      V2D parentPos = m_parent->getSideBySideViewPos() ? *m_parent->getSideBySideViewPos() : V2D{0., 0.};
      return absPos + parentPos;
    }
  }
}

/// Return the relative rotation of the Component to the parent
Kernel::Quat Component::getRelativeRot() const {
  if (m_map) {
    return m_beamline.componentInfo->relativeRotation(index());
  }
  return m_rot;
}

/// Return the absolute rotation of the Component
Kernel::Quat Component::getRotation() const {
  if (m_map) {
    return m_beamline.componentInfo->rotation(index());
  }
  if (!m_parent) {
    return m_rot;
  }
  return m_parent->getRotation() * m_rot;
}

/** Gets the distance between two Components
 *  @param comp :: The Component to measure against
 *  @returns The distance
 */
double Component::getDistance(const IComponent &comp) const { return getPos().distance(comp.getPos()); }

/**
 * Get the bounding box for this component. It is no shape so gives an empty
 * box.
 * @param boundingBox :: [Out] The resulting bounding box is stored here.
 */
void Component::getBoundingBox(BoundingBox &boundingBox) const { boundingBox = BoundingBox(); }

/**
 * Get the names of the parameters for this component.
 * @param recursive :: If true, the parameters for all of the parent components
 * are also included
 * @returns A set of strings giving the parameter names for this component
 */
std::set<std::string> Component::getParameterNames(bool recursive) const {
  if (!m_map)
    return std::set<std::string>();
  return m_beamline.componentInfo->getParameterNames(index(), recursive);
}

/**
 * Returns a boolean indicating if the component has the named parameter
 * @param name :: The name of the parameter
 * @param recursive :: If true the parent components will also be searched
 * (Default: true)
 * @returns A boolean indicating if the search was successful or not.
 */
bool Component::hasParameter(const std::string &name, bool recursive) const {
  if (!m_map)
    return false;
  return m_beamline.componentInfo->hasParameter(index(), name, recursive);
}

/** Get a parameter defined as a double
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns A list of size 0 or 1 holding the value
 */
std::vector<double> Component::getNumberParameter(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getNumberParameter(index(), pname, recursive);
}

/** Get a parameter defined as an int
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns A list of size 0 or 1 holding the value
 */
std::vector<int> Component::getIntParameter(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getIntParameter(index(), pname, recursive);
}

/** Get a parameter defined as a bool
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns A list of size 0 or 1 holding the value
 */
std::vector<bool> Component::getBoolParameter(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getBoolParameter(index(), pname, recursive);
}

/** Get a parameter defined as a Kernel::V3D
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns A list of size 0 or 1 holding the value
 */
std::vector<V3D> Component::getPositionParameter(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getPositionParameter(index(), pname, recursive);
}

/** Get a parameter defined as a Kernel::Quat
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns A list of size 0 or 1 holding the value
 */
std::vector<Quat> Component::getRotationParameter(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getRotationParameter(index(), pname, recursive);
}

/** Get a parameter defined as a string
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns A list of size 0 or 1 holding the value
 */
std::vector<std::string> Component::getStringParameter(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getStringParameter(index(), pname, recursive);
}

/** Get a parameter's type
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns The parameter's type, or an empty string if it is not found
 */
std::string Component::getParameterType(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getParameterType(index(), pname, recursive);
}

/** Get a parameter's value as a string, whatever its type
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns The value, or an empty string if it is not found
 */
std::string Component::getParameterAsString(const std::string &pname, bool recursive) const {
  if (!m_map)
    return {};
  return m_beamline.componentInfo->getParameterAsString(index(), pname, recursive);
}

/** Get the visibility attribute of a parameter
 * @param p_name :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent components
 * @returns The visibility attribute, or false if the parameter is not found
 */
bool Component::getParameterVisible(const std::string &p_name, bool recursive) const {
  if (!m_map)
    return false;
  return m_beamline.componentInfo->getParameterVisible(index(), p_name, recursive);
}

/** Prints a text representation of itself
 * @param os :: The output stream to write to
 */
void Component::printSelf(std::ostream &os) const {
  std::shared_ptr<const IComponent> parent = getParent();
  os << "Name : " << getName() << '\n';
  os << "Type: " << this->type() << '\n';
  if (parent)
    os << "Parent: " << parent->getName() << '\n';
  else
    os << "Parent: None\n";

  os << "Position : " << getPos() << '\n';
  os << "Orientation :" << getRelativeRot() << '\n';
}

/** Prints a text representation
 * @param os :: The output stream to write to
 * @param comp :: The Component to output
 * @returns The output stream
 */
std::ostream &operator<<(std::ostream &os, const Component &comp) {
  comp.printSelf(os);
  return os;
}

void Component::writeXML(Poco::XML::XMLWriter &writer) const {
  Poco::XML::AttributesImpl attr;
  attr.addAttribute("", "pos", "", "", m_pos.toString());
  writer.startElement("", "Component", "", attr);
  writer.endElement("", "Component", "");
}

//------------------------------------------------------------------------------------------------
/** Append to an open XML string
 * @param xmlStream :: string to append to. */
void Component::appendXML(std::ostream &xmlStream) const {
  xmlStream << "<pos>";
  m_pos.write(xmlStream);
  xmlStream << "</pos>\n";
  xmlStream << "<rot>" << m_rot << "</rot>\n";
}

//--------------------------------------------------------------------------
// Private methods
//--------------------------------------------------------------------------

/**
 * Get a parameter's description.
 * Only parameterized component can have description
 *
 * @param pname :: The name of the parameter
 * @param recursive :: If true the search will walk up through the parent
 * components
 * @returns std::string describing parameter if such description is defined
 * or empty string if not.
 */

std::string Component::getParamDescription(const std::string &pname, bool recursive) const {
  if (!m_map) { // no description for non-parameterized components
    return std::string("");
  }
  return m_beamline.componentInfo->getParamDescription(index(), pname, recursive);
}
/** Get this parameter's description -- no recursive search within children*/
std::string Component::getDescription() const {
  auto name = this->getName();
  return this->getParamDescription(name, false);
}

/**
 * Get a parameter's short description
 * Only parameterized component can have description
 *
 * @param pname ::     The name of the parameter
 * @param recursive :: If true the search will walk up through the parent
 * components
 * @returns std::string describing parameter if such description is defined
 * or empty string if not.
 */
std::string Component::getParamShortDescription(const std::string &pname, bool recursive) const {
  if (!m_map) { // no tooltips for non-parameterized components
    return std::string("");
  }
  return m_beamline.componentInfo->getParamShortDescription(index(), pname, recursive);
}

/** Get a parameter's tooltip (short description) -- no recursive search within
 * children*/
std::string Component::getShortDescription() const {
  auto name = this->getName();
  return this->getParamShortDescription(name, false);
}
/**Set components description. Works for parameterized components only
 * @param descr ::  String which describes the component.
 */
void Component::setDescription(const std::string &descr) {
  if (m_map) {
    writableComponentInfo("setDescription").setDescription(index(), descr);
  } else
    throw Kernel::Exception::NotImplementedError("Component::setDescription "
                                                 "not implemented for "
                                                 "non-Parametrized Component)");
}

size_t Component::registerContents(class ComponentVisitor &componentVisitor) const {
  return componentVisitor.registerGenericComponent(*this);
}

/**
 * Get fitting parameter from a look up table or a formula
 * @param pname :: The name of the parameter
 * @param xvalue :: xvalue to interpolate lookup table of parameter map
 * components
 * @returns A list of values
 */
double Component::getFittingParameter(const std::string &pname, double xvalue) const {
  if (m_map) {
    return m_beamline.componentInfo->getFittingParameter(index(), pname, xvalue);
  }
  throw std::runtime_error("Parameter map is not available in component=" + this->getName());
}

} // namespace Mantid::Geometry
