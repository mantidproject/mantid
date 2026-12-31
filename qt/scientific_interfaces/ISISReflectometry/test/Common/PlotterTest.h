// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2019 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "../../../ISISReflectometry/GUI/Common/Plotter.h"
#include "../../../ISISReflectometry/GUI/Plotting/model/PlottingModel.h"
#include "MantidAPI/AlgorithmManager.h"
#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/FrameworkManager.h"
#include "MantidAPI/MatrixWorkspace.h"
#include "MantidAPI/Run.h"
#include "MantidKernel/ConfigService.h"
#include "MantidPythonInterface/core/GlobalInterpreterLock.h"
#include "MantidPythonInterface/core/WrapPython.h"
#include "MantidQtWidgets/Common/Python/Object.h"
#include <QWidget>
#include <boost/python/extract.hpp>
#include <boost/python/import.hpp>
#include <cxxtest/TestSuite.h>
#include <map>
#include <utility>

class PlotterTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static PlotterTest *createSuite() { return new PlotterTest(); }
  static void destroySuite(PlotterTest *suite) { delete suite; }

  PlotterTest() { Mantid::API::FrameworkManager::Instance(); }

  void setUp() override {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    boost::python::import("mantid.api").attr("FrameworkManager").attr("Instance")();
  }

  void tearDown() override {
    closeAllFigures();
    Mantid::API::AnalysisDataService::Instance().clear();
  }

  void testAlignmentPlotEventWorkspace() {
    using namespace MantidQt::CustomInterfaces::ISISReflectometry;
    closeAllFigures();
    prepareEventPlotWorkspaces();
    auto model = PlottingModel{};
    auto const outputs = model.workspacesForPlotting({{"IvsQ_31832_1", {"31832"}, 1, {}}},
                                                     PlotOutputSelection{PlotOutputType::Alignment});
    TS_ASSERT_EQUALS(outputs.size(), 1);
    TS_ASSERT_THROWS_NOTHING(
        Plotter{}.plot({outputs, alignmentPlotOptions(AlignmentXAxis::DetectorId, PlotLayout::Individual)}));
    TS_ASSERT_EQUALS(figureCount(), 1);
  }

  void testDetectorMapPlotEventWorkspace() {
    using namespace MantidQt::CustomInterfaces::ISISReflectometry;
    closeAllFigures();
    prepareEventPlotWorkspaces();
    auto model = PlottingModel{};
    auto const outputs = model.workspacesForPlotting({{"IvsQ_31832_1", {"31832"}, 1, {}}},
                                                     PlotOutputSelection{PlotOutputType::DetectorMap});
    TS_ASSERT_EQUALS(outputs.size(), 1);
    TS_ASSERT_THROWS_NOTHING(
        Plotter{}.plot({outputs, detectorMapPlotOptions(DetectorMapXAxis::TimeOfFlight, DetectorMapYAxis::DetectorId,
                                                        PlotLayout::Individual)}));
    TS_ASSERT_EQUALS(figureCount(), 1);
  }

  void testReflectometryPlot() {
    // Just test that it doesn't segfault when plotting as nothing is returned
    // or accessible from here to test
    auto alg = Mantid::API::AlgorithmManager::Instance().createUnmanaged("CreateSampleWorkspace");
    alg->initialize();
    alg->setProperty("OutputWorkspace", "ws1");
    alg->execute();

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Individual)});
  }

  void testReflectometryOverplotCreatesNewFigure() {
    closeAllFigures();
    createWorkspace("ws1");
    createWorkspace("ws2");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Individual)});
    TS_ASSERT_EQUALS(figureCount(), 1);

    plotter.plot({{"ws1", "ws2"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Overplot)});

    TS_ASSERT_EQUALS(figureCount(), 2);
  }

  void testReflectometryPlotWithParentWindowDoesNotThrow() {
    createWorkspace("ws1");
    QWidget parent;

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    TS_ASSERT_THROWS_NOTHING(
        plotter.plot({{"ws1"},
                      MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                          MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                          MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Individual),
                      &parent}));
  }

  void testHasActiveReflectometryFigureIgnoresNonReflectometryFigure() {
    closeAllFigures();
    createPlainMatplotlibLineFigure();

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;

    TS_ASSERT(!plotter.hasActiveReflectometryFigure());
    TS_ASSERT(!plotter.canOverplotActiveFigure());
  }

  void testHasActiveReflectometryFigureReturnsFalseWhenAllFiguresAreClosed() {
    closeAllFigures();

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;

    TS_ASSERT(!plotter.hasActiveReflectometryFigure());
  }

  void testCanOverplotActiveFigureAcceptsReflectometryFigure() {
    closeAllFigures();
    createWorkspace("ws1");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Individual)});

    TS_ASSERT(plotter.hasActiveReflectometryFigure());
    TS_ASSERT(plotter.canOverplotActiveFigure());
  }

  void testSpinAsymmetryPlotUsesConfiguredYAxisLabel() {
    closeAllFigures();
    createWorkspace("ws1");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1"},
                  MantidQt::CustomInterfaces::ISISReflectometry::spinAsymmetryPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Individual)});

    TS_ASSERT_EQUALS(currentFigureYAxisLabel(), "Spin Asymmetry");
  }

  void testAddingVerticallyTiledSpinAsymmetryPlotPreservesReflectivityYAxisLabel() {
    closeAllFigures();
    createWorkspace("reflectivity");
    createWorkspace("spin_asymmetry");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"reflectivity"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled)});
    plotter.plot({{"spin_asymmetry"},
                  MantidQt::CustomInterfaces::ISISReflectometry::spinAsymmetryPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled),
                  nullptr,
                  true,
                  true});

    TS_ASSERT_EQUALS(currentFigureYAxisLabelsExcludingColorbars(),
                     (std::vector<std::string>{"Reflectivity", "Spin Asymmetry"}));
  }

  void testDetectorMapPlotUsesConfiguredAxisLabels() {
    closeAllFigures();
    auto &config = Mantid::Kernel::ConfigService::Instance();
    auto const originalAutoDistribution = config.getString("graph1d.autodistribution");
    config.setString("graph1d.autodistribution", "On");
    createWorkspace("ws1", "Wavelength");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1"},
                  MantidQt::CustomInterfaces::ISISReflectometry::detectorMapPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapXAxis::Lambda,
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapYAxis::Theta,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Individual)});

    TS_ASSERT_EQUALS(currentFigureXAxisLabel(), R"(Wavelength ($\AA$))");
    TS_ASSERT_EQUALS(currentFigureYAxisLabel(), R"($\theta$ ($^\circ$))");
    TS_ASSERT_EQUALS(currentFigureColorbarLabel(), R"(Counts ($\AA$)$^{-1}$)");
    config.setString("graph1d.autodistribution", originalAutoDistribution);
  }

  void testTiledDetectorMapPlotUsesConfiguredYAxisLabelOnEveryPlotAxis() {
    closeAllFigures();
    createWorkspace("ws1");
    createWorkspace("ws2");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1", "ws2"},
                  MantidQt::CustomInterfaces::ISISReflectometry::detectorMapPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapXAxis::Lambda,
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapYAxis::Theta,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled)});

    auto const yAxisLabels = currentFigureYAxisLabelsExcludingColorbars();
    TS_ASSERT_EQUALS(yAxisLabels.size(), 2);
    for (auto const &yAxisLabel : yAxisLabels) {
      TS_ASSERT_EQUALS(yAxisLabel, R"($\theta$ ($^\circ$))");
    }
  }

  void testTiledDetectorMapPlotUsesSingleSharedColorbar() {
    closeAllFigures();
    createWorkspace("ws1");
    createWorkspace("ws2");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1", "ws2"},
                  MantidQt::CustomInterfaces::ISISReflectometry::detectorMapPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapXAxis::Lambda,
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapYAxis::Theta,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled)});

    TS_ASSERT_EQUALS(currentFigureColorbarCount(), 1);
  }

  void testTiledPlotKeepsWorkspaceGroupMembersOnSameAxis() {
    closeAllFigures();
    createWorkspaceGroup("alignment_1", {"alignment_1_raw", "alignment_1_calc", "alignment_1_peak"});
    createWorkspaceGroup("alignment_2", {"alignment_2_raw", "alignment_2_calc", "alignment_2_peak"});
    createWorkspaceGroup("alignment_3", {"alignment_3_raw", "alignment_3_calc", "alignment_3_peak"});

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"alignment_1", "alignment_2", "alignment_3"},
                  MantidQt::CustomInterfaces::ISISReflectometry::alignmentPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::AlignmentXAxis::DetectorId,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled)});

    auto const lineCounts = populatedAxisLineCounts();
    TS_ASSERT_EQUALS(lineCounts.size(), 3);
    for (auto const lineCount : lineCounts) {
      TS_ASSERT_EQUALS(lineCount, 3);
    }
  }

  void testAlignmentPlotUsesLineStylesForWorkspaceRoles() {
    closeAllFigures();
    createWorkspaceGroup("alignment_1", {"alignment_1_profile", "alignment_1_fitted_peak", "alignment_1_peak_centre"});

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"alignment_1"},
                  MantidQt::CustomInterfaces::ISISReflectometry::alignmentPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::AlignmentXAxis::DetectorId,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Individual)});

    TS_ASSERT_EQUALS(currentFigureLineStyles(), (std::vector<std::string>{"-", "--", ":"}));
  }

  void testVerticallyTiledPlotPlacesSecondAxisBelowFirstAxis() {
    closeAllFigures();
    createWorkspace("ws1");
    createWorkspace("ws2");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1", "ws2"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled),
                  nullptr,
                  false,
                  true});

    auto const axisPositions = currentFigureAxisPositionsExcludingColorbars();
    TS_ASSERT_EQUALS(axisPositions.size(), 2);
    TS_ASSERT_EQUALS(axisPositions[0], std::make_pair(0, 0));
    TS_ASSERT_EQUALS(axisPositions[1], std::make_pair(1, 0));
  }

  void testVerticallyTiledDetectorMapPlotPlacesSecondAxisBelowFirstAxis() {
    closeAllFigures();
    createWorkspace("ws1");
    createWorkspace("ws2");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1", "ws2"},
                  MantidQt::CustomInterfaces::ISISReflectometry::detectorMapPlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapXAxis::Lambda,
                      MantidQt::CustomInterfaces::ISISReflectometry::DetectorMapYAxis::Theta,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled),
                  nullptr,
                  false,
                  true});

    auto const axisPositions = currentFigureAxisPositionsExcludingColorbars();
    TS_ASSERT_EQUALS(axisPositions.size(), 2);
    TS_ASSERT_EQUALS(axisPositions[0], std::make_pair(0, 0));
    TS_ASSERT_EQUALS(axisPositions[1], std::make_pair(1, 0));
    auto const imageCounts = currentFigureImageCountsByPositionExcludingColorbars();
    TS_ASSERT_EQUALS(imageCounts.at(std::make_pair(0, 0)), 1);
    TS_ASSERT_EQUALS(imageCounts.at(std::make_pair(1, 0)), 1);
    TS_ASSERT_EQUALS(currentFigureColorbarCount(), 1);
  }

  void testTiledPlotsShareOnlyXAxisWhenRequested() {
    createWorkspace("ws1");
    createWorkspace("ws2");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1", "ws2"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled),
                  nullptr,
                  false,
                  false,
                  true,
                  false});

    TS_ASSERT(currentFigureAxesShare(0, 1, "get_shared_x_axes"));
    TS_ASSERT(!currentFigureAxesShare(0, 1, "get_shared_y_axes"));
  }

  void testTiledPlotsShareOnlyYAxisWhenRequested() {
    createWorkspace("ws1");
    createWorkspace("ws2");

    MantidQt::CustomInterfaces::ISISReflectometry::Plotter plotter;
    plotter.plot({{"ws1", "ws2"},
                  MantidQt::CustomInterfaces::ISISReflectometry::reflectivityCurvePlotOptions(
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotOutputType::ReflectivityCurve,
                      MantidQt::CustomInterfaces::ISISReflectometry::PlotLayout::Tiled),
                  nullptr,
                  false,
                  false,
                  false,
                  true});

    TS_ASSERT(!currentFigureAxesShare(0, 1, "get_shared_x_axes"));
    TS_ASSERT(currentFigureAxesShare(0, 1, "get_shared_y_axes"));
  }

  void testReflectivityOverplotThenTiledSpinAsymmetrySharesXAndPreservesIndependentY() {
    using namespace MantidQt::CustomInterfaces::ISISReflectometry;
    closeAllFigures();
    createWorkspace("reflectivity_up", "MomentumTransfer");
    createWorkspace("reflectivity_down", "MomentumTransfer");
    createWorkspace("asymmetry_one", "MomentumTransfer");
    createWorkspace("asymmetry_two", "MomentumTransfer");
    createPlainMatplotlibLineFigure();
    Plotter plotter;
    plotter.plot({{"reflectivity_up", "reflectivity_down"},
                  reflectivityCurvePlotOptions(PlotOutputType::ReflectivityCurve, PlotLayout::Overplot)});
    plotter.plot({{"asymmetry_one", "asymmetry_two"},
                  spinAsymmetryPlotOptions(PlotLayout::Tiled),
                  nullptr,
                  true,
                  true,
                  true,
                  false});

    TS_ASSERT_EQUALS(figureCount(), 2);
    TS_ASSERT_EQUALS(currentFigureYAxisLabelsExcludingColorbars(),
                     (std::vector<std::string>{"Reflectivity", "Spin Asymmetry", "Spin Asymmetry"}));
    TS_ASSERT_EQUALS(currentFigureAxisPositionsExcludingColorbars(),
                     (std::vector<std::pair<int, int>>{{0, 0}, {1, 0}, {0, 1}}));
    TS_ASSERT(currentFigureAxesShare(0, 1, "get_shared_x_axes"));
    TS_ASSERT(!currentFigureAxesShare(0, 1, "get_shared_y_axes"));
    TS_ASSERT(currentFigureAxesShare(0, 2, "get_shared_x_axes"));
    TS_ASSERT(!currentFigureAxesShare(0, 2, "get_shared_y_axes"));

    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const axes = pyplot.attr("gcf")().attr("axes");
    for (int index = 0; index < 3; ++index) {
      auto const axis = MantidQt::Widgets::Common::Python::Object(axes[index]);
      TS_ASSERT_EQUALS(MantidQt::Widgets::Common::Python::Len(axis.attr("tracked_workspaces")), index == 0 ? 2 : 1);
      TS_ASSERT_EQUALS(boost::python::extract<std::string>(axis.attr("get_xscale")())(), "log");
      TS_ASSERT_EQUALS(boost::python::extract<std::string>(axis.attr("get_yscale")())(), index == 0 ? "log" : "linear");
    }
  }

private:
  void prepareEventPlotWorkspaces() {
    auto load = Mantid::API::AlgorithmManager::Instance().createUnmanaged("LoadEventNexus");
    load->initialize();
    load->setPropertyValue("Filename", "POLREF00031832.nxs");
    load->setPropertyValue("OutputWorkspace", "TOF_processed");
    load->setProperty("LoadMonitors", true);
    load->execute();

    createWorkspace("IvsQ_31832_1", "MomentumTransfer");
    auto &ads = Mantid::API::AnalysisDataService::Instance();
    auto const input = ads.retrieveWS<Mantid::API::MatrixWorkspace>("TOF_processed_1");
    auto const output = ads.retrieveWS<Mantid::API::MatrixWorkspace>("IvsQ_31832_1");
    input->mutableRun().addProperty("reflectometry_processed_tof_id", input->getName());
    output->mutableRun().addProperty("reflectometry_processed_tof_id", input->getName());
  }

  void createWorkspace(std::string const &name, std::string const &xUnit = "TOF") {
    auto alg = Mantid::API::AlgorithmManager::Instance().createUnmanaged("CreateSampleWorkspace");
    alg->initialize();
    alg->setProperty("OutputWorkspace", name);
    alg->setProperty("XUnit", xUnit);
    alg->execute();
  }

  void createWorkspaceGroup(std::string const &groupName, std::vector<std::string> const &workspaceNames) {
    auto inputWorkspaces = std::string{};
    for (auto const &workspaceName : workspaceNames) {
      createWorkspace(workspaceName);
      if (!inputWorkspaces.empty()) {
        inputWorkspaces += ",";
      }
      inputWorkspaces += workspaceName;
    }
    auto alg = Mantid::API::AlgorithmManager::Instance().createUnmanaged("GroupWorkspaces");
    alg->initialize();
    alg->setProperty("InputWorkspaces", inputWorkspaces);
    alg->setProperty("OutputWorkspace", groupName);
    alg->execute();
  }

  int figureCount() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figureNumbers = pyplot.attr("get_fignums")();
    return static_cast<int>(PySequence_Size(figureNumbers.ptr()));
  }

  bool currentFigureAxesShare(int const firstIndex, int const secondIndex, char const *sharedAxesGetter) {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const axes = pyplot.attr("gcf")().attr("axes");
    auto const firstAxis = MantidQt::Widgets::Common::Python::Object(axes[firstIndex]);
    auto const secondAxis = MantidQt::Widgets::Common::Python::Object(axes[secondIndex]);
    return boost::python::extract<bool>(firstAxis.attr(sharedAxesGetter)().attr("joined")(firstAxis, secondAxis))();
  }

  std::string currentFigureYAxisLabel() { return currentFigureAxisLabel(0, "get_ylabel"); }

  std::string currentFigureXAxisLabel() { return currentFigureAxisLabel(0, "get_xlabel"); }

  std::string currentFigureColorbarLabel() { return currentFigureAxisLabel(1, "get_ylabel"); }

  std::vector<std::string> currentFigureYAxisLabelsExcludingColorbars() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figure = MantidQt::Widgets::Common::Python::Object(pyplot.attr("gcf")());
    auto const axes = figure.attr("axes");
    auto const axesCount = MantidQt::Widgets::Common::Python::Len(axes);
    auto labels = std::vector<std::string>{};
    for (auto index = 0; index < axesCount; ++index) {
      auto const axis = MantidQt::Widgets::Common::Python::Object(axes[index]);
      auto const axisLabel = boost::python::extract<std::string>(axis.attr("get_label")())();
      if (isPlotAxis(axis, axisLabel)) {
        labels.emplace_back(boost::python::extract<std::string>(axis.attr("get_ylabel")())());
      }
    }
    return labels;
  }

  std::vector<std::pair<int, int>> currentFigureAxisPositionsExcludingColorbars() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figure = MantidQt::Widgets::Common::Python::Object(pyplot.attr("gcf")());
    auto const axes = figure.attr("axes");
    auto const axesCount = MantidQt::Widgets::Common::Python::Len(axes);
    auto positions = std::vector<std::pair<int, int>>{};
    for (auto index = 0; index < axesCount; ++index) {
      auto const axis = MantidQt::Widgets::Common::Python::Object(axes[index]);
      auto const axisLabel = boost::python::extract<std::string>(axis.attr("get_label")())();
      if (isPlotAxis(axis, axisLabel)) {
        positions.emplace_back(boost::python::extract<int>(axis.attr("_mantid_tiled_row"))(),
                               boost::python::extract<int>(axis.attr("_mantid_tiled_col"))());
      }
    }
    return positions;
  }

  bool isPlotAxis(MantidQt::Widgets::Common::Python::Object const &axis, std::string const &axisLabel) {
    return axisLabel != "<colorbar>" && PyObject_HasAttrString(axis.ptr(), "_colorbar") == 0 &&
           !(axisLabel == "mantid" && MantidQt::Widgets::Common::Python::Len(axis.attr("get_lines")()) == 0 &&
             MantidQt::Widgets::Common::Python::Len(axis.attr("get_images")()) == 0);
  }

  std::map<std::pair<int, int>, int> currentFigureImageCountsByPositionExcludingColorbars() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figure = MantidQt::Widgets::Common::Python::Object(pyplot.attr("gcf")());
    auto const axes = figure.attr("axes");
    auto const axesCount = MantidQt::Widgets::Common::Python::Len(axes);
    auto imageCounts = std::map<std::pair<int, int>, int>{};
    for (auto index = 0; index < axesCount; ++index) {
      auto const axis = MantidQt::Widgets::Common::Python::Object(axes[index]);
      auto const axisLabel = boost::python::extract<std::string>(axis.attr("get_label")())();
      if (isPlotAxis(axis, axisLabel)) {
        auto const position = std::make_pair(boost::python::extract<int>(axis.attr("_mantid_tiled_row"))(),
                                             boost::python::extract<int>(axis.attr("_mantid_tiled_col"))());
        imageCounts[position] = static_cast<int>(MantidQt::Widgets::Common::Python::Len(axis.attr("get_images")()));
      }
    }
    return imageCounts;
  }

  int currentFigureColorbarCount() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figure = MantidQt::Widgets::Common::Python::Object(pyplot.attr("gcf")());
    auto const axes = figure.attr("axes");
    auto const axesCount = MantidQt::Widgets::Common::Python::Len(axes);
    auto count = 0;
    for (auto index = 0; index < axesCount; ++index) {
      auto const axis = MantidQt::Widgets::Common::Python::Object(axes[index]);
      auto const axisLabel = boost::python::extract<std::string>(axis.attr("get_label")())();
      if (axisLabel == "<colorbar>" || PyObject_HasAttrString(axis.ptr(), "_colorbar") != 0) {
        ++count;
      }
    }
    return count;
  }

  std::string currentFigureAxisLabel(int const axisIndex, char const *labelGetter) {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figure = MantidQt::Widgets::Common::Python::Object(pyplot.attr("gcf")());
    auto const axes = figure.attr("axes");
    auto const axis = MantidQt::Widgets::Common::Python::Object(axes[axisIndex]);
    return boost::python::extract<std::string>(axis.attr(labelGetter)());
  }

  std::vector<int> populatedAxisLineCounts() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figure = MantidQt::Widgets::Common::Python::Object(pyplot.attr("gcf")());
    auto const axes = figure.attr("axes");
    auto const axesCount = MantidQt::Widgets::Common::Python::Len(axes);
    auto lineCounts = std::vector<int>{};
    for (auto index = 0; index < axesCount; ++index) {
      auto const axis = MantidQt::Widgets::Common::Python::Object(axes[index]);
      auto const lineCount = static_cast<int>(MantidQt::Widgets::Common::Python::Len(axis.attr("get_lines")()));
      if (lineCount > 0) {
        lineCounts.emplace_back(lineCount);
      }
    }
    return lineCounts;
  }

  std::vector<std::string> currentFigureLineStyles() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const figure = MantidQt::Widgets::Common::Python::Object(pyplot.attr("gcf")());
    auto const containers = MantidQt::Widgets::Common::Python::Object(figure.attr("axes")[0]).attr("containers");
    auto lineStyles = std::vector<std::string>{};
    for (auto index = 0; index < MantidQt::Widgets::Common::Python::Len(containers); ++index) {
      auto const dataLine = MantidQt::Widgets::Common::Python::Object(containers[index][0]);
      lineStyles.emplace_back(boost::python::extract<std::string>(dataLine.attr("get_linestyle")())());
    }
    return lineStyles;
  }

  void closeAllFigures() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    pyplot.attr("close")("all");
  }

  void createPlainMatplotlibLineFigure() {
    Mantid::PythonInterface::GlobalInterpreterLock lock;
    MantidQt::Widgets::Common::Python::Object pyplot{
        MantidQt::Widgets::Common::Python::NewRef(PyImport_ImportModule("matplotlib.pyplot"))};
    auto const result = pyplot.attr("subplots")();
    auto const axis = MantidQt::Widgets::Common::Python::Object(result[1]);
    MantidQt::Widgets::Common::Python::List xValues;
    xValues.append(0.0);
    xValues.append(1.0);
    MantidQt::Widgets::Common::Python::List yValues;
    yValues.append(0.0);
    yValues.append(1.0);
    axis.attr("plot")(xValues, yValues);
  }
};
