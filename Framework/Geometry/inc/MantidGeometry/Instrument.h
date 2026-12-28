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
#include "MantidGeometry/Instrument/GridDetector.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument_fwd.h"

#include "MantidTypes/Core/DateAndTime.h"

#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_set>
#include <vector>

namespace Mantid {
/// Typedef of a map from detector ID to detector shared pointer.
using detid2det_map = std::map<detid_t, Geometry::IDetector_const_sptr>;

namespace Geometry {
class ComponentInfo;
class DetectorInfo;
class XMLInstrumentParameter;
class Parameter;
class ParameterInfo;
class InstrumentMetadata;
struct BeamlineRef;
class ReferenceFrame;
class InstrumentVisitor;
/// Convenience typedef
using InstrumentParameterCache =
    std::map<std::pair<std::string, const IComponent *>, std::shared_ptr<const XMLInstrumentParameter>>;

/**
Base Instrument Class.

@author Nick Draper, ISIS, RAL
@date 26/09/2007
@author Anders Markvardsen, ISIS, RAL
@date 1/4/2008
*/
class MANTID_GEOMETRY_DLL Instrument : public CompAssembly, public std::enable_shared_from_this<Instrument> {
public:
  /// String description of the type of component
  std::string type() const override { return "Instrument"; }

  Instrument(std::shared_ptr<Instrument const> const &instr, std::shared_ptr<BeamlineRef const> const &beamline);
  Instrument();
  Instrument(const std::string &name);
  Instrument(const Instrument &);
  Instrument(const Instrument &, bool copyCache);

  Instrument *clone() const override;

  bool hasSource() const;
  bool hasSample() const;

  IComponent_const_sptr getSource() const;
  IComponent_const_sptr getSample() const;
  Kernel::V3D getBeamDirection() const;

  IDetector_const_sptr getDetector(const detid_t &detector_id) const;
  const IDetector *getBaseDetector(const detid_t &detector_id) const;
  bool isMonitor(const detid_t &detector_id) const;
  bool isMonitor(const std::set<detid_t> &detector_ids) const;

  /// Returns a list of Detectors for the given detectors ids
  std::vector<IDetector_const_sptr> getDetectors(const std::vector<detid_t> &det_ids) const;

  /// Returns a list of Detectors for the given detectors ids
  std::vector<IDetector_const_sptr> getDetectors(const std::set<detid_t> &det_ids) const;

  /// mark a Component which has already been added to the Instrument (as a child comp.)
  /// to be 'the' samplePos Component. For now it is assumed that we have at most one of these.
  void markAsSamplePos(const IComponent *);

  /// mark a Component which has already been added to the Instrument (as a child comp.)
  /// to be 'the' source Component. For now it is assumed that we have at most one of these.
  void markAsSource(const IComponent *);

  /// mark a Component which has already been added to the Instrument (as a child comp.)
  /// to be a Detector component by adding it to _detectorCache
  void markAsDetector(const IDetector *);
  void markAsDetectorIncomplete(const IDetector *);
  void markAsDetectorFinalize();

  /// mark a Component which has already been added to the Instrument (as a child comp.)
  /// to be a monitor and also add it to _detectorCache for possible later retrieval
  void markAsMonitor(IDetector const *);
  void markAsMonitorIncomplete(IDetector const *);

  /// Remove a detector from the instrument
  void removeDetector(IDetector *);
  /// Efficiently remove multiple detectors
  void removeDetectorIncomplete(IDetector const *);
  void removeDetectorFinalize();

  /// return reference to detector cache
  void getDetectors(detid2det_map &out_map) const;

  /// Returns a list containing the detector ids of all detectors, optionally skipping monitors
  std::vector<detid_t> getDetectorIDs(bool skipMonitors = false) const;
  /// Returns a list containing the detector ids of monitors
  std::vector<detid_t> getMonitorIDs() const;

  std::size_t getNumberDetectors(bool skipMonitors = false) const;

  void getMinMaxDetectorIDs(detid_t &min, detid_t &max) const;

  void getDetectorsInBank(std::vector<IDetector_const_sptr> &dets, const IComponent &comp) const;
  void getDetectorsInBank(std::vector<IDetector_const_sptr> &dets, const std::string &bankName) const;
  std::set<detid_t> getDetectorIDsInBank(const std::string &bankName) const;

  /// Get the bounding box for this component and store it in the given argument
  void getBoundingBox(BoundingBox &assemblyBox) const override;

  /// Get pointers to plottable components
  std::shared_ptr<const std::vector<IObjComponent_const_sptr>> getPlottable() const;

  /// Returns a shared pointer to a component
  std::shared_ptr<const IComponent> getComponentByID(const IComponent *id) const;

  /// Returns pointers to all components encountered with the given name
  std::vector<std::shared_ptr<const IComponent>> getAllComponentsWithName(const std::string &cname) const;

  /// Get information about the parameters described in the instrument
  /// definition file and associated parameter files
  InstrumentParameterCache &getLogfileCache() { return m_logfileCache; }
  const InstrumentParameterCache &getLogfileCache() const { return m_logfileCache; }

  /// Get information about the units used for parameters described in the IDF
  /// and associated parameter files
  std::map<std::string, std::string> &getLogfileUnit() { return m_logfileUnit; }
  const std::map<std::string, std::string> &getLogfileUnit() const { return m_logfileUnit; }

  /// Get the default type of the instrument view. The possible values are:
  /// 3D, CYLINDRICAL_X, CYLINDRICAL_Y, CYLINDRICAL_Z, SPHERICAL_X, SPHERICAL_Y,
  /// SPHERICAL_Z
  const std::string &getDefaultView() const { return m_defaultView; }
  /// Set the default type of the instrument view. The possible values are:
  /// 3D, CYLINDRICAL_X, CYLINDRICAL_Y, CYLINDRICAL_Z, SPHERICAL_X, SPHERICAL_Y,
  /// SPHERICAL_Z
  void setDefaultView(const std::string &type);
  /// Retrieves from which side the instrument to be viewed from when the
  /// instrument viewer first starts, possibilities are "Z+, Z-, X+, ..."
  const std::string &getDefaultAxis() const { return m_defaultViewAxis; }
  /// Retrieves from which side the instrument to be viewed from when the
  /// instrument viewer first starts, possibilities are "Z+, Z-, X+, ..."
  void setDefaultViewAxis(const std::string &axis) { m_defaultViewAxis = axis; }
  // Allow access by index
  using CompAssembly::getChild;

  /// Pointer to the 'real' instrument, for parametrized instruments
  std::shared_ptr<const Instrument> baseInstrument() const;

  /// @return the date from which the instrument definition begins to be valid.
  Types::Core::DateAndTime getValidFromDate() const { return m_ValidFrom; }

  /// @return the date at which the instrument definition is no longer valid.
  Types::Core::DateAndTime getValidToDate() const { return m_ValidTo; }

  /// Set the date from which the instrument definition begins to be valid.
  void setValidFromDate(const Types::Core::DateAndTime &val);

  /// Set the date at which the instrument definition is no longer valid.
  /// @param val :: date
  void setValidToDate(const Types::Core::DateAndTime &val) { m_ValidTo = val; }

  // Methods for use with indirect geometry instruments,
  // where the physical instrument differs from the 'neutronic' one
  std::shared_ptr<const Instrument> getPhysicalInstrument() const;
  void setPhysicalInstrument(std::unique_ptr<Instrument> &&physInst);

  void getInstrumentParameters(double &l1, Kernel::V3D &beamline, double &beamline_norm, Kernel::V3D &samplePos) const;

  void saveNexus(Nexus::File *file, const std::string &group) const;
  void loadNexus(Nexus::File *file, const std::string &group);

  void setFilename(const std::string &filename);
  const std::string &getFilename() const;
  void setXmlText(const std::string &XmlText);
  const std::string &getXmlText() const;

  /// Set reference Frame
  void setReferenceFrame(std::shared_ptr<ReferenceFrame> frame);
  /// Get refernce Frame
  [[deprecated("Instrument::getReferenceFrame is deprecated in Mantid 7.1."
               "Either use ExperimentInfo::getReferenceFrame or ComponentInfo::referenceFrame.")]]
  std::shared_ptr<const ReferenceFrame> getReferenceFrame() const;

  /// To determine whether the instrument contains elements of some type
  enum ContainsState { Full, Partial, None };

  /// Check whether instrument contains rectangular detectors.
  /// @return Full if all detectors are rect., Partial if some, None if none
  ContainsState containsRectDetectors() const;

  std::vector<RectangularDetector_const_sptr> findRectDetectors() const {
    return findDetectorsOfType<RectangularDetector>();
  }
  std::vector<GridDetector_const_sptr> findGridDetectors() const { return findDetectorsOfType<GridDetector>(); }

  bool isMonitorViaIndex(const size_t index) const;
  size_t detectorIndex(const detid_t detID) const;
  /// The parameters in their legacy form, by component index
  std::vector<std::pair<size_t, std::shared_ptr<Parameter>>> legacyParameters() const;

  bool isEmptyInstrument() const;

  void parseTreeAndCacheBeamline();
  std::shared_ptr<BeamlineRef> makeOwnedBeamline() const;
  std::shared_ptr<BeamlineRef> cloneBeamline(BeamlineRef const &source) const;
  std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>> makeBaseBeamline() const;
  static std::unique_ptr<Instrument> fromBeamline(BeamlineRef const &beamline);
  /// Transitional, until every component class is a view: the component of this base instrument's tree at an index
  /// of its beamline
  IComponent const *legacyComponent(size_t index) const;

  /// Get the footprint in memory in bytes.
  size_t getMemorySize() const;

  friend InstrumentVisitor;

private:
  /// Save information about a set of detectors to Nexus
  void saveDetectorSetInfoToNexus(Nexus::File *file, const std::vector<detid_t> &detIDs) const;

  bool validateComponentProperties(IComponent_const_sptr component) const;

  void addInstrumentChildrenToQueue(std::queue<IComponent_const_sptr> &queue) const;
  bool addAssemblyChildrenToQueue(std::queue<IComponent_const_sptr> &queue, IComponent_const_sptr component) const;
  template <typename T> std::vector<std::shared_ptr<const T>> findDetectorsOfType() const {
    std::queue<IComponent_const_sptr> compQueue; // Search queue
    addInstrumentChildrenToQueue(compQueue);

    std::vector<std::shared_ptr<const T>> detectors;

    IComponent_const_sptr comp;

    while (!compQueue.empty()) {
      comp = compQueue.front();
      compQueue.pop();

      if (!validateComponentProperties(comp))
        continue;

      if (auto const detector = std::dynamic_pointer_cast<const T>(comp)) {
        detectors.push_back(detector);
      } else {
        // If component is a ComponentAssembly, we add its children to the queue to check if they're type T
        addAssemblyChildrenToQueue(compQueue, comp);
      }
    }
    return detectors;
  }

  /// Private copy assignment operator
  Instrument &operator=(const Instrument &);

  /// Add a plottable component
  void appendPlottable(const CompAssembly &ca, std::vector<IObjComponent_const_sptr> &lst) const;

  std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>>
  makeWrappers(std::shared_ptr<ParameterInfo> parameterInfo, const ComponentInfo &componentInfo,
               const DetectorInfo &detectorInfo) const;
  std::shared_ptr<BeamlineRef> ownedBeamline(std::unique_ptr<ComponentInfo> componentInfo,
                                             std::unique_ptr<DetectorInfo> detectorInfo,
                                             std::shared_ptr<const InstrumentMetadata> metadata) const;
  std::shared_ptr<const InstrumentMetadata> makeMetadata() const;
  std::pair<std::shared_ptr<const ComponentInfo>, std::shared_ptr<const DetectorInfo>> cachedBeamline() const;
  void resetBeamlineCache();
  static std::unique_ptr<Instrument> treeFromBeamline(ComponentInfo const &componentInfo,
                                                      DetectorInfo const &detectorInfo);

  /// @brief Tuple which holds detector-IDs and pointers to detector components, and monitor flags.
  /// This is the type of the elements in the detector cache vector.
  /// Provides a more convenient interface to the elements of the detector cache vector than a raw tuple.
  /// @extends std::tuple<detid_t, IDetector_const_sptr, bool>
  struct DetectorCacheEntry : public std::tuple<detid_t, IDetector_const_sptr, bool> {
    DetectorCacheEntry(detid_t id, IDetector_const_sptr det, bool isMonitorFlag)
        : std::tuple<detid_t, IDetector_const_sptr, bool>(id, det, isMonitorFlag) {}
    detid_t const &id() const { return std::get<0>(*this); }
    IDetector_const_sptr const &detector() const { return std::get<1>(*this); }
    bool const &isMonitor() const { return std::get<2>(*this); }
    void setIsMonitor(bool flag) { std::get<2>(*this) = flag; }
  };

  /// @brief A vector of DetectorCacheEntry, which holds the detector cache
  /// This is implemented as a vector rather than an ordered map to facilitate
  /// faster (unsorted) insertion some hotpaths requiring access by index.
  /// This vector otherwise should act like an ordered map.
  /// @note this class anticipates future extension by optimizing the lower_bound and find methods
  struct DetectorCache : public std::vector<DetectorCacheEntry> {
    bool m_isFinalized{true};
    bool isFinalized() const { return m_isFinalized; }
    void setIncomplete() { m_isFinalized = false; }
    void setFinalized(bool const flag = true) { m_isFinalized = flag; }
    detid_t minID() const {
      if (isFinalized() && !empty()) {
        return front().id();
      } else {
        throw std::runtime_error("minID() called on non-finalized or empty DetectorCache");
      }
    }
    detid_t maxID() const {
      if (isFinalized() && !empty()) {
        return back().id();
      } else {
        throw std::runtime_error("maxID() called on non-finalized or empty DetectorCache");
      }
    }
    DetectorCache::iterator lower_bound(detid_t id);
    DetectorCache::const_iterator lower_bound(detid_t id) const;
    DetectorCache::iterator find(detid_t id);
    DetectorCache::const_iterator find(detid_t id) const;
    std::unordered_set<IDetector const *> m_toRemove;
  } m_detectorCache;

  bool isFinalized() const {
    if (m_beamline) {
      return m_instr->isFinalized();
    } else {
      return m_detectorCache.isFinalized();
    }
  }

  /// Purpose to hold copy of source component. For now assumed to be just one
  /// component
  const IComponent *m_sourceCache = nullptr;

  /// Purpose to hold copy of samplePos component. For now assumed to be just
  /// one component
  const IComponent *m_sampleCache = nullptr;

  /// To store info about the parameters defined in IDF. Indexed according to
  /// logfile-IDs, which equals logfile filename minus the run number and file
  /// extension
  InstrumentParameterCache m_logfileCache;

  /// Store units used by users to specify angles in IDFs and associated
  /// parameter files.
  /// By default this one is empty meaning that the default of angle=degree etc
  /// are used
  /// see docs/source/concepts/InstrumentDefinitionFile.rst
  /// However if map below contains e.g. <"angle", "radian"> it means
  /// that all "angle"-parameters in the _logfileCache are assumed to have been
  /// specified
  /// by the user in radian (not degrees)
  std::map<std::string, std::string> m_logfileUnit;

  /// Stores the default type of the instrument view: 3D or one of the
  /// "unwrapped"
  std::string m_defaultView;
  /// Stores from which side the instrument will be viewed from, initially in
  /// the instrument viewer, possibilities are "Z+, Z-, X+, ..."
  std::string m_defaultViewAxis;

  /// Pointer to the "real" instrument, for parametrized Instrument
  std::shared_ptr<const Instrument> m_instr;

  /// the date from which the instrument definition begins to be valid.
  Types::Core::DateAndTime m_ValidFrom;
  /// the date at which the instrument definition is no longer valid.
  Types::Core::DateAndTime m_ValidTo;

  /// Path to the original IDF .xml file that was loaded for this instrument
  mutable std::string m_filename;

  /// Contents of the IDF .xml file that was loaded for this instrument
  mutable std::string m_xmlText;

  /// Pointer to the physical instrument, where this differs from the
  /// 'neutronic' one (indirect geometry)
  std::shared_ptr<const Instrument> m_physicalInstrument;

  /// Pointer to the reference frame object.
  std::shared_ptr<ReferenceFrame> m_referenceFrame;

  /// The cached base beamline that every ComponentInfo and DetectorInfo of this instrument is cloned from, so that they
  /// share its structure. Built on first use if parseTreeAndCacheBeamline() was not called. NULL for a parametrized
  /// instrument.
  mutable std::shared_ptr<const DetectorInfo> m_detectorInfo{nullptr};
  mutable std::shared_ptr<const ComponentInfo> m_componentInfo{nullptr};
  mutable std::mutex m_beamlineMutex;
  /// The components of the tree by their index in the cached base beamline, for legacyComponent(). Built on first use.
  mutable std::vector<IComponent const *> m_legacyComponents;

  /// Flag - is this the physical rather than neutronic instrument
  bool m_isPhysicalInstrument{false};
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
