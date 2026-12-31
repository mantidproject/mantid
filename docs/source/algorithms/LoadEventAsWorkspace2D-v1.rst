
.. algorithm::

.. summary::

.. relatedalgorithms::

.. properties::

Description
-----------


This algorithm loads event data, integrating the events during loading. It will also set the X-axis based on log data. This will be mostly used by constant wavelength instruments that collect event data but are not performing event filtering. It will be faster than running :ref:`LoadEventNexus <algm-LoadEventNexus>` then doing :ref:`Integration <algm-Integration>`.

An example usage is instead of running :ref:`LoadEventNexus <algm-LoadEventNexus>` then :ref:`HFIRSANS2Wavelength <algm-HFIRSANS2Wavelength>`, you can just use ``LoadEventAsWorkspace2D``.

The X-axis is set based on the either the provided parameters ``XCenter`` and ``XWidth`` of the mean of the log values defined by ``XCenterLog`` and ``XWidthLog``. The X-axis bin will be centered on ``XCenter`` with a width of ``XCenter*XWidth``.

Paused runs
###########

By default, the intervals in which the ``pause`` log is not 0 are excluded, as :ref:`LoadEventNexus <algm-LoadEventNexus>` does. The events recorded during a pause are not counted, and the ``duration``, the proton charge and the time-series sample logs refer only to the time in which the run was not paused. The ``pause`` log is used only if it has more than one entry, and only if it is loaded, so it must not be excluded by ``LogBlockList`` or left out of ``LogAllowList``; a warning is logged if one of these lists is set and the log is not loaded. If the time window given by ``FilterByTimeStart`` and ``FilterByTimeStop`` is used, only the time of the window that is not paused is kept. The algorithm fails if the whole run is paused, if the time window contains only paused time, or if the time window lies outside the run.

Set ``IncludeRunPauses`` to ``True`` to keep the events recorded during a pause and the values stored in the file. :ref:`LoadEventNexus <algm-LoadEventNexus>` has no such property; there, setting the configuration key ``loadeventnexus.keeppausedevents`` has the same effect as ``IncludeRunPauses=True``.


Usage
-----
..  Try not to use files in your examples,
    but if you cannot avoid it then the (small) files must be added to
    autotestdata\UsageData and the following tag unindented
    .. include:: ../usagedata-note.txt

**Example - LoadEventAsWorkspace2D compared to LoadEventNexus+HFIRSANS2Wavelength**

.. code-block:: python

   ws = LoadEventAsWorkspace2D("CG3_16931")

   ws2 = LoadEventNexus("CG3_16931")
   ws2 = HFIRSANS2Wavelength(ws2)

   CompareWorkspaces(Workspace1=ws, Workspace2=ws2)

.. categories::

.. sourcelink::
