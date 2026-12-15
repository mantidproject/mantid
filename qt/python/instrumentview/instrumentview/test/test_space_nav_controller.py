# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL-3.0+
import os
import socket
import struct
import sys
import tempfile
import unittest
from unittest import mock

from numpy.testing import assert_array_almost_equal
from qtpy.QtCore import QCoreApplication, QEventLoop, QTimer

from instrumentview import SpaceNavController as space_nav_module
from instrumentview.SpaceNavController import SpaceNavController, scale_motion


def _motion(x=0, y=0, z=0, rx=0, ry=0, rz=0):
    return struct.pack("8i", 0, x, y, z, rx, ry, rz, 8)


def _button_press(button):
    return struct.pack("8i", 1, button, 0, 0, 0, 0, 0, 0)


def _button_release(button):
    return struct.pack("8i", 2, button, 0, 0, 0, 0, 0, 0)


class TestScaleMotion(unittest.TestCase):
    def test_scales_to_unit_range_and_splits_translation_from_rotation(self):
        translation, rotation = scale_motion((350, -175, 0, 70, 0, -350))
        assert_array_almost_equal(translation, [1.0, -0.5, 0.0])
        assert_array_almost_equal(rotation, [0.2, 0.0, -1.0])

    def test_clips_beyond_full_deflection(self):
        translation, _ = scale_motion((700, -700, 0, 0, 0, 0))
        assert_array_almost_equal(translation, [1.0, -1.0, 0.0])

    def test_small_deflections_are_zero(self):
        translation, rotation = scale_motion((4, -8, 2, 0, 10, -3))
        self.assertFalse(translation.any())
        self.assertFalse(rotation.any())


@unittest.skipUnless(sys.platform.startswith("linux"), "spacenavd is only supported on Linux")
class TestSpaceNavController(unittest.TestCase):
    """Drives the controller from a fake spacenavd listening on a Unix socket in a temporary directory."""

    @classmethod
    def setUpClass(cls):
        cls._app = QCoreApplication.instance() or QCoreApplication([])

    def setUp(self):
        self._tmpdir = tempfile.TemporaryDirectory()
        self._socket_path = os.path.join(self._tmpdir.name, "spnav.sock")
        self._server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self._server.bind(self._socket_path)
        self._server.listen(1)
        self.on_motion = mock.MagicMock()
        self.on_button = mock.MagicMock()
        self.active = True
        self.controller = SpaceNavController.create_if_available(
            on_motion=self.on_motion, on_button=self.on_button, is_active=lambda: self.active, socket_path=self._socket_path
        )
        self.assertIsNotNone(self.controller)
        self._client, _ = self._server.accept()

    def tearDown(self):
        self.controller.close()
        self._client.close()
        self._server.close()
        self._tmpdir.cleanup()

    def _process_events(self, milliseconds=60):
        loop = QEventLoop()
        QTimer.singleShot(milliseconds, loop.quit)
        loop.exec()

    def test_not_available_without_a_socket(self):
        missing = os.path.join(self._tmpdir.name, "missing.sock")
        self.assertIsNone(SpaceNavController.create_if_available(on_motion=self.on_motion, socket_path=missing))

    def test_not_available_off_linux(self):
        with mock.patch.object(space_nav_module.sys, "platform", "darwin"):
            self.assertIsNone(SpaceNavController.create_if_available(on_motion=self.on_motion, socket_path=self._socket_path))

    def test_motion_is_applied_each_frame_while_deflected(self):
        self._client.sendall(_motion(x=350, rz=-175))
        self._process_events()
        self.assertGreaterEqual(self.on_motion.call_count, 2)
        translation, rotation, time_step = self.on_motion.call_args.args
        assert_array_almost_equal(translation, [1.0, 0.0, 0.0])
        assert_array_almost_equal(rotation, [0.0, 0.0, -0.5])
        self.assertGreater(time_step, 0.0)
        self.assertLessEqual(time_step, space_nav_module._MAX_TIME_STEP)

    def test_motion_stops_when_the_cap_is_released(self):
        self._client.sendall(_motion(y=200))
        self._process_events()
        self._client.sendall(_motion())
        self._process_events()
        self.on_motion.reset_mock()
        self._process_events()
        self.on_motion.assert_not_called()

    def test_motion_stops_when_events_stop_arriving(self):
        self._client.sendall(_motion(y=200))
        with mock.patch.object(space_nav_module, "_MOTION_TIMEOUT", 0.05):
            self._process_events(150)
            self.on_motion.reset_mock()
            self._process_events()
        self.on_motion.assert_not_called()

    def test_a_frame_reads_waiting_events_before_moving(self):
        # As when a slow render keeps the socket notifier waiting: the release is on the socket but not yet read
        self._client.sendall(_motion(rx=350))
        self._process_events()
        self._client.sendall(_motion())
        self.on_motion.reset_mock()
        self.controller._on_frame()
        self.on_motion.assert_not_called()
        self.assertFalse(self.controller._timer.isActive())

    def test_a_backlog_larger_than_one_read_is_drained(self):
        self._client.sendall(_motion(x=350) * 200 + _motion(y=350))
        self.controller._read_socket()
        assert_array_almost_equal(self.controller._translation, [0.0, 1.0, 0.0])

    def test_events_split_across_reads_are_reassembled(self):
        data = _motion(z=350)
        self._client.sendall(data[:13])
        self._process_events(20)
        self._client.sendall(data[13:])
        self._process_events()
        translation, _, _ = self.on_motion.call_args.args
        assert_array_almost_equal(translation, [0.0, 0.0, 1.0])

    def test_button_press_is_reported_and_release_ignored(self):
        self._client.sendall(_button_press(1) + _button_release(1))
        self._process_events()
        self.on_button.assert_called_once_with(1)

    def test_nothing_is_applied_when_not_active(self):
        self.active = False
        self._client.sendall(_motion(x=350) + _button_press(0))
        self._process_events()
        self.on_motion.assert_not_called()
        self.on_button.assert_not_called()

    def test_daemon_closing_the_connection_disconnects(self):
        self._client.close()
        self._process_events()
        self.assertIsNone(self.controller._socket)

    def test_close_is_safe_to_call_twice(self):
        self.controller.close()
        self.controller.close()


if __name__ == "__main__":
    unittest.main()
