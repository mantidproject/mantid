.. _GravityCorrectionQ3D:

Gravity correction in reciprocal space
======================================

.. contents::
  :local:

Why directions are normally fixed per pixel
-------------------------------------------

:ref:`algm-ConvertToMD` computes the momentum transfer of every event as
:math:`\mathbf{Q} = \mathbf{k}_i - \mathbf{k}_f` (or its negative, with the
``Crystallography`` convention). For the ``Q3D`` transformation the incident
wave vector :math:`\mathbf{k}_i` points along the lab :math:`+z` axis, and the
final wave vector :math:`\mathbf{k}_f` points from the sample to the pixel.
Both directions are therefore fixed for each pixel. They are computed once by
:ref:`algm-PreprocessDetectorsToMD`, and only the magnitude :math:`k` changes
from event to event.

Gravity breaks this assumption. A neutron follows a parabola in the vertical
plane, so its true incoming and outgoing directions depend on its wavelength.
The ``GravityCorrection`` option of ``Q3D`` corrects both directions for every event.
It keeps everything else of ``Q3D``: frames, scalings, goniometer and lattice.

The effect matters most for horizontal-sample reflectometry at long
wavelength and small angle, where gravity acts in the scattering plane. On the
SNS Liquids Reflectometer (REF_L) at 17.5 Å and :math:`\theta = 0.64^\circ`,
the incoming leg changes :math:`Q` by about 1.4 % and the outgoing leg by about
1.2 %. Below about 5 Å the correction is negligible. On an instrument with a
vertical sample, whose scattering plane is horizontal, such as REF_M, gravity
acts out of the plane: it moves :math:`Q` vertically, out of the scattering
plane, and changes specular :math:`Q` only at second order. That matters for
off-specular and grazing-incidence scattering resolved along the vertical. The
sample orientation is given by ``gravity_surface_normal``.

Without a surface normal the sample is treated as bulk, with no reflecting
surface, which suits small-angle scattering and other elastic measurements; see
`Small-angle scattering`_.

Trajectory
----------

With :math:`s` the horizontal distance along the direction of travel and
:math:`y` the height above true horizontal, a neutron of wavelength
:math:`\lambda` and speed :math:`v`, leaving :math:`s = 0` with slope
:math:`\tan\epsilon_0`, follows

.. math::

   y = y_0 + s \tan\epsilon_0 - k_g (1 + \tan^2\epsilon_0)\, s^2, \qquad
   k_g = \frac{g}{2 v^2} = \frac{g\, m_n^2 \lambda^2}{2 h^2}
       = \frac{g\, m_n^2}{2\hbar^2 k^2}.

The factor :math:`1 + \tan^2\epsilon_0` appears because the horizontal speed
is :math:`v \cos\epsilon_0`; it differs from 1 by about :math:`10^{-4}` at
reflectometry angles, but by a third at :math:`30^\circ`. For a segment of
horizontal length :math:`L` at a small slope, the slope of the path at its
start is the chord slope :math:`+\,k_g L`, and at its end the chord slope
:math:`-\,k_g L`. All slopes are signed along the direction of travel, so the
same rules hold whether the beam comes down onto the sample ("reflection up")
or up from below ("reflection down").

Incoming leg
############

Two slits at horizontal distances :math:`X_1 < X_2` upstream of the sample
define a straight line of slope :math:`\tan\epsilon` through the sample centre.
The parabola through both slit centres has, at the sample centre, the slope

.. math::

   \tan\theta' = \tan\epsilon - k_g' (X_1 + X_2), \qquad
   k_g' = k_g (1 + \tan^2\epsilon).

The path stays within :math:`k_g (X_1 + X_2)` of the nominal beam, so taking
its curvature at the beam slope is exact to first order in :math:`k_g`. The
formulae below use :math:`k_g'` for the incoming leg.

Without the slit distances, :math:`X_1 = X_2 = 0`: the incoming path is the
straight nominal beam through the sample centre, and only the outgoing leg is
corrected, as SANS reduction does.

The path meets the horizontal sample plane a distance :math:`x'` upstream of
the centre, at the root of :math:`k_g' x'^2 + \tan\theta'\, x' + k_g' X_1 X_2 = 0`
nearest the centre. The incoming slope is taken there, as
:math:`\tan\theta' + 2 k_g' x'` in signed form. This is the same result as
Campbell *et al.* (2011), Eqs. 3 and 4, with Eq. 4 as corrected in the 2015
erratum. The slope at the centre is within about 2 % of it.

A surface that rises with slope :math:`\tan\beta` along the incident
direction is met where :math:`k_g' x'^2 + (\tan\theta' - \tan\beta)\, x' + k_g' X_1 X_2 = 0`,
a height :math:`x' \tan\beta` below the centre, where :math:`\tan\beta` is
the slope of the line where the surface cuts the vertical plane through the
beam. The path never leaves that plane, so nothing else about the surface
matters: :math:`\tan\beta` is set by the components of the surface normal
(``gravity_surface_normal``, rotated into the lab frame by the goniometer)
along true vertical and the incident horizontal direction. The surface is
taken to pass through the sample position. If the quadratic has no real root,
the path never meets the surface and the event is dropped. Both roots lie on
the same side of the sample centre; if the nearer one is upstream of the near
slit, the path meets the surface only before the slit and the event is dropped
too.

Outgoing leg
############

The straight line from the sample to a pixel, of slope :math:`\tan\alpha` over
the horizontal distance :math:`L_{2h}`, lies below the true outgoing direction.
The path that reaches the pixel leaves with the slope

.. math::

   \tan\theta_f = \frac{2 (\tan\alpha + k_g L_{2h})}
                         {1 + \sqrt{1 - 4 k_g L_{2h} (\tan\alpha + k_g L_{2h})}}
                  \approx \tan\alpha + k_g L_{2h} (1 + \tan^2\alpha),

the exact root of the trajectory equation. To first order this raises the
pixel by :math:`k_g L_2^2`, with :math:`L_2` the full sample-pixel distance,
as in the SANS gravity correction of :ref:`algm-Q1D`.

The outgoing chord starts at the point where the incoming path met the sample
plane rather than at the sample centre. Compared with a chord from the centre,
this changes :math:`\alpha` by a relative amount of about :math:`x'/L_2`,
which is comparable to the terms being corrected.

Vertical or bulk sample
#######################

The horizontal path is a straight line, so the neutron meets a vertical surface
at the sample centre horizontally, a height :math:`k_g' X_1 X_2` below it. The incoming slope is the slope at the centre,
:math:`\tan\epsilon - k_g' (X_1 + X_2)`, and the outgoing chord starts from the
lower point, which raises its slope by :math:`k_g' X_1 X_2 / L_{2h}`. Both legs
tilt :math:`\mathbf{k}_i` and :math:`\mathbf{k}_f` vertically, which is out of
the scattering plane; the in-plane components change only at second order.
A bulk sample, with no surface, is treated the same way: the beam defined by
the slits passes the sample centre that far below it.

What is not changed
###################

- The time-of-flight to wavelength conversion. The curved path is longer than
  the straight one by about :math:`10^{-7}`, and the horizontal velocity is
  unchanged.
- The fall between the moderator and the first slit. It only changes which
  part of the guide each wavelength comes through, an intensity effect that the
  direct-beam normalisation removes.
- The direct beam. It also falls, over the whole slit-to-detector path. If a
  workflow sets :math:`\theta` from the reflected spot relative to the direct
  beam, that drop has to be accounted for once, outside this transformation.

Signs
-----

With the beam coming down onto the sample, gravity makes the incoming angle
:math:`\theta'` larger and the angle :math:`\alpha` of the pixel smaller than
the true outgoing angle. With the beam coming up from below, both signs flip.
Without the correction, :math:`Q` comes out too low on both legs for reflection
up, and too high for reflection down. The sign is carried by the beam elevation
(``gravity_beam_elevation``): negative when the beam descends.

Small-angle scattering
----------------------

For SANS and other bulk samples no ``gravity_*`` log is needed. Without the slit
distances the incoming beam is taken as straight along lab :math:`+z` through
the sample centre, and only the outgoing leg is corrected: each pixel is
effectively raised by the drop over its flight path, as
:ref:`algm-Q1D` and :ref:`algm-Qxy` do with ``AccountForGravity`` and the default
``ExtraLength`` of 0. They raise the pixel by :math:`k_g L_2^2`, the first-order
drop, where this correction solves the outgoing path exactly, so the two agree to
first order in the drop: at small angles the difference is negligible, and the
two gave the same :math:`I(Q)` on LOQ data. A non-zero ``ExtraLength``, which
adds the fall along a length of collimation, has no counterpart here; give the
slit distances instead.

.. code-block:: python

   ws = ConvertUnits(ws, "Wavelength")
   md = ConvertToMD(ws, QDimensions="Q3D", dEAnalysisMode="Elastic", Q3DFrames="Q_lab", GravityCorrection=True)

Give ``gravity_slit_near_distance`` and ``gravity_slit_far_distance`` as well to
correct the incoming leg through the collimation. Gravity there lowers the beam
at the sample by :math:`k_g X_1 X_2` and tilts it down by :math:`k_g (X_1 + X_2)`,
which the SANS reduction algorithms approximate only through ``ExtraLength``.

When comparing with :ref:`algm-Q1D` or :ref:`algm-Qxy` on histogram data, note
that :ref:`algm-ConvertToMD` places each bin at the mean of :math:`k` at its edges,
the harmonic mean of the wavelengths, while the SANS algorithms use the
arithmetic centre. With coarse wavelength bins that difference is larger than
the gravity correction; convert to point data first to use the same wavelengths.

Parameters for REF_L
--------------------

On the SNS Liquids Reflectometer (REF_L, BL-4B) all four ``gravity_*`` logs
follow from the run's own logs and the instrument parameters. Take the last
value of each log series, as earlier entries can predate the run. Where a log
or parameter is missing, the defaults in brackets are those of the
`LiquidsReflectometer <https://github.com/neutrons/LiquidsReflectometer>`_
reduction.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Log
     - Source
   * - ``gravity_slit_near_distance``
     - :math:`X_1`: the instrument parameter ``xi-reference`` (445 mm, the ``xi`` reading
       with the Si slit at the sample) minus ``BL4B:Mot:xi.RBV`` (310 mm), converted to metres
   * - ``gravity_slit_far_distance``
     - :math:`X_2`: the instrument parameter ``s1-sample-distance`` (1.485 m)
   * - ``gravity_beam_elevation``
     - :math:`\epsilon`. Its magnitude is ``BL4B:Mot:thi.RBV`` in earth-centred geometry, or
       ``BL4B:Mot:thi.RBV`` minus ``BL4B:CS:BeamToEarthCenterAngleOffset`` in beam-centred geometry
       (4°, the incline of the beamline optics, for older runs without that log). The geometry is
       earth-centred when ``BL4B:CS:Mode:Coordinates`` is 0, or, for runs without that log, when
       ``BL4B:CS:ExpPl:OperatingMode`` is ``Free Liquid``. It is negative for reflection up, when
       ``BL4B:Mot:ths.RBV`` is at least -0.001, and positive for reflection down. A direct beam
       takes the sign of its reflected run. Converted to radians.
   * - ``gravity_surface_normal``
     - The sample surface makes the angle :math:`\theta` with the incident beam: ``BL4B:Mot:thi.RBV``
       in earth-centred geometry, where the liquid surface is horizontal, or ``BL4B:Mot:ths.RBV`` in
       beam-centred geometry, where the sample is tilted relative to the inclined beam. These are the
       angles LiquidsReflectometer takes for :math:`\theta`. The normal is
       :math:`(0, \cos a, -\sin a)` in the lab frame, with :math:`a = |\theta|` for reflection up and
       :math:`-|\theta|` for reflection down; in earth-centred geometry that is true vertical,
       :math:`(0, \cos\epsilon, \sin\epsilon)`. The log is in the sample frame, so rotate it back by
       the goniometer: :math:`R^T (0, \cos a, -\sin a)`

The REF_L instrument definition places the detector arm with no rotation, so
the reduction must also put the detector at its true angle before
:ref:`algm-ConvertToMD`. In Python:

.. code-block:: python

   import numpy as np

   run = ws.run()
   instrument = ws.getInstrument()

   def last(name, default=None):
       if not run.hasProperty(name):
           if default is None:
               raise RuntimeError(f"Log {name} not found")
           return default
       value = run.getProperty(name).value
       return value[-1] if hasattr(value, "__len__") and not isinstance(value, str) else value

   def parameter(name, default):
       return instrument.getNumberParameter(name)[0] if instrument.hasParameter(name) else default

   near_slit = (parameter("xi-reference", 445.0) - last("BL4B:Mot:xi.RBV", 310.0)) / 1000.0
   far_slit = parameter("s1-sample-distance", 1.485)

   if run.hasProperty("BL4B:CS:Mode:Coordinates"):
       earth_centred = int(last("BL4B:CS:Mode:Coordinates")) == 0
   else:
       earth_centred = run.hasProperty("BL4B:CS:ExpPl:OperatingMode") and last("BL4B:CS:ExpPl:OperatingMode") == "Free Liquid"
   thi_reading = last("BL4B:Mot:thi.RBV")
   ths_reading = last("BL4B:Mot:ths.RBV")
   reflect_up = ths_reading >= -0.001
   sign = 1.0 if reflect_up else -1.0
   if earth_centred:
       theta_in = abs(thi_reading)  # beam slope from true horizontal
       theta = abs(thi_reading)  # angle between the beam and the horizontal liquid surface
   else:
       offset = last("BL4B:CS:BeamToEarthCenterAngleOffset", 4.0)
       theta_in = abs(thi_reading - offset)
       theta = abs(ths_reading)  # the sample is tilted relative to the inclined beam
   elevation = np.radians(-sign * theta_in)

   a = sign * np.radians(theta)
   normal = run.getGoniometer().getR().T @ np.array([0.0, np.cos(a), -np.sin(a)])

   run.addProperty("gravity_slit_near_distance", float(near_slit), "m", True)
   run.addProperty("gravity_slit_far_distance", float(far_slit), "m", True)
   run.addProperty("gravity_beam_elevation", float(elevation), "rad", True)
   run.addProperty("gravity_surface_normal", ",".join(repr(float(v)) for v in normal), True)

References
----------

#. R.A. Campbell *et al.*, "FIGARO: The new horizontal neutron reflectometer at
   the ILL", Eur. Phys. J. Plus **126**, 107 (2011), §3.4.
#. R.A. Campbell *et al.*, Erratum, Eur. Phys. J. Plus **130**, 220 (2015).

.. categories:: Concepts
