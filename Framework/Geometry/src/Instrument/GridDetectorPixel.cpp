// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include <utility>

#include "MantidGeometry/Instrument/GridDetector.h"
#include "MantidGeometry/Instrument/GridDetectorPixel.h"
#include "MantidKernel/V3D.h"

using namespace Mantid::Kernel;

namespace Mantid::Geometry {

/** Constructor for a parametrized Detector
 * @param base: the base (un-parametrized) IComponent
 * @param beamline: the beamline the component is a view of
 * */
GridDetectorPixel::GridDetectorPixel(GridDetectorPixel const *base, std::shared_ptr<BeamlineRef const> const &beamline)
    : Detector(base, beamline), m_panel(base->m_panel), m_col(base->m_col), m_row(base->m_row), m_layer(base->m_layer) {
}

/** Constructor
 *
 * @param name :: The name of the component
 * @param id :: detector ID
 * @param shape ::  A pointer to the object describing the shape of this
 *component
 * @param parent :: parent IComponent (assembly, normally)
 * @param panel :: parent GridDetector
 * @param row :: row of the pixel in the panel
 * @param col :: column of the pixel in the panel
 * @param layer :: layer of the pixel in the panel
 */
GridDetectorPixel::GridDetectorPixel(const std::string &name, int id, const std::shared_ptr<IObject> &shape,
                                     IComponent *parent, const GridDetector *panel, size_t col, size_t row,
                                     size_t layer)
    : Detector(name, id, shape, parent), m_panel(panel), m_col(col), m_row(row), m_layer(layer) {
  if (!m_panel)
    throw std::runtime_error("GridDetectorPixel::ctor(): pixel " + name + " has no valid GridDetector parent.");
}

//----------------------------------------------------------------------------------------------
/** Get the position relative to the parent IComponent (absolute if no parent)
 * This is calculated on-the-fly.
 *
 * @return position relative to the 0,0 point of the parent panel
 */
Kernel::V3D GridDetectorPixel::getRelativePos() const {
  if (m_beamline)
    return Detector::getRelativePos();

  // Calculate the x,y position
  double x = m_panel->xstart() + double(m_col) * m_panel->xstep();
  double y = m_panel->ystart() + double(m_row) * m_panel->ystep();
  double z = m_panel->zstart() + double(m_layer) * m_panel->zstep();
  return V3D(x, y, z);
}

} // namespace Mantid::Geometry
