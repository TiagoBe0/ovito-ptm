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


#pragma once


#include <kink/particles/gui/ParticlesGui.h>
#include <kink/stdobj/gui/widgets/DataTablePlotWidget.h>
#include <kink/gui/desktop/properties/PropertiesEditor.h>

namespace Kink {

/**
 * A properties editor for the DelaunayVacancyModifier class.
 */
class DelaunayVacancyModifierEditor : public PropertiesEditor
{
    KINK_CLASS(DelaunayVacancyModifierEditor)
    Q_OBJECT

private Q_SLOTS:

    /// Updates the bar chart of the cluster sizes computed by the modifier.
    void updateClusterChart();

    /// Lets the user save the bar chart as an image or a text table.
    void exportClusterChart();

protected:

    /// Creates the user interface controls for the editor.
    virtual void createUI(const RolloutInsertionParameters& rolloutParams) override;

private:

    /// Bar chart showing the number of clusters of each size.
    DataTablePlotWidget* _clusterChart;

    /// Saves the bar chart to a file.
    QPushButton* _exportChartButton;
};

}   // End of namespace
