// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/ObjCompAssembly.h"

namespace Mantid {
namespace API {
class MatrixWorkspace;
}
} // namespace Mantid

namespace InstrumentCreationHelper {

void addFullInstrumentToWorkspace(Mantid::API::MatrixWorkspace &workspace, bool includeMonitors, bool startYNegative,
                                  const std::string &instrumentName);
void addInstrumentWithGeographicalDetectorsToWorkspace(Mantid::API::MatrixWorkspace &workspace, const int nlat,
                                                       const int nlong, const double anginc,
                                                       const std::string &instrumentName);
// Each adds under `parent` of an instrument laid out with a BeamlineBuilder.
using Node = Mantid::Geometry::BeamlineBuilder::Node;
Node addComponent(Mantid::Geometry::BeamlineBuilder &builder, Node const parent, const Mantid::Kernel::V3D &position,
                  const std::string &name);
void addSample(Mantid::Geometry::BeamlineBuilder &builder, Node const parent, const Mantid::Kernel::V3D &position,
               const std::string &name);
void addSource(Mantid::Geometry::BeamlineBuilder &builder, Node const parent, const Mantid::Kernel::V3D &position,
               const std::string &name);
void addMonitor(Mantid::Geometry::BeamlineBuilder &builder, Node const parent, const Mantid::Kernel::V3D &position,
                const int ID, const std::string &name);
void addDetector(Mantid::Geometry::BeamlineBuilder &builder, Node const parent, const Mantid::Kernel::V3D &position,
                 const int ID, const std::string &name);
} // namespace InstrumentCreationHelper
