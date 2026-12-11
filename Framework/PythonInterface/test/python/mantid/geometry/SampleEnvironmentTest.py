# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import unittest

from mantid.geometry import Container, SampleEnvironment
from mantid.simpleapi import CreateSampleWorkspace, DeleteWorkspace, SetSample


def _create_shape(geometry, material):
    """Returns a shape with the given geometry and material, made by SetSample on a scratch workspace."""
    ws = CreateSampleWorkspace(NumBanks=1, BankPixelWidth=1, OutputWorkspace="__sample_environment_test_shape")
    SetSample(ws, Geometry=geometry, Material=material)
    shape = ws.sample().getShape()
    DeleteWorkspace(ws)
    return shape


class SampleEnvironmentTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls._can_shape = _create_shape(
            {"Shape": "HollowCylinder", "Height": 4.0, "InnerRadius": 0.5, "OuterRadius": 0.6, "Center": [0.0, 0.0, 0.0]},
            {"ChemicalFormula": "V"},
        )
        cls._shield_shape = _create_shape(
            {"Shape": "HollowCylinder", "Height": 6.0, "InnerRadius": 2.0, "OuterRadius": 2.1, "Center": [0.0, 0.0, 0.0]},
            {"ChemicalFormula": "Al"},
        )

    def test_container_can_be_created_from_shape(self):
        container = Container(self._can_shape)

        self.assertEqual(self._can_shape.getShapeXML(), container.getShape().getShapeXML())

    def test_container_and_environment_reject_missing_objects(self):
        with self.assertRaises(ValueError):
            Container(None)
        with self.assertRaises(ValueError):
            SampleEnvironment("test_environment", None)
        environment = SampleEnvironment("test_environment", Container(self._can_shape))
        with self.assertRaises(ValueError):
            environment.add(None)

    def test_environment_can_be_created_from_container(self):
        environment = SampleEnvironment("test_environment", Container(self._can_shape))

        self.assertEqual("test_environment", environment.name())
        self.assertEqual(1, environment.nelements())
        self.assertEqual(self._can_shape.getShapeXML(), environment.getContainer().getShape().getShapeXML())

    def test_components_can_be_added(self):
        environment = SampleEnvironment("test_environment", Container(self._can_shape))

        environment.add(self._shield_shape)

        self.assertEqual(2, environment.nelements())
        self.assertEqual(self._shield_shape.getShapeXML(), environment.getComponentPtr(1).getShapeXML())

    def test_getComponentPtr_index_zero_is_container(self):
        environment = SampleEnvironment("test_environment", Container(self._can_shape))

        container = environment.getComponentPtr(0)

        self.assertTrue(isinstance(container, Container))
        self.assertEqual(self._can_shape.getShapeXML(), container.getShape().getShapeXML())

    def test_getComponentPtr_raises_for_invalid_index(self):
        environment = SampleEnvironment("test_environment", Container(self._can_shape))

        with self.assertRaises(IndexError):
            environment.getComponentPtr(1)

    def test_environment_can_be_set_on_sample(self):
        environment = SampleEnvironment("test_environment", Container(self._can_shape))
        environment.add(self._shield_shape)
        ws = CreateSampleWorkspace(NumBanks=1, BankPixelWidth=1, StoreInADS=False)

        ws.sample().setEnvironment(environment)

        self.assertTrue(ws.sample().hasEnvironment())
        self.assertEqual("test_environment", ws.sample().getEnvironment().name())
        self.assertEqual(2, ws.sample().getEnvironment().nelements())

    def test_component_outlives_the_environment_it_came_from(self):
        ws = CreateSampleWorkspace(NumBanks=1, BankPixelWidth=1, StoreInADS=False)
        original = SampleEnvironment("original", Container(self._can_shape))
        original.add(self._shield_shape)
        ws.sample().setEnvironment(original)
        component = ws.sample().getEnvironment().getComponentPtr(1)
        del original

        ws.sample().setEnvironment(SampleEnvironment("replacement", Container(self._can_shape)))

        self.assertEqual(self._shield_shape.getShapeXML(), component.getShapeXML())


if __name__ == "__main__":
    unittest.main()
