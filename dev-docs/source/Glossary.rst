.. _Glossary:

Glossary
========

.. glossary::

    Detector ID
        A unique integer associated with each :term:`pixel <Pixel>` in the instrument.
        Apart from uniqueness, detector ID values are arbitrary. For example, they are not required to be consecutive,
        and negative values may be used to indicate pixels with a special function, such as monitor pixels.
        A value of 0 is not used at SNS or HFIR but may be used elsewhere.

    Detector index
        The position of a detector in the arrays held by ``DetectorInfo``, counting from 0.
        ``DetectorInfo::indexOf`` converts a :term:`detector ID <Detector ID>` to a detector index.

    Pixel
        The smallest physical sensing element for particle-flux measurement.
        Detector panels are composed of pixels.

    Workspace index
        The position of a spectrum in a workspace, counting from 0.
        A spectrum may be associated with any number of :term:`detector IDs <Detector ID>`.
