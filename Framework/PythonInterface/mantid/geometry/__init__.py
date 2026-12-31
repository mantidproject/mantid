# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
# ruff: noqa: E402,F403   # Allow module import not at top and wild imports
"""
mantid.geometry
===============

Defines Python objects that wrap the C++ Geometry namespace.

"""

###############################################################################
# Load the C++ library
###############################################################################
from mantid.utils import import_mantid_cext

import_mantid_cext("._geometry", "mantid.geometry", globals())

###############################################################################
# While the component classes are converted one at a time to views of a
# beamline, a component of a class may be a view or a legacy component. The
# class's name stands for both, so that isinstance holds for either kind.
###############################################################################
import abc as _abc


def _either_kind(name, doc, *kinds):
    """An abstract class that each of kinds, and their subclasses, are instances of."""
    either = _abc.ABCMeta(name, (_abc.ABC,), {"__doc__": doc, "__module__": __name__})
    for kind in kinds:
        either.register(kind)
    return either


# The legacy and view classes are put into globals() by import_mantid_cext
Component = _either_kind(
    "Component",
    "A component of an instrument: a legacy component such as an ObjComponent, or a view of a beamline.",
    globals()["Component"],
    globals()["ComponentView"],
)
ObjComponent = _either_kind(
    "ObjComponent",
    "A component of an instrument with a shape: a legacy component such as a Detector, or a view of a beamline.",
    globals()["ObjComponent"],
    globals()["ObjComponentView"],
)

###############################################################################
# Make aliases accessible in this namespace
###############################################################################
from mantid.geometry._aliases import *
