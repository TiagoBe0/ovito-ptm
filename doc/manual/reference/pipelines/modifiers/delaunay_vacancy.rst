.. _particles.modifiers.delaunay_vacancy:

Vacancy analysis (Delaunay)
---------------------------

This modifier finds vacancies in BCC and FCC crystals from a single frame.
Choose the crystal structure and enter the equilibrium lattice constant.
A value of 0 estimates the constant for each frame using local PTM fits, with a nearest-neighbor fallback.
For a strain series, supply the known unstrained lattice constant to keep the same length scale throughout.

Choosing the detector
"""""""""""""""""""""

By default, the classic detector locates large empty circumspheres in a Delaunay tessellation.
:guilabel:`Separate vacancy clusters (local lattice fit)` fits a lattice around each group of voids
and reports its empty sites. Turning this off reports merged void centers, which may represent several vacancies.

:guilabel:`Use Site Balance Analysis (SBA)` switches to crystal numbering. SBA was previously called ML-VAC v4,
and saved identifiers such as attribute names keep the old name. It requires a fully periodic, axis-aligned
3D box with positive lengths in angstroms. The procedure measures the mean strain from
the {200} reflections along the box axes. It assumes a single crystal with identifiable peaks.
The detector follows reciprocal neighbor bonds around the box to determine the number of lattice sites.
It assigns atoms to sites and maps the empty sites back to the input coordinates.
The site balance equals the number of vacancies minus the number of atoms without a site.

:guilabel:`Verify SBA sites with Delaunay` is enabled initially. It runs the ML-VAC Delaunay
detector on the same rescaled frame. This separate check uses the ML-VAC lengths in angstroms.
Agreement requires equal counts and a one-to-one match of all positions at periodic distances
strictly below 1.2 Å in the input frame. A discrepancy produces a warning. The displayed sites,
clusters and vacancy count always come from SBA. Disable verification to avoid its additional cost.
The mesh and empty-sphere markers are optional visualizations of Kink's classic geometry in the input frame.

Exploring a vacancy with Site Balance Analysis
""""""""""""""""""""""""""""""""""""""""""""""

Enable :guilabel:`Use Site Balance Analysis (SBA)` and leave :guilabel:`Replace atoms with detected sites` on
to see the neighborhood without the surrounding crystal obscuring it. The three layers under
:guilabel:`SBA neighborhood` can be combined or toggled separately.

#. :guilabel:`Reciprocal bonds` shows a blue line where two atoms recognize each other as neighbors.
   The cyan subset belongs to the spanning tree used to number the connected crystal.
#. :guilabel:`Missing neighbors` draws orange lines from sufficiently coordinated atoms
   toward expected neighbors that lack a reciprocal bond. These are individual predictions
   before grouping and filtering. For an isolated vacancy in an ideal crystal, 14 lines in BCC
   or 12 in FCC can all point to the same empty site.
#. :guilabel:`Atom–site assignments` shows the fitted sites assigned during local matching in violet.
   The lines show displacements at true scale. A fitted site can coincide with its atom.
   Only atoms participating in local matching have these markers.

Blue spheres represent atoms, pink spheres mark atoms left without a site, and green highlights
the focused vacancy. Other vacancies retain their cluster colors. The neighborhood includes atoms
within 1.5 lattice constants of the focus in the strain-corrected crystal. All markers return
to the input coordinates and links respect periodic boundaries. The display can therefore split
across opposite faces of the box.

:guilabel:`Vacancy number` starts at 1 in each frame. It refers to the order of the detected sites
and does not track a defect through time. If the number exceeds the count, the last vacancy is shown.
Without vacancies, the neighborhood is centered on the first extra atom or, if none exists, the cell center.
The status panel reports the actual focus and counts for the visible layers.

Output
""""""

:guilabel:`Replace atoms with detected sites` assigns a cluster ID and color to each detected site.
Turn it off to keep the atoms and report coordination and nearby sites within 2.1 lattice constants.
This option also computes the classic void geometry for the per-atom void properties.
In SBA, clustering uses the rescaled positions and periodic box. This keeps the second-neighbor
cutoff consistent under uniform strain. Displayed sites and distances to nearby atoms stay in the
input coordinates.

The :guilabel:`Cluster sizes` bar chart shows how many clusters contain 1, 2, 3, ... vacancies.
:guilabel:`Export chart` saves it as a PNG or PDF image, or its values as a text table. The same data
is available in the data inspector. The common vacancy count is
``DelaunayVacancy.vacancy_count``.

The following attributes have the prefix ``DelaunayVacancy.v4.``.

* ``sites``, ``extra``, ``balance`` and ``certain`` describe the lattice and its balance.
  A certain balance can still have ambiguous vacancy–interstitial pairs.
* ``scale_x``, ``scale_y`` and ``scale_z`` give the factors applied to positions relative to the cell origin.
  To locate a diagnostic in the input frame, divide each coordinate by the corresponding factor and add the cell origin.
* ``dropped``, ``recombined``, ``warning_count`` and ``warnings`` report the detector's diagnostics.
  Coordinates within the diagnostic text refer to the rescaled box relative to its origin.
  The site property ``ML-VAC Contested`` flags ambiguous positions.
* ``check_requested`` records whether verification was selected. A completed check adds
  ``delaunay_count``, ``matched`` and ``verified``. A failed check reports ``check_error``.
* With a neighborhood layer enabled, ``focus`` is the displayed vacancy number (0 without vacancies).
  ``local_bonds``, ``predictions`` and ``assignments`` count the corresponding visualized elements.
  A disabled layer contributes zero.

The separate ``mlvac-v4-neighborhood`` particle object keeps diagnostic markers out of vacancy counts,
cluster statistics and the primary particle output. Its ``ML-VAC Role`` values identify atoms (0),
predictions (1), fitted sites (2), extra atoms (3) and the focused vacancy when keeping input atoms (4).
For an atom, ``Reciprocal Neighbors`` includes neighbors outside the display radius and ``Lattice Site``
is the initial site number before local matching (0 if unnumbered). Bond property ``ML-VAC Link``
distinguishes ordinary reciprocal bonds (0), predictions (1), assignments (2) and tree bonds (3).

Runtime
"""""""

The classic detector, Site Balance Analysis, the local visualization and the optional verification
all run in the C++ particle plugin. They require no interpreter or external scientific packages.
The verification uses Kink's Geogram triangulation and the ML-VAC local fit in the rescaled box.
