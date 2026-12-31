// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/DllConfig.h"

#include <memory>

namespace Mantid {
namespace Geometry {
class ComponentInfo;
class DetectorInfo;
class InstrumentMetadata;
class Instrument;

/** BeamlineRef : an instrument as Instrument 2.0 holds it.

  The ComponentInfo and DetectorInfo are cross-linked, so they are always held together. Both share one parameter
  store. The metadata is null if none was given. Made by makeBeamlineRef, the two pointers share one owner, so
  holding either keeps both alive.

  Views of the beamline (Component and its subclasses) may write to it only if it is writable. A beamline shared by
  several owners, such as the cached base beamline of an instrument, is not.
 */
struct MANTID_GEOMETRY_DLL BeamlineRef {
  std::shared_ptr<const ComponentInfo> componentInfo;
  std::shared_ptr<const DetectorInfo> detectorInfo;
  std::shared_ptr<const InstrumentMetadata> metadata;
  /// Whether views of this beamline may write to it
  bool writable{false};
  /// The base beamline this one was cloned from, such as a workspace's from its instrument's; null for a base
  std::shared_ptr<const BeamlineRef> base{};
  /// Transitional, until every component class is a view: the base instrument whose legacy tree holds the components
  /// of classes not yet converted. Null for a beamline with no legacy tree.
  std::shared_ptr<const Instrument> legacyInstrument{};

  /// The ComponentInfo, for writing. Throws std::logic_error if the beamline is not writable.
  ComponentInfo &mutableComponentInfo() const;
  /// The DetectorInfo, for writing. Throws std::logic_error if the beamline is not writable.
  DetectorInfo &mutableDetectorInfo() const;
};

/// A BeamlineRef owning a cross-linked ComponentInfo and DetectorInfo together.
MANTID_GEOMETRY_DLL BeamlineRef makeBeamlineRef(std::unique_ptr<ComponentInfo> componentInfo,
                                                std::unique_ptr<DetectorInfo> detectorInfo,
                                                std::shared_ptr<const InstrumentMetadata> metadata = nullptr);

} // namespace Geometry
} // namespace Mantid
