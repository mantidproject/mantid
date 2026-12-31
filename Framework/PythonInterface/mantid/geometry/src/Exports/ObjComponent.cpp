// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/ObjComponent.h"
#include "MantidGeometry/Instrument/ObjComponentView.h"
#include <boost/python/class.hpp>

using Mantid::Geometry::Component;
using Mantid::Geometry::ComponentView;
using Mantid::Geometry::IObjComponent;
using Mantid::Geometry::ObjComponent;
using Mantid::Geometry::ObjComponentView;
using namespace boost::python;

void export_ObjComponent() {
  // While ObjComponent is converted to a view, a component with a shape may be either kind:
  // mantid.geometry.ObjComponent accepts both (see mantid/geometry/__init__.py).
  class_<ObjComponent, boost::python::bases<IObjComponent, Component>, boost::noncopyable>("ObjComponent", no_init);
  class_<ObjComponentView, boost::python::bases<IObjComponent, ComponentView>, boost::noncopyable>("ObjComponentView",
                                                                                                   no_init);
}
