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

#pragma once


#include <kink/particles/gui/ParticlesGui.h>
#include <kink/gui/desktop/properties/PropertiesEditor.h>

namespace Kink {

/**
 * A properties editor for the CSaranshDefectModifier class.
 */
class CSaranshDefectModifierEditor : public PropertiesEditor
{
    KINK_CLASS(CSaranshDefectModifierEditor)
    Q_OBJECT

protected:

    /// Creates the user interface controls for the editor.
    virtual void createUI(const RolloutInsertionParameters& rolloutParams) override;
};

}   // End of namespace
