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

#include <ovito/particles/Particles.h>
#include <ovito/particles/objects/Particles.h>
#include <ovito/particles/util/CutoffNeighborFinder.h>
#include <ovito/stdobj/simcell/SimulationCell.h>
#include <ovito/stdobj/table/DataTable.h>
#include <ovito/core/dataset/pipeline/ModificationNode.h>
#include <ovito/core/utilities/concurrent/ParallelFor.h>
#include <ovito/core/utilities/units/UnitsManager.h>
#include "IdentifyAmorphousRegionsModifier.h"
#include <array>
#include <complex>
#include <deque>
#include <numbers>

namespace Ovito {

IMPLEMENT_CREATABLE_OVITO_CLASS(IdentifyAmorphousRegionsModifier);
OVITO_CLASSINFO(IdentifyAmorphousRegionsModifier, "DisplayName", "Identify amorphous regions");
OVITO_CLASSINFO(IdentifyAmorphousRegionsModifier, "Description", "Tell amorphous regions apart from crystal defects in a single snapshot.");
OVITO_CLASSINFO(IdentifyAmorphousRegionsModifier, "ModifierCategory", "Structure identification");
DEFINE_PROPERTY_FIELD(IdentifyAmorphousRegionsModifier, cutoff);
DEFINE_PROPERTY_FIELD(IdentifyAmorphousRegionsModifier, connectionThreshold);
DEFINE_PROPERTY_FIELD(IdentifyAmorphousRegionsModifier, minConnectedBonds);
DEFINE_PROPERTY_FIELD(IdentifyAmorphousRegionsModifier, minDepth);
DEFINE_PROPERTY_FIELD(IdentifyAmorphousRegionsModifier, minRegionSize);
DEFINE_PROPERTY_FIELD(IdentifyAmorphousRegionsModifier, minCoordination);
SET_PROPERTY_FIELD_LABEL(IdentifyAmorphousRegionsModifier, cutoff, "Neighbor cutoff");
SET_PROPERTY_FIELD_LABEL(IdentifyAmorphousRegionsModifier, connectionThreshold, "Connection threshold");
SET_PROPERTY_FIELD_LABEL(IdentifyAmorphousRegionsModifier, minConnectedBonds, "Min. connected bonds (crystalline)");
SET_PROPERTY_FIELD_LABEL(IdentifyAmorphousRegionsModifier, minDepth, "Min. depth (hops)");
SET_PROPERTY_FIELD_LABEL(IdentifyAmorphousRegionsModifier, minRegionSize, "Min. region size");
SET_PROPERTY_FIELD_LABEL(IdentifyAmorphousRegionsModifier, minCoordination, "Min. coordination (surface)");
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(IdentifyAmorphousRegionsModifier, cutoff, WorldParameterUnit, 0);
SET_PROPERTY_FIELD_UNITS_AND_RANGE(IdentifyAmorphousRegionsModifier, connectionThreshold, FloatParameterUnit, -1, 1);
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(IdentifyAmorphousRegionsModifier, minConnectedBonds, IntegerParameterUnit, 0);
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(IdentifyAmorphousRegionsModifier, minDepth, IntegerParameterUnit, 1);
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(IdentifyAmorphousRegionsModifier, minRegionSize, IntegerParameterUnit, 1);
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(IdentifyAmorphousRegionsModifier, minCoordination, IntegerParameterUnit, 0);

namespace {

/// Stored per particle: q_lm for m = 0..l, first l = 4 (5 values), then l = 6 (7 values). The m < 0 terms follow from
/// Y_l,-m = (-1)^m Y_lm*, so they contribute the same as m > 0 to every norm and real product.
constexpr int HarmonicsPerParticle = 5 + 7;

/// Ratio of gyration radii below which a defect region is linear (r2 / r1) or planar (r3 / r2).
constexpr double ShapeRatio = 0.3;

/// Names of the per-particle output properties besides the structure type and the coordination.
const QString DepthPropertyName = QStringLiteral("Disorder Depth");
const QString RegionPropertyName = QStringLiteral("Amorphous Region");
const std::array<QString, 5> FeaturePropertyNames = {
    QStringLiteral("q4"), QStringLiteral("q6"), QStringLiteral("Averaged q4"), QStringLiteral("Averaged q6"), QStringLiteral("Connected Bonds") };
const QString RegionTableName = QStringLiteral("amorphous-regions");

/// Adds Y_lm(delta) for l = 4 and 6, m = 0..l, to q (layout above). Orthonormal harmonics with the Condon-Shortley phase.
void addSphericalHarmonics(const Vector3& delta, std::complex<double>* q)
{
    const double r = std::sqrt(delta.x() * delta.x() + delta.y() * delta.y() + delta.z() * delta.z());
    if(r == 0)
        return;
    const double x = delta.z() / r;                                         // cos(theta)
    const double rho = std::sqrt(delta.x() * delta.x() + delta.y() * delta.y());
    // exp(i phi); on the z axis only m = 0 survives (P_l^m(+-1) = 0 for m > 0), so any phase will do.
    const std::complex<double> phase = (rho > 0) ? std::complex<double>(delta.x() / rho, delta.y() / rho) : std::complex<double>(1, 0);
    const double sinTheta = std::sqrt(std::max(0.0, 1 - x * x));

    int offset = 0;
    for(int l : {4, 6}) {
        std::complex<double> phaseM(1, 0);
        double pmm = 1;                                                     // P_m^m = (-1)^m (2m-1)!! sin^m(theta)
        double factorialRatio = 1;                                          // (l-m)! / (l+m)!
        for(int m = 0; m <= l; m++) {
            if(m > 0) {
                pmm *= -(2 * m - 1) * sinTheta;
                phaseM *= phase;
                factorialRatio /= double(l + m) * (l - m + 1);
            }
            // Upward recurrence in l: P_{m+1}^m = x (2m+1) P_m^m, P_k^m = ((2k-1) x P_{k-1}^m - (k+m-1) P_{k-2}^m) / (k-m).
            double plm = pmm;
            if(l > m) {
                double prev = pmm;
                double cur = x * (2 * m + 1) * pmm;
                for(int k = m + 2; k <= l; k++) {
                    const double next = ((2 * k - 1) * x * cur - (k + m - 1) * prev) / (k - m);
                    prev = cur;
                    cur = next;
                }
                plm = cur;
            }
            const double norm = std::sqrt((2 * l + 1) / (4 * std::numbers::pi) * factorialRatio);
            q[offset + m] += norm * plm * phaseM;
        }
        offset += l + 1;
    }
}

/// Re(sum over m = -l..l of a_lm b_lm*), from the m >= 0 values.
double harmonicsDot(const std::complex<double>* a, const std::complex<double>* b, int l)
{
    double sum = (a[0] * std::conj(b[0])).real();
    for(int m = 1; m <= l; m++)
        sum += 2 * (a[m] * std::conj(b[m])).real();
    return sum;
}

/// q_l = sqrt(4 pi / (2l+1) sum_m |q_lm|^2).
FloatType orderParameter(const std::complex<double>* q, int l)
{
    return static_cast<FloatType>(std::sqrt(std::max(0.0, 4 * std::numbers::pi / (2 * l + 1) * harmonicsDot(q, q, l))));
}

/// Eigenvalues of a symmetric 3x3 matrix in descending order (closed form, Smith, Commun. ACM 4, 168 (1961)).
std::array<double, 3> symmetricEigenvalues(const std::array<std::array<double, 3>, 3>& a)
{
    const double p1 = a[0][1] * a[0][1] + a[0][2] * a[0][2] + a[1][2] * a[1][2];
    const double trace = a[0][0] + a[1][1] + a[2][2];
    if(p1 == 0) {
        std::array<double, 3> e = {a[0][0], a[1][1], a[2][2]};
        std::ranges::sort(e, std::greater<>());
        return e;
    }
    const double q = trace / 3;
    const double p2 = (a[0][0] - q) * (a[0][0] - q) + (a[1][1] - q) * (a[1][1] - q) + (a[2][2] - q) * (a[2][2] - q) + 2 * p1;
    const double p = std::sqrt(p2 / 6);
    std::array<std::array<double, 3>, 3> b;
    for(int i = 0; i < 3; i++)
        for(int j = 0; j < 3; j++)
            b[i][j] = (a[i][j] - (i == j ? q : 0)) / p;
    const double detB = b[0][0] * (b[1][1] * b[2][2] - b[1][2] * b[2][1])
                      - b[0][1] * (b[1][0] * b[2][2] - b[1][2] * b[2][0])
                      + b[0][2] * (b[1][0] * b[2][1] - b[1][1] * b[2][0]);
    const double phi = std::acos(std::clamp(detB / 2, -1.0, 1.0)) / 3;
    const double e1 = q + 2 * p * std::cos(phi);
    const double e3 = q + 2 * p * std::cos(phi + 2 * std::numbers::pi / 3);
    return {e1, trace - e1 - e3, e3};
}

/// Parameters of one evaluation.
struct Parameters {
    FloatType cutoff;
    double threshold;
    int minConnectedBonds;
    int minDepth;
    size_t minRegionSize;
    int minCoordination;
};

class AmorphousRegionsAlgorithm : public StructureIdentificationModifier::Algorithm
{
public:

    AmorphousRegionsAlgorithm(PropertyPtr structures, const Parameters& params) : Algorithm(std::move(structures)), _params(params) {}

    virtual void identifyStructures(const Particles* particles, const SimulationCell* simulationCell, const Property* selection) override;

    virtual std::vector<int64_t> computeStructureStatistics(const Property* structures, PipelineFlowState& state, const OOWeakRef<const PipelineNode>& createdByNode, const std::any& modifierParameters) const override;

private:

    /// Statistics of one amorphous region.
    struct Region {
        int64_t size = 0;
        int64_t coreSize = 0;
        int32_t maxDepth = 0;           ///< -1 if the region contains a particle without a reachable crystalline particle.
        Vector3 gyrationRadii = Vector3::Zero();
        FloatType meanAveragedQ6 = 0;
        FloatType meanConnectedBonds = 0;
    };

    const Parameters _params;
    PropertyPtr _coordination;
    std::array<PropertyPtr, 5> _features;   ///< In the order of FeaturePropertyNames.
    PropertyPtr _depth;
    PropertyPtr _region;
    std::vector<Region> _regions;
    int64_t _analyzedCount = 0;
    int64_t _amorphousCount = 0;
    int32_t _maxDepth = -1;     ///< -1 if no analyzed particle reaches a crystalline one.
};

void AmorphousRegionsAlgorithm::identifyStructures(const Particles* particles, const SimulationCell* cell, const Property* selection)
{
    if(!cell)
        throw Exception(IdentifyAmorphousRegionsModifier::tr("Identifying amorphous regions requires a simulation cell."));
    if(cell->is2D())
        throw Exception(IdentifyAmorphousRegionsModifier::tr("Identifying amorphous regions is only implemented for three-dimensional systems."));

    TaskProgress progress(this_task::ui());
    progress.setText(IdentifyAmorphousRegionsModifier::tr("Identifying amorphous regions"));

    const size_t count = particles->elementCount();
    const ConstPropertyPtr positions = particles->expectProperty(Particles::PositionProperty);
    // Unselected particles are not neighbors of anybody.
    CutoffNeighborFinder neighFinder(_params.cutoff, positions, cell, selection);
    BufferReadAccess<SelectionIntType> selectionAcc(selection);
    auto included = [&](size_t i) { return !selectionAcc || selectionAcc[i]; };

    // Order features. Each iteration writes only the slots of its own particle.
    std::vector<std::complex<double>> qlm(count * HarmonicsPerParticle);
    std::vector<int32_t> coordination(count, 0);
    parallelFor(count, 1024, progress, [&](size_t i) {
        if(!included(i))
            return;
        std::complex<double>* q = &qlm[i * HarmonicsPerParticle];
        int n = 0;
        for(CutoffNeighborFinder::Query query(neighFinder, i); !query.atEnd(); query.next()) {
            addSphericalHarmonics(query.delta(), q);
            n++;
        }
        coordination[i] = n;
        if(n != 0) {
            for(int k = 0; k < HarmonicsPerParticle; k++)
                q[k] /= n;
        }
    });

    _coordination = Particles::OOClass().createStandardProperty(DataBuffer::Initialized, count, Particles::CoordinationProperty);
    for(size_t f = 0; f < _features.size(); f++) {
        const int dataType = (f == 4) ? Property::Int32 : Property::FloatDefault;
        _features[f] = Particles::OOClass().createUserProperty(DataBuffer::Initialized, count, dataType, 1, FeaturePropertyNames[f]);
    }
    std::vector<int32_t> connected(count, 0);
    {
        BufferWriteAccess<int32_t, access_mode::read_write> coordinationOut(_coordination);
        BufferWriteAccess<FloatType, access_mode::read_write> q4Out(_features[0]);
        BufferWriteAccess<FloatType, access_mode::read_write> q6Out(_features[1]);
        BufferWriteAccess<FloatType, access_mode::read_write> q4AvgOut(_features[2]);
        BufferWriteAccess<FloatType, access_mode::read_write> q6AvgOut(_features[3]);
        BufferWriteAccess<int32_t, access_mode::read_write> connectedOut(_features[4]);
        // Reads the q_lm of the neighbors, which the previous loop has completed.
        parallelFor(count, 1024, progress, [&](size_t i) {
            if(!included(i))
                return;
            const std::complex<double>* qi = &qlm[i * HarmonicsPerParticle];
            std::array<std::complex<double>, HarmonicsPerParticle> qavg;
            std::copy(qi, qi + HarmonicsPerParticle, qavg.begin());
            const double normI = std::sqrt(harmonicsDot(qi + 5, qi + 5, 6));
            int nconnected = 0;
            for(CutoffNeighborFinder::Query query(neighFinder, i); !query.atEnd(); query.next()) {
                const std::complex<double>* qj = &qlm[query.current() * HarmonicsPerParticle];
                for(int k = 0; k < HarmonicsPerParticle; k++)
                    qavg[k] += qj[k];
                // Particles without neighbors have q6 = 0 and are never connected.
                const double normJ = std::sqrt(harmonicsDot(qj + 5, qj + 5, 6));
                if(normI > 0 && normJ > 0 && harmonicsDot(qi + 5, qj + 5, 6) > _params.threshold * normI * normJ)
                    nconnected++;
            }
            for(auto& v : qavg)
                v /= coordination[i] + 1;
            coordinationOut[i] = coordination[i];
            q4Out[i] = orderParameter(qi, 4);
            q6Out[i] = orderParameter(qi + 5, 6);
            q4AvgOut[i] = orderParameter(qavg.data(), 4);
            q6AvgOut[i] = orderParameter(qavg.data() + 5, 6);
            connectedOut[i] = nconnected;
            connected[i] = nconnected;
        });
    }

    // Crystalline and disordered particles; unselected particles are neither.
    std::vector<char> crystalline(count, 0), disordered(count, 0);
    for(size_t i = 0; i < count; i++) {
        if(!included(i))
            continue;
        _analyzedCount++;
        (connected[i] >= _params.minConnectedBonds ? crystalline : disordered)[i] = 1;
    }

    // Calls visit(j, delta) for every neighbor j of particle i.
    auto forEachNeighbor = [&](size_t i, auto&& visit) {
        for(CutoffNeighborFinder::Query query(neighFinder, i); !query.atEnd(); query.next())
            visit(query.current(), query.delta());
    };

    // Depth: multi-source BFS from the crystalline particles through all analyzed particles.
    std::vector<int32_t> depth(count, -1);
    {
        std::deque<size_t> queue;
        for(size_t i = 0; i < count; i++) {
            if(crystalline[i]) {
                depth[i] = 0;
                queue.push_back(i);
            }
        }
        while(!queue.empty()) {
            const size_t i = queue.front();
            queue.pop_front();
            forEachNeighbor(i, [&](size_t j, const Vector3&) {
                if(depth[j] < 0) {
                    depth[j] = depth[i] + 1;
                    queue.push_back(j);
                }
            });
        }
        this_task::throwIfCanceled();
    }

    // A core site's neighbor vectors must span a volume even when no crystalline site is reachable.
    // Compare RMS extents along the widest and narrowest principal axes, before growing the core.
    auto hasVolumetricShell = [&](size_t i) {
        if(coordination[i] < 3)
            return false;
        std::array<std::array<double, 3>, 3> moment = {};
        forEachNeighbor(i, [&](size_t, const Vector3& delta) {
            for(int a = 0; a < 3; a++)
                for(int b = a; b < 3; b++)
                    moment[a][b] += double(delta[a]) * delta[b];
        });
        moment[1][0] = moment[0][1];
        moment[2][0] = moment[0][2];
        moment[2][1] = moment[1][2];
        const auto e = symmetricEigenvalues(moment);
        return e[2] > ShapeRatio * ShapeRatio * e[0];
    };

    // Morphological opening: grow volumetric core sites by minDepth hops through disordered particles.
    std::vector<int32_t> hops(count, -1);
    {
        std::deque<size_t> queue;
        for(size_t i = 0; i < count; i++) {
            if(disordered[i] && (depth[i] >= _params.minDepth || depth[i] < 0) && hasVolumetricShell(i)) {
                hops[i] = 0;
                queue.push_back(i);
            }
        }
        while(!queue.empty()) {
            const size_t i = queue.front();
            queue.pop_front();
            if(hops[i] == _params.minDepth)
                continue;
            forEachNeighbor(i, [&](size_t j, const Vector3&) {
                if(disordered[j] && hops[j] < 0) {
                    hops[j] = hops[i] + 1;
                    queue.push_back(j);
                }
            });
        }
        this_task::throwIfCanceled();
    }

    // Connected components of a particle subset, seeded in ascending index order.
    auto components = [&](const std::vector<char>& members) {
        std::vector<std::vector<size_t>> comps;
        std::vector<char> seen(count, 0);
        for(size_t s = 0; s < count; s++) {
            if(!members[s] || seen[s])
                continue;
            seen[s] = 1;
            std::vector<size_t> comp;
            std::deque<size_t> queue{s};
            while(!queue.empty()) {
                const size_t i = queue.front();
                queue.pop_front();
                comp.push_back(i);
                forEachNeighbor(i, [&](size_t j, const Vector3&) {
                    if(members[j] && !seen[j]) {
                        seen[j] = 1;
                        queue.push_back(j);
                    }
                });
            }
            comps.push_back(std::move(comp));
        }
        return comps;
    };

    // Gyration radii (descending) of a component, unwrapping positions along a BFS tree from its first particle.
    std::vector<Vector3> unwrapped(count);
    std::vector<char> placed(count, 0);
    auto gyrationRadii = [&](const std::vector<size_t>& comp, const std::vector<char>& members) {
        placed[comp.front()] = 1;
        unwrapped[comp.front()] = Vector3::Zero();
        std::deque<size_t> queue{comp.front()};
        while(!queue.empty()) {
            const size_t i = queue.front();
            queue.pop_front();
            forEachNeighbor(i, [&](size_t j, const Vector3& delta) {
                if(members[j] && !placed[j]) {
                    placed[j] = 1;
                    unwrapped[j] = unwrapped[i] + delta;
                    queue.push_back(j);
                }
            });
        }
        std::array<double, 3> mean = {0, 0, 0};
        for(size_t i : comp)
            for(int d = 0; d < 3; d++)
                mean[d] += unwrapped[i][d];
        for(double& m : mean)
            m /= comp.size();
        std::array<std::array<double, 3>, 3> tensor = {};
        for(size_t i : comp)
            for(int a = 0; a < 3; a++)
                for(int b = 0; b < 3; b++)
                    tensor[a][b] += (unwrapped[i][a] - mean[a]) * (unwrapped[i][b] - mean[b]);
        for(auto& row : tensor)
            for(double& v : row)
                v /= comp.size();
        const std::array<double, 3> e = symmetricEigenvalues(tensor);
        return Vector3(std::sqrt(std::max(0.0, e[0])), std::sqrt(std::max(0.0, e[1])), std::sqrt(std::max(0.0, e[2])));
    };

    std::vector<int32_t> stype(count, IdentifyAmorphousRegionsModifier::OTHER);
    std::vector<int32_t> region(count, 0);
    for(size_t i = 0; i < count; i++)
        if(included(i))
            stype[i] = IdentifyAmorphousRegionsModifier::CRYSTALLINE;

    // Amorphous regions.
    {
        BufferReadAccess<FloatType> q6Avg(_features[3]);
        std::vector<char> candidates(count);
        for(size_t i = 0; i < count; i++)
            candidates[i] = hops[i] >= 0;
        for(const auto& comp : components(candidates)) {
            if(comp.size() < _params.minRegionSize)
                continue;
            Region r;
            r.size = comp.size();
            r.gyrationRadii = gyrationRadii(comp, candidates);
            for(size_t i : comp) {
                stype[i] = IdentifyAmorphousRegionsModifier::AMORPHOUS;
                region[i] = _regions.size() + 1;
                if(hops[i] == 0)
                    r.coreSize++;
                if(r.maxDepth >= 0)
                    r.maxDepth = (depth[i] < 0) ? -1 : std::max(r.maxDepth, depth[i]);
                r.meanAveragedQ6 += q6Avg[i];
                r.meanConnectedBonds += connected[i];
            }
            r.meanAveragedQ6 /= comp.size();
            r.meanConnectedBonds /= comp.size();
            _amorphousCount += comp.size();
            _regions.push_back(r);
        }
    }
    this_task::throwIfCanceled();

    // Defect regions: the remaining disordered particles.
    {
        std::vector<char> rest(count);
        for(size_t i = 0; i < count; i++)
            rest[i] = disordered[i] && stype[i] != IdentifyAmorphousRegionsModifier::AMORPHOUS;
        for(const auto& comp : components(rest)) {
            int32_t type = IdentifyAmorphousRegionsModifier::POINT_DEFECT;
            if(comp.size() >= _params.minRegionSize) {
                const Vector3 r = gyrationRadii(comp, rest);
                if(r[1] < ShapeRatio * r[0])
                    type = IdentifyAmorphousRegionsModifier::LINEAR_DEFECT;
                else if(r[2] < ShapeRatio * r[1])
                    type = IdentifyAmorphousRegionsModifier::PLANAR_DEFECT;
            }
            for(size_t i : comp)
                stype[i] = type;
        }
    }

    // Under-coordinated crystalline particles.
    for(size_t i = 0; i < count; i++)
        if(crystalline[i] && coordination[i] < _params.minCoordination)
            stype[i] = IdentifyAmorphousRegionsModifier::SURFACE;

    for(size_t i = 0; i < count; i++)
        if(included(i))
            _maxDepth = std::max(_maxDepth, depth[i]);

    _depth = Particles::OOClass().createUserProperty(DataBuffer::Uninitialized, count, Property::Int32, 1, DepthPropertyName);
    _region = Particles::OOClass().createUserProperty(DataBuffer::Uninitialized, count, Property::Int32, 1, RegionPropertyName);
    std::ranges::copy(depth, BufferWriteAccess<int32_t, access_mode::discard_write>(_depth).begin());
    std::ranges::copy(region, BufferWriteAccess<int32_t, access_mode::discard_write>(_region).begin());
    std::ranges::copy(stype, BufferWriteAccess<int32_t, access_mode::discard_write>(structures()).begin());
}

std::vector<int64_t> AmorphousRegionsAlgorithm::computeStructureStatistics(const Property* structures, PipelineFlowState& state, const OOWeakRef<const PipelineNode>& createdByNode, const std::any& modifierParameters) const
{
    std::vector<int64_t> counts = Algorithm::computeStructureStatistics(structures, state, createdByNode, modifierParameters);

    Particles* particles = state.expectMutableObject<Particles>();
    particles->createProperty(_coordination);
    for(const PropertyPtr& feature : _features)
        particles->createProperty(feature);
    particles->createProperty(_depth);
    particles->createProperty(_region);

    // One row per amorphous region.
    const size_t n = _regions.size();
    PropertyPtr ids = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, n, Property::Int32, 1, QStringLiteral("Region"));
    PropertyPtr sizes = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, n, Property::Int64, 1, QStringLiteral("Particles"));
    PropertyPtr coreSizes = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, n, Property::Int64, 1, QStringLiteral("Core Particles"));
    PropertyPtr maxDepths = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, n, Property::Int32, 1, QStringLiteral("Max Depth"));
    PropertyPtr radii = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, n, Property::FloatDefault, 3, QStringLiteral("Gyration Radii"), 0, QStringList{QStringLiteral("R1"), QStringLiteral("R2"), QStringLiteral("R3")});
    PropertyPtr meanQ6 = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, n, Property::FloatDefault, 1, QStringLiteral("Mean Averaged q6"));
    PropertyPtr meanConnected = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, n, Property::FloatDefault, 1, QStringLiteral("Mean Connected Bonds"));
    {
        BufferWriteAccess<int32_t, access_mode::discard_write> idsOut(ids);
        BufferWriteAccess<int64_t, access_mode::discard_write> sizesOut(sizes);
        BufferWriteAccess<int64_t, access_mode::discard_write> coreOut(coreSizes);
        BufferWriteAccess<int32_t, access_mode::discard_write> depthOut(maxDepths);
        BufferWriteAccess<Vector3, access_mode::discard_write> radiiOut(radii);
        BufferWriteAccess<FloatType, access_mode::discard_write> q6Out(meanQ6);
        BufferWriteAccess<FloatType, access_mode::discard_write> connectedOut(meanConnected);
        for(size_t r = 0; r < n; r++) {
            idsOut[r] = r + 1;
            sizesOut[r] = _regions[r].size;
            coreOut[r] = _regions[r].coreSize;
            depthOut[r] = _regions[r].maxDepth;
            radiiOut[r] = _regions[r].gyrationRadii;
            q6Out[r] = _regions[r].meanAveragedQ6;
            connectedOut[r] = _regions[r].meanConnectedBonds;
        }
    }
    DataTable* table = state.createObject<DataTable>(RegionTableName, createdByNode, DataTable::Scatter, IdentifyAmorphousRegionsModifier::tr("Amorphous regions"), sizes, ids);
    for(const PropertyPtr& p : {coreSizes, maxDepths, radii, meanQ6, meanConnected})
        table->createProperty(p);

    int64_t largest = 0;
    for(const Region& r : _regions)
        largest = std::max(largest, r.size);
    state.addAttribute(QStringLiteral("IdentifyAmorphousRegions.region_count"), QVariant::fromValue((qlonglong)n), createdByNode);
    state.addAttribute(QStringLiteral("IdentifyAmorphousRegions.largest_region_size"), QVariant::fromValue((qlonglong)largest), createdByNode);
    state.addAttribute(QStringLiteral("IdentifyAmorphousRegions.amorphous_fraction"),
        QVariant::fromValue(_analyzedCount ? FloatType(_amorphousCount) / _analyzedCount : FloatType(0)), createdByNode);
    state.addAttribute(QStringLiteral("IdentifyAmorphousRegions.max_depth"), QVariant::fromValue(_maxDepth), createdByNode);
    return counts;
}

}   // End of anonymous namespace

/******************************************************************************
* Constructor.
******************************************************************************/
void IdentifyAmorphousRegionsModifier::initializeObject(ObjectInitializationFlags flags)
{
    StructureIdentificationModifier::initializeObject(flags);

    if(!flags.testFlag(ObjectInitializationFlag::DontInitializeObject)) {
        const std::array<std::pair<QString, Color>, NUM_STRUCTURE_TYPES> types = {{
            {tr("Other"), Color(0.95, 0.95, 0.95)},
            {tr("Crystalline"), Color(0.4, 0.8, 0.4)},
            {tr("Amorphous"), Color(0.9, 0.3, 0.1)},
            {tr("Planar defect"), Color(0.3, 0.5, 1.0)},
            {tr("Linear defect"), Color(1.0, 0.85, 0.2)},
            {tr("Point defect"), Color(0.7, 0.3, 0.8)},
            {tr("Surface"), Color(0.6, 0.6, 0.6)},
        }};
        for(int id = 0; id < NUM_STRUCTURE_TYPES; id++) {
            DataOORef<ElementType> stype = DataOORef<ElementType>::create();
            stype->setNumericId(id);
            stype->setName(types[id].first);
            stype->initializeType(OwnerPropertyRef(&Particles::OOClass(), Particles::StructureTypeProperty));
            stype->setColor(types[id].second);
            addStructureType(stype);
        }
    }
}

/******************************************************************************
* Creates the engine that will perform the structure identification.
******************************************************************************/
std::shared_ptr<StructureIdentificationModifier::Algorithm> IdentifyAmorphousRegionsModifier::createAlgorithm(const ModifierEvaluationRequest& request, const PipelineFlowState& input, PropertyPtr structures)
{
    if(cutoff() <= 0)
        throw Exception(tr("Invalid neighbor cutoff. It must be positive."));
    if(minDepth() < 1)
        throw Exception(tr("Invalid minimum depth. It must be at least 1."));
    if(minRegionSize() < 1)
        throw Exception(tr("Invalid minimum region size. It must be at least 1."));
    const Parameters params{cutoff(), connectionThreshold(), minConnectedBonds(), minDepth(), static_cast<size_t>(minRegionSize()), minCoordination()};
    return std::make_shared<AmorphousRegionsAlgorithm>(std::move(structures), params);
}

/******************************************************************************
* Adopts existing computation results for an interactive pipeline evaluation.
******************************************************************************/
Future<PipelineFlowState> IdentifyAmorphousRegionsModifier::reuseCachedState(const ModifierEvaluationRequest& request, Particles* particles, PipelineFlowState&& output, const PipelineFlowState& cachedState)
{
    if(const DataTable* cachedTable = cachedState.getObjectBy<DataTable>(request.modificationNode(), RegionTableName))
        output.addObject(cachedTable);
    if(const Particles* cachedParticles = cachedState.getObject<Particles>()) {
        std::vector<const Property*> cached = {
            cachedParticles->getProperty(Particles::CoordinationProperty),
            cachedParticles->getProperty(DepthPropertyName),
            cachedParticles->getProperty(RegionPropertyName) };
        for(const QString& name : FeaturePropertyNames)
            cached.push_back(cachedParticles->getProperty(name));
        particles->tryToAdoptProperties(cachedParticles, cached, {particles});
    }
    return StructureIdentificationModifier::reuseCachedState(request, particles, std::move(output), cachedState);
}

}   // End of namespace
