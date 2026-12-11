// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidFrameworkTestHelpers/InstrumentCreationHelper.h"

#include "MantidAPI/Axis.h"
#include "MantidAPI/MatrixWorkspace.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/Detector.h"
#include "MantidGeometry/Instrument/InstrumentMetadata.h"
#include "MantidGeometry/Instrument/ReferenceFrame.h"

using namespace Mantid;
using namespace Mantid::Kernel;
using namespace Mantid::Geometry;
using namespace Mantid::API;

namespace InstrumentCreationHelper {

void addFullInstrumentToWorkspace(MatrixWorkspace &workspace, bool includeMonitors, bool startYNegative,
                                  const std::string &instrumentName) {
  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, instrumentName);
  builder.setReferenceFrame(std::make_shared<ReferenceFrame>(Y, Z, Right, ""));

  const double pixelRadius(0.05);
  auto pixelShape =
      ComponentCreationHelper::createCappedCylinder(pixelRadius, 0.02, V3D(0.0, 0.0, 0.0), V3D(0., 1.0, 0.), "tube");

  const double detZPos(5.0);
  // Careful! Do not use size_t or auto, the unsigned will break the -=2 below.
  auto ndets = static_cast<int>(workspace.getNumberHistograms());
  if (includeMonitors)
    ndets -= 2;
  for (int i = 0; i < ndets; ++i) {
    std::ostringstream lexer;
    lexer << "pixel-" << i << ")";
    int ycount(i);
    if (startYNegative)
      ycount -= 1;
    const double ypos = ycount * 2.0 * pixelRadius;
    const detid_t id = workspace.getAxis(1)->spectraNo(i);
    builder.addDetector(root, lexer.str(), id, V3D(0.0, ypos, detZPos), Quat(), pixelShape);
    workspace.getSpectrum(i).setDetectorID(id);
  }
  if (ndets > 0) {
    // Only the XML text differs from a new instrument's defaults
    builder.setMetadata(std::make_shared<InstrumentMetadata>(Types::Core::DateAndTime(), Types::Core::DateAndTime(), "",
                                                             "Fake XML", "3D", "Z+"));
  }

  // Monitors last
  if (includeMonitors) // These occupy the last 2 spectra
  {
    const detid_t monitorId = workspace.getAxis(1)->spectraNo(ndets);
    builder.addDetector(root, "mon1", monitorId, V3D(0.0, 0.0, -9.0), Quat(), nullptr, /*isMonitor*/ true);
    workspace.getSpectrum(ndets).setDetectorID(ndets + 1);
    builder.addDetector(root, "mon2", monitorId + 1, V3D(0.0, 0.0, -2.0), Quat(), nullptr, /*isMonitor*/ true);
    workspace.getSpectrum(ndets + 1).setDetectorID(ndets + 2);
  }

  // Define a source component
  builder.setSource(builder.addObjComponent(root, "moderator", V3D(0.0, 0.0, -20.0), Quat(),
                                            ComponentCreationHelper::createSphere(0.1, V3D(0, 0, 0), "1")));
  // Define a sample position
  builder.setSample(builder.addComponent(root, "samplePos"));
  // chopper position
  builder.addComponent(root, "chopper-position", V3D(0, 0, -10));
  workspace.setInstrument(Instrument::fromBeamline(builder.build()));
}

void addInstrumentWithGeographicalDetectorsToWorkspace(Mantid::API::MatrixWorkspace &workspace, const int nlat,
                                                       const int nlong, const double anginc,
                                                       const std::string &instrumentName) {
  V3D samplePosition(0., 0., 0.);
  V3D sourcePosition(0., 0., -14.);

  BeamlineBuilder builder;
  auto const root = builder.addAssembly(BeamlineBuilder::noParent, instrumentName);
  builder.setReferenceFrame(std::make_shared<ReferenceFrame>(Mantid::Geometry::Y, Mantid::Geometry::Z, Right, "0,0,0"));

  InstrumentCreationHelper::addSource(builder, root, sourcePosition, "source");
  InstrumentCreationHelper::addSample(builder, root, samplePosition, "sample");

  auto const stage = builder.addOutlineAssembly(root, "detector-stage", V3D(), Quat(), nullptr);
  // set up detectors with even spacing in latitude and longitude (to match geographical angles
  // approach used in the spatial interpolation\sparse instrument functionality)
  int i = 0;
  constexpr double deg2rad = M_PI / 180.0;
  const double angincRad = anginc * deg2rad;
  constexpr double R = 1.0;
  for (int lat = 0; lat < nlat; ++lat) {
    for (int lng = 0; lng < nlong; ++lng) {
      std::stringstream buffer;
      buffer << "detector_" << i;
      V3D detPos;
      auto latrad = lat * angincRad;
      auto longrad = lng * angincRad;
      detPos[1] = R * sin(latrad);
      const double ct = R * cos(latrad);
      detPos[2] = ct * cos(longrad);
      detPos[0] = ct * sin(longrad);

      InstrumentCreationHelper::addDetector(builder, stage, detPos, i, buffer.str());
      // Link it to the workspace
      workspace.getSpectrum(i).addDetectorID(i);
      i++;
    }
  }
  workspace.setInstrument(Instrument::fromBeamline(builder.build()));
}

/** Adds a component to an instrument
 *
 * @param instrument :: instrument to which the component will be added
 * @param position :: position of the component
 * @param name :: name of the component
 * @return a component pointer
 */
LegacyComponent *addComponent(Mantid::Geometry::Instrument_sptr &instrument, const Mantid::Kernel::V3D &position,
                              const std::string &name) {
  auto *component = new LegacyComponent(name);
  component->setPos(position);
  instrument->add(component);
  return component;
}

/** Adds a sample to an instrument
 *
 * @param instrument :: instrument to which the sample will be added
 * @param position :: position of the sample
 * @param name :: name of the sample
 */
void addSample(Mantid::Geometry::Instrument_sptr &instrument, const Mantid::Kernel::V3D &position,
               const std::string &name) {
  auto sample = addComponent(instrument, position, name);
  instrument->markAsSamplePos(sample);
}

/** Adds a source to an instrument
 *
 * @param instrument :: instrument to which the source will be added
 * @param position :: position of the source
 * @param name :: name of the source
 */
void addSource(Mantid::Geometry::Instrument_sptr &instrument, const Mantid::Kernel::V3D &position,
               const std::string &name) {
  auto source = addComponent(instrument, position, name);
  instrument->markAsSource(source);
}

/** Adds a monitor to an instrument
 *
 * @param instrument :: instrument to which the monitor will be added
 * @param position :: position of the monitor
 * @param ID :: identification number of the monitor
 * @param name :: name of the monitor
 */
void addMonitor(Mantid::Geometry::Instrument_sptr &instrument, const Mantid::Kernel::V3D &position, const int ID,
                const std::string &name) {
  auto *monitor = new Detector(name, ID, nullptr);
  monitor->setPos(position);
  instrument->add(monitor);
  instrument->markAsMonitor(monitor);
}

/** Adds a detector to an instrument
 *
 * @param instrument :: instrument to which the detector will be added
 * @param position :: position of the detector
 * @param ID :: identification number of the detector
 * @param name :: name of the detector
 * @param compAss :: optional component assembly (to help with saving geometry with SaveNexusESS)
 */
void addDetector(Mantid::Geometry::Instrument_sptr &instrument, const Mantid::Kernel::V3D &position, const int ID,
                 const std::string &name, Mantid::Geometry::ObjCompAssembly *compAss) {
  // Where 0.01 is half detector width etc.
  Detector *detector = new Detector(name, ID, ComponentCreationHelper::createCuboid(0.01, 0.02, 0.03), nullptr);
  detector->setPos(position);
  instrument->markAsDetector(detector);
  if (compAss) {
    compAss->add(detector);
  } else {
    instrument->add(detector);
  }
}

Node addComponent(BeamlineBuilder &builder, Node const parent, const V3D &position, const std::string &name) {
  return builder.addComponent(parent, name, position);
}

void addSample(BeamlineBuilder &builder, Node const parent, const V3D &position, const std::string &name) {
  builder.setSample(addComponent(builder, parent, position, name));
}

void addSource(BeamlineBuilder &builder, Node const parent, const V3D &position, const std::string &name) {
  builder.setSource(addComponent(builder, parent, position, name));
}

void addMonitor(BeamlineBuilder &builder, Node const parent, const V3D &position, const int ID,
                const std::string &name) {
  builder.addDetector(parent, name, ID, position, Quat(), nullptr, /*isMonitor*/ true);
}

void addDetector(BeamlineBuilder &builder, Node const parent, const V3D &position, const int ID,
                 const std::string &name) {
  // Where 0.01 is half detector width etc.
  builder.addDetector(parent, name, ID, position, Quat(), ComponentCreationHelper::createCuboid(0.01, 0.02, 0.03));
}
} // namespace InstrumentCreationHelper
