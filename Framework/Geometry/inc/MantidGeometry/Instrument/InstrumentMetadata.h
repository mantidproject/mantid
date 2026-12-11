// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"
#include "MantidTypes/Core/DateAndTime.h"
#include <map>
#include <memory>
#include <string>
#include <utility>

namespace Mantid {
namespace Geometry {
class ComponentInfo;
class DetectorInfo;

/** InstrumentMetadata : metadata related to the entire instrument
 * - valid-from/to dates
 * - source IDF filename
 * - raw IDF XML text
 * - default instrument-view type/axis
 * - physical/neutronic instrument split for indirect-geometry instruments
 * Created at instrument load, and can be filled in as the instrument is read.
 */
class MANTID_GEOMETRY_DLL InstrumentMetadata {
public:
  InstrumentMetadata(const Types::Core::DateAndTime &validFromDate, const Types::Core::DateAndTime &validToDate,
                     const std::string &filename, const std::string &xmlText, const std::string &defaultView,
                     const std::string &defaultAxis,
                     const std::shared_ptr<const ComponentInfo> &physicalComponentInfo = nullptr,
                     const std::shared_ptr<const DetectorInfo> &physicalDetectorInfo = nullptr);

  const Types::Core::DateAndTime &validFromDate() const;
  const Types::Core::DateAndTime &validToDate() const;
  const std::string &filename() const;
  const std::string &xmlText() const;
  const std::string &defaultView() const;
  const std::string &defaultAxis() const;
  /// INDIRECT GEOMETRY INSTRUMENTS ONLY : true if a physical instrument was specified,
  /// distinct from the neutronic one held by the workspace.
  bool hasPhysicalInstrument() const;
  /// INDIRECT GEOMETRY INSTRUMENTS ONLY : the ComponentInfo of the physical instrument.
  /// Throws if there is no physical instrument.
  const ComponentInfo &physicalComponentInfo() const;
  /// INDIRECT GEOMETRY INSTRUMENTS ONLY : the DetectorInfo of the physical instrument.
  /// Throws if there is no physical instrument.
  const DetectorInfo &physicalDetectorInfo() const;
  /// INDIRECT GEOMETRY INSTRUMENTS ONLY : the physical instrument's ComponentInfo, or null
  const std::shared_ptr<const ComponentInfo> &sharedPhysicalComponentInfo() const { return m_physicalComponentInfo; }
  /// INDIRECT GEOMETRY INSTRUMENTS ONLY : the physical instrument's DetectorInfo, or null
  const std::shared_ptr<const DetectorInfo> &sharedPhysicalDetectorInfo() const { return m_physicalDetectorInfo; }
  /// Units in which logfile parameters are given, by quantity, e.g. "angle" -> "radian"
  const std::map<std::string, std::string> &logfileUnits() const { return m_logfileUnits; }

  void setFileName(const std::string &filename);
  void setXmlText(const std::string &xmlText);
  void setDefaultView(const std::string &defaultView);
  void setDefaultViewAxis(const std::string &defaultAxis);
  void setValidFromDate(const Types::Core::DateAndTime &validFromDate);
  void setValidToDate(const Types::Core::DateAndTime &validToDate);
  /// INDIRECT GEOMETRY INSTRUMENTS ONLY : the physical instrument, distinct from the neutronic one
  void setPhysicalInstrument(std::shared_ptr<const ComponentInfo> componentInfo,
                             std::shared_ptr<const DetectorInfo> detectorInfo);
  void setLogfileUnits(std::map<std::string, std::string> units) { m_logfileUnits = std::move(units); }

private:
  Types::Core::DateAndTime m_validFromDate;
  Types::Core::DateAndTime m_validToDate;
  std::string m_filename;
  std::string m_xmlText;
  std::string m_defaultView;
  std::string m_defaultAxis;
  // The ComponentInfo is cross-linked to the DetectorInfo, so the two are always held together
  std::shared_ptr<const ComponentInfo> m_physicalComponentInfo;
  std::shared_ptr<const DetectorInfo> m_physicalDetectorInfo;
  std::map<std::string, std::string> m_logfileUnits;
};

} // namespace Geometry
} // namespace Mantid
