# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
"""Unit tests for the PointCloudRenderer and ShapeRenderer classes."""

import gc
import unittest
import weakref
from unittest.mock import MagicMock, patch

import numpy as np
import pyvista as pv
from scipy.spatial.transform import Rotation
from vtkmodules.vtkFiltersHybrid import vtkPolyDataSilhouette
from vtkmodules.vtkRenderingCore import vtkCamera

from mantid.geometry import GeometryShape
from mantid.kernel import Quat, V3D
from mantid.simpleapi import CreateSampleWorkspace
from instrumentview.renderers.base_renderer import InstrumentRenderer
from instrumentview.renderers.point_cloud_renderer import PointCloudRenderer
from instrumentview.renderers.side_by_side_shape_renderer import SideBySideShapeRenderer
from instrumentview.renderers.shape_renderer import (
    ShapeRenderer,
    _triangles_to_verts_faces,
    _make_fallback_shape,
    _orient_faces_consistently,
    _shape_depths,
    _extract_quad_from_cylinder_shapeinfo,
    _extract_quad_from_cuboid_shapeinfo,
)
from instrumentview.Projections.ProjectionType import ProjectionType


class TestPointCloudRenderer(unittest.TestCase):
    """Tests for the PointCloudRenderer (original rendering mode)."""

    def setUp(self):
        self.renderer = PointCloudRenderer()
        self.positions = np.array([[1.0, 2.0, 3.0], [4.0, 5.0, 6.0], [7.0, 8.0, 9.0]])

    def test_is_instrument_renderer(self):
        self.assertIsInstance(self.renderer, InstrumentRenderer)

    def test_build_detector_mesh_returns_polydata(self):
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        self.assertIsInstance(mesh, pv.PolyData)
        self.assertEqual(mesh.number_of_points, 3)

    def test_build_masked_mesh_returns_polydata(self):
        mesh = self.renderer.build_masked_mesh(self.positions, False)
        self.assertIsInstance(mesh, pv.PolyData)
        self.assertEqual(mesh.number_of_points, 3)

    def test_set_detector_scalars_sets_point_data(self):
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        counts = np.array([10, 20, 30])
        self.renderer.set_detector_scalars(mesh, counts, "Counts")
        np.testing.assert_array_equal(mesh.point_data["Counts"], counts)

    def test_add_detector_mesh_to_plotter_calls_add_mesh(self):
        plotter = MagicMock()
        plotter.off_screen = True
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        self.renderer.add_detector_mesh_to_plotter(plotter, mesh, scalars="Counts")
        plotter.add_mesh.assert_called_once()
        call_kwargs = plotter.add_mesh.call_args[1]
        self.assertTrue(call_kwargs["render_points_as_spheres"])
        self.assertEqual(call_kwargs["point_size"], 15)

    def test_detector_mesh_is_the_pick_target(self):
        """There is no separate invisible overlay: VTK skips props of zero opacity."""
        plotter = MagicMock()
        plotter.off_screen = True
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        self.renderer.add_detector_mesh_to_plotter(plotter, mesh, scalars="Counts")
        self.assertTrue(plotter.add_mesh.call_args[1]["pickable"])

    def test_add_masked_mesh_empty_does_not_add(self):
        plotter = MagicMock()
        empty = pv.PolyData()
        self.renderer.add_masked_mesh_to_plotter(plotter, empty)
        plotter.add_mesh.assert_not_called()

    def test_add_masked_mesh_nonempty_adds(self):
        plotter = MagicMock()
        mesh = self.renderer.build_masked_mesh(self.positions, False)
        self.renderer.add_masked_mesh_to_plotter(plotter, mesh)
        plotter.add_mesh.assert_called_once()

    # --------------------------------------------------------------- picking

    def _make_mock_plotter(self, off_screen=False):
        plotter = MagicMock()
        plotter.off_screen = off_screen
        plotter.iren.get_event_position.return_value = (100, 200)
        return plotter

    @patch("instrumentview.renderers.point_cloud_renderer.vtkPointPicker")
    def test_get_callback_tied_to_detector_index_off_screen_returns_noop(self, mock_picker_cls):
        plotter = self._make_mock_plotter(off_screen=True)
        callback = MagicMock()

        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback)

        self.assertTrue(callable(observer_fn))
        observer_fn(None, None)
        callback.assert_not_called()
        mock_picker_cls.assert_not_called()

    @patch("instrumentview.renderers.point_cloud_renderer.vtkPointPicker")
    def test_get_callback_tied_to_detector_index_click_returns_callback(self, mock_picker_cls):
        plotter = self._make_mock_plotter()

        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, MagicMock())

        self.assertTrue(callable(observer_fn))
        mock_picker_cls.return_value.SetTolerance.assert_called_once_with(self.renderer._effective_picking_tolerance(False))

    @patch("instrumentview.renderers.point_cloud_renderer.vtkPointPicker")
    def test_get_callback_tied_to_detector_index_click_fires_callback_on_hit(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.Pick.return_value = 1
        mock_picker.GetPointId.return_value = 5
        plotter = self._make_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback)
        observer_fn(None, None)
        callback.assert_called_once_with(5)

    @patch("instrumentview.renderers.point_cloud_renderer.vtkPointPicker")
    def test_get_callback_tied_to_detector_index_click_does_not_fire_on_miss(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.Pick.return_value = 0
        plotter = self._make_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback)
        observer_fn(None, None)
        callback.assert_not_called()

    @patch("instrumentview.renderers.point_cloud_renderer.vtkPointPicker")
    def test_get_callback_tied_to_detector_index_hover_fires_callback_when_point_found(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.GetPointId.return_value = 3
        mock_picker.Pick.return_value = 3
        plotter = self._make_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback, hover=True)
        observer_fn(None, None)
        callback.assert_called_once_with(3)

    @patch("instrumentview.renderers.point_cloud_renderer.vtkPointPicker")
    def test_get_callback_tied_to_detector_index_hover_does_not_fire_when_no_point(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.GetPointId.return_value = -1
        mock_picker.Pick.return_value = -1
        plotter = self._make_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback, hover=True)
        observer_fn(None, None)
        callback.assert_not_called()

    def _build_highlight_plotter(self):
        """Return a mock plotter with the detector mesh and highlight actor already added."""
        plotter = MagicMock()
        plotter.off_screen = False
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        self.renderer.set_detector_scalars(mesh, np.array([10.0, 20.0, 30.0]), "Counts")
        self.renderer.add_detector_mesh_to_plotter(plotter, mesh, scalars="Counts")
        self.renderer.create_picked_highlight_actor(plotter)
        plotter.reset_mock()
        return plotter

    def test_create_picked_highlight_actor_starts_hidden_with_halo_styling(self):
        plotter = MagicMock()
        plotter.off_screen = False
        self.renderer.create_picked_highlight_actor(plotter)

        self.assertIsNotNone(self.renderer._picked_highlight_actor)
        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(False)

        halo_call = plotter.add_points.call_args
        self.assertEqual(halo_call[1]["color"], self.renderer._PICKED_HIGHLIGHT_COLOUR)
        self.assertEqual(halo_call[1]["point_size"], self.renderer._PICKED_HALO_POINT_SIZE)
        self.assertFalse(halo_call[1]["pickable"])
        self.assertTrue(halo_call[1]["render_points_as_spheres"])

    def test_picked_highlight_halo_is_a_ring_not_a_disc(self):
        """A filled halo would cover the counts colour of the detector it marks."""
        plotter = MagicMock()
        plotter.off_screen = False
        self.renderer.create_picked_highlight_actor(plotter)

        shader = plotter.add_points.return_value.GetShaderProperty.return_value
        shader.AddFragmentShaderReplacement.assert_called_once()
        marker, replace_first, source, replace_all = shader.AddFragmentShaderReplacement.call_args[0]
        self.assertEqual(marker, "//VTK::Color::Impl")
        self.assertTrue(replace_first)
        self.assertFalse(replace_all)
        # The marker has to survive in the replacement, or VTK cannot substitute
        # its own colour code afterwards.
        self.assertIn(marker, source)
        self.assertIn("discard", source)

    def test_halo_hole_matches_the_detector_point(self):
        """The hole exposes the detector's own point, so it is sized from it.

        The shader works in fractions of the sprite's radius, so the hole is
        expressed as the squared ratio of the two sizes.
        """
        self.assertEqual(self.renderer._PICKED_HALO_HOLE_SIZE, self.renderer._DETECTOR_POINT_SIZE)
        self.assertLess(self.renderer._PICKED_HALO_HOLE_SIZE, self.renderer._PICKED_HALO_POINT_SIZE)
        expected = (self.renderer._PICKED_HALO_HOLE_SIZE / self.renderer._PICKED_HALO_POINT_SIZE) ** 2
        self.assertIn(f"{expected:.4f}", self.renderer._halo_ring_shader())

    def test_update_picked_highlight_hides_actor_when_nothing_picked(self):
        plotter = self._build_highlight_plotter()
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 0, 0]))
        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(False)

    def test_update_picked_highlight_shows_halo_at_picked_points(self):
        plotter = self._build_highlight_plotter()
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1, 1]))

        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(True)
        np.testing.assert_allclose(self.renderer._picked_highlight_mesh.points, self.positions[[1, 2]])

    def test_update_picked_highlight_reuses_the_same_actor(self):
        """Removing an actor releases graphics resources, which is not thread safe."""
        plotter = self._build_highlight_plotter()
        mesh = self.renderer.build_detector_mesh(self.positions, False)
        actor = self.renderer._picked_highlight_actor

        self.renderer.update_picked_highlight(plotter, mesh, np.array([1, 0, 0]))
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 0, 1]))
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 0, 0]))

        self.assertIs(self.renderer._picked_highlight_actor, actor)
        plotter.remove_actor.assert_not_called()
        plotter.add_points.assert_not_called()
        np.testing.assert_allclose(self.renderer._picked_highlight_mesh.points, self.positions[[2]])

    def test_halo_is_larger_than_the_detector_point(self):
        """The halo has to out-bulge its neighbours' sprites to survive a packed instrument.

        The depth a sphere sprite writes follows its screen size, so a halo no bigger
        than a detector point would sit at the same depth as the detectors crowding it
        and be overdrawn by them.
        """
        self.assertGreater(self.renderer._PICKED_HALO_POINT_SIZE, self.renderer._DETECTOR_POINT_SIZE)


class TestTrianglesToVertsFaces(unittest.TestCase):
    """Tests for the _triangles_to_verts_faces helper."""

    def test_single_triangle(self):
        raw = np.array([[[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]])
        verts, faces = _triangles_to_verts_faces(raw)
        self.assertEqual(verts.shape[0], 3)
        self.assertEqual(faces.shape, (1, 3))

    def test_shared_vertices_are_deduplicated(self):
        # Two triangles sharing an edge (2 shared vertices)
        raw = np.array(
            [
                [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]],
                [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [1.0, 1.0, 0.0]],
            ]
        )
        verts, faces = _triangles_to_verts_faces(raw)
        self.assertEqual(verts.shape[0], 4)  # 4 unique vertices
        self.assertEqual(faces.shape, (2, 3))

    def test_face_indices_valid(self):
        raw = np.array([[[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]])
        verts, faces = _triangles_to_verts_faces(raw)
        # Face indices must be in range [0, n_verts)
        self.assertTrue(np.all(faces >= 0))
        self.assertTrue(np.all(faces < len(verts)))

    def test_reconstructed_triangles_match_original(self):
        """Verify that verts[faces] reproduces the original triangle coordinates."""
        raw = np.array(
            [
                [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]],
                [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [1.0, 1.0, 0.0]],
            ]
        )
        verts, faces = _triangles_to_verts_faces(raw)
        reconstructed = verts[faces]  # (n_tri, 3, 3)
        np.testing.assert_allclose(reconstructed, raw)


class TestFallbackShape(unittest.TestCase):
    def test_returns_tetrahedron(self):
        verts, faces, face_size = _make_fallback_shape()
        self.assertEqual(verts.shape, (4, 3))
        self.assertEqual(faces.shape, (4, 3))
        self.assertEqual(face_size, 3)

    def test_is_consistently_wound(self):
        """It is silhouetted like any other shape, so its winding has to agree too."""
        verts, faces, _ = _make_fallback_shape()
        self.assertIn(_outward_fraction(verts, faces), (0.0, 1.0))


def _outward_fraction(verts, faces):
    """Fraction of triangles whose normal points away from the shape's centroid.

    A closed convex solid is consistently wound exactly when this is 0 or 1 —
    all triangles facing out, or all facing in.  Which of the two does not
    matter to the silhouette, only that they agree.
    """
    tri = verts[faces]
    normals = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    outward = np.einsum("ij,ij->i", normals, tri.mean(axis=1) - verts.mean(axis=0))
    return float(np.count_nonzero(outward > 0)) / len(faces)


class TestShapeDepths(unittest.TestCase):
    """Tests for _shape_depths, which sizes the picked outline's lift."""

    @staticmethod
    def _cache(*extents):
        no_faces = np.zeros((0, 3), dtype=np.int64)
        return {i: (np.array([[0.0, 0.0, 0.0], [e, 0.0, 0.0]]), no_faces, 3) for i, e in enumerate(extents)}

    def test_is_the_whole_across_corner_size(self):
        """A silhouette runs front to back, so clearing the neighbours takes a whole detector."""
        self.assertEqual(_shape_depths(self._cache(0.5, 2.0)), {0: 0.5, 1: 2.0})

    def test_measures_across_the_corners(self):
        """A detector can be turned any way round, so its longest axis is the one that counts."""
        cache = {0: (np.array([[0.0, 0.0, 0.0], [3.0, 4.0, 0.0]]), np.zeros((0, 3), dtype=np.int64), 3)}
        self.assertAlmostEqual(_shape_depths(cache)[0], 5.0)

    def test_keeps_shapes_apart(self):
        """One outsized shape must not set the lift for every other detector."""
        self.assertEqual(_shape_depths(self._cache(0.02, 40.0))[0], 0.02)

    def test_is_empty_without_shapes(self):
        self.assertEqual(_shape_depths({}), {})


class TestOrientFacesConsistently(unittest.TestCase):
    """Tests for _orient_faces_consistently."""

    @staticmethod
    def _mixed_wound_cube():
        """A cube with every other triangle flipped, as getMesh() returns them."""
        cube = pv.Cube().triangulate().clean()
        verts = np.asarray(cube.points, dtype=np.float64)
        faces = cube.faces.reshape(-1, 4)[:, 1:].astype(np.int64)
        faces[::2] = faces[::2][:, ::-1]
        return verts, faces

    def test_rewinds_a_mixed_wound_solid(self):
        verts, faces = self._mixed_wound_cube()
        self.assertNotIn(_outward_fraction(verts, faces), (0.0, 1.0))

        oriented = _orient_faces_consistently(verts, faces)

        self.assertIn(_outward_fraction(verts, oriented), (0.0, 1.0))
        self.assertEqual(oriented.shape, faces.shape)

    def test_keeps_the_same_triangles(self):
        """The caller tiles these vertex indices per detector, so they must still index the same points."""
        verts, faces = self._mixed_wound_cube()

        oriented = _orient_faces_consistently(verts, faces)

        np.testing.assert_array_equal(np.sort(oriented, axis=1), np.sort(faces, axis=1))

    def test_mixed_winding_makes_a_cube_report_its_interior_edges_as_outline(self):
        """The defect this exists to prevent: the picked marker drawing a wireframe box.

        A silhouette takes an edge to be outline when the two triangles either
        side of it face opposite ways, so a cube seen from a corner should give
        the six edges of its hexagonal outline and no more.
        """
        verts, faces = self._mixed_wound_cube()
        camera = vtkCamera()
        camera.SetPosition(4.0, 3.0, 5.0)
        camera.SetFocalPoint(0.0, 0.0, 0.0)

        def silhouette_edges(face_array):
            vtk_faces = np.hstack([np.full((len(face_array), 1), 3, dtype=np.int64), face_array])
            sil = vtkPolyDataSilhouette()
            sil.SetInputData(pv.PolyData(verts, vtk_faces))
            sil.SetCamera(camera)
            sil.SetBorderEdges(True)
            sil.SetEnableFeatureAngle(False)
            sil.Update()
            return sil.GetOutput().GetNumberOfCells()

        self.assertGreater(silhouette_edges(faces), 6)
        self.assertEqual(silhouette_edges(_orient_faces_consistently(verts, faces)), 6)


class _CuboidShapeInfoHelpers:
    """Builders for mock cuboid ShapeInfo and checks on the quads made from it."""

    def _make_v3d(self, x, y, z):
        v = MagicMock()
        v.X.return_value = float(x)
        v.Y.return_value = float(y)
        v.Z.return_value = float(z)
        return v

    def _make_cuboid_si(self, x_min=-0.005, x_max=0.005, y_min=-0.005, y_max=0.005, z_front=-0.0005, z_back=0.0005):
        si = MagicMock()
        si.cuboidGeometry.return_value = {
            "leftFrontBottom": self._make_v3d(x_min, y_min, z_front),
            "leftFrontTop": self._make_v3d(x_min, y_max, z_front),
            "leftBackBottom": self._make_v3d(x_min, y_min, z_back),
            "rightFrontBottom": self._make_v3d(x_max, y_min, z_front),
        }
        return si

    def _make_cuboid_si_from_corners(self, lfb, rfb, lft, lbb):
        si = MagicMock()
        si.cuboidGeometry.return_value = {
            "leftFrontBottom": self._make_v3d(*lfb),
            "rightFrontBottom": self._make_v3d(*rfb),
            "leftFrontTop": self._make_v3d(*lft),
            "leftBackBottom": self._make_v3d(*lbb),
        }
        return si

    def _make_musr_si(self):
        """MUSR scintillator: 170 mm width along Z, 25 mm height along Y, 10 mm depth along X."""
        return self._make_cuboid_si_from_corners(
            lfb=(0.0, -0.0125, -0.085),
            rfb=(0.0, -0.0125, 0.085),
            lft=(0.0, 0.0125, -0.085),
            lbb=(0.01, -0.0125, -0.085),
        )

    def _quad_area(self, quad_verts):
        return np.linalg.norm(np.cross(quad_verts[1] - quad_verts[0], quad_verts[3] - quad_verts[0]))

    def _assert_quad_spans(self, quad_verts, expected_ranges):
        for axis, expected in enumerate(expected_ranges):
            np.testing.assert_allclose([quad_verts[:, axis].min(), quad_verts[:, axis].max()], expected, atol=1e-10)


class TestExtractQuadFromCuboidShapeinfo(_CuboidShapeInfoHelpers, unittest.TestCase):
    """Tests for _extract_quad_from_cuboid_shapeinfo."""

    def test_rectangular_cuboid_returns_quad(self):
        si = self._make_cuboid_si()
        result = _extract_quad_from_cuboid_shapeinfo(si)
        self.assertIsNotNone(result)
        quad_verts, quad_faces = result
        self.assertEqual(quad_verts.shape, (4, 3))
        self.assertEqual(quad_faces.shape, (1, 4))

    def test_quad_corners_derived_from_shapeinfo(self):
        """Quad X/Y extents should come directly from the ShapeInfo corner points."""
        si = self._make_cuboid_si(x_min=-0.01, x_max=0.01, y_min=-0.005, y_max=0.005)
        result = _extract_quad_from_cuboid_shapeinfo(si)
        self.assertIsNotNone(result)
        quad_verts, _ = result
        np.testing.assert_allclose(np.sort(np.unique(quad_verts[:, 0])), [-0.01, 0.01], atol=1e-10)
        np.testing.assert_allclose(np.sort(np.unique(quad_verts[:, 1])), [-0.005, 0.005], atol=1e-10)

    def test_quad_z_at_mid_depth(self):
        """Quad Z should be the midpoint of z_front and z_back."""
        si = self._make_cuboid_si(z_front=-0.002, z_back=0.006)
        result = _extract_quad_from_cuboid_shapeinfo(si)
        self.assertIsNotNone(result)
        quad_verts, _ = result
        np.testing.assert_allclose(quad_verts[:, 2], 0.002, atol=1e-10)

    def test_cube_shaped_detector_uses_xy_face(self):
        """Equal extents on all axes: quad must span X/Y at mid-Z."""
        s = 0.0127
        si = self._make_cuboid_si(x_min=-s, x_max=s, y_min=-s, y_max=s, z_front=-s, z_back=s)
        result = _extract_quad_from_cuboid_shapeinfo(si)
        self.assertIsNotNone(result)
        quad_verts, _ = result
        np.testing.assert_allclose(quad_verts[:, 2], 0.0, atol=1e-10)
        np.testing.assert_allclose(np.sort(np.unique(quad_verts[:, 0])), [-s, s], atol=1e-10)
        np.testing.assert_allclose(np.sort(np.unique(quad_verts[:, 1])), [-s, s], atol=1e-10)

    def test_zero_xy_extent_returns_none(self):
        """A degenerate cuboid with no XY extent should return None."""
        si = self._make_cuboid_si(x_min=0.0, x_max=0.0, y_min=0.0, y_max=0.0, z_front=-0.01, z_back=0.01)
        result = _extract_quad_from_cuboid_shapeinfo(si)
        self.assertIsNone(result)

    def test_exception_in_cuboid_geometry_returns_none(self):
        si = MagicMock()
        si.cuboidGeometry.side_effect = RuntimeError("bad shape")
        self.assertIsNone(_extract_quad_from_cuboid_shapeinfo(si))

    def test_standard_layout_vertices_unchanged(self):
        """Width along X, height along Y, depth along Z keeps the original vertex order."""
        si = self._make_cuboid_si(x_min=-0.01, x_max=0.01, y_min=-0.005, y_max=0.005, z_front=-0.001, z_back=0.001)
        quad_verts, quad_faces = _extract_quad_from_cuboid_shapeinfo(si)
        expected = [[-0.01, -0.005, 0.0], [0.01, -0.005, 0.0], [0.01, 0.005, 0.0], [-0.01, 0.005, 0.0]]
        np.testing.assert_allclose(quad_verts, expected, atol=1e-10)
        np.testing.assert_array_equal(quad_faces, [[0, 1, 2, 3]])

    def test_without_view_directions_the_largest_face_is_used(self):
        """OSIRIS silicon pixel: 1 mm wide along Z, so its 12.7 x 10.9 mm plate is drawn half-way across that."""
        si = self._make_cuboid_si_from_corners(
            lfb=(0.00635, -0.0054367, 0.0),
            rfb=(0.00635, -0.0054367, 0.001),
            lft=(0.00635, 0.0054367, 0.0),
            lbb=(-0.00635, -0.0054367, 0.0),
        )
        quad_verts, _ = _extract_quad_from_cuboid_shapeinfo(si)
        self._assert_quad_spans(quad_verts, [(-0.00635, 0.00635), (-0.0054367, 0.0054367), (0.0005, 0.0005)])
        self.assertAlmostEqual(self._quad_area(quad_verts), 0.0127 * 0.0108734, places=12)

    def test_the_face_seen_along_the_view_directions_is_chosen(self):
        """MUSR scintillator: seen along X it shows its 170 x 25 mm side, seen along Z its 25 x 10 mm end."""
        along_x = np.tile([-1.0, 0.0, 0.0], (5, 1))
        quad_verts, _ = _extract_quad_from_cuboid_shapeinfo(self._make_musr_si(), along_x)
        self._assert_quad_spans(quad_verts, [(0.005, 0.005), (-0.0125, 0.0125), (-0.085, 0.085)])

        along_z = np.tile([0.0, 0.0, 1.0], (5, 1))
        quad_verts, _ = _extract_quad_from_cuboid_shapeinfo(self._make_musr_si(), along_z)
        self._assert_quad_spans(quad_verts, [(0.0, 0.01), (-0.0125, 0.0125), (0.0, 0.0)])

    def test_larger_projected_area_beats_a_squarer_view_of_a_smaller_face(self):
        """A 4 x 92 mm plate seen almost edge-on loses to the 92 x 1 mm side facing the sample."""
        si = self._make_cuboid_si_from_corners(
            lfb=(0.0, 0.0, 0.0),
            rfb=(0.004, 0.0, 0.0),
            lft=(0.0, 0.0921, 0.0),
            lbb=(0.0, 0.0, 0.001),
        )
        # Projected areas: about 368 mm2 x 0.13 = 48 mm2 against 92 mm2 x 0.99 = 91 mm2.
        direction = np.array([-0.99, 0.0, -0.13]) / np.linalg.norm([-0.99, 0.0, -0.13])
        quad_verts, _ = _extract_quad_from_cuboid_shapeinfo(si, np.tile(direction, (3, 1)))
        self._assert_quad_spans(quad_verts, [(0.002, 0.002), (0.0, 0.0921), (0.0, 0.001)])

    def test_faces_under_one_percent_of_the_largest_are_never_chosen(self):
        """INTER pixel: its 0.3 um x 1 mm face points at the sample, but the 1 x 20 mm side is drawn."""
        si = self._make_cuboid_si_from_corners(
            lfb=(0.0, 0.0, 0.0),
            rfb=(-3e-7, 0.0, 0.0),
            lft=(0.0, 0.001, 0.0),
            lbb=(0.0, 0.0, -0.02),
        )
        quad_verts, _ = _extract_quad_from_cuboid_shapeinfo(si, np.tile([0.0, 0.0, 1.0], (3, 1)))
        self._assert_quad_spans(quad_verts, [(-1.5e-7, -1.5e-7), (0.0, 0.001), (-0.02, 0.0)])

    def test_rotated_cuboid_quad_lies_mid_thickness_across_face(self):
        """An off-axis cuboid gives a quad of the face's area, normal to the thin edge, through the centre."""
        rotation = Rotation.from_euler("xyz", [25.0, -40.0, 70.0], degrees=True)
        width, height, depth = np.array([0.02, 0.0, 0.0]), np.array([0.0, 0.03, 0.0]), np.array([0.0, 0.0, 0.004])
        lfb = np.array([0.1, -0.2, 0.3])
        si = self._make_cuboid_si_from_corners(
            lfb=lfb,
            rfb=lfb + rotation.apply(width),
            lft=lfb + rotation.apply(height),
            lbb=lfb + rotation.apply(depth),
        )
        quad_verts, _ = _extract_quad_from_cuboid_shapeinfo(si)
        self.assertAlmostEqual(self._quad_area(quad_verts), 0.02 * 0.03, places=12)
        normal = np.cross(quad_verts[1] - quad_verts[0], quad_verts[3] - quad_verts[0])
        thin_axis = rotation.apply(depth)
        self.assertAlmostEqual(abs(np.dot(normal, thin_axis)) / (np.linalg.norm(normal) * np.linalg.norm(thin_axis)), 1.0, places=10)
        box_centre = lfb + rotation.apply(width + height + depth) / 2.0
        np.testing.assert_allclose(quad_verts.mean(axis=0), box_centre, atol=1e-12)


class TestExtractQuadFromCylinderShapeinfo(unittest.TestCase):
    """Tests for _extract_quad_from_cylinder_shapeinfo."""

    def _make_v3d(self, x, y, z):
        v = MagicMock()
        v.X.return_value = float(x)
        v.Y.return_value = float(y)
        v.Z.return_value = float(z)
        return v

    def _make_cylinder_si(self, bottom_base=(0.0, 0.0, 0.0), axis=(0.0, 1.0, 0.0), radius=0.004, height=0.00203320):
        """Return a mock ShapeInfo whose cylinderGeometry() describes a cylinder."""
        si = MagicMock()
        si.cylinderGeometry.return_value = {
            "centreOfBottomBase": self._make_v3d(*bottom_base),
            "axis": self._make_v3d(*axis),
            "radius": radius,
            "height": height,
        }
        return si

    # --- WISH-like Y-axis cylinder (axis along local Y, bottom base at origin) ---

    def test_wish_cylinder_returns_quad(self):
        si = self._make_cylinder_si()
        result = _extract_quad_from_cylinder_shapeinfo(si)
        self.assertIsNotNone(result)
        quad_verts, quad_faces = result
        self.assertEqual(quad_verts.shape, (4, 3))
        self.assertEqual(quad_faces.shape, (1, 4))

    def test_wish_cylinder_quad_spans_correct_height(self):
        """Quad height (along Y axis) should equal cylinder height."""
        height = 0.00203320
        si = self._make_cylinder_si(axis=(0.0, 1.0, 0.0), height=height)
        quad_verts, _ = _extract_quad_from_cylinder_shapeinfo(si)
        y_min, y_max = quad_verts[:, 1].min(), quad_verts[:, 1].max()
        self.assertAlmostEqual(y_max - y_min, height, places=8)

    def test_wish_cylinder_quad_spans_correct_width(self):
        """Quad width (along the s_hat direction) should equal 2*radius."""
        radius = 0.004
        si = self._make_cylinder_si(axis=(0.0, 1.0, 0.0), radius=radius)
        quad_verts, _ = _extract_quad_from_cylinder_shapeinfo(si)
        x_min, x_max = quad_verts[:, 0].min(), quad_verts[:, 0].max()
        self.assertAlmostEqual(x_max - x_min, 2 * radius, places=8)

    def test_wish_cylinder_quad_lies_in_xy_plane(self):
        """For Y-axis cylinder, quad should lie in the local XY plane (z=0)."""
        si = self._make_cylinder_si(axis=(0.0, 1.0, 0.0))
        quad_verts, _ = _extract_quad_from_cylinder_shapeinfo(si)
        np.testing.assert_allclose(quad_verts[:, 2], 0.0, atol=1e-12)

    def test_wish_cylinder_normal_faces_negative_z(self):
        """Normal = e1 x e2 should point in the (0, 0, ±1) direction for Y-axis cylinder."""
        si = self._make_cylinder_si(axis=(0.0, 1.0, 0.0))
        quad_verts, _ = _extract_quad_from_cylinder_shapeinfo(si)
        e1 = quad_verts[1] - quad_verts[0]
        e2 = quad_verts[3] - quad_verts[0]
        normal = np.cross(e1, e2)
        normal /= np.linalg.norm(normal)
        self.assertAlmostEqual(abs(normal[2]), 1.0, places=6)

    # --- Z-axis cylinder (axis parallel to sample direction) ---

    def test_z_axis_cylinder_falls_back_gracefully(self):
        """Cylinder with axis parallel to sample dir (0,0,1) should still return a quad."""
        si = self._make_cylinder_si(axis=(0.0, 0.0, 1.0), bottom_base=(0.0, 0.0, -0.05), height=0.1)
        result = _extract_quad_from_cylinder_shapeinfo(si)
        self.assertIsNotNone(result)
        quad_verts, _ = result
        self.assertEqual(quad_verts.shape, (4, 3))

    # --- Error / degenerate cases ---

    def test_zero_axis_returns_none(self):
        si = self._make_cylinder_si(axis=(0.0, 0.0, 0.0))
        self.assertIsNone(_extract_quad_from_cylinder_shapeinfo(si))

    def test_exception_in_cylinder_geometry_returns_none(self):
        si = MagicMock()
        si.cylinderGeometry.side_effect = RuntimeError("bad shape")
        self.assertIsNone(_extract_quad_from_cylinder_shapeinfo(si))

    def test_quad_faces_correct_vertex_indices(self):
        si = self._make_cylinder_si()
        _, quad_faces = _extract_quad_from_cylinder_shapeinfo(si)
        np.testing.assert_array_equal(quad_faces[0], [0, 1, 2, 3])


class TestShapeRenderer(_CuboidShapeInfoHelpers, unittest.TestCase):
    """Tests for the ShapeRenderer class."""

    def setUp(self):
        self._workspace = self._refresh_render_with_mock_workspace(n_detectors=4)

    def test_is_instrument_renderer(self):
        self.assertIsInstance(self.renderer, InstrumentRenderer)

    def test_build_detector_mesh_auto_precomputes(self):
        """build_detector_mesh should auto-precompute if not already done."""
        model = self._create_mock_model(self._workspace, n_pickable=1)
        positions = np.array([[0.0, 0.0, 0.0]])
        mesh = self.renderer.build_detector_mesh(positions, False, model)
        self.assertTrue(self.renderer._precomputed)
        self.assertIsInstance(mesh, pv.PolyData)

    def test_precompute_and_build_mesh(self):
        """Integration test: create a mock workspace with detectors that have shapes
        and verify mesh assembly produces valid geometry."""

        # Test precomputing before building a mesh
        self.assertTrue(self.renderer._precomputed)
        self.assertGreater(len(self.renderer._shape_cache), 0)

        model = self._create_mock_model(self._workspace, n_pickable=4)
        positions = np.array([[0, 0, 0], [1, 0, 0], [0, 1, 0], [1, 1, 0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(positions, False, model)

        self.assertIsInstance(mesh, pv.PolyData)
        self.assertGreater(mesh.number_of_points, 0)
        self.assertGreater(mesh.number_of_cells, 0)

    def test_detector_mesh_is_the_pick_target(self):
        """Cell picking runs on the detector surface itself."""
        model = self._create_mock_model(self._workspace, n_pickable=4)
        positions = np.array([[0, 0, 0], [1, 0, 0], [0, 1, 0], [1, 1, 0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(positions, False, model)
        plotter = self._make_shape_mock_plotter()

        self.renderer.add_detector_mesh_to_plotter(plotter, mesh, scalars="Counts")

        self.assertTrue(plotter.add_mesh.call_args[1]["pickable"])
        self.assertGreater(mesh.number_of_cells, 0)
        self.assertEqual(len(self.renderer._cell_to_detector), mesh.number_of_cells)

    def test_cell_to_detector_mapping(self):
        """Verify that each cell in the assembled mesh maps to a valid detector index."""
        workspace = self._refresh_render_with_mock_workspace(n_detectors=3)

        model = self._create_mock_model(workspace, n_pickable=3)
        positions = np.array([[0, 0, 0], [1, 0, 0], [0, 1, 0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(positions, False, model)

        c2d = self.renderer._cell_to_detector
        self.assertIsNotNone(c2d)
        self.assertEqual(len(c2d), mesh.number_of_cells)
        # All mapped indices must be in {0, 1, 2}
        self.assertTrue(np.all(c2d >= 0))
        self.assertTrue(np.all(c2d < 3))

    def test_set_detector_scalars_cell_data(self):
        """Scalars should be repeated per-cell for each detector."""
        workspace = self._refresh_render_with_mock_workspace(n_detectors=2)

        model = self._create_mock_model(workspace, n_pickable=2)
        positions = np.array([[0, 0, 0], [1, 0, 0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(positions, False, model)

        counts = np.array([100, 200])
        self.renderer.set_detector_scalars(mesh, counts, "Counts")

        # Each detector has the same shape → same num faces. All cells belonging
        # to detector 0 should have value 100, all for detector 1 should have 200.
        cell_scalars = mesh.cell_data["Counts"]
        c2d = self.renderer._cell_to_detector
        for det_idx, expected in enumerate(counts):
            mask = c2d == det_idx
            np.testing.assert_array_equal(cell_scalars[mask], expected)

    def test_cuboid_face_follows_the_detector_rotation(self):
        """On the Z axis the scintillators show their end, unless turned so their side faces the sample."""
        positions = [[0.0, 0.0, 2.0], [0.0, 0.0, 3.0]]
        workspace = self._create_cuboid_workspace(self._make_musr_si(), positions, [Rotation.identity()] * 2)
        self._assert_quad_spans(self._cached_cuboid_quad(workspace), [(0.0, 0.01), (-0.0125, 0.0125), (0.0, 0.0)])

        # Turned 90 degrees about Y, each scintillator's local X axis points back at the sample.
        turned = [Rotation.from_euler("y", 90, degrees=True)] * 2
        workspace = self._create_cuboid_workspace(self._make_musr_si(), positions, turned)
        self._assert_quad_spans(self._cached_cuboid_quad(workspace), [(0.005, 0.005), (-0.0125, 0.0125), (-0.085, 0.085)])

    def test_cuboid_without_a_sample_is_drawn_as_its_largest_face(self):
        workspace = self._create_cuboid_workspace(self._make_musr_si(), [[0.0, 0.0, 2.0]], [Rotation.identity()])
        workspace.componentInfo().hasSample.return_value = False
        self._assert_quad_spans(self._cached_cuboid_quad(workspace), [(0.005, 0.005), (-0.0125, 0.0125), (-0.085, 0.085)])

    def test_empty_positions_returns_empty_mesh(self):
        self._refresh_render_with_mock_workspace(n_detectors=2)
        mesh = self.renderer.build_masked_mesh(np.empty((0, 3)), False, model=None)
        self.assertEqual(mesh.number_of_points, 0)

    def test_shape_deduplication(self):
        """Detectors sharing the same shape XML should reuse the cached template."""
        self._refresh_render_with_mock_workspace(n_detectors=10, same_shape=True)
        # Only 1 unique shape (plus potentially the fallback)
        # Since all share the same XML, cache should have exactly 1 entry
        self.assertEqual(len(self.renderer._shape_cache), 1)

    def test_add_detector_mesh_to_plotter(self):
        """Verify that add_detector_mesh_to_plotter adds a surface mesh without point rendering."""
        plotter = MagicMock()
        plotter.off_screen = True
        mesh = pv.Sphere()  # A valid surface mesh
        self.renderer._faces_per_detector = np.array([96])  # sphere has ~96 faces
        self.renderer.add_detector_mesh_to_plotter(plotter, mesh, scalars="Counts")
        plotter.add_mesh.assert_called_once()
        call_kwargs = plotter.add_mesh.call_args[1]
        # Shape renderer should NOT use render_points_as_spheres
        self.assertNotIn("render_points_as_spheres", call_kwargs)

    def test_set_detector_scalars_after_rebuild_with_fewer_detectors(self):
        """Rebuilding the detector mesh with fewer detectors should not cause
        an array shape mismatch in set_detector_scalars.

        The scalars are spread over cells through _cell_to_detector, so a map
        left over from the larger mesh would produce an array too long for it.
        """
        workspace = self._refresh_render_with_mock_workspace(n_detectors=6, same_shape=True)

        # First render: 6 detectors
        model_6 = self._create_mock_model(workspace, n_pickable=6)
        positions_6 = np.array([[i, 0, 0] for i in range(6)], dtype=np.float64)
        mesh_6 = self.renderer.build_detector_mesh(positions_6, False, model_6)
        self.renderer.set_detector_scalars(mesh_6, np.zeros(6), "Integrated Counts")

        # Second render: only 4 pickable detectors (e.g. 2 were masked)
        model_4 = self._create_mock_model(workspace, n_pickable=4)
        positions_4 = np.array([[i, 0, 0] for i in range(4)], dtype=np.float64)
        mesh_4 = self.renderer.build_detector_mesh(positions_4, False, model_4)

        # This must not raise despite the mesh having fewer cells than before
        self.renderer.set_detector_scalars(mesh_4, np.zeros(4), "Integrated Counts")
        self.assertEqual(len(mesh_4.cell_data["Integrated Counts"]), mesh_4.number_of_cells)

    def test_build_detector_mesh_projects_shape_vertices_for_cylindrical_projection(self):
        workspace = self._refresh_render_with_mock_workspace(n_detectors=1)

        projection = MagicMock()
        projection.project_points.side_effect = lambda points, apply_x_correction=True: np.column_stack(
            [points[:, 0] + 5.0, points[:, 1] - 3.0]
        )
        projection.u_period = 2 * np.pi

        model = self._create_mock_model(workspace, n_pickable=1)
        model.is_2d_projection = True
        model.projection_type = ProjectionType.CYLINDRICAL_Z
        model.active_projection = projection

        projected_centres = np.array([[5.0, -3.0, 0.0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(projected_centres, False, model)

        self.assertTrue(projection.project_points.called)
        self.assertLess(np.max(mesh.points[:, 0]), 6.0)
        self.assertGreater(np.min(mesh.points[:, 0]), 4.9)
        self.assertLess(np.max(mesh.points[:, 1]), -2.9)

    def test_build_detector_mesh_keeps_projected_shape_contiguous_across_seam(self):
        workspace = self._refresh_render_with_mock_workspace(n_detectors=1)

        projection = MagicMock()
        projection.u_period = 2 * np.pi

        # Alternate near -pi/+pi to emulate seam crossing while matching input vertex count.
        def seam_crossing_projection(points, apply_x_correction=True):
            n = len(points)
            xs = np.where(np.arange(n) % 2 == 0, -np.pi + 0.01, np.pi - 0.01)
            ys = np.linspace(0.0, 0.01, n)
            return np.column_stack([xs, ys]).astype(np.float64)

        projection.project_points.side_effect = seam_crossing_projection

        model = self._create_mock_model(workspace, n_pickable=1)
        model.is_2d_projection = True
        model.projection_type = ProjectionType.CYLINDRICAL_Z
        model.active_projection = projection

        # Centre close to +pi branch.
        projected_centres = np.array([[np.pi - 0.015, 0.0, 0.0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(projected_centres, False, model)

        x_span = float(np.max(mesh.points[:, 0]) - np.min(mesh.points[:, 0]))
        self.assertLess(x_span, 0.1)

    def test_build_detector_mesh_flip_beam_negates_world_z_before_projection(self):
        """In cylindrical projections, flip_beam=True must negate the world-space
        z-coordinate of each shape vertex before it is passed to project_points."""
        workspace = self._refresh_render_with_mock_workspace(n_detectors=1)
        # Override the stored 3D position so the flip is observable (z ≠ 0)
        self.renderer._all_positions_3d = np.array([[0.0, 0.0, 1.5]])

        model = self._create_mock_model(workspace, n_pickable=1)
        model.is_2d_projection = True
        model.projection_type = ProjectionType.CYLINDRICAL_Z
        positions = np.array([[0.0, 0.0, 0.0]], dtype=np.float64)

        def make_capturing_projection():
            proj = MagicMock()
            proj.u_period = 2 * np.pi
            calls = []

            def record(pts, apply_x_correction=True, _buf=calls):
                _buf.append(pts[:, 2].copy())
                return np.zeros((len(pts), 2))

            proj.project_points.side_effect = record
            return proj, calls

        proj_no_flip, z_no_flip_calls = make_capturing_projection()
        model.active_projection = proj_no_flip
        self.renderer.build_detector_mesh(positions, False, model)

        proj_flip, z_flip_calls = make_capturing_projection()
        model.active_projection = proj_flip
        self.renderer.build_detector_mesh(positions, True, model)

        z_no_flip = np.concatenate(z_no_flip_calls)
        z_flip = np.concatenate(z_flip_calls)

        # Without flip: world z comes from _all_positions_3d, so all values > 0
        self.assertTrue(np.all(z_no_flip > 0), f"Expected positive z without flip, got {z_no_flip}")
        # With flip: all world z values should be negated
        self.assertTrue(np.all(z_flip < 0), f"Expected negative z with flip, got {z_flip}")
        np.testing.assert_allclose(z_flip, -z_no_flip)

    def test_build_masked_mesh_flip_beam_negates_world_z_before_projection(self):
        """flip_beam=True should also negate world-space z for masked detector vertices
        before projection (same _assemble_mesh path as build_detector_mesh)."""

        workspace = self._refresh_render_with_mock_workspace(n_detectors=1)
        self.renderer._all_positions_3d = np.array([[0.0, 0.0, 2.0]])

        model = self._create_mock_model(workspace, n_pickable=0)
        model.is_2d_projection = True
        model.projection_type = ProjectionType.CYLINDRICAL_Z
        model.masked_detector_ids = np.array([0])
        positions = np.array([[0.0, 0.0, 0.0]], dtype=np.float64)

        def make_capturing_projection():
            proj = MagicMock()
            proj.u_period = 2 * np.pi
            calls = []

            def record(pts, apply_x_correction=True, _buf=calls):
                _buf.append(pts[:, 2].copy())
                return np.zeros((len(pts), 2))

            proj.project_points.side_effect = record
            return proj, calls

        proj_no_flip, z_no_flip_calls = make_capturing_projection()
        model.active_projection = proj_no_flip
        self.renderer.build_masked_mesh(positions, False, model)

        proj_flip, z_flip_calls = make_capturing_projection()
        model.active_projection = proj_flip
        self.renderer.build_masked_mesh(positions, True, model)

        z_no_flip = np.concatenate(z_no_flip_calls)
        z_flip = np.concatenate(z_flip_calls)

        self.assertTrue(np.all(z_no_flip > 0), f"Expected positive z without flip, got {z_no_flip}")
        self.assertTrue(np.all(z_flip < 0), f"Expected negative z with flip, got {z_flip}")
        np.testing.assert_allclose(z_flip, -z_no_flip)

    def _build_two_detector_mesh(self):
        """Build and return a 2-detector mesh."""
        workspace = self._refresh_render_with_mock_workspace(n_detectors=2)
        model = self._create_mock_model(workspace, n_pickable=2)
        positions = np.array([[0, 0, 0], [1, 0, 0]], dtype=np.float64)
        return self.renderer.build_detector_mesh(positions, False, model)

    def test_build_picked_highlight_mesh_none_when_nothing_picked(self):
        mesh = self._build_two_detector_mesh()
        self.assertIsNone(self.renderer._build_picked_highlight_mesh(mesh, np.array([0, 0])))

    def test_build_picked_highlight_mesh_traces_only_picked_detector(self):
        mesh = self._build_two_detector_mesh()
        outline = self.renderer._build_picked_highlight_mesh(mesh, np.array([0, 1]))

        self.assertIsNotNone(outline)
        self.assertGreater(outline.number_of_cells, 0)
        # Detector 1 sits at x=1, detector 0 at x=0, so the outline must not
        # stray back towards the unpicked detector.
        self.assertGreater(float(np.min(outline.points[:, 0])), 0.5)

    def test_build_picked_highlight_mesh_returns_a_surface_to_silhouette(self):
        """The outline is drawn from the picked surface, not from extracted edges.

        Edges are only right for a flat shape; a Raw Shapes detector is a closed
        solid whose edges include the ones behind it.  See
        _add_picked_highlight_actor.
        """
        mesh = self._build_two_detector_mesh()
        highlight = self.renderer._build_picked_highlight_mesh(mesh, np.array([0, 1]))

        self.assertGreater(highlight.n_faces, 0)
        self.assertEqual(highlight.n_lines, 0)
        self.assertEqual(highlight.n_verts, 0)

    def test_build_picked_highlight_mesh_carries_no_scalar_data(self):
        """Scalars inherited from the pickable mesh would override the solid highlight colour.

        The pickable mesh is a copy of the detector mesh, so it carries that
        mesh's counts.
        """
        mesh = self._build_two_detector_mesh()
        self.renderer.set_detector_scalars(mesh, np.array([10.0, 20.0]), "Integrated Counts")
        outline = self.renderer._build_picked_highlight_mesh(mesh, np.array([0, 1]))
        self.assertEqual(len(outline.cell_data.keys()), 0)
        self.assertEqual(len(outline.point_data.keys()), 0)

    def test_build_picked_highlight_mesh_falls_back_to_markers_above_cell_cap(self):
        """Too large to outline still means marked — a whole-bank selection is not self-evident."""
        mesh = self._build_two_detector_mesh()
        self.renderer._MAX_OUTLINE_CELLS = 1

        markers = self.renderer._build_picked_highlight_mesh(mesh, np.array([1, 1]))

        self.assertIsNotNone(markers)
        self.assertEqual(markers.number_of_points, 2)
        self.assertEqual(markers.n_lines, 0)
        # One marker per picked detector, and the detectors sit 1.0 apart in x.
        xs = np.sort(markers.points[:, 0])
        self.assertAlmostEqual(float(xs[1] - xs[0]), 1.0, places=6)

    def test_marker_fallback_covers_only_the_picked_detectors(self):
        mesh = self._build_two_detector_mesh()
        self.renderer._MAX_OUTLINE_CELLS = 1

        markers = self.renderer._build_picked_highlight_mesh(mesh, np.array([0, 1]))

        self.assertEqual(markers.number_of_points, 1)
        # Detector 1 sits at x=1, detector 0 at x=0.
        self.assertGreater(float(markers.points[0, 0]), 0.5)

    def test_marker_fallback_carries_no_scalar_data(self):
        """The markers share the highlight mesh with the outline, so inherited scalars would recolour them."""
        mesh = self._build_two_detector_mesh()
        self.renderer.set_detector_scalars(mesh, np.array([10.0, 20.0]), "Integrated Counts")
        self.renderer._MAX_OUTLINE_CELLS = 1

        markers = self.renderer._build_picked_highlight_mesh(mesh, np.array([1, 1]))

        self.assertEqual(len(markers.point_data.keys()), 0)
        self.assertEqual(len(markers.cell_data.keys()), 0)

    def test_empty_selection_stays_unmarked_above_the_cell_cap(self):
        """The cap must not turn an empty selection into a marker."""
        mesh = self._build_two_detector_mesh()
        self.renderer._MAX_OUTLINE_CELLS = 1
        self.assertIsNone(self.renderer._build_picked_highlight_mesh(mesh, np.array([0, 0])))

    def test_build_picked_highlight_mesh_none_when_cell_map_stale(self):
        mesh = self._build_two_detector_mesh()
        self.renderer._cell_to_detector = np.array([0])
        self.assertIsNone(self.renderer._build_picked_highlight_mesh(mesh, np.array([0, 1])))

    def test_create_picked_highlight_actor_uses_outline_styling(self):
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)

        call_kwargs = plotter.add_mesh.call_args[1]
        self.assertEqual(call_kwargs["color"], self.renderer._PICKED_HIGHLIGHT_COLOUR)
        self.assertEqual(call_kwargs["line_width"], self.renderer._PICKED_OUTLINE_WIDTH)
        self.assertFalse(call_kwargs["pickable"])
        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(False)

    def test_picked_outline_is_drawn_from_a_camera_facing_silhouette(self):
        """The outline has to follow the camera, so the filter stays in the pipeline.

        Evaluating it once would leave the outline tracing edges that rotated out
        of view.  Border edges are on so a flat quad still outlines; feature
        edges are off so a closed solid does not draw its interior creases.
        """
        plotter = self._make_shape_mock_plotter()
        camera = plotter.renderer.GetActiveCamera.return_value
        self.renderer.create_picked_highlight_actor(plotter)

        silhouette = self.renderer._picked_silhouette
        self.assertIsNotNone(silhouette)
        self.assertIs(silhouette.GetCamera(), camera)
        self.assertIs(silhouette.GetInput(), self.renderer._picked_highlight_mesh)
        self.assertTrue(silhouette.GetBorderEdges())
        self.assertFalse(silhouette.GetEnableFeatureAngle())
        outline_mapper = plotter.add_mesh.return_value.mapper
        outline_mapper.SetInputConnection.assert_called_once_with(silhouette.GetOutputPort())

    def _pick_one_detector_facing_the_camera(self):
        """Select a detector with the camera looking down -z, and return the plotter."""
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        camera = plotter.renderer.GetActiveCamera.return_value
        camera.SetPosition(0.0, 0.0, 10.0)
        camera.SetFocalPoint(0.0, 0.0, 0.0)
        self.renderer.create_picked_highlight_actor(plotter)
        self.renderer._picked_highlight_actor.reset_mock()
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1]))
        return plotter, camera

    def test_outline_is_lifted_towards_the_camera(self):
        """Level with the bank, most of a picked detector's outline is inside its neighbours.

        A solid's silhouette runs through its full depth, so the detectors flush
        against its sides cover all but its near edge, and the marker arrives as
        a couple of stray lines.
        """
        self._pick_one_detector_facing_the_camera()

        self.assertGreater(self.renderer._outline_push, 0.0)
        position = self.renderer._picked_highlight_actor.SetPosition.call_args[0]
        np.testing.assert_allclose(position, (0.0, 0.0, self.renderer._outline_push), atol=1e-12)

    def test_outline_lift_follows_the_camera(self):
        """It is a world-space move, so which way it goes changes as the view is rotated."""
        _, camera = self._pick_one_detector_facing_the_camera()
        actor = self.renderer._picked_highlight_actor
        actor.reset_mock()

        camera.SetPosition(10.0, 0.0, 0.0)

        position = actor.SetPosition.call_args[0]
        np.testing.assert_allclose(position, (self.renderer._outline_push, 0.0, 0.0), atol=1e-12)

    def test_outline_lift_is_sized_from_the_picked_detectors_shape(self):
        """Not from the instrument's largest shape, which would lift every outline too far."""
        self._pick_one_detector_facing_the_camera()

        detector = self.renderer._mesh_det_indices[1]
        key = int(self.renderer._det_shape_keys[detector])
        scale = float(np.max(np.abs(self.renderer._det_scales[detector])))
        self.assertAlmostEqual(self.renderer._outline_push, self.renderer._shape_depths[key] * scale)

    def test_rebuilding_the_actor_drops_the_previous_camera_observer(self):
        """The camera outlives the actors, so the observers would otherwise pile up on it."""
        mesh = self._build_two_detector_mesh()
        first = self._make_shape_mock_plotter()
        camera = first.renderer.GetActiveCamera.return_value
        second = self._make_shape_mock_plotter()
        second.renderer.GetActiveCamera.return_value = camera

        self.renderer.create_picked_highlight_actor(first)
        stale_actor = self.renderer._picked_highlight_actor
        self.renderer.create_picked_highlight_actor(second)
        self.renderer.update_picked_highlight(second, mesh, np.array([0, 1]))
        stale_actor.reset_mock()

        camera.Azimuth(10.0)

        stale_actor.SetPosition.assert_not_called()
        self.renderer._picked_highlight_actor.SetPosition.assert_called()

    def test_camera_observer_retires_with_the_renderer(self):
        """A renderer owns a rotation matrix per detector, so an observing camera must not pin it.

        Renderers are replaced wholesale when the workspace changes, while the
        camera lives on with the view.
        """
        renderer = ShapeRenderer(self._workspace)
        plotter = self._make_shape_mock_plotter()
        camera = plotter.renderer.GetActiveCamera.return_value
        renderer.precompute()
        renderer.create_picked_highlight_actor(plotter)
        self.assertTrue(camera.HasObserver("ModifiedEvent"))

        collected = weakref.ref(renderer)
        del renderer
        gc.collect()
        self.assertIsNone(collected(), "the camera observer is keeping the renderer alive")

        camera.Azimuth(5.0)  # a retired observer drops itself on its next event

        self.assertFalse(camera.HasObserver("ModifiedEvent"))

    def test_marker_fallback_gets_its_own_actor(self):
        """A cloud of marker points has no silhouette, so it cannot share the outline's actor."""
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)

        call_kwargs = plotter.add_points.call_args[1]
        self.assertEqual(call_kwargs["color"], self.renderer._PICKED_HIGHLIGHT_COLOUR)
        self.assertEqual(call_kwargs["point_size"], self.renderer._PICKED_MARKER_POINT_SIZE)
        self.assertTrue(call_kwargs["render_points_as_spheres"])
        self.assertFalse(call_kwargs["pickable"])
        self.assertIsNot(self.renderer._picked_marker_actor, self.renderer._picked_highlight_actor)
        self.renderer._picked_marker_actor.SetVisibility.assert_called_once_with(False)

    def test_only_the_outline_actor_shows_for_an_outlined_selection(self):
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)
        self.renderer._picked_highlight_actor.reset_mock()
        self.renderer._picked_marker_actor.reset_mock()

        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1]))

        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(True)
        self.renderer._picked_marker_actor.SetVisibility.assert_called_once_with(False)

    def test_only_the_marker_actor_shows_above_the_cell_cap(self):
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)
        self.renderer._MAX_OUTLINE_CELLS = 1
        self.renderer._picked_highlight_actor.reset_mock()
        self.renderer._picked_marker_actor.reset_mock()

        self.renderer.update_picked_highlight(plotter, mesh, np.array([1, 1]))

        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(False)
        self.renderer._picked_marker_actor.SetVisibility.assert_called_once_with(True)

    def test_emptying_the_selection_hides_both_marker_actors(self):
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1]))
        self.renderer._picked_highlight_actor.reset_mock()
        self.renderer._picked_marker_actor.reset_mock()

        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 0]))

        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(False)
        self.renderer._picked_marker_actor.SetVisibility.assert_called_once_with(False)

    def test_update_picked_highlight_shows_outline(self):
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)
        plotter.reset_mock()

        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1]))

        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(True)
        self.assertGreater(self.renderer._picked_highlight_mesh.number_of_cells, 0)
        self.assertGreater(float(np.min(self.renderer._picked_highlight_mesh.points[:, 0])), 0.5)

    def test_update_picked_highlight_reuses_the_same_actor(self):
        """Removing an actor releases graphics resources, which is not thread safe."""
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)
        actor = self.renderer._picked_highlight_actor
        plotter.reset_mock()

        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1]))
        self.renderer.update_picked_highlight(plotter, mesh, np.array([1, 0]))
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 0]))

        self.assertIs(self.renderer._picked_highlight_actor, actor)
        plotter.remove_actor.assert_not_called()
        plotter.add_mesh.assert_not_called()
        plotter.add_points.assert_not_called()

    def test_update_picked_highlight_hides_outline_when_selection_emptied(self):
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        self.renderer.create_picked_highlight_actor(plotter)
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1]))
        self.renderer._picked_highlight_actor.reset_mock()

        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 0]))

        self.renderer._picked_highlight_actor.SetVisibility.assert_called_once_with(False)

    def test_update_picked_highlight_noop_without_actor(self):
        """Selection changes before the first rebuild must not fail."""
        mesh = self._build_two_detector_mesh()
        plotter = self._make_shape_mock_plotter()
        self.renderer.update_picked_highlight(plotter, mesh, np.array([0, 1]))
        plotter.add_mesh.assert_not_called()

    def _make_shape_mock_plotter(self, off_screen=False):
        plotter = MagicMock()
        plotter.off_screen = off_screen
        plotter.iren.get_event_position.return_value = (100, 200)
        # The silhouette filter behind the picked outline needs a real camera:
        # the outline it draws depends on where the scene is viewed from.
        plotter.renderer.GetActiveCamera.return_value = vtkCamera()
        return plotter

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_off_screen_returns_noop(self, mock_picker_cls):
        plotter = self._make_shape_mock_plotter(off_screen=True)
        callback = MagicMock()

        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback)

        self.assertTrue(callable(observer_fn))
        observer_fn(None, None)
        callback.assert_not_called()
        mock_picker_cls.assert_not_called()

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_click_returns_callback(self, mock_picker_cls):
        plotter = self._make_shape_mock_plotter()

        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, MagicMock())

        self.assertTrue(callable(observer_fn))
        mock_picker_cls.return_value.SetTolerance.assert_called_once_with(self.renderer._effective_picking_tolerance(False))

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_hover_returns_callback(self, mock_picker_cls):
        plotter = self._make_shape_mock_plotter()

        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, MagicMock(), hover=True)

        self.assertTrue(callable(observer_fn))
        mock_picker_cls.return_value.SetTolerance.assert_called_once_with(self.renderer._effective_picking_tolerance(True))

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_click_fires_callback_via_cell_to_detector(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.Pick.return_value = 1
        mock_picker.GetCellId.return_value = 1
        self.renderer._cell_to_detector = np.array([0, 7, 2])
        plotter = self._make_shape_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback)
        observer_fn(None, None)
        callback.assert_called_once_with(7)

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_click_does_not_fire_on_miss(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.Pick.return_value = 0
        self.renderer._cell_to_detector = np.array([0, 1, 2])
        plotter = self._make_shape_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback)
        observer_fn(None, None)
        callback.assert_not_called()

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_does_not_fire_when_c2d_is_none(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.Pick.return_value = 1
        mock_picker.GetCellId.return_value = 0
        self.renderer._cell_to_detector = None
        plotter = self._make_shape_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback)
        observer_fn(None, None)
        callback.assert_not_called()

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_hover_fires_callback_when_cell_found(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.Pick.return_value = 1
        mock_picker.GetCellId.return_value = 2
        self.renderer._cell_to_detector = np.array([4, 5, 9])
        plotter = self._make_shape_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback, hover=True)
        observer_fn(None, None)
        callback.assert_called_once_with(9)

    @patch("instrumentview.renderers.shape_renderer.vtkCellPicker")
    def test_get_callback_tied_to_detector_index_hover_does_not_fire_when_no_cell(self, mock_picker_cls):
        mock_picker = MagicMock()
        mock_picker_cls.return_value = mock_picker
        mock_picker.Pick.return_value = 0
        self.renderer._cell_to_detector = np.array([0, 1, 2])
        plotter = self._make_shape_mock_plotter()
        callback = MagicMock()
        observer_fn = self.renderer.get_callback_tied_to_detector_index(plotter, callback, hover=True)
        observer_fn(None, None)
        callback.assert_not_called()

    def test_assemble_mesh_rotation_applied_correctly_via_matmul(self):
        """_assemble_mesh applies per-detector rotation via batched matmul (@ operator).

        A 90° rotation about Z maps (1, 0, 0) -> (0, 1, 0).  Verify the
        assembled mesh vertices reflect this exactly.
        """
        self._refresh_render_with_mock_workspace(n_detectors=1)

        template_verts = np.array([[0.1, 0.0, 0.0], [-0.1, 0.0, 0.0], [0.0, 0.1, 0.0]], dtype=np.float64)
        template_faces = np.array([[0, 1, 2]], dtype=np.int64)
        shape_key = 777
        self.renderer._shape_cache = {shape_key: (template_verts, template_faces, 3)}
        self.renderer._det_shape_keys = np.array([shape_key], dtype=np.int64)

        rot_90z = Rotation.from_euler("z", 90, degrees=True).as_matrix()
        self.renderer._det_rotations = rot_90z[np.newaxis]  # (1, 3, 3)
        self.renderer._det_scales = np.ones((1, 3))
        self.renderer._all_positions_3d = np.array([[0.0, 0.0, 0.0]])

        mesh, _, _ = self.renderer._assemble_mesh(
            detector_indices=np.array([0]),
            detector_positions=np.array([[0.0, 0.0, 0.0]]),
            projection=None,
        )

        expected = (rot_90z @ template_verts.T).T  # (3, 3): rotate each row-vertex
        np.testing.assert_allclose(mesh.points, expected, atol=1e-10)

    def test_assemble_mesh_all_detectors_in_group_rotated_without_boolean_mask(self):
        """In the non-SIDE_BY_SIDE path every detector is rotated via a single
        batched matmul — no per-detector boolean mask is applied.

        Two detectors share the same template shape but carry different
        rotations (identity and 90° about Z).  Both must produce independently
        correct vertices, confirming the vectorised path applies each detector's
        own rotation matrix without skipping any entry.
        """
        self._refresh_render_with_mock_workspace(n_detectors=2)

        template_verts = np.array([[0.1, 0.0, 0.0], [-0.1, 0.0, 0.0], [0.0, 0.1, 0.0]], dtype=np.float64)
        template_faces = np.array([[0, 1, 2]], dtype=np.int64)
        shape_key = 888
        self.renderer._shape_cache = {shape_key: (template_verts, template_faces, 3)}
        self.renderer._det_shape_keys = np.array([shape_key, shape_key], dtype=np.int64)

        rot_90z = Rotation.from_euler("z", 90, degrees=True).as_matrix()
        self.renderer._det_rotations = np.stack([np.eye(3), rot_90z])  # (2, 3, 3)
        self.renderer._det_scales = np.ones((2, 3))
        self.renderer._all_positions_3d = np.array([[0.0, 0.0, 0.0], [2.0, 0.0, 0.0]])

        mesh, _, _ = self.renderer._assemble_mesh(
            detector_indices=np.array([0, 1]),
            detector_positions=np.array([[0.0, 0.0, 0.0], [2.0, 0.0, 0.0]]),
            projection=None,
        )

        # Both detectors share shape_key=888, so they are processed in a single
        # group.  Vertex layout: detector 0 occupies rows 0-2, detector 1 rows 3-5.

        # Detector 0: identity rotation, no translation offset
        np.testing.assert_allclose(
            mesh.points[:3],
            template_verts,
            atol=1e-10,
            err_msg="Identity-rotation detector must preserve template vertices",
        )

        # Detector 1: 90° Z rotation then translated to [2, 0, 0]
        expected_det1 = (template_verts @ rot_90z.T) + np.array([2.0, 0.0, 0.0])
        np.testing.assert_allclose(
            mesh.points[3:],
            expected_det1,
            atol=1e-10,
            err_msg="90°-Z-rotation detector must have rotated and translated vertices",
        )

    # ------------------------------------------------------------------
    # Helper methods to create mock objects
    # ------------------------------------------------------------------

    def _refresh_render_with_mock_workspace(self, **kwargs):
        mock_ws = self._create_mock_workspace(**kwargs)
        self.renderer = ShapeRenderer(mock_ws)
        self.renderer.precompute()
        return mock_ws

    _CUBOID_XML = "<cuboid id='pixel'/>"

    def _create_cuboid_workspace(self, shape_info, positions, rotations):
        """A workspace whose detectors all share one cuboid shape, with the sample at the origin."""
        n_detectors = len(positions)
        det_info = MagicMock()
        det_info.size.return_value = n_detectors
        det_info.detectorIDs.return_value = list(range(n_detectors))
        det_info.allRotations.return_value = np.array([rotation.as_quat() for rotation in rotations])
        det_info.allScaleFactors.return_value = np.ones((n_detectors, 3))
        det_info.allPositions.return_value = np.asarray(positions, dtype=np.float64)

        shape_info.shape.return_value = GeometryShape.CUBOID
        shape = MagicMock()
        shape.shapeInfo.return_value = shape_info
        comp_info = MagicMock()
        comp_info.shape.return_value = shape
        comp_info.shapeToComponentIndices.return_value = {self._CUBOID_XML: list(range(n_detectors))}
        comp_info.hasSample.return_value = True
        comp_info.samplePosition.return_value = np.zeros(3)

        workspace = MagicMock()
        workspace.componentInfo.return_value = comp_info
        workspace.detectorInfo.return_value = det_info
        workspace.getReferenceFrame().vecPointingAlongBeam.return_value = [0, 0, 1]
        return workspace

    def _cached_cuboid_quad(self, workspace):
        renderer = ShapeRenderer(workspace)
        renderer.precompute()
        verts, _, face_size = renderer._shape_cache[hash(self._CUBOID_XML)]
        self.assertEqual(face_size, 4)
        return verts

    def _create_mock_workspace(self, n_detectors=4, same_shape=False):
        """Create a mock workspace with mock componentInfo and detectorInfo."""
        workspace = MagicMock()

        det_info = MagicMock()
        det_info.size.return_value = n_detectors

        def position(i):
            pos = MagicMock()
            pos.X.return_value = float(i)
            pos.Y.return_value = 0.0
            pos.Z.return_value = 0.0
            return pos

        for i in range(n_detectors):
            pos = MagicMock()
            pos.X.return_value = float(i)
            pos.Y.return_value = 0.0
            pos.Z.return_value = 0.0
            det_info.position.side_effect = lambda idx: position(idx)
            det_info.indexOf.side_effect = lambda did: int(did)
        det_info.detectorIDs.return_value = list(range(n_detectors))

        # Bulk methods required by precompute() — identity quaternions (scipy [x,y,z,w]) and unit scales
        det_info.allRotations.return_value = np.tile([0.0, 0.0, 0.0, 1.0], (n_detectors, 1))
        det_info.allScaleFactors.return_value = np.ones((n_detectors, 3))
        det_info.allPositions.return_value = np.column_stack([np.arange(n_detectors, dtype=float), np.zeros((n_detectors, 2))])

        comp_info = MagicMock()
        comp_info.hasValidShape.return_value = True

        # Create a simple triangle mesh for each shape (non-cuboid/cylinder so getMesh path is used)
        triangle_mesh = np.array(
            [
                [[0.0, 0.0, 0.0], [0.01, 0.0, 0.0], [0.0, 0.01, 0.0]],
                [[0.01, 0.0, 0.0], [0.01, 0.01, 0.0], [0.0, 0.01, 0.0]],
            ]
        )

        shape_objs = []
        for i in range(n_detectors):
            shape = MagicMock()
            if same_shape:
                shape.getShapeXML.return_value = "<sphere>same_shape</sphere>"
            else:
                shape.getShapeXML.return_value = f"<sphere>shape_{i % 2}</sphere>"
            shape.getMesh.return_value = triangle_mesh.copy()
            # shapeInfo().shape() returns a MagicMock — does not match GeometryShape.CYLINDER/CUBOID,
            # so precompute() falls through to the getMesh() path for these mock shapes.
            shape_objs.append(shape)

        comp_info.shape.side_effect = lambda idx: shape_objs[idx]

        workspace.componentInfo.return_value = comp_info
        workspace.detectorInfo.return_value = det_info
        workspace.getReferenceFrame().vecPointingAlongBeam.return_value = [0, 0, 1]

        return workspace

    def _create_mock_model(self, workspace, n_pickable=4):
        model = MagicMock()
        model.workspace = workspace
        model.is_2d_projection = False
        model.projection_type = ProjectionType.THREE_D
        model.active_projection = None
        model.flip_beam = False
        model.pickable_detector_ids = np.arange(n_pickable)
        model.masked_detector_ids = np.array([], dtype=np.int64)
        return model


class TestShapeRendererGridBanks(unittest.TestCase):
    """Flat grid banks drawn as one surface each, on two real 3x3 rectangular banks 8 mm a pixel."""

    _STEP = 0.008

    def setUp(self):
        self._workspace = CreateSampleWorkspace(NumBanks=2, BankPixelWidth=3, StoreInADS=False)
        self._n_det = self._workspace.detectorInfo().size()

    def _renderer(self, cls=ShapeRenderer, **kwargs):
        renderer = cls(self._workspace, **kwargs)
        renderer.precompute()
        return renderer

    def _mesh_3d(self, renderer, indices=None):
        indices = np.arange(self._n_det) if indices is None else np.asarray(indices)
        positions = self._workspace.detectorInfo().allPositions()[indices]
        mesh, c2d, faces_per_det = renderer._assemble_mesh(indices, positions)
        return mesh, c2d, faces_per_det, positions

    def test_rectangular_banks_are_found(self):
        renderer = self._renderer()
        self.assertEqual(len(renderer._grid_banks), 2)
        np.testing.assert_array_equal(renderer._det_grid_bank, np.repeat([0, 1], 9))

    def test_each_pixel_is_one_cell_of_a_surface_on_shared_corners(self):
        mesh, c2d, faces_per_det, positions = self._mesh_3d(self._renderer())

        self.assertEqual(mesh.n_cells, self._n_det)
        self.assertEqual(mesh.n_points, 2 * 4 * 4)  # (3 + 1) x (3 + 1) corners a bank
        np.testing.assert_array_equal(faces_per_det, 1)
        np.testing.assert_array_equal(np.sort(c2d), np.arange(self._n_det))
        # Each cell is centred on its pixel and is one grid step across.
        np.testing.assert_allclose(mesh.cell_centers().points[np.argsort(c2d)], positions, atol=1e-12)
        areas = mesh.compute_cell_sizes(length=False, volume=False)["Area"]
        np.testing.assert_allclose(areas, self._STEP**2)

    def test_rotated_bank_surface_follows_its_pixels(self):
        comp_info = self._workspace.componentInfo()
        comp_info.setRotation(comp_info.indexOfAny("bank2"), Quat(30, V3D(1, 1, 0)))
        mesh, c2d, _, positions = self._mesh_3d(self._renderer())
        np.testing.assert_allclose(mesh.cell_centers().points[np.argsort(c2d)], positions, atol=1e-12)

    def test_subset_of_a_bank_keeps_only_the_corners_it_uses(self):
        """A single masked pixel must not bring its whole bank's corners into the masked mesh."""
        mesh, c2d, _, _ = self._mesh_3d(self._renderer(), indices=[4])
        self.assertEqual(mesh.n_cells, 1)
        self.assertEqual(mesh.n_points, 4)
        np.testing.assert_array_equal(c2d, [0])

    def test_bank_with_a_pixel_off_its_grid_is_drawn_pixel_by_pixel(self):
        self._workspace.componentInfo().setPosition(0, V3D(0.003, 0.0, 5.0))  # 3 mm along the bank from (0, 0, 5)
        renderer = self._renderer()

        self.assertEqual(len(renderer._grid_banks), 1)
        np.testing.assert_array_equal(renderer._det_grid_bank, np.repeat([-1, 0], 9))
        mesh, c2d, _, _ = self._mesh_3d(renderer)
        np.testing.assert_array_equal(np.sort(c2d), np.arange(self._n_det))

    def test_raw_shapes_and_side_by_side_draw_every_pixel_on_its_own(self):
        self.assertIsNone(self._renderer(use_optimised_shapes=False)._det_grid_bank)
        self.assertIsNone(self._renderer(SideBySideShapeRenderer)._det_grid_bank)

    def test_projected_cells_either_side_of_the_seam_get_corners_of_their_own(self):
        """Three cells in a row, the seam between the first two corners of the last: the middle and last
        cells sit either side of it, so the corners they share cannot be in both places."""
        renderer = self._renderer()
        u = np.array([3.0, 3.1, -3.1, -3.0])
        corner_u = np.concatenate([u, u])  # two rows of four corners
        projection = MagicMock()
        projection.u_period = 2 * np.pi
        projection.project_points.side_effect = lambda points, apply_x_correction=True: np.column_stack(
            [corner_u[points[:, 0].astype(int)], points[:, 1]]
        )
        verts = np.column_stack([np.tile(np.arange(4), 2), np.repeat([0.0, 1.0], 4), np.zeros(8)])
        quads = np.array([[0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6]])
        centres_u = np.array([3.05, np.pi, -3.05])

        projected, new_quads = renderer._project_grid_surface(verts, quads, centres_u, projection, False, np.zeros(2))

        cell_u = projected[new_quads, 0]
        self.assertLess(np.ptp(cell_u, axis=1).max(), 0.25)
        np.testing.assert_allclose(cell_u.mean(axis=1), centres_u, atol=0.1)
        self.assertEqual(len(projected), 8 + 4)  # one of the two cells at the seam was split off

    def test_picked_grid_pixels_are_outlined_one_by_one(self):
        renderer = self._renderer()
        mesh, renderer._cell_to_detector, _, _ = self._mesh_3d(renderer)
        renderer._mesh_det_indices = np.arange(self._n_det)
        visibility = np.zeros(self._n_det)
        visibility[[0, 1]] = 1  # neighbouring pixels sharing an edge

        highlight = renderer._build_picked_highlight_mesh(mesh, visibility)

        self.assertEqual(highlight.n_cells, 2)
        self.assertEqual(highlight.n_points, 8)

    def test_picked_cells_outside_grid_banks_keep_their_shared_corners(self):
        renderer = self._renderer()
        mesh, renderer._cell_to_detector, _, _ = self._mesh_3d(renderer)
        renderer._mesh_det_indices = np.arange(self._n_det)
        # Treat two neighbouring cells as a shape outside any grid bank, e.g. a sphere's triangles
        renderer._det_grid_bank[[0, 1]] = -1
        visibility = np.zeros(self._n_det)
        visibility[[0, 1, 9]] = 1

        highlight = renderer._build_picked_highlight_mesh(mesh, visibility)

        self.assertIsInstance(highlight, pv.PolyData)  # the silhouette needs one
        self.assertEqual(highlight.n_cells, 3)
        self.assertEqual(highlight.n_points, 6 + 4)  # two cells on one shared edge, plus a grid pixel on its own


if __name__ == "__main__":
    unittest.main()
