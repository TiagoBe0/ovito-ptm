////////////////////////////////////////////////////////////////////////////////////////
//
//  Port of the defect detection of CSaransh (https://github.com/haptork/csaransh), csaransh_pp at
//  commit 3480ae8 (release 0.4 plus 10 commits). Copyright the authors of CSaransh: Utkarsh
//  Bhardwaj, Harsh Hemani, Manoj Warrier, Nancy Semwal, Kawsar Ali, Ashok Arya (Bhabha Atomic
//  Research Centre), as listed in J. Open Source Softw. 4(34), 1461 (2019), doi:10.21105/joss.01461;
//  the CSaransh sources carry no copyright line of their own. Translated to Kink and modified
//  (cancellation points and memory limits, see below) by the Kink contributors, December 2026.
//
//  This file is derived from CSaransh, which is licensed under the GNU General Public License
//  version 3. Unlike the rest of Kink, this file is therefore available ONLY under the terms of
//  the GPL version 3 (see LICENSE.GPL.txt), not under the MIT license.
//
//  This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
//  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//
////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <array>
#include <functional>
#include <map>
#include <string>
#include <tuple>
#include <vector>

/**
 * Faithful port of the reference-free BCC defect detection of csaransh-pp (src/xyz2defects.cpp, src/AddOffset.cpp,
 * src/NextExpected.cpp, src/optimizeOrigin.cpp, src/results.cpp, src/reader.cpp, third_party/UnionFind.hpp).
 *
 * It reproduces the code path that csaransh-pp takes for a LAMMPS frame whose input file gives the lattice constant and
 * asks for an estimated origin (originType = 1): the lattice origin is estimated from the atom with the smallest
 * x+y+z and corrected by the median offset of all atoms; every atom is mapped to its closest lattice site; the sorted
 * sites are walked in lattice order, so a skipped site is a vacancy and a doubly occupied site an interstitial; atoms
 * farther than thresholdFactor*a0 from their site add vacancy-interstitial pairs; close pairs are marked as not
 * surviving; defects are grouped into clusters with union-find.
 *
 * The numerics follow the original, including its mixed float/long double rounding, so that results are identical.
 * Periodic boundaries are not used, as in the original: defects within half a lattice constant of the box of
 * lattice sites are ignored unless ignoreBoundaryDefects is off.
 *
 * With faithfulToOriginal off, two flaws of the original are corrected:
 *  - Interstitials that the lattice walk does not attach to a vacancy site (freeInterstitials) take part in the
 *    recombination, but the original exports them unchanged, so they always survive while their vacancy does not.
 *  - inClusterFractionV is the percentage of the surviving vacancies, not of the surviving interstitials.
 *
 * Deviations, which never change a result that the original produces within the limits:
 *  - Limits that do not depend on the safe-run checks: the detection stops with Error::LimitExceeded when the vacancies
 *    exceed max(1000, atoms/10) or the defects before clustering exceed max(2000, atoms/5). Without them a wrong a0 or
 *    one atom far from the crystal makes the walk enumerate a huge lattice (memory) and the O(n^2) grouping run for hours.
 *  - Config::checkCanceled is called periodically, so that the caller can abort a long run by throwing from it.
 */
namespace Kink::CSaransh {

using Coords = std::array<double, 3>;

/// coords, isInterstitial, clusterId, isSurviving (as csaransh::DefectT).
using DefectT = std::tuple<Coords, bool, int, bool>;

/// Switches of csaransh::Config that affect the detection. Defaults are those of csaransh-pp.
struct Config {
    double thresholdFactor = 0.345;          ///< -pt: displacement threshold for extra pairs, in units of a0.
    double extraDefectsSafetyFactor = 50.0;  ///< Safety factor of the safe-run checks.
    bool ignoreBoundaryDefects = true;       ///< Off with -sb.
    bool addThresholdDefects = true;         ///< Off with -sd.
    bool safeRunChecks = true;               ///< Off with -sc.
    bool filterZeroSizeClusters = false;     ///< On with -sz.
    bool faithfulToOriginal = true;          ///< Off: corrects two flaws of the original (see below).
    std::function<void()> checkCanceled;     ///< Called periodically if set; may throw to abort the detection.
};

/// The errors of csaransh::ErrorStatus that the detection can raise, plus LimitExceeded (not in the original).
enum class Error { None, VacOverflow, SiaOverflow, DefectOverflow, ThreshOverflow, SiaVacDiffOverflow, LimitExceeded };

/// Net size of a cluster (surviving interstitials minus surviving vacancies, as csaransh::ClusterSizeT::surviving) and
/// its total number of defects.
struct ClusterSize {
    int surviving = 0;
    int all = 0;
};

struct Result {
    Error error = Error::None;
    std::vector<DefectT> defects;            ///< In the order of the "coords" field of the csaransh-pp JSON output.
    std::map<int, ClusterSize> clusters;     ///< Clusters with a non-zero id after ignoring small ones.
    int nDefects = 0;                        ///< Surviving interstitials ("n_defects").
    int maxClusterSizeI = 0;                 ///< Largest positive net size of a cluster.
    int maxClusterSizeV = 0;                 ///< Magnitude of the most negative net size of a cluster.
    double inClusterFractionI = 0;           ///< Surviving interstitials in clusters, percent of nDefects.
    double inClusterFractionV = 0;           ///< Surviving vacancies in clusters, percent of the surviving vacancies (of nDefects if faithfulToOriginal).
    std::vector<std::string> warnings;
};

/// Runs the detection on the atom positions of one frame of a BCC crystal with the given lattice constant.
Result findDefects(const std::vector<Coords>& atoms, double latticeConst, const Config& config);

/// Description of an error, after csaransh-pp's errToStr without its hints at command-line switches.
std::string errorText(Error error);

}   // End of namespace
