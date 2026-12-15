// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidBeamline/DetectorInfo.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidKernel/EigenConversionHelpers.h"
#include "MantidKernel/Logger.h"

namespace Mantid::Geometry {
namespace {
// static logger object
Kernel::Logger g_log("Detector");
} // namespace

using Kernel::V3D;

Detector::Detector(std::shared_ptr<BeamlineRef> beamline, std::size_t index)
    : IDetector(), ObjComponent(std::move(beamline), index) {}

/** Gets the detector id
 *  @returns the detector id
 */
detid_t Detector::getID() const { return Component::detectorInfo().detectorIDs()[index()]; }

/// Get the distance between the detector and another component
///@param comp :: The other component
///@return The distance
double Detector::getDistance(const IComponent &comp) const { return ObjComponent::getDistance(comp); }

/// Get the twotheta angle between the detector and an observer
///@param observer :: The observer position
///@param axis :: The axis
///@return The angle
double Detector::getTwoTheta(const V3D &observer, const V3D &axis) const {
  const V3D sampleDetVec = this->getPos() - observer;
  return sampleDetVec.angle(axis);
}

/**
Get the two theata angle signed according the quadrant
@param observer :: The observer position
@param axis :: The axis
@param instrumentUp :: instrument up direction.
@return The angle
*/
double Detector::getSignedTwoTheta(const V3D &observer, const V3D &axis, const V3D &instrumentUp) const {
  const V3D sampleDetVec = this->getPos() - observer;
  double angle = sampleDetVec.angle(axis);

  V3D cross = axis.cross_prod(sampleDetVec);
  V3D normToSurface = axis.cross_prod(instrumentUp);
  if (normToSurface.scalar_prod(cross) < 0) {
    angle *= -1;
  }
  return angle;
}

/** Get the phi angle between the detector with reference to the origin
 * This function will not be supported in Instrument-2.0 due to its ambiguity.
 * DO NOT USE IN NEW CODE
 * @return The angle
 */
double Detector::getPhi() const {
  const Kernel::V3D pos = this->getPos();
  return std::atan2(pos[1], pos[0]);
}

/**
 * Calculate the phi angle between detector and beam, and then offset.
 * @param offset in radians
 * @return offset phi angle in radians.
 */
double Detector::getPhiOffset(const double &offset) const {
  double avgPos = getPhi();
  return avgPos < 0 ? -(offset + avgPos) : offset - avgPos;
}

/** returns the detector's topology, namely, the meaning of the detector's
 * angular measurements.
 *     It is different in cartesian and cylindrical (surrounding the beam)
 * coordinate system
 */
det_topology Detector::getTopology(V3D &center) const {
  center = this->getPos();
  return rect;
}

const DetectorInfo &Detector::detectorInfo() const { return Component::detectorInfo(); }

} // namespace Mantid::Geometry
