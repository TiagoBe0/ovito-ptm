#include <kink/particles/Particles.h>
#include "MLVacV4.h"
#include <kink/particles/objects/Particles.h>
#include <kink/particles/objects/Bonds.h>

#include "MLVacCrystal.h"
#include <kink/delaunay/DelaunayTessellation.h>
#include <optional>

namespace Kink {

namespace {

// A second Particles object keeps the diagnostic markers out of the vacancy count,
// the cluster histogram and the atom properties consumed by subsequent modifiers.
void populateView(const MLVac::Result& graph, const MLVacV4View& view, const SimulationCellData& cell, FloatType a0,
                  const std::vector<Point3>& vacancies, MLVacV4Result& result)
{
    enum Role
    {
        Atom,
        Prediction,
        FittedSite,
        Extra,
        Vacancy
    };
    enum Link
    {
        Reciprocal,
        Missing,
        Assignment,
        Tree
    };
    const auto& nodes = graph.nodes;
    const auto& edges = graph.links;
    result.focus = graph.focus;
    Particles* patch = view.overlay;
    const bool markVacancy = view.keepAtoms && result.focus > 0;
    patch->setElementCount(nodes.size() + markVacancy);
    const bool fitting = view.layers & MLVacV4View::Assignment;
    const ColorG colors[] = {ColorG(0.22, 0.56, 0.86), ColorG(1, 0.59, 0.05), ColorG(0.67, 0.36, 1), ColorG(0.98, 0.16, 0.42),
                             ColorG(0.04, 0.81, 0.48)};
    const double radii[] = {fitting ? 0.024 : 0.063, 0.036, 0.023, 0.109, 0.15};
    {
        BufferWriteAccess<Point3, access_mode::discard_write> pos = patch->createProperty(Particles::PositionProperty);
        BufferWriteAccess<ColorG, access_mode::discard_write> color = patch->createProperty(Particles::ColorProperty);
        BufferWriteAccess<GraphicsFloatType, access_mode::discard_write> radius = patch->createProperty(Particles::RadiusProperty);
        BufferWriteAccess<int32_t, access_mode::discard_write> role(
            patch->createProperty(DataBuffer::Uninitialized, QStringLiteral("ML-VAC Role"), Property::Int32));
        BufferWriteAccess<int32_t, access_mode::discard_write> degree(
            patch->createProperty(DataBuffer::Uninitialized, QStringLiteral("Reciprocal Neighbors"), Property::Int32));
        BufferWriteAccess<int64_t, access_mode::discard_write> number(
            patch->createProperty(DataBuffer::Uninitialized, QStringLiteral("Lattice Site"), Property::Int64));
        for(size_t n = 0; n < nodes.size(); ++n) {
            const auto& row = nodes[n];
            int type = row.role;
            if(type < Atom || type > Extra) throw Exception(QObject::tr("Invalid SBA marker."));
            for(int dim = 0; dim < 3; ++dim) {
                double coordinate = row.position[dim];
                if(!(coordinate >= 0 && coordinate < cell.cellMatrix()(dim, dim)))
                    throw Exception(QObject::tr("Invalid SBA marker position."));
                pos[n][dim] = cell.cellMatrix()(dim, 3) + coordinate;
            }
            role[n] = type;
            degree[n] = row.degree;
            number[n] = row.site;
            color[n] = colors[type];
            radius[n] = a0 * radii[type];
            if(type == FittedSite) ++result.assigned;
            if(type == Prediction) ++result.predicted;
        }
        if(markVacancy) {
            const auto n = nodes.size();
            pos[n] = vacancies[result.focus - 1];
            role[n] = Vacancy;
            degree[n] = -1;
            number[n] = 0;
            color[n] = colors[Vacancy];
            radius[n] = a0 * radii[Vacancy];
        }
    }

    auto* bonds = patch->makeBondsMutable();
    bonds->setElementCount(edges.size());
    const ColorG lineColors[] = {ColorG(0.33, 0.55, 0.72), colors[Prediction], colors[FittedSite], ColorG(0.02, 0.78, 0.9)};
    const double widths[] = {0.013, 0.032, 0.022, 0.027};
    BufferWriteAccess<ParticleIndexPair, access_mode::discard_write> topology = bonds->createProperty(Bonds::TopologyProperty);
    BufferWriteAccess<ColorG, access_mode::discard_write> color = bonds->createProperty(Bonds::ColorProperty);
    BufferWriteAccess<GraphicsFloatType, access_mode::discard_write> width = bonds->createProperty(Bonds::WidthProperty);
    BufferWriteAccess<Vector3I, access_mode::discard_write> shifts = bonds->createProperty(Bonds::PeriodicImageProperty);
    BufferWriteAccess<int32_t, access_mode::discard_write> kind(
        bonds->createProperty(DataBuffer::Uninitialized, QStringLiteral("ML-VAC Link"), Property::Int32));
    BufferReadAccess<Point3> pos(patch->expectProperty(Particles::PositionProperty));
    for(size_t n = 0; n < edges.size(); ++n) {
        const auto [a, b, type] = edges[n];
        if(a < 0 || b < 0 || size_t(a) >= nodes.size() || size_t(b) >= nodes.size() || a == b || type < Reciprocal || type > Tree)
            throw Exception(QObject::tr("Invalid SBA link."));
        topology[n] = {a, b};
        kind[n] = type;
        color[n] = lineColors[type];
        width[n] = a0 * widths[type];
        for(int dim = 0; dim < 3; ++dim) shifts[n][dim] = std::lround((pos[a][dim] - pos[b][dim]) / cell.cellMatrix()(dim, dim));
        if(type == Reciprocal || type == Tree) ++result.reciprocal;
    }
}

// Geogram supplies the tetrahedra in the same strain-corrected cell as v4. The points lie inside the box.
// The ML-VAC absolute cutoffs are separate from the classic overlay.
MLVac::Points holeCenters(const MLVac::Points& x, MLVac::V L, double a0, bool bcc, TaskProgress& progress)
{
    auto cell = DataOORef<SimulationCell>::create(ObjectInitializationFlag::DontCreateVisElement,
                                                  Box3(Point3::Origin(), Point3(L[0], L[1], L[2])), true, true, true);
    std::vector<Point3> positions;
    positions.reserve(x.size());
    for(auto p : x) positions.emplace_back(p[0], p[1], p[2]);
    const double threshold = .5 * a0 * (bcc ? std::sqrt(5.) / 4 + std::sqrt(.75) : .5 + std::sqrt(.5));
    MLVac::Points centers;
    for(double pad = 6;; pad *= 2) {
        DelaunayTessellation tess;
        tess.generateTessellation(cell, positions.data(), positions.size(), pad, false, nullptr, progress);
        centers.clear();
        bool grow = false;
        for(auto t : tess.cells()) {
            this_task::throwIfCanceled();
            if(!tess.isFiniteCell(t)) continue;
            const auto p = tess.vertexPosition(tess.cellVertex(t, 0));
            const auto a = tess.vertexPosition(tess.cellVertex(t, 1)) - p;
            const auto b = tess.vertexPosition(tess.cellVertex(t, 2)) - p;
            const auto c = tess.vertexPosition(tess.cellVertex(t, 3)) - p;
            const auto det = a.dot(b.cross(c));
            if(std::abs(det) <= 1.e-8) continue;
            const auto offset =
                (a.squaredLength() * b.cross(c) + b.squaredLength() * c.cross(a) + c.squaredLength() * a.cross(b)) / (2 * det);
            double r = offset.length();
            if(!(r > threshold)) continue;
            const auto q = p + offset;
            if(q.x() >= 0 && q.x() < L[0] && q.y() >= 0 && q.y() < L[1] && q.z() >= 0 && q.z() < L[2]) {
                centers.push_back({q.x(), q.y(), q.z()});
                grow |= r >= pad;
            }
        }
        if(!grow) break;
        if(2 * pad > .5 * std::min({L[0], L[1], L[2]})) throw Exception(QObject::tr("Delaunay hole reaches the periodic image limit."));
    }
    return centers;
}

}  // namespace

MLVacV4Result runMLVacV4(const BufferReadAccess<Point3>& positions, const SimulationCellData& cell, FloatType a0, bool bcc, bool verify,
                         std::vector<Point3>& vacancies, const MLVacV4View& view, TaskProgress& progress)
{
    const Point3 origin = Point3::Origin() + cell.cellMatrix().translation();
    MLVac::V box{cell.cellMatrix()(0, 0), cell.cellMatrix()(1, 1), cell.cellMatrix()(2, 2)};
    MLVac::Points x;
    x.reserve(positions.size());
    for(const auto& p : positions) {
        const Vector3 d = p - origin;
        x.push_back({d.x(), d.y(), d.z()});
    }
    auto check = [] { this_task::throwIfCanceled(); };
    MLVac::Result data;
    // The local mode and the verification use the same holes.
    std::optional<MLVac::Points> centers;
    const MLVac::Holes holes = [&](const MLVac::Points& points, MLVac::V L) {
        centers = holeCenters(points, L, a0, bcc, progress);
        return *centers;
    };
    try {
        data = MLVac::analyse(verify ? x : std::move(x), box, a0, bcc, view.layers, view.focus, holes, check);
    }
    catch(const std::runtime_error& ex) {
        throw Exception(QObject::tr("Site Balance Analysis failed. %1").arg(QString::fromUtf8(ex.what())));
    }
    MLVacV4Result result;
    result.local = data.mode == MLVac::Mode::Local;
    result.aligned = data.aligned;
    result.support = data.support;
    result.sites = data.sites;
    result.extra = data.extra;
    result.balance = result.local ? 0 : data.sites - qint64(positions.size());
    result.certain = data.certain;
    result.dropped = data.dropped;
    result.recombined = data.recombined;
    result.scale = Vector3(data.scale[0], data.scale[1], data.scale[2]);
    for(const auto& warning : data.warnings) result.warnings.push_back(QString::fromStdString(warning));
    result.contested.assign(data.contested.begin(), data.contested.end());
    for(auto p : data.vacancies) vacancies.push_back(origin + Vector3(p[0], p[1], p[2]));
    for(auto p : data.doubtful) result.doubtful.push_back(origin + Vector3(p[0], p[1], p[2]));
    if(view.overlay) populateView(data, view, cell, a0, vacancies, result);
    if(verify && !data.aligned) {
        result.delaunayNote = QObject::tr("Not applied: the cube axes of the crystal are not those of the box, or are not seen.");
    }
    else if(verify) {
        progress.setText(QObject::tr("Checking SBA sites with Delaunay"));
        try {
            const auto L = box * data.scale;
            for(auto& p : x) p = (p.wrap(box) * data.scale).wrap(L);
            std::sort(x.begin(), x.end());
            if(!centers) centers = holeCenters(x, L, a0, bcc, progress);
            bool torn = false;
            auto other = MLVac::fitVoids(x, L, std::move(*centers), a0, bcc, torn, check);
            for(auto& p : other) p = (p / data.scale).wrap(box);
            if(torn) result.delaunayNote = QObject::tr("A group of vacancies is too wide for this box and the Delaunay count is probably too high.");
            result.delaunay = other.size();
            result.matched = MLVac::matches(data.vacancies, other, box, check);
            result.verified = result.matched == result.delaunay && result.matched == qint64(vacancies.size());
        }
        catch(const Exception& ex) {
            check();
            result.checkError = ex.messages().join(QStringLiteral(" "));
        }
        catch(const std::runtime_error& ex) {
            check();
            result.checkError = QString::fromUtf8(ex.what());
        }
    }
    return result;
}

}  // namespace Kink
