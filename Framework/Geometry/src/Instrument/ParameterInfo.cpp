// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/ParameterInfo.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/FitParameter.h"
#include "MantidKernel/DateAndTime.h"
#include "MantidNexus/NexusFile.h"

#include <cmath>
#include <numeric>
#include <ranges>
#include <sstream>
#include <unordered_map>

namespace Mantid::Geometry {

namespace {
/// Shared empty result for parameters() on a component that carries none, so callers can take
/// a reference without a null check.
ParameterInfo::ComponentParameters const &emptyParameters() {
  static ParameterInfo::ComponentParameters const empty;
  return empty;
}

/** Type matching for get() and contains().
 *
 * Note the deliberate asymmetry with matchesType() below: get() and contains() compare types
 * case-sensitively with operator==, while getByType() compares them case-insensitively. Both behaviours are preserved
 * rather than unified, since unifying them would change lookup results for existing instrument definition files.
 */
bool matchesNamedType(Parameter const &parameter, std::string const &type) {
  return type.empty() || parameter.type() == type;
}

/// Case-insensitive type matching, as used by getByType(). See matchesNamedType().
/// Expressed through the comparator rather than a direct strcasecmp call so that the Windows
/// (_stricmp) and POSIX (strcasecmp) spellings stay in one place.
bool matchesType(Parameter const &parameter, std::string const &type) {
  Kernel::CaseInsensitiveStringComparator const less;
  return !less(parameter.type(), type) && !less(type, parameter.type());
}

/// Whether two doubles differ by more than errorVal, relative to their mean magnitude, or absolutely when that is
/// smaller than errorVal
bool relErr(double const x1, double const x2, double const errorVal) {
  double const num = std::fabs(x1 - x2);
  double const den = 0.5 * (std::fabs(x1) + std::fabs(x2));
  if (den < errorVal)
    return (num > errorVal);
  return (num / den > errorVal);
}

/// Every parameter of a beamline keyed by its component's full name
std::unordered_multimap<std::string, std::shared_ptr<Parameter>> byFullName(ComponentInfo const &componentInfo) {
  std::unordered_multimap<std::string, std::shared_ptr<Parameter>> result;
  if (auto const &store = componentInfo.sharedParameterInfo()) {
    for (auto const &[index, parameters] : *store) {
      auto const fullName = componentInfo.fullName(index);
      for (auto const &[parameterName, parameter] : parameters) {
        static_cast<void>(parameterName);
        result.emplace(fullName, parameter);
      }
    }
  }
  return result;
}
} // namespace

std::string const &ParameterInfo::pos() {
  static std::string const name = "pos";
  return name;
}
std::string const &ParameterInfo::posx() {
  static std::string const name = "x";
  return name;
}
std::string const &ParameterInfo::posy() {
  static std::string const name = "y";
  return name;
}
std::string const &ParameterInfo::posz() {
  static std::string const name = "z";
  return name;
}
std::string const &ParameterInfo::rot() {
  static std::string const name = "rot";
  return name;
}
std::string const &ParameterInfo::rotx() {
  static std::string const name = "rotx";
  return name;
}
std::string const &ParameterInfo::roty() {
  static std::string const name = "roty";
  return name;
}
std::string const &ParameterInfo::rotz() {
  static std::string const name = "rotz";
  return name;
}
std::string const &ParameterInfo::pDouble() {
  static std::string const name = "double";
  return name;
}
std::string const &ParameterInfo::pInt() {
  static std::string const name = "int";
  return name;
}
std::string const &ParameterInfo::pBool() {
  static std::string const name = "bool";
  return name;
}
std::string const &ParameterInfo::pString() {
  static std::string const name = "string";
  return name;
}
std::string const &ParameterInfo::pV3D() {
  static std::string const name = "V3D";
  return name;
}
std::string const &ParameterInfo::pQuat() {
  static std::string const name = "Quat";
  return name;
}
std::string const &ParameterInfo::scale() {
  static std::string const name = "sca";
  return name;
}

void ParameterInfo::add(size_t const componentIndex, std::shared_ptr<Parameter> const &parameter) {
  if (!parameter) {
    return;
  }
  auto &componentParameters = m_store[componentIndex];
  // Add-or-replace, as parameters have always been added. The name comparison is the
  // multimap's own case-insensitive comparator, so "Alpha" replaces an existing "alpha".
  auto const existing = componentParameters.find(parameter->name());
  if (existing != componentParameters.end()) {
    existing->second = parameter;
  } else {
    componentParameters.emplace(parameter->name(), parameter);
  }
}

bool ParameterInfo::addFittingParameter(size_t const componentIndex, std::shared_ptr<Parameter> const &parameter,
                                        std::string const &fittingFunction) {
  if (!parameter) {
    return false;
  }
  auto &componentParameters = m_store[componentIndex];
  // Deduplicate by (name, function) rather than by name alone, so that two functions on the
  // same component may each declare a parameter of the same short name.
  auto const range = componentParameters.equal_range(parameter->name());
  for (auto it = range.first; it != range.second; ++it) {
    if (it->second->type() != "fitting") {
      continue;
    }
    try {
      if (it->second->value<FitParameter>().getFunction() == fittingFunction) {
        it->second = parameter;
        return true;
      }
    } catch (...) {
      // Tagged "fitting" but the value is not a FitParameter; not a match, keep looking.
    }
  }
  componentParameters.emplace(parameter->name(), parameter);
  return false;
}

void ParameterInfo::insert(size_t const componentIndex, std::shared_ptr<Parameter> const &parameter) {
  if (!parameter) {
    return;
  }
  m_store[componentIndex].emplace(parameter->name(), parameter);
}

bool ParameterInfo::contains(size_t const componentIndex, std::string const &name, std::string const &type) const {
  return static_cast<bool>(get(componentIndex, name, type));
}

std::shared_ptr<Parameter> ParameterInfo::get(size_t const componentIndex, std::string const &name,
                                              std::string const &type) const {
  std::shared_ptr<Parameter> result;
  auto const component = m_store.find(componentIndex);
  if (component != m_store.end()) {
    auto const range = component->second.equal_range(name);
    for (auto it = range.first; it != range.second; ++it) {
      if (matchesNamedType(*it->second, type)) {
        result = it->second;
        break;
      }
    }
  }
  return result;
}

std::shared_ptr<Parameter> ParameterInfo::getByType(size_t const componentIndex, std::string const &type) const {
  std::shared_ptr<Parameter> result;
  auto const component = m_store.find(componentIndex);
  if (component != m_store.end()) {
    for (auto const &[name, parameter] : component->second) {
      static_cast<void>(name);
      if (matchesType(*parameter, type)) {
        result = parameter;
        break;
      }
    }
  }
  return result;
}

std::shared_ptr<Parameter> ParameterInfo::getRecursive(ComponentInfo const &componentInfo, size_t const componentIndex,
                                                       std::string const &name, std::string const &type) const {
  std::shared_ptr<Parameter> result;
  for (size_t index = componentIndex;;) {
    result = get(index, name, type);
    if (result || !componentInfo.hasParent(index)) {
      break;
    }
    index = componentInfo.parent(index);
  }
  return result;
}

std::shared_ptr<Parameter> ParameterInfo::getRecursiveByType(ComponentInfo const &componentInfo,
                                                             size_t const componentIndex,
                                                             std::string const &type) const {
  std::shared_ptr<Parameter> result;
  for (size_t index = componentIndex;;) {
    result = getByType(index, type);
    if (result || !componentInfo.hasParent(index)) {
      break;
    }
    index = componentInfo.parent(index);
  }
  return result;
}

std::shared_ptr<Parameter> ParameterInfo::getRecursiveFittingParameter(ComponentInfo const &componentInfo,
                                                                       size_t const componentIndex,
                                                                       std::string const &name,
                                                                       std::string const &fittingFunction) const {
  std::shared_ptr<Parameter> result;
  for (size_t index = componentIndex;;) {
    auto const component = m_store.find(index);
    if (component != m_store.end()) {
      auto const range = component->second.equal_range(name);
      for (auto it = range.first; it != range.second; ++it) {
        if (it->second->type() != "fitting") {
          continue;
        }
        try {
          if (it->second->value<FitParameter>().getFunction() == fittingFunction) {
            result = it->second;
            break;
          }
        } catch (...) {
          // Tagged "fitting" but the value is not a FitParameter; keep looking.
        }
      }
    }
    if (result || !componentInfo.hasParent(index)) {
      break;
    }
    index = componentInfo.parent(index);
  }
  return result;
}

std::set<std::string> ParameterInfo::names(size_t const componentIndex) const {
  std::set<std::string> result;
  auto const component = m_store.find(componentIndex);
  if (component != m_store.end()) {
    for (auto const &[name, parameter] : component->second) {
      static_cast<void>(parameter);
      result.insert(name);
    }
  }
  return result;
}

ParameterInfo::ComponentParameters const &ParameterInfo::parameters(size_t const componentIndex) const {
  auto const component = m_store.find(componentIndex);
  return component == m_store.end() ? emptyParameters() : component->second;
}

namespace {
/** Erase a component's parameters of exactly this name, returning whether anything was removed.
 *
 * The match is case-SENSITIVE, which is necessary to preserve legacy inconsistency in string comparison.
 * Clearing has always compared parameter names case-sensitively with operator==, while lookups
 * are case-insensitive.
 *
 * The inconsistency is preserved rather than fixed here.
 */
bool eraseExactName(ParameterInfo::ComponentParameters &parameters, std::string const &name) {
  bool erased = false;
  auto const range = parameters.equal_range(name);
  for (auto it = range.first; it != range.second;) {
    if (it->second && it->second->name() == name) {
      it = parameters.erase(it);
      erased = true;
    } else {
      ++it;
    }
  }
  return erased;
}
} // namespace

void ParameterInfo::clearParametersByName(std::string const &name) {
  for (auto component = m_store.begin(); component != m_store.end();) {
    eraseExactName(component->second, name);
    // Drop components that no longer carry anything, so the store stays sparse.
    if (component->second.empty()) {
      component = m_store.erase(component);
    } else {
      ++component;
    }
  }
}

void ParameterInfo::clearParametersByName(size_t const componentIndex, std::string const &name) {
  auto const component = m_store.find(componentIndex);
  if (component != m_store.end()) {
    eraseExactName(component->second, name);
    if (component->second.empty()) {
      m_store.erase(component);
    }
  }
}

void ParameterInfo::clear() { m_store.clear(); }

bool ParameterInfo::empty() const { return m_store.empty(); }

size_t ParameterInfo::size() const {
  return std::accumulate(m_store.cbegin(), m_store.cend(), size_t{0},
                         [](size_t acc, auto const &component) { return acc + component.second.size(); });
}

void ParameterInfo::addLogfileParameter(size_t const componentIndex, std::string const &cacheKey,
                                        std::shared_ptr<const XMLInstrumentParameter> const &parameter) {
  m_logfileParameters.insert_or_assign({componentIndex, cacheKey}, parameter);
}

ParameterInfo::LogfileParameters const &ParameterInfo::logfileParameters() const { return m_logfileParameters; }

size_t ParameterInfo::getMemorySize() const {
  size_t storeMem = 0;
  size_t parameterObjectsMem = 0;
  for (auto const &[componentIndex, componentParameters] : m_store) {
    static_cast<void>(componentIndex);
    // Outer std::map node: key + value + colour bit + 3 pointers.
    storeMem += sizeof(decltype(m_store)::value_type) + 4 * sizeof(void *);
    for (auto const &[name, parameter] : componentParameters) {
      // Inner std::multimap node: same shape.
      storeMem += sizeof(ComponentParameters::value_type) + 4 * sizeof(void *) + name.capacity();
      if (parameter) {
        parameterObjectsMem += sizeof(Parameter) + parameter->m_name.capacity() + parameter->m_type.capacity() +
                               parameter->m_str_value.capacity() + parameter->m_description.capacity();
      }
    }
  }
  // The XMLInstrumentParameter objects are shared with the instrument that declared them, so only
  // the map nodes are counted.
  size_t const logfileMem = m_logfileParameters.size() * (sizeof(LogfileParameters::value_type) + 4 * sizeof(void *));
  size_t const filenamesMem = std::accumulate(
      m_parameterFilenames.cbegin(), m_parameterFilenames.cend(), m_parameterFilenames.size() * sizeof(std::string),
      [](size_t const acc, std::string const &filename) { return acc + filename.capacity(); });
  return sizeof(*this) + storeMem + parameterObjectsMem + logfileMem + filenamesMem;
}

std::vector<ParameterInfo::Entry> ParameterInfo::entries() const {
  std::vector<Entry> result;
  result.reserve(size());
  for (auto const &[index, componentParameters] : m_store) {
    for (auto const &[parameterName, parameter] : componentParameters) {
      static_cast<void>(parameterName);
      result.emplace_back(index, parameter);
    }
  }
  return result;
}

/**
 * The string form of the given parameters.
 * @param entries :: The parameters, by component index
 * @param componentInfo :: The ComponentInfo the component indices refer to
 * @param detectorInfo :: The DetectorInfo that goes with it
 * @returns A string containing the parameters
 */
std::string ParameterInfo::asString(std::vector<Entry> const &entries, ComponentInfo const &componentInfo,
                                    DetectorInfo const &detectorInfo) {
  std::stringstream out;
  for (auto const &[index, parameter] : entries) {
    if (parameter) {
      // Identify the component: a detector by its ID, anything else by its full path name, which is unambiguous
      std::string const component = componentInfo.isDetector(index)
                                        ? "detID:" + std::to_string(detectorInfo.detectorIDs()[index])
                                        : componentInfo.fullName(index);
      out << asStringEntry(component, *parameter);
    }
  }
  return out.str();
}

/**
 * The string form of one parameter.
 * @param component :: The component, as "detID:id-value" for a detector or its full name otherwise
 * @param parameter :: The parameter
 * @returns The entry, including its terminating '|'
 */
std::string ParameterInfo::asStringEntry(std::string const &component, Parameter const &parameter) {
  auto const paramVisible = "visible:" + std::string(parameter.visible() == 1 ? "true" : "false");
  return component + ';' + parameter.type() + ';' + parameter.name() + ';' + parameter.asString() + ';' + paramVisible +
         '|';
}

/** Save the string form of the parameters to an open NeXus file.
 * @param file :: open NeXus file
 * @param group :: name of the group to create
 * @param contents :: the parameters, as given by asString()
 */
void ParameterInfo::saveNexus(Nexus::File *file, std::string const &group, std::string const &contents) {
  file->makeGroup(group, "NXnote", true);
  file->putAttr("version", 1);
  file->writeData("author", "");
  file->writeData("date", Types::Core::DateAndTime::getCurrentTime().toISO8601String());
  file->writeData("description", "A string representation of the parameter "
                                 "map. The format is either: "
                                 "|detID:id-value;param-type;param-name;param-"
                                 "value| for a detector or  "
                                 "|comp-name;param-type;param-name;param-value|"
                                 " for other components.");
  file->writeData("type", "text/plain");
  file->writeData("data", contents);
  file->closeGroup();
}

std::string ParameterInfo::diff(ComponentInfo const &lhs, ComponentInfo const &rhs, bool const firstDiffOnly,
                                bool const relative, double const doubleTolerance) {
  if (&lhs == &rhs || lhs.sharedParameterInfo() == rhs.sharedParameterInfo())
    return std::string();

  auto const lhsSize = lhs.sharedParameterInfo() ? lhs.sharedParameterInfo()->size() : 0;
  auto const rhsSize = rhs.sharedParameterInfo() ? rhs.sharedParameterInfo()->size() : 0;
  if (lhsSize != rhsSize) {
    return std::string("Number of parameters does not match: ") + std::to_string(lhsSize) + " not equal to " +
           std::to_string(rhsSize);
  }

  // Component indices are only meaningful within one beamline, so compare by full name
  auto const thisMap = byFullName(lhs);
  auto const rhsMap = byFullName(rhs);

  std::stringstream strOutput;
  for (auto const &[fullName, param] : thisMap) {
    bool match(false);
    auto const [rhsBegin, rhsEnd] = rhsMap.equal_range(fullName);
    for (auto const &rhsParam : std::ranges::subrange(rhsBegin, rhsEnd) | std::views::values) {
      if (param->name() == rhsParam->name()) {
        if ((param->type() == rhsParam->type()) && (rhsParam->type() == "double")) {
          if (relative) {
            if (!relErr(param->value<double>(), rhsParam->value<double>(), doubleTolerance))
              match = true;
          } else if (std::abs(param->value<double>() - rhsParam->value<double>()) <= doubleTolerance)
            match = true;
        } else if (param->asString() == rhsParam->asString()) {
          match = true;
        }
        if (match)
          break;
      }
    }

    if (!match) {
      // output some information that helps with understanding the mismatch
      strOutput << "Parameter mismatch LHS=RHS for LHS parameter in component with name: " << fullName
                << ". Parameter name is: " << param->name() << " and value: " << param->asString() << '\n';
      bool const componentWithSameNameRHS = rhsBegin != rhsEnd;
      bool parameterWithSameNameRHS = false;
      for (auto const &rhsParam : std::ranges::subrange(rhsBegin, rhsEnd) | std::views::values) {
        if (param->name() == rhsParam->name()) {
          parameterWithSameNameRHS = true;
          strOutput << "RHS param with same name has value: " << rhsParam->asString() << '\n';
        }
      }
      if (!componentWithSameNameRHS) {
        strOutput << "No matching RHS component name\n";
      }
      if (componentWithSameNameRHS && !parameterWithSameNameRHS) {
        strOutput << "Found matching RHS component name but not parameter name\n";
      }
      if (firstDiffOnly)
        return strOutput.str();
    }
  }
  return strOutput.str();
}

} // namespace Mantid::Geometry
