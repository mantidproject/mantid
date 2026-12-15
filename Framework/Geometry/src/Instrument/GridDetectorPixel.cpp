// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/GridDetectorPixel.h"

#include <utility>

namespace Mantid::Geometry {

GridDetectorPixel::GridDetectorPixel(std::shared_ptr<BeamlineRef> beamline, std::size_t index)
    : Detector(std::move(beamline), index) {}

} // namespace Mantid::Geometry
