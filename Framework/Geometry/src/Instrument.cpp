// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument.h"
#include "MantidBeamline/ComponentInfo.h"
#include "MantidBeamline/DetectorInfo.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ComponentInfoBankHelpers.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/GridDetectorPixel.h"
#include "MantidGeometry/Instrument/InstrumentMetadata.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Instrument/ParameterFactory.h"
#include "MantidGeometry/Instrument/ParameterInfo.h"
#include "MantidGeometry/Instrument/ParameterMap.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument/ReferenceFrame.h"
#include "MantidGeometry/Instrument/StructuredDetector.h"
#include "MantidKernel/EigenConversionHelpers.h"
#include "MantidKernel/EmptyValues.h"
#include "MantidKernel/Exception.h"
#include "MantidKernel/Logger.h"
#include "MantidKernel/PhysicalConstants.h"
#include "MantidKernel/Unit.h"
#include "MantidKernel/WarningSuppressions.h"
#include "MantidNexus/NexusFile.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <queue>
#include <utility>

using namespace Mantid::Kernel;
using Mantid::Kernel::Exception::InstrumentDefinitionError;
using Mantid::Kernel::Exception::NotFoundError;

namespace Mantid::Geometry {

namespace {
Kernel::Logger g_log("Instrument");

const std::string DEFAULT_VIEW("3D");
const std::string DEFAULT_AXIS("Z+");
const std::string NO_TEXT;
const std::map<std::string, std::string> NO_UNITS;
} // namespace

Instrument::Instrument(std::shared_ptr<BeamlineRef> beamline)
    : CompAssembly(beamline, beamline ? beamline->componentInfo->root() : 0) {}

Instrument *Instrument::clone() const { return new Instrument(beamline()); }

InstrumentMetadata const *Instrument::metadata() const { return beamline()->metadata.get(); }

/// The base instrument a workspace's instrument was cloned from
Instrument_const_sptr Instrument::baseInstrument() const {
  if (!beamline()->base) {
    throw std::runtime_error("Instrument::baseInstrument() called for a non-parametrized instrument.");
  }
  return std::make_shared<const Instrument>(std::const_pointer_cast<BeamlineRef>(beamline()->base));
}

/** INDIRECT GEOMETRY INSTRUMENTS ONLY: Returns the physical instrument, if one has been specified as distinct from
 * the 'neutronic' one. Otherwise (and most commonly) returns a null pointer, meaning that the holding instrument is
 * already the physical instrument.
 */
Instrument_const_sptr Instrument::getPhysicalInstrument() const {
  auto const *meta = metadata();
  if (!meta || !meta->hasPhysicalInstrument()) {
    return nullptr;
  }
  auto physical = std::make_shared<BeamlineRef>();
  physical->componentInfo = meta->sharedPhysicalComponentInfo();
  physical->detectorInfo = meta->sharedPhysicalDetectorInfo();
  // The physical instrument has the validity range and views of this one, but no physical instrument of its own
  auto physicalMetadata = std::make_shared<InstrumentMetadata>(*meta);
  physicalMetadata->setPhysicalInstrument(nullptr, nullptr);
  physical->metadata = std::move(physicalMetadata);
  return std::make_shared<const Instrument>(std::move(physical));
}

void Instrument::getDetectors(detid2det_map &out_map) const {
  out_map.clear();
  auto const &ids = detectorInfo().detectorIDs();
  auto it = out_map.end();
  for (size_t i = 0; i < ids.size(); ++i) {
    it = out_map.emplace_hint(it, ids[i], makeDetectorView(beamline(), i));
  }
}

std::vector<detid_t> Instrument::getDetectorIDs(bool skipMonitors) const {
  auto const &info = detectorInfo();
  auto const &ids = info.detectorIDs();
  std::vector<detid_t> out;
  out.reserve(ids.size());
  for (size_t i = 0; i < ids.size(); ++i) {
    if (!skipMonitors || !info.isMonitor(i)) {
      out.emplace_back(ids[i]);
    }
  }
  return out;
}

std::vector<detid_t> Instrument::getMonitorIDs() const {
  auto const &info = detectorInfo();
  auto const &ids = info.detectorIDs();
  std::vector<detid_t> monitors;
  for (size_t i = 0; i < ids.size(); ++i) {
    if (info.isMonitor(i)) {
      monitors.emplace_back(ids[i]);
    }
  }
  return monitors;
}

std::size_t Instrument::getNumberDetectors(bool skipMonitors) const {
  auto const &info = detectorInfo();
  if (!skipMonitors) {
    return info.size();
  }
  size_t count = 0;
  for (size_t i = 0; i < info.size(); ++i) {
    if (!info.isMonitor(i)) {
      ++count;
    }
  }
  return count;
}

/// Get the minimum and maximum (inclusive) detector IDs
void Instrument::getMinMaxDetectorIDs(detid_t &min, detid_t &max) const {
  auto const &ids = detectorInfo().detectorIDs();
  if (ids.empty())
    throw std::runtime_error("No detectors on this instrument. Can't find min/max ids");
  // Detector indices are sorted by ID
  min = ids.front();
  max = ids.back();
}

/** Fill a vector with all the detectors contained in a named component
 * @param dets :: vector of detectors to fill
 * @param comp :: the component, as found by getComponentByName or another view of this beamline
 */
void Instrument::getDetectorsInBank(std::vector<IDetector_const_sptr> &dets, const IComponent &comp) const {
  if (!dynamic_cast<const ICompAssembly *>(&comp)) {
    return;
  }
  auto const detectorIndices = componentInfo().detectorsInSubtree(comp.index());
  std::transform(detectorIndices.cbegin(), detectorIndices.cend(), std::back_inserter(dets),
                 [this](auto const detectorIndex) { return makeDetectorView(beamline(), detectorIndex); });
}

void Instrument::getDetectorsInBank(std::vector<IDetector_const_sptr> &dets, const std::string &bankName) const {
  std::shared_ptr<const IComponent> comp = this->getComponentByName(bankName);
  if (!comp) {
    throw Kernel::Exception::NotFoundError("Instrument: Could not find component", bankName);
  }
  getDetectorsInBank(dets, *comp);
}

std::set<detid_t> Instrument::getDetectorIDsInBank(const std::string &bankName) const {
  std::set<detid_t> detIDs;
  std::vector<IDetector_const_sptr> detectors;
  getDetectorsInBank(detectors, bankName);
  for (const auto &det : detectors) {
    detIDs.emplace(det->getID());
  }
  return detIDs;
}

bool Instrument::hasSource() const { return componentInfo().hasSource(); }

bool Instrument::hasSample() const { return componentInfo().hasSample(); }

IComponent_const_sptr Instrument::getSource() const {
  if (!hasSource()) {
    g_log.warning("In Instrument::getSource(). No source has been set.");
    return nullptr;
  }
  return makeComponentView(beamline(), componentInfo().source());
}

IComponent_const_sptr Instrument::getSample() const {
  if (!hasSample()) {
    g_log.warning("In Instrument::getSamplePos(). No SamplePos has been set.");
    return nullptr;
  }
  return makeComponentView(beamline(), componentInfo().sample());
}

Kernel::V3D Instrument::getBeamDirection() const { return normalize(getSample()->getPos() - getSource()->getPos()); }

/** Find all components in an Instrument Definition File (IDF) with a given name. If you know a component has a unique
 * name use the more efficient getComponentByName.
 * @param cname :: The name of the component.
 * @returns Views of all components with the given name
 */
std::vector<std::shared_ptr<const IComponent>> Instrument::getAllComponentsWithName(const std::string &cname) const {
  auto const &info = componentInfo();
  std::vector<std::shared_ptr<const IComponent>> retVec;
  if (info.name(index()) == cname) {
    retVec.emplace_back(makeComponentView(beamline(), index()));
  }
  std::deque<size_t> nodeQueue{index()};
  while (!nodeQueue.empty()) {
    auto const node = nodeQueue.front();
    nodeQueue.pop_front();
    for (auto const child : info.children(node)) {
      if (info.name(child) == cname) {
        retVec.emplace_back(makeComponentView(beamline(), child));
      } else {
        nodeQueue.emplace_back(child);
      }
    }
  }
  return retVec;
}

IDetector_const_sptr Instrument::getDetector(const detid_t &detector_id) const {
  size_t index;
  try {
    index = detectorInfo().indexOf(detector_id);
  } catch (std::out_of_range const &) {
    std::stringstream readInt;
    readInt << detector_id;
    throw Kernel::Exception::NotFoundError("Instrument: Detector with ID " + readInt.str() + " not found.", "");
  }
  return makeDetectorView(beamline(), index);
}

bool Instrument::isMonitor(const detid_t &detector_id) const {
  try {
    return detectorInfo().isMonitor(detectorInfo().indexOf(detector_id));
  } catch (std::out_of_range const &) {
    return false;
  }
}

bool Instrument::isMonitor(const std::set<detid_t> &detector_ids) const {
  return std::ranges::any_of(detector_ids, [this](detid_t const id) { return isMonitor(id); });
}

std::vector<IDetector_const_sptr> Instrument::getDetectors(const std::vector<detid_t> &det_ids) const {
  std::vector<IDetector_const_sptr> dets_ptr;
  dets_ptr.reserve(det_ids.size());
  std::transform(det_ids.cbegin(), det_ids.cend(), std::back_inserter(dets_ptr),
                 [this](detid_t const id) { return getDetector(id); });
  return dets_ptr;
}

std::vector<IDetector_const_sptr> Instrument::getDetectors(const std::set<detid_t> &det_ids) const {
  std::vector<IDetector_const_sptr> dets_ptr;
  dets_ptr.reserve(det_ids.size());
  std::transform(det_ids.cbegin(), det_ids.cend(), std::back_inserter(dets_ptr),
                 [this](detid_t const id) { return getDetector(id); });
  return dets_ptr;
}

void Instrument::getBoundingBox(BoundingBox &assemblyBox) const {
  assemblyBox = componentInfo().boundingBox(index(), &assemblyBox);
}

std::shared_ptr<const std::vector<IObjComponent_const_sptr>> Instrument::getPlottable() const {
  auto res = std::make_shared<std::vector<IObjComponent_const_sptr>>();
  res->reserve(detectorInfo().size() + 10);
  appendPlottable(*this, *res);
  return res;
}

void Instrument::appendPlottable(const CompAssembly &ca, std::vector<IObjComponent_const_sptr> &lst) const {
  for (int i = 0; i < ca.nelements(); i++) {
    auto const child = ca[i];
    if (auto const *assembly = dynamic_cast<CompAssembly const *>(child.get())) {
      appendPlottable(*assembly, lst);
    } else if (auto object = std::dynamic_pointer_cast<const IObjComponent>(child)) {
      lst.emplace_back(std::move(object));
    } else {
      g_log.error() << "Unknown comp type\n";
    }
  }
}

void Instrument::getInstrumentParameters(double &l1, Kernel::V3D &beamline, double &beamline_norm,
                                         Kernel::V3D &samplePos) const {
  // Get some positions
  const IComponent_const_sptr sourceObj = this->getSource();
  if (sourceObj == nullptr) {
    throw Exception::InstrumentDefinitionError("Failed to get source component from instrument");
  }
  const Kernel::V3D sourcePos = sourceObj->getPos();
  samplePos = this->getSample()->getPos();
  beamline = samplePos - sourcePos;
  beamline_norm = 2.0 * beamline.norm();

  // Get the distance between the source and the sample (assume in metres)
  IComponent_const_sptr sample = this->getSample();
  try {
    l1 = this->getSource()->getDistance(*sample);
  } catch (Exception::NotFoundError &) {
    throw Exception::InstrumentDefinitionError("Unable to calculate source-sample distance ", this->getName());
  }
}

//--------------------------------------------------------------------------------------------
const std::string &Instrument::getFilename() const { return metadata() ? metadata()->filename() : NO_TEXT; }

const std::string &Instrument::getXmlText() const { return metadata() ? metadata()->xmlText() : NO_TEXT; }

const std::string &Instrument::getDefaultView() const { return metadata() ? metadata()->defaultView() : DEFAULT_VIEW; }

const std::string &Instrument::getDefaultAxis() const { return metadata() ? metadata()->defaultAxis() : DEFAULT_AXIS; }

Types::Core::DateAndTime Instrument::getValidFromDate() const {
  return metadata() ? metadata()->validFromDate() : Types::Core::DateAndTime();
}

Types::Core::DateAndTime Instrument::getValidToDate() const {
  return metadata() ? metadata()->validToDate() : Types::Core::DateAndTime();
}

const std::map<std::string, std::string> &Instrument::getLogfileUnit() const {
  return metadata() ? metadata()->logfileUnits() : NO_UNITS;
}

void Instrument::saveNexus(Nexus::File *file, const std::string &group) const {
  file->makeGroup(group, "NXinstrument", true);
  file->putAttr("version", 1);

  file->writeData("name", getName());

  // XML contents of instrument, as a NX note
  file->makeGroup("instrument_xml", "NXnote", true);
  const std::string &xmlText = getXmlText();
  if (xmlText.empty())
    g_log.warning() << "Saving Instrument with no XML data. If this was "
                       "instrument data you may not be able to load this data "
                       "back into Mantid, for fitted/analysed data this "
                       "warning can be ignored.\n";
  file->writeData("data", xmlText);
  file->writeData("type", "text/xml"); // mimetype
  file->writeData("description", "XML contents of the instrument IDF file.");
  file->closeGroup();

  // Now the parameter map, as a NXnote via its saveNexus method
  if (isParametrized()) {
    // Map with data extracted from DetectorInfo -> legacy compatible files.
    const auto parameters = legacyParameters();
    ParameterMap::saveNexus(file, "instrument_parameter_map",
                            parameters.empty() ? std::string()
                                               : ParameterMap::asString(parameters, componentInfo(), detectorInfo()));
  }

  // Add physical detector data
  auto detectorIDs = getDetectorIDs(true);
  if (!detectorIDs.empty()) {
    // Add detectors group
    file->makeGroup("physical_detectors", "NXdetector", true);
    file->writeData("number_of_detectors", uint64_t(detectorIDs.size()));
    saveDetectorSetInfoToNexus(file, detectorIDs);
    file->closeGroup(); // detectors
  }

  // Add monitor data
  auto monitorIDs = getMonitorIDs();
  if (!monitorIDs.empty()) {
    // Add Monitors group
    file->makeGroup("physical_monitors", "NXmonitor", true);
    file->writeData("number_of_monitors", uint64_t(monitorIDs.size()));
    saveDetectorSetInfoToNexus(file, monitorIDs);
    file->closeGroup(); // monitors
  }

  file->closeGroup();
}

/* A private helper function so save information about a set of detectors to
 * Nexus
 *  @param file :: open Nexus file ready to recieve the info about the set of
 * detectors
 *                 a group must be open that has only one call of this function.
 *  @param detIDs :: the dectector IDs of the detectors belonging to the set
 */
void Instrument::saveDetectorSetInfoToNexus(Nexus::File *file, const std::vector<detid_t> &detIDs) const {

  size_t nDets = detIDs.size();
  if (nDets == 0)
    return;
  auto detectors = getDetectors(detIDs);

  Geometry::IComponent_const_sptr sample = getSample();
  Kernel::V3D sample_pos;
  if (sample)
    sample_pos = sample->getPos();

  std::vector<double> a_angles(nDets);
  std::vector<double> p_angles(nDets);
  std::vector<double> distances(nDets);

  for (size_t i = 0; i < nDets; i++) {
    if (sample) {
      Kernel::V3D pos = detectors[i]->getPos() - sample_pos;
      pos.getSpherical(distances[i], p_angles[i], a_angles[i]);
    } else {
      a_angles[i] = detectors[i]->getPhi() * 180.0 / M_PI;
    }
  }
  file->writeData("detector_number", detIDs);
  file->writeData("azimuthal_angle", a_angles);
  file->openData("azimuthal_angle");
  file->putAttr("units", "degree");
  file->closeData();
  if (sample) {
    file->writeData("polar_angle", p_angles);
    file->openData("polar_angle");
    file->putAttr("units", "degree");
    file->closeData();
    file->writeData("distance", distances);
    file->openData("distance");
    file->putAttr("units", "metre");
    file->closeData();
  }
}

//--------------------------------------------------------------------------------------------
/// The reference frame of the instrument
std::shared_ptr<const ReferenceFrame> Instrument::getReferenceFrame() const { return componentInfo().referenceFrame(); }

/// Check whether instrument contains rectangular detectors.
/// @return Full if all detectors are rect., Partial if some, None if none
Instrument::ContainsState Instrument::containsRectDetectors() const {
  auto const &info = componentInfo();
  std::queue<size_t> compQueue;
  for (auto const child : info.children(index())) {
    compQueue.push(child);
  }
  bool foundRect = false;
  bool foundNonRect = false;
  while (!compQueue.empty() && !(foundRect && foundNonRect)) {
    auto const node = compQueue.front();
    compQueue.pop();
    if (!validateComponentProperties(node))
      continue;
    if (info.componentType(node) == Beamline::ComponentType::Rectangular) {
      foundRect = true;
    } else if (info.isDetector(node) || info.children(node).empty()) {
      // Not an assembly, so a non-rectangular detector
      foundNonRect = true;
    } else {
      for (auto const child : info.children(node)) {
        compQueue.push(child);
      }
    }
  }
  if (foundRect && foundNonRect)
    return Instrument::ContainsState::Partial;
  else if (foundRect)
    return Instrument::ContainsState::Full;
  else
    return Instrument::ContainsState::None;
}

bool Instrument::validateComponentProperties(size_t const index) const {
  auto const &info = componentInfo();
  // Skip source, if has one
  if (info.hasSource() && info.source() == index)
    return false;
  // Skip sample, if has one
  if (info.hasSample() && info.sample() == index)
    return false;
  // Skip monitors
  if (info.isDetector(index) && detectorInfo().isMonitor(index))
    return false;
  // skip choppers, slits and supermirrors - HACK!
  const auto &name = info.name(index);
  if (name == "chopper-position" || name.starts_with("slit") || name == "supermirror") {
    return false;
  }
  return true;
}

bool Instrument::isMonitorViaIndex(const size_t index) const {
  if (index >= detectorInfo().size())
    throw std::out_of_range("Instrument::isMonitorViaIndex: index out of range");
  return detectorInfo().isMonitor(index);
}

bool Instrument::isEmptyInstrument() const { return this->nelements() == 0; }

/// Returns the index for a detector ID. Used for accessing DetectorInfo.
size_t Instrument::detectorIndex(const detid_t detID) const { return detectorInfo().indexOf(detID); }

/// Returns the parameters in their legacy form, in which the information now stored in DetectorInfo
/// and ComponentInfo (masking, positions, rotations, scale factors) is given as parameters too.
std::vector<ParameterMap::Entry> Instrument::legacyParameters() const {
  auto const &parameters = componentInfo().sharedParameterInfo();
  // Start from a copy of the instrument's parameters. add() replaces a parameter of the same name.
  ParameterInfo legacy = parameters ? ParameterInfo(*parameters) : ParameterInfo();
  if (!beamline()->base) {
    // A base beamline holds nothing that a parameter would have to say
    std::vector<ParameterMap::Entry> result;
    for (auto const &[index, componentParameters] : legacy) {
      for (auto const &[parameterName, parameter] : componentParameters) {
        static_cast<void>(parameterName);
        result.emplace_back(index, parameter);
      }
    }
    return result;
  }
  auto const makeParameter = [](const std::string &type, const std::string &name, auto const &value) {
    auto parameter = ParameterFactory::create(type, name);
    parameter->set(value);
    return parameter;
  };

  // Tolerance 1e-9 m with rotation center at a distance of L = 1000 m as in
  // Beamline::DetectorInfo::isEquivalent.
  constexpr double d_max = 1e-9;
  constexpr double L = 1000.0;
  constexpr double safety_factor = 2.0;
  const double imag_norm_max = sin(d_max / (2.0 * L * safety_factor));

  auto transformation = Eigen::Affine3d::Identity();
  int64_t oldParentIndex = -1;

  const auto &componentInfo = this->componentInfo();
  const auto &detectorInfo = this->detectorInfo();
  auto const &baseComponentInfo = beamline()->base->componentInfo;
  for (size_t i = 0; i < componentInfo.size(); ++i) {

    const int64_t parentIndex = componentInfo.parent(i);
    const bool makeTransform = parentIndex != oldParentIndex;
    bool isDetFixedInBank = false;

    if (makeTransform) {
      oldParentIndex = parentIndex;
      const auto parentPos = toVector3d(componentInfo.position(parentIndex));
      const auto invParentRot = toQuaterniond(componentInfo.rotation(parentIndex)).conjugate();

      transformation = invParentRot;
      transformation.translate(-parentPos);
    }

    if (componentInfo.isDetector(i)) {
      isDetFixedInBank = ComponentInfoBankHelpers::isDetectorFixedInBank(componentInfo, i);
      if (detectorInfo.isMasked(i)) {
        // insert() rather than add(), as ParameterMap::forceUnsafeSetMasked() does
        legacy.insert(i, makeParameter(ParameterMap::pBool(), "masked", true));
      }

      if (makeTransform) {
        // Special case: scaling for GridDetectorPixel.
        if (isDetFixedInBank) {

          size_t panelIndex = componentInfo.parent(parentIndex);

          Eigen::Vector3d scale(1, 1, 1);
          if (auto scalex = legacy.get(panelIndex, "scalex"))
            scale[0] = 1.0 / scalex->value<double>();
          if (auto scaley = legacy.get(panelIndex, "scaley"))
            scale[1] = 1.0 / scaley->value<double>();
          transformation.prescale(scale);
        }
      }
    }

    // Generic sca scale factors
    const auto newScaleFactor = Kernel::toVector3d(componentInfo.scaleFactor(i));
    if ((newScaleFactor - toVector3d(baseComponentInfo->scaleFactor(i))).norm() >= 1e-9) {
      legacy.add(i, makeParameter(ParameterMap::pV3D(), ParameterMap::scale(), componentInfo.scaleFactor(i)));
    }

    // Undo parent transformation to obtain relative position/rotation.
    Eigen::Vector3d relPos = transformation * toVector3d(componentInfo.position(i));
    Eigen::Quaterniond relRot = toQuaterniond(componentInfo.relativeRotation(i));

    // Tolerance 1e-9 m as in Beamline::DetectorInfo::isEquivalent.
    if ((relPos - toVector3d(baseComponentInfo->relativePosition(i))).norm() >= 1e-9) {
      if (isDetFixedInBank) {
        throw std::runtime_error(
            "Cannot create legacy parameters: Position parameters for GridDetectorPixel are not supported");
      }
      legacy.add(i, makeParameter(ParameterMap::pV3D(), ParameterMap::pos(), Kernel::toV3D(relPos)));
    }
    if ((relRot * toQuaterniond(baseComponentInfo->relativeRotation(i)).conjugate()).vec().norm() >= imag_norm_max) {
      legacy.add(i, makeParameter(ParameterMap::pQuat(), ParameterMap::rot(), Kernel::toQuat(relRot)));
    }
  }

  std::vector<ParameterMap::Entry> result;
  result.reserve(legacy.size());
  for (auto const &[index, componentParameters] : legacy) {
    for (auto const &[parameterName, parameter] : componentParameters) {
      static_cast<void>(parameterName);
      result.emplace_back(index, parameter);
    }
  }
  return result;
}

std::pair<std::shared_ptr<const ComponentInfo>, std::shared_ptr<const DetectorInfo>>
Instrument::cachedBeamline() const {
  return {beamline()->componentInfo, beamline()->detectorInfo};
}

/** Return ComponentInfo and DetectorInfo for instrument given by pmap.
 *
 * They are cloned from the `source` pmap if it has them, else from this beamline, so that every ComponentInfo of this
 * instrument shares the same base. The map keeps its parameters if it is already attached to this instrument, and
 * otherwise starts afresh (see ParameterMap::rekey). */
std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>>
Instrument::makeBeamline(ParameterMap &pmap, const ParameterMap *source) const {
  if (source && source->hasComponentInfo(this)) {
    return makeWrappers(pmap, source->componentInfo(), source->detectorInfo());
  }
  return makeWrappers(pmap, componentInfo(), detectorInfo());
}

/// Return ComponentInfo and DetectorInfo cloned from this beamline, with a parameter store of their own.
std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>> Instrument::makeBaseBeamline() const {
  auto compInfo = componentInfo().cloneWithoutDetectorInfo();
  auto detInfo = std::make_unique<DetectorInfo>(detectorInfo());
  compInfo->m_componentInfo->setDetectorInfo(detInfo->m_detectorInfo.get());
  compInfo->m_parameterInfo = std::make_shared<ParameterInfo>();
  detInfo->m_parameterInfo = compInfo->m_parameterInfo;
  return {std::move(compInfo), std::move(detInfo)};
}

/// Clones the beamline, pointed at the map's parameter store.
std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>>
Instrument::makeWrappers(ParameterMap &pmap, const ComponentInfo &componentInfo,
                         const DetectorInfo &detectorInfo) const {
  auto compInfo = componentInfo.cloneWithoutDetectorInfo();
  auto detInfo = std::make_unique<DetectorInfo>(detectorInfo);
  compInfo->m_componentInfo->setDetectorInfo(detInfo->m_detectorInfo.get());
  // Point the clone at THIS map's parameter store, attaching the map to the clone's index domain if
  // it is not already: the map is either empty or a copy of one attached to that domain.
  compInfo->m_parameterInfo = pmap.rekey(*this);
  detInfo->m_parameterInfo = compInfo->m_parameterInfo;
  return {std::move(compInfo), std::move(detInfo)};
}

/// The instrument viewing a beamline, as BeamlineBuilder builds it
std::unique_ptr<Instrument> Instrument::fromBeamline(BeamlineRef const &beamline) {
  return std::make_unique<Instrument>(std::make_shared<BeamlineRef>(beamline));
}

/** Return memory used by the beamline, in bytes.
 * @return bytes used.
 */
size_t Instrument::getMemorySize() const {
  return sizeof(*this) + sizeof(BeamlineRef) + componentInfo().getMemorySize() + detectorInfo().getMemorySize();
}

namespace Conversion {

/**
 * Calculate and return conversion factor from tof to d-spacing.
 * @param l1
 * @param l2
 * @param twoTheta scattering angle
 * @param offset
 * @return
 */
double tofToDSpacingFactor(const double l1, const double l2, const double twoTheta, const double offset) {
  return Kernel::Units::tofToDSpacingFactor(l1, l2, twoTheta, offset);
}

double calculateDIFCCorrection(const double l1, const double l2, const double twoTheta, const double offset,
                               const double binWidth) {
  return Kernel::Units::calculateDIFCCorrection(l1, l2, twoTheta, offset, binWidth);
}

} // namespace Conversion
} // namespace Mantid::Geometry
