# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL-3.0+
"""Read a 3D mouse (SpaceMouse) through the spacenavd daemon on Linux.

spacenavd owns the device and sends every connected client its events over a Unix socket, each one
eight native ints: the event type, then for motion the x, y, z translation, the rx, ry, rz rotation
and the milliseconds since the previous motion event, or for a button press/release the button number.
Reading the socket needs nothing beyond the standard library, so there is no extra dependency.
"""

import os
import socket
import struct
import sys
import time
from typing import Callable

import numpy as np
from qtpy.QtCore import QObject, QSocketNotifier, QTimer, QCoreApplication

from mantid.kernel import logger

SOCKET_PATH = "/var/run/spnav.sock"

_EVENT = struct.Struct("8i")
_MOTION = 0
_BUTTON_PRESS = 1  # a release is type 2, which is ignored

# Largest deflection the device reports on any axis; motion is scaled by it to the range [-1, 1]
_FULL_DEFLECTION = 350.0
# Deflections below this fraction of full are treated as zero, so a resting cap does not drift the view
_DEADZONE = 0.05
# How often the camera is moved while the cap is deflected
_FRAME_INTERVAL_MS = 16
# Longest time step applied in one frame, so a stalled render does not make the view jump. It must be well
# above the time a large instrument takes to render, or the view moves slower than the cap is pushed.
_MAX_TIME_STEP = 0.25
# If no motion event arrives for this long the cap is taken to be at rest
_MOTION_TIMEOUT = 0.5


def scale_motion(raw: tuple[int, ...]) -> tuple[np.ndarray, np.ndarray]:
    """Turn a raw motion event's six axes into translation and rotation, each scaled to [-1, 1] with the deadzone removed."""
    axes = np.clip(np.array(raw[:6], dtype=float) / _FULL_DEFLECTION, -1.0, 1.0)
    axes[np.abs(axes) < _DEADZONE] = 0.0
    return axes[:3], axes[3:]


class SpaceNavController(QObject):
    """Connects to spacenavd and, while the cap is deflected, calls on_motion once a frame.

    on_motion receives the translation and rotation, each three values in [-1, 1] in spacenavd's axes, and
    the seconds since the last frame, so a callback multiplying by it moves at the same speed whatever the
    frame rate. on_button receives the button number when a button is pressed. is_active is asked before
    each frame: spacenavd sends events to every client whichever window has focus, so this lets only the
    focused Instrument View respond.
    """

    def __init__(
        self,
        on_motion: Callable[[np.ndarray, np.ndarray, float], None],
        on_button: Callable[[int], None] | None = None,
        is_active: Callable[[], bool] | None = None,
        socket_path: str = SOCKET_PATH,
        parent: QObject | None = None,
    ):
        super().__init__(parent)
        self._on_motion = on_motion
        self._on_button = on_button
        self._is_active = is_active
        self._buffer = b""
        self._translation = np.zeros(3)
        self._rotation = np.zeros(3)
        self._last_event_time = 0.0
        self._last_frame_time = 0.0

        self._socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self._socket.connect(socket_path)
        self._socket.setblocking(False)

        self._notifier = QSocketNotifier(self._socket.fileno(), QSocketNotifier.Type.Read, self)
        self._notifier.activated.connect(self._read_socket)

        self._timer = QTimer(self)
        self._timer.setInterval(_FRAME_INTERVAL_MS)
        self._timer.timeout.connect(self._on_frame)

    @classmethod
    def create_if_available(cls, *args, **kwargs) -> SpaceNavController | None:
        """Connect if spacenavd is running, otherwise return None. Never raises, as a 3D mouse is optional."""
        socket_path = kwargs.get("socket_path", SOCKET_PATH)
        # spacenavd is Linux only, and its socket exists only while it is running
        if QCoreApplication.instance() is None or not sys.platform.startswith("linux") or not os.path.exists(socket_path):
            return None
        try:
            controller = cls(*args, **kwargs)
        except OSError as ex:
            logger.debug(f"Could not connect to spacenavd at {socket_path}: {ex}")
            return None
        logger.debug(f"Connected to spacenavd at {socket_path}")
        return controller

    def close(self) -> None:
        """Stop reading and disconnect from spacenavd. Safe to call more than once."""
        self._timer.stop()
        if self._notifier is not None:
            self._notifier.setEnabled(False)
            self._notifier = None
        if self._socket is not None:
            self._socket.close()
            self._socket = None
        self._on_motion = None
        self._on_button = None
        self._is_active = None

    def _read_socket(self, *_) -> None:
        """Handle every event waiting on the socket.

        Everything waiting is read, not just one chunk, so the latest deflection is always the one used. A slow
        render can delay the notifier, and reading only part of the backlog would leave the view following where
        the cap was some time ago, and turning on after it has been let go.
        """
        while self._socket is not None:
            try:
                data = self._socket.recv(4096)
            except BlockingIOError:
                return
            except OSError as ex:
                logger.debug(f"Lost connection to spacenavd: {ex}")
                self.close()
                return
            if not data:
                logger.debug("spacenavd closed the connection")
                self.close()
                return

            self._buffer += data
            while len(self._buffer) >= _EVENT.size:
                event = _EVENT.unpack_from(self._buffer)
                self._buffer = self._buffer[_EVENT.size :]
                self._handle_event(event)

    def _handle_event(self, event: tuple[int, ...]) -> None:
        event_type = event[0]
        if event_type == _MOTION:
            self._translation, self._rotation = scale_motion(event[1:7])
            self._last_event_time = time.monotonic()
            if self._is_moving() and not self._timer.isActive():
                self._last_frame_time = self._last_event_time
                self._timer.start()
        elif event_type == _BUTTON_PRESS and self._on_button is not None and self._active():
            self._on_button(event[1])

    def _is_moving(self) -> bool:
        return bool(self._translation.any() or self._rotation.any())

    def _active(self) -> bool:
        return self._is_active is None or self._is_active()

    def _on_frame(self) -> None:
        # Catch up on events before moving, in case rendering has kept the socket notifier waiting
        self._read_socket()
        now = time.monotonic()
        if now - self._last_event_time > _MOTION_TIMEOUT:
            self._translation[:] = 0.0
            self._rotation[:] = 0.0
        if not self._is_moving() or self._on_motion is None:
            self._timer.stop()
            return
        time_step = min(now - self._last_frame_time, _MAX_TIME_STEP)
        self._last_frame_time = now
        if self._active():
            self._on_motion(self._translation.copy(), self._rotation.copy(), time_step)
