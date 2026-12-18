.. algorithm::

.. summary::

.. relatedalgorithms::

.. properties::

Description
-----------

This algorithm calculates the attenuation factors in the Paalman Pings formalism using a Monte Carlo simulation.

Three simple shapes are supported: *FlatPlate*, *Cylinder*, and *Annulus*. Each shape is defined by the corresponding set of geometric parameters.

If the *Preset* shape option is chosen, the algorithm will use the sample and container shapes defined in the workspace.

Inelastic, quasielastic and elastic measurements are supported, both for direct and indirect geometry instruments.

*Height* is a common property for the sample and container regardless the shape.

Below are the required properties for each specific shape:

FlatPlate
#########

- *SampleThickness*
- *SampleWidth*
- *SampleCenter*
- *SampleAngle*
- *ContainerFrontThickness*
- *ContainerBackThickness*

Cylinder
########

- *SampleRadius*
- *ContainerRadius* stands for the outer radius of the annular container, inner radius of which is the same as the radius of the sample.

Annulus
#######

- *ContainerInnerRadius*
- *SampleInnerRadius*
- *SampleOuterRadius*
- *ContainerOuterRadius*

The sample and container shapes and materials are set by :ref:`SetSample <algm-SetSample>`.

The actual calculations are performed using :ref:`MonteCarloAbsorption <algm-MonteCarloAbsorption>` for each individual correction term.

The corrections should be applied by the :ref:`ApplyPaalmanPingsCorrection <algm-ApplyPaalmanPingsCorrection>`, where you can find further documentation on the signification of the correction terms and the method.

.. note::

  When container is specified, it is assumed to be tightly wrapping the sample of corresponding shape; that is, there is no gap between the sample and the container.

.. note::

  All the shape arguments are supposed to be in centimeters.

.. _sample-environment-corrections-PaalmanPingsMonteCarloAbsorption-ref:

Sample environment corrections
##############################

A sample environment, such as a cryostat or a pressure cell, can have components other than the container, for example
heat shields or anvils. By default these are treated as part of the container, so the container factors describe the
container and the rest of the environment together. That is right when the empty container is measured inside the
environment, and that measurement is subtracted.

The other components can instead be corrected for separately, using a measurement of the empty sample environment as
well. Set *CalculateEnvironmentCorrections* to calculate the extra factors this needs. It requires the *Preset* shape,
and a sample environment with at least one component other than the container, for example one set by
:ref:`SetSample <algm-SetSample>` from an environment definition.

Writing :math:`A_{i,jk}` for the attenuation of neutrons scattered in :math:`i` by :math:`j` and :math:`k`, where
:math:`s` is the sample, :math:`c` the container and :math:`e` the other components of the environment, the output
group contains:

.. list-table::
   :header-rows: 1

   * - Workspace suffix
     - Factor
     - Scattering in
     - Attenuated by
   * - ``ass``
     - :math:`A_{s,s}`
     - sample
     - sample
   * - ``assc``
     - :math:`A_{s,sce}`
     - sample
     - sample, container and environment
   * - ``acsc``
     - :math:`A_{ce,sce}`
     - container and environment
     - sample, container and environment
   * - ``acc``
     - :math:`A_{ce,ce}`
     - container and environment
     - container and environment
   * - ``acsce``
     - :math:`A_{c,sce}`
     - container
     - sample, container and environment
   * - ``aesce``
     - :math:`A_{e,sce}`
     - environment
     - sample, container and environment
   * - ``acce``
     - :math:`A_{c,ce}`
     - container
     - container and environment
   * - ``aece``
     - :math:`A_{e,ce}`
     - environment
     - container and environment
   * - ``aee``
     - :math:`A_{e,e}`
     - environment
     - environment

The last five are only calculated with *CalculateEnvironmentCorrections*. The others are the same whether or not it is
set, and are the factors :ref:`ApplyPaalmanPingsCorrection <algm-ApplyPaalmanPingsCorrection>` uses.

With :math:`I_{SCE}` the measurement of the sample in the container and environment, :math:`I_{CE}` of the empty
container in the environment and :math:`I_E` of the empty environment, the scattering from the environment
:math:`I_e`, the container :math:`I_c` and the sample :math:`I_s` are

.. math::

   I_e = \frac{I_E}{A_{e,e}}

   I_c = \frac{I_{CE} - I_e A_{e,ce}}{A_{c,ce}}

   I_s = \frac{I_{SCE} - I_c A_{c,sce} - I_e A_{e,sce}}{A_{s,sce}}

.. note::

  When the environment has several components other than the container, the scattering points are shared between
  them in proportion to the volume of each that is illuminated by the beam, not weighted by their scattering cross
  sections. See :ref:`MonteCarloAbsorption <algm-MonteCarloAbsorption>`.


Usage
-----

**Example - FlatPlate**

.. testcode:: FlatPlate

    sample_ws = CreateSampleWorkspace(Function="Quasielastic",
                                      XUnit="Wavelength",
                                      XMin=-0.5,
                                      XMax=0.5,
                                      BinWidth=0.01)
    # Efixed is generally defined as part of the IDF for real data.
    # Fake it here
    inst_name = sample_ws.getInstrumentName()
    SetInstrumentParameter(sample_ws, ComponentName=inst_name,
        ParameterName='Efixed', ParameterType='Number', Value='4.1')

    corrections = PaalmanPingsMonteCarloAbsorption(
            InputWorkspace=sample_ws,
            Shape='FlatPlate',
            BeamHeight=2.0,
            BeamWidth=2.0,
            Height=2.0,
            SampleWidth=2.0,
            SampleThickness=0.1,
            SampleChemicalFormula='H2-O',
            SampleDensity=1.0,
            ContainerFrontThickness=0.02,
            ContainerBackThickness=0.02,
            ContainerChemicalFormula='V',
            ContainerDensity=6.0,
            CorrectionsWorkspace='flat_plate_corr'
        )

    ass_ws = corrections[0]
    assc_ws = corrections[1]
    acsc_ws = corrections[2]
    acc_ws = corrections[3]

    print("Y-Unit Label of " + str(ass_ws.getName()) + ": " + str(ass_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(assc_ws.getName()) + ": " + str(assc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acsc_ws.getName()) + ": " + str(acsc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acc_ws.getName()) + ": " + str(acc_ws.YUnitLabel()))

.. testcleanup:: FlatPlate

    mtd.clear()

.. testoutput:: FlatPlate

    Y-Unit Label of flat_plate_corr_ass: Attenuation factor
    Y-Unit Label of flat_plate_corr_assc: Attenuation factor
    Y-Unit Label of flat_plate_corr_acsc: Attenuation factor
    Y-Unit Label of flat_plate_corr_acc: Attenuation factor

**Example - Cylinder**

.. testcode:: Cylinder

    sample_ws = CreateSampleWorkspace(Function="Quasielastic",
                                      XUnit="Wavelength",
                                      XMin=-0.5,
                                      XMax=0.5,
                                      BinWidth=0.01)
    # Efixed is generally defined as part of the IDF for real data.
    # Fake it here
    inst_name = sample_ws.getInstrumentName()
    SetInstrumentParameter(sample_ws, ComponentName=inst_name,
        ParameterName='Efixed', ParameterType='Number', Value='4.1')

    corrections = PaalmanPingsMonteCarloAbsorption(
            InputWorkspace=sample_ws,
            Shape='Cylinder',
            BeamHeight=2.0,
            BeamWidth=2.0,
            Height=2.0,
            SampleRadius=0.2,
            SampleChemicalFormula='H2-O',
            SampleDensity=1.0,
            ContainerRadius=0.22,
            ContainerChemicalFormula='V',
            ContainerDensity=6.0,
            CorrectionsWorkspace='cylinder_corr'
        )

    ass_ws = corrections[0]
    assc_ws = corrections[1]
    acsc_ws = corrections[2]
    acc_ws = corrections[3]

    print("Y-Unit Label of " + str(ass_ws.getName()) + ": " + str(ass_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(assc_ws.getName()) + ": " + str(assc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acsc_ws.getName()) + ": " + str(acsc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acc_ws.getName()) + ": " + str(acc_ws.YUnitLabel()))

.. testcleanup:: Cylinder

    mtd.clear()

.. testoutput:: Cylinder

    Y-Unit Label of cylinder_corr_ass: Attenuation factor
    Y-Unit Label of cylinder_corr_assc: Attenuation factor
    Y-Unit Label of cylinder_corr_acsc: Attenuation factor
    Y-Unit Label of cylinder_corr_acc: Attenuation factor

**Example - Annulus**

.. testcode:: Annulus

    sample_ws = CreateSampleWorkspace(Function="Quasielastic",
                                      XUnit="Wavelength",
                                      XMin=-0.5,
                                      XMax=0.5,
                                      BinWidth=0.01)
    # Efixed is generally defined as part of the IDF for real data.
    # Fake it here
    inst_name = sample_ws.getInstrumentName()
    SetInstrumentParameter(sample_ws, ComponentName=inst_name,
        ParameterName='Efixed', ParameterType='Number', Value='4.1')

    corrections = PaalmanPingsMonteCarloAbsorption(
            InputWorkspace=sample_ws,
            Shape='Annulus',
            BeamHeight=2.0,
            BeamWidth=2.0,
            Height=2.0,
            SampleInnerRadius=0.2,
            SampleOuterRadius=0.4,
            SampleChemicalFormula='H2-O',
            SampleDensity=1.0,
            ContainerInnerRadius=0.19,
            ContainerOuterRadius=0.41,
            ContainerChemicalFormula='V',
            ContainerDensity=6.0,
            CorrectionsWorkspace='annulus_corr'
        )

    ass_ws = corrections[0]
    assc_ws = corrections[1]
    acsc_ws = corrections[2]
    acc_ws = corrections[3]

    print("Y-Unit Label of " + str(ass_ws.getName()) + ": " + str(ass_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(assc_ws.getName()) + ": " + str(assc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acsc_ws.getName()) + ": " + str(acsc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acc_ws.getName()) + ": " + str(acc_ws.YUnitLabel()))

.. testcleanup:: Annulus

    mtd.clear()

.. testoutput:: Annulus

    Y-Unit Label of annulus_corr_ass: Attenuation factor
    Y-Unit Label of annulus_corr_assc: Attenuation factor
    Y-Unit Label of annulus_corr_acsc: Attenuation factor
    Y-Unit Label of annulus_corr_acc: Attenuation factor

**Example - Preset Shape**

.. testcode:: Preset

    sample_ws = CreateSampleWorkspace(Function="Quasielastic",
                                      XUnit="Wavelength",
                                      XMin=-0.5,
                                      XMax=0.5,
                                      BinWidth=0.01)
    # Efixed is generally defined as part of the IDF for real data.
    # Fake it here
    inst_name = sample_ws.getInstrumentName()
    SetInstrumentParameter(sample_ws, ComponentName=inst_name,
        ParameterName='Efixed', ParameterType='Number', Value='4.1')

    # define example geometries for the Sample and Container
    SetSample(sample_ws, Geometry={'Shape': 'Cylinder', 'Height': 4.0, 'Radius': 2.0, 'Center': [0.,0.,0.]},
                Material={'ChemicalFormula': 'Ni', 'MassDensity': 7.0},
                ContainerGeometry={'Shape': 'HollowCylinder', 'Height': 4.0, 'InnerRadius': 2.0,
                'OuterRadius': 3.5},
                ContainerMaterial={'ChemicalFormula': 'V'})

    corrections = PaalmanPingsMonteCarloAbsorption(
            InputWorkspace=sample_ws,
            Shape='Preset',
            BeamHeight=2.0,
            BeamWidth=2.0,
            CorrectionsWorkspace='annulus_corr'
        )

    # alternatively, run the corrections with the sample material overridden but preset shape used
    corrections = PaalmanPingsMonteCarloAbsorption(
            InputWorkspace=sample_ws,
            Shape='Preset',
            BeamHeight=2.0,
            BeamWidth=2.0,
            SampleChemicalFormula='H2-O',
            SampleDensity=1.0,
            CorrectionsWorkspace='annulus_corr'
        )

    ass_ws = corrections[0]
    assc_ws = corrections[1]
    acsc_ws = corrections[2]
    acc_ws = corrections[3]

    print("Y-Unit Label of " + str(ass_ws.getName()) + ": " + str(ass_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(assc_ws.getName()) + ": " + str(assc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acsc_ws.getName()) + ": " + str(acsc_ws.YUnitLabel()))
    print("Y-Unit Label of " + str(acc_ws.getName()) + ": " + str(acc_ws.YUnitLabel()))

.. testcleanup:: Preset

    mtd.clear()

.. testoutput:: Preset

    Y-Unit Label of annulus_corr_ass: Attenuation factor
    Y-Unit Label of annulus_corr_assc: Attenuation factor
    Y-Unit Label of annulus_corr_acsc: Attenuation factor
    Y-Unit Label of annulus_corr_acc: Attenuation factor

**Example - Sample Environment Corrections**

.. testcode:: Environment

    from mantid.geometry import Container, SampleEnvironment

    def create_shape(geometry, material):
        # SetSample makes the shape on a scratch workspace
        scratch_ws = CreateSampleWorkspace(NumBanks=1, BankPixelWidth=1)
        SetSample(scratch_ws, Geometry=geometry, Material=material)
        shape = scratch_ws.sample().getShape()
        DeleteWorkspace(scratch_ws)
        return shape

    sample_ws = CreateSampleWorkspace(XUnit="Wavelength", XMin=0.5, XMax=3.0, BinWidth=0.5,
                                      NumBanks=1, BankPixelWidth=2)
    SetSample(sample_ws, Geometry={'Shape': 'Cylinder', 'Height': 4.0, 'Radius': 1.0},
              Material={'ChemicalFormula': 'Ni'})

    # a vanadium can inside an aluminium heat shield
    can = create_shape({'Shape': 'HollowCylinder', 'Height': 4.0, 'InnerRadius': 1.0, 'OuterRadius': 1.2},
                       {'ChemicalFormula': 'V'})
    heat_shield = create_shape({'Shape': 'HollowCylinder', 'Height': 6.0, 'InnerRadius': 2.0, 'OuterRadius': 2.2},
                               {'ChemicalFormula': 'Al'})
    environment = SampleEnvironment('can_and_heat_shield', Container(can))
    environment.add(heat_shield)
    sample_ws.sample().setEnvironment(environment)

    corrections = PaalmanPingsMonteCarloAbsorption(
            InputWorkspace=sample_ws,
            Shape='Preset',
            BeamHeight=3.0,
            BeamWidth=3.0,
            EventsPerPoint=200,
            CalculateEnvironmentCorrections=True,
            CorrectionsWorkspace='environment_corr'
        )

    print(", ".join(corrections.getNames()))

.. testcleanup:: Environment

    mtd.clear()

.. testoutput:: Environment

    environment_corr_ass, environment_corr_assc, environment_corr_acsc, environment_corr_acc, environment_corr_acsce, environment_corr_aesce, environment_corr_acce, environment_corr_aece, environment_corr_aee

References
----------

#. H. H. Paalman, and C. J. Pings. *Numerical Evaluation of X‐Ray
   Absorption Factors for Cylindrical Samples and Annular Sample Cells*,
   Journal of Applied Physics **33.8** (1962) 2635–2639
   `doi: 10.1063/1.1729034 <https://doi.org/10.1063/1.1729034>`_

.. categories::

.. sourcelink::
