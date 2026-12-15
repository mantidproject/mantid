// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/IComponent.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidKernel/V3D.h"

namespace Mantid {
namespace Geometry {

// Forward declaration

/** GridrDetectorPixel: a sub-class of Detector
that is one pixel inside a GridDetector.

The position of the pixel is calculated on the fly from the row/column/plane
of the pixel and the size of the parent (which is parametrized).

@date 2018-09-28
*/
class MANTID_GEOMETRY_DLL GridDetectorPixel : public Detector {
public:
  /// A string representation of the component type
  virtual std::string type() const override { return "GridDetectorPixel"; }

  /// A view of the pixel at the given component index of the beamline
  GridDetectorPixel(std::shared_ptr<BeamlineRef> beamline, std::size_t index);

  Component *clone() const override { return new GridDetectorPixel(beamline(), index()); }
};

} // namespace Geometry
} // namespace Mantid
