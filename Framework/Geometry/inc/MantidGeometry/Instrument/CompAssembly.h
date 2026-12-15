// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2007 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once
#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/ICompAssembly.h"
#include "MantidGeometry/Instrument/Component.h"
#include <string>
#include <vector>

#ifdef _WIN32
#pragma warning(disable : 4250)
#endif

namespace Mantid {
namespace Geometry {

/** @class CompAssembly
    @brief Class for Assembly of geometric components.
    @version A
    @author Laurent C Chapon, ISIS RAL
    @date 01/11/2007

    CompAssembly allows Components to be positioned
    in a hierarchical structure in the form of a tree.
    CompAssembly inherits from component.
*/
class MANTID_GEOMETRY_DLL CompAssembly : public ICompAssembly, public Component {
public:
  /// String description of the type of component
  std::string type() const override { return "CompAssembly"; }

  /// A view of the assembly at the given index of the beamline
  CompAssembly(std::shared_ptr<BeamlineRef> beamline, std::size_t index);

  //! Make a clone of the present component
  IComponent *clone() const override;
  //! Return the number of elements in the assembly
  int nelements() const override;
  //! Get a view of the ith component within the assembly
  std::shared_ptr<IComponent> getChild(const int i) const override;
  //! Get a view of the ith component in the assembly
  std::shared_ptr<IComponent> operator[](int i) const override;
  /// Returns a view of the first component of assembly encountered with the
  /// given name
  std::shared_ptr<const IComponent> getComponentByName(const std::string &cname, int nlevels = 0) const override;
  /// Get the bounding box for this component and store it in the given argument
  void getBoundingBox(BoundingBox &assemblyBox) const override;

  //! Print information about all children
  void printChildren(std::ostream &) const override;
  void printTree(std::ostream &) const override;

  /** Test the intersection of the ray with the children of the component
   * assembly, for InstrumentRayTracer  */
  void testIntersectionWithChildren(Track &testRay, std::deque<IComponent_const_sptr> &searchQueue) const override;

  //! Returns a vector of all children contained.
  void getChildren(std::vector<IComponent_const_sptr> &outVector, bool recursive) const override;
};

MANTID_GEOMETRY_DLL std::ostream &operator<<(std::ostream &, const CompAssembly &);

} // Namespace Geometry
} // Namespace Mantid
