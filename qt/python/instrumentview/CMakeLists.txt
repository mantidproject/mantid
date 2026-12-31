include(PythonPackageTargetFunctions)

add_python_package(instrumentview)

add_dependencies(instrumentview mantidqt)

# ctest targets
set(PYTHON_TEST_FILES
    instrumentview/test/test_component_selection_utils.py
    instrumentview/test/test_component_tree_model.py
    instrumentview/test/test_component_tree_presenter.py
    instrumentview/test/test_presenter.py
    instrumentview/test/test_model.py
    instrumentview/test/test_view.py
    instrumentview/test/test_instruments.py
    instrumentview/test/test_interactor_styles.py
    instrumentview/test/test_notebook_view.py
    instrumentview/test/test_notebook_presenter.py
    instrumentview/test/test_shape_widgets.py
    instrumentview/test/test_space_nav_controller.py
    instrumentview/Peaks/test/test_peak.py
    instrumentview/Peaks/test/test_detector_peaks.py
    instrumentview/Projections/test/test_projection.py
    instrumentview/Projections/test/test_cylindrical_projection.py
    instrumentview/Projections/test/test_SideBySide.py
    instrumentview/Projections/test/test_spherical_projection.py
    instrumentview/renderers/test/test_renderers.py
    instrumentview/renderers/test/test_side_by_side_shape_renderer.py
    instrumentview/isisreflectometry/test/test_reflectometry_instrument_view_presenter.py
    instrumentview/isisreflectometry/test/test_reflectometry_instrument_view_view.py
    instrumentview/alfview/test/test_alf_instrument_view_model.py
    instrumentview/alfview/test/test_alf_instrument_view_presenter.py
    instrumentview/alfview/test/test_alf_instrument_view_view.py
)

# Tests
set(PYUNITTEST_QT_API pyqt${MANTID_QT_VERSION})
pyunittest_add_test(${CMAKE_CURRENT_SOURCE_DIR} python.instrumentview ${PYTHON_TEST_FILES})
