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
#include <ovito/particles/modifier/analysis/StructureIdentificationModifier.h>

namespace Ovito {

/**
 * \brief Tells amorphous regions apart from crystal defects in a single snapshot (see odd/tasks/amorphous-classifier.md).
 *
 * Per-particle order features, all computed over the neighbors within the cutoff:
 *  - "Coordination": number of neighbors N;
 *  - "q4", "q6": Steinhardt bond-orientational order (Steinhardt, Nelson & Ronchetti, PRB 28, 784 (1983)),
 *    q_l = sqrt(4 pi / (2l+1) sum_m |q_lm|^2) with q_lm = mean over the neighbors of Y_lm(r_ij);
 *  - "Averaged q4", "Averaged q6": the same with q_lm averaged over the particle and its neighbors
 *    (Lechner & Dellago, J. Chem. Phys. 129, 114707 (2008));
 *  - "Connected Bonds": number of neighbors j with Re(q6(i) . q6(j)*) / (|q6(i)| |q6(j)|) > threshold
 *    (ten Wolde, Ruiz-Montero & Frenkel, J. Chem. Phys. 104, 9932 (1996)). It is N in a perfect crystal; the working
 *    hypothesis, to be validated with known-answer cases, is that it stays high next to crystal defects and drops in disorder.
 * A particle without neighbors gets zero for every feature. A neighbor at zero distance counts in the coordination
 * but adds no bond direction. Particle types are ignored.
 *
 * Classification:
 *  - a particle is crystalline if it has at least minConnectedBonds connected bonds, otherwise disordered;
 *  - "Disorder Depth": hops in the neighbor graph to the nearest crystalline particle (0 for crystalline ones,
 *    -1 if none is reachable, e.g. in a fully disordered sample);
 *  - core particles are disordered, have depth >= minDepth (or -1), and have a 3D neighbor shell. The ratio of
 *    smallest to largest RMS bond-vector extent about the central atom must exceed 0.3. The disordered particles within minDepth
 *    hops of a core particle, moving through disordered particles only, are the amorphous candidates (a morphological
 *    opening). Their connected regions with at least minRegionSize particles are Amorphous ("Amorphous Region" = 1, 2,
 *    ... in the order of their lowest particle index; 0 elsewhere). A defect attached to an amorphous region is
 *    absorbed only up to minDepth hops from the core;
 *  - the other disordered particles form defect regions, labeled by the gyration radii r1 >= r2 >= r3 of their
 *    periodically unwrapped positions: Linear if r2 < 0.3 r1, Planar if r3 < 0.3 r2, Point if neither or if the
 *    region has fewer than minRegionSize particles. A region that wraps around the whole periodic cell has no
 *    unique unwrapping: its radii depend on the traversal order (deterministic, but not a physical size);
 *  - crystalline particles with fewer than minCoordination neighbors (free surfaces, pore walls) are Surface.
 * The depth criterion sets the resolution: a disordered layer about 2 minDepth neighbor shells thick or thinner is a
 * defect, while a thicker layer may form an amorphous core. The shell test also applies to disconnected regions.
 * Liquid and amorphous solid cannot be told apart from a single snapshot.
 * With "only selected particles", unselected particles are neither analyzed nor neighbors and get type Other.
 *
 * Outputs a data table "amorphous-regions" (one row per region) and the attributes
 * IdentifyAmorphousRegions.region_count, .largest_region_size, .amorphous_fraction and .max_depth.
 */
class OVITO_PARTICLES_EXPORT IdentifyAmorphousRegionsModifier : public StructureIdentificationModifier
{
    OVITO_CLASS(IdentifyAmorphousRegionsModifier)

public:

    /// The structure types assigned by the modifier.
    enum StructureType {
        OTHER = 0,          //< Not analyzed (unselected particle)
        CRYSTALLINE,
        AMORPHOUS,
        PLANAR_DEFECT,
        LINEAR_DEFECT,
        POINT_DEFECT,
        SURFACE,
        NUM_STRUCTURE_TYPES
    };
    Q_ENUM(StructureType);

    /// Constructor.
    void initializeObject(ObjectInitializationFlags flags);

protected:

    /// Creates the engine that will perform the structure identification.
    virtual std::shared_ptr<Algorithm> createAlgorithm(const ModifierEvaluationRequest& request, const PipelineFlowState& input, PropertyPtr structures) override;

    /// Adopts existing computation results for an interactive pipeline evaluation.
    virtual Future<PipelineFlowState> reuseCachedState(const ModifierEvaluationRequest& request, Particles* particles, PipelineFlowState&& output, const PipelineFlowState& cachedState) override;

private:

    /// Neighbors are the particles within this distance (first minimum of g(r)).
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(FloatType{3.5}, cutoff, setCutoff, PROPERTY_FIELD_MEMORIZE);

    /// Two neighbors are connected when the normalized q6 product exceeds this value.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(FloatType{0.5}, connectionThreshold, setConnectionThreshold, PROPERTY_FIELD_MEMORIZE);

    /// A particle with at least this many connected bonds is crystalline.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(int{7}, minConnectedBonds, setMinConnectedBonds, PROPERTY_FIELD_MEMORIZE);

    /// Disordered particles at least this many hops away from any crystalline particle form the core of an amorphous region.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(int{3}, minDepth, setMinDepth, PROPERTY_FIELD_MEMORIZE);

    /// Smallest number of particles of an amorphous region (and of a defect region that is labeled by its shape).
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(int{50}, minRegionSize, setMinRegionSize, PROPERTY_FIELD_MEMORIZE);

    /// Crystalline particles with fewer neighbors are labeled Surface.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(int{10}, minCoordination, setMinCoordination, PROPERTY_FIELD_MEMORIZE);
};

}   // End of namespace
