// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/Instrument/Parameter.h"
#include "MantidKernel/CaseInsensitiveMap.h"
#include "MantidKernel/Tolerance.h"

#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace Mantid {
namespace Nexus {
class File;
}
namespace Geometry {

class ComponentInfo;
class DetectorInfo;
class XMLInstrumentParameter;

/** ParameterInfo : the named parameters of an instrument, addressed by component index.
 *
 * It uses the same index keys as ComponentInfo, with which it is shared.
 *
 * Recursive (parent-inheriting) lookups take a ComponentInfo reference and walk
 * ComponentInfo::parent(), because the hierarchy is not stored here.
 */
class MANTID_GEOMETRY_DLL ParameterInfo {
public:
  /** Parameters of a single component, ordered by name.
   *
   * A multimap because two parameters on one component may share a short name: fitting
   * parameters are deduplicated by (name, function), so e.g. IkedaCarpenterPV:Alpha0 and
   * IkedaCarpenterMD:Alpha0 coexist.
   *
   * The comparator is case-insensitive to match the legacy lookup semantics, which compare
   * parameter names with strcasecmp throughout.
   */
  using ComponentParameters =
      std::multimap<std::string, std::shared_ptr<Parameter>, Kernel::CaseInsensitiveStringComparator>;

  /** Parameters whose values are taken from the sample logs when ExperimentInfo::populateInstrumentParameters()
   * runs, as declared in the instrument definition and parameter files. Keyed by (component index, cache key),
   * where the cache key is the parameter name qualified by its fitting function if it has one
   * ("IkedaCarpenterPV:Alpha0"), so that two functions on one component do not collide.
   */
  using LogfileParameters = std::map<std::pair<size_t, std::string>, std::shared_ptr<const XMLInstrumentParameter>>;

  /// A stored parameter together with the index of the component it belongs to.
  using Entry = std::pair<size_t, std::shared_ptr<Parameter>>;

  /** @name Names of the legacy position and rotation parameters, and of the parameter types */
  //@{
  static std::string const &pos();
  static std::string const &posx();
  static std::string const &posy();
  static std::string const &posz();
  static std::string const &rot();
  static std::string const &rotx();
  static std::string const &roty();
  static std::string const &rotz();
  static std::string const &pDouble(); // p prefix to avoid name clash
  static std::string const &pInt();
  static std::string const &pBool();
  static std::string const &pString();
  static std::string const &pV3D();
  static std::string const &pQuat();
  static std::string const &scale();
  //@}

  /// Add a parameter, replacing any existing parameter of the same name on the same component.
  void add(size_t const componentIndex, std::shared_ptr<Parameter> const &parameter);

  /// Add a fitting parameter, deduplicating by (name, function) rather than by name alone so
  /// that two functions on one component may each declare a parameter of the same short name.
  /// Returns true if an existing parameter was replaced, false if new entry.
  bool addFittingParameter(size_t const componentIndex, std::shared_ptr<Parameter> const &parameter,
                           std::string const &fittingFunction);

  /// Insert a parameter without add()'s add-or-replace deduplication.
  /// For copying parameters that have already had the deduplication rules applied: re-running them
  /// here would collapse the same-named fitting parameters that addFittingParameter() deliberately
  /// keeps distinct. Prefer add() elsewhere.
  void insert(size_t const componentIndex, std::shared_ptr<Parameter> const &parameter);

  /// Does a parameter of this name (and optionally this type) exist on this component?
  bool contains(size_t const componentIndex, std::string const &name, std::string const &type = "") const;

  /// The named parameter on this component, or a null shared pointer if there is none.
  std::shared_ptr<Parameter> get(size_t const componentIndex, std::string const &name,
                                 std::string const &type = "") const;

  /// The first parameter of this type on this component, or a null shared pointer.
  std::shared_ptr<Parameter> getByType(size_t const componentIndex, std::string const &type) const;

  /// As get(), but walking up the component hierarchy until a match is found.
  std::shared_ptr<Parameter> getRecursive(ComponentInfo const &componentInfo, size_t const componentIndex,
                                          std::string const &name, std::string const &type = "") const;

  /// As getByType(), but walking up the component hierarchy until a match is found.
  std::shared_ptr<Parameter> getRecursiveByType(ComponentInfo const &componentInfo, size_t const componentIndex,
                                                std::string const &type) const;

  /// Find a fitting parameter by (short name, function) walking up the component hierarchy.
  /// Examines every entry on each level.
  std::shared_ptr<Parameter> getRecursiveFittingParameter(ComponentInfo const &componentInfo,
                                                          size_t const componentIndex, std::string const &name,
                                                          std::string const &fittingFunction) const;

  /// The names of the parameters on this component. Names differing only in case collapse to
  /// one entry, consistent with add()'s case-insensitive deduplication.
  std::set<std::string> names(size_t const componentIndex) const;

  /// All parameters on one component, non-recursive, ordered by name.
  /// Returns a reference to a static empty container when the component has no parameters.
  ComponentParameters const &parameters(size_t const componentIndex) const;

  /// Remove every parameter of this name from every component.
  void clearParametersByName(std::string const &name);

  /// Remove every parameter of this name from one component.
  void clearParametersByName(size_t const componentIndex, std::string const &name);

  /// Remove all parameters. The logfile parameters are kept: they say where values come from rather
  /// than being values themselves, and populateInstrumentParameters() may need them again.
  void clear();

  /// Add a logfile parameter, replacing any existing one with the same cache key on the same component.
  void addLogfileParameter(size_t const componentIndex, std::string const &cacheKey,
                           std::shared_ptr<const XMLInstrumentParameter> const &parameter);

  /// All logfile parameters, in ascending component-index order.
  LogfileParameters const &logfileParameters() const;

  bool empty() const;

  /// The total number of parameters across all components.
  size_t size() const;

  size_t getMemorySize() const;

  /// Every stored parameter with its component index, in component-index order.
  std::vector<Entry> entries() const;

  /// The parameter files that have been loaded into this store, in the order they were loaded.
  std::vector<std::string> const &parameterFilenames() const { return m_parameterFilenames; }
  /// Record that a parameter file has been loaded into this store.
  void addParameterFilename(std::string const &filename) { m_parameterFilenames.emplace_back(filename); }

  /** @name The string form saved in NeXus files
   * The format is |detID:id-value;param-type;param-name;param-value;visible:bool| for a detector or
   * |comp-full-name;param-type;param-name;param-value;visible:bool| for other components. */
  //@{
  /// The given parameters in string form
  static std::string asString(std::vector<Entry> const &entries, ComponentInfo const &componentInfo,
                              DetectorInfo const &detectorInfo);
  /// One parameter in string form, including its terminating '|'
  static std::string asStringEntry(std::string const &component, Parameter const &parameter);
  /// Save the string form to an open NeXus file
  static void saveNexus(Nexus::File *file, std::string const &group, std::string const &contents);
  //@}

  /** Describe how the parameters of two beamlines differ, matching components by full name.
   * @param lhs :: The first beamline
   * @param rhs :: The second beamline
   * @param firstDiffOnly :: Stop at the first difference
   * @param relative :: Compare double values with a relative rather than absolute tolerance
   * @param doubleTolerance :: The tolerance for double values
   * @returns A description of the differences, empty if there are none
   */
  static std::string diff(ComponentInfo const &lhs, ComponentInfo const &rhs, bool const firstDiffOnly = false,
                          bool const relative = false, double const doubleTolerance = Kernel::Tolerance);

  /// Iteration over (component index, parameters) pairs, in ascending component-index order.
  /// The ordering is relied upon to make serialization deterministic.
  auto begin() const { return m_store.begin(); }
  auto end() const { return m_store.end(); }

private:
  std::map<size_t, ComponentParameters> m_store;
  LogfileParameters m_logfileParameters;
  std::vector<std::string> m_parameterFilenames;
};

} // namespace Geometry
} // namespace Mantid
