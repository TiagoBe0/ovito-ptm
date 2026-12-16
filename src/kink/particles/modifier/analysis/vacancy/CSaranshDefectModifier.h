////////////////////////////////////////////////////////////////////////////////////////
//
//  Kink modifier around the port of the defect detection of CSaransh (https://github.com/haptork/csaransh,
//  csaransh_pp at commit 3480ae8; Bhardwaj et al., J. Open Source Softw. 4(34), 1461 (2019)).
//
//  Because it links CSaranshCore, which is derived from GPL-3.0 code, this file is available ONLY
//  under the terms of the GNU General Public License version 3 (see LICENSE.GPL.txt), not under
//  the MIT license.
//
//  This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
//  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//
////////////////////////////////////////////////////////////////////////////////////////

#pragma once


#include <kink/particles/Particles.h>
#include <kink/core/dataset/pipeline/Modifier.h>

namespace Kink {

/**
 * \brief Reference-free point-defect analysis of a BCC crystal with the algorithm of CSaransh (csaransh-pp).
 *
 * A BCC lattice with the given lattice constant is fitted to the atoms (origin estimated from the data), every atom is
 * assigned to its closest lattice site, and the sites are walked in lattice order: an empty site is a vacancy, a
 * second atom on a site an interstitial, and an atom displaced by more than thresholdFactor*a0 adds a vacancy-
 * interstitial pair. A vacancy with an interstitial closer than a0 is marked as not surviving. Defects are grouped
 * into clusters; clusters with fewer than 2 net surviving defects and fewer than 6 defects get cluster id 0.
 * See CSaranshCore.h for the details and the deviations from the original (limits on the number of defects, cancellation).
 *
 * Periodic boundaries are not used: defects within half a lattice constant of the boundary of the lattice are ignored
 * unless ignoreBoundaryDefects is off. With positions wrapped into a periodic cell, turning it off reports false defects
 * at the boundary (35 to 242 in a jittered 2000-atom crystal, none with it on). The cubic axes of the crystal must lie along x, y and z, and the positions must
 * not be unwrapped: the status turns into a warning when the cell is not axis-aligned or atoms lie outside it.
 *
 * Output: the particles are replaced by the defects (Position, "Interstitial", "Surviving", Cluster, Color), in the
 * order of the csaransh-pp JSON output; the table "csaransh-clusters" (id, net size = surviving interstitials minus
 * surviving vacancies, number of defects); and attributes CSaransh.*: vacancy_count and interstitial_count (surviving),
 * defect_count (all), cluster_count, max_cluster_size_I/V and in_cluster_I/V (surviving defects in clusters, percent).
 *
 * By default two flaws of csaransh-pp are corrected: interstitials that the lattice walk does not attach to a vacancy
 * site recombine like the others (csaransh-pp marks their vacancy as recombined but exports them as surviving), and
 * in_cluster_V is a percentage of the surviving vacancies (csaransh-pp divides by the interstitials).
 * faithfulToCSaransh reproduces csaransh-pp exactly.
 */
class KINK_PARTICLES_EXPORT CSaranshDefectModifier : public Modifier
{
    /// Give this modifier class its own metaclass.
    class CSaranshDefectModifierClass : public Modifier::OOMetaClass
    {
    public:

        /// Inherit constructor from base metaclass.
        using Modifier::OOMetaClass::OOMetaClass;

        /// Asks the metaclass whether the modifier can be applied to the given input data.
        virtual bool isApplicableTo(const DataCollection& input) const override;
    };

    KINK_CLASS_META(CSaranshDefectModifier, CSaranshDefectModifierClass)

public:

    /// Is called by the pipeline system before a new modifier evaluation begins.
    virtual void preevaluateModifier(const ModifierEvaluationRequest& request, PipelineEvaluationResult::EvaluationTypes& evaluationTypes, TimeInterval& validityInterval) const override;

    /// Modifies the input data.
    virtual Future<PipelineFlowState> evaluateModifier(const ModifierEvaluationRequest& request, PipelineFlowState&& state) override;

    /// Indicates that a preliminary viewport update will be performed immediately after this modifier
    /// has computed new results.
    virtual bool shouldRefreshViewportsAfterEvaluation() override { return true; }

private:

    /// The BCC lattice constant a0 in simulation length units. Must be set (0 = not set).
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(FloatType{0}, latticeConstant, setLatticeConstant, PROPERTY_FIELD_MEMORIZE);

    /// Atoms farther than this factor times a0 from their lattice site add a vacancy-interstitial pair (csaransh-pp -pt).
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(FloatType{0.345}, thresholdFactor, setThresholdFactor, PROPERTY_FIELD_MEMORIZE);

    /// Ignore defects within half a lattice constant of the boundary of the lattice (off = csaransh-pp -sb).
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{true}, ignoreBoundaryDefects, setIgnoreBoundaryDefects, PROPERTY_FIELD_MEMORIZE);

    /// Add the vacancy-interstitial pairs of displaced atoms (off = csaransh-pp -sd).
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{true}, addThresholdDefects, setAddThresholdDefects, PROPERTY_FIELD_MEMORIZE);

    /// Reject frames with an anomalous number or ratio of defects. Off by default, unlike csaransh-pp (off = -sc),
    /// because the checks reject most thermalized frames that contain vacancies but no interstitials.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{false}, safeRunChecks, setSafeRunChecks, PROPERTY_FIELD_MEMORIZE);

    /// Drop clusters whose defects all recombine (csaransh-pp -sz).
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{false}, filterZeroSizeClusters, setFilterZeroSizeClusters, PROPERTY_FIELD_MEMORIZE);

    /// Reproduce csaransh-pp exactly, including two flaws that the default mode corrects: interstitials not next to a
    /// vacancy site in the lattice walk never recombine, and in_cluster_V is a percentage of the interstitials.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{false}, faithfulToCSaransh, setFaithfulToCSaransh, PROPERTY_FIELD_MEMORIZE);

    /// Replace the particles by the detected defects. If off, the atoms are kept and only the counts are output.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{true}, outputDefects, setOutputDefects, PROPERTY_FIELD_MEMORIZE);
};

}   // End of namespace
