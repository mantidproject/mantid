// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/IObjComponent.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Objects/BoundingBox.h"

#include <algorithm>
#include <deque>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace Mantid::Geometry {

namespace {
/// The index of the first component named `name` at or below `start`, searching breadth first, or invalidIndex.
/// A name with '/' is a path: each part is searched for below the component found for the part before it, and
/// nlevels limits each step.
size_t findByName(ComponentInfo const &info, size_t const start, std::string const &name, int const nlevels) {
  if (auto const cut = name.find('/'); cut != std::string::npos) {
    auto const first = findByName(info, start, name.substr(0, cut), nlevels);
    if (first == ComponentInfo::invalidIndex) {
      return ComponentInfo::invalidIndex;
    }
    return findByName(info, first, name.substr(cut + 1), nlevels);
  }
  if (info.name(start) == name) {
    return start;
  }
  bool const limitSearch = nlevels > 0;
  // Breadth first, by the number of levels below the start. As the legacy search did, the start and its children
  // both count as depth 1.
  std::deque<std::pair<size_t, int>> queue{{start, 0}};
  while (!queue.empty()) {
    auto const [node, level] = queue.front();
    queue.pop_front();
    auto const depth = std::max(level, 1);
    for (auto const child : info.children(node)) {
      if (info.name(child) == name) {
        return child;
      }
      if ((!limitSearch || depth + 1 < nlevels) && !info.children(child).empty()) {
        queue.emplace_back(child, level + 1);
      }
    }
  }
  return ComponentInfo::invalidIndex;
}
} // namespace

CompAssembly::CompAssembly(std::shared_ptr<BeamlineRef> beamline, std::size_t index)
    : ICompAssembly(), Component(std::move(beamline), index) {}

IComponent *CompAssembly::clone() const { return new CompAssembly(beamline(), index()); }

int CompAssembly::nelements() const { return static_cast<int>(componentInfo().children(index()).size()); }

/** Get a view of the ith component in the assembly, i = 0,1,..., N-1
 * @param i :: The index of the component you want
 * @throw std::runtime_error if i is not in range
 */
std::shared_ptr<IComponent> CompAssembly::getChild(const int i) const {
  auto const &children = componentInfo().children(index());
  if (i < 0 || i >= static_cast<int>(children.size())) {
    throw std::runtime_error("CompAssembly::getChild() range not valid");
  }
  return makeComponentView(beamline(), children[i]);
}

std::shared_ptr<IComponent> CompAssembly::operator[](int i) const { return this->getChild(i); }

/** Return a vector of all contained children components
 * @param outVector :: vector of IComponent sptr.
 * @param recursive :: if a child is an assembly, returns its children recursively
 */
void CompAssembly::getChildren(std::vector<IComponent_const_sptr> &outVector, bool recursive) const {
  for (int i = 0; i < this->nelements(); i++) {
    std::shared_ptr<IComponent> comp = this->getChild(i);
    outVector.emplace_back(comp);
    if (recursive) {
      if (auto const assembly = std::dynamic_pointer_cast<ICompAssembly>(comp)) {
        assembly->getChildren(outVector, recursive);
      }
    }
  }
}

/**
 * Find a component by name.
 * @param cname :: The name of the component. If there are multiple matches, the first one found is returned.
 * If the name contains '/', it will search for the component whose name occurs before the '/' then within that
 * component's assembly, search the component whose name occurs after the '/' and so on with any subsequent '/'.
 * @param nlevels :: Optional argument to limit number of levels searched. If cname has a '/', then nlevels will
 * apply to each step delimited by the '/'s, rather than the whole search.
 * @returns A view of the component, or null if none is found
 */
std::shared_ptr<const IComponent> CompAssembly::getComponentByName(const std::string &cname, int nlevels) const {
  auto const found = findByName(componentInfo(), index(), cname, nlevels);
  if (found == ComponentInfo::invalidIndex) {
    return nullptr;
  }
  return makeComponentView(beamline(), found);
}

void CompAssembly::getBoundingBox(BoundingBox &assemblyBox) const {
  assemblyBox = componentInfo().boundingBox(index(), &assemblyBox);
}

/** Test the intersection of the ray with the children of the component assembly, for InstrumentRayTracer.
 * @param testRay :: Track under test. The results are stored here.
 * @param searchQueue :: If a child is a sub-assembly then it is appended for later searching
 */
void CompAssembly::testIntersectionWithChildren(Track &testRay, std::deque<IComponent_const_sptr> &searchQueue) const {
  int nchildren = this->nelements();
  for (int i = 0; i < nchildren; ++i) {
    std::shared_ptr<Geometry::IComponent> comp = this->getChild(i);
    if (std::dynamic_pointer_cast<ICompAssembly>(comp)) {
      searchQueue.emplace_back(comp);
    } else if (auto const *physicalObject = dynamic_cast<IObjComponent *>(comp.get())) {
      physicalObject->interceptSurface(testRay);
    }
  }
}

/** Print information about elements in the assembly to a stream
 * @param os :: output stream
 */
void CompAssembly::printChildren(std::ostream &os) const {
  for (int i = 0; i < nelements(); i++) {
    std::shared_ptr<IComponent> it = (*this)[i];
    os << "Component " << i << " : **********\n";
    it->printSelf(os);
  }
}

/** Print information about elements in the assembly to a stream, recursively
 * @param os :: output stream
 */
void CompAssembly::printTree(std::ostream &os) const {
  for (int i = 0; i < nelements(); i++) {
    std::shared_ptr<IComponent> it = (*this)[i];
    const auto *test = dynamic_cast<CompAssembly *>(it.get());
    os << "Element " << i << " from " << nelements() << " in the assembly : ";
    if (test) {
      os << test->getName() << '\n';
      os << "Children :******** \n";
      test->printTree(os);
    } else
      os << it->getName() << '\n';
  }
}

/** Print information about elements in the assembly to a stream
 * @param os :: output stream
 * @param ass :: component assembly
 * @return stream representation of component assembly
 */
std::ostream &operator<<(std::ostream &os, const CompAssembly &ass) {
  ass.printSelf(os);
  os << "************************\n";
  os << "Number of children :" << ass.nelements() << '\n';
  ass.printChildren(os);
  return os;
}

} // namespace Mantid::Geometry
