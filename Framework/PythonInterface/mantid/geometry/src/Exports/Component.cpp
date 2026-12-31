// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/Component.h"
#include "MantidGeometry/Instrument/ComponentView.h"
#include "MantidKernel/WarningSuppressions.h"
#include <boost/python/class.hpp>
#include <boost/python/overloads.hpp>

using Mantid::Geometry::Component;
using Mantid::Geometry::ComponentView;
using Mantid::Geometry::IComponent;
using namespace boost::python;

// forward declare
namespace Mantid::Kernel {
class Quat;
class V3D;
} // namespace Mantid::Kernel

namespace {
// Deprecation wrappers. Absolute/relative placement is available from the
// index-based ComponentInfo access layer. See the 'Instrument Access via
// SpectrumInfo, DetectorInfo, ComponentInfo' concept page. (The parameter and
// description accessors are not deprecated yet, although ComponentInfo now has
// an equivalent of each, taking a component index.)
template <typename T> Mantid::Kernel::Quat getRotationDeprecated(const T &self) {
  if (PyErr_Warn(PyExc_DeprecationWarning,
                 "'Component.getRotation()' is deprecated in Mantid 7.0, "
                 "use 'ComponentInfo.rotation' instead. "
                 "For more information, see the instrument access layers concept page: "
                 "https://docs.mantidproject.org/nightly/concepts/InstrumentAccessLayers.html") < 0)
    throw boost::python::error_already_set();
  return self.getRotation();
}

template <typename T> Mantid::Kernel::V3D getRelativePosDeprecated(const T &self) {
  if (PyErr_Warn(PyExc_DeprecationWarning,
                 "'Component.getRelativePos' is deprecated in Mantid 7.0, "
                 "use 'ComponentInfo.relativePosition' instead. "
                 "For more information, see the instrument access layers concept page: "
                 "https://docs.mantidproject.org/nightly/concepts/InstrumentAccessLayers.html") < 0)
    throw boost::python::error_already_set();
  return self.getRelativePos();
}

GNU_DIAG_OFF("unused-local-typedef")
// Ignore -Wconversion warnings coming from boost::python
// Seen with GCC 7.1.1 and Boost 1.63.0
GNU_DIAG_OFF("conversion")

// Default parameter function overloads
// cppcheck-suppress unknownMacro
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParameterNames, getParameterNames, 0, 1)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_hasParameter, hasParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getNumberParameter, getNumberParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getBoolParameter, getBoolParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getPositionParameter, getPositionParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getRotationParameter, getRotationParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getStringParameter, getStringParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getIntParameter, getIntParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParameterType, getParameterType, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParamShortDescription, getParamShortDescription, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParamDescription, getParamDescription, 1, 2)

GNU_DIAG_ON("conversion")
GNU_DIAG_ON("unused-local-typedef")
} // namespace
/// The methods of a component of either kind, a view or a legacy component. Not named export..., which would make it
/// a function of the generated module.
template <typename T> void addComponentMethods(class_<T, bases<IComponent>, boost::noncopyable> &component) {
  component
      .def("getParameterNames", &T::getParameterNames,
           Component_getParameterNames((arg("self"), arg("recursive") = true)))
      .def("hasParameter", &T::hasParameter,
           Component_hasParameter((arg("self"), arg("name"), arg("recursive") = true)))
      .def("getNumberParameter", &T::getNumberParameter,
           Component_getNumberParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getBoolParameter", &T::getBoolParameter,
           Component_getBoolParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getPositionParameter", &T::getPositionParameter,
           Component_getPositionParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getRotationParameter", &T::getRotationParameter,
           Component_getRotationParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getStringParameter", &T::getStringParameter,
           Component_getStringParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getIntParameter", &T::getIntParameter,
           Component_getIntParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      //
      .def("getRotation", &getRotationDeprecated<T>, arg("self"),
           "Returns the absolute rotation as a Quat (deprecated, use ComponentInfo.rotation)")
      .def("getRelativePos", &getRelativePosDeprecated<T>, arg("self"),
           "Returns the relative position as a V3D (deprecated, use ComponentInfo.relativePosition)")
      //
      .def("getParamShortDescription", &T::getParamShortDescription,
           Component_getParamShortDescription((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getParamDescription", &T::getParamDescription,
           Component_getParamDescription((arg("self"), arg("pname"), arg("recursive") = true)))

      .def("getShortDescription", &T::getShortDescription, arg("self"),
           "Return the short description of current parameterized component")
      .def("getDescription", &T::getDescription, arg("self"),
           "Return the description of current parameterized component")
      .def("setDescription", &T::setDescription, (arg("self"), arg("descr")),
           "Set component's description, works only if the component is "
           "parameterized component")

      // HACK -- python should return parameters regardless of type. this is
      // untill rows below do not work
      .def("getParameterType", &T::getParameterType,
           Component_getParameterType((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getFittingParameter", &T::getFittingParameter, (arg("self"), arg("pname"), arg("xvalue")),
           "Get fit parameter from the parameter map."
           " The value of the parameter is determined from a look up table or a formula")
      //// this does not work for some obvious or not obvious reasons
      //.def("getParameter", &T::getNumberParameter,
      // Component_getNumberParameter())
      //.def("getParameter", &T::getBoolParameter,
      // Component_getBoolParameter())
      //.def("getParameter", &T::getStringParameter,
      // Component_getStringParameter())
      //.def("getParameter", &T::getPositionParameter,
      // Component_getPositionParameter())
      //.def("getParameter", &T::getRotationParameter,
      // Component_getRotationParameter())
      ;
}

void export_Component() {
  // While component classes are converted to views one at a time, a generic component may be either kind.
  // mantid.geometry.Component accepts both (see mantid/geometry/__init__.py).
  class_<Component, bases<IComponent>, boost::noncopyable> legacy("Component", no_init);
  addComponentMethods(legacy);
  class_<ComponentView, bases<IComponent>, boost::noncopyable> view("ComponentView", no_init);
  addComponentMethods(view);
}
