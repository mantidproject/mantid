// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidAPI/InstrumentValidator.h"
#include "MantidFrameworkTestHelpers/ComponentCreationHelper.h"
#include "MantidFrameworkTestHelpers/FakeObjects.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/BeamlineBuilder.h"
#include "MantidGeometry/Instrument/ObjComponent.h"

using namespace Mantid::Kernel;
using Mantid::API::InstrumentValidator;

class InstrumentValidatorTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static InstrumentValidatorTest *createSuite() { return new InstrumentValidatorTest(); }
  static void destroySuite(InstrumentValidatorTest *suite) { delete suite; }

  void test_success() {
    auto ws = std::make_shared<WorkspaceTester>();
    // Define a sample position
    Mantid::Geometry::BeamlineBuilder builder;
    auto const root = builder.addAssembly(Mantid::Geometry::BeamlineBuilder::noParent, "TestInstrument");
    builder.setSample(builder.addComponent(root, "samplePos"));
    Mantid::Geometry::Instrument_sptr const instr = Mantid::Geometry::Instrument::fromBeamline(builder.build());
    ws->setInstrument(instr);

    InstrumentValidator validator;
    TS_ASSERT_EQUALS(validator.checkValidity(ws), "");
  }

  void test_that_the_expected_error_message_is_returned_when_the_instrument_is_missing_a_sample_component() {
    auto const workspace = std::make_shared<WorkspaceTester>();

    InstrumentValidator validator(InstrumentValidator::SamplePosition);

    TS_ASSERT_EQUALS(validator.checkValidity(workspace),
                     "The instrument is missing the following components: sample holder");
  }

  void test_that_the_expected_error_message_is_returned_when_the_instrument_is_missing_a_source_component() {
    auto const workspace = std::make_shared<WorkspaceTester>();

    InstrumentValidator validator(InstrumentValidator::SourcePosition);

    TS_ASSERT_EQUALS(validator.checkValidity(workspace), "The instrument is missing the following components: source");
  }
};
