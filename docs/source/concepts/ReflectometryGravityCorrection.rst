.. _ReflectometryGravityCorrection:

Gravity correction for reflectometry in reciprocal space
========================================================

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

The effect matters for horizontal-sample reflectometry at long wavelength and
small angle, where gravity acts in the scattering plane. On the SNS Liquids
Reflectometer (REF_L) at 17.5 Å and :math:`\theta = 0.64^\circ`, the incoming
leg changes :math:`Q` by about 1.4 % and the outgoing leg by about 1.2 %.
Below about 5 Å the correction is negligible. On an instrument with a vertical
sample, whose scattering plane is horizontal, such as REF_M, gravity acts out
of the plane: it moves :math:`Q` vertically, out of the scattering plane, and
changes specular :math:`Q` only at second order. That matters for off-specular
and grazing-incidence scattering resolved along the vertical. The sample
orientation is given by ``gravity_surface_normal``; without it the sample is
treated as bulk, with no reflecting surface, which also suits elastic
measurements other than reflectometry.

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
the path never meets the surface and the event is dropped.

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

References
----------

#. R.A. Campbell *et al.*, "FIGARO: The new horizontal neutron reflectometer at
   the ILL", Eur. Phys. J. Plus **126**, 107 (2011), §3.4.
#. R.A. Campbell *et al.*, Erratum, Eur. Phys. J. Plus **130**, 220 (2015).

.. categories:: Concepts
