////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 OVITO GmbH, Germany
//
//  This file is part of OVITO (Open Visualization Tool).
//
////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <kink/particles/Particles.h>
#include <kink/core/app/ApplicationService.h>

namespace Kink {

/**
 * In-process regression test for SomAlgorithm (the core of SOMClusteringModifier).
 *
 * SomAlgorithm.h/.cpp are deliberately kept free of any Modifier/PipelineFlowState
 * dependency (see SomAlgorithm.h), specifically so they can be exercised here without
 * building a pipeline or GUI -- only synthetic in-memory feature vectors are used.
 *
 * Two scenarios are checked:
 *   1. A single-layer SOM trained on two well-separated 1D-value groups must assign each
 *      group to a single, group-consistent best-matching unit.
 *   2. A two-layer hierarchy, built from crisply separated per-layer values so the correct
 *      branch at every depth is known in advance, must partition/recurse correctly and
 *      the Godel/Linear id-mapping formulas must match a hand-computed expectation.
 *
 * Run with `kink --nogui --som-selftest`; wired into `ctest` via src/main/CMakeLists.txt,
 * next to AmorphousCarbonSelfTestService's ADD_TEST().
 */
class KINK_PARTICLES_EXPORT SomSelfTestService : public ApplicationService
{
    KINK_CLASS(SomSelfTestService)

public:

    /// Registers the command-line options handled by this service.
    virtual void registerCommandLineOptions(QCommandLineParser& cmdLineParser) override;

    /// Runs the self-test after the application has entered the main event loop.
    virtual void applicationStarted() override;

private:

    /// Runs every check. Returns true iff every check passed.
    static bool runSelfTest();
};

}   // End of namespace
