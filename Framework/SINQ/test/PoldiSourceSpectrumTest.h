// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidGeometry/IComponent.h"
#include "MantidKernel/Interpolation.h"
#include "MantidSINQ/PoldiUtilities/PoldiMockInstrumentHelpers.h"
#include "MantidSINQ/PoldiUtilities/PoldiSourceSpectrum.h"
#include <cxxtest/TestSuite.h>
#include <stdexcept>
#include <utility>

using namespace Mantid::Poldi;
using namespace Mantid::Kernel;
using namespace Mantid::Geometry;

class PoldiSourceSpectrumTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static PoldiSourceSpectrumTest *createSuite() { return new PoldiSourceSpectrumTest(); }
  static void destroySuite(PoldiSourceSpectrumTest *suite) { delete suite; }

  void testInterpolationConstructor() {
    Interpolation interpolation;

    TS_ASSERT_THROWS_NOTHING(PoldiSourceSpectrum spectrum(interpolation));
  }

  void testInterpolation() {
    Interpolation interpolation;
    interpolation.addPoint(0.0, 2.0);
    interpolation.addPoint(1.0, 4.0);
    interpolation.addPoint(2.0, 6.0);

    TS_ASSERT_EQUALS(interpolation.value(0.0), 2.0);
    TS_ASSERT_EQUALS(interpolation.value(2.0), 6.0);

    PoldiSourceSpectrum spectrum(interpolation);
    TS_ASSERT_EQUALS(spectrum.intensity(0.0), 2.0);
    TS_ASSERT_EQUALS(spectrum.intensity(1.0), 4.0);
  }

  void testGetSourceComponent() {
    TestablePoldiSourceSpectrum spectrum;

    auto const goodInstrument = makeFakePoldiInstrument("source", false);
    TS_ASSERT_THROWS_NOTHING(spectrum.getSourceComponent(goodInstrument));
    IComponent_const_sptr source = spectrum.getSourceComponent(goodInstrument);
    TS_ASSERT_EQUALS(source->getName(), "source");

    auto const badInstrument = makeFakePoldiInstrument("not-a-source", false);
    TS_ASSERT_THROWS(spectrum.getSourceComponent(badInstrument), const std::runtime_error &);
  }

  void testGetSpectrumParameter() {
    TestablePoldiSourceSpectrum spectrum;

    auto const goodInstrument = makeFakePoldiInstrument("source", true);
    auto const goodSource = goodInstrument->getComponentByName("source");
    TS_ASSERT_THROWS_NOTHING(spectrum.getSpectrumParameter(goodSource, *goodInstrument->beamline()->componentInfo));

    auto const badInstrument = makeFakePoldiInstrument("source", false);
    auto const badSource = badInstrument->getComponentByName("source");
    TS_ASSERT_THROWS(spectrum.getSpectrumParameter(badSource, *badInstrument->beamline()->componentInfo),
                     const std::runtime_error &);
  }

  void testSetSpectrum() {
    TestablePoldiSourceSpectrum spectrum;

    auto const instrument = makeFakePoldiInstrument("source", true);
    auto const source = instrument->getComponentByName("source");
    auto const goodParameter = spectrum.getSpectrumParameter(source, *instrument->beamline()->componentInfo);
    TS_ASSERT_THROWS_NOTHING(spectrum.setSpectrum(goodParameter));

    TS_ASSERT_THROWS(spectrum.setSpectrum(Parameter_sptr()), const std::runtime_error &);
  }

private:
  class TestablePoldiSourceSpectrum : public PoldiSourceSpectrum {
    friend class PoldiSourceSpectrumTest;

  public:
    TestablePoldiSourceSpectrum(const Interpolation &spectrum = Interpolation()) : PoldiSourceSpectrum(spectrum) {}

    TestablePoldiSourceSpectrum(Instrument_const_sptr poldiInstrument)
        : PoldiSourceSpectrum(std::move(poldiInstrument)) {}
  };
};
