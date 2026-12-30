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

#include <kink/particles/Particles.h>
#include <kink/particles/modifier/analysis/ptm/PTMAlgorithm.h>
#include <kink/particles/util/NearestNeighborFinder.h>
#include <kink/particles/util/CutoffNeighborFinder.h>
#include <kink/particles/objects/Particles.h>
#include <kink/particles/objects/ParticlesVis.h>
#include <kink/particles/objects/Bonds.h>
#include <kink/particles/objects/BondsVis.h>
#include <kink/mesh/surface/SurfaceMesh.h>
#include <kink/mesh/surface/SurfaceMeshBuilder.h>
#include <kink/mesh/surface/SurfaceMeshVis.h>
#include <kink/stdobj/simcell/SimulationCell.h>
#include <kink/stdobj/table/DataTable.h>
#include <kink/delaunay/DelaunayTessellation.h>
#include <kink/core/dataset/pipeline/ModificationNode.h>
#include <kink/core/utilities/units/UnitsManager.h>
#include "DelaunayVacancyModifier.h"
#include "MLVacV4.h"

#include <array>
#include <map>
#include <random>
#include <set>
#include <span>
#include <tuple>

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(DelaunayVacancyModifier);
KINK_CLASSINFO(DelaunayVacancyModifier, "DisplayName", "Vacancy analysis (Delaunay)");
KINK_CLASSINFO(DelaunayVacancyModifier, "Description", "Detect vacancies without a reference configuration using Delaunay voids and a local lattice fit, or Site Balance Analysis (SBA).");
KINK_CLASSINFO(DelaunayVacancyModifier, "ModifierCategory", "Analysis");
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, lattice);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, latticeConstant);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, useMLVacV4);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, verifyWithDelaunay);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, showDoubtfulSites);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, showV4Bonds);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, showV4Predictions);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, showV4Assignments);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, v4Focus);
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, showV4Bonds, "Reciprocal bonds");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, showV4Predictions, "Missing neighbors");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, showV4Assignments, "Atom–site assignments");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, v4Focus, "Vacancy number");
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(DelaunayVacancyModifier, v4Focus, IntegerParameterUnit, 1);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, refineWithLocalLattice);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, outputVacancySites);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, showDelaunayMesh);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, showVoidCenters);
DEFINE_PROPERTY_FIELD(DelaunayVacancyModifier, voidCenterMarkerRadius);
DEFINE_REFERENCE_FIELD(DelaunayVacancyModifier, delaunayMeshVis);
DEFINE_REFERENCE_FIELD(DelaunayVacancyModifier, voidCentersVis);
DEFINE_REFERENCE_FIELD(DelaunayVacancyModifier, doubtfulSitesVis);
DEFINE_REFERENCE_FIELD(DelaunayVacancyModifier, v4MarkersVis);
DEFINE_REFERENCE_FIELD(DelaunayVacancyModifier, v4LinksVis);
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, lattice, "Lattice");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, latticeConstant, "Lattice constant (0 = auto)");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, useMLVacV4, "Use Site Balance Analysis (SBA)");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, verifyWithDelaunay, "Verify SBA sites with Delaunay");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, showDoubtfulSites, "Show doubtful sites");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, refineWithLocalLattice, "Separate vacancy clusters (local lattice fit)");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, outputVacancySites, "Replace atoms with detected sites");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, showDelaunayMesh, "Show Delaunay tetrahedral mesh");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, showVoidCenters, "Show empty-sphere centers");
SET_PROPERTY_FIELD_LABEL(DelaunayVacancyModifier, voidCenterMarkerRadius, "Void-center marker radius");
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(DelaunayVacancyModifier, latticeConstant, WorldParameterUnit, 0);
SET_PROPERTY_FIELD_UNITS_AND_MINIMUM(DelaunayVacancyModifier, voidCenterMarkerRadius, WorldParameterUnit, 0);

void DelaunayVacancyModifier::initializeObject(ObjectInitializationFlags flags)
{
    Modifier::initializeObject(flags);
    if(!flags.testFlag(ObjectInitializationFlag::DontInitializeObject)) {
        setDelaunayMeshVis(OORef<SurfaceMeshVis>::create(flags));
        delaunayMeshVis()->setShowCap(false);
        delaunayMeshVis()->setSurfaceIsClosed(false);
        delaunayMeshVis()->setSmoothShading(false);
        delaunayMeshVis()->setSurfaceTransparency(FloatType(0.82));
        delaunayMeshVis()->setHighlightEdges(true);
        delaunayMeshVis()->setObjectTitle(tr("Delaunay tetrahedral mesh"));
        setVoidCentersVis(OORef<ParticlesVis>::create(flags));
        voidCentersVis()->setDefaultParticleRadius(FloatType(0.25));
        initializeSbaVis(flags);
        setUseMLVacV4(true);
    }
}

void DelaunayVacancyModifier::initializeSbaVis(ObjectInitializationFlags flags)
{
    if(!doubtfulSitesVis()) {
        setDoubtfulSitesVis(OORef<ParticlesVis>::create(flags));
        doubtfulSitesVis()->setObjectTitle(tr("SBA doubtful sites"));
    }
    if(!v4MarkersVis()) {
        setV4MarkersVis(OORef<ParticlesVis>::create(flags));
        v4MarkersVis()->setObjectTitle(tr("SBA local sites"));
    }
    if(!v4LinksVis()) {
        setV4LinksVis(OORef<BondsVis>::create(flags));
        v4LinksVis()->setObjectTitle(tr("SBA local links"));
    }
}

void DelaunayVacancyModifier::loadFromStreamComplete(ObjectLoadStream& stream)
{
    Modifier::loadFromStreamComplete(stream);
    // Scenes predating SBA or its doubtful sites lack these visual elements.
    initializeSbaVis({});
}

void DelaunayVacancyModifier::replaceVisualElement(DataVis* visElement, const std::function<OORef<DataVis>(const QString&)>& getReplacement)
{
    if(doubtfulSitesVis() == visElement)
        setDoubtfulSitesVis(static_object_cast<ParticlesVis>(getReplacement(tr("SBA doubtful sites"))));
    if(v4MarkersVis() == visElement)
        setV4MarkersVis(static_object_cast<ParticlesVis>(getReplacement(tr("SBA local sites"))));
    if(v4LinksVis() == visElement)
        setV4LinksVis(static_object_cast<BondsVis>(getReplacement(tr("SBA local links"))));
    if(delaunayMeshVis() == visElement)
        setDelaunayMeshVis(static_object_cast<SurfaceMeshVis>(getReplacement(tr("Delaunay tetrahedral mesh"))));
    if(voidCentersVis() == visElement)
        setVoidCentersVis(static_object_cast<ParticlesVis>(getReplacement(tr("Delaunay void centers"))));
}

namespace {

/// Geometry of a cubic lattice with basis, expressed in units of the lattice constant a0.
struct LatticeInfo
{
    int numBasis;
    Vector3 basis[4];
    FloatType nnDistance;   ///< First-neighbor distance.
    FloatType holeRadius;   ///< Radius of the largest interstitial hole of the perfect lattice.
    FloatType nn3Distance;  ///< Third-neighbor distance (the second-neighbor distance is 1 in both lattices).
    int coordination;       ///< Number of first neighbors.
};

LatticeInfo latticeInfo(DelaunayVacancyModifier::LatticeType type)
{
    if(type == DelaunayVacancyModifier::BCC)
        return { 2, {Vector3(0, 0, 0), Vector3(0.5, 0.5, 0.5)}, FloatType(std::sqrt(3.0) / 2), FloatType(std::sqrt(5.0) / 4), FloatType(std::sqrt(2.0)), 8 };
    return { 4, {Vector3(0, 0, 0), Vector3(0.5, 0.5, 0), Vector3(0.5, 0, 0.5), Vector3(0, 0.5, 0.5)}, FloatType(1.0 / std::sqrt(2.0)), FloatType(0.5), FloatType(std::sqrt(1.5)), 12 };
}

/// Length scales of the method relative to a0 (the values of the Python prototype at a0 = 2.862 A).
constexpr FloatType NMS_RADIUS = 0.7;           ///< Minimum separation of two reported voids/vacancies.
constexpr FloatType LINK_EXTRA = 0.175;         ///< Void centers closer than nn distance + this are one group.
constexpr FloatType LOCAL_RADIUS = 2.1;         ///< Radius of atoms used to fit the local lattice.
constexpr FloatType INITIAL_IMAGE_LAYER = 2.1; ///< Initial thickness of the periodic image layer.
constexpr FloatType SITE_RADIUS = 1.157;        ///< Lattice sites within this distance of a group are tested.

/// Validated domain of the method (ML-VAC software/mlvac/mlvac.py, validated on Fe BCC cascades).
constexpr FloatType DOMAIN_A0_TOLERANCE = 0.02;     ///< Maximum relative deviation of the box-volume lattice constant from a0.
constexpr FloatType DOMAIN_MIN_FRACTION = 0.80;     ///< Minimum fraction of atoms with the coordination of the perfect lattice.

const QString atomCoordinationProperty = QStringLiteral("Delaunay Coordination");
const QString voidCountProperty = QStringLiteral("Delaunay Void Count");
const QString voidDistanceProperty = QStringLiteral("Delaunay Void Distance");
const QString voidRadiusProperty = QStringLiteral("Delaunay Void Radius");
const QString vacancyCountProperty = QStringLiteral("Delaunay Vacancy Count");
const QString vacancyDistanceProperty = QStringLiteral("Delaunay Vacancy Distance");
const QString vacancyClusterProperty = QStringLiteral("Delaunay Vacancy Cluster");

struct DetectionParams
{
    DelaunayVacancyModifier::LatticeType lattice;
    FloatType a0;
    bool refine;
    bool v4;
    bool verify;
    bool needGeometry;
    MLVacV4View view;
};

struct DetectionResult
{
    std::optional<MLVacV4Result> v4;
    std::vector<Point3> sites;  ///< Detected vacancy positions (wrapped into the cell).
    std::vector<Point3> voidCenters; ///< Circumcenters of distinct empty spheres above the lattice-dependent threshold.
    std::vector<FloatType> voidCenterSphereRadii; ///< Circumsphere radius associated with each exported center.
    size_t uncoveredCircumspheres = 0; ///< Candidates extending beyond the periodic image layer.
    size_t numVoids = 0;        ///< Voids after merging, before the local lattice refinement.
    FloatType a0 = 0;           ///< Lattice constant used.
    QString a0Source;           ///< Method used to determine a0.
    std::vector<int64_t> clusterIds;    ///< 1-based cluster of each site, numbered by decreasing cluster size.
    std::vector<int64_t> clusterSizes;  ///< Number of sites of each cluster (index = cluster id - 1).
    FloatType a0Box = 0;            ///< Lattice constant implied by the cell volume and the atom count (0 if not fully periodic).
    FloatType latticeFraction = 0;  ///< Fraction of atoms with the first-neighbor coordination of the perfect lattice.
    QStringList domainProblems;     ///< Reasons why the sample is outside the validated domain (empty = inside).
};

/// Wraps a list of points into a position property (the neighbor finders operate on properties).
ConstPropertyPtr makePositionProperty(const std::vector<Point3>& points)
{
    PropertyPtr prop = Particles::OOClass().createStandardProperty(DataBuffer::Uninitialized, points.size(), Particles::PositionProperty);
    BufferWriteAccess<Point3, access_mode::discard_write> acc(prop);
    std::copy(points.begin(), points.end(), acc.begin());
    return prop;
}

/// Greedy non-maximum suppression: visits points by descending score and drops all points within
/// the given radius of an accepted one. Returns the indices of the accepted points.
std::vector<size_t> suppressNonMaxima(const std::vector<Point3>& points, const std::vector<FloatType>& score, const SimulationCellData& cell, FloatType radius)
{
    std::vector<size_t> kept;
    if(points.empty())
        return kept;
    ConstPropertyPtr posProperty = makePositionProperty(points);
    CutoffNeighborFinder finder(radius, posProperty, cell, {});
    std::vector<size_t> order(points.size());
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return score[a] > score[b]; });
    std::vector<char> dead(points.size(), 0);
    for(size_t i : order) {
        if(dead[i]) continue;
        kept.push_back(i);
        for(CutoffNeighborFinder::Query q(finder, i); !q.atEnd(); q.next())
            dead[q.current()] = 1;
    }
    return kept;
}

/// Estimate a0 from environments matching the selected cubic template. PTM fits the scale
/// from vectors in the local environment, and its default RMSD cutoff rejects poor matches.
FloatType estimateLatticeConstantFromPtm(const BufferReadAccess<Point3>& positions, const SimulationCell* simCell,
                                       const LatticeInfo& lat)
{
    constexpr size_t maxSamples = 4096;
    const size_t n = positions.size();
    const size_t stride = 1 + (n - 1) / maxSamples;
    const size_t sampleCount = 1 + (n - 1) / stride;

    PTMAlgorithm algorithm(positions, simCell);
    const auto structure = lat.numBasis == 2 ? PTMAlgorithm::BCC : PTMAlgorithm::FCC;
    algorithm.setStructureTypeIdentification(structure, true);
    const auto* crystalTemplate = PTMAlgorithm::get_template(structure, 0);
    const int templateSize = 1 + lat.coordination + (structure == PTMAlgorithm::BCC ? 6 : 0);
    double templateMeanSquaredRadius = 0;
    for(int i = 0; i < templateSize; ++i)
        for(double component : crystalTemplate[i])
            templateMeanSquaredRadius += component * component;
    templateMeanSquaredRadius /= templateSize;

    PTMAlgorithm::Kernel kernel(algorithm);
    std::vector<uint64_t> cachedNeighbors(n);
    std::vector<FloatType> distances;
    distances.reserve(sampleCount);
    // Sample each block of particle indices without favoring a repeated position within the basis.
    std::mt19937 rng(42);
    for(size_t start = 0; start < n; start += stride) {
        this_task::throwIfCanceled();
        const size_t i = start + std::uniform_int_distribution<size_t>(0, std::min(stride, n - start) - 1)(rng);
        if(kernel.cacheNeighbors(i, &cachedNeighbors[i]) != PTM_NO_ERROR ||
            kernel.identifyStructure(i, cachedNeighbors) != structure)
            continue;
        // PTM minimizes residuals in template units by scaling the observed environment.
        // Refit the scale in the opposite direction using the same orientation and mapping.
        // The product of the two least-squares scales is 1 - RMSD² / mean(|template point|²).
        const double rmsd = kernel.rmsd();
        const FloatType distance = kernel.interatomicDistance() * (1 - rmsd * rmsd / templateMeanSquaredRadius);
        if(std::isfinite(distance) && distance > 0)
            distances.push_back(distance);
    }
    // A small crystalline inclusion should not determine the scale of the entire sample.
    if(distances.size() * 2 < sampleCount)
        return 0;
    const auto median = distances.begin() + distances.size() / 2;
    std::nth_element(distances.begin(), median, distances.end());
    return *median / lat.nnDistance;
}

/// Estimates the lattice constant from the median (over atoms) of the mean distance to the atom's first-shell neighbors
/// (8 for BCC, 12 for FCC). The mean over the whole shell is used because the distance to the single closest neighbor
/// is biased low by thermal noise and by the lattice distortion of alloys.
FloatType estimateLatticeConstantFromNeighbors(const BufferReadAccess<Point3>& positions, const SimulationCellData& cell, const LatticeInfo& lat)
{
    const int shellSize = lat.coordination;
    if(positions.size() <= (size_t)shellSize)
        throw Exception(DelaunayVacancyModifier::tr("Cannot estimate the lattice constant: the system has too few particles."));
    NearestNeighborFinder finder(shellSize, positions, cell, {});
    const size_t n = positions.size();
    const size_t stride = std::max<size_t>(1, n / 20000);
    std::vector<FloatType> shellMean;
    for(size_t i = 0; i < n; i += stride) {
        this_task::throwIfCanceled();
        NearestNeighborFinder::Query<32> query(finder);
        query.findNeighbors(i);
        if((int)query.results().size() < shellSize)
            continue;
        FloatType sum = 0;
        for(const auto& neighbor : query.results())
            sum += std::sqrt(neighbor.distanceSq);
        shellMean.push_back(sum / query.results().size());
    }
    if(shellMean.empty())
        throw Exception(DelaunayVacancyModifier::tr("Cannot estimate the lattice constant: the system has too few particles."));
    std::nth_element(shellMean.begin(), shellMean.begin() + shellMean.size() / 2, shellMean.end());
    return shellMean[shellMean.size() / 2] / lat.nnDistance;
}

/// Index of a lattice site: integer cell coordinates plus basis index.
using SiteKey = std::array<int, 4>;

/// Finds the lattice site of the lattice (origin, a0) that is closest to the point p (given relative to the origin).
SiteKey nearestSite(const Vector3& p, FloatType a0, const LatticeInfo& lat)
{
    SiteKey best{};
    FloatType bestDist = std::numeric_limits<FloatType>::max();
    for(int b = 0; b < lat.numBasis; b++) {
        Vector3 f = p / a0 - lat.basis[b];
        Vector3 r;
        SiteKey key{0, 0, 0, b};
        for(int d = 0; d < 3; d++) {
            FloatType rounded = std::round(f[d]);
            key[d] = (int)rounded;
            r[d] = f[d] - rounded;
        }
        FloatType dist = r.squaredLength();
        if(dist < bestDist) { bestDist = dist; best = key; }
    }
    return best;
}

/// Refines one group of void centers: fits a lattice to the atoms around it and returns the unoccupied sites.
void refineGroup(const std::vector<Point3>& centers, const CutoffNeighborFinder& atomFinder, const SimulationCellData& cell,
                 FloatType a0, const LatticeInfo& lat, std::vector<Point3>& outSites)
{
    // Unwrap the group around its first center.
    std::vector<Point3> cu(centers.size());
    cu[0] = centers[0];
    for(size_t j = 1; j < centers.size(); j++)
        cu[j] = centers[0] + cell.wrapVector(centers[j] - centers[0]);
    Vector3 midVec = Vector3::Zero();
    for(const Point3& p : cu) midVec += p - Point3::Origin();
    const Point3 mid = Point3::Origin() + midVec / (FloatType)cu.size();
    FloatType rad = 0;
    for(const Point3& p : cu) rad = std::max(rad, (p - mid).length());

    // Collect the atoms around the group (union of the spheres around each center), unwrapped consistently.
    struct NearAtom { size_t index; Point3 pos; };
    std::vector<NearAtom> nearAtoms;
    for(const Point3& c : cu) {
        for(CutoffNeighborFinder::Query q(atomFinder, cell.wrapPoint(c)); !q.atEnd(); q.next())
            nearAtoms.push_back({q.current(), c + q.delta()});
    }
    std::sort(nearAtoms.begin(), nearAtoms.end(), [](const NearAtom& a, const NearAtom& b) { return a.index < b.index; });
    std::vector<Point3> atoms;
    const FloatType eps2 = 1e-6 * a0 * a0;
    for(size_t i = 0; i < nearAtoms.size(); i++) {
        bool duplicate = false;
        for(size_t k = i; k-- > 0 && nearAtoms[k].index == nearAtoms[i].index;) {
            if((nearAtoms[k].pos - nearAtoms[i].pos).squaredLength() < eps2) { duplicate = true; break; }
        }
        if(!duplicate) atoms.push_back(nearAtoms[i].pos);
    }
    if(atoms.empty())
        return;

    // Lattice translation: start at the atom closest to the group, refine with the mean residual.
    Point3 t = atoms[0];
    FloatType closest = std::numeric_limits<FloatType>::max();
    for(const Point3& a : atoms) {
        FloatType d2 = (a - mid).squaredLength();
        if(d2 < closest) { closest = d2; t = a; }
    }
    for(int iter = 0; iter < 5; iter++) {
        Vector3 meanResidual = Vector3::Zero();
        for(const Point3& a : atoms) {
            Vector3 bestR = Vector3::Zero();
            FloatType bestDist = std::numeric_limits<FloatType>::max();
            for(int b = 0; b < lat.numBasis; b++) {
                Vector3 f = (a - t) / a0 - lat.basis[b];
                Vector3 r;
                for(int d = 0; d < 3; d++) r[d] = f[d] - std::round(f[d]);
                if(r.squaredLength() < bestDist) { bestDist = r.squaredLength(); bestR = r; }
            }
            meanResidual += bestR;
        }
        t += a0 * meanResidual / (FloatType)atoms.size();
    }

    // Lattice sites close to the group.
    const FloatType siteRadius = SITE_RADIUS * a0;
    Vector3 shift = mid - t;
    Point3 base = t;
    for(int d = 0; d < 3; d++) base[d] += a0 * std::round(shift[d] / a0);
    const int n = (int)std::ceil((rad + siteRadius) / a0) + 1;

    // Occupied sites, in the same lattice frame (key relative to base).
    std::set<SiteKey> occupied;
    for(const Point3& a : atoms)
        occupied.insert(nearestSite(a - base, a0, lat));

    for(int ix = -n; ix <= n; ix++) for(int iy = -n; iy <= n; iy++) for(int iz = -n; iz <= n; iz++) {
        for(int b = 0; b < lat.numBasis; b++) {
            if(occupied.count(SiteKey{ix, iy, iz, b})) continue;
            Point3 site = base + a0 * (Vector3(ix, iy, iz) + lat.basis[b]);
            bool closeToGroup = false;
            for(const Point3& c : cu) {
                if((site - c).squaredLength() < siteRadius * siteRadius) { closeToGroup = true; break; }
            }
            if(closeToGroup)
                outSites.push_back(cell.wrapPoint(site));
        }
    }
}

/// Groups the vacancy sites into clusters: sites up to second neighbors apart belong to the same cluster (cutoff midway
/// between the second- and third-neighbor distances, (1 + sqrt 2) a0 / 2 in BCC as in ML-VAC). Clusters are numbered
/// from 1 by decreasing size; equal sizes keep the order of their first site.
void clusterSites(const SimulationCellData& cell, FloatType a0, const LatticeInfo& lat, DetectionResult& result)
{
    const size_t n = result.sites.size();
    result.clusterIds.assign(n, 0);
    result.clusterSizes.clear();
    if(n == 0)
        return;
    std::vector<size_t> parent(n);
    std::iota(parent.begin(), parent.end(), size_t(0));
    auto findRoot = [&](size_t i) { while(parent[i] != i) { parent[i] = parent[parent[i]]; i = parent[i]; } return i; };
    // Classify neighbors at the equilibrium lattice scale. Keep the exported positions
    // and atom-to-vacancy distances in the original simulation coordinates.
    SimulationCellData clusterCell = cell;
    ConstPropertyPtr siteProperty;
    if(result.v4) {
        const auto& scale = result.v4->scale;
        Point3 size;
        for(int dim = 0; dim < 3; ++dim)
            size[dim] = cell.cellMatrix()(dim, dim) * scale[dim];
        clusterCell = SimulationCellData(Box3(Point3::Origin(), size));
        clusterCell.setPbcFlags(cell.pbcFlags());
        std::vector<Point3> rescaled = result.sites;
        for(auto& site : rescaled)
            for(int dim = 0; dim < 3; ++dim)
                site[dim] = (site[dim] - cell.cellMatrix()(dim, 3)) * scale[dim];
        siteProperty = makePositionProperty(rescaled);
    }
    else {
        siteProperty = makePositionProperty(result.sites);
    }
    CutoffNeighborFinder finder(FloatType(0.5) * (1 + lat.nn3Distance) * a0, siteProperty, clusterCell, {});
    for(size_t i = 0; i < n; i++) {
        for(CutoffNeighborFinder::Query q(finder, i); !q.atEnd(); q.next())
            parent[findRoot(i)] = findRoot(q.current());
    }

    // Clusters in order of their first site, then sorted by decreasing size.
    std::map<size_t, size_t> rootToCluster;
    std::vector<size_t> label(n);
    std::vector<int64_t> sizes;
    for(size_t i = 0; i < n; i++) {
        auto [it, inserted] = rootToCluster.emplace(findRoot(i), sizes.size());
        if(inserted) sizes.push_back(0);
        label[i] = it->second;
        sizes[it->second]++;
    }
    std::vector<size_t> order(sizes.size());
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return sizes[a] > sizes[b]; });
    std::vector<int64_t> rank(sizes.size());
    for(size_t k = 0; k < order.size(); k++) {
        rank[order[k]] = (int64_t)k + 1;
        result.clusterSizes.push_back(sizes[order[k]]);
    }
    for(size_t i = 0; i < n; i++)
        result.clusterIds[i] = rank[label[i]];
}

/// Checks that the sample lies in the domain where the method was validated: a fully periodic cell (free surfaces
/// produce spurious voids), a cell volume consistent with a0, and a crystal of the assumed lattice.
void checkDomain(const BufferReadAccess<Point3>& positions, const ConstPropertyPtr& positionProperty, const SimulationCellData& cell,
                 FloatType a0, const LatticeInfo& lat, DetectionResult& result, std::span<int32_t> coordination)
{
    if(!cell.hasPbc(0) || !cell.hasPbc(1) || !cell.hasPbc(2))
        result.domainProblems.push_back(DelaunayVacancyModifier::tr("the cell is not periodic in all directions (free surfaces produce spurious voids)"));
    else {
        result.a0Box = std::cbrt(lat.numBasis * cell.volume3D() / positions.size());
        if(!result.v4 && std::abs(result.a0Box / a0 - 1) >= DOMAIN_A0_TOLERANCE)
            result.domainProblems.push_back(DelaunayVacancyModifier::tr("the lattice constant from the cell volume (%1) differs from a0 (%2) by %3% or more")
                .arg(result.a0Box).arg(a0).arg(DOMAIN_A0_TOLERANCE * 100));
    }

    // Coordination within the midpoint of the first- and second-neighbor distances.
    CutoffNeighborFinder finder(FloatType(0.5) * (lat.nnDistance + 1) * a0, positionProperty, cell, {});
    size_t matching = 0;
    for(size_t i = 0; i < positions.size(); i++) {
        this_task::throwIfCanceled();
        int32_t count = 0;
        for(CutoffNeighborFinder::Query q(finder, i); !q.atEnd(); q.next())
            count++;
        if(!coordination.empty())
            coordination[i] = count;
        if(count == lat.coordination)
            matching++;
    }
    result.latticeFraction = positions.size() ? (FloatType)matching / positions.size() : 0;
    if(!result.v4 && result.latticeFraction < DOMAIN_MIN_FRACTION)
        result.domainProblems.push_back(DelaunayVacancyModifier::tr("only %1% of the atoms have the coordination of the assumed lattice (minimum %2%)")
            .arg(result.latticeFraction * 100, 0, 'f', 1).arg(DOMAIN_MIN_FRACTION * 100, 0, 'f', 0));
}

/// Clips a convex face against one plane in reduced cell coordinates.
void clipFace(std::vector<Point3>& polygon, std::vector<Point3>& scratch, int dim, FloatType boundary, bool keepAbove)
{
    if(polygon.empty())
        return;
    scratch.clear();
    Point3 previous = polygon.back();
    for(const Point3& point : polygon) {
        const FloatType d1 = previous[dim] - boundary;
        const FloatType d2 = point[dim] - boundary;
        if((d1 < 0 && d2 > 0) || (d1 > 0 && d2 < 0)) {
            Point3 intersection = previous + (point - previous) * (d1 / (d1 - d2));
            intersection[dim] = boundary;
            scratch.push_back(intersection);
        }
        if(keepAbove ? d2 >= 0 : d2 <= 0)
            scratch.push_back(point);
        previous = point;
    }
    polygon.swap(scratch);
}

/// Exports one copy of each periodic facet, split at the boundaries into convex pieces.
void buildDelaunayMesh(const DelaunayTessellation& tessellation, const SimulationCell* simCell, SurfaceMesh* mesh)
{
    SurfaceMeshBuilder meshBuilder(mesh);
    SurfaceMeshBuilder::VertexGrower vertexGrower(meshBuilder);
    SurfaceMeshBuilder::FaceGrower faceGrower(meshBuilder);
    using PeriodicVertex = std::tuple<size_t, int, int, int>;
    std::vector<PeriodicVertex> periodicVertices;
    periodicVertices.reserve(tessellation.numberOfVertices());
    for(DelaunayTessellation::VertexHandle vertex = 0; vertex < tessellation.numberOfVertices(); vertex++) {
        const size_t atom = tessellation.inputPointIndex(vertex);
        Vector3I image = Vector3I::Zero();
        if(tessellation.isGhostVertex(vertex)) {
            // No selection is passed to the triangulator, so the primary vertex handle is the atom index.
            const Vector3 delta = tessellation.vertexPosition(vertex) - tessellation.vertexPosition(atom);
            const Vector3 reducedShift = simCell->absoluteToReduced(delta);
            for(int dim = 0; dim < 3; dim++) {
                if(simCell->hasPbc(dim))
                    image[dim] = (int)std::lround(reducedShift[dim]);
            }
        }
        periodicVertices.emplace_back(atom, image.x(), image.y(), image.z());
        this_task::throwIfCanceled();
    }
    std::map<PeriodicVertex, SurfaceMesh::vertex_index> meshVertices;
    std::set<std::array<PeriodicVertex, 3>> meshFaces;
    std::vector<Point3> polygon, scratch;
    std::vector<SurfaceMesh::vertex_index> piece;
    std::vector<int64_t> facetIds;
    for(DelaunayTessellation::CellHandle cell : tessellation.cells()) {
        if(!tessellation.isFiniteCell(cell) || tessellation.isGhostCell(cell))
            continue;
        for(int f = 0; f < 4; f++) {
            std::array<DelaunayTessellation::VertexHandle, 3> vertices;
            for(int v = 0; v < 3; v++)
                vertices[v] = tessellation.cellVertex(cell, DelaunayTessellation::cellFacetVertexIndex(f, v));
            std::array<PeriodicVertex, 3> key{
                periodicVertices[vertices[0]], periodicVertices[vertices[1]], periodicVertices[vertices[2]]};
            std::sort(key.begin(), key.end());
            const int anchorX = std::get<1>(key.front());
            const int anchorY = std::get<2>(key.front());
            const int anchorZ = std::get<3>(key.front());
            // Subtract one common image from the entire face, preserving relative images between its atoms.
            for(auto& [atom, ix, iy, iz] : key) {
                ix -= anchorX;
                iy -= anchorY;
                iz -= anchorZ;
            }
            if(!meshFaces.insert(key).second)
                continue;
            std::array<Point3, 3> reducedPoints;
            Vector3I firstImage = Vector3I::Zero();
            Vector3I lastImage = Vector3I::Zero();
            for(size_t v = 0; v < vertices.size(); v++)
                reducedPoints[v] = simCell->absoluteToReduced(tessellation.vertexPosition(vertices[v]));
            for(int dim = 0; dim < 3; dim++) {
                if(simCell->hasPbc(dim)) {
                    const auto coord = [dim](const Point3& p) { return p[dim]; };
                    const auto [lo, hi] = std::ranges::minmax_element(reducedPoints, {}, coord);
                    firstImage[dim] = (int)std::floor((*lo)[dim]);
                    // A face lying on a periodic plane is assigned to just one image.
                    lastImage[dim] = std::max(firstImage[dim], (int)std::ceil((*hi)[dim]) - 1);
                }
            }
            if(firstImage == lastImage) {
                // Interior triangles share vertices. The clipping path only handles border pieces.
                std::array<SurfaceMesh::vertex_index, 3> face;
                const Vector3 shift = simCell->reducedToAbsolute(Vector3(-firstImage.x(), -firstImage.y(), -firstImage.z()));
                for(size_t v = 0; v < vertices.size(); v++) {
                    const auto [atom, ix, iy, iz] = periodicVertices[vertices[v]];
                    PeriodicVertex vertexKey{atom, ix - firstImage.x(), iy - firstImage.y(), iz - firstImage.z()};
                    auto [it, inserted] = meshVertices.try_emplace(vertexKey, SurfaceMesh::InvalidIndex);
                    if(inserted)
                        it->second = vertexGrower.createVertex(tessellation.vertexPosition(vertices[v]) + shift);
                    face[v] = it->second;
                }
                faceGrower.createFace(face.begin(), face.end());
                facetIds.push_back(meshFaces.size());
            }
            else {
                for(int ix = firstImage.x(); ix <= lastImage.x(); ix++) {
                    for(int iy = firstImage.y(); iy <= lastImage.y(); iy++) {
                        for(int iz = firstImage.z(); iz <= lastImage.z(); iz++) {
                            const Vector3 image(ix, iy, iz);
                            polygon.assign(reducedPoints.begin(), reducedPoints.end());
                            for(Point3& point : polygon)
                                point -= image;
                            for(int dim = 0; dim < 3 && polygon.size() >= 3; dim++) {
                                if(firstImage[dim] != lastImage[dim]) {
                                    clipFace(polygon, scratch, dim, 0, true);
                                    clipFace(polygon, scratch, dim, 1, false);
                                }
                            }
                            if(polygon.size() < 3)
                                continue;
                            Vector3 area = Vector3::Zero();
                            for(size_t i = 2; i < polygon.size(); i++)
                                area += (polygon[i - 1] - polygon[0]).cross(polygon[i] - polygon[0]);
                            if(area.squaredLength() == 0)
                                continue;
                            piece.clear();
                            for(const Point3& point : polygon)
                                piece.push_back(vertexGrower.createVertex(simCell->reducedToAbsolute(point)));
                            faceGrower.createFace(piece.begin(), piece.end());
                            facetIds.push_back(meshFaces.size());
                            this_task::throwIfCanceled();
                        }
                    }
                }
            }
        }
        this_task::throwIfCanceled();
    }
    faceGrower.reset();
    vertexGrower.reset();
    BufferWriteAccess<int64_t, access_mode::discard_write> facetId(
        meshBuilder.createFaceProperty(DataBuffer::Uninitialized, QStringLiteral("Delaunay Facet"), Property::Int64));
    std::ranges::copy(facetIds, facetId.begin());
}

/// The detection algorithm.
DetectionResult detectVacancies(const BufferReadAccess<Point3>& positions, const SimulationCell* simCell, const DetectionParams& params,
                                const ConstPropertyPtr& positionProperty, SurfaceMesh* mesh,
                                std::span<int32_t> coordination, TaskProgress& progress)
{
    const SimulationCellData cell(simCell);
    const LatticeInfo lat = latticeInfo(params.lattice);

    DetectionResult result;
    if(params.v4 && params.a0 == 0) {
        // Validate positions before passing them to PTM or the neighbor finder.
        for(const Point3& p : positions)
            if(!std::isfinite(p.x()) || !std::isfinite(p.y()) || !std::isfinite(p.z()))
                throw Exception(DelaunayVacancyModifier::tr("Site Balance Analysis requires finite atomic positions."));
    }
    const bool meshOnly = !params.v4 && mesh && params.a0 == 0 && positions.size() <= (size_t)lat.coordination;
    if(meshOnly) {
        result.domainProblems.push_back(DelaunayVacancyModifier::tr("too few particles to estimate a0; only the mesh was computed"));
    }
    else if(params.a0 > 0) {
        result.a0 = params.a0;
        result.a0Source = QStringLiteral("manual");
    }
    else {
        if(positions.size() <= (size_t)lat.coordination)
            throw Exception(DelaunayVacancyModifier::tr("Cannot estimate the lattice constant: the system has too few particles."));
        progress.setText(DelaunayVacancyModifier::tr("Estimating the lattice constant"));
        result.a0 = estimateLatticeConstantFromPtm(positions, simCell, lat);
        result.a0Source = QStringLiteral("ptm");
        if(!(result.a0 > 0)) {
            result.a0 = estimateLatticeConstantFromNeighbors(positions, cell, lat);
            result.a0Source = QStringLiteral("nearest_neighbors");
            result.domainProblems.push_back(DelaunayVacancyModifier::tr("fewer than half of the sampled atoms match the selected PTM template; a0 was estimated from first-neighbor distances"));
        }
    }
    const FloatType a0 = result.a0;
    if(params.v4) {
        if(!(a0 > 0))
            throw Exception(DelaunayVacancyModifier::tr("Site Balance Analysis needs a positive lattice constant."));
        progress.setText(DelaunayVacancyModifier::tr("Numbering crystal sites (Site Balance Analysis)"));
        result.v4 = runMLVacV4(positions, cell, a0, params.lattice == DelaunayVacancyModifier::BCC, params.verify, result.sites, params.view, progress);
        clusterSites(cell, a0, lat, result);
        if(!params.needGeometry)
            return result;
        progress.setText(DelaunayVacancyModifier::tr("Computing Delaunay geometry"));
    }
    if(!meshOnly && !(a0 > 0)) {
        result.domainProblems.push_back(DelaunayVacancyModifier::tr("could not estimate a positive lattice constant"));
        return result;
    }
    if(positions.size() < 4)
        return result;

    Vector3 cellHeights;
    for(int dim = 0; dim < 3; dim++)
        cellHeights[dim] = cell.cellMatrix().column(dim).dot(cell.cellNormalVector(dim));
    FloatType minPeriodicHeight = std::numeric_limits<FloatType>::infinity();
    for(int dim = 0; dim < 3; dim++) {
        if(cell.hasPbc(dim))
            minPeriodicHeight = std::min(minPeriodicHeight, cellHeights[dim]);
    }
    FloatType ghostLayer = meshOnly ? (cell.hasPbc() ? minPeriodicHeight : FloatType(0)) : INITIAL_IMAGE_LAYER * a0;
    const FloatType maxGhostLayer = std::min(4 * ghostLayer, minPeriodicHeight / 2);
    const FloatType threshold = FloatType(0.5) * a0 * (lat.holeRadius + lat.nnDistance);
    std::vector<Point3> centers;
    std::vector<FloatType> radii;
    for(;;) {
        DelaunayTessellation tessellation;
        tessellation.generateTessellation(simCell, positions.cbegin(), positions.size(), ghostLayer, false, nullptr, progress);
        if(meshOnly) {
            buildDelaunayMesh(tessellation, simCell, mesh);
            return result;
        }

        centers.clear();
        radii.clear();
        result.uncoveredCircumspheres = 0;
        for(DelaunayTessellation::CellHandle c : tessellation.cells()) {
            this_task::throwIfCanceled();
            if(!tessellation.isFiniteCell(c))
                continue;
            const Point3 p0 = tessellation.vertexPosition(tessellation.cellVertex(c, 0));
            const Vector3 a = tessellation.vertexPosition(tessellation.cellVertex(c, 1)) - p0;
            const Vector3 b = tessellation.vertexPosition(tessellation.cellVertex(c, 2)) - p0;
            const Vector3 d = tessellation.vertexPosition(tessellation.cellVertex(c, 3)) - p0;
            const Vector3 bxd = b.cross(d);
            const FloatType det = a.dot(bxd);
            if(std::abs(det) < 1e-6 * a0 * a0 * a0)
                continue;   // Sliver.
            const Vector3 offset = (a.squaredLength() * bxd + b.squaredLength() * d.cross(a) + d.squaredLength() * a.cross(b)) / (2 * det);
            const FloatType radius = offset.length();
            if(!std::isfinite(radius) || radius <= threshold)
                continue;
            const Point3 center = p0 + offset;
            const Point3 reduced = cell.absoluteToReduced(center);
            if(reduced.x() < 0 || reduced.x() >= 1 || reduced.y() < 0 || reduced.y() >= 1 || reduced.z() < 0 || reduced.z() >= 1)
                continue;

            // Every periodic image inside the extended slabs is present in the triangulation.
            FloatType coveredRadius = std::numeric_limits<FloatType>::infinity();
            for(int dim = 0; dim < 3; dim++) {
                if(cell.hasPbc(dim))
                    coveredRadius = std::min(coveredRadius, ghostLayer + cellHeights[dim] * std::min(reduced[dim], 1 - reduced[dim]));
            }
            if(radius > coveredRadius) {
                result.uncoveredCircumspheres++;
                continue;
            }
            centers.push_back(center);
            radii.push_back(radius);
        }

        if(result.uncoveredCircumspheres == 0 || ghostLayer >= maxGhostLayer) {
            if(mesh)
                buildDelaunayMesh(tessellation, simCell, mesh);
            break;
        }
        // Rebuild with a thicker layer to recover spheres defined by previously missing images.
        // Bound additional copies in thin or very sparse cells, even for arbitrarily large sliver radii.
        ghostLayer = std::min(2 * ghostLayer, maxGhostLayer);
    }

    checkDomain(positions, positionProperty, cell, a0, lat, result, coordination);
    if(result.uncoveredCircumspheres)
        result.domainProblems.push_back(DelaunayVacancyModifier::tr("discarded %1 circumspheres extending beyond the periodic image layer")
            .arg(result.uncoveredCircumspheres));

    // Stage 2: merge voids that are closer than NMS_RADIUS * a0.
    std::vector<Point3> voids;
    for(size_t i : suppressNonMaxima(centers, radii, cell, NMS_RADIUS * a0)) {
        voids.push_back(centers[i]);
        result.voidCenterSphereRadii.push_back(radii[i]);
    }
    result.numVoids = voids.size();
    result.voidCenters = voids;

    // Native geometry is only an overlay or atom annotation in v4 mode.
    if(params.v4)
        return result;
    if(!params.refine || voids.empty()) {
        result.sites = std::move(voids);
        clusterSites(cell, a0, lat, result);
        return result;
    }

    // Stage 3: group the (unmerged) void centers and fit a lattice around each group.
    const FloatType linkDistance = (lat.nnDistance + LINK_EXTRA) * a0;
    std::vector<size_t> parent(centers.size());
    std::iota(parent.begin(), parent.end(), size_t(0));
    auto findRoot = [&](size_t i) { while(parent[i] != i) { parent[i] = parent[parent[i]]; i = parent[i]; } return i; };
    {
        ConstPropertyPtr centerProperty = makePositionProperty(centers);
        CutoffNeighborFinder linkFinder(linkDistance, centerProperty, cell, {});
        for(size_t i = 0; i < centers.size(); i++) {
            for(CutoffNeighborFinder::Query q(linkFinder, i); !q.atEnd(); q.next())
                parent[findRoot(i)] = findRoot(q.current());
        }
    }
    std::map<size_t, std::vector<Point3>> groups;
    for(size_t i = 0; i < centers.size(); i++)
        groups[findRoot(i)].push_back(centers[i]);

    CutoffNeighborFinder atomFinder(LOCAL_RADIUS * a0, positionProperty, cell, {});
    std::vector<Point3> sites;
    for(const auto& group : groups) {
        this_task::throwIfCanceled();
        refineGroup(group.second, atomFinder, cell, a0, lat, sites);
    }

    // Neighboring groups can report the same site.
    std::vector<FloatType> zeroScore(sites.size(), 0);
    for(size_t i : suppressNonMaxima(sites, zeroScore, cell, NMS_RADIUS * a0))
        result.sites.push_back(sites[i]);
    clusterSites(cell, a0, lat, result);
    return result;
}

/// Annotates the original atoms with the accepted voids and fitted vacancies in their local environment.
void outputAtomNeighborhoods(Particles* atoms, const ConstPropertyPtr& positions, const SimulationCell* simCell,
                             const DetectionResult& result, bool refine)
{
    std::optional<CutoffNeighborFinder> finder;
    if(!result.voidCenters.empty() || (refine && !result.sites.empty()))
        finder.emplace(LOCAL_RADIUS * result.a0, positions, SimulationCellData(simCell), ConstPropertyPtr{});

    auto reportNeighborhood = [&](const std::vector<Point3>& sites, const QString& countName, const QString& distanceName,
                                  auto assignNearest) {
        BufferWriteAccess<int64_t, access_mode::read_write> counts(
            atoms->createProperty(DataBuffer::Uninitialized, countName, Property::Int64), DataBuffer::Uninitialized);
        BufferWriteAccess<FloatType, access_mode::read_write> distances(
            atoms->createProperty(DataBuffer::Uninitialized, distanceName, Property::FloatDefault), DataBuffer::Uninitialized);
        std::ranges::fill(counts, 0);
        std::ranges::fill(distances, -1);
        if(sites.empty())
            return;

        std::vector<size_t> lastSite(atoms->elementCount(), sites.size());
        for(size_t site = 0; site < sites.size(); site++) {
            this_task::throwIfCanceled();
            for(CutoffNeighborFinder::Query q(*finder, sites[site]); !q.atEnd(); q.next()) {
                const size_t atom = q.current();
                // Count a site once per atom, even if several periodic images lie within the cutoff.
                if(lastSite[atom] != site) {
                    lastSite[atom] = site;
                    counts[atom]++;
                }
                if(distances[atom] < 0 || q.distanceSquared() < distances[atom]) {
                    distances[atom] = q.distanceSquared();
                    assignNearest(atom, site);
                }
            }
        }
        for(FloatType& distance : distances) {
            if(distance >= 0)
                distance = std::sqrt(distance);
        }
    };

    BufferWriteAccess<FloatType, access_mode::discard_write> voidRadii(
        atoms->createProperty(DataBuffer::Uninitialized, voidRadiusProperty, Property::FloatDefault));
    std::ranges::fill(voidRadii, 0);
    reportNeighborhood(result.voidCenters, voidCountProperty, voidDistanceProperty,
        [&](size_t atom, size_t site) { voidRadii[atom] = result.voidCenterSphereRadii[site]; });

    BufferWriteAccess<int64_t, access_mode::discard_write> vacancyClusters(
        atoms->createProperty(DataBuffer::Uninitialized, vacancyClusterProperty, Property::Int64));
    std::ranges::fill(vacancyClusters, 0);
    const std::vector<Point3> noSites;
    reportNeighborhood(refine ? result.sites : noSites, vacancyCountProperty, vacancyDistanceProperty,
        [&](size_t atom, size_t site) { vacancyClusters[atom] = result.clusterIds[site]; });
}

}   // End of anonymous namespace

/******************************************************************************
* Asks the modifier whether it can be applied to the given input data.
******************************************************************************/
bool DelaunayVacancyModifier::OOMetaClass::isApplicableTo(const DataCollection& input) const
{
    return input.containsObject<Particles>() && input.containsObject<SimulationCell>();
}

/******************************************************************************
* Is called by the pipeline system before a new modifier evaluation begins.
******************************************************************************/
void DelaunayVacancyModifier::preevaluateModifier(const ModifierEvaluationRequest& request, PipelineEvaluationResult::EvaluationTypes& evaluationTypes, TimeInterval& validityInterval) const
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
Future<PipelineFlowState> DelaunayVacancyModifier::evaluateModifier(const ModifierEvaluationRequest& request, PipelineFlowState&& state)
{
    // Get input data.
    Particles* particles = state.expectMutableObject<Particles>();
    particles->verifyIntegrity();
    const SimulationCell* simCell = state.expectObject<SimulationCell>();
    if(simCell->is2D())
        throw Exception(tr("The Delaunay vacancy analysis is not supported for 2D systems."));
    if(simCell->isDegenerate())
        throw Exception(tr("The simulation cell is degenerate."));
    if(!std::isfinite(latticeConstant()) || latticeConstant() < 0)
        throw Exception(tr("The lattice constant must be finite and nonnegative."));
    if(!std::isfinite(voidCenterMarkerRadius()) || voidCenterMarkerRadius() < 0)
        throw Exception(tr("The void-center marker radius must be finite and nonnegative."));

    const Property* posProperty = particles->expectProperty(Particles::PositionProperty);
    if(useMLVacV4()) {
        if(!simCell->isAxisAligned() || !simCell->pbcX() || !simCell->pbcY() || !simCell->pbcZ()
            || simCell->cellMatrix()(0,0) <= 0 || simCell->cellMatrix()(1,1) <= 0 || simCell->cellMatrix()(2,2) <= 0)
            throw Exception(tr("Site Balance Analysis requires an axis-aligned, fully periodic box with positive lengths. Turn it off to use the classic detector."));
        if(particles->elementCount() <= (lattice() == BCC ? 14u : 12u))
            throw Exception(tr("Too few atoms for Site Balance Analysis to identify the crystal."));
    }
    const int layers = useMLVacV4() ? ((showV4Bonds() ? MLVacV4View::Reciprocal : 0)
        | (showV4Predictions() ? MLVacV4View::Missing : 0) | (showV4Assignments() ? MLVacV4View::Assignment : 0)) : 0;
    const QString viewId = QStringLiteral("mlvac-v4-neighborhood");
    const QString doubtfulId = QStringLiteral("sba-doubtful-sites");
    const bool showDoubtful = useMLVacV4() && showDoubtfulSites();
    const bool reportVacancies = useMLVacV4() || refineWithLocalLattice();
    const bool useCenterStyleForSites = outputVacancySites() && !reportVacancies && showVoidCenters();
    const bool showSeparateCenters = showVoidCenters() && !useCenterStyleForSites;

    // In interactive mode, do not perform a real computation. Instead, reuse old results if available in the pipeline cache.
    if(request.interactiveMode()) {
        // An obsolete v4 balance (or agreement flag) must not follow a change of frame or parameters.
        if(PipelineFlowState cachedState = request.modificationNode()->getCachedPipelineNodeOutput(request.time(), !useMLVacV4())) {
            const auto cached = [&](const QString& key) { return cachedState.getAttributeValue(request.modificationNode(), key); };
            if(!cached(QStringLiteral("DelaunayVacancy.lattice_constant")).isValid()
                || cached(QStringLiteral("DelaunayVacancy.v4.mode")).isValid() != useMLVacV4()
                || (useMLVacV4() && cached(QStringLiteral("DelaunayVacancy.v4.check_requested")).toBool() != verifyWithDelaunay())
                || (cached(QStringLiteral("DelaunayVacancy.lattice_constant")).toDouble() > 0
                    && (cached(QStringLiteral("DelaunayVacancy.vacancy_count")).isValid() != reportVacancies
                        || cached(QStringLiteral("DelaunayVacancy.atom_neighborhood_radius")).isValid() == outputVacancySites())))
                return std::move(state);
            if(const Particles* cachedParticles = cachedState.getObject<Particles>()) {
                if(outputVacancySites()) {
                    state.replaceObject(particles, cachedParticles);
                }
                else {
                    if(cachedParticles->getProperty(Particles::PositionProperty) != posProperty
                        || cachedState.getObject<SimulationCell>() != simCell)
                        return std::move(state);
                    for(const QString& name : {atomCoordinationProperty, voidCountProperty, voidDistanceProperty, voidRadiusProperty,
                                               vacancyCountProperty, vacancyDistanceProperty, vacancyClusterProperty}) {
                        if(const Property* property = cachedParticles->getProperty(name); property && property != particles->getProperty(name))
                            particles->createProperty(property);
                    }
                }
            }
            if(showDelaunayMesh()) {
                if(const SurfaceMesh* cachedMesh = cachedState.getObjectBy<SurfaceMesh>(request.modificationNode(), QStringLiteral("delaunay-tetrahedral-mesh")))
                    state.addObject(cachedMesh);
            }
            if(showSeparateCenters) {
                if(const Particles* cachedCenters = cachedState.getObjectBy<Particles>(request.modificationNode(), QStringLiteral("delaunay-void-centers")))
                    state.addObject(cachedCenters);
            }
            if(showDoubtful) {
                if(const Particles* cachedDoubtful = cachedState.getObjectBy<Particles>(request.modificationNode(), doubtfulId))
                    state.addObject(cachedDoubtful);
            }
            if(layers) {
                if(const Particles* patch = cachedState.getObjectBy<Particles>(request.modificationNode(), viewId))
                    state.addObject(patch);
            }
            if(const DataTable* cachedTable = cachedState.getObjectBy<DataTable>(request.modificationNode(), QStringLiteral("delaunay-vacancy-clusters")))
                state.addObject(cachedTable);
            state.adoptAttributesFrom(cachedState, request.modificationNode());
        }
        return std::move(state);
    }

    SurfaceMesh* delaunayMesh = nullptr;
    if(showDelaunayMesh()) {
        delaunayMesh = state.createObjectWithVis<SurfaceMesh>(QStringLiteral("delaunay-tetrahedral-mesh"), request.modificationNode(), delaunayMeshVis(), tr("Delaunay tetrahedral mesh"));
        // Faces are already split into the primary cell. Render these explicit pieces without wrapping again.
        delaunayMesh->setDomain(DataOORef<SimulationCell>::create(ObjectInitializationFlag::DontCreateVisElement, simCell->cellMatrix()));
    }
    Particles* voidCenterParticles = nullptr;
    if(showSeparateCenters)
        voidCenterParticles = state.createObjectWithVis<Particles>(QStringLiteral("delaunay-void-centers"), request.modificationNode(), voidCentersVis());

    Particles* doubtfulParticles = nullptr;
    if(showDoubtful)
        doubtfulParticles = state.createObjectWithVis<Particles>(doubtfulId, request.modificationNode(), doubtfulSitesVis());

    Particles* patch = nullptr;
    if(layers) {
        patch = state.createObjectWithVis<Particles>(viewId, request.modificationNode(), v4MarkersVis());
        auto bonds = DataOORef<Bonds>::create(ObjectInitializationFlag::DontCreateVisElement);
        bonds->setCreatedByNode(request.modificationNode());
        bonds->setVisElement(v4LinksVis());
        patch->setBonds(std::move(bonds));
    }

    // Perform the calculation in a separate thread.
    return asyncLaunch([
            state = std::move(state),
            particles,
            simCell,
            posProperty,
            delaunayMesh,
            voidCenterParticles,
            doubtfulParticles,
            centerSiteVis = useCenterStyleForSites ? OORef<ParticlesVis>(voidCentersVis()) : OORef<ParticlesVis>(),
            markerRadius = voidCenterMarkerRadius(),
            params = DetectionParams{lattice(), latticeConstant(), reportVacancies, useMLVacV4(), verifyWithDelaunay(),
                                     !useMLVacV4() || showDelaunayMesh() || showVoidCenters() || !outputVacancySites(),
                                     {layers, v4Focus(), patch, !outputVacancySites()}},
            outputSites = outputVacancySites(),
            createdByNode = request.modificationNodeWeak()]() mutable
    {
        TaskProgress progress(this_task::ui());
        progress.setText(tr("Detecting vacancies (Delaunay)"));

        BufferWriteAccess<int32_t, access_mode::discard_write> coordination;
        std::span<int32_t> coordinationValues;
        if(!outputSites) {
            coordination = particles->createProperty(DataBuffer::Uninitialized, atomCoordinationProperty, Property::Int32);
            coordinationValues = {coordination.begin(), coordination.end()};
            std::ranges::fill(coordinationValues, -1);
        }
        DetectionResult result = detectVacancies(BufferReadAccess<Point3>(posProperty), simCell, params, posProperty,
                                                 delaunayMesh, coordinationValues, progress);
        coordination.reset();

        if(!outputSites) {
            progress.setText(tr("Mapping Delaunay voids and vacancies to atoms"));
            outputAtomNeighborhoods(particles, posProperty, simCell, result, params.refine);
            if(result.a0 > 0)
                state.addAttribute(QStringLiteral("DelaunayVacancy.atom_neighborhood_radius"), LOCAL_RADIUS * result.a0, createdByNode);
        }

        if(outputSites && result.a0 > 0) {
            DataOORef<Particles> sites = DataOORef<Particles>::create();
            sites->setElementCount(result.sites.size());
            BufferWriteAccess<Point3, access_mode::discard_write> posAcc = sites->createProperty(Particles::PositionProperty);
            std::copy(result.sites.begin(), result.sites.end(), posAcc.begin());
            posAcc.reset();
            BufferWriteAccess<int64_t, access_mode::discard_write> clusterAcc = sites->createProperty(Particles::ClusterProperty);
            std::copy(result.clusterIds.begin(), result.clusterIds.end(), clusterAcc.begin());
            clusterAcc.reset();
            if(result.v4 && !result.v4->local) {
                BufferWriteAccess<int32_t, access_mode::discard_write> contested(
                    sites->createProperty(DataBuffer::Uninitialized, QStringLiteral("ML-VAC Contested"), Property::Int32));
                std::copy(result.v4->contested.begin(), result.v4->contested.end(), contested.begin());
            }
            if(centerSiteVis) {
                sites->setVisElement(centerSiteVis);
                voidCenterParticles = sites.get();
            }
            else {
                // One random color per cluster, reproducible from run to run.
                std::mt19937 rng(1);
                std::uniform_real_distribution<GraphicsFloatType> uniform;
                std::vector<ColorG> clusterColors(result.clusterSizes.size());
                for(ColorG& color : clusterColors)
                    color = ColorG::fromHSV(uniform(rng), GraphicsFloatType(1) - uniform(rng) * GraphicsFloatType(0.4), GraphicsFloatType(1) - uniform(rng) * GraphicsFloatType(0.3));
                BufferWriteAccess<ColorG, access_mode::discard_write> colorAcc = sites->createProperty(Particles::ColorProperty);
                for(size_t i = 0; i < result.sites.size(); i++)
                    colorAcc[i] = clusterColors[result.clusterIds[i] - 1];
                if(params.view.layers && result.v4->focus > 0) {
                    // Keep all cluster IDs. Mark just the vacancy being explained.
                    BufferWriteAccess<GraphicsFloatType, access_mode::discard_write> radius(sites->createProperty(Particles::RadiusProperty));
                    std::fill(radius.begin(), radius.end(), GraphicsFloatType(0.10 * result.a0));
                    const auto focus = result.v4->focus - 1;
                    colorAcc[focus] = ColorG(0.04, 0.81, 0.48);
                    radius[focus] = GraphicsFloatType(0.15 * result.a0);
                }
                colorAcc.reset();
            }
            state.replaceObject(particles, sites);
        }

        if(voidCenterParticles) {
            if(!centerSiteVis) {
                voidCenterParticles->setElementCount(result.voidCenters.size());
                BufferWriteAccess<Point3, access_mode::discard_write> centerPos(voidCenterParticles->createProperty(Particles::PositionProperty));
                std::copy(result.voidCenters.begin(), result.voidCenters.end(), centerPos.begin());
            }
            BufferWriteAccess<GraphicsFloatType, access_mode::discard_write> centerRadius(voidCenterParticles->createProperty(Particles::RadiusProperty));
            std::fill(centerRadius.begin(), centerRadius.end(), (GraphicsFloatType)markerRadius);
            centerRadius.reset();
            BufferWriteAccess<ColorG, access_mode::discard_write> centerColor(voidCenterParticles->createProperty(Particles::ColorProperty));
            std::fill(centerColor.begin(), centerColor.end(), ColorG(GraphicsFloatType(1), GraphicsFloatType(0.25), GraphicsFloatType(0.05)));
            centerColor.reset();
            PropertyPtr sphereRadii = Particles::OOClass().createUserProperty(DataBuffer::Uninitialized, result.voidCenters.size(), Property::FloatDefault, 1, QStringLiteral("Circumsphere Radius"));
            BufferWriteAccess<FloatType, access_mode::discard_write> sphereRadiusAcc(sphereRadii);
            std::copy(result.voidCenterSphereRadii.begin(), result.voidCenterSphereRadii.end(), sphereRadiusAcc.begin());
            sphereRadiusAcc.reset();
            voidCenterParticles->addProperty(sphereRadii);
        }

        // The local mode does not number the whole crystal, so it has no neighborhood to show.
        if(params.view.overlay && result.v4->local)
            state.removeObject(params.view.overlay);

        if(doubtfulParticles && result.v4->doubtful.empty())
            state.removeObject(doubtfulParticles);
        else if(doubtfulParticles) {
            const auto& doubtful = result.v4->doubtful;
            doubtfulParticles->setElementCount(doubtful.size());
            BufferWriteAccess<Point3, access_mode::discard_write> pos(doubtfulParticles->createProperty(Particles::PositionProperty));
            std::copy(doubtful.begin(), doubtful.end(), pos.begin());
            BufferWriteAccess<GraphicsFloatType, access_mode::discard_write> radius(doubtfulParticles->createProperty(Particles::RadiusProperty));
            std::fill(radius.begin(), radius.end(), GraphicsFloatType(0.12 * result.a0));
            BufferWriteAccess<ColorG, access_mode::discard_write> color(doubtfulParticles->createProperty(Particles::ColorProperty));
            std::fill(color.begin(), color.end(), ColorG(1, 0.85, 0.1));
        }

        // Cluster size histogram: number of clusters of each size from 1 to the largest.
        const int64_t largest = result.clusterSizes.empty() ? 0 : result.clusterSizes.front();
        PropertyPtr sizeColumn = DataTable::OOClass().createUserProperty(DataBuffer::Uninitialized, largest, Property::Int32, 1, QStringLiteral("Cluster Size"));
        PropertyPtr countColumn = DataTable::OOClass().createUserProperty(DataBuffer::Initialized, largest, Property::Int64, 1, QStringLiteral("Count"));
        {
            BufferWriteAccess<int32_t, access_mode::discard_write> sizeAcc(sizeColumn);
            std::iota(sizeAcc.begin(), sizeAcc.end(), 1);
            BufferWriteAccess<int64_t, access_mode::read_write> countAcc(countColumn);
            for(int64_t size : result.clusterSizes)
                countAcc[size - 1]++;
        }
        DataTable* table = state.createObject<DataTable>(QStringLiteral("delaunay-vacancy-clusters"), createdByNode, DataTable::BarChart,
            params.refine ? tr("Vacancy cluster sizes") : tr("Delaunay void cluster sizes"), std::move(countColumn), std::move(sizeColumn));
        table->setAxisLabelX(params.refine ? tr("Vacancies per cluster") : tr("Void centers per cluster"));
        table->setAxisLabelY(tr("Clusters"));

        if(params.refine && result.a0 > 0)
            state.addAttribute(QStringLiteral("DelaunayVacancy.vacancy_count"), QVariant::fromValue<qlonglong>(result.sites.size()), createdByNode);
        if(params.needGeometry) {
            state.addAttribute(QStringLiteral("DelaunayVacancy.uncovered_circumsphere_count"), QVariant::fromValue<qlonglong>(result.uncoveredCircumspheres), createdByNode);
            if(result.a0 > 0)
                state.addAttribute(QStringLiteral("DelaunayVacancy.void_count"), QVariant::fromValue<qlonglong>(result.numVoids), createdByNode);
        }
        state.addAttribute(QStringLiteral("DelaunayVacancy.lattice_constant"), QVariant::fromValue(result.a0), createdByNode);
        if(!result.a0Source.isEmpty())
            state.addAttribute(QStringLiteral("DelaunayVacancy.lattice_constant_source"), result.a0Source, createdByNode);
        state.addAttribute(QStringLiteral("DelaunayVacancy.cluster_count"), QVariant::fromValue<qlonglong>(result.clusterSizes.size()), createdByNode);
        state.addAttribute(QStringLiteral("DelaunayVacancy.largest_cluster_size"), QVariant::fromValue<qlonglong>(largest), createdByNode);
        if(params.needGeometry) {
            state.addAttribute(QStringLiteral("DelaunayVacancy.box_lattice_constant"), QVariant::fromValue(result.a0Box), createdByNode);
            state.addAttribute(QStringLiteral("DelaunayVacancy.lattice_fraction"), QVariant::fromValue(result.latticeFraction), createdByNode);
        }
        state.addAttribute(QStringLiteral("DelaunayVacancy.in_domain"), result.domainProblems.empty() && (!result.v4 || result.v4->certain), createdByNode);
        if(result.v4) {
            const auto& v = *result.v4;
            auto publish = [&](const QString& key, const QVariant& value) {
                state.addAttribute(QStringLiteral("DelaunayVacancy.v4.") + key, value, createdByNode);
            };
            publish(QStringLiteral("mode"), v.local ? QStringLiteral("local") : QStringLiteral("whole"));
            publish(QStringLiteral("status"), v.status());
            publish(QStringLiteral("support"), v.support);
            publish(QStringLiteral("scale_x"), v.scale.x());
            publish(QStringLiteral("scale_y"), v.scale.y());
            publish(QStringLiteral("scale_z"), v.scale.z());
            publish(QStringLiteral("certain"), v.certain);
            publish(QStringLiteral("warning_count"), v.warnings.size());
            publish(QStringLiteral("warnings"), v.warnings.join(QStringLiteral("\n")));
            publish(QStringLiteral("check_requested"), params.verify);
            QString summary = tr("Site Balance Analysis\nVacancies: %1   Clusters: %2").arg(result.sites.size()).arg(result.clusterSizes.size());
            if(v.local) {
                // There is no balance behind this count, so sites and extra atoms do not exist.
                publish(QStringLiteral("doubtful_count"), QVariant::fromValue<qlonglong>(v.doubtful.size()));
                summary += tr("\nMode: local   Status: %1\nDoubtful sites, not counted: %2").arg(v.status()).arg(v.doubtful.size());
            }
            else {
                publish(QStringLiteral("sites"), v.sites);
                publish(QStringLiteral("extra"), v.extra);
                publish(QStringLiteral("balance"), v.balance);
                publish(QStringLiteral("dropped"), v.dropped);
                publish(QStringLiteral("recombined"), v.recombined);
                summary += tr("\nMode: whole crystal   Status: %1\nExtra atoms: %2   Sites: %3\nBalance: %4 (%5)")
                    .arg(v.status()).arg(v.extra).arg(v.sites).arg(v.balance).arg(v.certain ? tr("certain") : tr("uncertain"));
            }
            if(params.view.layers && v.local)
                summary += tr("\nThe SBA neighborhood is not available in local mode.");
            else if(params.view.layers) {
                publish(QStringLiteral("focus"), v.focus);
                publish(QStringLiteral("local_bonds"), v.reciprocal);
                publish(QStringLiteral("predictions"), v.predicted);
                publish(QStringLiteral("assignments"), v.assigned);
                summary += v.focus ? tr("\nVacancy %1 of %2").arg(v.focus).arg(result.sites.size())
                                   : (v.extra ? tr("\nNo vacancy. Showing the first extra atom.") : tr("\nNo vacancy. Showing the cell center."));
                if(params.view.layers & MLVacV4View::Reciprocal)
                    summary += tr("\nReciprocal bonds: %1").arg(v.reciprocal);
                if(params.view.layers & MLVacV4View::Missing)
                    summary += tr("\nMissing-neighbor predictions: %1").arg(v.predicted);
                if(params.view.layers & MLVacV4View::Assignment)
                    summary += tr("\nLocal assignments: %1").arg(v.assigned);
            }
            // The comparison with Delaunay does not change the status of SBA.
            const bool warning = v.status() != QStringLiteral("confirmed") || !result.domainProblems.empty();
            if(!v.checkError.isEmpty()) {
                publish(QStringLiteral("check_error"), v.checkError);
                summary += tr("\nDelaunay check failed: %1").arg(v.checkError);
            }
            else if(v.delaunay >= 0) {
                publish(QStringLiteral("delaunay_count"), v.delaunay);
                publish(QStringLiteral("matched"), v.matched);
                publish(QStringLiteral("verified"), v.verified);
                summary += v.verified ? tr("\nDelaunay agrees on all sites.")
                    : tr("\nDelaunay differs: %1 vacancies, %2 matching sites. Showing SBA.").arg(v.delaunay).arg(v.matched);
            }
            if(params.verify) {
                publish(QStringLiteral("delaunay_note"), v.delaunayNote);
                if(!v.delaunayNote.isEmpty())
                    summary += tr("\nDelaunay: %1").arg(v.delaunayNote);
            }
            if(!v.warnings.empty())
                summary += tr("\n%1 SBA warning(s). First: %2").arg(v.warnings.size()).arg(v.warnings.front());
            if(!result.domainProblems.empty())
                summary += QStringLiteral("\n") + result.domainProblems.join(QStringLiteral("\n"));
            state.setStatus(PipelineStatus(warning ? PipelineStatus::Warning : PipelineStatus::Success, summary));
            return std::move(state);
        }
        const QString statusText = (params.refine
            ? tr("Found %1 vacancies in %2 clusters (lattice constant %3)")
            : tr("Found %1 Delaunay void centers in %2 clusters (lattice constant %3)"))
            .arg(result.sites.size()).arg(result.clusterSizes.size()).arg(result.a0);
        if(!(result.a0 > 0))
            state.setStatus(PipelineStatus(PipelineStatus::Warning, result.domainProblems.join(QStringLiteral(", "))));
        else if(result.domainProblems.empty())
            state.setStatus(PipelineStatus(PipelineStatus::Success, statusText));
        else
            state.setStatus(PipelineStatus(PipelineStatus::Warning, statusText + tr("\nOutside the validated domain, the count may be wrong: ") + result.domainProblems.join(QStringLiteral("; ")) + QStringLiteral(".")));
        return std::move(state);
    });
}

}   // End of namespace
