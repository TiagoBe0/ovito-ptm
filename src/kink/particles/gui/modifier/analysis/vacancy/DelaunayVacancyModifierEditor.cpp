////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 OVITO GmbH, Germany
//
//  This file is part of OVITO (Open Visualization Tool).
//
//  OVITO is free software; you can redistribute it and/or modify it either under the
//  terms of the GNU General Public License version 3 as published by the Free Software
//  Foundation (the "GPL") or, at your option, under the terms of the MIT License.
//  If you do not alter this notice, a recipient may use your version of this
//  file under either the GPL or the MIT License.
//
//  You should have received a copy of the GPL along with this program in a
//  file LICENSE.GPL.txt.  You should have received a copy of the MIT License along
//  with this program in a file LICENSE.MIT.txt
//
//  This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY KIND,
//  either express or implied. See the GPL or the MIT License for the specific language
//  governing rights and limitations.
//
////////////////////////////////////////////////////////////////////////////////////////


#include <kink/particles/gui/ParticlesGui.h>
#include <kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.h>
#include <kink/gui/desktop/properties/BooleanParameterUI.h>
#include <kink/gui/desktop/properties/IntegerRadioButtonParameterUI.h>
#include <kink/gui/desktop/properties/FloatParameterUI.h>
#include <kink/gui/desktop/properties/ObjectStatusDisplay.h>
#include "DelaunayVacancyModifierEditor.h"

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(DelaunayVacancyModifierEditor);
SET_KINK_OBJECT_EDITOR(DelaunayVacancyModifier, DelaunayVacancyModifierEditor);

/******************************************************************************
* Sets up the UI widgets of the editor.
******************************************************************************/
void DelaunayVacancyModifierEditor::createUI(const RolloutInsertionParameters& rolloutParams)
{
    QWidget* rollout = createRollout(tr("Vacancy analysis (Delaunay)"), rolloutParams);

    QVBoxLayout* layout = new QVBoxLayout(rollout);
    layout->setContentsMargins(4,4,4,4);
    layout->setSpacing(4);

    // --- Lattice. ---
    QGroupBox* latticeGroupBox = new QGroupBox(tr("Crystal lattice"));
    layout->addWidget(latticeGroupBox);
    QGridLayout* sublayout = new QGridLayout(latticeGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);
    sublayout->setColumnStretch(1, 1);

    IntegerRadioButtonParameterUI* latticeUI = createParamUI<IntegerRadioButtonParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::lattice));
    sublayout->addWidget(latticeUI->addRadioButton(DelaunayVacancyModifier::BCC, tr("BCC")), 0, 0);
    sublayout->addWidget(latticeUI->addRadioButton(DelaunayVacancyModifier::FCC, tr("FCC")), 0, 1);

    FloatParameterUI* a0UI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::latticeConstant));
    a0UI->label()->setText(tr("Lattice constant (0 = auto):"));
    a0UI->label()->setToolTip(tr("0 estimates a0 for each frame by fitting the selected crystal template to local atomic environments. With too few matches, it uses first-neighbor distances and reports a warning. Enter a positive value to use a fixed lattice constant."));
    sublayout->addWidget(a0UI->label(), 1, 0);
    sublayout->addLayout(a0UI->createFieldLayout(), 1, 1);

    // --- Detection. ---
    QGroupBox* detectionGroupBox = new QGroupBox(tr("Detection"));
    layout->addWidget(detectionGroupBox);
    sublayout = new QGridLayout(detectionGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);

    BooleanParameterUI* refineUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::refineWithLocalLattice));
    refineUI->checkBox()->setToolTip(tr("Fits a lattice around each group of voids and reports every empty lattice site, so divacancies and vacancy clusters are counted site by site."));
    sublayout->addWidget(refineUI->checkBox(), 0, 0);

    BooleanParameterUI* outputUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::outputVacancySites));
    outputUI->checkBox()->setToolTip(tr("Replaces the atoms with fitted vacancy sites or, if the local fit is disabled, Delaunay void centers. Turn this off to keep the atoms and add their coordination and nearby void and vacancy properties. The neighborhood radius is 2.1 times the lattice constant."));
    sublayout->addWidget(outputUI->checkBox(), 1, 0);

    // --- Geometry visualization. ---
    QGroupBox* visualizationGroupBox = new QGroupBox(tr("Visualization"));
    layout->addWidget(visualizationGroupBox);
    sublayout = new QGridLayout(visualizationGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);
    sublayout->setColumnStretch(1, 1);

    BooleanParameterUI* meshUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showDelaunayMesh));
    meshUI->checkBox()->setToolTip(tr("Displays the unique triangular facets of the primary Delaunay tetrahedra. Hover over a face to see its facet ID. This can use substantial memory for large systems."));
    sublayout->addWidget(meshUI->checkBox(), 0, 0, 1, 2);

    BooleanParameterUI* centersUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showVoidCenters));
    centersUI->checkBox()->setToolTip(tr("Displays the void centers left after the detector's radius threshold and merging. With replacement enabled and the local fit disabled, it styles those same centers."));
    sublayout->addWidget(centersUI->checkBox(), 1, 0, 1, 2);

    FloatParameterUI* markerRadiusUI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::voidCenterMarkerRadius));
    sublayout->addWidget(markerRadiusUI->label(), 2, 0);
    sublayout->addLayout(markerRadiusUI->createFieldLayout(), 2, 1);
    connect(centersUI->checkBox(), &QCheckBox::toggled, markerRadiusUI, &ParameterUI::setEnabled);
    markerRadiusUI->setEnabled(centersUI->checkBox()->isChecked());

    // Status label.
    layout->addSpacing(6);
    layout->addWidget(createParamUI<ObjectStatusDisplay>()->statusWidget());
}

}   // End of namespace
