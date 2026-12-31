// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ComponentView.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/GridDetectorPixel.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ObjComponentView.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument/StructuredDetector.h"
#include <memory>

namespace Mantid::Geometry {

/**
 * Create a parameterized detector from the given base detector and
 * beamline. This version
 * avoids a cast by directly returning the Detector pointer
 * @param base A pointer to the unparameterized version
 * @param beamline The beamline the component is a view of
 * @returns A pointer to a parameterized component
 */
std::shared_ptr<IDetector> ParComponentFactory::createDetector(const IDetector *base,
                                                               std::shared_ptr<const BeamlineRef> const &beamline) {
  // Clone may be a Detector or GridDetectorPixel instance (or nullptr)
  auto clone = base->cloneParameterized(beamline);
  return std::shared_ptr<IDetector>(clone);
}

/**
 * Create a parameterized instrument from the given base detector and
 * beamline. This version
 * avoids a cast by directly returning the Instrument pointer
 * @param base A pointer to the unparameterized version
 * @param beamline The beamline the component is a view of
 * @returns A pointer to a parameterized component
 */
std::shared_ptr<Instrument> ParComponentFactory::createInstrument(const std::shared_ptr<const Instrument> &base,
                                                                  std::shared_ptr<const BeamlineRef> const &beamline) {
  return std::make_shared<Instrument>(base, beamline);
}

/**
 * Create a parameterized component from the given base component and
 * beamline
 * SLOW VERSION as it has to check each possible type
 * @param base A pointer to the unparameterized version
 * @param beamline The beamline the component is a view of
 * @returns A pointer to a parameterized component
 */
IComponent_sptr ParComponentFactory::create(const std::shared_ptr<const IComponent> &base,
                                            std::shared_ptr<const BeamlineRef> const &beamline) {
  std::shared_ptr<const IDetector> det_sptr = std::dynamic_pointer_cast<const IDetector>(base);
  if (det_sptr) {
    return createDetector(det_sptr.get(), beamline);
  }

  std::shared_ptr<const Instrument> inst_sptr = std::dynamic_pointer_cast<const Instrument>(base);
  // @todo One of the review tasks is to take a look at the parameterized mess
  // and
  // short out this problem with different classes carrying different types of
  // pointers around
  if (inst_sptr) {
    return createInstrument(inst_sptr, beamline);
  }

  // Everything gets created on the fly. Note that the order matters here
  // @todo Really could do with a better system than this. Virtual function
  // maybe?
  const auto *sd = dynamic_cast<const StructuredDetector *>(base.get());
  if (sd)
    return std::make_shared<StructuredDetector>(sd, beamline);

  const auto *rd = dynamic_cast<const RectangularDetector *>(base.get());
  if (rd)
    return std::make_shared<RectangularDetector>(rd, beamline);

  const auto *gd = dynamic_cast<const GridDetector *>(base.get());
  if (gd)
    return std::make_shared<GridDetector>(gd, beamline);

  const auto *ac = dynamic_cast<const CompAssembly *>(base.get());
  if (ac)
    return std::make_shared<CompAssembly>(ac, beamline);
  const auto *oac = dynamic_cast<const ObjCompAssembly *>(base.get());
  if (oac)
    return std::make_shared<ObjCompAssembly>(oac, beamline);

  // A component with a shape, which is a view
  if (dynamic_cast<const IObjComponent *>(base.get()))
    return std::make_shared<ObjComponentView>(beamline, base->index());
  // Must be a generic component, which is a view
  if (base)
    return std::make_shared<ComponentView>(beamline, base->index());

  return IComponent_sptr();
}

std::shared_ptr<IComponent> makeComponentView(std::shared_ptr<const BeamlineRef> const &beamline, size_t const index) {
  if (!beamline->legacyInstrument) {
    // A component with a shape of its own, rather than the one every shapeless component holds, is an ObjComponent
    auto const &componentInfo = *beamline->componentInfo;
    auto const type = componentInfo.componentType(index);
    bool const hasShape =
        !componentInfo.isDetector(index) &&
        (type == Beamline::ComponentType::Infinite ||
         (type == Beamline::ComponentType::Generic && componentInfo.sharedShape(index) != ComponentInfo::noShape()));
    if (hasShape) {
      return std::make_shared<ObjComponentView>(beamline, index);
    }
    return std::make_shared<ComponentView>(beamline, index);
  }
  auto const *const base = beamline->legacyInstrument->legacyComponent(index);
  // Sharing ownership of the legacy tree, so that a legacy component made from it cannot outlive it
  return ParComponentFactory::create(std::shared_ptr<const IComponent>(beamline->legacyInstrument, base), beamline);
}
} // namespace Mantid::Geometry
