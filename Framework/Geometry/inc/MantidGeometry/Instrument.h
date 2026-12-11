// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2007 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"
#include "MantidGeometry/IDetector.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/GridDetector.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument_fwd.h"

#include "MantidTypes/Core/DateAndTime.h"

#include <map>
#include <queue>
#include <stdexcept>
#include <string>
#include <vector>

namespace Mantid {
/// Typedef of a map from detector ID to detector shared pointer.
using detid2det_map = std::map<detid_t, Geometry::IDetector_const_sptr>;

namespace Geometry {
class ComponentInfo;
class DetectorInfo;
class XMLInstrumentParameter;
class Parameter;
struct BeamlineRef;
class ParameterMap;
class ReferenceFrame;
class InstrumentMetadata;
/// Logfile parameters by (component index, cache key), as ParameterInfo holds them
using InstrumentParameterCache =
    std::map<std::pair<size_t, std::string>, std::shared_ptr<const XMLInstrumentParameter>>;

/**
Base Instrument Class.

@author Nick Draper, ISIS, RAL
@date 26/09/2007
@author Anders Markvardsen, ISIS, RAL
@date 1/4/2008
*/
class MANTID_GEOMETRY_DLL Instrument : public CompAssembly {
public:
  /// String description of the type of component
  std::string type() const override { return "Instrument"; }

  /// A view of the whole beamline, rooted at its root component
  explicit Instrument(std::shared_ptr<BeamlineRef> beamline);

  Instrument *clone() const override;

  bool hasSource() const;
  bool hasSample() const;
  IComponent_const_sptr getSource() const;
  IComponent_const_sptr getSample() const;
  Kernel::V3D getBeamDirection() const;

  IDetector_const_sptr getDetector(const detid_t &detector_id) const;
  bool isMonitor(const detid_t &detector_id) const;
  bool isMonitor(const std::set<detid_t> &detector_ids) const;

  /// Returns a list of Detectors for the given detectors ids
  std::vector<IDetector_const_sptr> getDetectors(const std::vector<detid_t> &det_ids) const;
  /// Returns a list of Detectors for the given detectors ids
  std::vector<IDetector_const_sptr> getDetectors(const std::set<detid_t> &det_ids) const;

  /// return map of detector ID : detector sptr
  void getDetectors(detid2det_map &out_map) const;

  /// return a vector with a list of the detector IDs
  std::vector<detid_t> getDetectorIDs(bool skipMonitors = false) const;
  /// Returns a list containing the detector ids of monitors
  std::vector<detid_t> getMonitorIDs() const;

  /// Return the number of detectors in the instrument
  std::size_t getNumberDetectors(bool skipMonitors = false) const;

  /// Get the minimum and maximum (inclusive) detector IDs
  void getMinMaxDetectorIDs(detid_t &min, detid_t &max) const;

  void getDetectorsInBank(std::vector<IDetector_const_sptr> &dets, const IComponent &comp) const;
  void getDetectorsInBank(std::vector<IDetector_const_sptr> &dets, const std::string &bankName) const;
  std::set<detid_t> getDetectorIDsInBank(const std::string &bankName) const;

  /// Get the bounding box for this component and store it in the given argument
  void getBoundingBox(BoundingBox &assemblyBox) const override;

  /// Get pointers to plottable components
  std::shared_ptr<const std::vector<IObjComponent_const_sptr>> getPlottable() const;

  /// Returns pointers to all components encountered with the given name
  std::vector<std::shared_ptr<const IComponent>> getAllComponentsWithName(const std::string &cname) const;

  /// Units of the logfile parameters, by the name of the log
  const std::map<std::string, std::string> &getLogfileUnit() const;

  /// Retrieves from which side the instrument to be viewed from when the instrument viewer first starts
  const std::string &getDefaultView() const;
  /// Retrieves from which side the instrument to be viewed from when the instrument viewer first starts
  const std::string &getDefaultAxis() const;

  // Allow access by index
  using CompAssembly::getChild;

  /// The instrument this workspace instrument was cloned from
  std::shared_ptr<const Instrument> baseInstrument() const;

  /// @return the date from which the instrument definition begins to be valid.
  Types::Core::DateAndTime getValidFromDate() const;
  /// @return the date at which the instrument definition is no longer valid.
  Types::Core::DateAndTime getValidToDate() const;

  /// Get information about the physical instrument, if one is distinct from this, the neutronic one
  std::shared_ptr<const Instrument> getPhysicalInstrument() const;

  void getInstrumentParameters(double &l1, Kernel::V3D &beamline, double &beamline_norm, Kernel::V3D &samplePos) const;

  void saveNexus(Nexus::File *file, const std::string &group) const;

  /// @return Filename of the definition file
  const std::string &getFilename() const;
  /// @return XML text of the definition file
  const std::string &getXmlText() const;

  [[deprecated("Instrument::getReferenceFrame is deprecated in Mantid 7.1."
               "Either use ExperimentInfo::getReferenceFrame or ComponentInfo::referenceFrame.")]]
  std::shared_ptr<const ReferenceFrame> getReferenceFrame() const;

  /// To determine whether the instrument contains elements of some type
  enum ContainsState { Full, Partial, None };

  /// Check whether instrument contains rectangular detectors.
  ContainsState containsRectDetectors() const;

  /// Return a vector of all rectangular detectors in the instrument
  std::vector<RectangularDetector_const_sptr> findRectDetectors() const {
    return findDetectorsOfType<RectangularDetector>();
  }
  /// Return a vector of all grid detectors in the instrument
  std::vector<GridDetector_const_sptr> findGridDetectors() const { return findDetectorsOfType<GridDetector>(); }

  bool isMonitorViaIndex(const size_t index) const;
  size_t detectorIndex(const detid_t detID) const;
  /// The parameters with those now held in ComponentInfo and DetectorInfo given as parameters too
  std::vector<std::pair<size_t, std::shared_ptr<Parameter>>> legacyParameters() const;
  bool isEmptyInstrument() const;

  /// The ComponentInfo and DetectorInfo for the parameter map of a workspace with this instrument
  std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>>
  makeBeamline(ParameterMap &pmap, const ParameterMap *source = nullptr) const;
  /// A copy of the given ComponentInfo and DetectorInfo, cloned from this beamline, for the parameter map of a
  /// workspace with this instrument
  std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>>
  makeWrappers(ParameterMap &pmap, const ComponentInfo &componentInfo, const DetectorInfo &detectorInfo) const;
  /// A copy of this beamline with a parameter store of its own
  std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>> makeBaseBeamline() const;
  /// The ComponentInfo and DetectorInfo this is a view of
  std::pair<std::shared_ptr<const ComponentInfo>, std::shared_ptr<const DetectorInfo>> cachedBeamline() const;

  /// The instrument viewing a beamline
  static std::unique_ptr<Instrument> fromBeamline(BeamlineRef const &beamline);

  /// Approximate memory used by the beamline, in bytes
  size_t getMemorySize() const;

private:
  /// Save information about a set of detectors to Nexus
  void saveDetectorSetInfoToNexus(Nexus::File *file, const std::vector<detid_t> &detIDs) const;

  /// The metadata of the beamline, or null
  InstrumentMetadata const *metadata() const;

  /// Whether a component may be a bank: not the source, the sample, a monitor, or a slit or chopper
  bool validateComponentProperties(size_t const index) const;

  template <typename T> std::vector<std::shared_ptr<const T>> findDetectorsOfType() const {
    auto const &info = componentInfo();
    std::queue<size_t> queue;
    for (auto const child : info.children(index())) {
      queue.push(child);
    }
    std::vector<std::shared_ptr<const T>> detectors;
    while (!queue.empty()) {
      auto const node = queue.front();
      queue.pop();
      if (!validateComponentProperties(node))
        continue;
      if (auto const detector = std::dynamic_pointer_cast<const T>(makeComponentView(beamline(), node))) {
        detectors.push_back(detector);
      } else {
        for (auto const child : info.children(node)) {
          queue.push(child);
        }
      }
    }
    return detectors;
  }

  void appendPlottable(const CompAssembly &ca, std::vector<IObjComponent_const_sptr> &lst) const;
};

namespace Conversion {

MANTID_GEOMETRY_DLL double tofToDSpacingFactor(const double l1, const double l2, const double twoTheta,
                                               const double offset);

double MANTID_GEOMETRY_DLL tofToDSpacingFactor(const double l1, const double l2, const double twoTheta,
                                               const std::vector<detid_t> &detectors,
                                               const std::map<detid_t, double> &offsets);

MANTID_GEOMETRY_DLL double calculateDIFCCorrection(const double l1, const double l2, const double twoTheta,
                                                   const double offset, const double binWidth);
} // namespace Conversion

} // namespace Geometry
} // Namespace Mantid
