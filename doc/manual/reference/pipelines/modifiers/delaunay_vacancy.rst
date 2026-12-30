.. _particles.modifiers.delaunay_vacancy:

Vacancy analysis (Delaunay)
---------------------------

This modifier finds vacancies in BCC and FCC crystals from a single frame.
Choose the crystal structure and enter the equilibrium lattice constant.
A value of 0 estimates the constant for each frame using local PTM fits, with a nearest-neighbor fallback.
For a strain series, supply the known unstrained lattice constant to keep the same length scale throughout.

Choosing the detector
"""""""""""""""""""""

New modifiers use Site Balance Analysis (SBA) and compare it with a Delaunay detector.
Scenes saved with an earlier version keep the detector they were saved with.

Turning off :guilabel:`Use Site Balance Analysis (SBA)` selects the classic detector, which locates large empty
circumspheres in a Delaunay tessellation. It also works in boxes that are not periodic or not aligned with the axes.
:guilabel:`Separate vacancy clusters (local lattice fit)` fits a lattice around each group of voids
and reports its empty sites. Turning this off reports merged void centers, which may represent several vacancies.

SBA was previously called ML-VAC v4, and saved identifiers such as attribute names keep the old name.
It requires a single BCC or FCC crystal in a fully periodic, axis-aligned 3D box with positive lengths in angstroms.
Free surfaces, grain boundaries and HCP regions are outside its scope.
It measures the mean strain from the {200} reflections along the box axes and undoes it before counting.
If the cube axes of the crystal are not those of the box, or are not seen, it counts without undoing the strain
and flags the result.

SBA chooses between two modes for every frame:

* **Whole crystal.** It follows reciprocal neighbor bonds around the box to determine the number of lattice sites,
  assigns atoms to sites and maps the empty sites back to the input coordinates.
  The site balance equals the number of vacancies minus the number of atoms without a site.
* **Local.** In a crystal that slipped or is very disordered, it numbers a separate patch of atoms around each hole.
  There is no balance behind this count: it is an estimate. It needs the cube axes along the box.

The status tells how far to trust the count:

* ``confirmed``: the whole crystal was numbered, the balance is certain and there are no warnings.
* ``flagged``: the whole crystal was numbered, but there is something to check in the warnings or the balance is uncertain.
* ``estimate``: local mode.

.. warning::

   Near melting, the local mode misses most vacancies of a crystal that did not flow, and it can report none.
   The choice of mode follows walks through the bonds whose result depends on the atoms where they start,
   so a hot crystal can be sent to the local mode by mistake. Do not read a low estimate in a hot crystal as an absence of vacancies.

In local mode, yellow markers show **doubtful sites**: places that may be vacancies or only free volume.
They are never included in the counts, the clusters or the chart. :guilabel:`Show doubtful sites` hides them.

:guilabel:`Verify SBA sites with Delaunay` is enabled initially. It runs the ML-VAC Delaunay
detector on the same rescaled frame. This separate check uses the ML-VAC lengths in angstroms.
Agreement requires equal counts and a one-to-one match of all positions at periodic distances
strictly below 1.2 Å in the input frame. The status panel reports a discrepancy, but it does not change the status of SBA.
The displayed sites, clusters and vacancy count always come from SBA. Disable verification to avoid its additional cost.
The check is not applied if the cube axes are not along the box. A note warns when a group of vacancies is so wide
for the box that the Delaunay count is probably too high.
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
The neighborhood is not available in local mode, which does not number the whole crystal.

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

* ``mode`` is ``whole`` or ``local``, and ``status`` is ``confirmed``, ``flagged`` or ``estimate``.
  ``support`` is the share of the walks around the box that agree on its periods.
* ``doubtful_count`` is the number of doubtful sites. It exists only in local mode, where ``sites``, ``extra``,
  ``balance``, ``dropped``, ``recombined`` and the site property ``ML-VAC Contested`` do not.
* ``sites``, ``extra``, ``balance`` and ``certain`` describe the lattice and its balance.
  A certain balance can still have ambiguous vacancy–interstitial pairs.
* ``scale_x``, ``scale_y`` and ``scale_z`` give the factors applied to positions relative to the cell origin.
  To locate a diagnostic in the input frame, divide each coordinate by the corresponding factor and add the cell origin.
* ``dropped``, ``recombined``, ``warning_count`` and ``warnings`` report the detector's diagnostics.
  Coordinates within the diagnostic text refer to the rescaled box relative to its origin.
  The site property ``ML-VAC Contested`` flags ambiguous positions.
* ``check_requested`` records whether verification was selected. A completed check adds
  ``delaunay_count``, ``matched`` and ``verified``. A failed check reports ``check_error``.
  ``delaunay_note`` tells why the check was not applied, or that its count is probably too high.
* With a neighborhood layer enabled, ``focus`` is the displayed vacancy number (0 without vacancies).
  ``local_bonds``, ``predictions`` and ``assignments`` count the corresponding visualized elements.
  A disabled layer contributes zero.

Doubtful sites are in the separate particle object ``sba-doubtful-sites``.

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
