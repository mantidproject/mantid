// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/Run.h"
#include "MantidDataObjects/TableWorkspace.h"
#include "MantidKernel/V3D.h"
#include "MantidMDAlgorithms/MDTransfQ3D.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Mantid {
namespace MDAlgorithms {

/** Elastic Q3D transformation that corrects the incoming and outgoing neutron
 * directions for gravity, event by event, as a function of wavelength. ConvertToMD
 * uses it for QDimensions=Q3D with GravityCorrection; it is not registered with
 * MDTransfFactory.
 *
 * A neutron follows a parabola in the vertical plane, y = s t - kg (1 + t^2) s^2,
 * with s the horizontal distance, t the slope at s = 0 and
 * kg = g m_n^2 lambda^2 / (2 h^2): the horizontal speed is v / sqrt(1 + t^2).
 * For a segment of horizontal length L at a small slope, the slope at its start
 * is the chord slope + kg L and at its end the chord slope - kg L. The incoming
 * leg is the parabola through the two beam-defining slits, with its curvature
 * taken at the beam elevation; the outgoing leg is the parabola from the sample
 * to the pixel, solved exactly (outgoingSlope).
 *
 * Geometry is taken from the run logs (instrument-neutral names):
 *  - gravity_slit_near_distance (m, optional): near slit to sample, X1
 *  - gravity_slit_far_distance (m, optional): far slit to sample, X2 > X1.
 *    Give both or neither; without them the incoming leg is the straight
 *    nominal beam and only the outgoing leg is corrected
 *  - gravity_beam_elevation (rad, optional, default 0): tilt of the nominal
 *    incident beam (lab +z) from true horizontal; negative = descending
 *    ("reflection up"). Lab x is taken as truly horizontal, so true vertical
 *    is (0, cos e, sin e)
 *  - gravity_surface_normal (optional, "x,y,z"): normal of the sample surface
 *    in the sample frame, rotated into the lab by the goniometer. The surface
 *    passes through the sample position. Without it the sample is treated as
 *    bulk, with no reflecting surface
 *
 * Both legs are taken at the point where the incoming parabola meets the sample
 * surface: the incoming angle there, and the outgoing chord from there to the
 * pixel. On a horizontal surface that point is upstream of the sample centre
 * (Campbell et al. 2011, Eqs. 3-4 with the 2015 erratum). On a surface that
 * contains true vertical, and for a bulk sample, it is below the centre, since
 * gravity does not bend the horizontal path.
 *
 * Elastic mode only; Lorentz corrections are not supported.
 */
class MANTID_MDALGORITHMS_DLL MDTransfQ3DGravity : public MDTransfQ3D {
public:
  /// The angle and impact point of the incoming leg at the sample
  struct IncomingLeg {
    /// signed slope (tan) of the neutron path relative to true horizontal
    double tanTheta;
    /// signed horizontal position, along the direction of travel, where the
    /// path meets the sample surface; negative = upstream of the sample centre
    double impact;
    /// signed height of that point above the sample centre
    double height;
    /// false if the path never meets the sample plane
    bool valid;
  };

  /// Per-pixel geometry relative to true vertical
  struct PixelGeometry {
    double tanE;      ///< tan of the pixel elevation above true horizontal
    double L2h;       ///< horizontal sample-pixel distance (m)
    double L2v;       ///< vertical sample-pixel distance (m)
    double hDotHi;    ///< dot product of the pixel and incident horizontal directions
    Kernel::V3D hHat; ///< unit horizontal direction from the sample to the pixel
  };

  /// The geometry read from the gravity_* run logs
  struct RunParameters {
    double x1{0.}, x2{0.};              ///< slit distances, 0 without slits
    std::optional<double> surfaceSlope; ///< none for a bulk sample or a surface containing true vertical
    double tanEi{0.};                   ///< tan of the beam elevation
    Kernel::V3D up{0., 1., 0.};         ///< true vertical in the lab frame
    Kernel::V3D hHatI{0., 0., 1.};      ///< incident horizontal direction in the lab frame
  };

  MDTransfQ3DGravity();
  const std::string transfID() const override;
  std::vector<std::string> getEmodes() const override;
  MDTransfInterface *clone() const override { return new MDTransfQ3DGravity(*this); }
  void initialize(const MDWSDescription &ConvParams) override;
  bool calcYDepCoordinates(std::vector<coord_t> &Coord, size_t i) override;
  bool calcMatrixCoord(const double &k0, std::vector<coord_t> &Coord, double &s, double &err) const override;
  std::vector<double> getExtremumPoints(const double xMin, const double xMax, size_t det_num) const override;

  /** Incoming leg through two slits at horizontal distances x1 < x2 upstream of
   * the sample, on a straight line of slope tanBeam through the sample centre,
   * with the slope taken at the point where the parabola meets the sample surface.
   * surfaceSlope is the slope of the surface along the incident horizontal
   * direction (0 = horizontal); none for a surface containing true vertical, or
   * a bulk sample, which the path meets at the sample centre's horizontal position.
   * curvature is the full s^2 coefficient of the path, y = c0 + c1 s - curvature s^2:
   * kg (1 + tanBeam^2) with kg = g / (2 v^2), the curvature at the beam slope. It
   * is not the kg that outgoingSlope takes, which applies the slope factor itself.
   * Invalid if the path never meets the surface, or meets it only upstream of the near slit. */
  static IncomingLeg incomingLeg(double curvature, double tanBeam, double x1, double x2,
                                 std::optional<double> surfaceSlope = 0.);

  /** Slope at its start of the path that reaches a point rise above its start over
   * horizontalLength, for y = t s - kg (1 + t^2) s^2 with kg = g / (2 v^2); none if
   * no such path exists. */
  static std::optional<double> outgoingSlope(double kg, double rise, double horizontalLength);

  /// Read and check the gravity_* logs; throws std::invalid_argument if they are not usable
  static RunParameters parseRunParameters(const API::Run &run);

  /** Throw std::invalid_argument if the run logs or the detector table from
   * PreprocessDetectorsToMD cannot be gravity corrected. ConvertToMD calls it
   * before it changes the output workspace or its file. */
  static void checkInputs(const API::Run &run, const DataObjects::TableWorkspace &detectors);

  /// lab-frame Q (ki - kf, before the convention sign) for one event; false if
  /// the neutron path never meets the sample plane or Q is not finite
  bool calcLabQ(double k0, double kg, const PixelGeometry &pix, double &qx, double &qy, double &qz) const;

private:
  /// unit vector (hHat + tanT * up) / sqrt(1 + tanT^2)
  Kernel::V3D direction(const Kernel::V3D &hHat, double tanT) const;
  void readRunParameters(const MDWSDescription &ConvParams);
  void buildPixelGeometry(const MDWSDescription &ConvParams);

  // run constants
  double m_x1, m_x2;
  std::optional<double> m_surfaceSlope;
  double m_tanEi;
  Kernel::V3D m_up;
  Kernel::V3D m_hHatI;

  // per-pixel constants, shared read-only between clones
  std::shared_ptr<const std::vector<PixelGeometry>> m_pixels;
  // the pixel loaded by calcYDepCoordinates
  PixelGeometry m_pix;
};

} // namespace MDAlgorithms
} // namespace Mantid
