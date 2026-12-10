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

/**
 * \file SceneRenderer.h
 * \brief Contains the definition of the Kink::SceneRenderer class.
 */

#pragma once


#include <kink/core/Core.h>
#include <kink/core/oo/RefTarget.h>
#include "RenderingJob.h"

namespace Kink {

/**
 * Abstract base class for scene renderers, which produce a picture of the three-dimensional scene.
 */
class KINK_CORE_EXPORT SceneRenderer : public RefTarget
{
	KINK_CLASS(SceneRenderer)

public:

	/// Constructor.
	using RefTarget::RefTarget;

	/// Creates a new renderer-specific job for offscreen rendering.
	virtual OORef<RenderingJob> createOffscreenRenderingJob() = 0;
};

}	// End of namespace
