////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 OVITO GmbH, Germany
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


#include <kink/particles/Particles.h>
#include <kink/particles/objects/ParticlesVis.h>
#include <kink/particles/objects/BondsVis.h>
#include <kink/mesh/surface/SurfaceMeshVis.h>
#include <kink/core/dataset/pipeline/Modifier.h>

namespace Kink {

/**
 * \brief Reference-free vacancy detection based on Delaunay voids and a locally fitted lattice.
 *
 * Site Balance Analysis (SBA, ported from ML-VAC v4), the default of new modifiers, numbers the periodic crystal using reciprocal bonds.
 * In a crystal that flowed it numbers a patch around each hole instead, and the count is an estimate. Its output is independent
 * of the optional one-to-one comparison with the ML-VAC Delaunay detector. Both modes use the
 * cluster and neighborhood outputs described below.
 *
 * The classic mode is a port of detect_delaunay / detect_local_lattice
 * from ML-VAC/software/abtem_vac/compare_methods.py:
 *   1. Delaunay tessellation of the atoms (periodic ghost layer). Every tetrahedron whose
 *      circumsphere is larger than the midpoint between the largest interstitial hole of the perfect
 *      lattice and the nearest-neighbor distance marks a void; its circumcenter is the void center.
 *   2. Void centers closer than 0.7 a0 are merged greedily, largest circumsphere first.
 *   3. (optional) Connected groups of void centers are refined: a cubic lattice (BCC or FCC) is fitted
 *      to the atoms around the group, and every lattice site close to the group that has no atom
 *      assigned is reported as one vacancy. This separates divacancies and vacancy clusters, which
 *      the plain void merge counts as a single void.
 *
 *   4. The vacancy sites are grouped into clusters up to second neighbors (cutoff midway between the second- and
 *      third-neighbor distances, as in ML-VAC software/mlvac/mlvac.py). Each site gets a Cluster id (1 = largest)
 *      and a color; the cluster size histogram goes to the "delaunay-vacancy-clusters" data table.
 *
 * All length thresholds scale with the lattice constant a0. With a0 set to zero, the modifier estimates it from the
 * median scale of local PTM fits to the chosen cubic template. If fewer than half of the sampled atoms match,
 * it falls back to first-neighbor distances and reports a warning. Free surfaces (non-periodic directions) produce spurious
 * voids, so the modifier is meant for periodic bulk crystals. A domain guard (also from mlvac.py) turns the
 * status into a warning when the cell is not fully periodic, when the lattice constant implied by the cell
 * volume differs from a0 by 2 % or more, or when fewer than 80 % of the atoms have the first-neighbor
 * coordination of the assumed lattice.
 */
class KINK_PARTICLES_EXPORT DelaunayVacancyModifier : public Modifier
{
    /// Give this modifier class its own metaclass.
    class DelaunayVacancyModifierClass : public Modifier::OOMetaClass
    {
    public:

        /// Inherit constructor from base metaclass.
        using Modifier::OOMetaClass::OOMetaClass;

        /// Asks the metaclass whether the modifier can be applied to the given input data.
        virtual bool isApplicableTo(const DataCollection& input) const override;
    };

    KINK_CLASS_META(DelaunayVacancyModifier, DelaunayVacancyModifierClass)

public:

    /// The crystal lattice that the local lattice fit assumes.
    enum LatticeType {
        BCC,
        FCC
    };
    Q_ENUM(LatticeType);

    /// Is called by the pipeline system before a new modifier evaluation begins.
    virtual void preevaluateModifier(const ModifierEvaluationRequest& request, PipelineEvaluationResult::EvaluationTypes& evaluationTypes, TimeInterval& validityInterval) const override;

    /// Modifies the input data.
    virtual Future<PipelineFlowState> evaluateModifier(const ModifierEvaluationRequest& request, PipelineFlowState&& state) override;

    /// Indicates that a preliminary viewport update will be performed immediately after this modifier
    /// has computed new results.
    virtual bool shouldRefreshViewportsAfterEvaluation() override { return true; }

    void initializeObject(ObjectInitializationFlags flags);
    virtual void replaceVisualElement(DataVis* visElement, const std::function<OORef<DataVis>(const QString&)>& getReplacement) override;

protected:
    void loadFromStreamComplete(ObjectLoadStream& stream) override;

private:
    void initializeSbaVis(ObjectInitializationFlags flags);

    /// The crystal lattice of the material.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(LatticeType{BCC}, lattice, setLattice, PROPERTY_FIELD_MEMORIZE);

    /// The lattice constant a0 in simulation length units. 0 = estimate from the current frame.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(FloatType{0}, latticeConstant, setLatticeConstant, PROPERTY_FIELD_MEMORIZE);

    /// Site Balance Analysis. The value here is that of scenes saved without this field, which retain the classic method.
    /// initializeObject() turns it on in new modifiers.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{false}, useMLVacV4, setUseMLVacV4);
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, verifyWithDelaunay, setVerifyWithDelaunay);

    /// Display the sites that may be vacancies or free volume in a crystal that flowed. They are never counted.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, showDoubtfulSites, setShowDoubtfulSites);

    /// Optional diagnostic layers around one vacancy, numbered in detector output order.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{false}, showV4Bonds, setShowV4Bonds);
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{false}, showV4Predictions, setShowV4Predictions);
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{false}, showV4Assignments, setShowV4Assignments);
    DECLARE_MODIFIABLE_PROPERTY_FIELD(int{1}, v4Focus, setV4Focus);

    /// Separate divacancies and vacancy clusters by fitting a local lattice around each group of voids.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{true}, refineWithLocalLattice, setRefineWithLocalLattice, PROPERTY_FIELD_MEMORIZE);

    /// Replace the particles with fitted vacancy sites or, without the fit, Delaunay void centers.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{true}, outputVacancySites, setOutputVacancySites, PROPERTY_FIELD_MEMORIZE);

    /// Outputs the triangular faces of the primary Delaunay tetrahedra as a surface mesh.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{false}, showDelaunayMesh, setShowDelaunayMesh, PROPERTY_FIELD_MEMORIZE);

    /// Outputs small marker particles at circumcenters passing the vacancy-void radius threshold.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(bool{false}, showVoidCenters, setShowVoidCenters, PROPERTY_FIELD_MEMORIZE);

    /// Radius of the circumcenter marker particles in simulation length units.
    DECLARE_MODIFIABLE_PROPERTY_FIELD_FLAGS(FloatType{0.25}, voidCenterMarkerRadius, setVoidCenterMarkerRadius, PROPERTY_FIELD_MEMORIZE);

    DECLARE_MODIFIABLE_REFERENCE_FIELD_FLAGS(OORef<ParticlesVis>, doubtfulSitesVis, setDoubtfulSitesVis, PROPERTY_FIELD_DONT_PROPAGATE_MESSAGES | PROPERTY_FIELD_OPEN_SUBEDITOR);
    DECLARE_MODIFIABLE_REFERENCE_FIELD_FLAGS(OORef<ParticlesVis>, v4MarkersVis, setV4MarkersVis, PROPERTY_FIELD_DONT_PROPAGATE_MESSAGES | PROPERTY_FIELD_OPEN_SUBEDITOR);
    DECLARE_MODIFIABLE_REFERENCE_FIELD_FLAGS(OORef<BondsVis>, v4LinksVis, setV4LinksVis, PROPERTY_FIELD_DONT_PROPAGATE_MESSAGES | PROPERTY_FIELD_OPEN_SUBEDITOR);
    DECLARE_MODIFIABLE_REFERENCE_FIELD_FLAGS(OORef<SurfaceMeshVis>, delaunayMeshVis, setDelaunayMeshVis, PROPERTY_FIELD_DONT_PROPAGATE_MESSAGES | PROPERTY_FIELD_MEMORIZE | PROPERTY_FIELD_OPEN_SUBEDITOR);
    DECLARE_MODIFIABLE_REFERENCE_FIELD_FLAGS(OORef<ParticlesVis>, voidCentersVis, setVoidCentersVis, PROPERTY_FIELD_DONT_PROPAGATE_MESSAGES | PROPERTY_FIELD_MEMORIZE | PROPERTY_FIELD_OPEN_SUBEDITOR);
};

}   // End of namespace
