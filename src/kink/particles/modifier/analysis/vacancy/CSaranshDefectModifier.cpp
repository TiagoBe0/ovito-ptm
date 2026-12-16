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

#include <kink/particles/Particles.h>
#include <kink/particles/objects/Particles.h>
#include <kink/stdobj/simcell/SimulationCell.h>
#include <kink/stdobj/table/DataTable.h>
#include <kink/core/dataset/pipeline/ModificationNode.h>
#include <kink/core/utilities/units/UnitsManager.h>
#include "CSaranshDefectModifier.h"
#include "CSaranshCore.h"

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(CSaranshDefectModifier);
KINK_CLASSINFO(CSaranshDefectModifier, "DisplayName", "Defect analysis (CSaransh)");
KINK_CLASSINFO(CSaranshDefectModifier, "Description", "Find vacancies and interstitials in a BCC crystal without a reference configuration, with the lattice walk of CSaransh.");
KINK_CLASSINFO(CSaranshDefectModifier, "ModifierCategory", "Analysis");
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, latticeConstant);
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, thresholdFactor);
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, ignoreBoundaryDefects);
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, addThresholdDefects);
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, safeRunChecks);
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, filterZeroSizeClusters);
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, outputDefects);
DEFINE_PROPERTY_FIELD(CSaranshDefectModifier, faithfulToCSaransh);
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, latticeConstant, "Lattice constant (BCC)");
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, thresholdFactor, "Displacement threshold (× a0)");
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, ignoreBoundaryDefects, "Ignore defects at the boundary");
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, addThresholdDefects, "Add pairs for displaced atoms");
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, safeRunChecks, "Reject frames with anomalous defect counts");
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, filterZeroSizeClusters, "Drop fully recombined clusters");
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, outputDefects, "Output defects");
SET_PROPERTY_FIELD_LABEL(CSaranshDefectModifier, faithfulToCSaransh, "Faithful to csaransh-pp (uncorrected)");
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(CSaranshDefectModifier, latticeConstant, WorldParameterUnit, 0);
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(CSaranshDefectModifier, thresholdFactor, FloatParameterUnit, 0);

/******************************************************************************
* Asks the modifier whether it can be applied to the given input data.
******************************************************************************/
bool CSaranshDefectModifier::OOMetaClass::isApplicableTo(const DataCollection& input) const
{
    return input.containsObject<Particles>();
}

/******************************************************************************
* Is called by the pipeline system before a new modifier evaluation begins.
******************************************************************************/
void CSaranshDefectModifier::preevaluateModifier(const ModifierEvaluationRequest& request, PipelineEvaluationResult::EvaluationTypes& evaluationTypes, TimeInterval& validityInterval) const
{
    // Indicate that we will do different computations depending on whether the pipeline is evaluated in interactive mode or not.
    if(request.interactiveMode())
        evaluationTypes = PipelineEvaluationResult::EvaluationType::Interactive;
    else
        evaluationTypes = PipelineEvaluationResult::EvaluationType::Noninteractive;
}

/******************************************************************************
* Modifies the input data.
******************************************************************************/
Future<PipelineFlowState> CSaranshDefectModifier::evaluateModifier(const ModifierEvaluationRequest& request, PipelineFlowState&& state)
{
    // Get input data.
    Particles* particles = state.expectMutableObject<Particles>();
    particles->verifyIntegrity();
    if(!(latticeConstant() > 0) || !std::isfinite(latticeConstant()))
        throw Exception(tr("Please set the lattice constant of the BCC crystal."));
    if(!(thresholdFactor() >= 0) || !std::isfinite(thresholdFactor()))
        throw Exception(tr("The displacement threshold must not be negative."));

    // In interactive mode, do not perform a real computation. Instead, reuse old results if available in the pipeline cache.
    if(request.interactiveMode()) {
        if(PipelineFlowState cachedState = request.modificationNode()->getCachedPipelineNodeOutput(request.time(), true)) {
            if(outputDefects()) {
                if(const Particles* cachedParticles = cachedState.getObject<Particles>())
                    state.replaceObject(particles, cachedParticles);
            }
            if(const DataTable* cachedTable = cachedState.getObjectBy<DataTable>(request.modificationNode(), QStringLiteral("csaransh-clusters")))
                state.addObject(cachedTable);
            state.adoptAttributesFrom(cachedState, request.modificationNode());
        }
        return std::move(state);
    }

    const Property* posProperty = particles->expectProperty(Particles::PositionProperty);
    const SimulationCell* simCell = state.getObject<SimulationCell>();
    CSaransh::Config config;
    config.thresholdFactor = thresholdFactor();
    config.ignoreBoundaryDefects = ignoreBoundaryDefects();
    config.addThresholdDefects = addThresholdDefects();
    config.safeRunChecks = safeRunChecks();
    config.filterZeroSizeClusters = filterZeroSizeClusters();
    config.faithfulToOriginal = faithfulToCSaransh();

    // Perform the calculation in a separate thread.
    return asyncLaunch([
            state = std::move(state),
            particles,
            posProperty,
            simCell,
            config,
            a0 = (double)latticeConstant(),
            outputDefects = outputDefects(),
            createdByNode = request.modificationNodeWeak()]() mutable
    {
        TaskProgress progress(this_task::ui());
        progress.setText(tr("Detecting defects (CSaransh)"));
        config.checkCanceled = [] { this_task::throwIfCanceled(); };

        // The method needs the cubic axes along x, y, z and positions inside the crystal; it does not wrap them.
        QStringList inputProblems;
        if(simCell && !simCell->isAxisAligned())
            inputProblems << tr("the simulation cell is not orthogonal and axis-aligned, but the BCC lattice is fitted along x, y and z");

        std::vector<CSaransh::Coords> atoms;
        {
            BufferReadAccess<Point3> positions(posProperty);
            atoms.reserve(positions.size());
            size_t outside = 0;
            for(const Point3& p : positions) {
                atoms.push_back({(double)p.x(), (double)p.y(), (double)p.z()});
                if(simCell) {
                    const Point3 r = simCell->absoluteToReduced(p);
                    if(r.x() < -0.01 || r.x() > 1.01 || r.y() < -0.01 || r.y() > 1.01 || r.z() < -0.01 || r.z() > 1.01)
                        outside++;
                }
            }
            if(outside)
                inputProblems << tr("%1 atoms lie outside the simulation cell (unwrapped coordinates?); every atom out of place adds false defects").arg(outside);
        }
        CSaransh::Result result = CSaransh::findDefects(atoms, a0, config);
        this_task::throwIfCanceled();
        if(result.error != CSaransh::Error::None)
            throw Exception(tr("CSaransh rejected the frame: %1").arg(QString::fromStdString(CSaransh::errorText(result.error))));

        qlonglong survivingVacancies = 0;
        for(const auto& d : result.defects)
            if(std::get<3>(d) && !std::get<1>(d)) survivingVacancies++;
        const qlonglong survivingInterstitials = result.nDefects;

        if(outputDefects) {
            const size_t n = result.defects.size();
            DataOORef<Particles> defects = DataOORef<Particles>::create();
            defects->setElementCount(n);
            BufferWriteAccess<Point3, access_mode::discard_write> posAcc = defects->createProperty(Particles::PositionProperty);
            BufferWriteAccess<int32_t, access_mode::discard_write> interAcc = defects->createProperty(DataBuffer::Uninitialized, QStringLiteral("Interstitial"), Property::Int32);
            BufferWriteAccess<int32_t, access_mode::discard_write> survAcc = defects->createProperty(DataBuffer::Uninitialized, QStringLiteral("Surviving"), Property::Int32);
            BufferWriteAccess<int64_t, access_mode::discard_write> clusterAcc = defects->createProperty(Particles::ClusterProperty);
            BufferWriteAccess<ColorG, access_mode::discard_write> colorAcc = defects->createProperty(Particles::ColorProperty);
            for(size_t i = 0; i < n; i++) {
                const auto& d = result.defects[i];
                const auto& c = std::get<0>(d);
                posAcc[i] = Point3(c[0], c[1], c[2]);
                interAcc[i] = std::get<1>(d);
                survAcc[i] = std::get<3>(d);
                clusterAcc[i] = std::get<2>(d);
                // Surviving vacancies red, surviving interstitials blue, recombined defects pale.
                const ColorG base = std::get<1>(d) ? ColorG(0.2, 0.4, 1.0) : ColorG(1.0, 0.2, 0.2);
                const GraphicsFloatType f = std::get<3>(d) ? 1 : 0.35;
                colorAcc[i] = ColorG(base.r() * f + (1 - f) * 0.9, base.g() * f + (1 - f) * 0.9, base.b() * f + (1 - f) * 0.9);
            }
            posAcc.reset(); interAcc.reset(); survAcc.reset(); clusterAcc.reset(); colorAcc.reset();
            state.replaceObject(particles, defects);
        }

        // One row per cluster with a non-zero id.
        DataTable* table = state.createObject<DataTable>(QStringLiteral("csaransh-clusters"), createdByNode, DataTable::None, tr("CSaransh defect clusters"));
        table->setElementCount(result.clusters.size());
        {
            BufferWriteAccess<int64_t, access_mode::discard_write> idAcc(table->createProperty(DataBuffer::Uninitialized, QStringLiteral("Cluster"), Property::Int64));
            BufferWriteAccess<int32_t, access_mode::discard_write> netAcc(table->createProperty(DataBuffer::Uninitialized, QStringLiteral("Net Size"), Property::Int32));
            BufferWriteAccess<int32_t, access_mode::discard_write> allAcc(table->createProperty(DataBuffer::Uninitialized, QStringLiteral("Defects"), Property::Int32));
            size_t row = 0;
            for(const auto& [id, size] : result.clusters) {
                idAcc[row] = id;
                netAcc[row] = size.surviving;
                allAcc[row] = size.all;
                row++;
            }
        }

        state.addAttribute(QStringLiteral("CSaransh.vacancy_count"), QVariant::fromValue(survivingVacancies), createdByNode);
        state.addAttribute(QStringLiteral("CSaransh.interstitial_count"), QVariant::fromValue(survivingInterstitials), createdByNode);
        state.addAttribute(QStringLiteral("CSaransh.defect_count"), QVariant::fromValue<qlonglong>(result.defects.size()), createdByNode);
        state.addAttribute(QStringLiteral("CSaransh.cluster_count"), QVariant::fromValue<qlonglong>(result.clusters.size()), createdByNode);
        state.addAttribute(QStringLiteral("CSaransh.max_cluster_size_I"), QVariant::fromValue(result.maxClusterSizeI), createdByNode);
        state.addAttribute(QStringLiteral("CSaransh.max_cluster_size_V"), QVariant::fromValue(result.maxClusterSizeV), createdByNode);
        state.addAttribute(QStringLiteral("CSaransh.in_cluster_I"), QVariant::fromValue(result.inClusterFractionI), createdByNode);
        state.addAttribute(QStringLiteral("CSaransh.in_cluster_V"), QVariant::fromValue(result.inClusterFractionV), createdByNode);

        QString statusText = tr("Found %1 vacancies and %2 interstitials (surviving) in %3 clusters").arg(survivingVacancies).arg(survivingInterstitials).arg(result.clusters.size());
        for(const QString& problem : inputProblems)
            result.warnings.push_back(tr("Check the input: %1.").arg(problem).toStdString());
        if(result.warnings.empty()) {
            state.setStatus(PipelineStatus(PipelineStatus::Success, statusText));
        }
        else {
            for(const std::string& w : result.warnings)
                statusText += QStringLiteral("\n") + QString::fromStdString(w);
            state.setStatus(PipelineStatus(PipelineStatus::Warning, statusText));
        }
        return std::move(state);
    });
}

}   // End of namespace
