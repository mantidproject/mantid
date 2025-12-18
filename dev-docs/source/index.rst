.. _contents:

=======================
Developer Documentation
=======================

These pages contain the developer documentation for mantid. They are aimed at those who are modifying the
source code of the project. For user documentation please see :ref:`here <mantid:contents>`.

======
Guides
======

.. toctree::
   :hidden:

   DeveloperAccounts
   GettingStarted/GettingStarted
   Glossary
   Packaging
   Architecture
   InstrumentGeometry
   BuildingWithCMake
   LocalMantidBuildWithPixi
   CMakeBestPractices
   Standards/index
   Testing/index
   DoxygenSetup
   NewStarterC++
   NewStarterPython
   PythonAlgorithmsInExternalProjects
   PythonTypeStubs

:doc:`DeveloperAccounts`
   Details of the accounts required for developers.

:doc:`Getting Started <GettingStarted/GettingStarted>`
   Describes the process of obtaining and building the mantid code base.

:doc:`Packaging`
   Describes the process building the user packages.

:doc:`Architecture`
   Describes the architecture of the mantid libraries and applications.

:doc:`InstrumentGeometry`
   How instrument geometry is built and stored, including the Instrument 2.0 layers.

:doc:`LocalMantidBuildWithPixi`
   How to set up a pixi environment to use a local Mantid build instead of conda packages in other projects.

:doc:`Standards <Standards/index>`
   Details of coding and documentation standards for the project. Includes specifics regarding algorithms.

:doc:`Manual Testing <Testing/index>`
   Details of manual and acceptance/smoke testing.

:doc:`DoxygenSetup`
   Configure a doxygen build locally.

:doc:`NewStarterC++`
   Exercises for learning C++.

:doc:`NewStarterPython`
   Exercises for learning Python.

:doc:`PythonTypeStubs`
   Generate, review, and validate Mantid's Python type stubs.

===================
Development Process
===================

.. toctree::
   :hidden:

   DevelopmentAndReleaseCycle
   Communication
   IssueTracking
   UserSupport
   GitConfig
   GitWorkflow
   AutomatedBuildProcess
   JenkinsConfiguration
   ReleaseChecklist
   PatchReleaseChecklist
   TSC
   DesignDocumentGuides
   CodeCoverage

:doc:`DevelopmentAndReleaseCycle`
   An overview of the development cycle.

:doc:`Communication`
   Details various methods of communication used within the team.

:doc:`IssueTracking`
   Describes how issues are tracked over the project.

:doc:`UserSupport`
   Procedures for User Problems to be tested and passed to the Development Team.

:doc:`GitWorkflow`
   Details the workflow used development with git and GitHub.

:doc:`AutomatedBuildProcess`
   Details the interaction of pull requests with the Jenkins CI builds.

:doc:`JenkinsConfiguration`
   Describes the setup of Jenkins system and how to add a new node.

:doc:`ReleaseChecklist`
   How to perform a full release of Mantid.

:doc:`PatchReleaseChecklist`
   How to perform a patch release of Mantid.

:doc:`TSC`
   Overview of the role of the Technical Working Group.

:doc:`DesignDocumentGuides`
   When and how to write a good design document.


=====
Tools
=====

.. toctree::
   :hidden:

   ToolsOverview
   ProfilingOverview
   Timers
   ProfilingWithPerf
   ProfilingWithJemalloc
   ProfilingWithValgrind
   FlowchartCreation
   VisualStudioBuildImpact
   PyCharm
   CLion
   VSCode
   Eclipse
   WindowsSubsystemForLinux
   ObtainingABenchmarkForMantidFitting
   CondaPackageManager

:doc:`ToolsOverview`
   Describes ``class_maker``, ``valgrind`` and related tools.

:doc:`ProfilingOverview`
   There are a few different ways to profile Mantid code.

:doc:`Timers`
   Describes different ways of timing Mantid C++ code.

:doc:`FlowchartCreation`
   Describes how to create a flow chart with dot.

:doc:`VisualStudioBuildImpact`
   Provides a script to reduce the impact of Visual Studio on machine performance.

:doc:`PyCharm`
   Describes how to set up the PyCharm interpreter, and debug python code (Windows/Linux only).

:doc:`CLion`
   Describes how to set up CLion to build and debug using a Ninja generator (Windows/Linux only).

:doc:`VSCode`
   Guide to using VSCode for C++ with Mantid.

:doc:`Eclipse`
   Guide to setting up Eclipse on Ubuntu

:doc:`WindowsSubsystemForLinux`
   Guide for setting up Ubuntu 18.04 and Centos7 as subsystems on Windows (WSL2).

:doc:`ObtainingABenchmarkForMantidFitting`
   Guide for setting up an environment to perform a benchmark of Mantid fitting minimizers.

:doc:`CondaPackageManager`
   Guide on how to use the conda package manager in Mantid, including tips and a ``pip`` policy.

=======
Testing
=======

.. toctree::
   :hidden:

   RunningTheUnitTests
   DebuggingUnitTests
   UnitTestGoodPractice
   ReviewingAPullRequest
   Gatekeeping
   WritingPerformanceTests
   SystemTests
   AutomatedUITests
   DataFilesForTesting
   TestingUtilities
   RunningSanitizers
   UnittestMonitor

:doc:`RunningTheUnitTests`
   Details on how to run the suite of unit tests.

:doc:`DebuggingUnitTests`
   Details on how to debug the suite of unit tests.

:doc:`UnitTestGoodPractice`
   Guidance on writing good unit tests.

:doc:`ReviewingAPullRequest`
   What to do when reviewing an individual contribution to mantid.

:doc:`Gatekeeping`
   Things to consider when merging a pull request to the main production branch.

:doc:`WritingPerformanceTests`
   A walk through of how to write a performance test.

:doc:`SystemTests`
   Guidance on working with the system tests.

:doc:`AutomatedUITests`
   Guidance on working with the automated UI tests, which drive a real Qt interface.

:doc:`DataFilesForTesting`
   How to work with test data files in the mantid repository.

:doc:`TestingUtilities`
   Helper utilities used for testing.

:doc:`RunningSanitizers`
   How to run the various sanitizers locally.

:doc:`UnittestMonitor`
   Monitor failing and flakey unittests from the Jenkins nightly pipelines.

===============
GUI Development
===============

.. toctree::
   :hidden:

   MVPDesign
   MVPTutorial/index
   QtDesignerForPython
   CustomAlgorithmDialogs
   GuiTutorialFramework
   BalsamiqWireframes
   MantidUsedIconsTable
   ISISReflectometryInterface
   ISISReflectometryPlottingTab

:doc:`MVPDesign`
   Gives some guidelines to consider when developing a new graphical user interface.

:doc:`MVP Tutorial <MVPTutorial/index>`
   A hands-on tutorial on how to implement a user GUI using the Model-View-Presenter (MVP) pattern.

:doc:`QtDesignerForPython`
   Describes how to use the Qt designer to produce GUI views.

:doc:`CustomAlgorithmDialogs`
   How to replace the automatically generated dialog for an algorithm with a custom one.

:doc:`GuiTutorialFramework`
   How to add a guided, automated tutorial that walks a user through a Qt interface.

:doc:`BalsamiqWireframes`
   An introduction to mockups with Balsamiq Wireframes.

:doc:`MantidUsedIconsTable`
   The currently used Icons in Mantid and what they are used for.

:doc:`ISISReflectometryInterface`
   An example of a complex C++ interface that uses MVP.

:doc:`ISISReflectometryPlottingTab`
   Describes the architecture and execution flow of the ISIS Reflectometry Plotting tab.

=========
Workbench
=========

The workbench is the new PyQt-based GUI that will be the primary interface for
interacting with the mantid framework. The plotting is provided by
`matplotlib <https://matplotlib.org/>`_. It has replaced MantidPlot.

.. toctree::
   :hidden:

   Workbench/index

:doc:`Workbench Documentation <Workbench/index>`
   The Index of the workbench specific files.

===================
Component Overviews
===================

.. toctree::
   :maxdepth: 1

   BatchWidget/index
   EnumeratedString
   EnumeratedStringProperty
   EventWorkspaceDev
   HandlingXML
   IndexProperty
   IndirectDataAnalysisAddingFitType
   IndirectDataAnalysisFileStructure
   InelasticDataProcessorFileStructure
   InstrumentViewer
   LegacyInstrumentViewer
   ISISReflectometryInterface
   ISISSANSReductionBackend
   LoadAlgorithmHook
   LiveListenerMigration
   Logging
   MatplotlibInCpp
   MultiThreadingInMantid
   MaskWorkspace
   PythonVSCppAlgorithms
   SampleLogsDev
   ScriptRepository
   SNSLiveEventDataListenerRefactoring
   TaskBasedAlgorithms
   Widgets/Plotting
   WritingAnAlgorithm
   DynamicProperties
   WritingCustomConvertToMDTransformation
   ISISEnergyTransferTab
