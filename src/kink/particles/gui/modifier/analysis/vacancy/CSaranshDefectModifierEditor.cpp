////////////////////////////////////////////////////////////////////////////////////////
//
//  Properties editor of the Kink port of the defect detection of CSaransh
//  (https://github.com/haptork/csaransh, csaransh_pp at commit 3480ae8). Available ONLY under the terms of the GNU General
//  Public License version 3 (see LICENSE.GPL.txt), not under the MIT license.
//
//  This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
//  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//
////////////////////////////////////////////////////////////////////////////////////////

#include <kink/particles/gui/ParticlesGui.h>
#include <kink/particles/modifier/analysis/vacancy/CSaranshDefectModifier.h>
#include <kink/gui/desktop/properties/BooleanParameterUI.h>
#include <kink/gui/desktop/properties/FloatParameterUI.h>
#include <kink/gui/desktop/properties/ObjectStatusDisplay.h>
#include "CSaranshDefectModifierEditor.h"

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(CSaranshDefectModifierEditor);
SET_KINK_OBJECT_EDITOR(CSaranshDefectModifier, CSaranshDefectModifierEditor);

/******************************************************************************
* Sets up the UI widgets of the editor.
******************************************************************************/
void CSaranshDefectModifierEditor::createUI(const RolloutInsertionParameters& rolloutParams)
{
    QWidget* rollout = createRollout(tr("Defect analysis (CSaransh)"), rolloutParams);

    QVBoxLayout* layout = new QVBoxLayout(rollout);
    layout->setContentsMargins(4,4,4,4);
    layout->setSpacing(4);

    // --- Lattice. ---
    QGroupBox* latticeGroupBox = new QGroupBox(tr("BCC lattice"));
    layout->addWidget(latticeGroupBox);
    QGridLayout* sublayout = new QGridLayout(latticeGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);
    sublayout->setColumnStretch(1, 1);

    FloatParameterUI* a0UI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::latticeConstant));
    a0UI->label()->setToolTip(tr("Lattice constant of the BCC crystal. The cell axes must be the cubic axes of the crystal; the lattice origin is estimated from the atoms."));
    sublayout->addWidget(a0UI->label(), 0, 0);
    sublayout->addLayout(a0UI->createFieldLayout(), 0, 1);

    FloatParameterUI* thresholdUI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::thresholdFactor));
    thresholdUI->label()->setToolTip(tr("An atom farther than this factor times a0 from its lattice site adds a vacancy-interstitial pair (csaransh-pp -pt, default 0.345)."));
    sublayout->addWidget(thresholdUI->label(), 1, 0);
    sublayout->addLayout(thresholdUI->createFieldLayout(), 1, 1);

    // --- Options. ---
    QGroupBox* optionsGroupBox = new QGroupBox(tr("Options"));
    layout->addWidget(optionsGroupBox);
    sublayout = new QGridLayout(optionsGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);

    BooleanParameterUI* boundaryUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::ignoreBoundaryDefects));
    boundaryUI->checkBox()->setToolTip(tr("Periodic boundaries are not used: defects within half a lattice constant of the boundary are ignored (off = csaransh-pp -sb). Keep it on for positions wrapped into a periodic cell: atoms wrapped across the boundary then appear as false defects."));
    sublayout->addWidget(boundaryUI->checkBox(), 0, 0);

    BooleanParameterUI* thresholdDefectsUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::addThresholdDefects));
    thresholdDefectsUI->checkBox()->setToolTip(tr("Adds a non-surviving vacancy-interstitial pair for every atom displaced beyond the threshold (off = csaransh-pp -sd)."));
    sublayout->addWidget(thresholdDefectsUI->checkBox(), 1, 0);

    BooleanParameterUI* zeroUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::filterZeroSizeClusters));
    zeroUI->checkBox()->setToolTip(tr("Drops the defects of clusters whose vacancies and interstitials all recombine (csaransh-pp -sz)."));
    sublayout->addWidget(zeroUI->checkBox(), 2, 0);

    BooleanParameterUI* safeUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::safeRunChecks));
    safeUI->checkBox()->setToolTip(tr("Rejects frames with an anomalous number or ratio of defects, as csaransh-pp does by default. Off by default here because it rejects most thermalized frames with vacancies and no interstitials."));
    sublayout->addWidget(safeUI->checkBox(), 3, 0);

    BooleanParameterUI* outputUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::outputDefects));
    outputUI->checkBox()->setToolTip(tr("Replaces the atoms by the detected defects (properties Interstitial, Surviving and Cluster). The counts are available as global attributes either way."));
    sublayout->addWidget(outputUI->checkBox(), 4, 0);

    BooleanParameterUI* faithfulUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(CSaranshDefectModifier::faithfulToCSaransh));
    faithfulUI->checkBox()->setToolTip(tr("Reproduces csaransh-pp exactly, for comparison with published results. Off by default: then interstitials away from a vacancy site in the lattice walk also recombine (csaransh-pp keeps them as surviving while their vacancy recombines), and in_cluster_V is a percentage of the vacancies, not of the interstitials."));
    sublayout->addWidget(faithfulUI->checkBox(), 5, 0);

    // Status label.
    layout->addSpacing(6);
    layout->addWidget(createParamUI<ObjectStatusDisplay>()->statusWidget());
}

}   // End of namespace
