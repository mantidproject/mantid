// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/IComponent.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Objects/BoundingBox.h"
#include "MantidKernel/EmptyValues.h"
#include "MantidKernel/Exception.h"

#include <Poco/SAX/AttributesImpl.h>
#include <Poco/XML/XMLWriter.h>

#include <stdexcept>
#include <utility>

namespace Mantid::Geometry {

using Kernel::Quat;
using Kernel::V2D;
using Kernel::V3D;

Component::Component(std::shared_ptr<BeamlineRef> beamline, std::size_t index)
    : m_index(index), m_beamline(std::move(beamline)) {
  if (!m_beamline || !m_beamline->componentInfo) {
    throw std::invalid_argument("Component: a view needs a beamline");
  }
  if (m_index >= m_beamline->componentInfo->size()) {
    throw std::out_of_range("Component: index is not a component of the beamline");
  }
}

ComponentInfo const &Component::componentInfo() const { return *m_beamline->componentInfo; }

DetectorInfo const &Component::detectorInfo() const { return *m_beamline->detectorInfo; }

ComponentInfo &Component::mutableComponentInfo() const { return m_beamline->mutableComponentInfo(); }

std::shared_ptr<BeamlineRef> const &Component::beamline() const { return m_beamline; }

bool Component::isParametrized() const { return m_beamline->writable; }

IComponent *Component::clone() const { return new Component(m_beamline, m_index); }

size_t Component::index() const { return m_index; }

ComponentID Component::getComponentID() const {
  throw Kernel::Exception::NotImplementedError("There is no component ID for view-type Components");
}

void Component::setParent(IComponent *) {
  throw Kernel::Exception::NotImplementedError("Component::setParent: the structure of a beamline is fixed");
}

IComponent const *Component::getBaseComponent() const {
  throw Kernel::Exception::NotImplementedError("There is no component ID for view-type Components");
}
IComponent const *Component::getBareParent() const {
  throw Kernel::Exception::NotImplementedError("There is no component ID for view-type Components");
}
std::size_t Component::registerContents(ComponentVisitor &) const {
  throw Kernel::Exception::NotImplementedError("There is no component ID for view-type Components");
}

std::shared_ptr<const IComponent> Component::getParent() const {
  auto const &info = componentInfo();
  if (!info.hasParent(m_index)) {
    return nullptr;
  }
  return std::make_shared<Component>(m_beamline, info.parent(m_index));
}

/** Return true if one of the parents of this component is named something
 * @param expectedName :: case-sensitive name to look for.
 * @param maxDepth :: levels of recursion to look into, -1 for no limit (default)
 * @return true if a parent matches, false otherwise
 */
bool Component::isParentNamed(const std::string &expectedName, int maxDepth) const {
  auto const &info = componentInfo();
  auto ancestor = m_index;
  for (int depth = 0; info.hasParent(ancestor) && (depth < maxDepth || maxDepth < 0); ++depth) {
    ancestor = info.parent(ancestor);
    if (info.name(ancestor) == expectedName) {
      return true;
    }
  }
  return false;
}

std::vector<std::shared_ptr<const IComponent>> Component::getAncestors() const {
  std::vector<std::shared_ptr<const IComponent>> ancestors;
  auto const &info = componentInfo();
  auto ancestor = m_index;
  while (info.hasParent(ancestor)) {
    ancestor = info.parent(ancestor);
    ancestors.emplace_back(std::make_shared<Component>(m_beamline, ancestor));
  }
  return ancestors;
}

void Component::setName(const std::string &) {
  throw Kernel::Exception::NotImplementedError("Component::setName: names are fixed by the beamline");
}

std::string Component::getName() const { return componentInfo().name(m_index); }

std::string Component::getFullName() const { return componentInfo().fullName(m_index); }

/// Set the absolute position from one relative to the parent
void Component::setViewPosition(V3D const &relativePosition) {
  auto &info = mutableComponentInfo();
  auto position = relativePosition;
  if (info.hasParent(m_index)) {
    auto const parent = info.parent(m_index);
    info.rotation(parent).rotate(position);
    position += info.position(parent);
  }
  info.setPosition(m_index, position);
}

/// Set the absolute rotation from one relative to the parent
void Component::setViewRotation(Quat const &relativeRotation) {
  auto &info = mutableComponentInfo();
  auto const rotation =
      info.hasParent(m_index) ? info.rotation(info.parent(m_index)) * relativeRotation : relativeRotation;
  info.setRotation(m_index, rotation);
}

void Component::setPos(double x, double y, double z) { setViewPosition(V3D(x, y, z)); }

void Component::setPos(const V3D &v) { setViewPosition(v); }

void Component::setSideBySideViewPos(const Kernel::V2D &) {
  throw Kernel::Exception::NotImplementedError(
      "Component::setSideBySideViewPos: the side-by-side view position is fixed by the beamline");
}

void Component::setRot(const Quat &q) { setViewRotation(q); }

void Component::translate(const double x, const double y, const double z) { translate(V3D(x, y, z)); }

void Component::translate(const V3D &v) { setViewPosition(getRelativePos() + v); }

void Component::rotate(const Quat &r) { setViewRotation(getRelativeRot() * r); }

void Component::rotate(double, const V3D &) {
  throw Kernel::Exception::NotImplementedError("Rotate(double angle, const V3D& axis) has not been implemented");
}

V3D Component::getScaleFactor() const { return componentInfo().scaleFactor(m_index); }

V3D Component::getRelativePos() const { return componentInfo().relativePosition(m_index); }

V3D Component::getPos() const { return componentInfo().position(m_index); }

std::optional<V2D> Component::getSideBySideViewPos() const {
  auto const position = componentInfo().sideBySideViewPosition(m_index);
  if (position.X() == EMPTY_DBL()) {
    return std::nullopt;
  }
  return position;
}

Quat Component::getRelativeRot() const { return componentInfo().relativeRotation(m_index); }

Quat Component::getRotation() const { return componentInfo().rotation(m_index); }

double Component::getDistance(const IComponent &comp) const { return getPos().distance(comp.getPos()); }

/// A component has no shape, so its bounding box is empty
void Component::getBoundingBox(BoundingBox &boundingBox) const { boundingBox = BoundingBox(); }

std::set<std::string> Component::getParameterNames(bool recursive) const {
  return componentInfo().getParameterNames(m_index, recursive);
}

bool Component::hasParameter(const std::string &name, bool recursive) const {
  return componentInfo().hasParameter(m_index, name, recursive);
}

std::string Component::getParameterType(const std::string &pname, bool recursive) const {
  return componentInfo().getParameterType(m_index, pname, recursive);
}

std::vector<double> Component::getNumberParameter(const std::string &pname, bool recursive) const {
  return componentInfo().getNumberParameter(m_index, pname, recursive);
}

std::vector<int> Component::getIntParameter(const std::string &pname, bool recursive) const {
  return componentInfo().getIntParameter(m_index, pname, recursive);
}

std::vector<bool> Component::getBoolParameter(const std::string &pname, bool recursive) const {
  return componentInfo().getBoolParameter(m_index, pname, recursive);
}

std::vector<V3D> Component::getPositionParameter(const std::string &pname, bool recursive) const {
  return componentInfo().getPositionParameter(m_index, pname, recursive);
}

std::vector<Quat> Component::getRotationParameter(const std::string &pname, bool recursive) const {
  return componentInfo().getRotationParameter(m_index, pname, recursive);
}

std::vector<std::string> Component::getStringParameter(const std::string &pname, bool recursive) const {
  return componentInfo().getStringParameter(m_index, pname, recursive);
}

std::string Component::getParameterAsString(const std::string &pname, bool recursive) const {
  return componentInfo().getParameterAsString(m_index, pname, recursive);
}

bool Component::getParameterVisible(const std::string &p_name, bool recursive) const {
  return componentInfo().getParameterVisible(m_index, p_name, recursive);
}

std::string Component::getParamDescription(const std::string &pname, bool recursive) const {
  return componentInfo().getParamDescription(m_index, pname, recursive);
}

std::string Component::getDescription() const { return componentInfo().getDescription(m_index); }

std::string Component::getParamShortDescription(const std::string &pname, bool recursive) const {
  return componentInfo().getParamShortDescription(m_index, pname, recursive);
}

std::string Component::getShortDescription() const { return componentInfo().getShortDescription(m_index); }

void Component::setDescription(const std::string &descr) { mutableComponentInfo().setDescription(m_index, descr); }

double Component::getFittingParameter(const std::string &pname, double xvalue) const {
  return componentInfo().getFittingParameter(m_index, pname, xvalue);
}

void Component::printSelf(std::ostream &os) const {
  auto const &info = componentInfo();
  os << "Name : " << getName() << '\n';
  os << "Type: " << this->type() << '\n';
  if (info.hasParent(m_index))
    os << "Parent: " << info.name(info.parent(m_index)) << '\n';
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
  attr.addAttribute("", "pos", "", "", getRelativePos().toString());
  writer.startElement("", "Component", "", attr);
  writer.endElement("", "Component", "");
}

/** Append to an open XML string
 * @param xmlStream :: string to append to. */
void Component::appendXML(std::ostream &xmlStream) const {
  xmlStream << "<pos>";
  getRelativePos().write(xmlStream);
  xmlStream << "</pos>\n";
  xmlStream << "<rot>" << getRelativeRot() << "</rot>\n";
}

} // namespace Mantid::Geometry
