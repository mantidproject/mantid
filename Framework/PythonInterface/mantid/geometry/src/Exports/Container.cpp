// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2021 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/Container.h"
#include "MantidPythonInterface/core/GetPointer.h"

#include <boost/python/class.hpp>
#include <boost/python/make_constructor.hpp>
#include <boost/python/register_ptr_to_python.hpp>
#include <boost/python/return_internal_reference.hpp>

#include <stdexcept>

using Mantid::Geometry::Container;
using Mantid::Geometry::IObject;
using Mantid::Geometry::IObject_sptr;
using namespace boost::python;

GET_POINTER_SPECIALIZATION(Container)

namespace {
std::shared_ptr<Container> createContainer(const IObject_sptr &shape) {
  if (!shape) {
    throw std::invalid_argument("A Container requires a shape.");
  }
  return std::make_shared<Container>(shape);
}
} // namespace

void export_Container() {
  register_ptr_to_python<std::shared_ptr<Container>>();

  class_<Container, boost::python::bases<IObject>, boost::noncopyable>("Container", no_init)
      .def("__init__", make_constructor(&createContainer, default_call_policies(), (arg("shape"))),
           "Creates a container with the given shape, which also defines its material.")
      .def("getShape", &Container::getShape, arg("self"), "Returns a shape of a Sample object.",
           return_internal_reference<>());
}
