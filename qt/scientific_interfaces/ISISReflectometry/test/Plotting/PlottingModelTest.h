// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "../../../ISISReflectometry/GUI/Plotting/model/PlottingModel.h"
#include "../../../ISISReflectometry/TestHelpers/PlottingTestHelpers.h"
#include "Common/GroupHelper.h"

#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/Axis.h"
#include "MantidAPI/MatrixWorkspace.h"
#include "MantidAPI/SpectrumInfo.h"
#include "MantidAPI/WorkspaceFactory.h"
#include "MantidAPI/WorkspaceGroup.h"
#include "MantidFrameworkTestHelpers/WorkspaceCreationHelper.h"
#include "MantidGeometry/Instrument/DetectorInfo.h"
#include "MantidKernel/V3D.h"

#include <cmath>
#include <cxxtest/TestSuite.h>
#include <limits>
#include <optional>

using namespace MantidQt::CustomInterfaces::ISISReflectometry;

class PlottingModelTest : public CxxTest::TestSuite {
public:
  void tearDown() override { Mantid::API::AnalysisDataService::Instance().clear(); }

  void testReturnsSelectedWorkspacesForNonSpinAsymmetryPlotOutputTypes() {
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"IvsQ_12345", "IvsQ_22345"});
    auto const workspacesForPlotting =
        model.workspacesForPlotting(workspaces, PlotOutputSelection{PlotOutputType::ReflectivityCurve});

    auto const expected = std::vector<std::string>{"IvsQ_12345", "IvsQ_22345"};
    TS_ASSERT_EQUALS(workspacesForPlotting, expected);
  }

  void testReturnsSelectedWorkspaceGroupChildrenForNonSpinAsymmetryPlotOutputTypes() {
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"IvsQ_12345_1", "IvsQ_12345_2"}, "IvsQ_12345");
    auto const workspacesForPlotting =
        model.workspacesForPlotting(workspaces, PlotOutputSelection{PlotOutputType::ReflectivityCurve});

    auto const expected = std::vector<std::string>{"IvsQ_12345_1", "IvsQ_12345_2"};
    TS_ASSERT_EQUALS(workspacesForPlotting, expected);
  }

  void testSpinAsymmetryCreatesAsymmetryForTwoWorkspaces() {
    createConstantWorkspace("up", 6.0);
    createConstantWorkspace("down", 2.0);
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"up", "down"}, "polarized_group");
    auto const workspacesForPlotting =
        model.workspacesForPlotting(workspaces, PlotOutputSelection{PlotOutputType::SpinAsymmetry});

    TS_ASSERT_EQUALS(workspacesForPlotting.size(), 1);
    TS_ASSERT_EQUALS(workspacesForPlotting[0], "__isis_refl_spin_asym_polarized_group");
    assertYValue("__isis_refl_spin_asym_polarized_group", 0.5);
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_spin_asym_polarized_group"));
  }

  void testSpinAsymmetryIgnoresWorkspacesWithoutWorkspaceGroupContext() {
    createConstantWorkspace("up", 6.0);
    createConstantWorkspace("down", 2.0);
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"up", "down"});
    auto const workspacesForPlotting =
        model.workspacesForPlotting(workspaces, PlotOutputSelection{PlotOutputType::SpinAsymmetry});

    TS_ASSERT(workspacesForPlotting.empty());
  }

  void testSpinAsymmetryUsesFirstAndLastSelectedChildrenFromWorkspaceGroup() {
    createConstantWorkspace("uu", 8.0);
    createConstantWorkspace("ud", 5.0);
    createConstantWorkspace("du", 4.0);
    createConstantWorkspace("dd", 2.0);
    auto model = PlottingModel{};

    auto const workspaces = plottingWorkspaces({"uu", "ud", "du", "dd"}, "polarized_group");
    auto const workspacesForPlotting =
        model.workspacesForPlotting(workspaces, PlotOutputSelection{PlotOutputType::SpinAsymmetry});

    TS_ASSERT_EQUALS(workspacesForPlotting.size(), 1);
    TS_ASSERT_EQUALS(workspacesForPlotting[0], "__isis_refl_spin_asym_polarized_group");
    assertYValue("__isis_refl_spin_asym_polarized_group", 0.6);
  }

  void testSpinAsymmetryReturnsNoWorkspacesForUnsupportedSelectionSize() {
    createConstantWorkspace("only_one", 6.0);
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"only_one"}, "polarized_group");
    auto const workspacesForPlotting =
        model.workspacesForPlotting(workspaces, PlotOutputSelection{PlotOutputType::SpinAsymmetry});

    TS_ASSERT(workspacesForPlotting.empty());
  }

  void testAlignmentDefaultsToSpectrumNumbersIncludingFractionalPeakCentre() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345", alignmentYValues(100.35, 7.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto raw = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>("raw_input_name");
    for (size_t i = 0; i < raw->getNumberHistograms(); ++i)
      raw->getSpectrum(i).setSpectrumNo(static_cast<int>(2 * i + 11));
    auto selection = PlotOutputSelection{PlotOutputType::Alignment};
    selection.instrumentName = "POLREF";
    auto model = PlottingModel{};
    model.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}), selection);
    assertXValue("__isis_refl_align_IvsQ_12345_spectrum_profile", 211.0, 96);
    // The fit covers only a window around the peak. Compare every point to the index plot.
    model.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}), alignmentOutputSelection());
    auto &ads = Mantid::API::AnalysisDataService::Instance();
    auto fit = ads.retrieveWS<Mantid::API::MatrixWorkspace>("__isis_refl_align_IvsQ_12345_spectrum_fitted_peak");
    auto indices = ads.retrieveWS<Mantid::API::MatrixWorkspace>("__isis_refl_align_IvsQ_12345_fitted_peak");
    TS_ASSERT(!indices->x(0).empty());
    TS_ASSERT_EQUALS(fit->x(0).size(), indices->x(0).size());
    for (size_t i = 0; i < indices->x(0).size() && i < fit->x(0).size(); ++i)
      TS_ASSERT_DELTA(fit->x(0)[i], 2 * indices->x(0)[i] + 19, 1e-10);
    assertXValue("__isis_refl_align_IvsQ_12345_spectrum_peak_centre", 211.7, 0, 1e-4);
  }

  void testDetectorMapDefaultsToOriginalSpectrumNumbersForTofAndLambda() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createDetectorMapInputWorkspace("raw_input_name", "12345", 10.0);
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto selection = PlotOutputSelection{PlotOutputType::DetectorMap};
    selection.instrumentName = "POLREF";
    for (auto axis : {DetectorMapXAxis::TimeOfFlight, DetectorMapXAxis::Lambda}) {
      selection.detectorMapXAxis = axis;
      auto const names = model.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}), selection);
      auto const expected = axis == DetectorMapXAxis::Lambda ? "__isis_refl_det_map_IvsQ_12345_lambda_spectrum"
                                                             : "__isis_refl_det_map_IvsQ_12345_spectrum";
      TS_ASSERT_EQUALS(names.at(0), expected);
      auto map = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(expected);
      TS_ASSERT_EQUALS((*(map->getAxis(1)))(0), 5.0);
      TS_ASSERT_EQUALS((*(map->getAxis(1)))(639), 644.0);
    }
  }

  void testAlignmentCreatesPlotWorkspaceGroupWithDetectorIndexXAxisForSelectedWorkspace() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345", alignmentYValues(100.35, 7.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"IvsQ_12345"});
    auto const workspacesForPlotting = model.workspacesForPlotting(workspaces, alignmentOutputSelection());

    TS_ASSERT_EQUALS(workspacesForPlotting.size(), 1);
    TS_ASSERT_EQUALS(workspacesForPlotting[0], "__isis_refl_align_IvsQ_12345");
    auto group = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::WorkspaceGroup>(
        "__isis_refl_align_IvsQ_12345");
    TS_ASSERT_EQUALS(group->size(), 3);
    assertYValue("__isis_refl_align_IvsQ_12345_profile", alignmentYValues(100.35, 7.0)[100], 96);
    assertXValue("__isis_refl_align_IvsQ_12345_profile", 96.0, 96);
    assertXValue("__isis_refl_align_IvsQ_12345_peak_centre", 96.35, 0, 1e-4);
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_fitted_peak"));
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_peak_centre"));
  }

  void testAlignmentThrowsWhenInitialPeakCentreCannotBeFound() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345",
                                  std::vector<double>(644, std::numeric_limits<double>::quiet_NaN()));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"IvsQ_12345"});
    TS_ASSERT_THROWS(model.workspacesForPlotting(workspaces, alignmentOutputSelection()), std::runtime_error const &);
    TS_ASSERT(!Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345"));
    TS_ASSERT(!Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_profile"));
    TS_ASSERT(!Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_fitted_peak"));
    TS_ASSERT(!Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_peak_centre"));
  }

  void testAlignmentUsesInitialPeakCentreWhenGaussianFitCannotBeAttempted() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345", alignmentYValues(4, 7.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspaces = std::vector<PlottingWorkspace>{plottingWorkspace("IvsQ_12345", {"12345"})};
    auto const workspacesForPlotting = model.workspacesForPlotting(workspaces, alignmentOutputSelection());

    TS_ASSERT_EQUALS(workspacesForPlotting, std::vector<std::string>{"__isis_refl_align_IvsQ_12345"});
    auto group = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::WorkspaceGroup>(
        "__isis_refl_align_IvsQ_12345");
    TS_ASSERT_EQUALS(group->size(), 2);
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_profile"));
    TS_ASSERT(!Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_fitted_peak"));
    assertXValue("__isis_refl_align_IvsQ_12345_peak_centre", 0.0, 0);
  }

  void testAlignmentMapsProfileFitAndOptimizedPeakCentreToTheta() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345", alignmentYValues(100.35, 7.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto outputSelection = alignmentOutputSelection();
    outputSelection.alignmentXAxis = AlignmentXAxis::Theta;
    auto const workspaces = std::vector<PlottingWorkspace>{plottingWorkspace("IvsQ_12345", {"12345"})};
    auto const workspacesForPlotting = model.workspacesForPlotting(workspaces, outputSelection);

    TS_ASSERT_EQUALS(workspacesForPlotting, std::vector<std::string>{"__isis_refl_align_IvsQ_12345_theta"});
    auto const rawWorkspace =
        Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>("raw_input_name");
    auto const lowerTheta = rawWorkspace->spectrumInfo().twoTheta(100) * 90.0 / M_PI;
    auto const upperTheta = rawWorkspace->spectrumInfo().twoTheta(101) * 90.0 / M_PI;
    auto const expectedCentreTheta = lowerTheta + 0.35 * (upperTheta - lowerTheta);
    assertXValue("__isis_refl_align_IvsQ_12345_theta_profile", lowerTheta, 96);
    assertXValue("__isis_refl_align_IvsQ_12345_theta_peak_centre", expectedCentreTheta, 0, 1e-6);
    auto const profile = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_align_IvsQ_12345_theta_profile");
    auto const peakCentre = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_align_IvsQ_12345_theta_peak_centre");
    TS_ASSERT_EQUALS(profile->getAxis(0)->unit()->unitID(), "Degrees");
    TS_ASSERT_EQUALS(peakCentre->getAxis(0)->unit()->unitID(), "Degrees");
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_theta_fitted_peak"));
  }

  void testAlignmentMapsDetectorPositionsOnEitherSideOfBeamCentreToSignedTheta() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345", alignmentYValues(100.35, 7.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto const rawWorkspace =
        Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>("raw_input_name");
    setSpectrumDetectorYPosition(rawWorkspace, 100, -0.1);
    setSpectrumDetectorYPosition(rawWorkspace, 101, 0.1);
    auto outputSelection = alignmentOutputSelection();
    outputSelection.alignmentXAxis = AlignmentXAxis::Theta;

    PlottingModel{}.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}), outputSelection);

    auto const profileWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_align_IvsQ_12345_theta_profile");
    TS_ASSERT_LESS_THAN(profileWorkspace->x(0)[96], 0.0);
    TS_ASSERT_LESS_THAN(0.0, profileWorkspace->x(0)[97]);
  }

  void testAlignmentPeakCentreMarkerIgnoresInvalidProfileValues() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    auto yValues = alignmentYValues(100.35, 7.0);
    yValues[4] = std::numeric_limits<double>::quiet_NaN();
    createAlignmentInputWorkspace("raw_input_name", "12345", yValues);
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspaces = std::vector<PlottingWorkspace>{plottingWorkspace("IvsQ_12345", {"12345"})};
    model.workspacesForPlotting(workspaces, alignmentOutputSelection());

    auto marker = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_align_IvsQ_12345_peak_centre");
    TS_ASSERT(std::isfinite(marker->y(0)[0]));
    TS_ASSERT(std::isfinite(marker->y(0)[1]));
    TS_ASSERT_LESS_THAN(marker->y(0)[0], marker->y(0)[1]);
  }

  void testAlignmentCreatesOnePlotWorkspaceGroupPerSelectedWorkspace() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createConstantWorkspace("IvsQ_22345", -100.0, "22345");
    createAlignmentInputWorkspace("raw_input_name_1", "12345", alignmentYValues(100, 7.0));
    createAlignmentInputWorkspace("raw_input_name_2", "22345", alignmentYValues(110, 9.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name_1");
    associateProcessedInput("IvsQ_22345", "raw_input_name_2");
    auto model = PlottingModel{};
    auto const workspaces = std::vector<PlottingWorkspace>{plottingWorkspace("IvsQ_12345", {"12345"}),
                                                           plottingWorkspace("IvsQ_22345", {"22345"})};

    auto const workspacesForPlotting = model.workspacesForPlotting(workspaces, alignmentOutputSelection());

    auto const expected = std::vector<std::string>{"__isis_refl_align_IvsQ_12345", "__isis_refl_align_IvsQ_22345"};
    TS_ASSERT_EQUALS(workspacesForPlotting, expected);
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345"));
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_22345"));
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_12345_profile"));
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_align_IvsQ_22345_profile"));
  }

  void testBothPlotTypesUseSelectedPeriodOfProcessedInputGroup() {
    createConstantWorkspace("IvsQ_12345+12346_2", -100.0, "12345+12346");
    createAlignmentInputWorkspace("processed_input_1", "12345+12346", alignmentYValues(100, 3.0), 1);
    createAlignmentInputWorkspace("processed_input_2", "12345+12346", alignmentYValues(100, 10.0), 2);
    auto &ads = Mantid::API::AnalysisDataService::Instance();
    auto processedGroup = std::make_shared<Mantid::API::WorkspaceGroup>();
    processedGroup->addWorkspace(ads.retrieve("processed_input_1"));
    processedGroup->addWorkspace(ads.retrieve("processed_input_2"));
    ads.addOrReplace("processed_input", processedGroup);
    associateProcessedInput("IvsQ_12345+12346_2", "processed_input", "__TOF_processed");
    ads.remove("processed_input");
    auto const workspaces = std::vector<PlottingWorkspace>{plottingWorkspace("IvsQ_12345+12346_2", {"12345+12346"}, 2)};
    TS_ASSERT_EQUALS(PlottingModel{}.workspacesForPlotting(workspaces, alignmentOutputSelection()).size(), 1);
    TS_ASSERT_EQUALS(PlottingModel{}.workspacesForPlotting(workspaces, detectorMapOutputSelection()).size(), 1);
    assertYValue("__isis_refl_align_IvsQ_12345+12346_2_profile", 10.0, 96);
    assertYValue("__isis_refl_det_map_IvsQ_12345+12346_2", 10.0, 0, 96);
  }

  void testAlignmentReusesExistingGeneratedWorkspace() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345", alignmentYValues(100, 7.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"IvsQ_12345"});
    model.workspacesForPlotting(workspaces, alignmentOutputSelection());
    auto const firstWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::WorkspaceGroup>(
        "__isis_refl_align_IvsQ_12345");
    model.workspacesForPlotting(workspaces, alignmentOutputSelection());
    auto const secondWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::WorkspaceGroup>(
        "__isis_refl_align_IvsQ_12345");

    TS_ASSERT_EQUALS(firstWorkspace.get(), secondWorkspace.get());
  }

  void testAlignmentThrowsForUnsupportedInstrument() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createAlignmentInputWorkspace("raw_input_name", "12345", alignmentYValues(100, 7.0));
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto outputSelection = PlotOutputSelection{PlotOutputType::Alignment};
    outputSelection.alignmentXAxis = AlignmentXAxis::DetectorId;
    outputSelection.instrumentName = "UNKNOWN";

    TS_ASSERT_THROWS(model.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}), outputSelection),
                     std::invalid_argument const &);
  }

  void testDetectorMapUsesSelectedWorkspacesProcessedInput() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createDetectorMapInputWorkspace("raw_input_name", "12345", 10.0);
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"IvsQ_12345"});
    auto const workspacesForPlotting = model.workspacesForPlotting(workspaces, detectorMapOutputSelection());

    auto const expected = std::vector<std::string>{"__isis_refl_det_map_IvsQ_12345"};
    TS_ASSERT_EQUALS(workspacesForPlotting, expected);
    auto outputWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_det_map_IvsQ_12345");
    TS_ASSERT_EQUALS(outputWorkspace->getNumberHistograms(), 640);
    TS_ASSERT_DELTA(outputWorkspace->y(0)[0], 14.0, 1e-12);
    TS_ASSERT_DELTA((*(outputWorkspace->getAxis(1)))(0), 0.0, 1e-12);
  }

  void testDetectorMapCreatesOnePlotWorkspacePerSelectedWorkspace() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createConstantWorkspace("IvsQ_22345", -100.0, "22345");
    createDetectorMapInputWorkspace("raw_input_name_1", "12345", 10.0);
    createDetectorMapInputWorkspace("raw_input_name_2", "22345", 20.0);
    associateProcessedInput("IvsQ_12345", "raw_input_name_1");
    associateProcessedInput("IvsQ_22345", "raw_input_name_2");
    auto model = PlottingModel{};
    auto const workspaces = std::vector<PlottingWorkspace>{plottingWorkspace("IvsQ_12345", {"12345"}),
                                                           plottingWorkspace("IvsQ_22345", {"22345"})};
    auto const workspacesForPlotting = model.workspacesForPlotting(workspaces, detectorMapOutputSelection());

    auto const expected = std::vector<std::string>{"__isis_refl_det_map_IvsQ_12345", "__isis_refl_det_map_IvsQ_22345"};
    TS_ASSERT_EQUALS(workspacesForPlotting, expected);
    assertYValue("__isis_refl_det_map_IvsQ_12345", 14.0);
    assertYValue("__isis_refl_det_map_IvsQ_22345", 24.0);
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_det_map_IvsQ_12345"));
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist("__isis_refl_det_map_IvsQ_22345"));
  }

  void testDetectorMapCanConvertXAxisToLambda() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createDetectorMapInputWorkspace("raw_input_name", "12345", 10.0);
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspacesForPlotting =
        model.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}),
                                    detectorMapOutputSelection(DetectorMapXAxis::Lambda, DetectorMapYAxis::DetectorId));

    TS_ASSERT_EQUALS(workspacesForPlotting.size(), 1);
    auto outputWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_det_map_IvsQ_12345_lambda");
    TS_ASSERT_EQUALS(outputWorkspace->getAxis(0)->unit()->unitID(), "Wavelength");
  }

  void testDetectorMapCanUseThetaYAxis() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createDetectorMapInputWorkspace("raw_input_name", "12345", 10.0);
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    model.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}),
                                detectorMapOutputSelection(DetectorMapXAxis::TimeOfFlight, DetectorMapYAxis::Theta));

    auto outputWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_det_map_IvsQ_12345_theta");
    TS_ASSERT_DIFFERS((*(outputWorkspace->getAxis(1)))(0), 0.0);
    TS_ASSERT_EQUALS(outputWorkspace->getAxis(1)->unit()->unitID(), "Degrees");
  }

  void testDetectorMapReusesExistingGeneratedWorkspace() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createDetectorMapInputWorkspace("raw_input_name", "12345", 10.0);
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto const workspaces = plottingWorkspaces({"IvsQ_12345"});
    model.workspacesForPlotting(workspaces, detectorMapOutputSelection());
    auto const firstWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_det_map_IvsQ_12345");
    model.workspacesForPlotting(workspaces, detectorMapOutputSelection());
    auto const secondWorkspace = Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(
        "__isis_refl_det_map_IvsQ_12345");

    TS_ASSERT_EQUALS(firstWorkspace.get(), secondWorkspace.get());
  }

  void testGeneratedWorkspaceNamesPreservePlusPlusAndMinusMinusSuffixes() {
    createConstantWorkspace("IvsQ_12345++", -100.0, "12345++");
    createConstantWorkspace("IvsQ_12345--", -100.0, "12345--");
    createDetectorMapInputWorkspace("raw_input_name_plus", "12345++", 10.0);
    createDetectorMapInputWorkspace("raw_input_name_minus", "12345--", 20.0);
    associateProcessedInput("IvsQ_12345++", "raw_input_name_plus");
    associateProcessedInput("IvsQ_12345--", "raw_input_name_minus");
    auto model = PlottingModel{};
    auto const workspaces = std::vector<PlottingWorkspace>{plottingWorkspace("IvsQ_12345++", {"12345++"}),
                                                           plottingWorkspace("IvsQ_12345--", {"12345--"})};
    auto const workspacesForPlotting = model.workspacesForPlotting(workspaces, detectorMapOutputSelection());

    auto const expected =
        std::vector<std::string>{"__isis_refl_det_map_IvsQ_12345++", "__isis_refl_det_map_IvsQ_12345--"};
    TS_ASSERT_EQUALS(workspacesForPlotting, expected);
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist(expected[0]));
    TS_ASSERT(Mantid::API::AnalysisDataService::Instance().doesExist(expected[1]));
  }

  void testDetectorMapThrowsForUnsupportedInstrument() {
    createConstantWorkspace("IvsQ_12345", -100.0);
    createDetectorMapInputWorkspace("raw_input_name", "12345", 10.0);
    associateProcessedInput("IvsQ_12345", "raw_input_name");
    auto model = PlottingModel{};
    auto outputSelection = detectorMapOutputSelection();
    outputSelection.instrumentName = "UNKNOWN";

    TS_ASSERT_THROWS(model.workspacesForPlotting(plottingWorkspaces({"IvsQ_12345"}), outputSelection),
                     std::invalid_argument const &);
  }

private:
  PlotOutputSelection alignmentOutputSelection() {
    auto outputSelection = PlotOutputSelection{PlotOutputType::Alignment};
    outputSelection.alignmentXAxis = AlignmentXAxis::DetectorId;
    outputSelection.instrumentName = "POLREF";
    return outputSelection;
  }

  PlotOutputSelection detectorMapOutputSelection(DetectorMapXAxis xAxis = DetectorMapXAxis::TimeOfFlight,
                                                 DetectorMapYAxis yAxis = DetectorMapYAxis::DetectorId) {
    auto outputSelection = PlotOutputSelection{PlotOutputType::DetectorMap, xAxis, yAxis};
    outputSelection.instrumentName = "POLREF";
    return outputSelection;
  }

  std::vector<double> alignmentYValues(double const peakWorkspaceIndex, double const peakHeight) {
    auto values = std::vector<double>(644, 1.0);
    auto const sigma = 4.0;
    for (size_t index = 0; index < values.size(); ++index) {
      auto const offset = static_cast<double>(index) - peakWorkspaceIndex;
      values[index] += (peakHeight - 1.0) * std::exp(-0.5 * offset * offset / (sigma * sigma));
    }
    return values;
  }

  PlottingWorkspace plottingWorkspace(std::string workspaceName, std::vector<std::string> runNumbers,
                                      std::optional<int> periodNumber = std::nullopt,
                                      std::string const &workspaceGroupName = "") {
    auto context = runOutputContext(workspaceName,
                                    workspaceGroupName.empty() ? PlottingWorkspaceTreePath{0, 0, 0}
                                                               : PlottingWorkspaceTreePath{0, 0, 0, 0},
                                    workspaceGroupName);
    return {std::move(workspaceName), std::move(runNumbers), periodNumber, std::move(context)};
  }

  std::vector<PlottingWorkspace> plottingWorkspaces(std::vector<std::string> workspaceNames,
                                                    std::string const &workspaceGroupName = "") {
    auto plottingWorkspaces = std::vector<PlottingWorkspace>{};
    plottingWorkspaces.reserve(workspaceNames.size());
    for (auto const &workspaceName : workspaceNames) {
      auto workspace = plottingWorkspace(workspaceName, {"12345"}, std::nullopt, workspaceGroupName);
      workspace.context.scopeItems.at(PlotSelectionScope::Workspace).path.back() =
          static_cast<int>(plottingWorkspaces.size());
      plottingWorkspaces.emplace_back(std::move(workspace));
    }
    return plottingWorkspaces;
  }

  void createConstantWorkspace(std::string const &name, double yValue, std::string const &runNumber = "12345") {
    auto workspace = WorkspaceCreationHelper::create1DWorkspaceConstant(1, yValue, 0.0, false);
    workspace->mutableRun().addProperty("run_number", runNumber);
    Mantid::API::AnalysisDataService::Instance().addOrReplace(name, workspace);
  }

  void createAlignmentInputWorkspace(std::string const &name, std::string const &runNumber,
                                     std::vector<double> const &yValues,
                                     std::optional<int> const currentPeriod = std::nullopt) {
    auto workspace = WorkspaceCreationHelper::create2DWorkspaceWithFullInstrument(static_cast<int>(yValues.size()), 1,
                                                                                  false, false, true, "POLREF");
    workspace->mutableRun().addProperty("run_number", runNumber);
    if (currentPeriod) {
      workspace->mutableRun().addProperty("current_period", *currentPeriod);
    }
    for (size_t workspaceIndex = 0; workspaceIndex < yValues.size(); ++workspaceIndex) {
      workspace->mutableX(workspaceIndex)[0] = 0.0;
      workspace->mutableX(workspaceIndex)[1] = 1.0;
      workspace->mutableY(workspaceIndex)[0] = yValues[workspaceIndex];
      workspace->mutableE(workspaceIndex)[0] = 1.0;
      workspace->getSpectrum(workspaceIndex).addDetectorID(static_cast<int>(100 + workspaceIndex));
    }
    Mantid::API::AnalysisDataService::Instance().addOrReplace(name, workspace);
  }

  void createDetectorMapInputWorkspace(std::string const &name, std::string const &runNumber, double const yOffset,
                                       std::optional<int> const currentPeriod = std::nullopt) {
    auto workspace = WorkspaceCreationHelper::create2DWorkspaceWithFullInstrument(644, 3, false, false, true, "POLREF");
    workspace->mutableRun().addProperty("run_number", runNumber);
    if (currentPeriod) {
      workspace->mutableRun().addProperty("current_period", *currentPeriod);
    }
    for (size_t workspaceIndex = 0; workspaceIndex < workspace->getNumberHistograms(); ++workspaceIndex) {
      for (size_t bin = 0; bin < workspace->y(workspaceIndex).size(); ++bin) {
        workspace->mutableY(workspaceIndex)[bin] = yOffset + static_cast<double>(workspaceIndex);
        workspace->mutableE(workspaceIndex)[bin] = 1.0;
      }
    }
    Mantid::API::AnalysisDataService::Instance().addOrReplace(name, workspace);
  }

  void setSpectrumDetectorYPosition(Mantid::API::MatrixWorkspace_sptr const &workspace, size_t const workspaceIndex,
                                    double const yPosition) {
    auto &detectorInfo = workspace->mutableDetectorInfo();
    for (auto const detectorId : workspace->getSpectrum(workspaceIndex).getDetectorIDs()) {
      auto const detectorIndex = detectorInfo.indexOf(detectorId);
      auto const position = detectorInfo.position(detectorIndex);
      detectorInfo.setPosition(detectorIndex, {position.X(), yPosition, position.Z()});
    }
  }

  void associateProcessedInput(std::string const &outputName, std::string const &inputId,
                               std::string const &groupName = "TOF_processed") {
    auto &ads = Mantid::API::AnalysisDataService::Instance();
    auto output = ads.retrieveWS<Mantid::API::MatrixWorkspace>(outputName);
    output->mutableRun().addProperty("reflectometry_processed_tof_id", inputId);
    auto group = ads.doesExist(groupName) ? ads.retrieveWS<Mantid::API::WorkspaceGroup>(groupName)
                                          : std::make_shared<Mantid::API::WorkspaceGroup>();
    for (auto const &input : getMembers(ads.retrieve(inputId))) {
      input->mutableRun().addProperty("reflectometry_processed_tof_id", inputId);
      group->addWorkspace(input);
    }
    ads.addOrReplace(groupName, group);
  }

  void assertYValue(std::string const &workspaceName, double expected, size_t const binIndex = 0,
                    size_t const workspaceIndex = 0) {
    auto workspace =
        Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(workspaceName);
    TS_ASSERT_DELTA(workspace->y(workspaceIndex)[binIndex], expected, 1e-12);
  }

  void assertXValue(std::string const &workspaceName, double expected, size_t const workspaceIndex,
                    double const tolerance = 1e-12) {
    auto workspace =
        Mantid::API::AnalysisDataService::Instance().retrieveWS<Mantid::API::MatrixWorkspace>(workspaceName);
    TS_ASSERT_DELTA(workspace->x(0)[workspaceIndex], expected, tolerance);
  }
};
