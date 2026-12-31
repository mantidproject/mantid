// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2007 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once
//------------------------------------------------------------------------------
// Includes
//------------------------------------------------------------------------------
#include "MantidGeometry/DllConfig.h"
#ifndef Q_MOC_RUN
#include <memory>
#endif
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace Mantid {
namespace Geometry {
struct BeamlineRef;
class IComponent;
class IDetector;
class Detector;
class Instrument;

/**
  @brief A Factory for creating Parameterized component
  from their respective non-parameterized objects.
  @author Nicholas Draper, ISIS RAL
  @date 20/10/2009
*/
class MANTID_GEOMETRY_DLL ParComponentFactory {
public:
  /// Create a parameterized detector from the given base component, as a view of the given beamline
  static std::shared_ptr<IDetector> createDetector(const IDetector *base,
                                                   std::shared_ptr<const BeamlineRef> const &beamline);

  /// Create a parameterized instrument from the given base, as a view of the given beamline
  static std::shared_ptr<Instrument> createInstrument(const std::shared_ptr<const Instrument> &base,
                                                      std::shared_ptr<const BeamlineRef> const &beamline);
  /// Create a parameterized component from the given base component, as a view of the given beamline
  static std::shared_ptr<IComponent> create(const std::shared_ptr<const IComponent> &base,
                                            std::shared_ptr<const BeamlineRef> const &beamline);
};

/** The component at an index of a beamline, of whichever kind ParComponentFactory makes for it: a view, or a legacy
 * component made from the beamline's legacy tree. A beamline with no legacy tree gives a Component view.
 */
MANTID_GEOMETRY_DLL std::shared_ptr<IComponent> makeComponentView(std::shared_ptr<const BeamlineRef> const &beamline,
                                                                  size_t index);

} // Namespace Geometry
} // Namespace Mantid
