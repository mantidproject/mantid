.. _ToolsOverview:

==============
Tools Overview
==============

.. toctree::
   :hidden:

   AlgorithmProfiler
   ClangTidy
   Graphify


.. _class_maker_py:

Creating classes: class_maker.py
--------------------------------

To make it faster to create a new cpp class.
This is a small python script located in `buildconfig/class_maker.py <https://github.com/mantidproject/mantid/blob/main/buildconfig/class_maker.py>`_.
It generates the ``.cpp``, ``.h``, and test files for a class along with some code stubs.
It can also flesh out more methods for new Algorithms, using the ``--alg`` option which also creates a stub user documentation page ``.rst``.

.. this is created by running
   python buildconfig/class_maker.py --help > dev-docs/source/class_maker.txt
.. literalinclude:: class_maker.txt

Moving/Renaming classes: move_class.py
--------------------------------------

This python script is located in in /buidconfig/. It will move a class
from one subproject to another and/or rename the class. Namespaces and
cmakelists are adjusted. For details, run:

``buildconfig/move_class.py --help``

Deleting a class: delete_class.py
---------------------------------

This python script is located in in /buildconfig/. It will delete a
class from one subproject. CMakeList.txt is adjusted. For details, run:

``buildconfig/delete_class.py --help``

Profiling
---------

Profiling could mean tracking start-up, the progress of an algorithm or performance. See :doc:`ProfilingOverview` for more details.

Leak checking etc
-----------------

Linux
~~~~~

`Memcheck <http://valgrind.org/docs/manual/mc-manual.html>`__

-  Keeps track of allocs/deallocs and reports anything missing at exit.
-  Slow but thorough
-  Useful options to run with
-  See :doc:`valgrind <ProfilingWithValgrind>` for details on how to install


``valgrind --tool=memcheck --leak-check=full --show-reachable=yes --num-callers=20 --track-fds=yes --track-origins=yes --freelist-vol=500000000 ``\ \ `` [args...]``

Thread checking
---------------

`Helgrind <http://valgrind.org/docs/manual/hg-manual.html>`__ or  `drd <http://valgrind.org/docs/manual/drd-manual.html>`__
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

-  Identifies race conditions & dead-locks
-  Slow but accurate
-  A pain to get working with OpenMP. GCC must be recompiled to use a different call to create OMP threads or helgrind/drd cannot "see" the thread calls. Use this `script <https://github.com/UCSCSlang/Adversarial-Helgrind/raw/master/drd/scripts/download-and-build-gcc>`__ to recompile the same version off gcc that is onyour system. The script will need editing to change the appropriate variables.


Include checks
--------------

The ``misc-include-cleaner`` check in ``.clang-tidy`` reports includes that are not used,
and names that are used without directly including the header that provides them.
Run it with ``pixi run tidy``, which can also apply the fixes with ``--fix``;
editors that use ``clangd`` show the same warnings while editing.
See :ref:`ClangTidy` for details.
The check honors ``// IWYU pragma: keep`` and ``// IWYU pragma: export`` comments for includes that should stay.

Network Related Tools
---------------------

Wireshark
~~~~~~~~~

Linux distros should have this in their repositories. For other platforms download it from https://www.wireshark.org.

Cross-platform tool for inspecting network packets. This is useful to troubleshoot many different types of
network-related problems.

Wonder Shaper
~~~~~~~~~~~~~

Linux only. Install it from your distro's repository.

Wonder Shaper allows the user to limit the bandwidth of one or more network adapters. This is useful for debugging
issues when a network interface is still active but very slow. More details can be found at http://xmodulo.com/limit-network-bandwidth-linux.html.

Clang-tidy
----------

Clang-tidy checks C++ code for style problems and likely bugs, and can fix some of them automatically.
``pixi run tidy`` runs the checks that editors show, and ``pixi run tidy-static`` runs checks for finding bugs.
See :ref:`ClangTidy` for how to set it up and run it.

.. _Coverity:

Coverity
--------

`Coverity Scan <https://scan.coverity.com/projects/mantidproject-mantid?tab=overview>`_ is a static analysis service that analyzes the whole of the C++ code.
The `Coverity workflow <https://github.com/mantidproject/mantid/blob/main/.github/workflows/coverity.yml>`_ builds ``main`` every other day and uploads the results.
The project overview page shows the current number of outstanding and fixed defects.
Viewing individual defects requires an account on Coverity Scan with access to the Mantid project.

``pixi run tidy-static`` finds some of the same kinds of defects before code is merged; see :ref:`ClangTidy` for how they compare.

CMake chart of target dependencies
----------------------------------

CMake can generate Graphviz DOT files
showing the link dependencies between executable and library targets.
These target-level graphs are useful
for understanding direct and transitive dependencies
without the source files
and individual object files shown in a file-level build graph.

Use the following options
to include only Mantid-owned executable and library targets.
Download :download:`CMakeGraphVizOptions.cmake <CMakeGraphVizOptions.cmake>`
and place it in the root of the CMake build directory.
CMake searches the build directory for this file
when generating the graphs.

.. literalinclude:: CMakeGraphVizOptions.cmake
   :language: cmake

From the root of the build directory,
generate the overall graph and a graph for each target
in a dedicated subdirectory:

.. code-block:: sh

   mkdir -p graphviz
   cmake --graphviz="$PWD/graphviz/mantid-targets.dot" .

The overall graph is written to ``graphviz/mantid-targets.dot``.
Each target graph appends the target name to that filename;
for example,
the dependencies needed to link ``APITest``
are written to ``graphviz/mantid-targets.dot.APITest``.
Render that graph as SVG
and automatically name the output after the input file with:

.. code-block:: sh

   dot -Tsvg -O graphviz/mantid-targets.dot.APITest

This writes ``graphviz/mantid-targets.dot.APITest.svg``.
The ``-O`` option also accepts multiple input files
and automatically names each output:

.. code-block:: sh

   dot -Tsvg -O graphviz/mantid-targets.dot.APITest graphviz/mantid-targets.dot.API

See the CMake documentation for
`generating Graphviz dependency graphs <https://cmake.org/cmake/help/latest/manual/cmake.1.html#cmdoption-cmake-graphviz>`_
and configuring the available
`Graphviz options <https://cmake.org/cmake/help/latest/module/CMakeGraphVizOptions.html>`_.
See the `dot documentation <https://graphviz.org/documentation/>`_
for more options on converting the diagrams to something more easily viewed.

Code knowledge graph: graphify
------------------------------

Graphify builds a queryable graph of the classes, functions and calls in the source tree.
See :ref:`Graphify` for how it is configured for Mantid and how to use it.
