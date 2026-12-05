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
 * In-process regression test for IdentifyAmorphousRegionsModifier.
 *
 * Writes periodic fcc, bcc, sc and hcp crystals (ideal, slightly displaced and, for fcc, strongly displaced) and
 * compares coordination, q4, q6, their averages and the connected bonds with the independent NumPy/SciPy
 * implementation research/amorphous_detection/scripts/steinhardt_reference.py. The ideal crystals also match the
 * literature values of q4 and q6. Covers a particle without neighbors and the invalid-parameter errors.
 * The classification is checked on disordered regions (slab, column, small cluster, sphere, sphere crossed by a slab,
 * whole block) embedded in an 8x8x8 fcc block, on a film with free surfaces and with only selected particles, against
 * research/amorphous_detection/scripts/amorphous_reference.py (type counts, depth, regions).
 *
 * Run with `ovito --nogui --amorphous-regions-selftest`; wired into `ctest` via src/main/CMakeLists.txt.
 *
 * Batch mode (calibration, research/amorphous_detection/): `ovito --nogui --amorphous-regions-run <file>` applies the
 * modifier, with its documented defaults unless overridden by `--amorphous-regions-set name=v1,v2,...` (every
 * combination of the listed values is evaluated), to the last frame. The input particle type is the ground truth
 * (type 2 = particle that was melted). `--amorphous-regions-summary <csv>` appends one row per combination with the
 * particle counts per (input type, structure type) and per (input type, PTM Other); `--amorphous-regions-out <csv>`
 * writes the per-particle outputs of the first combination.
 */
class OVITO_PARTICLES_EXPORT IdentifyAmorphousRegionsSelfTestService : public ApplicationService
{
    OVITO_CLASS(IdentifyAmorphousRegionsSelfTestService)

public:

    /// Registers the command-line options handled by this service.
    virtual void registerCommandLineOptions(QCommandLineParser& cmdLineParser) override;

    /// Runs the self-test after the application has entered the main event loop.
    virtual void applicationStarted() override;

private:

    /// Runs all checks. Returns true iff every check passed.
    static bool runTest();

    /// Batch mode for the calibration.
    static void runBatch(const QCommandLineParser& parser);
};

}   // End of namespace
