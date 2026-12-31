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
#include "MantidGeometry/Instrument/ComponentView.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Instrument/GridDetectorPixel.h"
#include "MantidGeometry/Instrument/InstrumentMetadata.h"
#include "MantidGeometry/Instrument/InstrumentVisitor.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Instrument/ParameterFactory.h"
#include "MantidGeometry/Instrument/ParameterInfo.h"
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

void raiseDuplicateDetectorError(const size_t detectorId) {
  std::stringstream sstream;
  sstream << "Instrument Definition corrupt. Detector with ID " << detectorId << " already exists.";
  throw Exception::InstrumentDefinitionError(sstream.str());
}

/// Returns the heap size of a single component object, using the most-derived type.
size_t componentObjectSize(const IComponent *comp) {
  size_t result;
  if (dynamic_cast<const RectangularDetector *>(comp))
    result = sizeof(RectangularDetector);
  else if (const auto *sd = dynamic_cast<const StructuredDetector *>(comp))
    result = sizeof(StructuredDetector) + sd->getXValues().capacity() * sizeof(double) +
             sd->getYValues().capacity() * sizeof(double);
  else if (dynamic_cast<const GridDetectorPixel *>(comp))
    result = sizeof(GridDetectorPixel);
  else if (dynamic_cast<const GridDetector *>(comp))
    result = sizeof(GridDetector);
  else if (dynamic_cast<const Detector *>(comp))
    result = sizeof(Detector);
  else if (dynamic_cast<const ObjCompAssembly *>(comp))
    result = sizeof(ObjCompAssembly);
  else if (dynamic_cast<const ObjComponent *>(comp))
    result = sizeof(ObjComponent);
  else if (dynamic_cast<const CompAssembly *>(comp))
    result = sizeof(CompAssembly);
  else
    result = sizeof(Component);
  return result;
}

using Shapes = std::vector<std::shared_ptr<const IObject>>;

/// The side-by-side view position of a component, or none. ComponentInfo marks a missing one with EMPTY_DBL.
std::optional<V2D> sideBySideViewPosition(ComponentInfo const &componentInfo, size_t const index) {
  auto const position = componentInfo.sideBySideViewPosition(index);
  if (position.X() == EMPTY_DBL()) {
    return std::nullopt;
  }
  return position;
}

/// Sets the side-by-side view position of a component relative to its parent's, as the legacy tree holds it. A
/// component without one of its own takes its parent's.
void setSideBySideViewPosition(IComponent &component, ComponentInfo const &componentInfo, size_t const index) {
  auto const position = sideBySideViewPosition(componentInfo, index);
  if (!position) {
    return;
  }
  auto const parentPosition = componentInfo.hasParent(index)
                                  ? sideBySideViewPosition(componentInfo, componentInfo.parent(index))
                                  : std::nullopt;
  if (!parentPosition) {
    component.setSideBySideViewPos(*position);
  } else if (*position != *parentPosition) {
    component.setSideBySideViewPos(*position - *parentPosition);
  }
}

/// Fills a grid bank with its pixels, as InstrumentDefinitionParser does, from the bank's pixel-grid metadata.
void initializeGridBank(GridDetector &bank, ComponentInfo const &componentInfo, Shapes const &shapes,
                        size_t const index) {
  auto const detectors = componentInfo.detectorsInSubtree(index);
  if (detectors.empty()) {
    throw std::invalid_argument("Instrument::fromBeamline: grid bank " + componentInfo.name(index) + " has no pixels");
  }
  // The bank only shares the pixel shape with its pixels
  auto const pixelShape = std::const_pointer_cast<IObject>(shapes[detectors.front()]);
  auto const grid = componentInfo.pixelGridComponent(index);
  if (auto *const rectangular = dynamic_cast<RectangularDetector *>(&bank)) {
    rectangular->initialize(pixelShape, grid.nX, grid.xStart, grid.xStep, grid.nY, grid.yStart, grid.yStep,
                            grid.idStart, grid.idFillOrder[0] == 'y', grid.idStepByRow, grid.idStep);
  } else {
    bank.initialize(pixelShape, grid.nX, grid.xStart, grid.xStep, grid.nY, grid.yStart, grid.yStep, grid.nZ,
                    grid.zStart, grid.zStep, grid.idStart,
                    std::string(grid.idFillOrder.cbegin(), grid.idFillOrder.cend()), grid.idStepByRow, grid.idStep);
  }
}

/// Gives the components a bank made for itself their side-by-side view positions, and any rotation the beamline
/// gives them (as default facing does) where the bank made them unrotated. Any other mismatch between the bank's
/// children and the beamline's is left for the pairing pass to report.
void setBankSideBySideViewPositions(ICompAssembly const &assembly, ComponentInfo const &componentInfo,
                                    size_t const index) {
  auto const &children = componentInfo.children(index);
  if (static_cast<size_t>(assembly.nelements()) != children.size()) {
    return;
  }
  for (size_t i = 0; i < children.size(); ++i) {
    auto const child = assembly[static_cast<int>(i)];
    setSideBySideViewPosition(*child, componentInfo, children[i]);
    // Quat equality has a tolerance, so rounding in the relative rotation does not replace an unrotated one
    Mantid::Kernel::Quat const rotation = componentInfo.relativeRotation(children[i]);
    if (!(child->getRelativeRot() == rotation)) {
      child->setRot(rotation);
    }
    if (auto const childAssembly = std::dynamic_pointer_cast<ICompAssembly>(child)) {
      setBankSideBySideViewPositions(*childAssembly, componentInfo, children[i]);
    }
  }
}

/// True if a component a bank made for itself is where the beamline puts it.
bool samePlacement(IComponent const &component, ComponentInfo const &componentInfo, size_t const index) {
  auto const expectedPosition = componentInfo.position(index);
  auto const tolerance = 1e-9 * std::max(1.0, expectedPosition.norm());
  if (component.getPos().distance(expectedPosition) > tolerance) {
    return false;
  }
  // q and -q are the same rotation
  auto const rotation = component.getRotation();
  auto const expected = componentInfo.rotation(index);
  return rotation == expected ||
         rotation == Quat(-expected.real(), -expected.imagI(), -expected.imagJ(), -expected.imagK());
}

/// Adds the legacy components for the children of the component at `index` to `parent`, and so on down the tree.
/// Banks make their own pixels. A generic component without a shape is a view of the beamline.
void addTreeChildren(ICompAssembly &parent, std::shared_ptr<BeamlineRef const> const &beamline, Shapes const &shapes,
                     size_t const index) {
  auto const &componentInfo = *beamline->componentInfo;
  auto const &detectorInfo = *beamline->detectorInfo;
  for (auto const child : componentInfo.children(index)) {
    auto const &name = componentInfo.name(child);
    IComponent *component = nullptr;
    ICompAssembly *assembly = nullptr;
    GridDetector *gridBank = nullptr;
    StructuredDetector *structuredBank = nullptr;
    if (componentInfo.isDetector(child)) {
      auto *const detector = new Detector(name, detectorInfo.detectorIDs()[child], nullptr);
      detector->setShape(shapes[child]);
      component = detector;
    } else {
      switch (componentInfo.componentType(child)) {
      case Beamline::ComponentType::Unstructured:
        // An outline assembly keeps the outline it was given, even none
        component = assembly =
            shapes[child] ? static_cast<ICompAssembly *>(new CompAssembly(name)) : new ObjCompAssembly(name);
        break;
      case Beamline::ComponentType::OutlineComposite: {
        auto *const outlined = new ObjCompAssembly(name);
        outlined->setOutline(shapes[child]);
        component = assembly = outlined;
        break;
      }
      case Beamline::ComponentType::Rectangular:
        component = gridBank = new RectangularDetector(name);
        break;
      case Beamline::ComponentType::Grid:
        component = gridBank = new GridDetector(name);
        break;
      case Beamline::ComponentType::Structured:
        component = structuredBank = new StructuredDetector(name);
        break;
      case Beamline::ComponentType::Generic:
        // Only a component made without a shape holds noShape()
        if (shapes[child] == ComponentInfo::noShape()) {
          // Already placed by the beamline it is a view of
          parent.add(new ComponentView(beamline, child));
          continue;
        } else {
          component = new ObjComponent(name, shapes[child]);
        }
        break;
      case Beamline::ComponentType::Infinite:
        component = new ObjComponent(name, shapes[child]);
        break;
      default:
        throw std::invalid_argument("Instrument::fromBeamline: component " + name + " has an unexpected type");
      }
    }
    component->setPos(componentInfo.relativePosition(child));
    component->setRot(componentInfo.relativeRotation(child));
    setSideBySideViewPosition(*component, componentInfo, child);
    parent.add(component);
    if (assembly) {
      addTreeChildren(*assembly, beamline, shapes, child);
    } else if (gridBank) {
      initializeGridBank(*gridBank, componentInfo, shapes, child);
      setBankSideBySideViewPositions(*gridBank, componentInfo, child);
    } else if (structuredBank) {
      auto const &grid = componentInfo.structuredGridComponent(child);
      auto const isZBeam = componentInfo.referenceFrame()->isVectorPointingAlongBeam(V3D(0, 0, 1));
      structuredBank->initialize(grid.nX, grid.nY, std::vector<double>(grid.xVertices),
                                 std::vector<double>(grid.yVertices), isZBeam, grid.idStart, grid.idFillByFirstY,
                                 grid.idStepByRow, grid.idStep);
      setBankSideBySideViewPositions(*structuredBank, componentInfo, child);
    }
  }
}
} // namespace

/// Default constructor
Instrument::Instrument()
    : CompAssembly(), m_detectorCache(), m_sourceCache(nullptr), m_sampleCache(nullptr), m_defaultView("3D"),
      m_defaultViewAxis("Z+"), m_referenceFrame(new ReferenceFrame) {}

/// Constructor with name
Instrument::Instrument(const std::string &name)
    : CompAssembly(name), m_detectorCache(), m_sourceCache(nullptr), m_sampleCache(nullptr), m_defaultView("3D"),
      m_defaultViewAxis("Z+"), m_referenceFrame(new ReferenceFrame) {}

/** Constructor to create a parametrized instrument
 *  @param instr :: the base instrument
 *  @param beamline :: the beamline the parametrized instrument is a view of
 */
Instrument::Instrument(std::shared_ptr<Instrument const> const &instr,
                       std::shared_ptr<BeamlineRef const> const &beamline)
    : CompAssembly(instr.get(), beamline), m_sourceCache(instr->m_sourceCache), m_sampleCache(instr->m_sampleCache),
      m_defaultView(instr->m_defaultView), m_defaultViewAxis(instr->m_defaultViewAxis), m_instr(instr),
      m_ValidFrom(instr->m_ValidFrom), m_ValidTo(instr->m_ValidTo), m_referenceFrame(new ReferenceFrame) {}

/** Copy constructor
 *  This method was added to deal with having distinct neutronic and physical positions in indirect instruments.
 *  NOTE the copied instrument MUST be finalized first
 */
Instrument::Instrument(const Instrument &instr)
    : CompAssembly(instr), std::enable_shared_from_this<Instrument>(), m_sourceCache(nullptr),
      m_sampleCache(nullptr), /* Should only be temporarily null */
      m_logfileCache(instr.m_logfileCache), m_logfileUnit(instr.m_logfileUnit), m_defaultView(instr.m_defaultView),
      m_defaultViewAxis(instr.m_defaultViewAxis), m_instr(), /* Should not be parameterized */
      m_ValidFrom(instr.m_ValidFrom), m_ValidTo(instr.m_ValidTo), m_referenceFrame(instr.m_referenceFrame) {
  // Note that we do not copy m_detectorInfo and m_componentInfo into the new instrument since they are only non-NULL
  // for the base instrument, which should usually not be copied.

  // Now we need to fill the detector, source and sample caches with pointers into the new instrument
  std::vector<IComponent_const_sptr> children;
  getChildren(children, true);
  std::vector<IComponent_const_sptr>::const_iterator it;
  for (it = children.begin(); it != children.end(); ++it) {
    // First check if the current component is a detector and add to cache if it is
    if (const IDetector *det = dynamic_cast<const Detector *>(it->get())) {
      if (instr.isMonitor(det->getID()))
        markAsMonitor(det);
      else
        markAsDetector(det);
      continue;
    }
    // Now check whether the current component is the source or sample.
    // As the majority of components will be detectors, we will rarely get to here
    if (const auto *obj = dynamic_cast<const Component *>(it->get())) {
      const std::string objName = obj->getName();
      // This relies on the source and sample having a unique name. I think the way our instrument definition files work
      // ensures this is the case.
      if (objName == instr.m_sourceCache->getName()) {
        markAsSource(obj);
        continue;
      }
      if (objName == instr.m_sampleCache->getName()) {
        markAsSamplePos(obj);
        continue;
      }
    }
  }
}

/** Constructor for creating a partial copy without the detector cache.
 *  This method was added to allow copying an instrument without copying the detector cache, which is necessary
 * for the implementation in LoadEventNexus to load single banks form large instruments.
 * @param instr the instrument to copy
 * @param copyCache a flag that signals to select this constructor from the vtable
 * @note the copyCache flag is not used, except to identify this constructor as the one to use
 */
Instrument::Instrument(const Instrument &instr, [[maybe_unused]] bool copyCache)
    : CompAssembly(), m_sourceCache(nullptr), m_sampleCache(nullptr), /* Should only be temporarily null */
      m_logfileCache(instr.m_logfileCache), m_logfileUnit(instr.m_logfileUnit), m_defaultView(instr.m_defaultView),
      m_defaultViewAxis(instr.m_defaultViewAxis), m_instr(), /* Should not be parameterized */
      m_ValidFrom(instr.m_ValidFrom), m_ValidTo(instr.m_ValidTo), m_referenceFrame(instr.m_referenceFrame) {
  setName(instr.getName() + "_clone");
  // add in the sample and the source
  auto sampleComp = instr.getSample();
  auto sourceComp = instr.getSource();
  if (!sampleComp || !sourceComp) {
    throw std::runtime_error("Cannot copy instrument: source instrument must have valid sample and source components");
  }
  auto sample = sampleComp->clone();
  auto source = sourceComp->clone();
  add(sample);
  add(source);
  markAsSource(source);
  markAsSamplePos(sample);
  // also add in the monitors
  std::vector<IComponent_const_sptr> children;
  instr.getChildren(children, true);
  for (auto const &child : children) {
    if (IDetector const *det = dynamic_cast<Detector const *>(child.get())) {
      if (instr.isMonitor(det->getID())) {
        auto dclone = dynamic_cast<IDetector *>(det->clone());
        add(dclone);
        markAsMonitor(dclone);
      }
    }
  }
}

/// Virtual copy constructor
Instrument *Instrument::clone() const { return new Instrument(*this); }

/// Pointer to the 'real' instrument, for parametrized instruments
Instrument_const_sptr Instrument::baseInstrument() const {
  if (m_beamline)
    return m_instr;
  else
    throw std::runtime_error("Instrument::baseInstrument() called for a "
                             "non-parametrized instrument.");
}

/** INDIRECT GEOMETRY INSTRUMENTS ONLY: Returns the physical instrument,
 *  if one has been specified as distinct from the 'neutronic' one.
 *  Otherwise (and most commonly) returns a null pointer, meaning that the
 * holding
 *  instrument is already the physical instrument.
 */
Instrument_const_sptr Instrument::getPhysicalInstrument() const {
  if (m_beamline) {
    if (auto const &physical = m_instr->getPhysicalInstrument()) {
      // The physical instrument is a view of the physical beamline held in the metadata. The parameters belong to
      // the neutronic instrument, so none apply to it.
      auto const &metadata = m_beamline->metadata;
      if (!metadata || !metadata->hasPhysicalInstrument()) {
        throw std::logic_error("Instrument::getPhysicalInstrument: the beamline has no physical instrument");
      }
      auto physicalBeamline = std::make_shared<BeamlineRef>();
      physicalBeamline->componentInfo =
          std::shared_ptr<const ComponentInfo>(metadata, &metadata->physicalComponentInfo());
      physicalBeamline->detectorInfo = std::shared_ptr<const DetectorInfo>(metadata, &metadata->physicalDetectorInfo());
      return std::make_shared<Instrument>(physical, std::move(physicalBeamline));
    } else {
      return Instrument_const_sptr();
    }
  } else {
    return m_physicalInstrument;
  }
}

/** INDIRECT GEOMETRY INSTRUMENTS ONLY: Sets the physical instrument.
 *  The holding instrument is then the 'neutronic' one, and is used in all
 * algorithms.
 *  @param physInst A pointer to the physical instrument object.
 */
void Instrument::setPhysicalInstrument(std::unique_ptr<Instrument> &&physInst) {
  if (!m_beamline) {
    physInst->m_isPhysicalInstrument = true;
    m_physicalInstrument = std::move(physInst);
  } else
    throw std::runtime_error("Instrument::setPhysicalInstrument() called on a "
                             "parametrized instrument.");
}

//------------------------------------------------------------------------------------------
/**	Fills a copy of the detector cache
 */
void Instrument::getDetectors(detid2det_map &out_map) const {
  out_map.clear();
  auto it = out_map.end();
  if (m_beamline) {
    // Get the base instrument detectors
    const auto &in_dets = m_instr->m_detectorCache;
    // And turn them into parametrized versions
    for (const auto &in_det : in_dets) {
      it = out_map.emplace_hint(it, in_det.id(),
                                ParComponentFactory::createDetector(in_det.detector().get(), m_beamline));
    }
  } else {
    // You can just return the detector cache directly.
    for (const auto &in_det : m_detectorCache) {
      it = out_map.emplace_hint(it, in_det.id(), in_det.detector());
    }
  }
}

//------------------------------------------------------------------------------------------
/** Return a vector of detector IDs in this instrument */
std::vector<detid_t> Instrument::getDetectorIDs(bool skipMonitors) const {
  const auto &in_dets = m_beamline ? m_instr->m_detectorCache : m_detectorCache;
  std::vector<detid_t> out;
  out.reserve(in_dets.size());
  for (const auto &in_det : in_dets) {
    if (!skipMonitors || !in_det.isMonitor()) {
      out.emplace_back(in_det.id());
    }
  }
  return out;
}

/** This method returns monitor detector ids
 *  @return a vector holding detector ids of  monitors
 */
std::vector<detid_t> Instrument::getMonitorIDs() const {
  // Monitors cannot be parametrized. So just return the base.
  if (m_beamline)
    return m_instr->getMonitorIDs();

  std::vector<detid_t> mons;
  for (const auto &item : m_detectorCache)
    if (item.isMonitor())
      mons.emplace_back(item.id());
  return mons;
}

/// @return The total number of detector IDs in the instrument */
std::size_t Instrument::getNumberDetectors(bool skipMonitors) const {
  const auto &in_dets = m_beamline ? m_instr->m_detectorCache : m_detectorCache;

  if (skipMonitors) {
    const std::size_t monitors =
        std::count_if(in_dets.cbegin(), in_dets.cend(), [](const auto &in_det) { return in_det.isMonitor(); });
    return (in_dets.size() - monitors);
  } else {
    return in_dets.size();
  }
}

/** Get the minimum and maximum (inclusive) detector IDs
 *
 * @param min :: set to the min detector ID
 * @param max :: set to the max detector ID
 * @throws std::runtime_error if there are no detectors, or if the detector cache is not finalized
 */
void Instrument::getMinMaxDetectorIDs(detid_t &min, detid_t &max) const {
  const auto &in_dets = m_beamline ? m_instr->m_detectorCache : m_detectorCache;
  // ensure there are detectors
  if (in_dets.empty())
    throw std::runtime_error("No detectors on this instrument. Can't find min/max ids");
  // ensure the cache is finalized
  if (!in_dets.isFinalized())
    throw std::runtime_error("Instrument definition is not finalized. Can't find min/max ids");
  min = in_dets.minID();
  max = in_dets.maxID();
}

/** Fill a vector with all the detectors contained (at any depth) in a named
 *component. For example,
 * you might have a bank10 with 4 tubes with 100 pixels each; this will return
 *the
 * 400 contained Detector objects.
 *
 * @param[out] dets :: vector filled with detector pointers
 * @param comp :: the parent component assembly that contains detectors.
 */
void Instrument::getDetectorsInBank(std::vector<IDetector_const_sptr> &dets, const IComponent &comp) const {
  const auto bank = dynamic_cast<const ICompAssembly *>(&comp);
  if (bank) {
    // Get a vector of children (recursively)
    std::vector<std::shared_ptr<const IComponent>> children;
    bank->getChildren(children, true);
    std::vector<std::shared_ptr<const IComponent>>::iterator it;
    for (it = children.begin(); it != children.end(); ++it) {
      IDetector_const_sptr det = std::dynamic_pointer_cast<const IDetector>(*it);
      if (det) {
        dets.emplace_back(det);
      }
    }
  }
}

/** Fill a vector with all the detectors contained (at any depth) in a named
 * component. For example, you might have a bank10 with 4 tubes with 100
 * pixels each; this will return the 400 contained Detector objects.
 *
 * @param[out] dets :: vector filled with detector pointers
 * @param bankName :: name of the parent component assembly that contains
 * detectors. The name must be unique, otherwise the first matching component
 * (getComponentByName) is used.
 * @throws NotFoundError if the given bank does not exist.
 */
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

/** Checks to see if the Instrument has a source.
 *   @returns True if the instrument has a source cache.
 */
bool Instrument::hasSource() const { return m_sourceCache; }

/** Checks to see if the Instrument has a sample.
 *   @returns True if the instrument has a sample cache.
 */
bool Instrument::hasSample() const { return m_sampleCache; }

/** Gets a pointer to the source
 *   @returns a pointer to the source
 */
IComponent_const_sptr Instrument::getSource() const {
  if (!m_sourceCache) {
    g_log.warning("In Instrument::getSource(). No source has been set.");
    return IComponent_const_sptr(m_sourceCache, NoDeleting());
  } else if (m_beamline) {
    auto sourceCache = static_cast<const Instrument *>(m_base)->m_sourceCache;
    return ParComponentFactory::create(IComponent_const_sptr(sourceCache, NoDeleting()), m_beamline);
  } else {
    return IComponent_const_sptr(m_sourceCache, NoDeleting());
  }
}

/** Gets a pointer to the Sample Position
 *  @returns a pointer to the Sample Position
 */
IComponent_const_sptr Instrument::getSample() const {
  if (!m_sampleCache) {
    g_log.warning("In Instrument::getSamplePos(). No SamplePos has been set.");
    return IComponent_const_sptr(m_sampleCache, NoDeleting());
  } else if (m_beamline) {
    auto sampleCache = static_cast<const Instrument *>(m_base)->m_sampleCache;
    return ParComponentFactory::create(IComponent_const_sptr(sampleCache, NoDeleting()), m_beamline);
  } else {
    return IComponent_const_sptr(m_sampleCache, NoDeleting());
  }
}

/** Gets the beam direction (i.e. source->sample direction).
 *  Not virtual because it relies the getSample() & getPos() virtual functions
 *  @returns A unit vector denoting the direction of the beam
 */
Kernel::V3D Instrument::getBeamDirection() const { return normalize(getSample()->getPos() - getSource()->getPos()); }

//------------------------------------------------------------------------------------------
/**  Get a shared pointer to a component by its ID, const version
 *   @param id :: ID
 *   @return A pointer to the component.
 */
std::shared_ptr<const IComponent> Instrument::getComponentByID(const IComponent *id) const {
  const auto *base = static_cast<const IComponent *>(id);
  if (m_beamline)
    return ParComponentFactory::create(std::shared_ptr<const IComponent>(base, NoDeleting()), m_beamline);
  else
    return std::shared_ptr<const IComponent>(base, NoDeleting());
}

/** Find all components in an Instrument Definition File (IDF) with a given
 * name. If you know a component
 *  has a unique name use instead getComponentByName(), which is as fast or
 * faster for retrieving a uniquely
 *  named component.
 *  @param cname :: The name of the component. If there are multiple matches, the first one found is returned.
 *  @returns Pointers to components
 */
std::vector<std::shared_ptr<const IComponent>> Instrument::getAllComponentsWithName(const std::string &cname) const {
  std::shared_ptr<const IComponent> node = std::shared_ptr<const IComponent>(this, NoDeleting());
  std::vector<std::shared_ptr<const IComponent>> retVec;
  // Check the instrument name first
  if (this->getName() == cname) {
    retVec.emplace_back(node);
  }
  // Same algorithm as used in getComponentByName() but searching the full tree
  std::deque<std::shared_ptr<const IComponent>> nodeQueue;
  // Need to be able to enter the while loop
  nodeQueue.emplace_back(node);
  while (!nodeQueue.empty()) {
    node = nodeQueue.front();
    nodeQueue.pop_front();
    int nchildren(0);
    std::shared_ptr<const ICompAssembly> asmb = std::dynamic_pointer_cast<const ICompAssembly>(node);
    if (asmb) {
      nchildren = asmb->nelements();
    }
    for (int i = 0; i < nchildren; ++i) {
      std::shared_ptr<const IComponent> comp = (*asmb)[i];
      if (comp->getName() == cname) {
        retVec.emplace_back(comp);
      } else {
        nodeQueue.emplace_back(comp);
      }
    }
  } // while-end

  // If we have reached here then the search failed
  return retVec;
}

/** @brief Perform a lower bound search on the detector cache, for the element with the given ID.
 * Note that this method is only valid for a finalized (sorted) detector cache; otherwise the results are undefined.
 * This method should complete in O(log N), where N is the number of detectors in the cache.
 * @param id the detector ID to search for
 * @returns an iterator to the first DetectorCacheEntry with ID >= the given ID, or end() if no such element exists
 * @throws std::runtime_error if the detector cache is not finalized
 * @note optimizations in this method could improve performance in lookup speeds
 */
Instrument::DetectorCache::iterator Instrument::DetectorCache::lower_bound(detid_t id) {
  if (!isFinalized()) {
    throw std::runtime_error("lower_bound() called on non-finalized DetectorCache");
  }
  return std::lower_bound(begin(), end(), id,
                          [](DetectorCacheEntry const &entry, detid_t id) { return entry.id() < id; });
}

/** @brief Perform a lower bound search on the detector cache, for the element with the given ID.
 * Note that this method is only valid for a finalized (sorted) detector cache; otherwise the results are undefined.
 * This method should complete in O(log N), where N is the number of detectors in the cache.
 * @param id the detector ID to search for
 * @returns a constant iterator to the first DetectorCacheEntry with ID >= the given ID, or cend() if no such element
 * exists
 * @throws std::runtime_error if the detector cache is not finalized
 * @note optimizations in this method could improve performance in lookup speeds
 */
Instrument::DetectorCache::const_iterator Instrument::DetectorCache::lower_bound(detid_t id) const {
  if (!isFinalized()) {
    throw std::runtime_error("lower_bound() called on non-finalized DetectorCache");
  }
  return std::lower_bound(cbegin(), cend(), id,
                          [](DetectorCacheEntry const &entry, detid_t id) { return entry.id() < id; });
}

/** @brief Find the element in the detector cache with the given ID.
 * Note that this method is only valid for a finalized (sorted) instrument cache; otherwise the results are undefined.
 * This method should complete in O(log N), where N is the number of detectors in the cache.
 * @param id the detector ID to search for
 * @returns an iterator to the DetectorCacheEntry with the given ID, or end() if no such element exists
 * @throws std::runtime_error if the detector cache is not finalized
 */
Instrument::DetectorCache::iterator Instrument::DetectorCache::find(detid_t id) {
  if (!isFinalized()) {
    throw std::runtime_error("find() called on non-finalized DetectorCache");
  }
  auto it = lower_bound(id);
  if (it != end() && it->id() == id) {
    return it;
  } else {
    return end();
  }
}

/** @brief Find the element in the detector cache with the given ID.
 * Note that this method is only valid for a finalized (sorted) instrument cache; otherwise the results are undefined.
 * This method should complete in O(log N), where N is the number of detectors in the cache.
 * @param id the detector ID to search for
 * @returns a const iterator to the DetectorCacheEntry with the given ID, or end() if no such element exists
 * @throws std::runtime_error if the detector cache is not finalized
 */
Instrument::DetectorCache::const_iterator Instrument::DetectorCache::find(detid_t id) const {
  if (!isFinalized()) {
    throw std::runtime_error("find() called on non-finalized DetectorCache");
  }
  auto const it = lower_bound(id);
  if (it != cend() && it->id() == id) {
    return it;
  } else {
    return cend();
  }
}

/**	Gets a pointer to the detector from its ID
 *  Note that for getting the detector associated with a spectrum, the MatrixWorkspace::getDetector
 *  method should be used rather than this one because it takes account of the possibility of more
 *  than one detector contributing to a single spectrum
 *  @param   detector_id The requested detector ID
 *  @returns A pointer to the detector object
 *  @throw   NotFoundError If no detector is found for the detector ID given
 */
IDetector_const_sptr Instrument::getDetector(const detid_t &detector_id) const {
  // ensure instrument is finalized
  if (!isFinalized())
    throw std::runtime_error("Instrument definition is not finalized. Can't search for detector ID " +
                             std::to_string(detector_id));

  const auto &in_dets = m_beamline ? m_instr->m_detectorCache : m_detectorCache;
  const auto it = in_dets.find(detector_id);
  if (it == in_dets.end()) {
    std::stringstream readInt;
    readInt << detector_id;
    throw Kernel::Exception::NotFoundError("Instrument: Detector with ID " + readInt.str() + " not found.", "");
  }
  IDetector_const_sptr baseDet = it->detector();

  if (!m_beamline)
    return baseDet;

  auto det = ParComponentFactory::createDetector(baseDet.get(), m_beamline);
  return det;
}

/**	Gets a pointer to the base (non-parametrized) detector from its ID
 * returns null if the detector has not been found
 *  @param   detector_id The requested detector ID
 *  @returns A const pointer to the detector object
 */
const IDetector *Instrument::getBaseDetector(const detid_t &detector_id) const {
  // ensure instrument is finalized
  if (!m_beamline)
    throw std::runtime_error("Instrument::getBaseDetector() called on a non-parametrized instrument.");
  if (!isFinalized())
    throw std::runtime_error("Instrument definition is not finalized. Can't find base detector ID " +
                             std::to_string(detector_id));

  auto it = m_instr->m_detectorCache.find(detector_id);
  if (it == m_instr->m_detectorCache.end()) {
    return nullptr;
  }
  return it->detector().get();
}

bool Instrument::isMonitor(const detid_t &detector_id) const {
  // ensure instrument is finalized
  if (!isFinalized())
    throw std::runtime_error("Instrument definition is not finalized. Can't search for monitor ID " +
                             std::to_string(detector_id));

  const auto &in_dets = m_beamline ? m_instr->m_detectorCache : m_detectorCache;
  const auto it = in_dets.find(detector_id);
  if (it == in_dets.end())
    return false;
  return it->isMonitor();
}

bool Instrument::isMonitor(const std::set<detid_t> &detector_ids) const {
  if (detector_ids.empty())
    return false;

  return std::any_of(detector_ids.cbegin(), detector_ids.cend(),
                     [this](const auto detector_id) { return isMonitor(detector_id); });
}

/**
 * Returns a list of Detectors for the given detectors ids
 *
 */
std::vector<IDetector_const_sptr> Instrument::getDetectors(const std::vector<detid_t> &det_ids) const {
  std::vector<IDetector_const_sptr> dets_ptr;
  dets_ptr.reserve(det_ids.size());
  std::vector<detid_t>::const_iterator it;
  for (it = det_ids.begin(); it != det_ids.end(); ++it) {
    dets_ptr.emplace_back(this->getDetector(*it));
  }
  return dets_ptr;
}

/**
 * Returns a list of Detectors for the given detectors ids
 *
 */
std::vector<IDetector_const_sptr> Instrument::getDetectors(const std::set<detid_t> &det_ids) const {
  std::vector<IDetector_const_sptr> dets_ptr;
  dets_ptr.reserve(det_ids.size());
  std::set<detid_t>::const_iterator it;
  for (it = det_ids.begin(); it != det_ids.end(); ++it) {
    dets_ptr.emplace_back(this->getDetector(*it));
  }
  return dets_ptr;
}

/** Mark a component which has already been added to the Instrument (as a child
 *component)
 *  to be 'the' samplePos component. NOTE THOUGH THAT THIS METHOD DOES NOT
 *VERIFY THAT THIS
 *  IS THE CASE. It is assumed that we have at only one of these.
 *  The component is required to have a name.
 *
 *  @param comp :: Component to be marked (stored for later retrieval) as a
 *"SamplePos" Component
 */
void Instrument::markAsSamplePos(const IComponent *comp) {
  if (m_beamline)
    throw std::runtime_error("Instrument::markAsSamplePos() called on a "
                             "parametrized Instrument object.");

  auto objComp = dynamic_cast<const IObjComponent *>(comp);
  if (objComp) {
    throw std::runtime_error("Instrument::markAsSamplePos() called on an IObjComponent "
                             "object that supports shape definition. Sample is prevented from "
                             "being this type because the shape must only be stored in "
                             "ExperimentInfo::m_sample.");
  }

  if (!m_sampleCache) {
    if (comp->getName().empty()) {
      throw Exception::InstrumentDefinitionError("The sample component is required to have a name.");
    }
    m_sampleCache = comp;
    resetBeamlineCache();
  } else {
    g_log.warning("Have already added samplePos component to the _sampleCache.");
  }
}

/** Mark a component which has already been added to the Instrument (as a child
 *component)
 *  to be 'the' source component.NOTE THOUGH THAT THIS METHOD DOES NOT VERIFY
 *THAT THIS
 *  IS THE CASE. It is assumed that we have at only one of these.
 *  The component is required to have a name.
 *
 *  @param comp :: Component to be marked (stored for later retrieval) as a
 *"source" Component
 */
void Instrument::markAsSource(const IComponent *comp) {
  if (m_beamline)
    throw std::runtime_error("Instrument::markAsSource() called on a "
                             "parametrized Instrument object.");

  if (!m_sourceCache) {
    if (comp->getName().empty()) {
      throw Exception::InstrumentDefinitionError("The source component is required to have a name.");
    }
    m_sourceCache = comp;
    resetBeamlineCache();
  } else {
    g_log.warning("Have already added source component to the _sourceCache.");
  }
}

/** Mark a Component which has already been added to the Instrument (as a child
 *component)
 * to be a Detector by adding it to a detector cache.
 *
 * @param det :: Component to be marked (stored for later retrieval) as a
 *detector Component
 *
 */
void Instrument::markAsDetector(const IDetector *det) {
  if (m_beamline)
    throw std::runtime_error("Instrument::markAsDetector() called on a "
                             "parametrized Instrument object.");
  // ensure instrument is finalized
  if (!isFinalized())
    throw std::runtime_error("Instrument definition is not finalized.  Add detector with markAsDetectorIncomplete, "
                             "then call markAsDetectorFinalized when finished.");

  // Duplicate detector ids are forbidden
  auto it = m_detectorCache.lower_bound(det->getID());
  if ((it != m_detectorCache.end()) && (it->id() == det->getID())) {
    raiseDuplicateDetectorError(det->getID());
  }
  // Create a (non-deleting) shared pointer to it
  IDetector_const_sptr det_sptr = IDetector_const_sptr(det, NoDeleting());
  m_detectorCache.emplace(it, det->getID(), det_sptr, false);
  resetBeamlineCache();
}

/// As markAsDetector but without the required sorting. Must call
/// markAsDetectorFinalize before accessing detectors.
void Instrument::markAsDetectorIncomplete(const IDetector *det) {
  if (m_beamline)
    throw std::runtime_error("Instrument::markAsDetector() called on a "
                             "parametrized Instrument object.");

  m_detectorCache.setIncomplete();
  // Create a (non-deleting) shared pointer to it
  IDetector_const_sptr det_sptr = IDetector_const_sptr(det, NoDeleting());
  m_detectorCache.emplace_back(det->getID(), det_sptr, false);
}

/// Sorts the detector cache. Called after all detectors have been marked via
/// markAsDetectorIncomplete.
void Instrument::markAsDetectorFinalize() {
  // We're already finalized! We can't finalize any further!
  if (isFinalized())
    return;
  resetBeamlineCache();

  // Detectors (even when different objects) are NOT allowed to have duplicate
  // ids. This method establishes the presence of duplicates.
  std::sort(m_detectorCache.begin(), m_detectorCache.end(),
            [](DetectorCacheEntry const &a, DetectorCacheEntry const &b) -> bool { return a.id() < b.id(); });

  auto resultIt = std::adjacent_find(
      m_detectorCache.begin(), m_detectorCache.end(),
      [](DetectorCacheEntry const &a, DetectorCacheEntry const &b) -> bool { return a.id() == b.id(); });
  if (resultIt != m_detectorCache.end()) {
    raiseDuplicateDetectorError(resultIt->id());
  } else {
    m_detectorCache.setFinalized();
  }
}

/** Mark a Component which has already been added to the Instrument class
 * as a monitor and add it to the detector cache.
 *
 * @param det :: Component to be marked (stored for later retrieval) as a
 *detector Component
 *
 * @throw Exception::ExistsError if cannot add detector to cache
 */
void Instrument::markAsMonitor(const IDetector *det) {
  if (m_beamline)
    throw std::runtime_error("Instrument::markAsMonitor() called on a "
                             "parametrized Instrument object.");
  if (!isFinalized()) {
    throw std::runtime_error("Instrument definition is not finalized.  Add monitor with markAsMonitorIncomplete, then "
                             "call markAsDetectorFinalized when finished.");
  }

  // attempt to add monitor to instrument detector cache
  markAsDetector(det);

  // mark detector as a monitor
  auto it = m_detectorCache.find(det->getID());
  it->setIsMonitor(true);
  resetBeamlineCache();
}

/** Mark a Component which has already been added to the Instrument class
 * as a monitor and add it to the detector cache, but without requiring sorting
 *
 * @param det :: Component to be marked (stored for later retrieval) as a
 *detector Component
 */
void Instrument::markAsMonitorIncomplete(const IDetector *det) {
  if (m_beamline)
    throw std::runtime_error("Instrument::markAsMonitorIncomplete() called on a "
                             "parametrized Instrument object.");

  m_detectorCache.setIncomplete();
  // Create a (non-deleting) shared pointer to it
  IDetector_const_sptr det_sptr = IDetector_const_sptr(det, NoDeleting());
  m_detectorCache.emplace_back(det->getID(), det_sptr, true);
}

/** Removes a detector from the instrument and from the detector cache.
 *  The object is deleted.
 *  @param det The detector to remove
 *  @note this method is O(N); for removing many detectors, use removeDetectorIncomplete instead
 */
void Instrument::removeDetector(IDetector *det) {
  if (m_beamline)
    throw std::runtime_error("Instrument::removeDetector() called on a "
                             "parameterized Instrument object.");
  if (!isFinalized())
    throw std::runtime_error("Instrument definition is not finalized. Can't remove detector with ID " +
                             std::to_string(det->getID()));

  const detid_t id = det->getID();
  resetBeamlineCache();
  // Remove the detector from the detector cache
  const auto it = m_detectorCache.find(id);
  // NOTE this operation is O(N) for the vector cache
  m_detectorCache.erase(it);

  // Remove it from the parent assembly (and thus the instrument).
  // Evilness required here unfortunately.
  auto *parentAssembly = dynamic_cast<CompAssembly *>(const_cast<IComponent *>(det->getBareParent()));
  if (parentAssembly) // Should always be true, but check just in case
  {
    parentAssembly->remove(det);
  }
}

/** Mark a detector for removal from the detector cache.
 * The detector is not removed until removeDetectorFinalize() is called.
 * This allows multiple detectors to be removed without needing to repeatedly call vector::erase on each one,
 * which can be expensive for a vector-based cache.
 * @param det The detector to remove
 * @note This method does not remove the detector from the parent assembly; this must be done separately.
 */
void Instrument::removeDetectorIncomplete(IDetector const *det) {
  if (m_beamline)
    throw std::runtime_error("Instrument::removeDetectorIncomplete() called on a "
                             "parameterized Instrument object.");
  m_detectorCache.setIncomplete();
  if (m_detectorCache.m_toRemove.empty()) {
    m_detectorCache.m_toRemove.reserve(m_detectorCache.size());
  }
  m_detectorCache.m_toRemove.insert(det);
}

/** Remove all detectors that have been marked for removal with removeDetectorIncomplete() from the detector cache.
 * This MUST be called after all removals and before any other operations touching the cache.
 * @note This method does not remove the detectors from the parent assembly; this must be done separately.
 */
void Instrument::removeDetectorFinalize() {
  if (m_beamline)
    throw std::runtime_error("Instrument::removeDetectorFinalize() called on a "
                             "parameterized Instrument object.");

  if (isFinalized()) {
    m_detectorCache.m_toRemove.clear();
    return;
  }
  resetBeamlineCache();

  // Remove from the cache all the ones to be removed
  auto newEnd = std::remove_if(m_detectorCache.begin(), m_detectorCache.end(), [this](const auto &entry) {
    return m_detectorCache.m_toRemove.contains(entry.detector().get());
  });
  m_detectorCache.erase(newEnd, m_detectorCache.end());

  // clear the removal set and finalize the cache
  m_detectorCache.m_toRemove.clear();
  m_detectorCache.setFinalized();
}

/**
 * Get the bounding box for this instrument. It is simply the sum of the
 * bounding boxes of its children excluding the source
 * @param assemblyBox :: [Out] The resulting bounding box is stored here.
 */
void Instrument::getBoundingBox(BoundingBox &assemblyBox) const {
  if (m_beamline) {
    assemblyBox = m_beamline->componentInfo->boundingBox(index(), &assemblyBox);
  } else {

    if (!m_cachedBoundingBox) {
      m_cachedBoundingBox = new BoundingBox();
      ComponentID sourceID = getSource()->getComponentID();
      // Loop over the children and define a box large enough for all of them
      for (const auto component : m_children) {
        BoundingBox compBox;
        if (component && component->getComponentID() != sourceID) {
          component->getBoundingBox(compBox);
          m_cachedBoundingBox->grow(compBox);
        }
      }
    }
    // Use cached box
    assemblyBox = *m_cachedBoundingBox;
  }
}

std::shared_ptr<const std::vector<IObjComponent_const_sptr>> Instrument::getPlottable() const {
  if (m_beamline) {
    // Get the 'base' plottable components
    std::shared_ptr<const std::vector<IObjComponent_const_sptr>> objs = m_instr->getPlottable();

    // Get a reference to the underlying vector, casting away the constness so that we
    // can modify it to get our result rather than creating another long vector
    auto &res = const_cast<std::vector<IObjComponent_const_sptr> &>(*objs);
    const std::vector<IObjComponent_const_sptr>::size_type total = res.size();
    for (std::vector<IObjComponent_const_sptr>::size_type i = 0; i < total; ++i) {
      res[i] = std::dynamic_pointer_cast<const Detector>(ParComponentFactory::create(objs->at(i), m_beamline));
    }
    return objs;

  } else {
    // Base instrument
    auto res = std::make_shared<std::vector<IObjComponent_const_sptr>>();
    res->reserve(m_detectorCache.size() + 10);
    appendPlottable(*this, *res);
    return res;
  }
}

void Instrument::appendPlottable(const CompAssembly &ca, std::vector<IObjComponent_const_sptr> &lst) const {
  for (int i = 0; i < ca.nelements(); i++) {
    IComponent *c = ca[i].get();
    const auto *a = dynamic_cast<CompAssembly *>(c);
    if (a)
      appendPlottable(*a, lst);
    else {
      auto *d = dynamic_cast<Detector *>(c);
      auto *o = dynamic_cast<ObjComponent *>(c);
      if (d)
        lst.emplace_back(IObjComponent_const_sptr(d, NoDeleting()));
      else if (o)
        lst.emplace_back(IObjComponent_const_sptr(o, NoDeleting()));
      else
        g_log.error() << "Unknown comp type\n";
    }
  }
}

//------------------------------------------------------------------------------------------------
/** Get several instrument parameters used in tof to D-space conversion
 *
 * @param l1 :: primary flight path (source-sample distance)
 * @param beamline :: vector of the direction and length of the beam (source to
 *samepl)
 * @param beamline_norm :: 2 * the length of beamline
 * @param samplePos :: vector of the position of the sample
 */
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
/** Set the path to the original IDF .xml file that was loaded for this
 * instrument */
void Instrument::setFilename(const std::string &filename) {
  if (m_beamline)
    m_instr->m_filename = filename;
  else
    m_filename = filename;
}

/** @return the path to the original IDF .xml file that was loaded for this
 * instrument */
const std::string &Instrument::getFilename() const {
  if (m_beamline)
    return m_instr->getFilename();
  else
    return m_filename;
}

/** Set the Contents of the IDF .xml file that was loaded for this instrument */
void Instrument::setXmlText(const std::string &XmlText) {
  if (m_beamline)
    m_instr->m_xmlText = XmlText;
  else
    m_xmlText = XmlText;
}

/** @return Contents of the IDF .xml file that was loaded for this instrument */
const std::string &Instrument::getXmlText() const {
  if (m_beamline)
    return m_instr->getXmlText();
  else
    return m_xmlText;
}

//--------------------------------------------------------------------------------------------
/** Save the instrument to an open NeXus file.
 * This saves the name, valid date, source xml file name, and the full XML text
 * of the definition file.
 * It also saves the parameter map, in the case of a parametrized instrument.
 *
 * @param file :: open NeXus file
 * @param group :: name of the group to create
 */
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
    ParameterInfo::saveNexus(file, "instrument_parameter_map",
                             parameters.empty() ? std::string()
                                                : ParameterInfo::asString(parameters, *m_beamline->componentInfo,
                                                                          *m_beamline->detectorInfo));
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
/** Load the object from an open NeXus file.
 * @param file :: open NeXus file
 * @param group :: name of the group to open
 */
void Instrument::loadNexus(Nexus::File *file, const std::string &group) {
  file->openGroup(group, "NXinstrument");
  file->closeGroup();
}

/**
Setter for the reference frame.
@param frame : reference frame object to use.
*/
void Instrument::setReferenceFrame(std::shared_ptr<ReferenceFrame> frame) { m_referenceFrame = std::move(frame); }

/**
Getter for the reference frame.
@return : reference frame.
*/
std::shared_ptr<const ReferenceFrame> Instrument::getReferenceFrame() const {
  if (m_beamline) {
    ALLOW_DEPRECATED(return m_instr->getReferenceFrame())
  } else {
    return m_referenceFrame;
  }
}

/**
 * Set the default type of the instrument view.
 * @param type :: A string with one of the values:
 *    3D, CYLINDRICAL_X, CYLINDRICAL_Y, CYLINDRICAL_Z, SPHERICAL_X, SPHERICAL_Y,
 * SPHERICAL_Z
 *    Caseless. If a wrong value is given logs a warning and sets the view to
 * "3D"
 */
void Instrument::setDefaultView(const std::string &type) {
  std::string typeUC(type);
  std::transform(typeUC.begin(), typeUC.end(), typeUC.begin(), toupper);
  if (typeUC == "3D" || typeUC == "CYLINDRICAL_X" || typeUC == "CYLINDRICAL_Y" || typeUC == "CYLINDRICAL_Z" ||
      typeUC == "SPHERICAL_X" || typeUC == "SPHERICAL_Y" || typeUC == "SPHERICAL_Z") {
    m_defaultView = typeUC;
  } else {
    m_defaultView = "3D";
    g_log.warning() << type << " is not allowed as an instrument view type. Default to \"3D\"" << '\n';
  }
}

/// Set the date from which the instrument definition begins to be valid.
/// @param val :: date and time
/// @throw InstrumentDefinitionError Thrown if date is earlier than 1900-01-31
/// 23:59:01
void Instrument::setValidFromDate(const Types::Core::DateAndTime &val) {
  Types::Core::DateAndTime earliestAllowedDate("1900-01-31 23:59:01");
  if (val < earliestAllowedDate) {
    throw Kernel::Exception::InstrumentDefinitionError(
        "The valid-from <instrument> tag date must be from 1900-01-31 23:59:01 "
        "or later",
        m_filename);
  }
  m_ValidFrom = val;
}

Instrument::ContainsState Instrument::containsRectDetectors() const {
  std::queue<IComponent_const_sptr> compQueue; // Search queue
  addInstrumentChildrenToQueue(compQueue);

  bool foundRect = false;
  bool foundNonRect = false;

  IComponent_const_sptr comp;

  while (!compQueue.empty() && !(foundRect && foundNonRect)) {
    comp = compQueue.front();
    compQueue.pop();

    if (!validateComponentProperties(comp))
      continue;

    if (dynamic_cast<const RectangularDetector *>(comp.get())) {
      foundRect = true;
    } // If component isn't a ComponentAssembly, we know it is a non-rectangular detector. Otherwise check its children
    else if (!addAssemblyChildrenToQueue(compQueue, comp)) {
      foundNonRect = true;
    }
  }

  // Found both
  if (foundRect && foundNonRect)
    return Instrument::ContainsState::Partial;
  // Found only rectangular
  else if (foundRect)
    return Instrument::ContainsState::Full;
  // Found only non-rectangular
  else
    return Instrument::ContainsState::None;
}

bool Instrument::validateComponentProperties(IComponent_const_sptr component) const {
  // Skip source, if has one
  if (m_sourceCache && m_sourceCache->getComponentID() == component->getComponentID())
    return false;

  // Skip sample, if has one
  if (m_sampleCache && m_sampleCache->getComponentID() == component->getComponentID())
    return false;

  // Skip monitors
  IDetector_const_sptr detector = std::dynamic_pointer_cast<const IDetector>(component);
  if (detector && isMonitor(detector->getID()))
    return false;

  // skip choppers, slits and supermirrors - HACK!
  const auto &name = component->getName();
  if (name == "chopper-position" || name.substr(0, 4) == "slit" || name == "supermirror") {
    return false;
  }

  return true;
}

void Instrument::addInstrumentChildrenToQueue(std::queue<IComponent_const_sptr> &queue) const {
  // Add all the direct children of the instrument
  for (int i = 0; i < nelements(); i++)
    queue.push(getChild(i));
}

/// If component is a ComponentAssembly, we add its children to the queue to check if they're Rectangular Detectors and
/// returns true. Otherwise, it returns false.
bool Instrument::addAssemblyChildrenToQueue(std::queue<IComponent_const_sptr> &queue,
                                            IComponent_const_sptr component) const {
  if (auto const assembly = std::dynamic_pointer_cast<const ICompAssembly>(component)) {
    for (int i = 0; i < assembly->nelements(); i++)
      queue.push(assembly->getChild(i));
    return true;
  }
  return false;
}

/// Temporary helper for refactoring. Argument is index, *not* ID!
bool Instrument::isMonitorViaIndex(const size_t index) const {
  const auto &in_dets = m_beamline ? m_instr->m_detectorCache : m_detectorCache;
  if (!in_dets.isFinalized())
    throw std::runtime_error("Instrument::isMonitorViaIndex: detector cache is not finalized");
  if (index >= in_dets.size())
    throw std::out_of_range("Instrument::isMonitorViaIndex: index out of range");
  return in_dets[index].isMonitor();
}

bool Instrument::isEmptyInstrument() const { return this->nelements() == 0; }

/// Returns the index for a detector ID. Used for accessing DetectorInfo.
size_t Instrument::detectorIndex(const detid_t detID) const {
  if (!isFinalized())
    throw std::runtime_error("Instrument definition is not finalized. Can't get detector index for ID " +
                             std::to_string(detID));

  const auto &in_dets = m_beamline ? m_instr->m_detectorCache : m_detectorCache;
  const auto it = in_dets.find(detID);
  return std::distance(in_dets.cbegin(), it);
}

/// Returns the parameters in their legacy form, in which the information now stored in DetectorInfo
/// and ComponentInfo (masking, positions, rotations, scale factors) is given as parameters too.
std::vector<ParameterInfo::Entry> Instrument::legacyParameters() const {
  if (!isFinalized())
    throw std::runtime_error("Instrument definition is not finalized. Can't create legacy parameters.");
  if (!m_beamline)
    throw std::runtime_error("Instrument::legacyParameters() called for a non-parametrized instrument.");

  const auto &baseInstr = *m_instr;
  const auto &componentInfo = *m_beamline->componentInfo;
  const auto &detectorInfo = *m_beamline->detectorInfo;

  // Start from a copy of the instrument's parameters. add() replaces a parameter of the same name.
  auto const &store = componentInfo.sharedParameterInfo();
  ParameterInfo legacy = store ? ParameterInfo(*store) : ParameterInfo();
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

  auto const baseComponentInfo = baseInstr.cachedBeamline().first;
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
        // insert() rather than add(): masking is never a stored parameter
        legacy.insert(i, makeParameter(ParameterInfo::pBool(), "masked", true));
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
      legacy.add(i, makeParameter(ParameterInfo::pV3D(), ParameterInfo::scale(), componentInfo.scaleFactor(i)));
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
      legacy.add(i, makeParameter(ParameterInfo::pV3D(), ParameterInfo::pos(), Kernel::toV3D(relPos)));
    }
    if ((relRot * toQuaterniond(baseComponentInfo->relativeRotation(i)).conjugate()).vec().norm() >= imag_norm_max) {
      legacy.add(i, makeParameter(ParameterInfo::pQuat(), ParameterInfo::rot(), Kernel::toQuat(relRot)));
    }
  }

  return legacy.entries();
}

/** Parse the instrument tree and create ComponentInfo and DetectorInfo.
 *
 * This can be called for the base instrument once it is completely created, in
 * particular when it is stored in the InstrumentDataService for reusing it
 * later and avoiding repeated tree walks if several workspaces with the same
 * instrument are loaded. */
void Instrument::parseTreeAndCacheBeamline() {
  if (isParametrized())
    throw std::logic_error(
        "Instrument::parseTreeAndCacheBeamline must be called with the base instrument, not a parametrized instrument");
  std::lock_guard<std::mutex> const lock{m_beamlineMutex};
  std::tie(m_componentInfo, m_detectorInfo) = InstrumentVisitor::makeWrappers(*this);
}

/// Drops the cached base beamline after the tree is edited, so that the next attach walks the tree again.
void Instrument::resetBeamlineCache() {
  std::lock_guard<std::mutex> const lock{m_beamlineMutex};
  m_componentInfo = nullptr;
  m_detectorInfo = nullptr;
  m_legacyComponents.clear();
}

/// Returns the cached base beamline, building it if parseTreeAndCacheBeamline() has not, i.e. treats the tree as
/// finished.
std::pair<std::shared_ptr<const ComponentInfo>, std::shared_ptr<const DetectorInfo>>
Instrument::cachedBeamline() const {
  if (isParametrized())
    throw std::logic_error("Instrument::cachedBeamline must be called with the base instrument, not a parametrized "
                           "instrument");
  std::lock_guard<std::mutex> const lock{m_beamlineMutex};
  if (!m_componentInfo)
    std::tie(m_componentInfo, m_detectorInfo) = InstrumentVisitor::makeWrappers(*this);
  return {m_componentInfo, m_detectorInfo};
}

/** The component of this base instrument's tree at an index of its cached base beamline.
 * @param index :: A component index of the beamline
 * @throws std::out_of_range if no component of the tree has that index
 */
IComponent const *Instrument::legacyComponent(size_t const index) const {
  // Caching the beamline gives every component of the tree its index
  auto const componentInfo = cachedBeamline().first;
  std::lock_guard<std::mutex> const lock{m_beamlineMutex};
  if (m_legacyComponents.empty()) {
    m_legacyComponents.assign(componentInfo->size(), nullptr);
    m_legacyComponents[componentInfo->root()] = this;
    std::vector<IComponent_const_sptr> components;
    getChildren(components, true);
    for (auto const &component : components) {
      if (auto const componentIndex = component->index(); componentIndex < m_legacyComponents.size()) {
        m_legacyComponents[componentIndex] = component.get();
      }
    }
  }
  if (index >= m_legacyComponents.size() || !m_legacyComponents[index]) {
    throw std::out_of_range("Instrument::legacyComponent: no component of " + getName() + " has index " +
                            std::to_string(index));
  }
  return m_legacyComponents[index];
}

namespace {
/// The root of the (unparametrized) tree a component belongs to
IComponent const *rootOf(IComponent const &component) {
  IComponent const *root = component.getBaseComponent();
  while (auto const parent = root->getBareParent()) {
    root = parent;
  }
  return root;
}
} // namespace

/** A new beamline for an owner of this base instrument, such as a workspace.
 *
 * It is a writable copy of the cached base beamline, so that every beamline of this instrument shares the same base,
 * with a parameter store of its own that holds the instrument definition's logfile parameters, and the instrument's
 * metadata. */
std::shared_ptr<BeamlineRef> Instrument::makeOwnedBeamline() const {
  if (isParametrized())
    throw std::logic_error("Instrument::makeOwnedBeamline must be called with the base instrument");
  auto const [componentInfo, detectorInfo] = cachedBeamline();
  auto const parameterInfo = std::make_shared<ParameterInfo>();
  // Only components of this instrument have an index in its beamline. A legacy component leads up to this
  // instrument; a view of the beamline has no parent of its own, but is the component this tree holds at its index.
  auto const isInThisTree = [this](IComponent const &component) {
    if (rootOf(component) == this) {
      return true;
    }
    try {
      return legacyComponent(component.index()) == &component;
    } catch (std::out_of_range const &) {
      return false;
    }
  };
  for (auto const &[key, parameter] : m_logfileCache) {
    if (key.second && isInThisTree(*key.second)) {
      parameterInfo->addLogfileParameter(key.second->index(), key.first, parameter);
    }
  }
  auto [compInfo, detInfo] = makeWrappers(parameterInfo, *componentInfo, *detectorInfo);
  return ownedBeamline(std::move(compInfo), std::move(detInfo), makeMetadata());
}

/** A writable copy of a beamline of this base instrument, with a copy of its parameters and sharing its metadata.
 * @param source :: The beamline to copy. If it has no ComponentInfo, a new beamline is made instead.
 */
std::shared_ptr<BeamlineRef> Instrument::cloneBeamline(BeamlineRef const &source) const {
  if (isParametrized())
    throw std::logic_error("Instrument::cloneBeamline must be called with the base instrument");
  if (!source.componentInfo || !source.detectorInfo)
    return makeOwnedBeamline();
  // The parameters are deep-copied, not shared, so that a write through either beamline is not seen by the other
  auto const &sourceStore = source.componentInfo->sharedParameterInfo();
  auto const parameterInfo =
      sourceStore ? std::make_shared<ParameterInfo>(*sourceStore) : std::make_shared<ParameterInfo>();
  auto [compInfo, detInfo] = makeWrappers(parameterInfo, *source.componentInfo, *source.detectorInfo);
  return ownedBeamline(std::move(compInfo), std::move(detInfo), source.metadata ? source.metadata : makeMetadata());
}

/// A writable BeamlineRef owning the given layers, whose base is this instrument's cached base beamline.
std::shared_ptr<BeamlineRef> Instrument::ownedBeamline(std::unique_ptr<ComponentInfo> componentInfo,
                                                       std::unique_ptr<DetectorInfo> detectorInfo,
                                                       std::shared_ptr<const InstrumentMetadata> metadata) const {
  auto const [baseComponentInfo, baseDetectorInfo] = cachedBeamline();
  auto beamline =
      std::make_shared<BeamlineRef>(makeBeamlineRef(std::move(componentInfo), std::move(detectorInfo), metadata));
  beamline->writable = true;
  beamline->base = std::make_shared<BeamlineRef const>(BeamlineRef{baseComponentInfo, baseDetectorInfo, metadata});
  // Null if this instrument is not owned by a shared_ptr
  beamline->legacyInstrument = weak_from_this().lock();
  return beamline;
}

/// The metadata of this base instrument, including the beamline of its physical instrument if it has one.
std::shared_ptr<const InstrumentMetadata> Instrument::makeMetadata() const {
  std::shared_ptr<const ComponentInfo> physicalComponentInfo;
  std::shared_ptr<const DetectorInfo> physicalDetectorInfo;
  if (const auto &physicalInstrument = getPhysicalInstrument()) {
    // The parameters are keyed by the neutronic instrument's components, so none apply to the physical one and it is
    // walked unparametrized.
    std::tie(physicalComponentInfo, physicalDetectorInfo) = physicalInstrument->cachedBeamline();
  }
  auto metadata = std::make_shared<InstrumentMetadata>(getValidFromDate(), getValidToDate(), getFilename(),
                                                       getXmlText(), getDefaultView(), getDefaultAxis(),
                                                       physicalComponentInfo, physicalDetectorInfo);
  metadata->setLogfileUnits(getLogfileUnit());
  return metadata;
}

/// Return ComponentInfo and DetectorInfo for the unparametrized instrument, cloned from the cached base beamline,
/// with a parameter store of their own.
std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>> Instrument::makeBaseBeamline() const {
  auto const [componentInfo, detectorInfo] = cachedBeamline();
  auto compInfo = componentInfo->cloneWithoutDetectorInfo();
  auto detInfo = std::make_unique<DetectorInfo>(*detectorInfo);
  compInfo->m_componentInfo->setDetectorInfo(detInfo->m_detectorInfo.get());
  compInfo->m_parameterInfo = std::make_shared<ParameterInfo>();
  detInfo->m_parameterInfo = compInfo->m_parameterInfo;
  ALLOW_DEPRECATED(compInfo->m_referenceFrame = getReferenceFrame());
  detInfo->m_referenceFrame = compInfo->m_referenceFrame;
  return {std::move(compInfo), std::move(detInfo)};
}

/// Clones a ComponentInfo and DetectorInfo of this instrument, cross-linked and sharing the given parameter store.
std::pair<std::unique_ptr<ComponentInfo>, std::unique_ptr<DetectorInfo>>
Instrument::makeWrappers(std::shared_ptr<ParameterInfo> parameterInfo, const ComponentInfo &componentInfo,
                         const DetectorInfo &detectorInfo) const {
  auto compInfo = componentInfo.cloneWithoutDetectorInfo();
  auto detInfo = std::make_unique<DetectorInfo>(detectorInfo);
  compInfo->m_componentInfo->setDetectorInfo(detInfo->m_detectorInfo.get());
  compInfo->m_parameterInfo = std::move(parameterInfo);
  detInfo->m_parameterInfo = compInfo->m_parameterInfo;
  // Take the frame from the instrument rather than the cached copy, in case it was set after the cache was built.
  ALLOW_DEPRECATED(compInfo->m_referenceFrame = getReferenceFrame());
  detInfo->m_referenceFrame = compInfo->m_referenceFrame;
  return {std::move(compInfo), std::move(detInfo)};
}

/** A base instrument tree made from Instrument 2.0. It takes the beamline as its cached base beamline rather than
 * walking itself, and its components hold their indices in it.
 * @param beamline :: The beamline, as BeamlineBuilder builds it
 * @return The instrument
 * @throws std::invalid_argument if the beamline holds parameters other than logfile parameters, which the legacy
 * tree has no place for
 */
std::unique_ptr<Instrument> Instrument::fromBeamline(BeamlineRef const &beamline) {
  // What the views in the tree look into: the beamline, which is not writable, as a base beamline is not
  auto const base = std::make_shared<BeamlineRef const>(
      BeamlineRef{beamline.componentInfo, beamline.detectorInfo, beamline.metadata});
  auto instrument = treeFromBeamline(base);
  if (auto const &metadata = beamline.metadata) {
    instrument->setValidFromDate(metadata->validFromDate());
    instrument->setValidToDate(metadata->validToDate());
    instrument->setFilename(metadata->filename());
    instrument->setXmlText(metadata->xmlText());
    instrument->setDefaultView(metadata->defaultView());
    instrument->setDefaultViewAxis(metadata->defaultAxis());
    instrument->getLogfileUnit() = metadata->logfileUnits();
    if (metadata->hasPhysicalInstrument()) {
      // As the legacy parser's copy of the instrument had them
      auto const physicalBeamline = std::make_shared<BeamlineRef const>(
          BeamlineRef{std::shared_ptr<const ComponentInfo>(metadata, &metadata->physicalComponentInfo()),
                      std::shared_ptr<const DetectorInfo>(metadata, &metadata->physicalDetectorInfo()), nullptr});
      auto physical = treeFromBeamline(physicalBeamline);
      physical->setValidFromDate(metadata->validFromDate());
      physical->setValidToDate(metadata->validToDate());
      physical->setDefaultView(metadata->defaultView());
      physical->setDefaultViewAxis(metadata->defaultAxis());
      {
        // The cached beamline is the one the views in the tree look into
        std::lock_guard<std::mutex> const physicalLock{physical->m_beamlineMutex};
        physical->m_componentInfo = physicalBeamline->componentInfo;
        physical->m_detectorInfo = physicalBeamline->detectorInfo;
      }
      instrument->setPhysicalInstrument(std::move(physical));
    }
  }
  // Last, since editing the tree drops the cache
  std::lock_guard<std::mutex> const lock{instrument->m_beamlineMutex};
  instrument->m_componentInfo = beamline.componentInfo;
  instrument->m_detectorInfo = beamline.detectorInfo;
  return instrument;
}

/// The legacy tree for a ComponentInfo and DetectorInfo, with each component holding its index.
std::unique_ptr<Instrument> Instrument::treeFromBeamline(std::shared_ptr<BeamlineRef const> const &beamline) {
  auto const &componentInfo = *beamline->componentInfo;
  auto const &detectorInfo = *beamline->detectorInfo;
  if (componentInfo.sharedParameterInfo() && !componentInfo.sharedParameterInfo()->empty()) {
    throw std::invalid_argument("Instrument::fromBeamline: a legacy instrument holds only logfile parameters");
  }
  for (size_t index = 0; index < componentInfo.size(); ++index) {
    if (componentInfo.scaleFactor(index) != V3D(1, 1, 1)) {
      throw std::invalid_argument("Instrument::fromBeamline: a legacy instrument cannot scale " +
                                  componentInfo.name(index));
    }
  }
  auto const root = componentInfo.root();
  if (componentInfo.componentType(root) != Beamline::ComponentType::Unstructured) {
    throw std::invalid_argument("Instrument::fromBeamline: the root of a legacy instrument is a plain assembly");
  }
  auto instrument = std::make_unique<Instrument>(componentInfo.name(root));
  instrument->setPos(componentInfo.position(root));
  instrument->setRot(componentInfo.rotation(root));
  setSideBySideViewPosition(*instrument, componentInfo, root);
  instrument->setReferenceFrame(std::make_shared<ReferenceFrame>(*componentInfo.referenceFrame()));
  addTreeChildren(*instrument, beamline, *componentInfo.m_shapes, root);

  // Pair the tree with the beamline: record each component's index and mark the detectors. The banks made their own
  // pixels, so this also checks that those match the beamline.
  struct Pending {
    IComponent const *component;
    size_t index;
    bool madeByBank;
  };
  std::vector<IComponent const *> components(componentInfo.size(), nullptr);
  std::vector<Pending> pending{{instrument.get(), root, false}};
  while (!pending.empty()) {
    auto const [component, index, madeByBank] = pending.back();
    pending.pop_back();
    if (component->getName() != componentInfo.name(index)) {
      throw std::invalid_argument("Instrument::fromBeamline: made " + component->getName() + " for component " +
                                  componentInfo.name(index));
    }
    if (madeByBank && !samePlacement(*component, componentInfo, index)) {
      throw std::invalid_argument("Instrument::fromBeamline: bank pixel " + component->getName() +
                                  " is not where the beamline puts it");
    }
    components[index] = component;
    if (auto const *const comp = dynamic_cast<Component const *>(component)) {
      comp->m_index = index;
    }
    if (componentInfo.isDetector(index)) {
      auto const *const detector = dynamic_cast<IDetector const *>(component);
      if (!detector || detector->getID() != detectorInfo.detectorIDs()[index]) {
        throw std::invalid_argument("Instrument::fromBeamline: made " + component->getName() +
                                    " with the wrong detector ID");
      }
      if (detectorInfo.isMonitor(index)) {
        instrument->markAsMonitorIncomplete(detector);
      } else {
        instrument->markAsDetectorIncomplete(detector);
      }
      continue;
    }
    std::vector<IComponent_const_sptr> legacyChildren;
    if (auto const *const assembly = dynamic_cast<ICompAssembly const *>(component)) {
      assembly->getChildren(legacyChildren, false);
    }
    auto const &children = componentInfo.children(index);
    if (legacyChildren.size() != children.size()) {
      throw std::invalid_argument("Instrument::fromBeamline: made " + std::to_string(legacyChildren.size()) +
                                  " children for " + componentInfo.name(index) + ", which has " +
                                  std::to_string(children.size()));
    }
    auto const componentType = componentInfo.componentType(index);
    bool const childrenMadeByBank = madeByBank || componentType == Beamline::ComponentType::Rectangular ||
                                    componentType == Beamline::ComponentType::Grid ||
                                    componentType == Beamline::ComponentType::Structured;
    for (size_t i = 0; i < children.size(); ++i) {
      pending.push_back({legacyChildren[i].get(), children[i], childrenMadeByBank});
    }
  }
  instrument->markAsDetectorFinalize();
  if (componentInfo.hasSource()) {
    instrument->markAsSource(components[componentInfo.source()]);
  }
  if (componentInfo.hasSample()) {
    instrument->markAsSamplePos(components[componentInfo.sample()]);
  }
  for (auto const &[key, parameter] : componentInfo.logfileParameters()) {
    instrument->m_logfileCache.insert_or_assign({key.second, components[key.first]}, parameter);
  }
  return instrument;
}

/** Return memory used by the instrument, in bytes.
 * @return bytes used.
 */
size_t Instrument::getMemorySize() const {
  // A parametrized instrument is a thin wrapper around a base instrument: it holds a shared_ptr to
  // the base (m_instr) but owns none of the component tree, detector cache, or beamline objects.
  // Delegate to the base and add the beamline it is a view of.
  if (m_instr) {
    const size_t componentInfoMem = m_beamline->componentInfo->getMemorySize();
    const size_t detectorInfoMem = m_beamline->detectorInfo ? m_beamline->detectorInfo->getMemorySize() : 0;
    return sizeof(*this) + m_instr->getMemorySize() + componentInfoMem + detectorInfoMem;
  }

  // Each std::map node carries ~4 pointers of red-black-tree overhead beyond the stored value_type.
  const size_t mapNodeOverhead = 4 * sizeof(void *);

  const size_t logfileCacheMem =
      m_logfileCache.size() * (sizeof(InstrumentParameterCache::value_type) + mapNodeOverhead);
  const size_t logfileUnitMem = m_logfileUnit.size() * (sizeof(decltype(m_logfileUnit)::value_type) + mapNodeOverhead);

  const size_t detectorInfoMem = m_detectorInfo ? m_detectorInfo->getMemorySize() : 0;
  const size_t componentInfoMem = m_componentInfo ? m_componentInfo->getMemorySize() : 0;

  // BFS over the component tree. The Instrument root is already counted via sizeof(*this),
  // so start the traversal from the root and add each child's type-accurate object size plus
  // the IComponent* slot it occupies in its parent's m_children buffer.
  size_t componentTreeMem = 0;
  std::queue<const ICompAssembly *> bfsQueue;
  bfsQueue.push(this);
  while (!bfsQueue.empty()) {
    const auto *assembly = bfsQueue.front();
    bfsQueue.pop();
    const int n = assembly->nelements();
    componentTreeMem += static_cast<size_t>(n) * sizeof(IComponent *);
    for (int i = 0; i < n; ++i) {
      auto child = assembly->getChild(i);
      const IComponent *raw = child.get();
      componentTreeMem += componentObjectSize(raw);
      if (const auto *sub = dynamic_cast<const ICompAssembly *>(raw))
        bfsQueue.push(sub);
    }
  }

  // m_referenceFrame: heap-allocated ReferenceFrame object
  const size_t referenceFrameMem = m_referenceFrame ? sizeof(ReferenceFrame) : 0;

  // Indirect-geometry instruments hold a second full instrument for the physical geometry.
  const size_t physicalInstrumentMem = m_physicalInstrument ? m_physicalInstrument->getMemorySize() : 0;

  return sizeof(*this) + componentTreeMem + m_detectorCache.capacity() * sizeof(DetectorCacheEntry) + logfileCacheMem +
         logfileUnitMem + m_defaultView.capacity() + m_defaultViewAxis.capacity() + m_xmlText.capacity() +
         m_filename.capacity() + detectorInfoMem + componentInfoMem + referenceFrameMem + physicalInstrumentMem;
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
