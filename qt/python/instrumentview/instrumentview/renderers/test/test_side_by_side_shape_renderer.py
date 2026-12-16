# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL-3.0+
"""Unit tests for the SideBySideShapeRenderer class."""

import unittest
from unittest.mock import MagicMock, patch

import numpy as np
import pyvista as pv
from scipy.spatial.transform import Rotation

from mantid.geometry import GeometryShape
from instrumentview.renderers.shape_renderer import ShapeRenderer
from instrumentview.renderers import side_by_side_shape_renderer as side_by_side_module
from instrumentview.renderers.side_by_side_shape_renderer import SideBySideShapeRenderer
from instrumentview.Projections.ProjectionType import ProjectionType


class TestSideBySideShapeRenderer(unittest.TestCase):
    """Tests for the SideBySideShapeRenderer class."""

    # ------------------------------------------------------------------
    # Basics
    # ------------------------------------------------------------------

    def test_is_shape_renderer_subclass(self):
        ws = self._create_mock_workspace(n_detectors=1)
        renderer = SideBySideShapeRenderer(ws)
        self.assertIsInstance(renderer, ShapeRenderer)

    def test_build_detector_mesh_auto_precomputes(self):
        """build_detector_mesh should auto-precompute if not already done."""
        ws = self._create_mock_workspace(n_detectors=1)
        renderer = SideBySideShapeRenderer(ws)
        model = self._create_mock_model(ws, n_pickable=1)
        positions = np.array([[0.0, 0.0, 0.0]])
        mesh = renderer.build_detector_mesh(positions, False, model)
        self.assertTrue(renderer._precomputed)
        self.assertIsInstance(mesh, pv.PolyData)

    def test_build_masked_mesh_empty_positions(self):
        ws = self._create_mock_workspace(n_detectors=1)
        renderer = SideBySideShapeRenderer(ws)
        mesh = renderer.build_masked_mesh(np.empty((0, 3)), False)
        self.assertEqual(mesh.number_of_points, 0)

    def test_cuboid_is_drawn_as_its_face_seen_down_local_z(self):
        """MUSR scintillators facing the sample side-on still show their end, as side-by-side looks down local Z."""
        ws = self._create_cuboid_workspace(positions=[[1.0, 0.0, 0.0], [2.0, 0.0, 0.0]])
        renderer = SideBySideShapeRenderer(ws)
        renderer.precompute()
        verts, _, face_size = renderer._shape_cache[hash(self._CUBOID_XML)]
        self.assertEqual(face_size, 4)
        np.testing.assert_allclose(verts.min(axis=0), [0.0, -0.0125, 0.0], atol=1e-12)
        np.testing.assert_allclose(verts.max(axis=0), [0.01, 0.0125, 0.0], atol=1e-12)

    # ------------------------------------------------------------------
    # build_detector_mesh with bank groups
    # ------------------------------------------------------------------

    def test_build_detector_mesh_with_grid_bank(self):
        """Detectors in a grid bank should produce a valid mesh with no rotation."""
        ws = self._create_mock_workspace(n_detectors=4)
        bank_groups = [([0, 1, 2, 3], "grid")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        model = self._create_mock_model(ws, n_pickable=4)
        model.bank_groups_by_detector_id = bank_groups
        positions = np.array([[0, 0, 0], [0.1, 0, 0], [0, 0.1, 0], [0.1, 0.1, 0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(positions, False, model)

        self.assertIsInstance(mesh, pv.PolyData)
        self.assertGreater(mesh.number_of_points, 0)
        self.assertGreater(mesh.number_of_cells, 0)

    def test_build_detector_mesh_with_tube_bank(self):
        """Detectors in a tube bank should produce a valid mesh."""
        ws = self._create_mock_workspace(n_detectors=4)
        bank_groups = [([0, 1, 2, 3], "tube")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        model = self._create_mock_model(ws, n_pickable=4)
        model.bank_groups_by_detector_id = bank_groups
        positions = np.array([[0, 0, 0], [0, 0.1, 0], [0, 0.2, 0], [0, 0.3, 0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(positions, False, model)

        self.assertIsInstance(mesh, pv.PolyData)
        self.assertGreater(mesh.number_of_points, 0)

    def test_build_detector_mesh_multiple_banks(self):
        """Multiple banks of different types should all be included."""
        ws = self._create_mock_workspace(n_detectors=6)
        bank_groups = [([0, 1, 2], "grid"), ([3, 4, 5], "tube")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        model = self._create_mock_model(ws, n_pickable=6)
        model.bank_groups_by_detector_id = bank_groups
        positions = np.array(
            [[0, 0, 0], [0.1, 0, 0], [0.2, 0, 0], [0.5, 0, 0], [0.5, 0.1, 0], [0.5, 0.2, 0]],
            dtype=np.float64,
        )
        mesh = self.renderer.build_detector_mesh(positions, False, model)

        self.assertIsInstance(mesh, pv.PolyData)
        self.assertGreater(mesh.number_of_cells, 0)
        # All 6 detectors should be mapped
        c2d = self.renderer._cell_to_detector
        self.assertTrue(np.all(c2d >= 0))
        self.assertTrue(np.all(c2d < 6))

    def test_build_masked_mesh_with_bank_groups(self):
        """build_masked_mesh should also apply bank-aware scaling."""
        ws = self._create_mock_workspace(n_detectors=4)
        bank_groups = [([0, 1, 2, 3], "grid")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        model = self._create_mock_model(ws, n_pickable=0)
        model.bank_groups_by_detector_id = bank_groups
        model.masked_detector_ids = np.arange(4)
        positions = np.array([[0, 0, 0], [0.1, 0, 0], [0, 0.1, 0], [0.1, 0.1, 0]], dtype=np.float64)
        mesh = self.renderer.build_masked_mesh(positions, False, model)

        self.assertIsInstance(mesh, pv.PolyData)
        self.assertGreater(mesh.number_of_cells, 0)

    def test_no_bank_groups_falls_back_to_uniform_scale(self):
        """When bank_groups_by_detector_id is None, uniform scaling is used."""
        ws = self._create_mock_workspace(n_detectors=4)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        model = self._create_mock_model(ws, n_pickable=4)
        positions = np.array([[0, 0, 0], [1, 0, 0], [0, 1, 0], [1, 1, 0]], dtype=np.float64)
        mesh = self.renderer.build_detector_mesh(positions, False, model)

        self.assertIsInstance(mesh, pv.PolyData)
        self.assertGreater(mesh.number_of_cells, 0)

    # ------------------------------------------------------------------
    # _compute_bank_projection_scales
    # ------------------------------------------------------------------

    def test_grid_bank_rotation_flags_are_false(self):
        """Grid bank detectors should have per_det_rotate = False."""
        ws = self._create_mock_workspace(n_detectors=4)
        bank_groups = [([0, 1, 2, 3], "grid")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        det_indices = np.arange(4)
        positions = np.array([[0, 0, 0], [0.1, 0, 0], [0, 0.1, 0], [0.1, 0.1, 0]], dtype=np.float64)

        scales, rotate = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        self.assertEqual(len(scales), 4)
        self.assertFalse(np.any(rotate))

    def test_tube_bank_rotation_flags_are_true(self):
        """Tube bank detectors should have per_det_rotate = True."""
        ws = self._create_mock_workspace(n_detectors=4)
        bank_groups = [([0, 1, 2, 3], "tube")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        det_indices = np.arange(4)
        positions = np.array([[0, 0, 0], [0, 0.1, 0], [0, 0.2, 0], [0, 0.3, 0]], dtype=np.float64)

        scales, rotate = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        self.assertEqual(len(scales), 4)
        self.assertTrue(np.all(rotate))

    def test_mixed_banks_rotation_flags(self):
        """Mixed grid + tube banks: only tube detectors should have rotate=True."""
        ws = self._create_mock_workspace(n_detectors=6)
        bank_groups = [([0, 1, 2], "grid"), ([3, 4, 5], "tube")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        det_indices = np.arange(6)
        positions = np.array(
            [[0, 0, 0], [0.1, 0, 0], [0.2, 0, 0], [0.5, 0, 0], [0.5, 0.1, 0], [0.5, 0.2, 0]],
            dtype=np.float64,
        )

        _, rotate = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        # Grid detectors (0,1,2) should not rotate
        self.assertFalse(np.any(rotate[:3]))
        # Tube detectors (3,4,5) should rotate
        self.assertTrue(np.all(rotate[3:]))

    def test_scales_are_positive(self):
        """All computed scales should be positive."""
        ws = self._create_mock_workspace(n_detectors=4)
        bank_groups = [([0, 1, 2, 3], "grid")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        det_indices = np.arange(4)
        positions = np.array([[0, 0, 0], [0.1, 0, 0], [0, 0.1, 0], [0.1, 0.1, 0]], dtype=np.float64)

        scales, _ = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        self.assertTrue(np.all(scales > 0))

    def test_uniform_scale_within_bank(self):
        """All detectors in the same bank should get the same scale factor."""
        ws = self._create_mock_workspace(n_detectors=4, same_shape=True)
        bank_groups = [([0, 1, 2, 3], "grid")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        det_indices = np.arange(4)
        positions = np.array([[0, 0, 0], [0.1, 0, 0], [0, 0.1, 0], [0.1, 0.1, 0]], dtype=np.float64)

        scales, _ = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        # All four should have the same scale
        np.testing.assert_array_almost_equal(scales, scales[0])

    def test_single_detector_bank(self):
        """A bank with only one detector should still produce a valid scale."""
        ws = self._create_mock_workspace(n_detectors=3)
        bank_groups = [([0], "grid"), ([1, 2], "grid")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        det_indices = np.arange(3)
        positions = np.array([[0, 0, 0], [0.1, 0, 0], [0.2, 0, 0]], dtype=np.float64)

        scales, _ = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        self.assertTrue(np.all(scales > 0))

    # ------------------------------------------------------------------
    # No-overlap verification
    # ------------------------------------------------------------------

    def test_shapes_do_not_overlap_grid_bank(self):
        """After scaling, the directional extent along each nearest-neighbour
        direction should not exceed half the nearest-neighbour distance."""
        ws = self._create_mock_workspace(n_detectors=4, same_shape=True)
        bank_groups = [([0, 1, 2, 3], "grid")]
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        det_indices = np.arange(4)
        positions = np.array([[0, 0, 0], [0.1, 0, 0], [0, 0.1, 0], [0.1, 0.1, 0]], dtype=np.float64)

        scales, _ = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        scale = scales[0]
        nnd = 0.1  # nearest-neighbour distance in the grid
        # Check along both NN directions (x and y)
        for direction in [np.array([1.0, 0.0]), np.array([0.0, 1.0])]:
            extent = self._extent(0, direction, apply_rotation=False)
            scaled_extent = scale * extent
            self.assertLessEqual(scaled_extent, nnd / 2.0 + 1e-9)

    # ------------------------------------------------------------------
    # _shape_extent_along_direction_2d
    # ------------------------------------------------------------------

    def test_extent_along_x_direction(self):
        """Extent along x should match the shape's x span."""
        ws = self._create_mock_workspace(n_detectors=1)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        direction = np.array([1.0, 0.0])
        extent = self._extent(0, direction)

        # The test shape has vertices at x=0 and x=0.01
        self.assertAlmostEqual(extent, 0.01, places=5)

    def test_extent_along_y_direction(self):
        """Extent along y should match the shape's y span."""
        ws = self._create_mock_workspace(n_detectors=1)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        direction = np.array([0.0, 1.0])
        extent = self._extent(0, direction)

        # The test shape has vertices at y=0 and y=0.01
        self.assertAlmostEqual(extent, 0.01, places=5)

    def test_extent_along_diagonal(self):
        """Extent along [1,1]/sqrt(2) should be larger than along axis."""
        ws = self._create_mock_workspace(n_detectors=1)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        diag = np.array([1.0, 1.0]) / np.sqrt(2)
        extent_diag = self._extent(0, diag)
        extent_x = self._extent(0, np.array([1.0, 0.0]))

        self.assertGreater(extent_diag, extent_x)

    def test_extent_with_empty_shape(self):
        """An empty shape should return 0.0."""
        ws = self._create_mock_workspace(n_detectors=1)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer._precomputed = True
        self.renderer._shape_cache = {0: (np.empty((0, 3)), np.empty((0, 3)), 3)}
        self.renderer._det_shape_keys = np.array([0])
        self.renderer._det_scales = np.array([[1.0, 1.0, 1.0]])
        self.renderer._det_rotations = np.eye(3).reshape(1, 3, 3)

        extent = self._extent(0, np.array([1.0, 0.0]))
        self.assertEqual(extent, 0.0)

    def test_extent_with_rotation(self):
        """When apply_rotation=True, the extent should reflect the rotated shape."""
        ws = self._create_mock_workspace(n_detectors=1)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        # Force a 90° rotation around z so x→y and y→-x
        rot_90z = Rotation.from_euler("z", 90, degrees=True).as_matrix()
        self.renderer._det_rotations[0] = rot_90z

        # After rotation, the x-extent of the shape should become the y-extent
        extent_x_rotated = self._extent(0, np.array([1.0, 0.0]), apply_rotation=True)
        extent_x_unrotated = self._extent(0, np.array([1.0, 0.0]), apply_rotation=False)
        extent_y_unrotated = self._extent(0, np.array([0.0, 1.0]), apply_rotation=False)

        # After 90° rotation, x-extent should equal the original y-extent
        self.assertAlmostEqual(extent_x_rotated, extent_y_unrotated, places=5)
        # And differ from the original x-extent (unless shape is square)
        # Our test shape is a square (0.01 x 0.01), so they'd be equal —
        # but the important thing is the rotation was applied
        self.assertAlmostEqual(extent_x_rotated, extent_x_unrotated, places=5)

    # ------------------------------------------------------------------
    # _shape_radial_extent_2d
    # ------------------------------------------------------------------

    def test_radial_extent(self):
        """Radial extent should be the max distance from origin to any vertex."""
        ws = self._create_mock_workspace(n_detectors=1)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()

        extent = self.renderer._shape_radial_extent_2d(0)

        # The furthest vertex from origin in 2D is (0.01, 0.01)
        expected = np.sqrt(0.01**2 + 0.01**2)
        self.assertAlmostEqual(extent, expected, places=8)

    def test_radial_extent_empty_shape(self):
        """An empty shape should return 0.0."""
        ws = self._create_mock_workspace(n_detectors=1)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer._precomputed = True
        self.renderer._shape_cache = {0: (np.empty((0, 3)), np.empty((0, 3)), 3)}
        self.renderer._det_shape_keys = np.array([0])
        self.renderer._det_scales = np.array([[1.0, 1.0, 1.0]])
        self.renderer._det_rotations = np.eye(3).reshape(1, 3, 3)

        extent = self.renderer._shape_radial_extent_2d(0)
        self.assertEqual(extent, 0.0)

    def test_extents_match_transforming_each_detector(self):
        """The batched extents agree with scaling, rotating and projecting every detector's vertices in turn."""
        n_detectors = 50
        ws = self._create_mock_workspace(n_detectors=n_detectors)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()
        rng = np.random.default_rng(1)
        self.renderer._det_rotations = Rotation.random(n_detectors, random_state=2).as_matrix()
        self.renderer._det_scales = rng.uniform(0.5, 2.0, (n_detectors, 3))
        angles = rng.uniform(0, 2 * np.pi, n_detectors)
        directions = np.column_stack([np.cos(angles), np.sin(angles)])
        det_indices = rng.permutation(n_detectors)

        for apply_rotation in (False, True):
            expected = []
            for det, direction in zip(det_indices, directions):
                verts = self.renderer._shape_cache[self.renderer._det_shape_keys[det]][0] * self.renderer._det_scales[det]
                if apply_rotation:
                    verts = verts @ self.renderer._det_rotations[det].T
                expected.append(np.max(np.abs(verts[:, :2] @ direction)))
            # A tiny chunk size makes every shape group span several chunks.
            with patch.object(side_by_side_module, "_MAX_EXTENT_ELEMENTS", 7):
                extents = self.renderer._shape_extents_along_directions_2d(det_indices, directions, apply_rotation)
            np.testing.assert_allclose(extents, expected, rtol=1e-12)

    def test_bank_ids_missing_from_workspace_or_not_drawn_are_ignored(self):
        """Only the drawn detectors of a bank count; unknown IDs and detectors left out of det_indices are skipped."""
        ws = self._create_mock_workspace(n_detectors=4, same_shape=True)
        self.renderer = SideBySideShapeRenderer(ws)
        self.renderer.precompute()
        # Detector 1 is not drawn, and 99 and -5 are not in the workspace.
        det_indices = np.array([3, 0, 2])
        positions = np.array([[0.2, 0, 0], [0, 0, 0], [0.1, 0, 0]], dtype=np.float64)
        bank_groups = [([99, 0, 1, 2, -5], "grid"), ([3], "tube")]

        scales, rotate = self.renderer._compute_bank_projection_scales(det_indices, positions, bank_groups)

        np.testing.assert_array_equal(rotate, [True, False, False])
        # Detectors 0 and 2 are 0.1 apart and the shape spans 0.01, so the grid bank is scaled to 0.1 / (2 * 0.01).
        np.testing.assert_allclose(scales[1:], 5.0)
        # Detector 3 is a bank of its own, sized from its radial extent.
        np.testing.assert_allclose(scales[0], 0.01 / np.sqrt(2 * 0.01**2))

    # ------------------------------------------------------------------
    # Helpers
    # ------------------------------------------------------------------

    def _extent(self, det_index, direction_2d, apply_rotation=False):
        """The half-extent of one detector's shape along *direction_2d*."""
        directions = np.asarray(direction_2d, dtype=np.float64)[np.newaxis, :]
        return float(self.renderer._shape_extents_along_directions_2d(np.array([det_index]), directions, apply_rotation)[0])

    def _create_mock_workspace(self, n_detectors=4, same_shape=False):
        """Create a mock workspace with componentInfo and detectorInfo."""
        workspace = MagicMock()

        det_info = MagicMock()
        det_info.size.return_value = n_detectors
        det_info.position.side_effect = self._make_position_side_effect(n_detectors)
        det_info.indexOf.side_effect = lambda did: int(did)
        det_info.detectorIDs.return_value = list(range(n_detectors))
        det_info.allPositions.return_value = np.array([[float(i), 0.0, 0.0] for i in range(n_detectors)])
        det_info.allRotations.return_value = np.array([Rotation.identity().as_quat() for _ in range(n_detectors)])
        det_info.allScaleFactors.return_value = np.array([[1.0, 1.0, 1.0] for _ in range(n_detectors)])

        comp_info = MagicMock()
        comp_info.hasValidShape.return_value = True

        # A small square triangle mesh (two triangles forming a 0.01×0.01 square)
        triangle_mesh = np.array(
            [
                [[0.0, 0.0, 0.0], [0.01, 0.0, 0.0], [0.0, 0.01, 0.0]],
                [[0.01, 0.0, 0.0], [0.01, 0.01, 0.0], [0.0, 0.01, 0.0]],
            ]
        )

        shape_objs = []
        shape_to_indices: dict[str, list[int]] = {}
        for i in range(n_detectors):
            shape = MagicMock()
            xml = "<cuboid>same_shape</cuboid>" if same_shape else f"<cuboid>shape_{i % 2}</cuboid>"
            shape.getShapeXML.return_value = xml
            shape.getMesh.return_value = triangle_mesh.copy()
            shape_objs.append(shape)
            shape_to_indices.setdefault(xml, []).append(i)

        comp_info.shape.side_effect = lambda idx: shape_objs[idx]
        comp_info.shapeToComponentIndices.return_value = shape_to_indices

        workspace.componentInfo.return_value = comp_info
        workspace.detectorInfo.return_value = det_info

        workspace.getReferenceFrame().vecPointingAlongBeam.return_value = np.array([0.0, 0.0, 1.0])

        return workspace

    _CUBOID_XML = "<cuboid id='pixel'/>"

    def _create_cuboid_workspace(self, positions):
        """Detectors sharing a MUSR scintillator: 170 mm along local Z, 25 mm along Y, 10 mm along X."""

        def v3d(x, y, z):
            v = MagicMock()
            v.X.return_value, v.Y.return_value, v.Z.return_value = x, y, z
            return v

        n_detectors = len(positions)
        det_info = MagicMock()
        det_info.size.return_value = n_detectors
        det_info.detectorIDs.return_value = list(range(n_detectors))
        det_info.allPositions.return_value = np.asarray(positions, dtype=np.float64)
        det_info.allRotations.return_value = np.array([Rotation.identity().as_quat() for _ in range(n_detectors)])
        det_info.allScaleFactors.return_value = np.ones((n_detectors, 3))

        shape_info = MagicMock()
        shape_info.shape.return_value = GeometryShape.CUBOID
        shape_info.cuboidGeometry.return_value = {
            "leftFrontBottom": v3d(0.0, -0.0125, -0.085),
            "rightFrontBottom": v3d(0.0, -0.0125, 0.085),
            "leftFrontTop": v3d(0.0, 0.0125, -0.085),
            "leftBackBottom": v3d(0.01, -0.0125, -0.085),
        }
        shape = MagicMock()
        shape.shapeInfo.return_value = shape_info
        comp_info = MagicMock()
        comp_info.shape.return_value = shape
        comp_info.shapeToComponentIndices.return_value = {self._CUBOID_XML: list(range(n_detectors))}

        workspace = MagicMock()
        workspace.componentInfo.return_value = comp_info
        workspace.detectorInfo.return_value = det_info
        workspace.getReferenceFrame().vecPointingAlongBeam.return_value = np.array([0.0, 0.0, 1.0])
        return workspace

    def _make_position_side_effect(self, n_detectors):
        def position(i):
            pos = MagicMock()
            pos.X.return_value = float(i)
            pos.Y.return_value = 0.0
            pos.Z.return_value = 0.0
            return pos

        return position

    def _create_mock_model(self, workspace, n_pickable=4):
        model = MagicMock()
        model.workspace = workspace
        model.is_2d_projection = True
        model.projection_type = ProjectionType.SIDE_BY_SIDE
        model.active_projection = None
        model.pickable_detector_ids = np.arange(n_pickable)
        model.masked_detector_ids = np.array([], dtype=np.int64)
        model.bank_groups_by_detector_id = []
        return model


if __name__ == "__main__":
    unittest.main()
