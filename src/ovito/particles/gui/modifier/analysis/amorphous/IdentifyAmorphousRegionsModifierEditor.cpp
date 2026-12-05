////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2025 OVITO GmbH, Germany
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

#include <ovito/particles/gui/ParticlesGui.h>
#include <ovito/particles/modifier/analysis/amorphous/IdentifyAmorphousRegionsModifier.h>
#include <ovito/particles/gui/modifier/analysis/StructureListParameterUI.h>
#include <ovito/gui/desktop/properties/BooleanParameterUI.h>
#include <ovito/gui/desktop/properties/FloatParameterUI.h>
#include <ovito/gui/desktop/properties/IntegerParameterUI.h>
#include <ovito/gui/desktop/properties/ObjectStatusDisplay.h>
#include "IdentifyAmorphousRegionsModifierEditor.h"

namespace Ovito {

IMPLEMENT_CREATABLE_OVITO_CLASS(IdentifyAmorphousRegionsModifierEditor);
SET_OVITO_OBJECT_EDITOR(IdentifyAmorphousRegionsModifier, IdentifyAmorphousRegionsModifierEditor);

/******************************************************************************
* Sets up the UI widgets of the editor.
******************************************************************************/
void IdentifyAmorphousRegionsModifierEditor::createUI(const RolloutInsertionParameters& rolloutParams)
{
    // Create a rollout.
    QWidget* rollout = createRollout(tr("Identify amorphous regions"), rolloutParams);

    // Create the rollout contents.
    QVBoxLayout* layout1 = new QVBoxLayout(rollout);
    layout1->setContentsMargins(4,4,4,4);
    layout1->setSpacing(6);

    QGridLayout* layout2 = new QGridLayout();
    layout2->setContentsMargins(0,0,0,0);
    layout2->setSpacing(6);
    layout2->setColumnStretch(1, 1);
    layout1->addLayout(layout2);

    FloatParameterUI* cutoffPUI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(IdentifyAmorphousRegionsModifier::cutoff));
    layout2->addWidget(cutoffPUI->label(), 0, 0);
    layout2->addLayout(cutoffPUI->createFieldLayout(), 0, 1);

    FloatParameterUI* thresholdPUI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(IdentifyAmorphousRegionsModifier::connectionThreshold));
    layout2->addWidget(thresholdPUI->label(), 1, 0);
    layout2->addLayout(thresholdPUI->createFieldLayout(), 1, 1);

    IntegerParameterUI* minConnectedPUI = createParamUI<IntegerParameterUI>(PROPERTY_FIELD(IdentifyAmorphousRegionsModifier::minConnectedBonds));
    layout2->addWidget(minConnectedPUI->label(), 2, 0);
    layout2->addLayout(minConnectedPUI->createFieldLayout(), 2, 1);

    IntegerParameterUI* minDepthPUI = createParamUI<IntegerParameterUI>(PROPERTY_FIELD(IdentifyAmorphousRegionsModifier::minDepth));
    layout2->addWidget(minDepthPUI->label(), 3, 0);
    layout2->addLayout(minDepthPUI->createFieldLayout(), 3, 1);

    IntegerParameterUI* minRegionSizePUI = createParamUI<IntegerParameterUI>(PROPERTY_FIELD(IdentifyAmorphousRegionsModifier::minRegionSize));
    layout2->addWidget(minRegionSizePUI->label(), 4, 0);
    layout2->addLayout(minRegionSizePUI->createFieldLayout(), 4, 1);

    IntegerParameterUI* minCoordinationPUI = createParamUI<IntegerParameterUI>(PROPERTY_FIELD(IdentifyAmorphousRegionsModifier::minCoordination));
    layout2->addWidget(minCoordinationPUI->label(), 5, 0);
    layout2->addLayout(minCoordinationPUI->createFieldLayout(), 5, 1);

    // Use only selected particles.
    BooleanParameterUI* onlySelectedParticlesUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(StructureIdentificationModifier::onlySelectedParticles));
    layout1->addWidget(onlySelectedParticlesUI->checkBox());

    // Color by type.
    BooleanParameterUI* colorByTypeUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(StructureIdentificationModifier::colorByType));
    layout1->addWidget(colorByTypeUI->checkBox());

    // Status label.
    layout1->addSpacing(10);
    layout1->addWidget(createParamUI<ObjectStatusDisplay>()->statusWidget());

    StructureListParameterUI* structureTypesPUI = createParamUI<StructureListParameterUI>(true);
    layout1->addSpacing(10);
    layout1->addWidget(new QLabel(tr("Structure types:")));
    layout1->addWidget(structureTypesPUI->tableWidget());
    layout1->addWidget(structureTypesPUI->createNotesLabel());
}

}   // End of namespace
