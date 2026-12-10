.. _particles.modifiers.python_script:

Python script |kink-pro|
-------------------------

.. image:: /images/modifiers/python_script_panel.png
  :width: 35%
  :align: right

This type of :ref:`modifier <particles.modifiers>` lets you write your own user-defined modifier function in the Python language.
Your Python function will run as part of the data pipeline within the Kink Pro graphical user interface just like Kink's built-in modifiers and can
manipulate, analyze, or amend the simulation data in any way you need it. Writing user-defined modifier functions is useful whenever the toolset
of :ref:`built-in modifiers <particles.modifiers>` of Kink is insufficient for solving your specific problem at hand.

What is a Python script modifier?
"""""""""""""""""""""""""""""""""

.. highlight:: python

After you have inserted an instance of the Python script modifier into your pipeline, you have to define a Python function by entering
some code into the integrated code editor window of Kink Pro. For instance::

  def modify(frame, data):
      print("Number of particles:", data.particles.count)
      data.attributes['Time'] = 0.002 * frame

This function prints the current number of particles to the log window and additionally generates a new dynamic :ref:`attribute <usage.global_attributes>` named ``Time``.
The attribute's value is simply computed from the current trajectory frame number. Kink Pro takes care of executing your Python function at the right times, for example,
whenever you drag the animation time slider and the results of the :ref:`data pipeline <usage.modification_pipeline>` must be recomputed.

When invoked by the pipeline system, your modifier function receives the data to operate on as input argument ``data``. This is a :py:class:`~kink.data.DataCollection` produced by the
upstream pipeline, i.e., a particles dataset loaded from disk, which may already have undergone changes by other modifiers preceding your function in the pipeline.

Within the Python function, you can then implement your own data processing algorithms. Use Kink's comprehensive :ref:`Python API <scripting_manual>` to access different parts of the
dataset or dynamically add new data objects to it, which will then become visible in Kink's interactive viewports.

For a more detailed introduction, please read :ref:`writing_custom_modifiers` in the Kink Python documentation.

Usage
"""""

.. image:: /images/modifiers/python_script_code_editor.png
  :width: 50%
  :align: right

After you have inserted a new Python script modifier into the pipeline in Kink Pro, you can open an integrated code editor by clicking the
:guilabel:`Edit code...` button. The editor window lets you enter the source code for the user-defined modifier function,
which initially consists of some example code. Replace it with your own code to perform the computations or tasks that are needed to solve your
specific problem at hand.

Make sure you read the section :ref:`writing_custom_modifiers` to learn how to write user-defined modifier functions.
Once you are done writing the code of your user-defined modifier function, click the *Commit and run script* button (with the "play" icon)
in the code editor's toolbar. This will compile your source code by executing all top-level Python statements and then
triggers an update of the data pipeline. As part of the subsequent pipeline rerun, your ``modify()`` function will get invoked by the system
for the first time.

.. attention::

  The pipeline system is going to run your ``modify()`` function repeatedly,
  for example when stepping through a simulation trajectory to process each frame. That means you should always write your ``modify()`` function
  in :ref:`such a way that it doesn't have any side effects <writing_custom_modifiers.well_behaved>` on the global program state.
  The function should be "pure" and stateless in the sense that it only touches the data collection provided by the pipeline system and nothing else.
  The pipeline system may decide to cache the results of your modifier function, but it may also call your function
  repeatedly if necessary, for example, whenever the user changes the upstream pipeline in some way.

  In case you want to perform an action via Python script that changes the program state (including the structure of the pipeline itself), e.g.,
  importing another dataset into the scene, adding another modifier to the current pipeline, or performing some data export or image rendering operation,
  you can do that instead using the :menuselection:`File --> Run Python Script` menu function.

.. _particles.modifiers.python_script.save_as_template:

Turn a custom modifier function into a modifier template in Kink
"""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""

First, give your modifier a meaningful name to make it easier for you to identify the modifier
in the data pipeline. The :ref:`pipeline editor <usage.modification_pipeline.pipeline_listbox>` of
Kink lets you change the modifier's title from the generic name "Python script" to a more descriptive name
that better summarizes the specific purpose of your Python function. In order to rename the modifier in the
pipeline editor, make sure it is selected and then click the list item a second time to start editing its name.

Next, you can save the entire modifier, including the code of your ``modify()`` function, as a :ref:`modifier template <modifier_templates>`.
Modifier templates you've created appear as additional entries in the drop-down list of available modifiers, which allows you to easily
access your user-defined modifier function in future program sessions and insert it into other data pipelines.

.. _particles.modifiers.python_script.installing_extensions:

Installing Python-based extensions for Kink with `pip`
"""""""""""""""""""""""""""""""""""""""""""""""""""""""

This section describes how you can make a modifier function you wrote permanently and/or publicly available as a re-usable tool within Kink Pro.
It also explains how to install Python modifier functions in Kink Pro that have been authored and published by someone else and are
available online. Use this method if you would like to maintain the code of your modifier function outside of Kink Pro
and host it in a version-controlled Git repository, for example.

Extension scripts for Kink Pro should be packaged and installed with the ``pip`` utility program. The process is explained
in more detail in the :ref:`registering_custom_python_classes` section of the Kink Python scripting manual.
After the extension author has completed these steps, and the Python extension has been uploaded on
GitHub or the PyPI package repository, the extension can be installed in your environment using the command line interface.

To make an extension package available within Kink Pro, it must be installed in the :ref:`integrated Python interpreter of Kink Pro <kinks_interpreter>`
by running ``pip install`` via :program:`kinks` on the command line. Here we assume your extension package is hosted online in a Git repository
publicly accessible via *https* protocol::

  kinks -m pip install --user https://<repository_url>/<branch>/archive.zip

After installing the extension package, the custom Python modifier will be automatically discovered by Kink Pro and added to the
modifiers dropdown menu once you restart the program.

If you are working in a Conda environment or are using an external Python interpreter,
you can run the ``pip install`` command directly to install the extension package in that interpreter::

  pip install --user https://<repository_url>/<branch>/archive.zip

Note that, in your Python program using the Kink Python module, you need to import the modifier class or modifier function directly from the installed
extension module in order to insert it into a :py:class:`~kink.pipeline.Pipeline`. The extension class will not appear as part of the :py:mod:`kink.modifiers`
module, which only contains Kink's standard modifier classes.

Making modifier functions locally available (deprecated)
""""""""""""""""""""""""""""""""""""""""""""""""""""""""

Another option is to simply save the Python code containing your ``modify()`` function as a :file:`.py` source file in one of the following paths on your computer.
Kink Pro automatically scans these directories at program startup and displays all :file:`*.py` scripts it finds in the list of available modifiers:

=========== =============================================
Platform    Storage location for user-defined modifier scripts
=========== =============================================
Linux       :file:`~/.config/Kink/scripts/modifiers/`
Windows     :file:`~/AppData/Local/Kink/scripts/modifiers/`
macOS       :file:`~/Library/Preferences/Kink/scripts/modifiers/`
=========== =============================================

These directories are not automatically created by Kink. You have to create them by hand in case they don't exist yet.
On Linux, note that the standard configuration path :file:`~/.config/` may be overridden by the environment variable ``XDG_CONFIG_HOME`` on your system.
On Windows, the :file:`~/AppData/` directory is hidden by default. To access it, you may have to enable the option *Show hidden files, folders, and drives* in
the Windows Explorer settings.

Code examples
"""""""""""""

The Kink Python manual contains several :ref:`examples <modifier_script_examples>` that demonstrate how to write modifiers in Python:

  * :ref:`example_msd_calculation`
  * :ref:`example_order_parameter_calculation`
  * :ref:`example_visualize_local_lattice_orientation`
  * :ref:`example_select_overlapping_particles`
  * :ref:`example_shrink_wrap_box`

.. seealso::

  :py:class:`kink.modifiers.PythonModifier` (Python API)

.. _python_settings_dialog:

Python Extension Options
""""""""""""""""""""""""

.. image:: /images/python_settings_dialog/python_settings_dialog.png
  :width: 45%
  :align: right

This dialog window lets you inspect and configure several aspects of a Python-based extension that you are working with in Kink Pro, for
example, :ref:`Python modifiers <particles.modifiers.python_script>`, :ref:`Python viewport layers <viewport_layers.python_script>`, :ref:`Python pipeline sources <data_source.python_script>`,
or :ref:`Python-based file readers <writing_custom_file_readers>`.

The panel :guilabel:`Python extension` displays information about the Python code object for the current extension and whether
it is defined in embedded source code or in an installed extension module.

.. note::

  Kink Pro distinguishes between *embedded* extensions and *imported* extensions.

  Embedded extensions are written by you during a program session and may be lost when you close Kink Pro -- unless you save them as part of a :ref:`session state file <usage.saving_loading_scene>` or
  a modifier template as :ref:`described above <particles.modifiers.python_script.save_as_template>`. They are typically simple, ad-hoc Python functions.

  Imported extensions, on the other hand, may be more complex and live in :file:`.py` code files in Python modules -- installed in the Python interpreter that is being used by Kink Pro.
  Such extensions always remain available, even across program sessions. Kink Pro already includes several such extensions, e.g., :ref:`its Python-based modifiers <particles.modifiers.pythonbased>`,
  which are part of the Kink Python module. Additionally, you can install :ref:`user extension modules <particles.modifiers.python_script.installing_extensions>` that were
  developed by you or others, and which seamlessly integrate into the Kink Pro GUI.

  See also :ref:`registering_custom_python_classes` and the `Kink Extensions Directory <https://www.ovito.org/extensions/>`__.

:guilabel:`Working directory` specifies the file system location on your computer that should be used as the current working directory while executing
the Python script. This setting is optional and only plays a role if your script performs I/O operations using relative file paths, which will be resolved with respect to
the current working directory.

.. seealso:: :ref:`application_settings.python`