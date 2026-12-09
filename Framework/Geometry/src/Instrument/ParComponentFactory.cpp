// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/ParComponentFactory.h"
#include "MantidBeamline/ComponentType.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineRef.h"
#include "MantidGeometry/Instrument/CompAssembly.h"
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/GridDetectorPixel.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/RectangularDetector.h"
#include "MantidGeometry/Instrument/StructuredDetector.h"

#include <stdexcept>

namespace Mantid::Geometry {

std::shared_ptr<IDetector> makeDetectorView(std::shared_ptr<BeamlineRef> const &beamline, std::size_t const index) {
  auto const &info = *beamline->componentInfo;
  if (!info.isDetector(index)) {
    throw std::invalid_argument("makeDetectorView: component " + info.name(index) + " is not a detector");
  }
  // The pixels of a grid bank are held in its columns, and in layers of columns for a 3D grid
  auto node = index;
  for (int level = 0; level < 3 && info.hasParent(node); ++level) {
    node = info.parent(node);
    auto const type = info.componentType(node);
    if (type == Beamline::ComponentType::Grid || type == Beamline::ComponentType::Rectangular) {
      return std::make_shared<GridDetectorPixel>(beamline, index);
    }
    if (type != Beamline::ComponentType::Unstructured) {
      break;
    }
  }
  return std::make_shared<Detector>(beamline, index);
}

std::shared_ptr<IComponent> makeComponentView(std::shared_ptr<BeamlineRef> const &beamline, std::size_t const index) {
  auto const &info = *beamline->componentInfo;
  if (index == info.root()) {
    return std::make_shared<Instrument>(beamline);
  }
  if (info.isDetector(index)) {
    return makeDetectorView(beamline, index);
  }
  switch (info.componentType(index)) {
  case Beamline::ComponentType::Unstructured:
    // An assembly with no outline holds no shape
    if (info.sharedShape(index)) {
      return std::make_shared<CompAssembly>(beamline, index);
    }
    return std::make_shared<ObjCompAssembly>(beamline, index);
  case Beamline::ComponentType::OutlineComposite:
    return std::make_shared<ObjCompAssembly>(beamline, index);
  case Beamline::ComponentType::Rectangular:
    return std::make_shared<RectangularDetector>(beamline, index);
  case Beamline::ComponentType::Grid:
    return std::make_shared<GridDetector>(beamline, index);
  case Beamline::ComponentType::Structured:
    return std::make_shared<StructuredDetector>(beamline, index);
  case Beamline::ComponentType::Generic:
    // Only a component made without a shape holds noShape()
    if (info.sharedShape(index) == ComponentInfo::noShape()) {
      return std::make_shared<Component>(beamline, index);
    }
    return std::make_shared<ObjComponent>(beamline, index);
  case Beamline::ComponentType::Infinite:
    return std::make_shared<ObjComponent>(beamline, index);
  default:
    throw std::invalid_argument("makeComponentView: component " + info.name(index) + " has an unexpected type");
  }
}

} // namespace Mantid::Geometry
