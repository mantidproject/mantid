// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/LegacyComponent.h"
#include "MantidKernel/WarningSuppressions.h"
#include <boost/python/class.hpp>
#include <boost/python/overloads.hpp>

using Mantid::Geometry::IComponent;
using Mantid::Geometry::LegacyComponent;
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
Mantid::Kernel::Quat getRotationDeprecated(const LegacyComponent &self) {
  if (PyErr_Warn(PyExc_DeprecationWarning,
                 "'Component.getRotation()' is deprecated in Mantid 7.0, "
                 "use 'ComponentInfo.rotation' instead. "
                 "For more information, see the instrument access layers concept page: "
                 "https://docs.mantidproject.org/nightly/concepts/InstrumentAccessLayers.html") < 0)
    throw boost::python::error_already_set();
  return self.getRotation();
}

Mantid::Kernel::V3D getRelativePosDeprecated(const LegacyComponent &self) {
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
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParameterNames, LegacyComponent::getParameterNames, 0, 1)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_hasParameter, LegacyComponent::hasParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getNumberParameter, LegacyComponent::getNumberParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getBoolParameter, LegacyComponent::getBoolParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getPositionParameter, LegacyComponent::getPositionParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getRotationParameter, LegacyComponent::getRotationParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getStringParameter, LegacyComponent::getStringParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getIntParameter, LegacyComponent::getIntParameter, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParameterType, LegacyComponent::getParameterType, 1, 2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParamShortDescription, LegacyComponent::getParamShortDescription, 1,
                                       2)
BOOST_PYTHON_MEMBER_FUNCTION_OVERLOADS(Component_getParamDescription, LegacyComponent::getParamDescription, 1, 2)

GNU_DIAG_ON("conversion")
GNU_DIAG_ON("unused-local-typedef")
} // namespace
void export_Component() {
  class_<LegacyComponent, bases<IComponent>, boost::noncopyable>("Component", no_init)
      .def("getParameterNames", &LegacyComponent::getParameterNames,
           Component_getParameterNames((arg("self"), arg("recursive") = true)))
      .def("hasParameter", &LegacyComponent::hasParameter,
           Component_hasParameter((arg("self"), arg("name"), arg("recursive") = true)))
      .def("getNumberParameter", &LegacyComponent::getNumberParameter,
           Component_getNumberParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getBoolParameter", &LegacyComponent::getBoolParameter,
           Component_getBoolParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getPositionParameter", &LegacyComponent::getPositionParameter,
           Component_getPositionParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getRotationParameter", &LegacyComponent::getRotationParameter,
           Component_getRotationParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getStringParameter", &LegacyComponent::getStringParameter,
           Component_getStringParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getIntParameter", &LegacyComponent::getIntParameter,
           Component_getIntParameter((arg("self"), arg("pname"), arg("recursive") = true)))
      //
      .def("getRotation", &getRotationDeprecated, arg("self"),
           "Returns the absolute rotation as a Quat (deprecated, use ComponentInfo.rotation)")
      .def("getRelativePos", &getRelativePosDeprecated, arg("self"),
           "Returns the relative position as a V3D (deprecated, use ComponentInfo.relativePosition)")
      //
      .def("getParamShortDescription", &LegacyComponent::getParamShortDescription,
           Component_getParamShortDescription((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getParamDescription", &LegacyComponent::getParamDescription,
           Component_getParamDescription((arg("self"), arg("pname"), arg("recursive") = true)))

      .def("getShortDescription", &LegacyComponent::getShortDescription, arg("self"),
           "Return the short description of current parameterized component")
      .def("getDescription", &LegacyComponent::getDescription, arg("self"),
           "Return the description of current parameterized component")
      .def("setDescription", &LegacyComponent::setDescription, (arg("self"), arg("descr")),
           "Set component's description, works only if the component is "
           "parameterized component")

      // HACK -- python should return parameters regardless of type. this is
      // untill rows below do not work
      .def("getParameterType", &LegacyComponent::getParameterType,
           Component_getParameterType((arg("self"), arg("pname"), arg("recursive") = true)))
      .def("getFittingParameter", &LegacyComponent::getFittingParameter, (arg("self"), arg("pname"), arg("xvalue")),
           "Get fit parameter from the parameter map."
           " The value of the parameter is determined from a look up table or a formula")
      //// this does not work for some obvious or not obvious reasons
      //.def("getParameter", &LegacyComponent::getNumberParameter,
      // Component_getNumberParameter())
      //.def("getParameter", &LegacyComponent::getBoolParameter,
      // Component_getBoolParameter())
      //.def("getParameter", &LegacyComponent::getStringParameter,
      // Component_getStringParameter())
      //.def("getParameter", &LegacyComponent::getPositionParameter,
      // Component_getPositionParameter())
      //.def("getParameter", &LegacyComponent::getRotationParameter,
      // Component_getRotationParameter())
      ;
}
