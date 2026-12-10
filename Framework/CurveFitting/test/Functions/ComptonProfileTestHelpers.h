// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/Axis.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidGeometry/Objects/CSGObject.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidIndexing/IndexInfo.h"
#include "MantidTypes/SpectrumDefinition.h"

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"

#include <optional>
#include <random>
#include <ranges>

// Define helper functions to create test workspaces with appropriate
// instruments set up
namespace ComptonProfileTestHelpers {
enum class NoiseType { None = 0, Full = 1 };

// Forward declare all functions
static Mantid::API::MatrixWorkspace_sptr createTestWorkspace(const size_t nhist, const double x0, const double x1,
                                                             const double dx, const NoiseType noise,
                                                             const bool singleMassSpectrum = false,
                                                             const bool addFoilChanger = false);
static Mantid::Geometry::Instrument_sptr createTestInstrumentWithFoilChanger(const Mantid::detid_t id,
                                                                             const Mantid::Kernel::V3D &,
                                                                             const std::string &detShapeXML = "");
static Mantid::Geometry::Instrument_sptr createTestInstrumentWithNoFoilChanger(const Mantid::detid_t id,
                                                                               const Mantid::Kernel::V3D &,
                                                                               const std::string &detShape = "");
static void addResolutionParameters(const Mantid::API::MatrixWorkspace_sptr &ws, const Mantid::detid_t detID);
static void addFoilResolution(const Mantid::API::MatrixWorkspace_sptr &ws, const std::string &name);

static Mantid::API::MatrixWorkspace_sptr createTestWorkspace(const size_t nhist, const double x0, const double x1,
                                                             const double dx, const NoiseType noise,
                                                             const bool singleMassSpectrum, const bool addFoilChanger) {
  bool isHist(false);
  auto ws2d = WorkspaceCreationHelper::create2DWorkspaceFromFunction([](const double, std::size_t) { return 1.0; },
                                                                     static_cast<int>(nhist), x0, x1, dx, isHist);
  ws2d->getAxis(0)->setUnit("TOF");
  if (singleMassSpectrum) {
    // Generate a test mass profile with some noise so any calculated spectrum
    // won't exactly match
    const double peakCentre(164.0), sigmaSq(16 * 16), peakHeight(0.2);
    for (size_t i = 0; i < nhist; ++i) {
      for (auto &&[x, y] : std::views::zip(ws2d->x(i), ws2d->mutableY(i))) {
        y = peakHeight * exp(-0.5 * pow(x - peakCentre, 2.) / sigmaSq);
      }
    }
    if (noise == NoiseType::Full) {
      const double meanNoise(0.02);
      std::mt19937 rng(1);
      std::uniform_real_distribution<double> flat(0.0, 1.0);
      for (size_t i = 0; i < nhist; ++i) {
        auto &dataYi = ws2d->mutableY(i);
        for (auto &y : dataYi) {
          const double r(flat(rng));
          if (r > 0.5)
            y += r * meanNoise;
          else
            y -= r * meanNoise;
        }
      }
    }
  }

  Mantid::detid_t id(1);
  if (addFoilChanger) {
    const double r(0.553), theta(66.5993), phi(138.6);
    Mantid::Kernel::V3D detPos;
    detPos.spherical_rad(r, theta * M_PI / 180.0, phi * M_PI / 180.0);
    ws2d->setInstrument(createTestInstrumentWithFoilChanger(id, detPos));
  } else {
    double r(0.55), theta(66.5993), phi(0.0);
    Mantid::Kernel::V3D detPos;
    detPos.spherical_rad(r, theta * M_PI / 180.0, phi * M_PI / 180.0);
    ws2d->setInstrument(createTestInstrumentWithNoFoilChanger(id, detPos));
  }

  addResolutionParameters(ws2d, id);
  if (addFoilChanger) {
    addFoilResolution(ws2d, "foil-pos0");
    addFoilResolution(ws2d, "foil-pos1");
  }

  // Link workspace with detector
  Mantid::Indexing::IndexInfo indexInfo(nhist);
  Mantid::SpectrumDefinition specDef;
  specDef.add(0); // id 1
  indexInfo.setSpectrumDefinitions(std::vector<Mantid::SpectrumDefinition>(nhist, specDef));
  ws2d->setIndexInfo(indexInfo);

  return ws2d;
}

/// A source, a sample position and a single detector, with a foil changer and two foils if asked for
static Mantid::Geometry::Instrument_sptr
createComptonTestInstrument(const Mantid::detid_t id, const Mantid::Kernel::V3D &detPos, const std::string &detShapeXML,
                            const bool addFoilChanger, const std::optional<Mantid::detid_t> secondID = {}) {
  using Mantid::Kernel::Quat;
  using Mantid::Kernel::V3D;
  using namespace Mantid::Geometry;

  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, "");

  // Source/sample
  builder.setSource(
      builder.addObjComponent(root, "source", V3D(0.0, 0.0, -11.005), Quat(), std::make_shared<CSGObject>()));
  builder.setSample(builder.addComponent(root, "samplePos", V3D(0.0, 0.0, 0.0)));

  // Just give it a single detector
  std::shared_ptr<const IObject> detShape;
  if (!detShapeXML.empty()) {
    detShape = ShapeFactory().createShape(detShapeXML);
  }
  builder.addDetector(root, "det0", id, detPos, Quat(), detShape);
  if (secondID) {
    // A second detector in the same position as the first
    builder.addDetector(root, "det1", *secondID, detPos, Quat(), detShape);
  }

  if (addFoilChanger) {
    auto changerShape =
        ComponentCreationHelper::createCappedCylinder(0.05, 0.4, V3D(0.0, -0.2, 0.0), V3D(0.0, 1, 0.0), "cylinder");
    builder.addObjComponent(root, "foil-changer", V3D(0.0, 0.0, 0.0), Quat(), changerShape);

    auto foilShape = ComponentCreationHelper::createCuboid(0.02);
    V3D pos0;
    pos0.spherical(0.225, -42, 0);
    builder.addObjComponent(root, "foil-pos0", pos0, Quat(), foilShape);
    V3D pos1;
    pos1.spherical(0.225, -31, 0);
    builder.addObjComponent(root, "foil-pos1", pos1, Quat(), foilShape);
  }

  return Instrument::fromBeamline(builder.build());
}

static Mantid::Geometry::Instrument_sptr createTestInstrumentWithFoilChanger(const Mantid::detid_t id,
                                                                             const Mantid::Kernel::V3D &detPos,
                                                                             const std::string &detShapeXML) {
  return createComptonTestInstrument(id, detPos, detShapeXML, true);
}

static Mantid::Geometry::Instrument_sptr createTestInstrumentWithNoFoilChanger(const Mantid::detid_t id,
                                                                               const Mantid::Kernel::V3D &detPos,
                                                                               const std::string &detShapeXML) {
  return createComptonTestInstrument(id, detPos, detShapeXML, false);
}

static void addResolutionParameters(const Mantid::API::MatrixWorkspace_sptr &ws, const Mantid::detid_t detID) {
  // Parameters
  const auto &detectorInfo = ws->detectorInfo();
  const auto detIndex = detectorInfo.indexOf(detID);
  auto &componentInfo = ws->mutableComponentInfo();

  componentInfo.addDouble(detIndex, "sigma_l1", 0.021);
  componentInfo.addDouble(detIndex, "sigma_l2", 0.023);
  componentInfo.addDouble(detIndex, "sigma_theta", 0.028);
  componentInfo.addDouble(detIndex, "efixed", 4908);
  componentInfo.addDouble(detIndex, "t0", -0.32);
  componentInfo.addDouble(detIndex, "hwhm_lorentz", 24);
  componentInfo.addDouble(detIndex, "sigma_gauss", 73);
  componentInfo.addDouble(detIndex, "sigma_tof", 0.3);
}

static void addFoilResolution(const Mantid::API::MatrixWorkspace_sptr &ws, const std::string &name) {
  // Parameters
  auto &componentInfo = ws->mutableComponentInfo();
  auto const index = componentInfo.indexOfAny(name);

  componentInfo.addDouble(index, "hwhm_lorentz", 144);
  componentInfo.addDouble(index, "sigma_gauss", 20);
}
} // namespace ComptonProfileTestHelpers
