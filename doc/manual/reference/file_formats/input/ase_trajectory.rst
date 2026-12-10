.. _file_formats.input.ase_trajectory:

ASE trajectory reader |kink-pro|
---------------------------------

.. attention::

  This file format reader is written in Python and therefore is only available in :ref:`Kink Pro <credits.kink_pro>`
  and the :ref:`Kink Python module <scripting_manual>`.

.. important::

  The file reader requires the `ASE module <https://wiki.fysik.dtu.dk/ase/install.html>`__ to work. Without this Python module, trajectory files will not be recognized
  by Kink Pro or the :py:func:`~kink.io.import_file` function. Thus, first make sure that ASE is installed in your Python interpreter or in the embedded interpreter
  of Kink Pro. See :ref:`kinks_install_modules`.

Loads particles coordinates from `trajectory files of the Atomic Simulation Environment (ASE) <https://wiki.fysik.dtu.dk/ase/ase/io/trajectory.html>`__.

Internally, the file reader is based on the :py:func:`kink.io.ase.ase_to_kink` function, which converts ASE atoms objects
to Kink's :ref:`particle <scene_objects.particles>` datasets.

.. seealso:: :ref:`file_formats.input.ase_database`, :ref:`file_formats.output.ase_trajectory`
