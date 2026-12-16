////////////////////////////////////////////////////////////////////////////////////////
//
//  Regression test and batch mode of the Kink port of the defect detection of CSaransh
//  (https://github.com/haptork/csaransh, csaransh_pp at commit 3480ae8). Available ONLY under the terms of the GNU General
//  Public License version 3 (see LICENSE.GPL.txt), not under the MIT license.
//
//  This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
//  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//
////////////////////////////////////////////////////////////////////////////////////////

#pragma once


#include <kink/particles/Particles.h>
#include <kink/core/app/ApplicationService.h>

namespace Kink {

/**
 * In-process regression test for CSaranshDefectModifier.
 *
 * Builds a BCC Fe crystal with small random displacements and known defects: none, an interior vacancy, a distant
 * Frenkel pair, a close (recombined) Frenkel pair, a vacancy on the boundary of the lattice, a stray atom far outside the
 * crystal and an unwrapped atom. The modifier must report the expected surviving vacancies and interstitials at their
 * positions, honor the boundary option, fail with an error when the lattice constant is missing, when the safe-run
 * checks reject the frame or when the defect limit is exceeded, and warn about atoms outside the cell.
 *
 * Run with `kink --nogui --csaransh-selftest`; wired into `ctest` via src/main/CMakeLists.txt.
 *
 * Batch mode, used by research/vacancy_analysis/scripts/csaransh_parity.py to compare with csaransh-pp:
 * `kink --nogui --csaransh-run DUMP --csaransh-a0 A0 --csaransh-out DEFECTS.txt [--csaransh-keep-boundary]
 * [--csaransh-safe-checks] [--csaransh-no-threshold-defects] [--csaransh-filter-zero] [--csaransh-threshold F]`
 * analyzes the last frame of DUMP and writes one "x y z interstitial cluster surviving" line per defect, in the order of
 * the csaransh-pp JSON output, and a final "SUMMARY key=value ..." line with the other JSON fields; or a single
 * "ERROR message" line. Exit code 0 in both cases; 1 if the input cannot be read or the output cannot be written.
 */
class KINK_PARTICLES_EXPORT CSaranshSelfTestService : public ApplicationService
{
    KINK_CLASS(CSaranshSelfTestService)

public:

    /// Registers the command-line options handled by this service.
    virtual void registerCommandLineOptions(QCommandLineParser& cmdLineParser) override;

    /// Runs the self-test after the application has entered the main event loop.
    virtual void applicationStarted() override;

private:

    /// Runs all checks. Returns true iff every check passed.
    static bool runTest();

    /// Batch mode: runs the modifier on a file and writes the detected defects.
    static void runBatch(const QCommandLineParser& parser);
};

}   // End of namespace
