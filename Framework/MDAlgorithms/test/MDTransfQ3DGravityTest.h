// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/AlgorithmManager.h"
#include "MantidAPI/Run.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"
#include "MantidGeometry/Instrument/Goniometer.h"
#include "MantidKernel/DeltaEMode.h"
#include "MantidKernel/PhysicalConstants.h"
#include "MantidMDAlgorithms/MDTransfFactory.h"
#include "MantidMDAlgorithms/MDTransfQ3DGravity.h"

#include <cxxtest/TestSuite.h>

#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

using namespace Mantid::Kernel;
using namespace Mantid::MDAlgorithms;
using Mantid::coord_t;
using Mantid::API::MatrixWorkspace_sptr;
namespace PhysicalConstants = Mantid::PhysicalConstants;

namespace {
constexpr double DEG = M_PI / 180.;

/// true vertical in the lab frame for a beam along lab +z at this elevation
V3D upFor(const double elevation) { return V3D(0., std::cos(elevation), std::sin(elevation)); }

/// a vector as a gravity_surface_normal log value, at full precision
std::string vectorLog(const V3D &v) {
  std::ostringstream out;
  out << std::setprecision(17) << v.X() << "," << v.Y() << "," << v.Z();
  return out.str();
}

/// first-order incoming slope at the sample centre
double firstOrderSlope(const double kg, const double tanBeam, const double x1, const double x2) {
  return tanBeam - kg * (x1 + x2);
}

/// kg = g / (2 v^2) (m^-1) for a neutron of wavelength lambda (A)
double kgForWavelength(const double lambda, const double g = PhysicalConstants::g) {
  const double v = PhysicalConstants::h / (PhysicalConstants::NeutronMass * lambda * 1e-10);
  return g / (2. * v * v);
}

/// The incoming angle found another way, through the vertex (x0, y0) of the parabola and its
/// crossing xs of the sample plane, with its own physical constants: an independent reference.
/// Angles in degrees.
double vertexFormThetaSample(const double lambda, const double thetaIn, const double x1, const double x2) {
  const double h = 6.6260715e-34, mn = 1.67492749804e-27, g = 9.8067;
  const double v = h / (mn * lambda * 1e-10);
  const double k = g / (2. * v * v);
  const double y1 = x1 * std::tan(thetaIn * DEG);
  const double y2 = x2 * std::tan(thetaIn * DEG);
  const double x0 = (y1 - y2 + k * (x1 * x1 - x2 * x2)) / (2. * k * (x1 - x2));
  const double y0 = y2 + k * (x2 - x0) * (x2 - x0);
  const double xs = x0 - std::sqrt(y0 / k);
  return std::atan(2. * k * (x0 - xs)) / DEG;
}

MatrixWorkspace_sptr makeWorkspace() {
  auto ws = WorkspaceCreationHelper::createProcessedWorkspaceWithCylComplexInstrument(4, 10, true);
  auto &run = ws->mutableRun();
  run.addProperty("gravity_slit_near_distance", 0.135, "m", true);
  run.addProperty("gravity_slit_far_distance", 1.485, "m", true);
  run.addProperty("gravity_beam_elevation", -0.6 * DEG, "rad", true);
  return ws;
}

MDWSDescription describe(const MatrixWorkspace_sptr &ws, const DeltaEMode::Type emode = DeltaEMode::Elastic,
                         const bool lorentz = false) {
  const size_t nDims = emode == DeltaEMode::Elastic ? 3 : 4;
  MDWSDescription description(static_cast<unsigned int>(nDims));
  description.setMinMax(std::vector<double>(nDims, -100.), std::vector<double>(nDims, 100.));
  if (emode != DeltaEMode::Elastic)
    ws->mutableRun().addProperty("Ei", 13., "meV", true);
  description.buildFromMatrixWS(ws, "Q3D", DeltaEMode::asString(emode), {});
  description.setLorentsCorr(lorentz);
  description.setGravityCorr(true);
  auto preprocess = Mantid::API::AlgorithmManager::Instance().createUnmanaged("PreprocessDetectorsToMD");
  preprocess->initialize();
  preprocess->setChild(true);
  preprocess->setProperty("InputWorkspace", ws);
  preprocess->setProperty("OutputWorkspace", "PreprocessedDetectors");
  preprocess->execute();
  description.m_PreprDetTable = preprocess->getProperty("OutputWorkspace");
  return description;
}

} // namespace

class MDTransfQ3DGravityTest : public CxxTest::TestSuite {
public:
  static MDTransfQ3DGravityTest *createSuite() { return new MDTransfQ3DGravityTest(); }
  static void destroySuite(MDTransfQ3DGravityTest *suite) { delete suite; }

  void test_identity_and_modes() {
    MDTransfQ3DGravity transform;
    TS_ASSERT_EQUALS("Q3DGravity", transform.transfID());
    // not a QDimensions mode of its own: GravityCorrection selects it for Q3D
    TS_ASSERT(!MDTransfFactory::Instance().exists("Q3DGravity"));
    TS_ASSERT_EQUALS(std::vector<std::string>{"Elastic"}, transform.getEmodes());
    TS_ASSERT_EQUALS(3, transform.getNMatrixDimensions(DeltaEMode::Elastic));
    TS_ASSERT_EQUALS("Momentum", transform.inputUnitID(DeltaEMode::Elastic));
  }

  void test_description_creates_gravity_transformation_for_q3d_only() {
    TS_ASSERT(std::dynamic_pointer_cast<MDTransfQ3DGravity>(MDWSDescription::createQTransformation("Q3D", true)));
    const auto plain = MDWSDescription::createQTransformation("Q3D", false);
    TS_ASSERT(!std::dynamic_pointer_cast<MDTransfQ3DGravity>(plain));
    TS_ASSERT_EQUALS("Q3D", plain->transfID());
    TS_ASSERT_THROWS(MDWSDescription::createQTransformation("|Q|", true), const std::invalid_argument &);

    const auto description = describe(makeWorkspace());
    TS_ASSERT(description.isGravityCorrection());
    TS_ASSERT(description.isQ3DMode());
    TS_ASSERT(std::dynamic_pointer_cast<MDTransfQ3DGravity>(description.createQTransformation()));
    // ConvertToMD copies the flag from the matrix description onto the description of an existing MD workspace
    MDWSDescription copy;
    copy.setUpMissingParameters(description);
    TS_ASSERT(copy.isGravityCorrection());
  }

  void test_incoming_leg_reproduces_figaro_table() {
    const double x1 = 0.368, x2 = 2.533, theta = 0.62 * DEG;
    const std::vector<std::array<double, 3>> table{{2., 0.11, 0.6202},  {5., 0.67, 0.6213},   {10., 2.68, 0.6252},
                                                   {15., 5.96, 0.6317}, {20., 10.45, 0.6407}, {30., 22.59, 0.6661}};
    for (const auto &[lambda, xPrimeMM, thetaPrimeDeg] : table) {
      const auto leg = MDTransfQ3DGravity::incomingLeg(kgForWavelength(lambda), -std::tan(theta), x1, x2);
      TS_ASSERT(leg.valid);
      TSM_ASSERT_DELTA(std::to_string(lambda), thetaPrimeDeg, std::atan(-leg.tanTheta) / DEG, 1e-4);
      TSM_ASSERT_DELTA(std::to_string(lambda), xPrimeMM, -leg.impact * 1000., 0.006);
    }
  }

  void test_incoming_leg_matches_vertex_form() {
    // REF_L defaults: xi-reference 445 mm, xi 310 mm, s1-sample-distance 1.485 m
    const double x1 = 0.135, x2 = 1.485, thetaIn = 2.;
    const std::vector<std::pair<double, double>> expected{{3., 4.5e-6}, {6., 18.2e-6}, {9., 41.0e-6}};
    for (const auto &[lambda, dTheta] : expected) {
      const double kg = kgForWavelength(lambda, 9.8067);
      const auto leg = MDTransfQ3DGravity::incomingLeg(kg, -std::tan(thetaIn * DEG), x1, x2);
      const double correction = std::atan(-leg.tanTheta) - thetaIn * DEG;
      TS_ASSERT_DELTA(dTheta, correction, 1e-7);
      const double reference = (vertexFormThetaSample(lambda, thetaIn, x1, x2) - thetaIn) * DEG;
      TS_ASSERT_DELTA(reference, correction, 1e-9);
    }
    // first order, kg (x1 + x2), is 41.1 microradians at 9 A
    const double firstOrder = firstOrderSlope(kgForWavelength(9., 9.8067), -std::tan(thetaIn * DEG), x1, x2);
    TS_ASSERT_DELTA(41.1e-6, std::atan(-firstOrder) - thetaIn * DEG, 1e-7);
  }

  void test_first_order_within_three_percent_of_exact() {
    const double x1 = 0.368, x2 = 2.533, tanBeam = -std::tan(0.62 * DEG);
    for (double lambda = 2.; lambda <= 30.; lambda += 1.) {
      const double kg = kgForWavelength(lambda);
      const double exact = std::atan(-MDTransfQ3DGravity::incomingLeg(kg, tanBeam, x1, x2).tanTheta) - 0.62 * DEG;
      const double first = std::atan(-firstOrderSlope(kg, tanBeam, x1, x2)) - 0.62 * DEG;
      TS_ASSERT_LESS_THAN(std::abs(first - exact), 0.03 * exact);
    }
  }

  void test_path_that_never_meets_the_sample_plane_is_invalid() {
    // a path rising from the slits at exactly kg (x1 + x2) is horizontal at the sample centre, below the plane
    const double kg = kgForWavelength(17.5);
    TS_ASSERT(!MDTransfQ3DGravity::incomingLeg(kg, kg * (0.135 + 1.485), 0.135, 1.485).valid);
    TS_ASSERT(MDTransfQ3DGravity::incomingLeg(0., 0., 0.135, 1.485).valid);
  }

  void test_path_that_meets_the_sample_plane_only_before_the_near_slit_is_invalid() {
    const double kg = kgForWavelength(17.5), x1 = 0.135, x2 = 1.485;
    // rising slightly, the path is above the plane only between about -1.37 m and -0.146 m, before the near slit
    const auto rising = MDTransfQ3DGravity::incomingLeg(kg, 1e-5, x1, x2);
    TS_ASSERT(!rising.valid);
    TS_ASSERT_LESS_THAN(rising.impact, -x1);
    // descending slightly, it meets the plane after the near slit
    const auto descending = MDTransfQ3DGravity::incomingLeg(kg, -1e-5, x1, x2);
    TS_ASSERT(descending.valid);
    TS_ASSERT_LESS_THAN(-x1, descending.impact);
    // level, the parabola through the slits meets a horizontal plane at the near slit itself
    const auto level = MDTransfQ3DGravity::incomingLeg(kg, 0., x1, x2);
    TS_ASSERT(level.valid);
    TS_ASSERT_DELTA(-x1, level.impact, 1e-12);
  }

  void test_reflection_up_and_down_flip_the_correction() {
    const double kg = kgForWavelength(17.5), theta = 0.64 * DEG;
    const auto down = MDTransfQ3DGravity::incomingLeg(kg, -std::tan(theta), 0.135, 1.485);
    const auto up = MDTransfQ3DGravity::incomingLeg(kg, std::tan(theta), 0.135, 1.485);
    const double dDescending = std::atan(-down.tanTheta) - theta; // beam comes down onto the sample
    const double dAscending = std::atan(up.tanTheta) - theta;     // beam comes up from below
    TS_ASSERT_LESS_THAN(0., dDescending);
    TS_ASSERT_DELTA(-dDescending, dAscending, 0.03 * dDescending);
    // the impact point is upstream for a descending beam, downstream for an ascending one
    TS_ASSERT_LESS_THAN(down.impact, 0.);
    TS_ASSERT_LESS_THAN(0., up.impact);
  }

  void test_outgoing_slope_reaches_the_pixel_at_any_angle() {
    // a projectile launched at angle theta with speed v, and an independent kg from its speed
    const double lambda = 17.5, v = PhysicalConstants::h / (PhysicalConstants::NeutronMass * lambda * 1e-10);
    const double kg = PhysicalConstants::g / (2. * v * v), L = 2.;
    for (const double thetaDeg : {-60., -10., 0., 0.64, 10., 30., 60.}) {
      const double theta = thetaDeg * DEG;
      const double time = L / (v * std::cos(theta));
      const double rise = v * std::sin(theta) * time - 0.5 * PhysicalConstants::g * time * time;
      const auto tanF = MDTransfQ3DGravity::outgoingSlope(kg, rise, L);
      TS_ASSERT(tanF);
      if (!tanF)
        continue;
      TSM_ASSERT_DELTA(thetaDeg, std::tan(theta), *tanF, 1e-12 * (1. + std::abs(std::tan(theta))));
      // to first order it is GravitySANSHelper's line of sight, raised by kg times the squared
      // sample-pixel distance; the small-angle form uses the horizontal distance instead
      const double sansSlope = (rise + kg * (L * L + rise * rise)) / L;
      const double smallAngleSlope = rise / L + kg * L;
      TSM_ASSERT_LESS_THAN(thetaDeg, std::abs(*tanF - sansSlope), 1e-3 * kg * L * (1. + rise * rise / (L * L)));
      if (std::abs(thetaDeg) >= 10.)
        TSM_ASSERT_LESS_THAN(thetaDeg, 1e-2 * kg * L, std::abs(*tanF - smallAngleSlope));
    }
    // no gravity: the chord
    TS_ASSERT_EQUALS(0.25, *MDTransfQ3DGravity::outgoingSlope(0., 0.5, 2.));
    // no path climbs that high
    TS_ASSERT(!MDTransfQ3DGravity::outgoingSlope(1., 1., 1.));
  }

  void test_short_wavelength_limit_gives_q3d() {
    const auto description = describe(makeWorkspace());
    MDTransfQ3DGravity gravity;
    TS_ASSERT_THROWS_NOTHING(gravity.initialize(description));
    MDTransfQ3D q3d;
    q3d.initialize(description);
    const auto &directions = description.m_PreprDetTable->getColVector<V3D>("DetDirections");
    std::vector<coord_t> qGravity(3), qPlain(3);
    double signal{1.}, error{1.};
    for (size_t i = 0; i < directions.size(); ++i) {
      const bool valid = gravity.calcYDepCoordinates(qGravity, i);
      TS_ASSERT_EQUALS(valid, q3d.calcYDepCoordinates(qPlain, i));
      if (!valid)
        continue;
      // kg ~ 1.2e-5 / k0^2 m^-1: from 100 1/A the change in Q, ~ k0 kg L, is far below float rounding
      for (const double k0 : {100., 1000.}) {
        TS_ASSERT(gravity.calcMatrixCoord(k0, qGravity, signal, error));
        TS_ASSERT(q3d.calcMatrixCoord(k0, qPlain, signal, error));
        for (size_t d = 0; d < 3; ++d)
          TS_ASSERT_DELTA(qPlain[d], qGravity[d], 4 * std::numeric_limits<coord_t>::epsilon() * k0);
      }
    }
  }

  void test_zero_momentum_is_rejected() {
    const auto description = describe(makeWorkspace());
    MDTransfQ3DGravity gravity;
    gravity.initialize(description);
    std::vector<coord_t> coord(3);
    double signal{1.}, error{1.};
    TS_ASSERT(gravity.calcYDepCoordinates(coord, 0));
    TS_ASSERT(gravity.calcMatrixCoord(1., coord, signal, error));
    // at 1e-100 the drop is finite but its square overflows, and Q would be NaN
    for (const double k0 : {0., -1., std::numeric_limits<double>::quiet_NaN(), 1e-100})
      TS_ASSERT(!gravity.calcMatrixCoord(k0, coord, signal, error));
  }

  void test_zero_gravity_lab_q_matches_q3d_formula_in_double_precision() {
    const auto description = describe(makeWorkspace());
    MDTransfQ3DGravity gravity;
    gravity.initialize(description);
    const auto &directions = description.m_PreprDetTable->getColVector<V3D>("DetDirections");
    const auto &l2 = description.m_PreprDetTable->getColVector<double>("L2");
    const V3D up = upFor(-0.6 * DEG);
    for (size_t i = 0; i < directions.size(); ++i) {
      const V3D &d = directions[i];
      const double vertical = d.scalar_prod(up);
      V3D h = d - up * vertical;
      const double hn = h.norm();
      h /= hn;
      // hDotHi only enters through the footprint shift, which is zero without gravity
      const MDTransfQ3DGravity::PixelGeometry pix{vertical / hn, l2[i] * hn, l2[i] * vertical, 0., h};
      double qx, qy, qz;
      TS_ASSERT(gravity.calcLabQ(2., 0., pix, qx, qy, qz));
      TS_ASSERT_DELTA(-d.X() * 2., qx, 1e-14);
      TS_ASSERT_DELTA(-d.Y() * 2., qy, 1e-14);
      TS_ASSERT_DELTA((1. - d.Z()) * 2., qz, 1e-14);
    }
  }

  void test_outgoing_leg_starts_at_the_impact_point() {
    auto ws = makeWorkspace();
    auto &run = ws->mutableRun();
    MDTransfQ3DGravity gravity;
    double qx, qy, qz;
    run.addProperty("gravity_beam_elevation", -0.64 * DEG, "rad", true);
    run.addProperty("gravity_surface_normal", vectorLog(upFor(-0.64 * DEG)), true);
    gravity.initialize(describe(ws));
    const double kg = kgForWavelength(17.5), k0 = 2. * M_PI / 17.5;
    // the incoming curvature is taken at the beam slope
    const double tanBeam = std::tan(-0.64 * DEG);
    const auto leg = MDTransfQ3DGravity::incomingLeg(kg * (1. + tanBeam * tanBeam), tanBeam, 0.135, 1.485);
    // a pixel at twice the beam angle above the incident beam, in the scattering plane
    const double l2 = 1.362, beam = -0.64 * DEG, alpha = 0.64 * DEG;
    const V3D d(0., std::sin(alpha - beam), std::cos(alpha - beam));
    const V3D up = upFor(beam);
    const double vertical = d.scalar_prod(up);
    V3D h = d - up * vertical;
    const double hn = h.norm();
    h /= hn;
    const MDTransfQ3DGravity::PixelGeometry pix{vertical / hn, l2 * hn, l2 * vertical, 1., h};
    TS_ASSERT(gravity.calcLabQ(k0, kg, pix, qx, qy, qz));
    // outgoing path from the impact point (leg.impact along the beam's horizontal direction) to the pixel
    const double horizontal = l2 * hn - leg.impact, rise = l2 * vertical - leg.height;
    // recover tan of the outgoing direction from kf = ki - Q
    const V3D hI = (V3D(0., 0., 1.) - up * std::sin(beam)) / std::cos(beam);
    const V3D kiDir = (hI + up * leg.tanTheta) / std::sqrt(1. + leg.tanTheta * leg.tanTheta);
    const V3D kf = kiDir * k0 - V3D(qx, qy, qz);
    const double tanF = kf.scalar_prod(up) / (kf - up * kf.scalar_prod(up)).norm();
    // the path y = t s - kg (1 + t^2) s^2 leaving at that slope lands on the pixel
    TS_ASSERT_DELTA(rise, tanF * horizontal - kg * (1. + tanF * tanF) * horizontal * horizontal, 1e-13);
    // near the chord slope plus kg L, which leaves the curvature at the beam slope out
    TS_ASSERT_DELTA(rise / horizontal + kg * horizontal, tanF, 1e-3 * kg * horizontal);
    // the shift is a relative change of about impact / L2 in the chord angle
    TS_ASSERT_LESS_THAN(0., -leg.impact);
  }

  void test_without_slits_only_the_outgoing_leg_is_corrected() {
    const double kg = kgForWavelength(17.5), k0 = 2. * M_PI / 17.5, beam = -0.64 * DEG;
    // a pixel at twice the beam angle above the incident beam, in the scattering plane
    const double l2 = 1.362;
    const V3D d(0., std::sin(-2. * beam), std::cos(-2. * beam));
    const V3D up = upFor(beam);
    const double vertical = d.scalar_prod(up);
    V3D h = d - up * vertical;
    const double hn = h.norm();
    h /= hn;
    const MDTransfQ3DGravity::PixelGeometry pix{vertical / hn, l2 * hn, l2 * vertical, 1., h};
    for (const bool surface : {false, true}) {
      auto ws = makeWorkspace();
      auto &run = ws->mutableRun();
      run.removeProperty("gravity_slit_near_distance");
      run.removeProperty("gravity_slit_far_distance");
      run.addProperty("gravity_beam_elevation", beam, "rad", true);
      if (surface)
        run.addProperty("gravity_surface_normal", vectorLog(up), true);
      MDTransfQ3DGravity gravity;
      TS_ASSERT_THROWS_NOTHING(gravity.initialize(describe(ws)));
      double qx, qy, qz;
      TS_ASSERT(gravity.calcLabQ(k0, kg, pix, qx, qy, qz));
      // the incoming direction is the nominal beam, lab +z
      const V3D kf = V3D(0., 0., k0) - V3D(qx, qy, qz);
      TSM_ASSERT_DELTA(surface, k0, kf.norm(), 1e-12);
      // and the outgoing path leaves the sample centre and lands on the pixel
      const double tanF = kf.scalar_prod(up) / (kf - up * kf.scalar_prod(up)).norm();
      const double horizontal = l2 * hn;
      TSM_ASSERT_DELTA(surface, l2 * vertical, tanF * horizontal - kg * (1. + tanF * tanF) * horizontal * horizontal,
                       1e-13);
    }
  }

  void test_vertical_surface_is_met_below_the_centre() {
    const double kg = kgForWavelength(17.5), x1 = 0.135, x2 = 1.485;
    for (const double tanBeam : {0., -0.01, 0.01}) {
      const auto leg = MDTransfQ3DGravity::incomingLeg(kg, tanBeam, x1, x2, std::nullopt);
      TS_ASSERT(leg.valid);
      // the slope at the sample centre and the drop there below the nominal line
      TS_ASSERT_DELTA(firstOrderSlope(kg, tanBeam, x1, x2), leg.tanTheta, 1e-15);
      TS_ASSERT_EQUALS(0., leg.impact);
      TS_ASSERT_DELTA(-kg * x1 * x2, leg.height, 1e-18);
    }
    // a level beam crosses a horizontal surface only back at the near slit
    TS_ASSERT_DELTA(-x1, MDTransfQ3DGravity::incomingLeg(kg, 0., x1, x2).impact, 1e-12);
  }

  void test_tilted_surface_is_met_on_the_plane() {
    const double kg = kgForWavelength(17.5), x1 = 0.135, x2 = 1.485, tanBeam = -0.01;
    const double c0 = -kg * x1 * x2, c1 = firstOrderSlope(kg, tanBeam, x1, x2);
    for (const double slope : {-0.03, -0.005, 0., 0.004, 0.02}) {
      const auto leg = MDTransfQ3DGravity::incomingLeg(kg, tanBeam, x1, x2, slope);
      TS_ASSERT(leg.valid);
      const double s = leg.impact;
      // on both the path and the surface, with the path's slope there
      TS_ASSERT_DELTA(c0 + c1 * s - kg * s * s, leg.height, 1e-15);
      TS_ASSERT_DELTA(slope * s, leg.height, 1e-15);
      TS_ASSERT_DELTA(c1 - 2. * kg * s, leg.tanTheta, 1e-15);
    }
    // a steep surface tends to one containing true vertical
    const auto steep = MDTransfQ3DGravity::incomingLeg(kg, tanBeam, x1, x2, 1e8);
    const auto vertical = MDTransfQ3DGravity::incomingLeg(kg, tanBeam, x1, x2, std::nullopt);
    TS_ASSERT_DELTA(vertical.height, steep.height, 1e-14);
    TS_ASSERT_DELTA(vertical.tanTheta, steep.tanTheta, 1e-14);
  }

  void test_surface_normal_follows_the_goniometer() {
    const double elevation = -0.6 * DEG, lambda = 17.5, k0 = 2. * M_PI / lambda, kg = kgForWavelength(lambda);
    const auto labQ = [&](const std::string &normal, const double tiltDeg) {
      auto ws = makeWorkspace();
      ws->mutableRun().addProperty("gravity_surface_normal", normal, true);
      if (tiltDeg != 0.)
        ws->mutableRun().mutableGoniometer().pushAxis("tilt", 1., 0., 0., tiltDeg);
      MDTransfQ3DGravity gravity;
      gravity.initialize(describe(ws));
      const MDTransfQ3DGravity::PixelGeometry pix{0.01, 1.4, 0.014, 1., V3D(1., 0., 0.).cross_prod(upFor(elevation))};
      V3D q;
      TS_ASSERT(gravity.calcLabQ(k0, kg, pix, q[0], q[1], q[2]));
      return q;
    };
    // a horizontal surface given in the lab frame, and as sample y tilted onto true vertical
    const V3D lab = labQ(vectorLog(upFor(elevation)), 0.);
    const V3D tilted = labQ("0,1,0", elevation / DEG);
    for (size_t i = 0; i < 3; ++i)
      TS_ASSERT_DELTA(lab[i], tilted[i], 1e-13);
    // normals of any length give the same surface
    const V3D scaled = labQ(vectorLog(upFor(elevation) * 3.), 0.);
    TS_ASSERT_DELTA(lab[1], scaled[1], 1e-13);
    // untilted, lab y is a surface tilted by the beam elevation, met at another point
    TS_ASSERT_LESS_THAN(1e-9, std::abs(lab[1] - labQ("0,1,0", 0.)[1]));
  }

  void test_vertical_surface_moves_q_out_of_the_scattering_plane() {
    // REF_M-like: level beam, vertical sample, scattering in the horizontal plane
    auto ws = makeWorkspace();
    auto &run = ws->mutableRun();
    run.removeProperty("gravity_beam_elevation"); // a level beam is the default
    run.addProperty("gravity_surface_normal", std::string("1, 0, 0"), true);
    MDTransfQ3DGravity gravity;
    gravity.initialize(describe(ws));
    const double x1 = 0.135, x2 = 1.485, l2 = 2.5, twoTheta = 2. * DEG;
    const double lambda = 15., k0 = 2. * M_PI / lambda, kg = kgForWavelength(lambda);
    const V3D h(std::sin(twoTheta), 0., std::cos(twoTheta));
    const MDTransfQ3DGravity::PixelGeometry pix{0., l2, 0., std::cos(twoTheta), h};
    double qx, qy, qz, qx0, qy0, qz0;
    TS_ASSERT(gravity.calcLabQ(k0, kg, pix, qx, qy, qz));
    TS_ASSERT(gravity.calcLabQ(k0, 0., pix, qx0, qy0, qz0));
    // ki slope -kg (x1 + x2); kf slope from the impact point kg x1 x2 below the centre, plus kg l2
    const double expectedQy = k0 * (-kg * (x1 + x2) - (kg * x1 * x2 / l2 + kg * l2));
    TS_ASSERT_DELTA(0., qy0, 1e-15);
    TS_ASSERT_DELTA(expectedQy, qy, 1e-6 * std::abs(expectedQy));
    // the in-plane components, and so specular Q, change only at second order
    TS_ASSERT_LESS_THAN(std::abs(qx - qx0), 1e-3 * std::abs(qy));
    TS_ASSERT_LESS_THAN(std::abs(qz - qz0), 1e-3 * std::abs(qy));
    // a bulk sample, with no surface normal, is scattered from the same point
    run.removeProperty("gravity_surface_normal");
    MDTransfQ3DGravity bulk;
    bulk.initialize(describe(ws));
    double bx, by, bz;
    TS_ASSERT(bulk.calcLabQ(k0, kg, pix, bx, by, bz));
    TS_ASSERT_EQUALS(qx, bx);
    TS_ASSERT_EQUALS(qy, by);
    TS_ASSERT_EQUALS(qz, bz);
  }

  void test_masked_pixels_are_skipped() {
    auto ws = makeWorkspace();
    auto description = describe(ws);
    auto &mask = const_cast<std::vector<int> &>(description.m_PreprDetTable->getColVector<int>("detMask"));
    mask[1] = 1;
    MDTransfQ3DGravity gravity;
    gravity.initialize(description);
    std::vector<coord_t> coord(3);
    TS_ASSERT(gravity.calcYDepCoordinates(coord, 0));
    TS_ASSERT(!gravity.calcYDepCoordinates(coord, 1));
  }

  void test_input_checks() {
    MDTransfQ3DGravity gravity;
    TS_ASSERT_THROWS(gravity.initialize(describe(makeWorkspace(), DeltaEMode::Direct)), const std::invalid_argument &);
    TS_ASSERT_THROWS(gravity.initialize(describe(makeWorkspace(), DeltaEMode::Elastic, true)),
                     const std::invalid_argument &);
    // the slits come as a pair: one alone is refused, neither is a straight incoming beam
    for (const std::string name : {"gravity_slit_near_distance", "gravity_slit_far_distance"}) {
      auto ws = makeWorkspace();
      ws->mutableRun().removeProperty(name);
      TSM_ASSERT_THROWS(name, gravity.initialize(describe(ws)), const std::invalid_argument &);
    }
    auto ws = makeWorkspace();
    ws->mutableRun().removeProperty("gravity_slit_near_distance");
    ws->mutableRun().removeProperty("gravity_slit_far_distance");
    TS_ASSERT_THROWS_NOTHING(gravity.initialize(describe(ws)));
    ws = makeWorkspace();
    ws->mutableRun().addProperty("gravity_slit_near_distance", 0., "m", true);
    TS_ASSERT_THROWS(gravity.initialize(describe(ws)), const std::invalid_argument &);
    ws = makeWorkspace();
    ws->mutableRun().addProperty("gravity_slit_far_distance", 0.1, "m", true);
    TS_ASSERT_THROWS(gravity.initialize(describe(ws)), const std::invalid_argument &);
    ws = makeWorkspace();
    ws->mutableRun().addProperty("gravity_beam_elevation", M_PI_2, "rad", true);
    TS_ASSERT_THROWS(gravity.initialize(describe(ws)), const std::invalid_argument &);
    ws = makeWorkspace();
    for (const std::string normal : {"0,1", "0,1,0,0", "0,0,0", "a,b,c", "0,1x,0", "0,nan,0", "", "0,,1,0", "0,1,0,"}) {
      ws->mutableRun().addProperty("gravity_surface_normal", normal, true);
      TSM_ASSERT_THROWS(normal, gravity.initialize(describe(ws)), const std::invalid_argument &);
    }
    ws->mutableRun().addProperty("gravity_surface_normal", std::string(" 0, 1, 0 "), true);
    TS_ASSERT_THROWS_NOTHING(gravity.initialize(describe(ws)));
    ws->mutableRun().removeProperty("gravity_beam_elevation");
    TS_ASSERT_THROWS_NOTHING(gravity.initialize(describe(ws)));
    TS_ASSERT_THROWS_NOTHING(gravity.initialize(describe(makeWorkspace())));
  }

  void test_surface_normal_scale_does_not_matter() {
    // with a level beam and an identity goniometer each of these is a horizontal surface
    const auto slope = [](const std::string &normal) {
      auto ws = makeWorkspace();
      ws->mutableRun().addProperty("gravity_beam_elevation", 0., "rad", true);
      ws->mutableRun().addProperty("gravity_surface_normal", normal, true);
      return MDTransfQ3DGravity::parseRunParameters(ws->run()).surfaceSlope;
    };
    for (const std::string normal : {"0,1,0", "0,1e200,0", "0,1e-200,0", "0,1e308,1e292"}) {
      const auto s = slope(normal);
      TSM_ASSERT(normal, s.has_value());
      if (s)
        TSM_ASSERT_DELTA(normal, 0., *s, 1e-15);
    }
  }

  void test_placeholder_detectors_are_refused() {
    const auto ws = makeWorkspace();
    Mantid::DataObjects::TableWorkspace detectors;
    TS_ASSERT_THROWS_NOTHING(MDTransfQ3DGravity::checkInputs(ws->run(), detectors));
    detectors.logs()->addProperty<bool>("FakeDetectors", false, true);
    TS_ASSERT_THROWS_NOTHING(MDTransfQ3DGravity::checkInputs(ws->run(), detectors));
    detectors.logs()->addProperty<bool>("FakeDetectors", true, true);
    TS_ASSERT_THROWS(MDTransfQ3DGravity::checkInputs(ws->run(), detectors), const std::invalid_argument &);
  }

  void test_clone_shares_pixel_geometry() {
    auto ws = makeWorkspace();
    MDTransfQ3DGravity gravity;
    gravity.initialize(describe(ws));
    std::unique_ptr<MDTransfInterface> copy(gravity.clone());
    std::vector<coord_t> a(3), b(3);
    double signal{1.}, error{1.};
    gravity.calcYDepCoordinates(a, 0);
    copy->calcYDepCoordinates(b, 0);
    gravity.calcMatrixCoord(1.5, a, signal, error);
    copy->calcMatrixCoord(1.5, b, signal, error);
    for (size_t d = 0; d < 3; ++d)
      TS_ASSERT_EQUALS(a[d], b[d]);
  }

  void test_extremum_points_bound_the_coordinates() {
    // kg ~ 1 / k^2: the band 1 to 6 1/A has no extrema inside it, while the same band scaled down
    // to long wavelengths (about 15 to 90 A, kg as for 2e3 m/s^2 over 1 to 6 1/A) keeps the
    // deflections small, the regime the analytic extremum assumes, but puts some extrema inside
    const double longWavelengthScale = std::sqrt(PhysicalConstants::g / 2e3);
    for (const double scale : {1., longWavelengthScale}) {
      auto description = describe(makeWorkspace());
      MDTransfQ3DGravity gravity;
      gravity.initialize(description);
      const double kMin = scale, kMax = 6. * scale;
      size_t nInterior = 0;
      const size_t nPixels = description.m_PreprDetTable->rowCount();
      for (size_t i = 0; i < nPixels; ++i) {
        std::vector<coord_t> coord(3);
        if (!gravity.calcYDepCoordinates(coord, i))
          continue;
        const auto points = gravity.getExtremumPoints(kMin, kMax, i);
        TS_ASSERT_EQUALS(kMin, points[0]);
        TS_ASSERT_EQUALS(kMax, points[1]);
        nInterior += points.size() - 2;
        // a wavelength band converts to momentum endpoints in descending order: same interior points
        const auto reversed = gravity.getExtremumPoints(kMax, kMin, i);
        TS_ASSERT_EQUALS(kMax, reversed[0]);
        TS_ASSERT_EQUALS(kMin, reversed[1]);
        TS_ASSERT_EQUALS(std::vector<double>(points.begin() + 2, points.end()),
                         std::vector<double>(reversed.begin() + 2, reversed.end()));
        std::array<double, 3> lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
        double signal{1.}, error{1.};
        for (const double k : points) {
          TS_ASSERT_LESS_THAN_EQUALS(kMin, k);
          TS_ASSERT_LESS_THAN_EQUALS(k, kMax);
          TS_ASSERT(gravity.calcMatrixCoord(k, coord, signal, error));
          for (size_t d = 0; d < 3; ++d) {
            lo[d] = std::min(lo[d], double(coord[d]));
            hi[d] = std::max(hi[d], double(coord[d]));
          }
        }
        // a fine scan of the band never leaves the range spanned by the returned points
        size_t nScanned{0};
        for (double k = kMin; k <= kMax; k += (kMax - kMin) / 2000.) {
          if (!gravity.calcMatrixCoord(k, coord, signal, error))
            continue;
          ++nScanned;
          for (size_t d = 0; d < 3; ++d) {
            const double tolerance = 1e-3 * (hi[d] - lo[d]) + 1e-6 * scale;
            TS_ASSERT_LESS_THAN_EQUALS(lo[d] - tolerance, coord[d]);
            TS_ASSERT_LESS_THAN_EQUALS(coord[d], hi[d] + tolerance);
          }
        }
        TSM_ASSERT_LESS_THAN_EQUALS("every point of the band transforms", size_t{2000}, nScanned);
      }
      if (scale == 1.) {
        TSM_ASSERT_EQUALS("no interior extremum inside the short-wavelength band", 0, nInterior);
      } else {
        TSM_ASSERT_LESS_THAN("long wavelengths put extrema inside the band", 0, nInterior);
      }
    }
  }
};
