// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"

#include <cstddef>
#include <memory>

namespace Mantid {
namespace Geometry {
struct BeamlineRef;
class IComponent;
class IDetector;

/// A view of the component at `index` of the beamline, of the class its component type calls for
MANTID_GEOMETRY_DLL std::shared_ptr<IComponent> makeComponentView(std::shared_ptr<BeamlineRef> const &beamline,
                                                                  std::size_t index);

/// A view of the detector at component index `index` of the beamline
MANTID_GEOMETRY_DLL std::shared_ptr<IDetector> makeDetectorView(std::shared_ptr<BeamlineRef> const &beamline,
                                                                std::size_t index);

} // Namespace Geometry
} // Namespace Mantid
