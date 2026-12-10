.. _file_formats.output.ase_trajectory:

ASE trajectory writer |kink-pro|
---------------------------------

.. attention::

  This file format writer requires Python and therefore is only available in :ref:`Kink Pro <credits.kink_pro>`
  and the :ref:`Kink Python module <scripting_manual>`.

.. important::

  The file writer requires the `ASE module <https://wiki.fysik.dtu.dk/ase/install.html>`__ to work.
  Please first make sure that ASE is installed in your Python interpreter or in the embedded interpreter
  of Kink Pro. See :ref:`kinks_install_modules`.

Saves the particles and their trajectories to a `trajectory file of the Atomic Simulation Environment (ASE) <https://wiki.fysik.dtu.dk/ase/ase/io/trajectory.html>`__.

Internally, the file writer is based on the :py:func:`kink.io.ase.kink_to_ase` function, which converts Kink's :ref:`particles <scene_objects.particles>`
to ASE atoms objects.

.. seealso:: :ref:`file_formats.input.ase_trajectory`
