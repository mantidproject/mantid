// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/InstrumentMetadata.h"

#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidKernel/Logger.h"
#include <algorithm>
#include <cctype>
#include <set>
#include <stdexcept>
#include <utility>

namespace Mantid::Geometry {

namespace {
Kernel::Logger g_log("InstrumentMetadata");
}

InstrumentMetadata::InstrumentMetadata(const Types::Core::DateAndTime &validFromDate,
                                       const Types::Core::DateAndTime &validToDate, const std::string &filename,
                                       const std::string &xmlText, const std::string &defaultView,
                                       const std::string &defaultAxis,
                                       const std::shared_ptr<const ComponentInfo> &physicalComponentInfo,
                                       const std::shared_ptr<const DetectorInfo> &physicalDetectorInfo)
    : m_validFromDate(validFromDate), m_validToDate(validToDate), m_filename(filename), m_xmlText(xmlText),
      m_defaultView(defaultView), m_defaultAxis(defaultAxis), m_physicalComponentInfo(physicalComponentInfo),
      m_physicalDetectorInfo(physicalDetectorInfo) {}

const Types::Core::DateAndTime &InstrumentMetadata::validFromDate() const { return m_validFromDate; }

const Types::Core::DateAndTime &InstrumentMetadata::validToDate() const { return m_validToDate; }

const std::string &InstrumentMetadata::filename() const { return m_filename; }

const std::string &InstrumentMetadata::xmlText() const { return m_xmlText; }

const std::string &InstrumentMetadata::defaultView() const { return m_defaultView; }

const std::string &InstrumentMetadata::defaultAxis() const { return m_defaultAxis; }

bool InstrumentMetadata::hasPhysicalInstrument() const { return static_cast<bool>(m_physicalComponentInfo); }

const ComponentInfo &InstrumentMetadata::physicalComponentInfo() const {
  if (!m_physicalComponentInfo) {
    throw std::runtime_error("Cannot return reference to NULL physical ComponentInfo");
  }
  return *m_physicalComponentInfo;
}

const DetectorInfo &InstrumentMetadata::physicalDetectorInfo() const {
  if (!m_physicalDetectorInfo) {
    throw std::runtime_error("Cannot return reference to NULL physical DetectorInfo");
  }
  return *m_physicalDetectorInfo;
}

void InstrumentMetadata::setFileName(const std::string &filename) { m_filename = filename; }

void InstrumentMetadata::setXmlText(const std::string &xmlText) { m_xmlText = xmlText; }

/// Sets the view the instrument viewer starts in, in upper case. A view it does not know is replaced by "3D".
void InstrumentMetadata::setDefaultView(const std::string &defaultView) {
  std::string view(defaultView);
  std::transform(view.begin(), view.end(), view.begin(), ::toupper);
  static std::set<std::string> const views{"3D",          "CYLINDRICAL_X", "CYLINDRICAL_Y", "CYLINDRICAL_Z",
                                           "SPHERICAL_X", "SPHERICAL_Y",   "SPHERICAL_Z"};
  if (views.contains(view)) {
    m_defaultView = view;
  } else {
    m_defaultView = "3D";
    g_log.warning() << defaultView << " is not allowed as an instrument view type. Default to \"3D\"\n";
  }
}

void InstrumentMetadata::setDefaultViewAxis(const std::string &defaultAxis) { m_defaultAxis = defaultAxis; }

void InstrumentMetadata::setValidFromDate(const Types::Core::DateAndTime &validFromDate) {
  m_validFromDate = validFromDate;
}

void InstrumentMetadata::setValidToDate(const Types::Core::DateAndTime &validToDate) { m_validToDate = validToDate; }

void InstrumentMetadata::setPhysicalInstrument(std::shared_ptr<const ComponentInfo> componentInfo,
                                               std::shared_ptr<const DetectorInfo> detectorInfo) {
  m_physicalComponentInfo = std::move(componentInfo);
  m_physicalDetectorInfo = std::move(detectorInfo);
}

} // namespace Mantid::Geometry
