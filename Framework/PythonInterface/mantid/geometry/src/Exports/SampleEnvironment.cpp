// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2021 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidGeometry/Instrument/SampleEnvironment.h"
#include "MantidGeometry/Instrument/Container.h"
#include "MantidPythonInterface/core/GetPointer.h"

#include <boost/python/class.hpp>
#include <boost/python/copy_const_reference.hpp>
#include <boost/python/make_constructor.hpp>
#include <boost/python/register_ptr_to_python.hpp>
#include <boost/python/return_internal_reference.hpp>

#include <stdexcept>

using Mantid::Geometry::Container;
using Mantid::Geometry::IObject;
using Mantid::Geometry::IObject_sptr;
using Mantid::Geometry::SampleEnvironment;
using namespace boost::python;

GET_POINTER_SPECIALIZATION(SampleEnvironment)

namespace {
std::shared_ptr<SampleEnvironment> createSampleEnvironment(const std::string &name,
                                                           const std::shared_ptr<Container> &container) {
  if (!container) {
    throw std::invalid_argument("A SampleEnvironment requires a container.");
  }
  return std::make_shared<SampleEnvironment>(name, container);
}

void addComponent(SampleEnvironment &self, const IObject_sptr &component) {
  if (!component) {
    throw std::invalid_argument("Cannot add an empty component to a SampleEnvironment.");
  }
  self.add(component);
}

// Python has no const objects, and the shapes are exported as IObject_sptr elsewhere, e.g. Sample.getShape
IObject_sptr getComponentPtr(const SampleEnvironment &self, const size_t index) {
  return std::const_pointer_cast<IObject>(self.getComponentPtr(index));
}
} // namespace

void export_SampleEnvironment() {
  register_ptr_to_python<std::shared_ptr<SampleEnvironment>>();

  class_<SampleEnvironment>("SampleEnvironment", no_init)
      .def("__init__",
           make_constructor(&createSampleEnvironment, default_call_policies(), (arg("name"), arg("container"))),
           "Creates an environment with the given name, whose first component is the given Container")
      .def("name", &SampleEnvironment::name, (args("self")), return_value_policy<copy_const_reference>(),
           "Returns the name of the environment")
      .def("getContainer", &SampleEnvironment::getContainer, (args("self")), "Returns the Container or Can",
           return_internal_reference<>())
      .def("getComponent", &SampleEnvironment::getComponent, (args("self", "index")),
           "Returns the requested IObject. Index 0 is considered the container", return_internal_reference<>())
      .def("getComponentPtr", &getComponentPtr, (args("self", "index")),
           "Returns the requested IObject, which stays valid after the environment is removed. Index 0 is "
           "considered the container")
      .def("add", &addComponent, (args("self", "component")), "Adds a component to the environment")
      .def("nelements", &SampleEnvironment::nelements, (args("self")),
           "Returns the number of elements the environment is composed of.");
}
