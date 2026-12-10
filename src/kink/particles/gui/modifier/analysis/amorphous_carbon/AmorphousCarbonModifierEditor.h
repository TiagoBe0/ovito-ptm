////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 OVITO GmbH, Germany
//
////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <kink/particles/gui/ParticlesGui.h>
#include <kink/gui/desktop/properties/PropertiesEditor.h>

namespace Kink {

class AmorphousCarbonModifierEditor : public PropertiesEditor
{
    KINK_CLASS(AmorphousCarbonModifierEditor)
    Q_OBJECT

protected:
    virtual void createUI(const RolloutInsertionParameters& rolloutParams) override;
};

} // End of namespace
