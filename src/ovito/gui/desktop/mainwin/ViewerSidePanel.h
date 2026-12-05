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


#include <ovito/gui/desktop/GUI.h>
#include <ovito/core/dataset/pipeline/PipelineFlowState.h>

namespace Ovito {

/**
 * \brief Abstract base class for the always-visible panels in the strip on the right side of the viewports.
 *
 * Plugins derive from this class to show live information about the output of the selected pipeline.
 * The main window creates one instance of every derived class, stacks their widgets in the strip
 * and calls updateDisplay() whenever the pipeline output changes.
 */
class OVITO_GUI_EXPORT ViewerSidePanel : public QObject, public OvitoObject
{
    OVITO_CLASS(ViewerSidePanel)
    Q_OBJECT

public:

    /// Returns a key value that determines the position of the panel in the strip (lower keys come first).
    virtual int orderingKey() const { return std::numeric_limits<int>::max(); }

    /// Creates the widget shown in the strip. Is called once.
    virtual QWidget* createWidget() = 0;

    /// Shows the given output of the selected pipeline. The state is empty when no pipeline is selected.
    virtual void updateDisplay(const PipelineFlowState& state) = 0;
};

}   // End of namespace
