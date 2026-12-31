// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidMDAlgorithms/MDTransfQ3DGravity.h"
#include "MantidAPI/Run.h"
#include "MantidDataObjects/TableWorkspace.h"
#include "MantidGeometry/MDGeometry/MDTypes.h"
#include "MantidKernel/DeltaEMode.h"
#include "MantidKernel/Matrix.h"
#include "MantidKernel/PhysicalConstants.h"
#include "MantidKernel/StringTokenizer.h"
#include "MantidKernel/V3D.h"
#include "MantidMDAlgorithms/MDTransfQ3D.h"
#include "MantidMDAlgorithms/MDWSDescription.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Mantid::MDAlgorithms {

// Not registered with MDTransfFactory: ConvertToMD uses it for QDimensions=Q3D
// with GravityCorrection, through MDWSDescription::createQTransformation.
const std::string MDTransfQ3DGravity::transfID() const { return "Q3DGravity"; }

namespace {
const std::string NEAR_SLIT("gravity_slit_near_distance");
const std::string FAR_SLIT("gravity_slit_far_distance");
const std::string BEAM_ELEVATION("gravity_beam_elevation");
const std::string SURFACE_NORMAL("gravity_surface_normal");
/// g m_n^2 / (2 hbar^2) in m^-1 A^-2: kg = g / (2 v^2) with v = hbar k0 / m_n, so kg (m^-1) =
/// GRAVITY_CONSTANT / k0^2 with k0 in 1/A (the 1e-20 converts A^2 to m^2)
constexpr double GRAVITY_CONSTANT = PhysicalConstants::g * PhysicalConstants::NeutronMass *
                                    PhysicalConstants::NeutronMass /
                                    (2. * PhysicalConstants::h_bar * PhysicalConstants::h_bar) * 1e-20;
/// a surface normal with a smaller vertical component (as a fraction of its length) has a surface
/// containing true vertical
constexpr double SURFACE_VERTICAL_TOLERANCE = 1e-12;
/// kg step (m^-1) for the derivative in getExtremumPoints, well inside the linear regime
constexpr double KG_STEP = 1e-6;
/// relative rounding allowed on an impact point at the near slit
constexpr double NEAR_SLIT_TOLERANCE = 1e-9;

double requiredLog(const API::Run &run, const std::string &name) {
  if (!run.hasProperty(name))
    throw std::invalid_argument("GravityCorrection needs the run log " + name);
  const double value = run.getPropertyAsSingleValue(name);
  if (!std::isfinite(value))
    throw std::invalid_argument("GravityCorrection: the run log " + name + " is not a finite number");
  return value;
}

/// a vector log written as "x,y,z"
Kernel::V3D vectorLog(const API::Run &run, const std::string &name) {
  const std::string text = run.getProperty(name)->value();
  // empty fields are kept, so that "0,,1,0" is refused rather than read as 0,1,0
  const Kernel::StringTokenizer tokens(text, ",", Kernel::StringTokenizer::TOK_TRIM);
  std::array<double, 3> values{};
  bool ok = tokens.count() == values.size();
  for (size_t i = 0; ok && i < values.size(); ++i) {
    try {
      size_t used{0};
      values[i] = std::stod(tokens[i], &used);
      ok = used == tokens[i].size() && std::isfinite(values[i]);
    } catch (const std::logic_error &) {
      ok = false;
    }
  }
  if (!ok)
    throw std::invalid_argument("GravityCorrection: the run log " + name + " must be three numbers x,y,z, not '" +
                                text + "'");
  return {values[0], values[1], values[2]};
}
/// without an instrument PreprocessDetectorsToMD puts every spectrum 1 m along the beam; the drop
/// depends on the real distances, so placeholders are not corrected
void checkDetectorTable(const DataObjects::TableWorkspace &detectors) {
  const auto logs = detectors.getLogs();
  if (logs->hasProperty("FakeDetectors") && logs->getPropertyValueAsType<bool>("FakeDetectors"))
    throw std::invalid_argument("GravityCorrection needs the detector positions of an instrument");
}
} // namespace

MDTransfQ3DGravity::MDTransfQ3DGravity()
    : MDTransfQ3D(), m_x1(0.), m_x2(0.), m_surfaceSlope(), m_tanEi(0.), m_up(0., 1., 0.), m_hHatI(0., 0., 1.),
      m_pix{.tanE = 0., .L2h = 0., .L2v = 0., .hDotHi = 0., .hHat = Kernel::V3D()} {}

std::vector<std::string> MDTransfQ3DGravity::getEmodes() const {
  return {Kernel::DeltaEMode::asString(Kernel::DeltaEMode::Elastic)};
}

MDTransfQ3DGravity::IncomingLeg MDTransfQ3DGravity::incomingLeg(const double curvature, const double tanBeam,
                                                                const double x1, const double x2,
                                                                const std::optional<double> surfaceSlope) {
  // The parabola y = c0 + c1 s - curvature s^2 (s horizontal along the direction of
  // travel, sample centre at s = 0) through the slit centres (-x1, -x1 tanBeam)
  // and (-x2, -x2 tanBeam) has c1 = tanBeam - curvature (x1 + x2) and c0 = -curvature x1 x2.
  const double c1 = tanBeam - curvature * (x1 + x2);
  const double c0 = -curvature * x1 * x2;
  // the horizontal path is straight, so it meets a surface containing true vertical at s = 0
  if (!surfaceSlope)
    return {.tanTheta = c1, .impact = 0., .height = c0, .valid = true};
  // without gravity the path is the straight line through the sample centre
  if (c0 == 0.)
    return {.tanTheta = c1, .impact = 0., .height = 0., .valid = true};
  // the surface is y = surfaceSlope s, so c0 + b s - curvature s^2 = 0 with b = c1 - surfaceSlope
  const double b = c1 - *surfaceSlope;
  const double discriminant = b * b + 4. * curvature * c0;
  if (discriminant < 0.)
    return {.tanTheta = c1, .impact = 0., .height = 0., .valid = false};
  // root nearest the sample centre, in a form that is stable as curvature -> 0. The roots multiply to
  // -c0 / curvature > 0, so both are upstream or both downstream
  const double impact = -2. * c0 / (b + std::copysign(std::sqrt(discriminant), b));
  // a path that meets the surface only before the near slit never reaches the sample; a level beam
  // on a horizontal surface meets it exactly at the near slit
  if (impact < -x1 * (1. + NEAR_SLIT_TOLERANCE))
    return {.tanTheta = c1, .impact = impact, .height = 0., .valid = false};
  return {.tanTheta = c1 - 2. * curvature * impact, .impact = impact, .height = *surfaceSlope * impact, .valid = true};
}

std::optional<double> MDTransfQ3DGravity::outgoingSlope(const double kg, const double rise,
                                                        const double horizontalLength) {
  // The path y = t s - kg (1 + t^2) s^2 reaches (horizontalLength, rise) when
  // kg L^2 t^2 - L t + rise + kg L^2 = 0. The root that goes to the chord slope as kg -> 0, in a form
  // that is stable there, is
  const double discriminant = 1. - 4. * kg * (rise + kg * horizontalLength * horizontalLength);
  if (discriminant < 0.)
    return std::nullopt;
  return 2. * (rise / horizontalLength + kg * horizontalLength) / (1. + std::sqrt(discriminant));
}

void MDTransfQ3DGravity::initialize(const MDWSDescription &ConvParams) {
  if (ConvParams.getEMode() != Kernel::DeltaEMode::Elastic)
    throw std::invalid_argument("GravityCorrection supports the Elastic dEAnalysisMode only");
  if (ConvParams.isLorentsCorrections())
    throw std::invalid_argument("GravityCorrection cannot be combined with LorentzCorrection");
  MDTransfQ3D::initialize(ConvParams);
  readRunParameters(ConvParams);
  buildPixelGeometry(ConvParams);
}

MDTransfQ3DGravity::RunParameters MDTransfQ3DGravity::parseRunParameters(const API::Run &run) {
  RunParameters out;
  // without slits the incoming leg is the straight nominal beam: x1 = x2 = 0 puts the parabola's
  // vertex at the sample centre with the beam slope, so only the outgoing leg is corrected
  const bool hasNear = run.hasProperty(NEAR_SLIT), hasFar = run.hasProperty(FAR_SLIT);
  if (hasNear != hasFar)
    throw std::invalid_argument("GravityCorrection needs both " + NEAR_SLIT + " and " + FAR_SLIT + ", or neither");
  if (hasNear) {
    out.x1 = requiredLog(run, NEAR_SLIT);
    out.x2 = requiredLog(run, FAR_SLIT);
    if (out.x1 <= 0.)
      throw std::invalid_argument("GravityCorrection: " + NEAR_SLIT + " must be positive");
    if (out.x2 <= out.x1)
      throw std::invalid_argument("GravityCorrection: " + FAR_SLIT + " must be larger than " + NEAR_SLIT);
  }

  // the beam is lab +z; true vertical lies in the lab y-z plane, tilted from lab y by the beam elevation
  const double elevation = run.hasProperty(BEAM_ELEVATION) ? requiredLog(run, BEAM_ELEVATION) : 0.;
  if (std::abs(elevation) >= M_PI_2)
    throw std::invalid_argument("GravityCorrection: " + BEAM_ELEVATION + " must be within (-pi/2, pi/2) rad");
  out.up = Kernel::V3D(0., std::cos(elevation), std::sin(elevation));
  out.hHatI = Kernel::V3D(0., -std::sin(elevation), std::cos(elevation));
  out.tanEi = std::tan(elevation);

  if (run.hasProperty(SURFACE_NORMAL)) {
    Kernel::V3D normal = vectorLog(run, SURFACE_NORMAL);
    // only the direction matters: scale by the largest component so that the norm neither
    // overflows nor underflows
    const double largest = std::max({std::abs(normal.X()), std::abs(normal.Y()), std::abs(normal.Z())});
    if (largest == 0.)
      throw std::invalid_argument("GravityCorrection: " + SURFACE_NORMAL + " must not be zero");
    normal /= largest;
    // sample frame to lab frame
    normal = run.getGoniometerMatrix() * normal;
    const double length = normal.norm();
    // the incoming path lies in the plane of true vertical and the incident horizontal
    // direction, so only the normal's components along those two matter
    const double vertical = normal.scalar_prod(out.up) / length;
    const double along = normal.scalar_prod(out.hHatI) / length;
    if (std::abs(vertical) > SURFACE_VERTICAL_TOLERANCE)
      out.surfaceSlope = -along / vertical;
  }
  return out;
}

void MDTransfQ3DGravity::checkInputs(const API::Run &run, const DataObjects::TableWorkspace &detectors) {
  checkDetectorTable(detectors);
  parseRunParameters(run);
}

void MDTransfQ3DGravity::readRunParameters(const MDWSDescription &ConvParams) {
  const auto inWS = ConvParams.getInWS();
  if (!inWS)
    throw std::runtime_error("GravityCorrection: no input workspace in the target workspace description");
  if (!ConvParams.m_PreprDetTable)
    throw std::runtime_error("GravityCorrection: no preprocessed detector table in the target workspace description");
  checkDetectorTable(*ConvParams.m_PreprDetTable);
  const RunParameters parameters = parseRunParameters(inWS->run());
  m_x1 = parameters.x1;
  m_x2 = parameters.x2;
  m_surfaceSlope = parameters.surfaceSlope;
  m_tanEi = parameters.tanEi;
  m_up = parameters.up;
  m_hHatI = parameters.hHatI;
}

void MDTransfQ3DGravity::buildPixelGeometry(const MDWSDescription &ConvParams) {
  const auto &directions = ConvParams.m_PreprDetTable->getColVector<Kernel::V3D>("DetDirections");
  const auto &l2 = ConvParams.m_PreprDetTable->getColVector<double>("L2");
  auto pixels = std::make_shared<std::vector<PixelGeometry>>(directions.size());
  for (size_t i = 0; i < directions.size(); ++i) {
    const Kernel::V3D &dir = directions[i];
    const double vertical = dir.scalar_prod(m_up);
    Kernel::V3D horizontal = dir - m_up * vertical;
    const double horizontalNorm = horizontal.norm();
    auto &pix = (*pixels)[i];
    if (horizontalNorm == 0.) {
      // monitors or masked spectra have no direction; a vertical pixel cannot be
      // split into a horizontal direction and a slope
      pix = {.tanE = 0., .L2h = 0., .L2v = l2[i] * vertical, .hDotHi = 0., .hHat = Kernel::V3D()};
      continue;
    }
    horizontal /= horizontalNorm;
    pix = {.tanE = vertical / horizontalNorm,
           .L2h = l2[i] * horizontalNorm,
           .L2v = l2[i] * vertical,
           .hDotHi = horizontal.scalar_prod(m_hHatI),
           .hHat = horizontal};
  }
  m_pixels = std::move(pixels);
}

bool MDTransfQ3DGravity::calcYDepCoordinates(std::vector<coord_t> &Coord, size_t i) {
  m_pix = (*m_pixels)[i];
  return MDTransfQ3D::calcYDepCoordinates(Coord, i);
}

Kernel::V3D MDTransfQ3DGravity::direction(const Kernel::V3D &hHat, const double tanT) const {
  return (hHat + m_up * tanT) / std::sqrt(1. + tanT * tanT);
}

bool MDTransfQ3DGravity::calcLabQ(const double k0, const double kg, const PixelGeometry &pix, double &qx, double &qy,
                                  double &qz) const {
  // The horizontal speed is v cos(theta), so a path of slope tan(theta) curves by kg (1 + tan^2 theta)
  // per horizontal distance squared. The incoming path stays within kg (X1 + X2) of the nominal beam,
  // so its curvature is taken at the beam elevation, which is exact to first order in kg.
  const auto incoming = incomingLeg(kg * (1. + m_tanEi * m_tanEi), m_tanEi, m_x1, m_x2, m_surfaceSlope);
  if (!incoming.valid)
    return false;
  const Kernel::V3D ki = direction(m_hHatI, incoming.tanTheta);

  // outgoing path from the impact point to the pixel
  const double s = incoming.impact;
  const double horizontalLength = std::sqrt(pix.L2h * pix.L2h - 2. * s * pix.L2h * pix.hDotHi + s * s);
  if (horizontalLength == 0.)
    return false;
  const Kernel::V3D hHat = (pix.hHat * pix.L2h - m_hHatI * s) / horizontalLength;
  const auto tanF = outgoingSlope(kg, pix.L2v - incoming.height, horizontalLength);
  if (!tanF)
    return false;
  const Kernel::V3D kf = direction(hHat, *tanF);

  qx = k0 * (ki.X() - kf.X());
  qy = k0 * (ki.Y() - kf.Y());
  qz = k0 * (ki.Z() - kf.Z());
  // at absurdly small momentum the squared drop overflows and the directions become NaN
  return std::isfinite(qx) && std::isfinite(qy) && std::isfinite(qz);
}

bool MDTransfQ3DGravity::calcMatrixCoord(const double &k0, std::vector<coord_t> &Coord, [[maybe_unused]] double &s,
                                         [[maybe_unused]] double &err) const {
  // the drop diverges as k0 goes to zero; reject it rather than produce NaN coordinates
  if (!(k0 > 0.))
    return false;
  const double kg = GRAVITY_CONSTANT / (k0 * k0);
  if (!std::isfinite(kg))
    return false;
  double qx, qy, qz;
  if (!calcLabQ(k0, kg, m_pix, qx, qy, qz))
    return false;
  if (convention == "Crystallography") {
    qx = -qx;
    qy = -qy;
    qz = -qz;
  }
  return calcMatrixCoord3D(qx, qy, qz, Coord);
}

/** Within a pixel each output coordinate behaves as c(k) = a k + b / k, where
 * b / k is the gravity term. Besides the band edges, return the stationary
 * points k = sqrt(b / a) that fall inside the band. The edges may come in
 * either order: wavelength converts to momentum in descending order. */
std::vector<double> MDTransfQ3DGravity::getExtremumPoints(const double xMin, const double xMax, size_t det_num) const {
  std::vector<double> points{xMin, xMax};
  const double kLow = std::min(xMin, xMax), kHigh = std::max(xMin, xMax);
  const auto &pix = (*m_pixels)[det_num];
  const double sign = (convention == "Crystallography") ? -1. : 1.;
  auto rotatedUnitQ = [&](const double kg, std::array<double, 3> &c) {
    double qx, qy, qz;
    if (!calcLabQ(1., kg, pix, qx, qy, qz))
      return false;
    for (size_t i = 0; i < 3; ++i)
      c[i] = sign * (m_RotMat[3 * i] * qx + m_RotMat[3 * i + 1] * qy + m_RotMat[3 * i + 2] * qz);
    return true;
  };
  std::array<double, 3> a{}, aDelta{};
  if (!rotatedUnitQ(0., a) || !rotatedUnitQ(KG_STEP, aDelta))
    return points;
  for (size_t i = 0; i < 3; ++i) {
    const double b = GRAVITY_CONSTANT * (aDelta[i] - a[i]) / KG_STEP;
    if (a[i] != 0. && b / a[i] > 0.) {
      const double k = std::sqrt(b / a[i]);
      if (k > kLow && k < kHigh)
        points.emplace_back(k);
    }
  }
  return points;
}

} // namespace Mantid::MDAlgorithms
