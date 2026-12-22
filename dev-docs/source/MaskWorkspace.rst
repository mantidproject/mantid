.. _MaskWorkspace:

MaskWorkspace
=============

.. contents::
  :local:

Overview
--------

A :py:obj:`mantid.dataobjects.MaskWorkspace` records which detectors should be excluded from a calculation.
It is separate from the data it describes, so one mask can be applied to many workspaces, combined with other masks, or saved to a file.

No single piece of code defines what a mask means. ``MaskWorkspace`` stores values, but each algorithm decides for itself which values to read and how to match them to detectors.
The same mask can therefore give different results in different places.
The intended meaning is written down in :ref:`the user documentation <maskdetectors_def_of_mask>`: 1 is masked, 0 is not. This page is about where the code departs from it.

The rest of this page has four main parts:

- `What a mask means in each context`_ describes how each part of Mantid uses masks. Read it if you pass a mask from one part to another.
- `Working with masks`_ is the recommended way to create, read, change and apply a mask. Start here.
- `Pitfalls`_ lists the places where the implementation behaves in ways you may not expect.
  Read it before writing C++ or Python that inspects a mask directly.
- `Towards a single design`_ gives advice for future designs: how to unify the conventions, and which differences are worth keeping.

File and function names are given throughout so that each statement can be checked against the code. See `Code references`_ for links.

The mental model
----------------

A ``MaskWorkspace`` is a :py:obj:`mantid.dataobjects.SpecialWorkspace2D`: a workspace in which every spectrum holds exactly one value.
The Y value of each spectrum is the mask:

.. list-table::
   :header-rows: 1
   :widths: 15 20 65

   * - Y value
     - Meaning
     - Name in ``MaskWorkspace.cpp``
   * - 0
     - Keep (unmasked)
     - ``LIVE_VALUE``
   * - 1
     - Exclude (masked)
     - ``DEAD_VALUE``

X and E values carry no mask information.

To find the value for a :term:`detector ID <Detector ID>`, the workspace uses a map from detector ID to :term:`workspace index <Workspace index>`
(``SpecialWorkspace2D::detID_to_WI``)::

    detector ID --(detID_to_WI)--> workspace index --> Y value

A mask built from an instrument has one spectrum per detector, and leaves out monitors by default.
A mask built from another workspace copies that workspace's grouping, so one spectrum, and therefore one mask value, may cover several detectors.
Every constructor starts with nothing masked. In particular, ``MaskWorkspace(workspace)`` does **not** copy the masking of ``workspace``; use :ref:`algm-ExtractMask` for that.

The two places a mask can live
##############################

This is the source of most of the confusion around masking. Mantid stores masking in two different places:

.. list-table::
   :header-rows: 1
   :widths: 20 40 40

   * -
     - Y values
     - Detector flags
   * - Stored in
     - The spectra of a ``MaskWorkspace``
     - ``DetectorInfo``, on **every** workspace that has an instrument
   * - Looked up by
     - Workspace index, or detector ID through the map
     - :term:`Detector index <Detector index>`
   * - Applies to
     - Whole spectra
     - Individual detectors
   * - Used for
     - Carrying a mask around
     - Marking the detectors of a data workspace as masked

``SpectrumInfo`` is not a third store. ``SpectrumInfo::isMasked`` reads the detector flags, and is true only if *all* detectors in the spectrum are flagged.

A ``MaskWorkspace`` has an instrument, so it has **both**: its Y values and its own set of detector flags.
Nothing keeps the two in step.

**Rule of thumb:** on a data workspace, use the detector flags. On a ``MaskWorkspace``, use the Y values.
``getMaskedDetectors`` is the most dependable way to read a mask, as it uses only the Y values and the detector IDs of each spectrum.

Do not assume that the detector flags of a ``MaskWorkspace`` are clear, because algorithms follow different conventions:

.. list-table::
   :header-rows: 1
   :widths: 50 50

   * - Mask produced by
     - Its own detector flags
   * - ``ExtractMask``, ``LoadMask``, ``LoadDiffCal``
     - Clear
   * - ``GetDetectorOffsets``, ``PDCalibration``, ``LoadCalFile``
     - Set to match the Y values
   * - ``FindDetectorsOutsideLimits``, ``MedianDetectorTest``, ``DetectorEfficiencyVariation``, ``CreatePSDBleedMask``
     - Copied from the input workspace, so newly masked detectors are not flagged.
       These masks also have an empty detector ID map. See `The detector ID map can be empty or stale`_.

This matters when you check or unmask a detector. See `isMasked reads both stores`_.

What a mask means in each context
---------------------------------

A ``MaskWorkspace`` carries no record of which convention it follows. You have to know this from where it came from and where it is going.

.. list-table::
   :header-rows: 1
   :widths: 20 30 25 25

   * - Context
     - What the mask is
     - What is read
     - Take care
   * - **Transfer**: ``ExtractMask``, ``LoadMask``, ``SaveMask``, ``MaskDetectors``
     - A portable copy of a mask
     - Y values, per spectrum
     - Matching may be by workspace index
   * - **Masked data**: any data workspace
     - Not a ``MaskWorkspace``. The mask is a property of the detectors.
     - Detector flags, per detector
     - Applying a mask also clears data
   * - **Calibration**: ``GetDetectorOffsets``, ``PDCalibration``
     - A running record. The algorithm adds the detectors that fail to the mask you pass in, **changing it in place**.
     - Both stores, synchronised on output
     - Needs one spectrum per non-monitor detector
   * - **Diagnostics**: ``FindDetectorsOutsideLimits``, ``MedianDetectorTest``, ``DetectorEfficiencyVariation``, ``CreatePSDBleedMask``
     - A test result for each spectrum
     - Y values
     - The detector ID map is empty, so lookups by ID fail
   * - **Calibration files**: ``SaveCalFile``, ``SaveDiffCal``
     - A column saying which detectors to use
     - ``isMasked`` for ``SaveCalFile``, Y values for ``SaveDiffCal``
     - The file has the **opposite** meaning: in ``select`` and ``use``, 1 means keep
   * - **Instrument view**: ``InstrumentActor``
     - Edits that are not yet applied to the data
     - ``isMasked``, combined with the flags of the data
     - The data is unchanged until the mask is applied
   * - **Peaks**: ``MaskDetectors`` on a ``PeaksWorkspace``
     - A set of detector flags
     - Detector flags only
     - An ordinary mask has no effect

Where masks go wrong
####################

Within one context, masks behave consistently. Problems occur at the boundaries, where a mask made under one convention is read under another.
Most of these failures are **silent**: the algorithm finishes and the result is wrong.

.. list-table::
   :header-rows: 1
   :widths: 30 30 28 12

   * - Mask from
     - Used by
     - Result
     - Silent?
   * - Diagnostics
     - ``ExtractMask``, ``SaveCalFile``, or any ``isMasked(id)``
     - Masked detectors are lost
     - **Yes**
   * - Diagnostics
     - ``GetDetectorOffsets``
     - Rejected
     - No
   * - Calibration
     - Code that unmasks a detector, or ``InvertMask``
     - ``isMasked`` still returns true
     - **Yes**
   * - A partly masked group
     - ``ExtractMask``
     - The whole group becomes masked
     - **Yes**
   * - A grouped workspace
     - ``SaveDiffCal``
     - All but the first detector in each group are saved as usable
     - **Yes**
   * - A grouped workspace
     - ``GetDetectorOffsets``, ``PDCalibration``
     - Rejected
     - No
   * - Any mask with clear flags
     - ``MaskDetectors`` on a ``PeaksWorkspace``
     - Nothing is masked
     - **Yes**
   * - Any mask
     - ``MaskDetectors`` on data with the same number of spectra in a different order
     - The wrong detectors are masked
     - **Yes**
   * - ``BinaryOperateMasks`` with ``AND``
     - ``MaskWorkspaceToCalFile``
     - Masked detectors are saved as usable
     - **Yes**
   * - Mask values in an ordinary ``Workspace2D``
     - ``MaskDetectors``
     - Ignored, or applied inverted
     - **Yes**

Before you pass a mask to a different context, check:

- **Type:** is it still a ``MaskWorkspace``? See below.
- **Polarity:** does 1 mean masked? ``IdentifyNoisyDetectors``, for example, returns an ordinary workspace in which **0** marks a noisy detector.
- **Grouping:** does the receiver need one spectrum per detector?
- **Flags and map:** does the receiver use ``isMasked`` or detector IDs?
  If so, clean the mask as shown in `isMasked reads both stores`_.

The workspace type changes the meaning
######################################

The ``MaskedWorkspace`` property of ``MaskDetectors`` accepts any workspace.
What it reads depends on the type of that workspace, the type of the target, and whether they have the same number of spectra:

.. list-table::
   :header-rows: 1
   :widths: 40 35 25

   * - ``MaskedWorkspace`` and target
     - Treated as masked
     - Matched by
   * - ``MaskWorkspace``, same number of spectra
     - Y value greater than 0.5
     - Workspace index
   * - ``MaskWorkspace``, different number, or ``ForceInstrumentMasking=True``
     - Y value greater than 0.5
     - Detector ID
   * - Any other workspace, same number of spectra
     - Detector flags. Y values are ignored.
     - Workspace index
   * - Any other workspace, different number
     - Y value **equal to 0**. Detector flags are ignored.
     - Detector ID
   * - ``MaskWorkspace``, target is a ``PeaksWorkspace``
     - Detector flags. Y values are ignored.
     - Detector index

The fourth case expects a workspace that has already been masked, because masking sets its data to 0. It has two side effects:

- Detectors that simply recorded no counts are masked too.
- A mask stored in an ordinary ``Workspace2D``, with 1 for masked, is applied **inverted**. With the same number of spectra it would do nothing at all.

``ForceInstrumentMasking`` has no effect unless ``MaskedWorkspace`` is a ``MaskWorkspace``.
The choice is made in ``MaskDetectors::exec``, ``handleMaskByMaskWorkspace``, ``handleMaskByMatrixWorkspace`` and ``appendToDetectorListFromWS``.

Working with masks
------------------

The usual workflow is to mask a workspace, extract the mask, then apply it elsewhere:

.. code-block:: python

    from mantid.simpleapi import CreateSampleWorkspace, ExtractMask, MaskDetectors, mtd

    # Four detectors, with IDs 4, 5, 6 and 7
    data = CreateSampleWorkspace(NumBanks=1, BankPixelWidth=2)
    other = CreateSampleWorkspace(NumBanks=1, BankPixelWidth=2)

    # Flag a detector on the data workspace
    MaskDetectors(data, DetectorList=[4])

    # Convert the detector flags to a MaskWorkspace
    ExtractMask(data, OutputWorkspace="mask")
    mask = mtd["mask"]
    print(mask.isMasked(4), mask.isMasked(5))  # True False

    # Mask one more detector, then apply the mask to another workspace
    mask.setValue(5, 1.0)
    print(list(mask.getMaskedDetectors()))  # [4, 5]
    MaskDetectors(other, MaskedWorkspace=mask)

.. warning:: A ``MaskWorkspace`` does not alter data, but applying one does.
    ``MaskDetectors`` clears the data in each masked spectrum of the target workspace, as well as setting the detector flags.
    Clone the workspace first if you need the original counts.

Algorithms
##########

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - To do this
     - Use
   * - Create a mask from a workspace's detector flags
     - :ref:`algm-ExtractMask`
   * - Apply a mask, or add detectors to one
     - :ref:`algm-MaskDetectors`
   * - Combine or invert masks
     - :ref:`algm-BinaryOperateMasks`, :ref:`algm-InvertMask`
   * - Read or write a mask file
     - :ref:`algm-LoadMask`, :ref:`algm-SaveMask`

Reading and changing a mask in code
###################################

.. list-table::
   :header-rows: 1
   :widths: 34 38 28

   * - To do this
     - C++
     - Python
   * - Create an empty mask
     - ``MaskWorkspace(instrument)``
     - :ref:`algm-ExtractMask` on an unmasked workspace
   * - Mask or unmask a detector ID
     - ``setMasked(id, bool)``
     - ``setValue(id, 1.0)`` or ``setValue(id, 0.0)``
   * - Check a detector ID
     - ``isMasked(id)``
     - ``isMasked(id)``
   * - List masked detector IDs
     - ``getMaskedDetectors()``
     - ``getMaskedDetectors()``
   * - Check that the mask covers a detector ID
     - ``containsDetID(id)``
     - Not available
   * - Mask or check a spectrum
     - ``setMaskedIndex(i, bool)``, ``isMaskedIndex(i)``
     - Read or write the Y value

If your algorithm needs a mask value for every detector, check for that in ``validateInputs``.
``GetDetectorOffsets::validateInputs`` is an example.

Pitfalls
--------

isMasked reads both stores
##########################

``MaskWorkspace::isMasked(id)`` returns true if the Y value is non-zero **or** the mask workspace's own detector flag is set.
Other methods and algorithms read only one of the two:

.. list-table::
   :header-rows: 1
   :widths: 60 20 20

   * - Code
     - Y values
     - Mask's own detector flags
   * - ``MaskWorkspace::isMasked``
     - Yes
     - Yes
   * - ``MaskWorkspace::isMaskedIndex``, ``getMaskedDetectors``, ``getMaskedWkspIndices``
     - Yes
     - No
   * - ``MaskDetectors`` applying a mask to a data workspace
     - Yes
     - No
   * - ``RemoveMaskedSpectra``, ``ExtractUnmaskedSpectra``, ``SaveMask``, ``BinaryOperateMasks``, ``InvertMask``
     - Yes
     - No
   * - ``MaskDetectors`` applying a mask to a ``PeaksWorkspace`` (``MaskDetectors::execPeaks``)
     - No
     - Yes
   * - ``ExtractMask`` with a ``MaskWorkspace`` as input
     - Yes
     - Yes

Consequences:

- If a detector flag is set on the mask, ``isMasked`` can report a detector as masked while ``getMaskedDetectors`` omits it.
- ``setMasked(id, false)`` changes only the Y value. If the flag is set, ``isMasked(id)`` stays true.
  This happens with masks from ``GetDetectorOffsets``, ``PDCalibration`` and ``LoadCalFile``.
- For the same reason, a detector whose flag is set still reads as masked after ``InvertMask``.
- An ordinary mask, with Y values but no flags, has **no effect** on a ``PeaksWorkspace`` in ``MaskDetectors``.

To turn any mask into one that is safe to check and edit, apply it to a workspace and extract it again:

.. code-block:: python

    # data is an unmasked workspace with the same instrument and spectra as the mask
    temp = CloneWorkspace(data)
    MaskDetectors(temp, MaskedWorkspace=mask)
    ExtractMask(temp, OutputWorkspace="clean_mask")

The output has clear flags and a complete detector ID map.
Do not run ``ExtractMask`` directly on the mask unless you know its map is complete, or masked detectors can be lost.

In C++, these methods deal with the two stores explicitly:

- ``combineToDetectorMasks`` adds the mask's values to a set of detector flags.
- ``combineFromDetectorMasks`` adds a set of detector flags to the Y values.
- ``isConsistentWithDetectorMasks`` compares ``isMasked`` with a set of detector flags.
  When called without an argument it uses the mask's own flags, which ``isMasked`` also reads.
  It therefore detects a masked Y value with no flag, but **not** a flag with an unmasked Y value.

The two ``combine`` methods only ever add masking; they never remove it.
All three throw ``NotImplementedError`` if the mask does not have one spectrum per non-monitor detector.

A detector that is not in the mask is not masked
################################################

If a detector ID is not in the map and its flag is not set, ``isMasked(id)`` returns false. It does not throw or warn.
The writing methods differ: ``setMasked`` and ``setValue`` throw ``std::invalid_argument`` for an unknown ID.

This means that an incomplete mask silently keeps the detectors it does not mention.
In C++, use ``containsDetID`` or ``containsDetIDs`` to tell "not masked" from "not in the mask".
Monitors are a common case, as they are left out by default.

Masks can be grouped
####################

``ExtractMask`` keeps the grouping of its input unless ``UngroupDetectors`` is true. In a grouped mask:

- Masking one detector masks **every** detector in its spectrum, because they share one Y value.
- As a result, ``ExtractMask`` on a grouped workspace can widen the mask. If detectors 4 and 5 are grouped and only 4 is flagged, the output masks both.
  ``SpectrumInfo::isMasked`` would report that same input spectrum as *not* masked, because it requires all detectors to be flagged.
- ``getNumberMasked`` counts a masked spectrum once, however many detectors it has.
  Use ``getMaskedDetectors().size()`` to count detectors.
- Not all algorithms support one. ``SaveDiffCal`` writes the mask value for only the first detector ID in each spectrum
  (``SaveDiffCal::writeIntFieldFromSVWS``), so the other detectors in a masked group are saved as usable.

Use ``UngroupDetectors=True`` if you need a value per detector.

MaskDetectors may match by workspace index
##########################################

When the mask and the target have the same number of spectra, ``MaskDetectors`` matches them by **workspace index** and ignores detector IDs.
Otherwise it matches by detector ID (``MaskDetectors::handleMaskByMaskWorkspace``).
If the spectra are in a different order in the two workspaces, matching by index masks the wrong detectors.
Set ``ForceInstrumentMasking=True`` to always match by detector ID.

``RemoveMaskedSpectra`` and ``ExtractUnmaskedSpectra`` always match by workspace index.

Detector IDs and indices are easy to mix up
###########################################

Detector IDs, detector indices and workspace indices are all plain integers, so the compiler cannot catch a mistake.
``isMasked`` takes a detector ID and ``isMaskedIndex`` takes a workspace index.
Passing an index to ``isMasked`` usually returns false, because the ID is unknown, or silently answers for a different detector.

The detector ID map can be empty or stale
#########################################

``detID_to_WI`` is a cache, and only some of the ways to create a mask fill it.

**Empty map.** Masks from ``FindDetectorsOutsideLimits``, ``MedianDetectorTest``, ``DetectorEfficiencyVariation`` and ``CreatePSDBleedMask`` have an empty map.
All four use ``DetectorDiagnostic::generateEmptyMask``, which calls ``create<MaskWorkspace>`` and never builds it. On these masks:

- ``isMasked(id)`` returns **false** for detectors that the algorithm masked, unless they were already flagged on its input.
- ``ExtractMask`` and ``SaveCalFile`` rely on ``isMasked``, so they silently drop those detectors.
- ``setMasked`` and ``setValue`` throw for every detector ID.
- ``getMaskedDetectors``, ``isMaskedIndex`` and ``MaskDetectors`` on a data workspace work correctly.

In C++, call ``buildDetectorIDMapping()`` on the mask. In Python, apply and extract the mask as shown in `isMasked reads both stores`_.
The ``MaskWorkspace(numvectors)`` constructor does not build the map either, and its spectra have no detector IDs, so only the index-based methods are useful on its result.

**Stale map.** Changing which detectors belong to a spectrum does not update it, and lookups by ID then use the wrong spectrum.
Call ``buildDetectorIDMapping()`` after any such change.

This has caused real bugs: masks loaded from file once had an incorrect map, which led to a crash in ``GetDetectorOffsets``
(`#40302 <https://github.com/mantidproject/mantid/pull/40302>`__).
``LoadNexusProcessed::reinitSpecialWorkspace2D`` now rebuilds it after loading.

Masked values are not always 1
##############################

``SpecialWorkspace2D::binaryAND`` adds the two values, so combining two masks with ``AND`` gives 2 where both are masked.
Code that reads Y values directly does not agree on what counts as masked:

- ``isMasked`` and ``isMaskedIndex``: any non-zero value
- ``MaskDetectors``: greater than 0.5
- ``SaveMask``: greater than 0.1
- ``ExtractUnmaskedSpectra``: 1 or more
- ``MaskWorkspaceToCalFile`` and some SANS scripts (``_yield_masked_det_ids``): exactly 1, so a value of 2 is treated as **not** masked

Write only 0 or 1, and test with ``isMaskedIndex`` or ``getMaskedDetectors`` rather than comparing with 1.

isMasked on a set means "all"
#############################

``isMasked`` with a set (a list in Python) returns true only if **every** detector is masked. For an empty set it returns false.

Why there are two stores
------------------------

``DetectorInfo`` holds the properties of an instrument's detectors as arrays with one entry per detector, including the mask and monitor flags.
Its hash map from detector ID to detector index, ``m_detIDToIndex``, is what ``DetectorInfo::indexOf`` uses.
This suits data workspaces, where algorithms loop over detectors by index.

``MaskWorkspace`` instead presents a mask as an ordinary workspace.
It can therefore be plotted, shown in the instrument view, saved, and passed between algorithms like any other workspace.
The cost is that it also inherits everything else a workspace has, including the second set of mask flags.
:py:obj:`mantid.dataobjects.GroupingWorkspace` uses the same ``SpecialWorkspace2D`` design, but its values are group numbers, so it does not have two competing answers.

Towards a single design
-----------------------

.. note:: This section is advice for future designs, not a plan for current Mantid.
    ``MaskWorkspace`` is used too widely, and is tied too closely to ``MatrixWorkspace``, for all of it to be practical here.
    `What is practical in current Mantid`_ lists the parts that are.
    The rest is for a replacement for ``MaskWorkspace``, or for any new type that has to carry a mask.

The context tables above show many conventions, but they are not all mistakes. Some exist for speed or because the data requires it.
The aim should be to keep those, and to replace the rest with one standard.

Differences worth keeping
#########################

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Difference
     - Reason
   * - Data workspaces use detector flags
     - Flags are the fastest to read (see below), and most algorithms loop over detectors or spectra by index.
   * - Masks are workspaces with Y values
     - They can be plotted, edited, saved and combined, and can exist without an instrument, as in ``LoadDiffCal``. Flags need a ``DetectorInfo``.
   * - One value per spectrum
     - A diagnostic test on grouped data gives one result per group. There is no result for each detector.
   * - Matching by workspace index
     - It avoids a lookup for every detector. This is safe when both workspaces have the same spectra in the same order.
   * - Calibration sets the flags of its output
     - Some algorithms read only the flags, so the output data must carry them.
   * - Zero counts treated as masked
     - It lets a workspace that has already been masked be used as the mask for one with a different grouping.
       It has real users, for example a solid angle workspace applied to raw data
       (`#40855 <https://github.com/mantidproject/mantid/pull/40855>`__).
   * - Calibration files use 1 for "keep"
     - Existing files must stay readable. Only the reader and writer should know about it.

The cost of each kind of read supports the first and fourth rows.
These are times to check every detector once, for 1,048,576 detectors with one detector per spectrum and 5% of them masked:

.. list-table::
   :header-rows: 1
   :widths: 70 30

   * - Operation
     - Time (ms)
   * - Detector flags, by detector index
     - 3
   * - ``SpectrumInfo::isMasked``, by workspace index
     - 25
   * - Y values, by workspace index
     - 35
   * - Convert all Y values to one array of flags
     - 38
   * - Compare the detector IDs of every spectrum in two workspaces
     - 55
   * - ``MaskWorkspace::isMasked(id)`` for every detector ID
     - 320
   * - Build ``detID_to_WI``
     - 300

*Single-threaded, median of 5, on one Linux workstation with the 18 December 2026 nightly build. Use them for comparison only.*

Two things follow. Converting a whole mask to flags costs about the same as reading its Y values once, and about an eighth of checking each detector with ``isMasked``.
A ``MaskWorkspace`` could therefore keep an array of flags internally and answer ``isMasked`` from it, at close to the speed of detector flags.
Checking that two workspaces really have matching spectra is also cheap enough to do every time.

Differences with no clear benefit
#################################

No technical reason was found for these, in the code or its history. Each should have one standard:

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Today
     - Proposed standard
   * - ``isMasked`` reads Y values and flags; ``getMaskedDetectors`` reads only Y values
     - All ``MaskWorkspace`` methods read only Y values
   * - Masked means non-zero, more than 0.1, more than 0.5, at least 1, or exactly 1, depending on the reader
     - Non-zero is masked, tested in one function. Only 0 and 1 are ever written, so ``AND`` gives 1.
   * - An unknown detector ID is "not masked" when read, but an error when written
     - An error in both cases, with ``containsDetID`` to check first
   * - The detector ID map may be empty or stale
     - The class builds it when first needed and discards it when the spectra change. Callers never manage it.
   * - A partly masked group is masked in ``ExtractMask`` but not in ``SpectrumInfo::isMasked``
     - ``isMasked`` always means "all". ``ExtractMask`` warns when it widens a mask.
   * - ``getNumberMasked`` counts spectra or detectors, depending on the mask
     - Two methods, one for each
   * - ``MaskDetectors`` reads flags instead of Y values for a ``PeaksWorkspace``
     - Y values for every target
   * - ``MaskDetectors`` infers what to read from the workspace type and size
     - ``MaskDetectors`` takes a ``MaskWorkspace``. For masked data, run ``ExtractMask`` first. Zero counts are used only if the caller requests it.
   * - ``IdentifyNoisyDetectors`` returns 0 for a noisy detector in an ordinary workspace
     - A ``MaskWorkspace``, with 1 for masked

The proposed design
###################

**Each kind of workspace has one store.** A data workspace uses its detector flags. A ``MaskWorkspace`` uses its Y values, and its own detector flags are never read or set.

**There is one way to ask.** Code that uses a mask asks ``isMasked``, and never needs to know which store holds the answer. The next section describes this interface.

**Speed is the job of the mask, not of the caller.** The mask may keep an array of flags so that ``isMasked`` is fast in a loop, but the array is private and is never handed out.
A raw array would bring back the original problem: the caller would have to know its order, what true means, and whether it is still up to date.

Each context keeps what it needs:

- **Transfer:** ``MaskDetectors`` keeps matching by workspace index, but first checks that the spectra match, and uses detector IDs if they do not.
- **Calibration:** the algorithm reads with ``isMasked`` and records failures with ``setMasked``. At the end, it applies the mask to the output data.
- **Diagnostics:** results stay one per spectrum, in Y values. The map is built only if something asks for it, so there is no added cost.
- **Files:** the reader and writer convert the meaning of 1 at the point of reading and writing, and write every detector in a group.
- **Peaks:** the mask is applied to a ``PeaksWorkspace`` in the same way as to any other data.
- **Instrument view:** pending edits stay in a ``MaskWorkspace``, and drawing uses ``isMasked`` by detector index, which avoids a lookup by ID for each detector.

One question, one answer
########################

The conventions multiplied because the public interface allows it. Code that wants to know whether a detector is masked can currently choose between:

- ``isMasked``, ``isMaskedIndex``, ``getMaskedDetectors`` and ``getValue`` on the mask
- the Y values, through ``y(i)``
- the mask's own ``detectorInfo().isMasked`` and ``spectrumInfo().isMasked``

These can disagree, and nothing tells the caller which is right. The effect is visible in the code that uses masks:

- At least five algorithms and several scripts read Y values directly, each with its own test for "masked".
- Two SANS helpers compare Y values with 1, with the comment "For some reason Detector.isMasked() does not work for MaskingWorkspaces".
  The author asked the obvious question, got the wrong store, and had to rely on an implementation detail instead.
- In Python, ``MaskWorkspace`` has no ``setMasked``, so scripts must write Y values with ``setValue``.

Better documentation cannot fix this. If two sources can be read, some code will read the wrong one.
How a mask is stored should be private, so that it can change without affecting the code that uses it.

**Proposed interface.** ``MaskWorkspace`` is the only object that code uses to ask about a mask:

.. code-block:: c++

    // Proposed. These overloads and types do not exist yet.
    class MaskWorkspace {
    public:
      bool isMasked(DetectorIndex index) const;           // fast, for loops
      bool isMasked(DetectorID id) const;                 // throws if the ID is unknown
      bool isMasked(const SpectrumDefinition &def) const; // true if all detectors are masked
      void setMasked(DetectorID id, bool masked = true);
      std::set<detid_t> getMaskedDetectors() const;

    private:
      // Stored values, detector ID map and any cached flags
    };

Code that uses a mask then has one thing to call, and nothing to interpret:

.. code-block:: c++

    for (size_t i = 0; i < detectorInfo.size(); ++i)
      if (!mask.isMasked(DetectorIndex(i)))
        process(i);

Details that matter:

- ``DetectorIndex`` and ``DetectorID`` are separate types, not plain integers, so that passing the wrong one does not compile.
- A mask without an instrument has no detector indices, so only the methods that use detector IDs work on it.
- ``setMasked`` updates any cached flags. The cache goes stale only if code bypasses ``setMasked`` and changes Y values directly.
  Current Mantid cannot prevent that, so it is a matter for code review. Algorithms that do it today, such as ``LoadMask``, ``LoadCalFile`` and the diagnostics, need to move to ``setMasked`` first.
- Reading a mask from several threads is safe if nothing changes it at the same time.
  Calibration algorithms read and update a mask in the same parallel loop, for different detectors. The cache should use one byte per detector, not ``std::vector<bool>``, whose neighboring values share memory.
- Data workspaces keep ``DetectorInfo::isMasked``. A mask and masked data are converted into each other only by ``ExtractMask`` and ``MaskDetectors``.
- ``setMasked`` should also be available in Python.
- Zero counts are not a mask. Code that wants to treat them as one creates a mask from them explicitly.

.. warning:: Applying a mask is the job of each algorithm, so the algorithm must make sure that the mask fits the data.
    A detector index is only valid for the instrument it came from. Before looping by index, check once that the mask and the data have the same instrument.
    ``GetDetectorOffsets::validateInputs`` checks that the mask covers every detector ID and that the detector counts match.

**What becomes private or is removed:**

.. list-table::
   :header-rows: 1
   :widths: 50 50

   * - Public today
     - Replaced by
   * - ``getValue``, ``setValue`` and direct use of Y values, to read or change a mask
     - ``isMasked``, ``setMasked``
   * - ``buildDetectorIDMapping``, ``isDetectorIDMappingEmpty``
     - Nothing. The class manages its own map.
   * - ``combineToDetectorMasks``, ``combineFromDetectorMasks``
     - One function that applies a mask to data, and ``ExtractMask`` for the reverse
   * - ``isConsistentWithDetectorMasks``
     - Nothing. With one store there is nothing to compare.
   * - The mask's own detector flags
     - Nothing. They are not used.

Enforcing it
############

``MaskWorkspace`` inherits publicly from ``MatrixWorkspace``, so ``y(i)`` and ``detectorInfo()`` remain available on every mask. There are three ways to deal with this.

**Block the methods on MaskWorkspace.** ``MaskWorkspace`` could redeclare the methods that expose its storage, so that calling them throws an exception or, better, does not compile (``= delete``).
This is a small change and catches mistakes in code that holds a ``MaskWorkspace``.

The block is skipped when a mask is used through a ``MatrixWorkspace`` pointer or reference, because ``y``, ``mutableY``, ``detectorInfo`` and ``spectrumInfo`` are not virtual.
That is acceptable. Code that needs to know what is masked should hold the mask as a ``MaskWorkspace``, and treating it as a plain ``MatrixWorkspace`` is a code smell to fix in that code.
It is not worth making these methods virtual to guard against it.
Generic code, such as plotting, saving and arithmetic, is different: it handles any workspace, does not interpret the mask, and should keep working.
For the same reason ``y`` should not be blocked in Python, where methods are looked up on the actual type and plotting relies on it.

The best methods to block first are those that generic code does not need on a mask: ``getValue``, ``setValue``, and changing the mask's own detector flags.
``SpecialWorkspace2D`` declares ``getValue`` and ``setValue``, so blocking them on ``MaskWorkspace`` does not affect ``GroupingWorkspace`` or ``OffsetsWorkspace``.
Existing callers must move to ``isMasked`` and ``setMasked`` first.

**Remove the inheritance.** This gives a real guarantee, but changing the base type affects every algorithm, script and interface that accepts a mask as a ``MatrixWorkspace``.
The cost is unlikely to be justified in current Mantid.

**Start with a separate type.** In a new design, a mask should not be a kind of data workspace.
It should hold its values privately, answer ``isMasked``, and produce an ordinary workspace only when one is needed for display or saving.
Then there is nothing to block, because the wrong question cannot be asked.

Another option is to use only detector flags everywhere, as suggested when the ``combine`` methods were added (commit ``3fca2df079e``).
This proposal agrees that algorithms should work with flags. It keeps Y values as the stored form of a mask because grouped results and masks without an instrument cannot be stored as flags.

What is practical in current Mantid
###################################

These changes do not need a new design. The first two fix wrong results without changing correct ones:

1. Build the detector ID map when needed. This fixes the diagnostics masks. Calling ``buildDetectorIDMapping()`` in ``generateEmptyMask`` is a smaller first step.
2. Fix the silent failures in ``SaveDiffCal``, ``MaskWorkspaceToCalFile`` and ``MaskDetectors`` on a ``PeaksWorkspace``, and make ``AND`` give 1.
3. Add ``setMasked`` and ``containsDetID`` to ``MaskWorkspace`` in Python, so that scripts do not have to use Y values.
4. Check that spectra match before matching by workspace index. This can change results, so it needs a release note and system tests.
5. Move code that reads Y values or flags directly to ``getMaskedDetectors`` or ``isMaskedIndex``, then block the methods it no longer needs.

The remaining ideas are best kept for a new design: one store for each type, a fast ``isMasked`` by detector index, separate types for IDs and indices, and a mask that is not a ``MatrixWorkspace``.

Advice for a new design
#######################

- **Store a mask in one place.** If a copy is needed for speed, keep it private and let only the mask update it.
- **Keep the storage private.** Offer ``isMasked``, not the values behind it, and do not hand out arrays or copies for callers to interpret.
- **Do not inherit an interface that contradicts your own.** Most of the problems on this page come from a mask also being a data workspace.
- **Define each term once:** which value means masked, what happens for an unknown detector, and whether a group is masked by "any" or "all".
- **Convert at the edges.** File formats and other conventions are translated when reading and writing, not in between.
- **Fail loudly.** A mask that cannot answer a question should raise an error, not return "not masked".
- **Provide a fast path for loops.** If the correct method is slow, people will go around it.

Code references
---------------

- `MaskWorkspace.h <https://github.com/mantidproject/mantid/blob/main/Framework/DataObjects/inc/MantidDataObjects/MaskWorkspace.h>`__
  and `MaskWorkspace.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/DataObjects/src/MaskWorkspace.cpp>`__:
  mask values, ``isMasked``, and the ``combine`` methods
- `SpecialWorkspace2D.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/DataObjects/src/SpecialWorkspace2D.cpp>`__:
  constructors, ``buildDetectorIDMapping``, ``getValue``, ``setValue``, ``binaryAND``
- `DetectorInfo.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/Geometry/src/Instrument/DetectorInfo.cpp>`__ (Geometry):
  ``indexOf``
- `DetectorInfo.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/Beamline/src/DetectorInfo.cpp>`__ (Beamline):
  storage of the detector flags
- `SpectrumInfo.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/API/src/SpectrumInfo.cpp>`__:
  ``isMasked`` and ``setMasked`` for a spectrum
- `MaskDetectors.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/DataHandling/src/MaskDetectors.cpp>`__:
  ``exec``, ``execPeaks``, ``handleMaskByMaskWorkspace``, ``handleMaskByMatrixWorkspace``, ``appendToDetectorListFromWS``
- `SaveDiffCal.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/DataHandling/src/SaveDiffCal.cpp>`__:
  ``writeIntFieldFromSVWS``
- `LoadCalFile.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/DataHandling/src/LoadCalFile.cpp>`__
  and `PDCalibration.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/Algorithms/src/PDCalibration.cpp>`__:
  masks whose detector flags are set
- `MaskWorkspaceToCalFile.py <https://github.com/mantidproject/mantid/blob/main/Framework/PythonInterface/plugins/algorithms/MaskWorkspaceToCalFile.py>`__
  and `SANS utils.py <https://github.com/mantidproject/mantid/blob/main/scripts/SANS/sans/common/utils.py>`__:
  comparisons with exactly 1. See also `calculate_transmission_helper.py <https://github.com/mantidproject/mantid/blob/main/scripts/SANS/sans/algorithm_detail/calculate_transmission_helper.py>`__.
- `ExtractMask.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/Algorithms/src/ExtractMask.cpp>`__
- `GetDetectorOffsets.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/Algorithms/src/GetDetectorOffsets.cpp>`__:
  ``validateInputs``, and synchronising the two stores in ``exec``
- `DetectorDiagnostic.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/Algorithms/src/DetectorDiagnostic.cpp>`__:
  ``generateEmptyMask``
- `IdentifyNoisyDetectors.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/Algorithms/src/IdentifyNoisyDetectors.cpp>`__:
  ``getStdDev`` sets noisy detectors to 0
- `SaveCalFile.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/DataHandling/src/SaveCalFile.cpp>`__:
  ``select`` column
- `InstrumentActor.cpp <https://github.com/mantidproject/mantid/blob/main/qt/widgets/instrumentview/src/InstrumentActor.cpp>`__:
  ``initMaskHelper``, ``applyMaskWorkspace``
- `LoadNexusProcessed.cpp <https://github.com/mantidproject/mantid/blob/main/Framework/DataHandling/src/LoadNexusProcessed.cpp>`__:
  ``reinitSpecialWorkspace2D``
- `MaskWorkspaceTest.h <https://github.com/mantidproject/mantid/blob/main/Framework/DataObjects/test/MaskWorkspaceTest.h>`__:
  short examples of the C++ interface

See also the :ref:`Glossary`.
