////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 Kink contributors
//
//  This file is part of Kink, which is based on OVITO (Open Visualization Tool).
//
//  Kink is free software; you can redistribute it and/or modify it either under the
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


#include <ovito/stdobj/gui/StdObjGui.h>
#include <ovito/gui/desktop/mainwin/ViewerSidePanel.h>

namespace Ovito {

class MetricsHistogramWidget;

/**
 * \brief Always-visible summary of the selected pipeline's output: element counts, cell size,
 *        the distribution of each typed property, and a live histogram of a chosen property.
 *
 * The histogram is computed here from the pipeline output, so no modifier is added to the pipeline.
 */
class OVITO_STDOBJGUI_EXPORT MetricsSidePanel : public ViewerSidePanel
{
    OVITO_CLASS(MetricsSidePanel)
    Q_OBJECT

public:

    /// Puts the metrics at the top of the strip.
    virtual int orderingKey() const override { return 0; }

    /// Creates the widget shown in the strip.
    virtual QWidget* createWidget() override;

    /// Shows the given output of the selected pipeline.
    virtual void updateDisplay(const PipelineFlowState& state) override;

private:

    /// Recomputes the histogram of the property chosen in the combo box.
    void updateHistogram();

    /// Returns the particles container of the current output, or else the first property container.
    const PropertyContainer* primaryContainer() const;

    QLabel* _summaryLabel = nullptr;
    QLabel* _typesLabel = nullptr;
    QComboBox* _histogramPropertyBox = nullptr;
    MetricsHistogramWidget* _histogramWidget = nullptr;
    QLabel* _histogramStatsLabel = nullptr;
    PipelineFlowState _state;
};

}   // End of namespace
