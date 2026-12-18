// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidAlgorithms/MonteCarloAbsorption.h"
#include "MantidAPI/InstrumentValidator.h"
#include "MantidAPI/LabFrameSample.h"
#include "MantidAPI/Run.h"
#include "MantidAPI/Sample.h"
#include "MantidAPI/SpectrumInfo.h"
#include "MantidAPI/WorkspaceUnitValidator.h"
#include "MantidAlgorithms/BeamProfileFactory.h"
#include "MantidAlgorithms/InterpolationOption.h"
#include "MantidAlgorithms/SampleCorrections/DetectorGridDefinition.h"
#include "MantidAlgorithms/SampleCorrections/MCInteractionStatistics.h"
#include "MantidDataObjects/Workspace2D.h"
#include "MantidDataObjects/WorkspaceCreation.h"
#include "MantidGeometry/Instrument.h"
#include "MantidGeometry/Instrument/ComponentInfo.h"
#include "MantidGeometry/Instrument/ReferenceFrame.h"
#include "MantidGeometry/Instrument/SampleEnvironment.h"
#include "MantidGeometry/Objects/ShapeFactory.h"
#include "MantidKernel/BoundedValidator.h"
#include "MantidKernel/CompositeValidator.h"
#include "MantidKernel/DeltaEMode.h"
#include "MantidKernel/EnabledWhenProperty.h"
#include "MantidKernel/ListValidator.h"
#include "MantidKernel/MersenneTwister.h"
#include "MantidKernel/PhysicalConstants.h"
#include "MantidKernel/VectorHelper.h"

using namespace Mantid::API;
using namespace Mantid::Geometry;
using namespace Mantid::Kernel;
using Mantid::DataObjects::Workspace2D;
namespace PhysicalConstants = Mantid::PhysicalConstants;

/// @cond
namespace {

constexpr int DEFAULT_NEVENTS = 1000;
constexpr int DEFAULT_SEED = 123456789;
constexpr int DEFAULT_LATITUDINAL_DETS = 5;
constexpr int DEFAULT_LONGITUDINAL_DETS = 10;

/// Energy (meV) to wavelength (angstroms)
inline double toWavelength(double energy) {
  static const double factor =
      1e10 * PhysicalConstants::h / sqrt(2.0 * PhysicalConstants::NeutronMass * PhysicalConstants::meV);
  return factor / sqrt(energy);
}

struct EFixedProvider {
  explicit EFixedProvider(const ExperimentInfo &expt) : m_expt(expt), m_emode(expt.getEMode()), m_value(0.0) {
    if (m_emode == DeltaEMode::Direct) {
      m_value = m_expt.getEFixed();
    }
  }
  inline DeltaEMode::Type emode() const { return m_emode; }
  inline double value(const Mantid::detid_t detID) const {
    if (m_emode != DeltaEMode::Indirect)
      return m_value;
    else
      return m_expt.getEFixed(detID);
  }

private:
  const ExperimentInfo &m_expt;
  const DeltaEMode::Type m_emode;
  double m_value;
};
} // namespace
/// @endcond

namespace Mantid::Algorithms {

DECLARE_ALGORITHM(MonteCarloAbsorption)

//------------------------------------------------------------------------------
// Private methods
//------------------------------------------------------------------------------

/**
 * Initialize the algorithm
 */
void MonteCarloAbsorption::init() {
  // The input workspace must have an instrument and units of wavelength
  auto wsValidator = std::make_shared<CompositeValidator>();
  wsValidator->add<WorkspaceUnitValidator>("Wavelength");
  wsValidator->add<InstrumentValidator>();

  declareProperty(std::make_unique<WorkspaceProperty<>>("InputWorkspace", "", Direction::Input, wsValidator),
                  "The name of the input workspace.  The input workspace must "
                  "have X units of wavelength.");
  declareProperty(std::make_unique<WorkspaceProperty<>>("OutputWorkspace", "", Direction::Output),
                  "The name to use for the output workspace.");

  auto positiveInt = std::make_shared<Kernel::BoundedValidator<int>>();
  positiveInt->setLower(1);
  declareProperty("NumberOfWavelengthPoints", EMPTY_INT(), positiveInt,
                  "The number of wavelength points for which a simulation is "
                  "attempted if ResimulateTracksForDifferentWavelengths=true");
  declareProperty("EventsPerPoint", DEFAULT_NEVENTS, positiveInt,
                  "The number of \"neutron\" events to generate per simulated point");
  declareProperty("SeedValue", DEFAULT_SEED, positiveInt, "Seed the random number generator with this value");

  auto interpolateOpt = createInterpolateOption();
  declareProperty(interpolateOpt->property(), interpolateOpt->propertyDoc());
  declareProperty("SparseInstrument", false,
                  "Enable simulation on special "
                  "instrument with a sparse grid of "
                  "detectors interpolating the "
                  "results to the real instrument.");
  auto threeOrMore = std::make_shared<Kernel::BoundedValidator<int>>();
  threeOrMore->setLower(3);
  declareProperty("NumberOfDetectorRows", DEFAULT_LATITUDINAL_DETS, threeOrMore,
                  "Number of detector rows in the detector grid of the sparse instrument.");
  setPropertySettings("NumberOfDetectorRows",
                      std::make_unique<EnabledWhenProperty>("SparseInstrument", ePropertyCriterion::IS_NOT_DEFAULT));
  auto twoOrMore = std::make_shared<Kernel::BoundedValidator<int>>();
  twoOrMore->setLower(2);
  declareProperty("NumberOfDetectorColumns", DEFAULT_LONGITUDINAL_DETS, twoOrMore,
                  "Number of detector columns in the detector grid "
                  "of the sparse instrument.");
  setPropertySettings("NumberOfDetectorColumns",
                      std::make_unique<EnabledWhenProperty>("SparseInstrument", ePropertyCriterion::IS_NOT_DEFAULT));

  // Control the number of attempts made to generate a random point in the
  // object
  declareProperty("MaxScatterPtAttempts", 5000, positiveInt,
                  "Maximum number of tries made to generate a scattering point "
                  "within the sample (+ optional container etc). Objects with "
                  "holes in them, e.g. a thin annulus can cause problems "
                  "if this number is too low.\n"
                  "If a scattering point cannot be generated by increasing "
                  "this value then there is most likely a problem with "
                  "the sample geometry.");
  declareProperty("ResimulateTracksForDifferentWavelengths", false, "Resimulate tracks for each wavelength point.");
  setPropertySettings("NumberOfWavelengthPoints",
                      std::make_unique<EnabledWhenProperty>("ResimulateTracksForDifferentWavelengths",
                                                            ePropertyCriterion::IS_NOT_DEFAULT));
  auto scatteringOptionValidator = std::make_shared<StringListValidator>();
  scatteringOptionValidator->addAllowedValue("SampleAndEnvironment");
  scatteringOptionValidator->addAllowedValue("SampleOnly");
  scatteringOptionValidator->addAllowedValue("EnvironmentOnly");
  scatteringOptionValidator->addAllowedValue("ContainerOnly");
  scatteringOptionValidator->addAllowedValue("EnvironmentExcludingContainer");
  declareProperty("SimulateScatteringPointIn", "SampleAndEnvironment",
                  "Simulate the scattering point in the vicinity of the sample or its "
                  "environment or both (default). The environment can be further restricted to "
                  "the container, or to every component except the container.",
                  scatteringOptionValidator);
}

/**
 * Execution code
 */
void MonteCarloAbsorption::exec() {
  const MatrixWorkspace_sptr inputWS = getProperty("InputWorkspace");
  const int nevents = getProperty("EventsPerPoint");
  const bool resimulateTracks = getProperty("ResimulateTracksForDifferentWavelengths");
  const int seed = getProperty("SeedValue");
  InterpolationOption interpolateOpt;
  interpolateOpt.set(getPropertyValue("Interpolation"), true, resimulateTracks);
  const bool useSparseInstrument = getProperty("SparseInstrument");
  const int maxScatterPtAttempts = getProperty("MaxScatterPtAttempts");
  auto simulatePointsIn = MCInteractionVolume::ScatteringPointVicinity::SAMPLEANDENVIRONMENT;
  const auto pointsInProperty = getPropertyValue("SimulateScatteringPointIn");
  if (pointsInProperty == "SampleOnly") {
    simulatePointsIn = MCInteractionVolume::ScatteringPointVicinity::SAMPLEONLY;
  } else if (pointsInProperty == "EnvironmentOnly") {
    simulatePointsIn = MCInteractionVolume::ScatteringPointVicinity::ENVIRONMENTONLY;
  } else if (pointsInProperty == "ContainerOnly") {
    simulatePointsIn = MCInteractionVolume::ScatteringPointVicinity::CONTAINERONLY;
  } else if (pointsInProperty == "EnvironmentExcludingContainer") {
    simulatePointsIn = MCInteractionVolume::ScatteringPointVicinity::ENVIRONMENTEXCLUDINGCONTAINER;
  }
  auto outputWS = doSimulation(*inputWS, static_cast<size_t>(nevents), resimulateTracks, seed, interpolateOpt,
                               useSparseInstrument, static_cast<size_t>(maxScatterPtAttempts), simulatePointsIn);
  setProperty("OutputWorkspace", std::move(outputWS));
}

/**
 * Validate the input properties.
 * @return a map where keys are property names and values the found issues
 */
std::map<std::string, std::string> MonteCarloAbsorption::validateInputs() {
  std::map<std::string, std::string> issues;
  const bool resimulateTracksForDiffWavelengths = getProperty("ResimulateTracksForDifferentWavelengths");
  // Only interpolate between wavelength points if resimulating tracks
  if (resimulateTracksForDiffWavelengths) {
    const int nlambda = getProperty("NumberOfWavelengthPoints");
    InterpolationOption interpOpt;
    const std::string interpValue = getPropertyValue("Interpolation");
    interpOpt.set(interpValue, true, resimulateTracksForDiffWavelengths);
    const auto nlambdaIssue = interpOpt.validateInputSize(nlambda);
    if (!nlambdaIssue.empty()) {
      issues["NumberOfWavelengthPoints"] = nlambdaIssue;
    }
  }

  const auto pointsIn = getPropertyValue("SimulateScatteringPointIn");
  if (pointsIn == "ContainerOnly" || pointsIn == "EnvironmentExcludingContainer") {
    const MatrixWorkspace_const_sptr inputWS = getProperty("InputWorkspace");
    // the input workspace is null here if it is a group, whose members are validated individually
    if (inputWS) {
      const auto &sample = inputWS->sample();
      if (!sample.hasEnvironment()) {
        issues["SimulateScatteringPointIn"] = pointsIn + " requires the input workspace to have a sample environment.";
      } else if (pointsIn == "EnvironmentExcludingContainer" && sample.getEnvironment().nelements() < 2) {
        issues["SimulateScatteringPointIn"] =
            pointsIn + " requires the sample environment to have components other than the container.";
      } else if (inputWS->run().hasProperty("GaugeVolume")) {
        issues["SimulateScatteringPointIn"] =
            pointsIn + " cannot be used with a gauge volume, which limits scattering points to the sample.";
      }
    }
  }
  return issues;
}

/**
 * Factory method to return an instance of the required absorption strategy
 * class
 * @param interactionVol The interaction volume object to inject into the
 * strategy
 * @param beamProfile A reference to the object the beam profile
 * @param EMode The energy mode of the instrument
 * @param nevents The number of Monte Carlo events used in the simulation
 * @param maxScatterPtAttempts The maximum number of tries to generate a random
 * point within the object
 * @param regenerateTracksForEachLambda Whether to resimulate tracks for each
 * wavelength point or not
 * @return a pointer to an MCAbsorptionStrategy object
 */
std::shared_ptr<IMCAbsorptionStrategy>
MonteCarloAbsorption::createStrategy(std::shared_ptr<IMCInteractionVolume> interactionVol,
                                     const IBeamProfile &beamProfile, Kernel::DeltaEMode::Type EMode,
                                     const size_t nevents, const size_t maxScatterPtAttempts,
                                     const bool regenerateTracksForEachLambda) {
  return std::make_shared<MCAbsorptionStrategy>(interactionVol, beamProfile, EMode, nevents, maxScatterPtAttempts,
                                                regenerateTracksForEachLambda);
}

/**
 * Factory method to return an instance of the required SparseInstrument class
 * @param modelWS The full workspace that the sparse one will be based on
 * @param wavelengthPoints The number of wavelength points to include in the
 * histograms in the sparse workspace
 * @param rows The number of rows of detectors to create
 * @param columns The number of columns of detectors to create
 * @return a pointer to an SparseInstrument object
 */
std::shared_ptr<SparseWorkspace> MonteCarloAbsorption::createSparseWorkspace(const API::MatrixWorkspace &modelWS,
                                                                             const size_t wavelengthPoints,
                                                                             const size_t rows, const size_t columns) {
  auto sparseWS = std::make_shared<SparseWorkspace>(modelWS, wavelengthPoints, rows, columns);
  return sparseWS;
}

/**
 * Factory method to return an instance of the required InterpolationOption
 * class
 * @return a pointer to an InterpolationOption object
 */
std::unique_ptr<InterpolationOption> MonteCarloAbsorption::createInterpolateOption() {
  auto interpolationOpt = std::make_unique<InterpolationOption>();
  return interpolationOpt;
}

/**
 * Run the simulation over the whole input workspace
 * @param inputWS A reference to the input workspace
 * @param nevents Number of MC events per wavelength point to simulate
 * @param resimulateTracksForDiffWavelengths Whether to resimulate the tracks
 * for each wavelength point
 * @param seed Seed value for the random number generator
 * @param interpolateOpt Method of interpolation to compute unsimulated points
 * @param useSparseInstrument If true, use sparse instrument in simulation
 * @param maxScatterPtAttempts The maximum number of tries to generate a
 * scatter point within the object
 * @param pointsIn Where to simulate the scattering point in
 * @return A new workspace containing the correction factors & errors
 */
MatrixWorkspace_uptr MonteCarloAbsorption::doSimulation(const MatrixWorkspace &inputWS, const size_t nevents,
                                                        const bool resimulateTracksForDiffWavelengths, const int seed,
                                                        const InterpolationOption &interpolateOpt,
                                                        const bool useSparseInstrument,
                                                        const size_t maxScatterPtAttempts,
                                                        MCInteractionVolume::ScatteringPointVicinity pointsIn) {
  auto outputWS = createOutputWorkspace(inputWS);
  const auto inputNbins = static_cast<int>(inputWS.blocksize());

  int nlambda;
  if (resimulateTracksForDiffWavelengths) {
    nlambda = getProperty("NumberOfWavelengthPoints");
    if (isEmpty(nlambda) || nlambda > inputNbins) {
      if (!isEmpty(nlambda)) {
        g_log.warning() << "The requested number of wavelength points is larger "
                           "than the spectra size. "
                           "Defaulting to spectra size.\n";
      }
      nlambda = inputNbins;
    }
  } else {
    nlambda = inputNbins;
  }
  SparseWorkspace_sptr sparseWS;
  if (useSparseInstrument) {
    const int latitudinalDets = getProperty("NumberOfDetectorRows");
    const int longitudinalDets = getProperty("NumberOfDetectorColumns");
    sparseWS = createSparseWorkspace(inputWS, nlambda, latitudinalDets, longitudinalDets);
  }
  MatrixWorkspace &simulationWS = useSparseInstrument ? *sparseWS : *outputWS;
  const MatrixWorkspace &instrumentWS = useSparseInstrument ? simulationWS : inputWS;
  // Cache information about the workspace that will be used repeatedly
  const auto nhists = static_cast<int64_t>(instrumentWS.getNumberHistograms());

  EFixedProvider efixed(instrumentWS);

  // The gauge volume, beam and detectors are in the lab frame, so everything below uses this copy.
  auto labFrameSample = API::labFrameSample(inputWS);

  auto beamProfile = BeamProfileFactory::createBeamProfile(instrumentWS.componentInfo(), labFrameSample);

  // Configure progress
  Progress prog(this, 0.0, 1.0, nhists);
  prog.setNotifyStep(0.01);
  const std::string reportMsg = "Computing corrections";

  // Configure interaction volume

  bool hasGaugeVol = false;
  Geometry::IObject_sptr gaugeVolume = nullptr;

  try {
    inputWS.run().getProperty("GaugeVolume");
    hasGaugeVol = true;
  } catch (const std::exception &) {
  }

  if (hasGaugeVol) {
    std::string xmlString = inputWS.run().getProperty("GaugeVolume")->value();
    gaugeVolume = ShapeFactory().createShape(std::move(xmlString));
    if (pointsIn != MCInteractionVolume::ScatteringPointVicinity::SAMPLEONLY) {
      g_log.warning("Gauge Volume found. Scattering Points limited to Sample Only.");
    }
    pointsIn = MCInteractionVolume::ScatteringPointVicinity::SAMPLEONLY; // if gauge volume present, only generate
                                                                         // points from the sample
  }

  std::shared_ptr<IMCInteractionVolume> interactionVolume =
      MCInteractionVolume::create(labFrameSample, maxScatterPtAttempts, pointsIn, gaugeVolume);

  Geometry::IObject_sptr gv = interactionVolume->getGaugeVolume();

  std::shared_ptr<IMCAbsorptionStrategy> strategy =
      createStrategy(std::move(interactionVolume), *beamProfile, efixed.emode(), nevents, maxScatterPtAttempts,
                     resimulateTracksForDiffWavelengths);

  const auto &spectrumInfo = simulationWS.spectrumInfo();

  PARALLEL_FOR_IF(Kernel::threadSafe(simulationWS))
  for (int64_t i = 0; i < nhists; ++i) {
    PARALLEL_START_INTERRUPT_REGION

    auto &outE = simulationWS.mutableE(i);
    // The input was cloned so clear the errors out
    outE = 0.0;

    if (!spectrumInfo.hasDetectors(i) || spectrumInfo.isMasked(i)) {
      continue;
    }
    // Per spectrum values
    const auto &detPos = spectrumInfo.position(i);
    const auto detID = spectrumInfo.firstDetectorID(i);
    const double lambdaFixed = toWavelength(efixed.value(detID));
    MersenneTwister rng(seed + int(i));

    const auto lambdas = simulationWS.points(i);

    const auto nbins = lambdas.size();
    const size_t lambdaStepSize = nbins / nlambda;

    std::vector<double> packedLambdas;
    std::vector<double> packedAttFactors;
    std::vector<double> packedAttFactorErrors;

    for (size_t j = 0; j < nbins; j += lambdaStepSize) {
      packedLambdas.push_back(lambdas[j]);
      packedAttFactors.push_back(0);
      packedAttFactorErrors.push_back(0);
      // Ensure we have the last point for the interpolation
      if (lambdaStepSize > 1 && j + lambdaStepSize >= nbins && j + 1 != nbins) {
        j = nbins - lambdaStepSize - 1;
      }
    }
    MCInteractionStatistics detStatistics(detID, labFrameSample);

    strategy->calculate(rng, detPos, packedLambdas, lambdaFixed, packedAttFactors, packedAttFactorErrors,
                        detStatistics);

    if (g_log.is(Kernel::Logger::Priority::PRIO_DEBUG)) {
      g_log.debug(detStatistics.generateScatterPointStats());
    }

    for (size_t j = 0; j < packedLambdas.size(); j++) {
      auto idx = simulationWS.yIndexOfX(packedLambdas[j], i);
      simulationWS.getSpectrum(i).mutableY()[idx] = packedAttFactors[j];
      simulationWS.getSpectrum(i).mutableE()[idx] = packedAttFactorErrors[j];
    }

    // Interpolate through points not simulated. Simulation WS only has
    // reduced X values if using sparse instrument so no interpolation required

    if (!useSparseInstrument && lambdaStepSize > 1) {
      auto histnew = simulationWS.histogram(i);

      if (lambdaStepSize < nbins) {
        interpolateOpt.applyInplace(histnew, lambdaStepSize);
      } else {
        std::fill(histnew.mutableY().begin() + 1, histnew.mutableY().end(), histnew.y()[0]);
      }
      outputWS->setHistogram(i, histnew);
    }

    prog.report(reportMsg);

    PARALLEL_END_INTERRUPT_REGION
  }
  PARALLEL_CHECK_INTERRUPT_REGION

  if (useSparseInstrument) {
    interpolateFromSparse(*outputWS, *sparseWS, interpolateOpt);
  }

  return outputWS;
}

MatrixWorkspace_uptr MonteCarloAbsorption::createOutputWorkspace(const MatrixWorkspace &inputWS) const {
  MatrixWorkspace_uptr outputWS = DataObjects::create<Workspace2D>(inputWS);
  // The algorithm computes the signal values at bin centres so they should
  // be treated as a distribution
  outputWS->setDistribution(true);
  outputWS->setYUnit("");
  outputWS->setYUnitLabel("Attenuation factor");
  return outputWS;
}

void MonteCarloAbsorption::interpolateFromSparse(MatrixWorkspace &targetWS, const SparseWorkspace &sparseWS,
                                                 const Mantid::Algorithms::InterpolationOption &interpOpt) {
  const auto &spectrumInfo = targetWS.spectrumInfo();
  const auto refFrame = targetWS.getReferenceFrame();
  PARALLEL_FOR_IF(Kernel::threadSafe(targetWS, sparseWS))
  for (int64_t i = 0; i < static_cast<decltype(i)>(spectrumInfo.size()); ++i) {
    PARALLEL_START_INTERRUPT_REGION
    if (spectrumInfo.hasDetectors(i)) {
      double lat, lon;
      std::tie(lat, lon) = spectrumInfo.geographicalAngles(i);
      const auto spatiallyInterpHisto = sparseWS.bilinearInterpolateFromDetectorGrid(lat, lon);
      if (spatiallyInterpHisto.size() > 1) {
        auto targetHisto = targetWS.histogram(i);
        interpOpt.applyInPlace(spatiallyInterpHisto, targetHisto);
        targetWS.setHistogram(i, targetHisto);
      } else {
        targetWS.mutableY(i) = spatiallyInterpHisto.y().front();
      }
    }
    PARALLEL_END_INTERRUPT_REGION
  }
  PARALLEL_CHECK_INTERRUPT_REGION
}
} // namespace Mantid::Algorithms
