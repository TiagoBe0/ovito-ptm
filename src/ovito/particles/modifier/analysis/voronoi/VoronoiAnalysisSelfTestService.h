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

#pragma once


#include <ovito/particles/Particles.h>
#include <ovito/core/app/ApplicationService.h>

namespace Ovito {

/**
 * In-process regression test for VoronoiAnalysisModifier, in particular its 2D tessellation.
 *
 * Known answers: the triangular lattice (area sqrt(3)/2 a^2, 6 neighbors, cavity radius a/sqrt(3)) in a 2D
 * cell, in a 3D periodic cell with scattered z, with uniform radii, in a tilted cell and in a non-periodic box;
 * the square and honeycomb lattices (degenerate vertices, counted with a relative threshold); random points
 * against scipy.spatial.Voronoi (research/voronoi_2d/scipy_reference.py); a cell tilted along z is rejected;
 * and the 3D fcc crystal (volume a^3/4, 12 neighbors) as a regression check of the 3D path.
 *
 * Run with `ovito --nogui --voronoi-selftest`; wired into `ctest` via src/main/CMakeLists.txt.
 */
class OVITO_PARTICLES_EXPORT VoronoiAnalysisSelfTestService : public ApplicationService
{
    OVITO_CLASS(VoronoiAnalysisSelfTestService)

public:

    /// Registers the command-line options handled by this service.
    virtual void registerCommandLineOptions(QCommandLineParser& cmdLineParser) override;

    /// Runs the self-test after the application has entered the main event loop.
    virtual void applicationStarted() override;

private:

    /// Runs all checks. Returns true iff every check passed.
    static bool runTest();
};

}   // End of namespace
