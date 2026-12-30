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
#include <kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.h>
#include <kink/particles/objects/Particles.h>
#include <kink/particles/objects/Bonds.h>
#include <kink/particles/export/lammps/LAMMPSDumpExporter.h>
#include <kink/mesh/surface/SurfaceMeshReadAccess.h>
#include <kink/mesh/surface/SurfaceMeshVis.h>
#include <kink/core/dataset/data/mesh/TriangleMesh.h>
#include <kink/stdobj/table/DataTable.h>
#include <kink/stdobj/io/DataTableExporter.h>
#include <kink/stdobj/simcell/SimulationCell.h>
#include <kink/core/app/StandaloneApplication.h>
#include <kink/core/dataset/DataSetContainer.h>
#include <kink/core/dataset/io/FileImporter.h>
#include <kink/core/dataset/io/FileSource.h>
#include <kink/core/dataset/io/FileSourceImporter.h>
#include <kink/core/dataset/pipeline/ModificationNode.h>
#include <kink/core/dataset/pipeline/PipelineEvaluationRequest.h>
#include <kink/core/dataset/scene/Pipeline.h>
#include <kink/core/dataset/scene/Scene.h>
#include <kink/core/rendering/FrameGraph.h>
#include <kink/core/rendering/ParticlePrimitive.h>
#include <kink/core/rendering/RendererResourceCache.h>
#include <kink/core/utilities/Exception.h>
#include <kink/core/utilities/io/ObjectSaveStream.h>
#include <kink/core/utilities/io/ObjectLoadStream.h>
#include <kink/core/utilities/concurrent/MainThreadOperation.h>
#include "DelaunayVacancySelfTestService.h"
#include "MLVacCrystal.h"
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTextStream>
#include <complex>
#include <numbers>
#include <random>
#include <set>

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(DelaunayVacancySelfTestService);

namespace {

/// One crystal: periodic cubic cell of N^3 unit cells with the given basis.
struct Crystal {
    const char* name;
    DelaunayVacancyModifier::LatticeType lattice;
    double a0;
    int n;
    std::vector<std::array<double,3>> basis;
};

const Crystal BCC_FE = {"BCC Fe", DelaunayVacancyModifier::BCC, 2.862, 8, {{0,0,0}, {0.5,0.5,0.5}}};
const Crystal FCC_CU = {"FCC Cu", DelaunayVacancyModifier::FCC, 3.615, 6, {{0,0,0}, {0.5,0.5,0}, {0.5,0,0.5}, {0,0.5,0.5}}};

/// Lattice sites of the crystal as positions, in generation order.
std::vector<std::array<double,3>> sitesOf(const Crystal& c)
{
    std::vector<std::array<double,3>> sites;
    for(int i = 0; i < c.n; i++) for(int j = 0; j < c.n; j++) for(int k = 0; k < c.n; k++)
        for(const auto& b : c.basis)
            sites.push_back({(i + b[0]) * c.a0, (j + b[1]) * c.a0, (k + b[2]) * c.a0});
    return sites;
}

double dist2(const std::array<double,3>& a, const std::array<double,3>& b, double L)
{
    double s = 0;
    for(int d = 0; d < 3; d++) {
        double x = a[d] - b[d];
        x -= L * std::round(x / L);
        s += x * x;
    }
    return s;
}

/// Index of the lattice site closest to p.
size_t siteNear(const std::vector<std::array<double,3>>& sites, const std::array<double,3>& p, double L)
{
    size_t best = 0;
    for(size_t i = 1; i < sites.size(); i++)
        if(dist2(sites[i], p, L) < dist2(sites[best], p, L)) best = i;
    return best;
}

/// A test case: sites to remove (given as points; the nearest site is removed).
struct Case {
    const char* name;
    std::vector<std::array<double,3>> removed;      // In units of a0.
    double scale = 1;
    double stretchZ = 1;
};

/// Writes one dump frame per case. Frame 0 is the perfect crystal.
void writeDump(const QString& path, const Crystal& c, const std::vector<Case>& cases)
{
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(QStringLiteral("Cannot write test dump %1").arg(path));
    QTextStream out(&file);
    out.setRealNumberPrecision(10);
    const double L = c.n * c.a0;
    const auto sites = sitesOf(c);
    const double jitter = 0.017 * c.a0;     // ~0.05 A for Fe, comparable to thermal displacements at 300 K.
    for(size_t frame = 0; frame < cases.size(); frame++) {
        std::mt19937 rng(777 + (unsigned)frame);
        std::uniform_real_distribution<double> noise(-jitter, jitter);
        std::vector<char> removed(sites.size(), 0);
        for(const auto& r : cases[frame].removed)
            removed[siteNear(sites, {r[0] * c.a0, r[1] * c.a0, r[2] * c.a0}, L)] = 1;
        size_t count = std::count(removed.begin(), removed.end(), 0);
        out << "ITEM: TIMESTEP\n" << frame << "\n";
        out << "ITEM: NUMBER OF ATOMS\n" << count << "\n";
        out << "ITEM: BOX BOUNDS pp pp pp\n";
        for(int dim = 0; dim < 3; dim++)
            out << "0 " << L * cases[frame].scale * (dim == 2 ? cases[frame].stretchZ : 1) << "\n";
        out << "ITEM: ATOMS id type x y z\n";
        int id = 1;
        for(size_t s = 0; s < sites.size(); s++) {
            if(removed[s]) continue;
            out << id++ << " 1";
            for(int dim = 0; dim < 3; ++dim)
                out << " " << (sites[s][dim] + noise(rng)) * cases[frame].scale * (dim == 2 ? cases[frame].stretchZ : 1);
            out << "\n";
        }
    }
}

bool check(const QString& name, bool ok, const QString& detail)
{
    if(ok)
        qInfo().noquote() << "  PASS" << name << ":" << detail;
    else
        qCritical().noquote() << "  FAIL" << name << ":" << detail;
    return ok;
}

/// Evaluates a freshly created modifier on one frame of the given file. The pipeline is returned in `pipeline` because
/// the attributes of the output are keyed by the modification node, which lives only as long as the pipeline.
PipelineFlowState evaluate(const QUrl& url, DelaunayVacancyModifier::LatticeType lattice, bool refine, int frame, OORef<Pipeline>& pipeline, ModificationNode*& node, bool visualize = false, bool replaceAtoms = true, FloatType a0 = 0)
{
    OORef<FileSourceImporter> importer = dynamic_object_cast<FileSourceImporter>(FileImporter::autodetectFileFormat(url).blockForResult());
    if(!importer)
        throw Exception(QStringLiteral("Could not detect the format of the test dump."));
    importer->setMultiTimestepFile(true);
    OORef<FileSource> source = OORef<FileSource>::create();
    source->setSource({url}, std::move(importer), false);
    (void) source->updateListOfFrames().blockForResult();
    pipeline = OORef<Pipeline>::create();
    pipeline->setHead(source);
    OORef<DelaunayVacancyModifier> mod = OORef<DelaunayVacancyModifier>::create();
    mod->setUseMLVacV4(false);
    mod->setLattice(lattice);
    mod->setRefineWithLocalLattice(refine);
    mod->setOutputVacancySites(replaceAtoms);
    mod->setLatticeConstant(a0);
    mod->setShowDelaunayMesh(visualize);
    mod->setShowVoidCenters(visualize);
    node = pipeline->applyModifier(AnimationTime::fromFrame(0), false, mod);
    return pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(frame), true, false)).blockForResult();
}

QVariant attribute(const PipelineFlowState& state, ModificationNode* node, const char* name)
{
    const QVariant value = state.getAttributeValue(node, QLatin1String(name));
    if(!value.isValid())
        throw Exception(QStringLiteral("The attribute %1 is missing from the pipeline output: %2").arg(QLatin1String(name)).arg(state.status().text()));
    return value;
}

/// Save and reload v4 and the dormant settings of the classic detector.
bool checkSavedMode()
{
    auto mod = OORef<DelaunayVacancyModifier>::create();
    // New modifiers use SBA. Scenes without the field keep the classic detector (see the legacy scene check).
    if(!mod->useMLVacV4() || !mod->showDoubtfulSites() || !mod->verifyWithDelaunay() || mod->showV4Bonds() || mod->showV4Predictions()
        || mod->showV4Assignments() || mod->v4Focus() != 1)
        return false;
    mod->setShowDoubtfulSites(false);
    mod->setVerifyWithDelaunay(false);
    mod->setShowV4Bonds(true);
    mod->setShowV4Predictions(true);
    mod->setShowV4Assignments(true);
    mod->setV4Focus(3);
    mod->setRefineWithLocalLattice(false);
    mod->setLattice(DelaunayVacancyModifier::FCC);
    QByteArray bytes;
    {
        QDataStream data(&bytes, QIODevice::WriteOnly);
        ObjectSaveStream stream(data);
        stream.saveObject(mod.get());
        stream.close();
    }
    auto load = [](const QByteArray& saved) {
        QDataStream data(saved);
        ObjectLoadStream stream(data);
        auto loaded = stream.loadObject<DelaunayVacancyModifier>();
        stream.close();
        return loaded;
    };
    mod = load(bytes);
    // A scene without the field, as those saved before SBA existed: the loader skips a field that it does not know.
    const auto older = load(QByteArray(bytes).replace("useMLVacV4", "noSuchName"));
    const bool classic = check(QStringLiteral("scene saved before SBA"), bytes.contains("useMLVacV4")
        && !older->useMLVacV4() && older->lattice() == DelaunayVacancyModifier::FCC && older->doubtfulSitesVis(), QStringLiteral("classic detector"));
    return classic & check(QStringLiteral("ML-VAC v4 saved settings"),
        mod->useMLVacV4() && !mod->verifyWithDelaunay() && !mod->refineWithLocalLattice()
        && !mod->showDoubtfulSites() && mod->doubtfulSitesVis() && mod->v4MarkersVis() && mod->v4LinksVis()
        && mod->showV4Bonds() && mod->showV4Predictions() && mod->showV4Assignments() && mod->v4Focus() == 3
        && mod->lattice() == DelaunayVacancyModifier::FCC, QStringLiteral("v4 only, FCC, classic fit off"));
}

/// Check the geometry submitted to the renderer, including the two colored half-cylinders per link.
bool checkNeighborhoodRendering(const PipelineFlowState& state, Pipeline* pipeline, const Particles* patch)
{
    if(!patch || !patch->bonds()) return false;
    auto cache = std::make_shared<RendererResourceCache>();
    auto graph = OORef<FrameGraph>::create(cache->acquireResourceFrame(), AnimationTime::fromFrame(1),
        ViewProjectionParameters{}, QSize(640, 480), false, false, false, QImage::Format_ARGB32, 1.0);
    auto sceneNode = OORef<SceneNode>::create();
    sceneNode->setPipeline(pipeline);
    auto render = [&](DataVis* vis, const ConstDataObjectPath& path) {
        auto result = vis->render(path, state, *graph, sceneNode);
        if(auto* pending = std::get_if<Future<PipelineStatus>>(&result))
            (void) pending->blockForResult();
    };
    render(patch->visElement<ParticlesVis>(), {patch});
    render(patch->bonds()->visElement<BondsVis>(), {patch, patch->bonds()});
    size_t markers = 0, cylinders = 0;
    for(const auto& group : graph->commandGroups()) {
        for(const auto& command : group.commands()) {
            if(const auto* particles = dynamic_cast<const ParticlePrimitive*>(command.primitive()))
                if(particles->colors() && particles->radii()) markers += particles->positions()->size();
            if(const auto* links = dynamic_cast<const CylinderPrimitive*>(command.primitive()))
                if(links->colors() && links->widths()) cylinders += links->basePositions()->size();
        }
    }
    return check(QStringLiteral("v4 rendered neighborhood"),
        markers == patch->elementCount() && cylinders == 2 * patch->bonds()->elementCount(),
        QStringLiteral("%1 markers and %2 half-links").arg(markers).arg(cylinders));
}

/// Exercise the native kernel independently from the pipeline and file importer.
bool checkNativeV4()
{
    using namespace MLVac;
    const auto cancel = []{ this_task::throwIfCanceled(); };
    const V box{7,7,7};
    bool ok = check(QStringLiteral("v4 periodic one-to-one verification"),
        matches({}, {}, box, cancel) == 0
        && matches({{}}, {{}}, box, cancel) == 1
        && matches({{}}, {{1.2,0,0}}, box, cancel) == 0
        && matches({{}}, {{std::nextafter(1.2,0.),0,0}}, box, cancel) == 1
        && matches({{.1,0,0},{.2,0,0}}, {{},{3,0,0}}, box, cancel) == 1
        && matches({{},{.9,0,0}}, {{},{6.4,0,0}}, box, cancel) == 2,
        QStringLiteral("strict cutoff and augmenting paths"));
    for(const Crystal* crystal : {&BCC_FE, &FCC_CU}) {
        const auto& c = *crystal;
        const bool bcc = c.lattice == DelaunayVacancyModifier::BCC;
        const double length = c.n * c.a0;
        const V L{length, length, 1.3 * length};
        Points x;
        for(auto a : sitesOf(c))
            x.push_back({a[0],a[1],a[2]*1.3});
        auto evaluate = [&](int layers) { return analyse(x, L, c.a0, bcc, layers, 8, {}, cancel); };
        auto perfect = evaluate(7);
        ok &= check(QStringLiteral("%1 native perfect crystal").arg(c.name),
            perfect.focus == 0 && perfect.vacancies.empty() && !perfect.extra && !perfect.links.empty(),
            QStringLiteral("zero vacancies and cell-center neighborhood"));
        if(bcc) {
            x.push_back({length*0.3125,length*.5,L[2]*.5});
            auto extra = evaluate(7);
            ok &= check(QStringLiteral("v4 extra atom without vacancy"),
                extra.extra == 1 && !extra.focus && extra.vacancies.empty()
                && std::count_if(extra.nodes.begin(), extra.nodes.end(), [](auto& node){ return node.role == 3; }) == 1,
                QStringLiteral("first extra atom is visible"));
            x.pop_back();
        }
        x.erase(x.begin());
        auto plain = evaluate(0);
        std::reverse(x.begin(), x.end());  // Atom order must not affect site or cluster order.
        for(int layers : {1,2,4,7}) {
            auto result = evaluate(layers);
            bool valid = result.focus == 1 && plain.vacancies.size() == 1 && plain.nodes.empty()
                && plain.links.empty() && result.vacancies == plain.vacancies && result.contested == plain.contested
                && result.sites == plain.sites && result.extra == plain.extra && result.warnings == plain.warnings;
            int predictions = 0;
            for(auto& node : result.nodes) {
                if(node.role == 1) {
                    ++predictions;
                    valid &= node.position.delta(L).norm() < 1e-5;
                }
                if(node.role == 2) valid &= (layers & 4) != 0;
            }
            for(auto& edge : result.links)
                valid &= (layers & (edge.type == 3 ? 1 : 1 << edge.type)) != 0;
            valid &= predictions == ((layers & 2) ? (bcc ? 14 : 12) : 0);
            ok &= check(QStringLiteral("%1 independent v4 layers %2").arg(c.name).arg(layers), valid,
                QStringLiteral("%1 periodic predictions").arg(predictions));
        }
    }
    return ok;
}

/// A crystal turned 45 degrees from the box, whose {110} planes give a false {200} peak, and a group of holes wider
/// than half the box, which the Delaunay fit counts wrong.
bool checkOrientationAndWidth()
{
    using namespace MLVac;
    const auto cancel = []{ this_task::throwIfCanceled(); };
    const double a0 = 2.86;
    std::mt19937 rng(5);
    std::normal_distribution<double> noise(0, 0.05);
    auto shaken = [&](V p, V L) { return (p + V{noise(rng), noise(rng), noise(rng)}).wrap(L); };
    bool ok = true;
    for(bool bcc : {true, false}) {
        // Axes [110], [-110] and [001]: a centered cell of sides a0/sqrt(2), a0/sqrt(2) and a0.
        const double side = a0 * std::sqrt(.5);
        const V L{16 * side, 16 * side, 11 * a0};
        Points x;
        for(int i = 0; i < 16; ++i) for(int j = 0; j < 16; ++j) for(int k = 0; k < 22; ++k) {
            // BCC: atoms where i + j and k have the same parity. FCC: every other layer is moved by half a side.
            const double odd = !bcc && k % 2 ? .5 : 0;
            if(!bcc || (i + j + k) % 2 == 0)
                x.push_back(V{(i + odd) * side, (j + odd) * side, k * .5 * a0});
        }
        const size_t perfect = x.size();
        const Points removed{x[perfect / 3], x[perfect / 2 + 40]};
        std::erase_if(x, [&](V p) { return p == removed[0] || p == removed[1]; });
        for(V& p : x) p = shaken(p, L);
        const auto r = analyse(x, L, a0, bcc, 0, 1, {}, cancel);
        ok &= check(QStringLiteral("turned %1 crystal").arg(bcc ? "BCC" : "FCC"),
            r.mode == Mode::Whole && !r.aligned && r.certain && !r.warnings.empty() && r.vacancies.size() == 2 && r.extra == 0
            && r.scale == V{1, 1, 1} && matches(r.vacancies, removed, L, cancel) == 2,
            QStringLiteral("%1 vacancies, %2 sites of %3").arg(r.vacancies.size()).arg(r.sites).arg(perfect));
    }
    // Above 20000 atoms the scan for the {200} peak uses a sample, but the scale is where all the atoms peak.
    {
        const int cells = 24;
        const V strain{1.01, .99, 1.02}, L = V{cells * a0, cells * a0, cells * a0} * strain;
        std::normal_distribution<double> hot(0, .25);
        Points x;
        for(int i = 0; i < cells; ++i) for(int j = 0; j < cells; ++j) for(int k = 0; k < cells; ++k)
            for(double b : {0., .5}) x.push_back((V{i + b, j + b, k + b} * a0 * strain + V{hot(rng), hot(rng), hot(rng)}).wrap(L));
        const auto r = analyse(x, L, a0, true, 0, 1, {}, cancel);
        bool top = true;
        for(int k = 0; k < 3; ++k) {
            auto peak = [&](double factor) {
                std::complex<double> sum;
                for(V p : x) sum += std::polar(1., 4 * std::numbers::pi * p[k] * r.scale[k] * factor / a0);
                return std::abs(sum);
            };
            top &= peak(1) > peak(1 - 1e-5) && peak(1) > peak(1 + 1e-5);
        }
        ok &= check(QStringLiteral("scale of %1 atoms").arg(x.size()), top, QStringLiteral("%1, %2, %3").arg(r.scale[0]).arg(r.scale[1]).arg(r.scale[2]));
    }
    // Hole centers of an isolated and of an elongated group.
    const V L{20 * a0, 20 * a0, 20 * a0};
    Points x;
    for(int i = 0; i < 20; ++i) for(int j = 0; j < 20; ++j) for(int k = 0; k < 20; ++k)
        for(double b : {0., .5}) x.push_back(V{i + b, j + b, k + b} * a0);
    for(int length : {4, 12}) {
        Points centers;
        for(int i = 0; i < length; ++i) centers.push_back(V{i + 0., 0, 0} * a0);
        bool torn = false;
        fitVoids(x, L, centers, a0, true, torn, cancel);
        ok &= check(QStringLiteral("group of holes %1 cells long").arg(length), torn == (length == 12), QStringLiteral("torn = %1").arg(torn));
    }
    return ok;
}

/// Exercise the same pipeline across mode changes.
bool checkMLVacV4(const QUrl& url, const Crystal& crystal)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    auto classic = evaluate(url, crystal.lattice, false, 2, pipeline, node);
    auto* mod = dynamic_object_cast<DelaunayVacancyModifier>(node->modifier());
    if(!mod || mod->useMLVacV4() || !mod->verifyWithDelaunay())
        return false;
    auto frame = [&](int index, bool interactive = false) {
        return pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(index), true, interactive)).blockForResult();
    };
    mod->setUseMLVacV4(true);
    auto combined = frame(2);
    const auto* sites = combined.expectObject<Particles>();
    bool ok = check(QStringLiteral("v4 first-neighbor pair"),
        sites->elementCount() == 2 && sites->getProperty(QStringLiteral("ML-VAC Contested"))
        && attribute(combined, node, "DelaunayVacancy.v4.sites").toULongLong() == sitesOf(crystal).size()
        && attribute(combined, node, "DelaunayVacancy.v4.extra").toLongLong() == 0
        && attribute(combined, node, "DelaunayVacancy.v4.balance").toLongLong() == 2
        && attribute(combined, node, "DelaunayVacancy.v4.certain").toBool()
        && attribute(combined, node, "DelaunayVacancy.v4.mode").toString() == QStringLiteral("whole")
        && attribute(combined, node, "DelaunayVacancy.v4.status").toString() == QStringLiteral("confirmed")
        && attribute(combined, node, "DelaunayVacancy.v4.verified").toBool()
        && attribute(combined, node, "DelaunayVacancy.v4.matched").toLongLong() == 2
        && attribute(combined, node, "DelaunayVacancy.cluster_count").toLongLong() == 1, combined.status().text());

    mod->setVerifyWithDelaunay(false);
    auto preview = frame(2, true);
    ok &= check(QStringLiteral("v4 verification cache"),
        !preview.getAttributeValue(node, QStringLiteral("DelaunayVacancy.v4.verified")).isValid(), preview.status().text());
    mod->setLatticeConstant(crystal.a0);
    const auto patchId = QStringLiteral("mlvac-v4-neighborhood");
    const auto plain = frame(1);
    mod->setShowV4Bonds(true);
    mod->setShowV4Predictions(true);
    mod->setShowV4Assignments(true);
    mod->setV4Focus(2);
    auto illustrated = frame(1);
    const auto* patch = illustrated.getObjectBy<Particles>(node, patchId);
    const int expected = crystal.lattice == DelaunayVacancyModifier::BCC ? 14 : 12;
    ok &= check(QStringLiteral("v4 single vacancy neighborhood"),
        patch && patch->bonds() && patch->getProperty(QStringLiteral("Lattice Site"))
        && patch->getProperty(QStringLiteral("Reciprocal Neighbors"))
        && patch->bonds()->getProperty(QStringLiteral("ML-VAC Link"))
        && illustrated.expectObject<Particles>()->elementCount() == 1
        && BufferReadAccess<Point3>(plain.expectObject<Particles>()->expectProperty(Particles::PositionProperty))[0]
            == BufferReadAccess<Point3>(illustrated.expectObject<Particles>()->expectProperty(Particles::PositionProperty))[0]
        && attribute(illustrated, node, "DelaunayVacancy.v4.focus").toInt() == 1
        && attribute(illustrated, node, "DelaunayVacancy.v4.local_bonds").toInt() > 0
        && attribute(illustrated, node, "DelaunayVacancy.v4.predictions").toInt() == expected
        && attribute(illustrated, node, "DelaunayVacancy.v4.assignments").toInt() > 0, illustrated.status().text());
    ok &= checkNeighborhoodRendering(illustrated, pipeline, patch);
    auto stretched = frame(7);
    patch = stretched.getObjectBy<Particles>(node, patchId);
    bool periodic = false, valid = true;
    if(patch && patch->bonds()) {
        const auto* links = patch->bonds();
        BufferReadAccess<Point3> pos(patch->expectProperty(Particles::PositionProperty));
        BufferReadAccess<ParticleIndexPair> pairs(links->expectProperty(Bonds::TopologyProperty));
        BufferReadAccess<Vector3I> shifts(links->expectProperty(Bonds::PeriodicImageProperty));
        const auto& cell = stretched.expectObject<SimulationCell>()->cellMatrix();
        for(size_t i = 0; i < links->elementCount(); ++i) {
            Vector3 d = pos[pairs[i][1]] - pos[pairs[i][0]];
            for(int axis = 0; axis < 3; ++axis)
                d[axis] += shifts[i][axis] * cell(axis, axis);
            periodic |= shifts[i] != Vector3I::Zero();
            valid &= d.length() < 1.5 * crystal.a0;
        }
    }
    ok &= check(QStringLiteral("v4 periodic neighborhood"),
        valid && periodic && attribute(stretched, node, "DelaunayVacancy.v4.focus").toInt() == 2, stretched.status().text());
    ok &= check(QStringLiteral("v4 stretched periodic 2NN pair"),
        attribute(stretched, node, "DelaunayVacancy.vacancy_count").toLongLong() == 2
        && attribute(stretched, node, "DelaunayVacancy.cluster_count").toLongLong() == 1
        && std::abs(attribute(stretched, node, "DelaunayVacancy.v4.scale_z").toDouble() * 1.3 - 1) < 0.01
        && !stretched.getAttributeValue(node, QStringLiteral("DelaunayVacancy.void_count")).isValid(), stretched.status().text());
    mod->setLatticeConstant(0);
    mod->setShowVoidCenters(true);
    mod->setOutputVacancySites(false);
    auto atoms = frame(6);
    ok &= check(QStringLiteral("v4 atom mapping and centers"),
        atoms.expectObject<Particles>()->elementCount() == sitesOf(crystal).size() - 2
        && atoms.expectObject<Particles>()->getProperty(QStringLiteral("Delaunay Vacancy Count"))
        && atoms.getObjectBy<Particles>(node, QStringLiteral("delaunay-void-centers"))
        && attribute(atoms, node, "DelaunayVacancy.vacancy_count").toLongLong() == 2
        && !atoms.getAttributeValue(node, QStringLiteral("DelaunayVacancy.v4.verified")).isValid(), atoms.status().text());
    patch = atoms.getObjectBy<Particles>(node, patchId);
    ok &= check(QStringLiteral("v4 separate vacancy marker"),
        patch && patch->elementCount() && BufferReadAccess<int32_t>(
            patch->getProperty(QStringLiteral("ML-VAC Role")))[patch->elementCount() - 1] == 4, atoms.status().text());
    mod->setOutputVacancySites(true);
    mod->setShowVoidCenters(false);
    mod->setShowV4Bonds(false);
    mod->setShowV4Assignments(false);
    mod->setShowV4Predictions(false);
    auto hidden = frame(6);
    ok &= check(QStringLiteral("v4 neighborhood disabled"),
        !hidden.getObjectBy<Particles>(node, patchId)
        && !hidden.getAttributeValue(node, QStringLiteral("DelaunayVacancy.v4.focus")).isValid(), hidden.status().text());
    mod->setShowV4Bonds(true);
    mod->setUseMLVacV4(false);
    auto restored = frame(2);
    ok &= check(QStringLiteral("classic voids after v4"),
        !restored.getObjectBy<Particles>(node, patchId) && !mod->refineWithLocalLattice() && !restored.getAttributeValue(node, QStringLiteral("DelaunayVacancy.v4.mode")).isValid()
        && !restored.getAttributeValue(node, QStringLiteral("DelaunayVacancy.vacancy_count")).isValid()
        && attribute(restored, node, "DelaunayVacancy.void_count") == attribute(classic, node, "DelaunayVacancy.void_count"),
        restored.status().text());
    return ok;
}

/// The local mode in a crystal that flowed, which cannot be made here: Fe pulled by MD, with 100 atoms removed before.
/// Checks what is published and shown. The sites are compared with those of delaunayvac by validate_sba_modes.py.
bool checkLocalMode(const QString& path)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    (void) evaluate(QUrl::fromLocalFile(path), DelaunayVacancyModifier::BCC, false, 0, pipeline, node, false, true, 2.8569);
    auto* mod = dynamic_object_cast<DelaunayVacancyModifier>(node->modifier());
    mod->setUseMLVacV4(true);
    mod->setShowV4Bonds(true);
    auto frame = [&](bool interactive) {
        return pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(0), true, interactive)).blockForResult();
    };
    const auto doubtfulId = QStringLiteral("sba-doubtful-sites");
    bool ok = true;
    for(bool interactive : {false, true}) {
        const auto state = frame(interactive);
        const auto* sites = state.expectObject<Particles>();
        const auto* doubtful = state.getObjectBy<Particles>(node, doubtfulId);
        const auto count = attribute(state, node, "DelaunayVacancy.vacancy_count").toULongLong();
        const auto absent = [&](const char* key) { return !state.getAttributeValue(node, QStringLiteral("DelaunayVacancy.v4.") + QLatin1String(key)).isValid(); };
        ok &= check(interactive ? QStringLiteral("local mode from the cache") : QStringLiteral("local mode"),
            attribute(state, node, "DelaunayVacancy.v4.mode").toString() == QStringLiteral("local")
            && attribute(state, node, "DelaunayVacancy.v4.status").toString() == QStringLiteral("estimate")
            && state.status().type() == PipelineStatus::Warning
            && count == sites->elementCount() && count >= 95 && count <= 110
            && !sites->getProperty(QStringLiteral("ML-VAC Contested"))
            && absent("sites") && absent("extra") && absent("balance") && absent("dropped") && absent("recombined") && absent("focus")
            && !state.getObjectBy<Particles>(node, QStringLiteral("mlvac-v4-neighborhood"))
            && doubtful && doubtful->elementCount() > 0
            && doubtful->elementCount() == attribute(state, node, "DelaunayVacancy.v4.doubtful_count").toULongLong(),
            state.status().text());
    }
    mod->setShowDoubtfulSites(false);
    const auto hidden = frame(false);
    ok &= check(QStringLiteral("hidden doubtful sites"), !hidden.getObjectBy<Particles>(node, doubtfulId)
        && attribute(hidden, node, "DelaunayVacancy.v4.doubtful_count").toULongLong() > 0, hidden.status().text());
    return ok;
}

/// Fe at 900 K with 40 vacancies: few walks around the box agree, but it did not flow. The local mode finds almost none here.
bool checkLowSupport(const QString& path)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    (void) evaluate(QUrl::fromLocalFile(path), DelaunayVacancyModifier::BCC, false, 0, pipeline, node, false, true, 2.866);
    dynamic_object_cast<DelaunayVacancyModifier>(node->modifier())->setUseMLVacV4(true);
    const auto state = pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(0), true, false)).blockForResult();
    return check(QStringLiteral("hot crystal with low support"),
        attribute(state, node, "DelaunayVacancy.v4.support").toDouble() < 0.5
        && attribute(state, node, "DelaunayVacancy.v4.mode").toString() == QStringLiteral("whole")
        && attribute(state, node, "DelaunayVacancy.v4.status").toString() == QStringLiteral("flagged")
        && attribute(state, node, "DelaunayVacancy.vacancy_count").toLongLong() == 40, state.status().text());
}

/// A single pipeline should estimate the constant again when a frame has a different lattice scale.
bool checkAutomaticLatticeConstant(const QString& path, const Crystal& crystal)
{
    constexpr double expansion = 1.12;
    writeDump(path, crystal, {{"initial", {}}, {"expanded", {}, expansion}});
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    const auto initial = evaluate(QUrl::fromLocalFile(path), crystal.lattice, true, 0, pipeline, node);
    const auto expanded = pipeline->evaluatePipeline(
        PipelineEvaluationRequest(AnimationTime::fromFrame(1), true, false)).blockForResult();
    bool ok = true;
    for(const auto& [state, expected] : {std::pair{&initial, crystal.a0}, {&expanded, crystal.a0 * expansion}}) {
        const double actual = attribute(*state, node, "DelaunayVacancy.lattice_constant").toDouble();
        const QString source = attribute(*state, node, "DelaunayVacancy.lattice_constant_source").toString();
        ok &= check(QStringLiteral("%1 automatic lattice constant").arg(crystal.name),
            std::abs(actual / expected - 1) < 0.002 && source == QStringLiteral("ptm") &&
                attribute(*state, node, "DelaunayVacancy.vacancy_count").toLongLong() == 0,
            QStringLiteral("%1 (expected %2, source %3)").arg(actual).arg(expected).arg(source));
    }
    return ok;
}

/// Evaluates the modifier on one frame and checks the number of vacancies and clusters, their positions,
/// and that the crystal is reported as inside the validated domain.
bool checkCase(const QUrl& url, const Crystal& c, const Case& testCase, int frame, bool refine, size_t expected, size_t expectedClusters)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    PipelineFlowState state = evaluate(url, c.lattice, refine, frame, pipeline, node);
    const qlonglong count = attribute(state, node, refine ? "DelaunayVacancy.vacancy_count" : "DelaunayVacancy.void_count").toLongLong();

    const QString label = QStringLiteral("%1, %2, %3").arg(c.name).arg(testCase.name).arg(refine ? "local lattice" : "void merge only");
    bool ok = check(label + QStringLiteral(" count"), count == (qlonglong)expected,
        QStringLiteral("%1 (expected %2)").arg(count).arg(expected));
    const qlonglong clusters = attribute(state, node, "DelaunayVacancy.cluster_count").toLongLong();
    ok &= check(label + QStringLiteral(" clusters"), clusters == (qlonglong)expectedClusters,
        QStringLiteral("%1 (expected %2)").arg(clusters).arg(expectedClusters));
    const bool inDomain = attribute(state, node, "DelaunayVacancy.in_domain").toBool();
    ok &= check(label + QStringLiteral(" domain"), inDomain,
        QStringLiteral("in_domain = %1, lattice fraction %2").arg(inDomain).arg(attribute(state, node, "DelaunayVacancy.lattice_fraction").toDouble()));

    // Every removed site must be reported within a fraction of the nearest-neighbor distance.
    const Particles* sites = state.expectObject<Particles>();
    BufferReadAccess<Point3> pos(sites->expectProperty(Particles::PositionProperty));
    const double L = c.n * c.a0;
    const auto lattice = sitesOf(c);
    const double tolerance = 0.35 * c.a0;
    if(refine || testCase.removed.size() <= 1) {
        for(const auto& r : testCase.removed) {
            const auto target = lattice[siteNear(lattice, {r[0] * c.a0, r[1] * c.a0, r[2] * c.a0}, L)];
            double best = 1e30;
            for(size_t i = 0; i < pos.size(); i++)
                best = std::min(best, std::sqrt(dist2({pos[i].x(), pos[i].y(), pos[i].z()}, target, L)));
            ok &= check(label + QStringLiteral(" position"), best < tolerance,
                QStringLiteral("nearest detection %1 A from the removed site (tolerance %2 A)").arg(best).arg(tolerance));
        }
    }

    // The cluster ids of the sites are 1..clusters, numbered by decreasing size.
    const Property* clusterProperty = sites->getProperty(Particles::ClusterProperty);
    ok &= check(label + QStringLiteral(" cluster property"), clusterProperty && clusterProperty->size() == pos.size(),
        clusterProperty ? QStringLiteral("%1 values").arg(clusterProperty->size()) : QStringLiteral("missing"));
    if(clusterProperty) {
        std::vector<size_t> sizes(clusters + 1, 0);
        bool inRange = true;
        for(int64_t id : BufferReadAccess<int64_t>(clusterProperty)) {
            if(id < 1 || id > clusters) { inRange = false; break; }
            sizes[id]++;
        }
        bool sorted = inRange;
        for(size_t k = 2; inRange && k < sizes.size(); k++)
            sorted &= sizes[k] >= 1 && sizes[k] <= sizes[k - 1];
        ok &= check(label + QStringLiteral(" cluster ids"), sorted, QStringLiteral("ids in 1..%1, numbered by decreasing size").arg(clusters));
    }
    return ok;
}

/// Compare per-atom results against a direct minimum-image calculation across a periodic boundary.
bool checkAtomProperties(const QUrl& url, const Crystal& crystal, int frame, size_t expectedSites)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    const auto state = evaluate(url, crystal.lattice, true, frame, pipeline, node, true, false, crystal.a0);
    const auto* atoms = state.expectObject<Particles>();
    const BufferReadAccess<Point3> atomPositions(atoms->expectProperty(Particles::PositionProperty));
    const BufferReadAccess<int32_t> coordination(atoms->expectProperty(QStringLiteral("Delaunay Coordination"), Property::Int32));
    const BufferReadAccess<int64_t> voidCounts(atoms->expectProperty(QStringLiteral("Delaunay Void Count"), Property::Int64));
    const BufferReadAccess<FloatType> voidDistances(atoms->expectProperty(QStringLiteral("Delaunay Void Distance"), Property::FloatDefault));
    const BufferReadAccess<FloatType> voidRadii(atoms->expectProperty(QStringLiteral("Delaunay Void Radius"), Property::FloatDefault));
    const BufferReadAccess<int64_t> vacancyCounts(atoms->expectProperty(QStringLiteral("Delaunay Vacancy Count"), Property::Int64));
    const BufferReadAccess<FloatType> vacancyDistances(atoms->expectProperty(QStringLiteral("Delaunay Vacancy Distance"), Property::FloatDefault));
    const BufferReadAccess<int64_t> vacancyClusters(atoms->expectProperty(QStringLiteral("Delaunay Vacancy Cluster"), Property::Int64));
    const auto* centers = state.getObjectBy<Particles>(node, QStringLiteral("delaunay-void-centers"));
    const BufferReadAccess<Point3> centerPositions(centers->expectProperty(Particles::PositionProperty));
    const BufferReadAccess<FloatType> sphereRadii(centers->expectProperty(QStringLiteral("Circumsphere Radius"), Property::FloatDefault));

    OORef<Pipeline> referencePipeline;
    ModificationNode* referenceNode = nullptr;
    const PipelineFlowState reference = evaluate(url, crystal.lattice, true, frame, referencePipeline, referenceNode, false, true, crystal.a0);
    const auto* sites = reference.expectObject<Particles>();
    const BufferReadAccess<Point3> sitePositions(sites->expectProperty(Particles::PositionProperty));
    const BufferReadAccess<int64_t> siteClusters(sites->expectProperty(Particles::ClusterProperty));

    const FloatType cutoff = attribute(state, node, "DelaunayVacancy.atom_neighborhood_radius").toDouble();
    const FloatType firstNeighbor = crystal.lattice == DelaunayVacancyModifier::BCC ? std::sqrt(3.0) / 2 : std::sqrt(0.5);
    const FloatType shellCutoff = 0.5 * (firstNeighbor + 1) * crystal.a0;
    const double cellLength = crystal.n * crystal.a0;
    auto squaredDistance = [cellLength](const Point3& a, const Point3& b) {
        return dist2({a.x(), a.y(), a.z()}, {b.x(), b.y(), b.z()}, cellLength);
    };
    bool matches = std::abs(cutoff - 2.1 * crystal.a0) < 1e-6
        && atomPositions.size() == sitesOf(crystal).size() - expectedSites
        && sitePositions.size() == expectedSites;
    size_t acrossBoundary = 0;
    for(size_t atom = 0; atom < atomPositions.size(); atom++) {
        const Point3 position = atomPositions[atom];
        int32_t neighbors = 0;
        for(size_t other = 0; other < atomPositions.size(); other++) {
            if(other != atom && squaredDistance(position, atomPositions[other]) <= shellCutoff * shellCutoff)
                neighbors++;
        }
        matches &= coordination[atom] == neighbors;

        auto checkNeighborhood = [&](const BufferReadAccess<Point3>& points, int64_t actualCount, FloatType actualDistance) {
            size_t closest = points.size();
            int64_t count = 0;
            double nearest = std::numeric_limits<double>::infinity();
            for(size_t site = 0; site < points.size(); site++) {
                const double distance = squaredDistance(position, points[site]);
                if(distance <= cutoff * cutoff) {
                    count++;
                    if(distance < nearest) {
                        nearest = distance;
                        closest = site;
                    }
                }
            }
            matches &= actualCount == count && std::abs(actualDistance - (count ? std::sqrt(nearest) : -1)) < 1e-6;
            return closest;
        };

        const size_t center = checkNeighborhood(centerPositions, voidCounts[atom], voidDistances[atom]);
        matches &= std::abs(voidRadii[atom] - (center < centerPositions.size() ? sphereRadii[center] : 0)) < 1e-6;
        const size_t site = checkNeighborhood(sitePositions, vacancyCounts[atom], vacancyDistances[atom]);
        matches &= vacancyClusters[atom] == (site < sitePositions.size() ? siteClusters[site] : 0);
        if(site < sitePositions.size() && (position - sitePositions[site]).length() > cutoff)
            acrossBoundary++;
    }
    const auto interactive = pipeline->evaluatePipeline(
        PipelineEvaluationRequest(AnimationTime::fromFrame(frame), true, true)).blockForResult();
    const auto* cachedAtoms = interactive.expectObject<Particles>();
    const auto* cachedCounts = cachedAtoms->getProperty(QStringLiteral("Delaunay Vacancy Count"));
    matches &= cachedAtoms->elementCount() == atoms->elementCount() && cachedCounts
        && cachedCounts->checksum() == atoms->getProperty(QStringLiteral("Delaunay Vacancy Count"))->checksum();
    if(expectedSites && crystal.lattice == DelaunayVacancyModifier::BCC) {
        const QString path = url.toLocalFile() + QStringLiteral(".properties.dump");
        auto exporter = OORef<LAMMPSDumpExporter>::create();
        exporter->setSceneToExport(OORef<Scene>::create());
        exporter->setPipelineToExport(pipeline);
        exporter->setExportTrajectory(true);
        exporter->setStartFrame(frame);
        exporter->setEndFrame(frame);
        exporter->setOutputFilename(path);
        OutputColumnMapping columns;
        QStringList expectedColumns{QStringLiteral("ITEM:"), QStringLiteral("ATOMS")};
        for(const Property* property : atoms->properties()) {
            if(property->name().startsWith(QStringLiteral("Delaunay "))) {
                columns.emplace_back(property);
                expectedColumns.push_back(QString(property->name()).remove(QLatin1Char(' ')));
            }
        }
        exporter->setColumnMapping(columns);
        exporter->performExport().waitForFinished();
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly | QIODevice::Text))
            throw Exception(QStringLiteral("Could not read the per-atom export."));
        QTextStream dump(&file);
        for(int line = 0; line < 8; line++)
            dump.readLine();
        matches &= columns.size() == 7 && dump.readLine() == expectedColumns.join(QLatin1Char(' '));
        size_t rows = 0;
        while(!dump.atEnd()) {
            matches &= dump.readLine().split(QLatin1Char(' '), Qt::SkipEmptyParts).size() == 7;
            rows++;
        }
        matches &= rows == atomPositions.size();
    }
    return check(QStringLiteral("%1 per-atom analysis on frame %2").arg(crystal.name).arg(frame),
        matches && (expectedSites ? acrossBoundary > 0 : centerPositions.size() == 0),
        QStringLiteral("%1 original atoms, %2 linked across a periodic boundary").arg(atomPositions.size()).arg(acrossBoundary));
}

/// Checks that the cluster size chart of a frame is written to a text file, one row per bar.
bool checkClusterChartExport(const QUrl& url, const Crystal& crystal, int frame, const QStringList& expectedRows)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    const PipelineFlowState state = evaluate(url, crystal.lattice, true, frame, pipeline, node);
    const auto* table = state.getObjectBy<DataTable>(node, QStringLiteral("delaunay-vacancy-clusters"));
    if(!table)
        return check(QStringLiteral("%1 cluster chart export").arg(crystal.name), false, QStringLiteral("missing table"));
    const QString path = url.toLocalFile() + QStringLiteral(".clusters.txt");
    auto exporter = OORef<DataTableExporter>::create();
    exporter->setSceneToExport(OORef<Scene>::create());
    exporter->setPipelineToExport(pipeline);
    exporter->setExportTrajectory(true);
    exporter->setStartFrame(frame);
    exporter->setEndFrame(frame);
    exporter->setOutputFilename(path);
    exporter->setDataObjectToExport(DataObjectReference(&DataTable::OOClass(), table->identifier(), table->title()));
    exporter->performExport().waitForFinished();
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return check(QStringLiteral("%1 cluster chart export").arg(crystal.name), false, QStringLiteral("no output file"));
    QStringList rows;
    for(const QString& line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts))
        if(!line.startsWith(QLatin1Char('#')))
            rows << line.trimmed();
    return check(QStringLiteral("%1 cluster chart export").arg(crystal.name), rows == expectedRows, rows.join(QStringLiteral(" | ")));
}

/// Checks periodic face uniqueness and that the visualization keeps the correct primary particle object.
bool checkVisualization(const QUrl& url, const Crystal& c, bool replaceAtoms)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    const PipelineFlowState state = evaluate(url, c.lattice, false, 1, pipeline, node, true, replaceAtoms);
    const QString label = QStringLiteral("%1, %2").arg(c.name).arg(replaceAtoms ? "replace atoms with centers" : "show atoms and centers");
    const auto* primary = state.expectObject<Particles>();
    const auto* overlay = state.getObjectBy<Particles>(node, QStringLiteral("delaunay-void-centers"));
    const auto* centers = replaceAtoms ? primary : overlay;
    const auto* table = state.getObjectBy<DataTable>(node, QStringLiteral("delaunay-vacancy-clusters"));

    bool ok = check(label + QStringLiteral(" void semantics"),
        !state.getAttributeValue(node, QStringLiteral("DelaunayVacancy.vacancy_count")).isValid()
            && attribute(state, node, "DelaunayVacancy.void_count").toLongLong() == 1
            && state.status().text().contains(QStringLiteral("Delaunay void centers"))
            && table && table->axisLabelX() == QStringLiteral("Void centers per cluster"),
        state.status().text());
    const size_t expectedPrimaryCount = replaceAtoms ? 1 : sitesOf(c).size() - 1;
    const Property* sphereRadius = centers ? centers->getProperty(QStringLiteral("Circumsphere Radius")) : nullptr;
    ok &= check(label + QStringLiteral(" particles"),
        primary->elementCount() == expectedPrimaryCount && bool(overlay) == !replaceAtoms
            && centers && centers->elementCount() == 1 && sphereRadius && sphereRadius->size() == 1,
        QStringLiteral("%1 primary particles, %2 separate centers").arg(primary->elementCount()).arg(overlay ? overlay->elementCount() : 0));

    if(!replaceAtoms) {
        const BufferReadAccess<int64_t> counts(primary->expectProperty(QStringLiteral("Delaunay Vacancy Count"), Property::Int64));
        const BufferReadAccess<FloatType> distances(primary->expectProperty(QStringLiteral("Delaunay Vacancy Distance"), Property::FloatDefault));
        const BufferReadAccess<int64_t> clusters(primary->expectProperty(QStringLiteral("Delaunay Vacancy Cluster"), Property::Int64));
        ok &= check(label + QStringLiteral(" atom properties with local fit disabled"),
            std::ranges::all_of(counts, [](int64_t count) { return count == 0; })
            && std::ranges::all_of(distances, [](FloatType distance) { return distance == -1; })
            && std::ranges::all_of(clusters, [](int64_t cluster) { return cluster == 0; }),
            QStringLiteral("void centers do not populate vacancy properties"));
    }
    else {
        ok &= check(label + QStringLiteral(" atom properties absent on replacement sites"),
            !primary->getProperty(QStringLiteral("Delaunay Coordination")), QStringLiteral("site-only output"));
    }

    const auto* mesh = state.getObjectBy<SurfaceMesh>(node, QStringLiteral("delaunay-tetrahedral-mesh"));
    if(!mesh)
        return check(label + QStringLiteral(" mesh"), false, QStringLiteral("missing mesh"));
    const SurfaceMeshReadAccess access(mesh);
    const BufferReadAccess<Point3> vertices(mesh->vertices()->expectProperty(SurfaceMeshVertices::PositionProperty));
    using Face = std::vector<std::array<int64_t, 3>>;
    std::set<Face> uniqueFaces;
    constexpr int64_t scale = 1'000'000'000'000;
    bool inside = true;
    size_t clippedPolygons = 0;
    for(auto face : access.facesRange()) {
        Face points;
        const auto first = access.firstFaceEdge(face);
        auto edge = first;
        do {
            const Point3 reduced = access.domain().absoluteToReduced(vertices[access.vertex2(edge)]);
            auto& point = points.emplace_back();
            for(int dim = 0; dim < 3; dim++) {
                inside &= reduced[dim] >= -1e-8 && reduced[dim] <= 1 + 1e-8;
                point[dim] = std::llround(reduced[dim] * scale);
            }
            edge = access.nextFaceEdge(edge);
        } while(edge != first);
        clippedPolygons += points.size() > 3;
        std::sort(points.begin(), points.end());
        uniqueFaces.insert(std::move(points));
    }
    ok &= check(label + QStringLiteral(" periodic face uniqueness"), access.faceCount() > 0 && access.faceCount() == uniqueFaces.size(),
        QStringLiteral("%1 pieces, %2 unique").arg(access.faceCount()).arg(uniqueFaces.size()));
    ok &= check(label + QStringLiteral(" explicit periodic clipping"), inside && clippedPolygons > 0 && !access.domain().hasPbc(),
        QStringLiteral("%1 clipped polygons, all coordinates in the cell: %2").arg(clippedPolygons).arg(inside));
    const auto renderable = mesh->visElement<SurfaceMeshVis>()->transformSurfaceMesh(mesh).blockForResult();
    ok &= check(label + QStringLiteral(" renderable surface"), renderable && renderable->surface()
            && renderable->surface()->faceCount() > access.faceCount() && renderable->status().type() == PipelineStatus::Success,
        QStringLiteral("the visual element triangulates the clipped pieces"));
    return ok;
}

bool checkOpenTetrahedron(const QString& path)
{
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(QStringLiteral("Cannot write tetrahedron fixture."));
    file.write("ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n4\nITEM: BOX BOUNDS ff ff ff\n0 10\n0 10\n0 10\n"
        "ITEM: ATOMS id type x y z\n1 1 2 2 2\n2 1 4 2 2\n3 1 2 4 2\n4 1 2 2 4\n");
    file.close();

    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    const QUrl url = QUrl::fromLocalFile(path);
    const PipelineFlowState automatic = evaluate(url, DelaunayVacancyModifier::BCC, false, 0, pipeline, node, true);
    const auto* mesh = automatic.getObjectBy<SurfaceMesh>(node, QStringLiteral("delaunay-tetrahedral-mesh"));
    bool ok = check(QStringLiteral("open tetrahedron without a0"), mesh && mesh->topology()->faceCount() == 4
            && automatic.expectObject<Particles>()->elementCount() == 4
            && !automatic.getAttributeValue(node, QStringLiteral("DelaunayVacancy.void_count")).isValid(),
        automatic.status().text());

    const PipelineFlowState explicitA0 = evaluate(url, DelaunayVacancyModifier::BCC, false, 0, pipeline, node, true, false, 1);
    ok &= check(QStringLiteral("open tetrahedron manual a0"),
        attribute(explicitA0, node, "DelaunayVacancy.lattice_constant").toDouble() == 1 &&
            attribute(explicitA0, node, "DelaunayVacancy.lattice_constant_source").toString() == QStringLiteral("manual"),
        explicitA0.status().text());
    const auto* markers = explicitA0.getObjectBy<Particles>(node, QStringLiteral("delaunay-void-centers"));
    if(!markers || markers->elementCount() != 1)
        return check(QStringLiteral("open tetrahedron circumsphere"), false, explicitA0.status().text());
    const BufferReadAccess<Point3> center(markers->expectProperty(Particles::PositionProperty));
    const BufferReadAccess<FloatType> radius(markers->expectProperty(QStringLiteral("Circumsphere Radius"), Property::FloatDefault));
    ok &= check(QStringLiteral("open tetrahedron circumsphere"), (center[0] - Point3(3,3,3)).length() < 1e-6
            && std::abs(radius[0] - std::sqrt(3.0)) < 1e-6, QStringLiteral("radius %1").arg(radius[0]));
    return ok;
}

bool checkCircumsphereCoverage(const QString& path, bool tilted)
{
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(QStringLiteral("Cannot write periodic coverage fixture."));
    QTextStream out(&file);
    out.setRealNumberPrecision(16);
    out << "ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n32\n";
    if(tilted)
        out << "ITEM: BOX BOUNDS xy xz yz pp pp pp\n-0.2 1.35 0.35\n0 1.25 -0.2\n0 1 0.25\n";
    else
        out << "ITEM: BOX BOUNDS pp pp pp\n0 1\n0 1\n0 1\n";
    out << "ITEM: ATOMS id type x y z\n";
    std::mt19937 rng(17);
    for(int atom = 1; atom <= 32; atom++) {
        Point3 point;
        for(int dim = 0; dim < 3; dim++)
            point[dim] = (rng() + 0.5) / 4294967296.0;
        if(tilted) {
            point.x() += 0.35 * point.y() - 0.2 * point.z();
            point.y() += 0.25 * point.z();
        }
        out << atom << " 1 " << point.x() << ' ' << point.y() << ' ' << point.z() << '\n';
    }
    out.flush();
    file.close();
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    const PipelineFlowState state = evaluate(QUrl::fromLocalFile(path), DelaunayVacancyModifier::BCC, false, 0, pipeline, node, true, false, 0.12 / 2.1);
    const auto uncovered = attribute(state, node, "DelaunayVacancy.uncovered_circumsphere_count").toLongLong();
    const auto* markers = state.getObjectBy<Particles>(node, QStringLiteral("delaunay-void-centers"));
    const QString label = tilted ? QStringLiteral("triclinic periodic coverage") : QStringLiteral("orthogonal periodic coverage");
    if(!markers)
        return check(label, false, QStringLiteral("missing markers"));
    const auto* cell = state.expectObject<SimulationCell>();
    const BufferReadAccess<Point3> atoms(state.expectObject<Particles>()->expectProperty(Particles::PositionProperty));
    const BufferReadAccess<Point3> centers(markers->expectProperty(Particles::PositionProperty));
    const BufferReadAccess<FloatType> radii(markers->expectProperty(QStringLiteral("Circumsphere Radius"), Property::FloatDefault));
    bool emptySpheres = true;
    size_t recovered = 0;
    for(size_t i = 0; i < centers.size(); i++) {
        const Point3 reduced = cell->absoluteToReduced(centers[i]);
        FloatType initialCoverage = std::numeric_limits<FloatType>::infinity();
        for(int dim = 0; dim < 3; dim++) {
            const FloatType height = cell->cellMatrix().column(dim).dot(cell->cellNormalVector(dim));
            initialCoverage = std::min(initialCoverage, FloatType(0.12) + height * std::min(reduced[dim], 1 - reduced[dim]));
        }
        recovered += (radii[i] > initialCoverage + 1e-7);
        // For these unit cells, examining images within two translations per axis covers every reported radius.
        const FloatType innerRadius = std::max(FloatType(0), radii[i] - FloatType(1e-7));
        for(const Point3& atom : atoms) {
            for(int ix = -2; ix <= 2; ix++) {
                for(int iy = -2; iy <= 2; iy++) {
                    for(int iz = -2; iz <= 2; iz++) {
                        const Vector3 delta = atom + cell->reducedToAbsolute(Vector3(ix,iy,iz)) - centers[i];
                        emptySpheres &= delta.squaredLength() >= innerRadius * innerRadius;
                    }
                }
            }
        }
    }
    bool ok = check(label, uncovered == 0 && recovered > 0 && emptySpheres,
        QStringLiteral("%1 candidates discarded, %2 empty spheres, %3 beyond the initial layer")
            .arg(uncovered).arg(centers.size()).arg(recovered));
    const auto* mesh = state.getObjectBy<SurfaceMesh>(node, QStringLiteral("delaunay-tetrahedral-mesh"));
    if(!mesh)
        return check(label + QStringLiteral(" mesh"), false, QStringLiteral("missing mesh"));
    const auto rendered = mesh->visElement<SurfaceMeshVis>()->transformSurfaceMesh(mesh).blockForResult();
    bool inside = rendered && rendered->surface() && rendered->surface()->faceCount() > 0
        && rendered->status().type() == PipelineStatus::Success;
    if(inside) {
        for(const Point3& point : rendered->surface()->vertices()) {
            const Point3 reduced = cell->absoluteToReduced(point);
            for(int dim = 0; dim < 3; dim++)
                inside &= reduced[dim] >= -1e-6 && reduced[dim] <= 1 + 1e-6;
        }
    }
    ok &= check(label + QStringLiteral(" renderable mesh"), inside, QStringLiteral("all rendered vertices inside the input cell"));
    if(!inside)
        return false;
    const BufferReadAccess<int64_t> facetIds(mesh->faces()->expectProperty(QStringLiteral("Delaunay Facet"), Property::Int64));
    const auto pickInfo = OORef<SurfaceMeshPickInfo>::create(mesh->visElement<SurfaceMeshVis>(), mesh, rendered);
    std::set<int64_t> visibleFacets;
    std::set<int> pickedPieces;
    size_t matchingLabels = 0;
    for(size_t triangle = 0; triangle < rendered->surface()->faceCount(); triangle++) {
        const int face = pickInfo->faceIndexFromSubObjectID(triangle);
        if(face < 0 || static_cast<size_t>(face) >= facetIds.size())
            continue;
        pickedPieces.insert(face);
        visibleFacets.insert(facetIds[face]);
        const QString text = pickInfo->infoString(pipeline, triangle);
        matchingLabels += text.contains(QStringLiteral("<key>Delaunay Facet:</key> %1").arg(facetIds[face]));
    }
    ok &= check(label + QStringLiteral(" picking"), matchingLabels == rendered->surface()->faceCount()
        && pickedPieces.size() == facetIds.size() && visibleFacets.size() < pickedPieces.size(),
        QStringLiteral("%1 visible faces map to %2 periodic facets").arg(pickedPieces.size()).arg(visibleFacets.size()));
    return ok;
}

/// A crystal analyzed with the wrong lattice must be reported as outside the validated domain.
bool checkWrongLattice(const QUrl& url, const Crystal& c, DelaunayVacancyModifier::LatticeType assumed)
{
    OORef<Pipeline> pipeline;
    ModificationNode* node = nullptr;
    PipelineFlowState state = evaluate(url, assumed, true, 0, pipeline, node);
    const bool inDomain = attribute(state, node, "DelaunayVacancy.in_domain").toBool();
    const QString source = attribute(state, node, "DelaunayVacancy.lattice_constant_source").toString();
    return check(QStringLiteral("%1 analyzed as the wrong lattice, domain").arg(c.name),
        !inDomain && state.status().type() == PipelineStatus::Warning && source == QStringLiteral("nearest_neighbors"),
        QStringLiteral("in_domain = %1, source %2, status: %3").arg(inDomain).arg(source, state.status().text()));
}

}   // End of anonymous namespace

/******************************************************************************
* Registers the command-line options handled by this service.
******************************************************************************/
void DelaunayVacancySelfTestService::registerCommandLineOptions(QCommandLineParser& cmdLineParser)
{
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("delaunay-vacancy-selftest")},
        tr("Run the in-process regression test for the Delaunay vacancy analysis modifier and exit "
           "(0 on success, 1 on any failed check).")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("delaunay-vacancy-run")},
        tr("Run the Delaunay vacancy analysis modifier on the last frame of the given file and write the detected sites (see --delaunay-vacancy-out)."), tr("file")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("delaunay-vacancy-out")},
        tr("Output text file of --delaunay-vacancy-run: one 'x y z cluster' line per detected vacancy (cluster ids from 1, by decreasing size)."), tr("file")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("delaunay-vacancy-lattice")},
        tr("Lattice assumed by --delaunay-vacancy-run: 'bcc' (default) or 'fcc'."), tr("lattice")));
    cmdLineParser.addOption(QCommandLineOption(QStringLiteral("delaunay-vacancy-method"),
        tr("Detector for batch runs: classic (default), v4 (Site Balance Analysis) or combined (Site Balance Analysis with Delaunay verification)."), tr("method"), QStringLiteral("classic")));
    cmdLineParser.addOption(QCommandLineOption(QStringLiteral("delaunay-vacancy-overlay"),
        tr("Evaluate a visualization overlay in batch mode ('mesh', 'centers' or 'v4')."), tr("overlay")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("delaunay-vacancy-a0")},
        tr("Lattice constant used by --delaunay-vacancy-run (default 0 = estimate from the selected crystal template)."), tr("length")));
}

/******************************************************************************
* Runs the self-test after the application has entered the main event loop.
******************************************************************************/
void DelaunayVacancySelfTestService::applicationStarted()
{
    const QCommandLineParser& parser = StandaloneApplication::instance()->cmdLineParser();
    if(!parser.isSet(QStringLiteral("delaunay-vacancy-run")) && !parser.isSet(QStringLiteral("delaunay-vacancy-selftest")))
        return;

    // Run as a non-interactive operation, like a script, so that the modifier starts from its documented
    // defaults (lattice constant 0 = estimate) instead of the parameter values saved as defaults in the GUI.
    MainThreadOperation operation(*this_task::ui(), MainThreadOperation::Isolated, false);

    if(parser.isSet(QStringLiteral("delaunay-vacancy-run"))) {
        runBatch(parser);
        QCoreApplication::exit(0);
        return;
    }

    bool ok = false;
    try {
        ok = runTest();
        // Only evaluate the self-contained v4 example when requested explicitly.
        // Legacy scenes can contain external sources that are no longer available.
        const bool demo = parser.value(QStringLiteral("delaunay-vacancy-overlay")) == QStringLiteral("v4");
        if(!parser.positionalArguments().empty() && parser.positionalArguments().front().endsWith(QStringLiteral(".dump.gz")))
            ok &= checkLocalMode(QFileInfo(parser.positionalArguments().front()).absoluteFilePath());
        if(parser.positionalArguments().size() > 1)
            ok &= checkLowSupport(QFileInfo(parser.positionalArguments()[1]).absoluteFilePath());
        if(!parser.positionalArguments().empty() && parser.positionalArguments().front().endsWith(QStringLiteral(".kink"))) {
            int found = 0;
            if(Scene* scene = this_task::ui()->datasetContainer().activeScene()) {
                scene->visitPipelines([&](SceneNode* item) {
                    for(auto* node = dynamic_object_cast<ModificationNode>(item->pipeline()->head()); node;
                        node = dynamic_object_cast<ModificationNode>(node->input())) {
                        if(auto* mod = dynamic_object_cast<DelaunayVacancyModifier>(node->modifier())) {
                            ++found;
                            if(demo) {
                                auto state = item->pipeline()->evaluatePipeline(
                                    PipelineEvaluationRequest(AnimationTime::fromFrame(0), true, false)).blockForResult();
                                auto* patch = state.getObjectBy<Particles>(node, QStringLiteral("mlvac-v4-neighborhood"));
                                ok &= mod->useMLVacV4() && state.expectObject<Particles>()->elementCount() == 1
                                    && attribute(state, node, "DelaunayVacancy.v4.predictions").toInt() == 14
                                    && checkNeighborhoodRendering(state, item->pipeline(), patch);
                            }
                            else ok &= !mod->useMLVacV4() && mod->verifyWithDelaunay();
                        }
                    }
                    return true;
                });
            }
            ok &= check(demo ? QStringLiteral("native v4 demo") : QStringLiteral("legacy Delaunay scene"), found > 0 && ok, QString::number(found));
        }
    }
    catch(const Exception& ex) {
        qCritical().noquote() << "Delaunay vacancy self-test: FAILED with an exception:";
        for(const QString& msg : ex.messages())
            qCritical().noquote() << msg;
        ok = false;
    }
    catch(const std::exception& ex) {
        qCritical().noquote() << "Delaunay vacancy self-test: FAILED with an exception:" << QString::fromLocal8Bit(ex.what());
        ok = false;
    }
    // In --nogui mode QCoreApplication::exit() has no effect here; throwing yields exit code 1.
    if(!ok)
        throw Exception(tr("Delaunay vacancy self-test failed."));
    QCoreApplication::exit(0);
}

/******************************************************************************
* Batch mode: runs the modifier on a file and writes the detected sites.
******************************************************************************/
void DelaunayVacancySelfTestService::runBatch(const QCommandLineParser& parser)
{
    if(!parser.isSet(QStringLiteral("delaunay-vacancy-out")))
        throw Exception(tr("--delaunay-vacancy-run requires --delaunay-vacancy-out."));
    const QString latticeName = parser.isSet(QStringLiteral("delaunay-vacancy-lattice")) ? parser.value(QStringLiteral("delaunay-vacancy-lattice")).toLower() : QStringLiteral("bcc");
    if(latticeName != QStringLiteral("bcc") && latticeName != QStringLiteral("fcc"))
        throw Exception(tr("--delaunay-vacancy-lattice must be 'bcc' or 'fcc'."));

    const QUrl url = QUrl::fromLocalFile(parser.value(QStringLiteral("delaunay-vacancy-run")));
    OORef<FileSourceImporter> importer = dynamic_object_cast<FileSourceImporter>(FileImporter::autodetectFileFormat(url).blockForResult());
    if(!importer)
        throw Exception(tr("Could not detect the format of the input file."));
    importer->setMultiTimestepFile(true);
    OORef<FileSource> source = OORef<FileSource>::create();
    source->setSource({url}, std::move(importer), false);
    (void) source->updateListOfFrames().blockForResult();
    OORef<Pipeline> pipeline = OORef<Pipeline>::create();
    pipeline->setHead(source);
    OORef<DelaunayVacancyModifier> mod = OORef<DelaunayVacancyModifier>::create();
    mod->setLattice(latticeName == QStringLiteral("fcc") ? DelaunayVacancyModifier::FCC : DelaunayVacancyModifier::BCC);
    if(parser.isSet(QStringLiteral("delaunay-vacancy-a0"))) {
        bool parsed = false;
        const double a0 = parser.value(QStringLiteral("delaunay-vacancy-a0")).toDouble(&parsed);
        if(!parsed || a0 < 0)
            throw Exception(tr("--delaunay-vacancy-a0 must be a non-negative number."));
        mod->setLatticeConstant(a0);
    }
    const QString method = parser.value(QStringLiteral("delaunay-vacancy-method"));
    if(method != QStringLiteral("classic") && method != QStringLiteral("v4") && method != QStringLiteral("combined"))
        throw Exception(tr("Unknown vacancy method. Choose classic, v4 or combined."));
    mod->setUseMLVacV4(method != QStringLiteral("classic"));
    mod->setVerifyWithDelaunay(method == QStringLiteral("combined"));
    const QString overlay = parser.value(QStringLiteral("delaunay-vacancy-overlay"));
    if(parser.isSet(QStringLiteral("delaunay-vacancy-overlay")) && overlay != QStringLiteral("mesh") && overlay != QStringLiteral("centers")
        && overlay != QStringLiteral("v4"))
        throw Exception(tr("--delaunay-vacancy-overlay must be 'mesh', 'centers' or 'v4'."));
    if(overlay == QStringLiteral("v4")) {
        if(!mod->useMLVacV4())
            throw Exception(tr("The v4 overlay requires the v4 or combined method."));
        mod->setShowV4Bonds(true);
        mod->setShowV4Predictions(true);
        mod->setShowV4Assignments(true);
    }
    mod->setShowDelaunayMesh(overlay == QStringLiteral("mesh"));
    mod->setShowVoidCenters(overlay == QStringLiteral("centers"));
    ModificationNode* node = pipeline->applyModifier(AnimationTime::fromFrame(0), false, mod);

    QElapsedTimer timer;
    timer.start();
    const int lastFrame = std::max(0, source->numberOfSourceFrames() - 1);
    PipelineFlowState state = pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(lastFrame), true, false)).blockForResult();
    const qint64 evaluationMillis = timer.elapsed();
    if(state.status().type() == PipelineStatus::Error)
        throw Exception(state.status().text());
    if(mod->useMLVacV4()) {
        qInfo().noquote() << state.status().text();
        for(const auto& key : {"mode", "status", "support", "doubtful_count", "sites", "extra", "balance", "dropped", "certain", "warning_count",
                              "delaunay_count", "matched", "verified", "delaunay_note",
                              "focus", "local_bonds", "predictions", "assignments"}) {
            const auto value = state.getAttributeValue(node, QStringLiteral("DelaunayVacancy.v4.") + QLatin1String(key));
            if(value.isValid())
                qInfo().noquote() << key << "=" << value.toString();
        }
    }
    if(mod->showDelaunayMesh()) {
        const auto* mesh = state.getObjectBy<SurfaceMesh>(node, QStringLiteral("delaunay-tetrahedral-mesh"));
        if(!mesh)
            throw Exception(tr("Delaunay mesh overlay is missing."));
        timer.restart();
        const auto rendered = mesh->visElement<SurfaceMeshVis>()->transformSurfaceMesh(mesh).blockForResult();
        if(!rendered || !rendered->surface() || rendered->status().type() == PipelineStatus::Error)
            throw Exception(tr("Delaunay mesh conversion failed."));
        qInfo() << "Delaunay mesh:" << mesh->topology()->faceCount() << "faces,"
                << rendered->surface()->faceCount() << "renderable triangles in" << timer.elapsed() << "ms";
    }
    if(mod->showVoidCenters()) {
        const auto* centers = state.getObjectBy<Particles>(node, QStringLiteral("delaunay-void-centers"));
        qInfo() << "Delaunay center markers:" << (centers ? centers->elementCount() : 0);
    }
    qInfo() << "Delaunay pipeline evaluation:" << evaluationMillis << "ms";
    const Particles* sites = state.expectObject<Particles>();
    BufferReadAccess<Point3> pos(sites->expectProperty(Particles::PositionProperty));
    BufferReadAccess<int64_t> cluster(sites->expectProperty(Particles::ClusterProperty));

    QFile file(parser.value(QStringLiteral("delaunay-vacancy-out")));
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(tr("Cannot write %1").arg(file.fileName()));
    QTextStream out(&file);
    out.setRealNumberPrecision(std::numeric_limits<FloatType>::max_digits10);
    for(size_t i = 0; i < pos.size(); i++)
        out << pos[i].x() << " " << pos[i].y() << " " << pos[i].z() << " " << cluster[i] << "\n";
    out.flush();
    if(out.status() != QTextStream::Ok || !file.flush())
        throw Exception(tr("Failed to write detected sites to %1.").arg(file.fileName()));
    if(mod->useMLVacV4())
        return;
    qInfo().noquote() << "Delaunay vacancy: frame" << lastFrame << "->" << pos.size() << "vacancies,"
        << state.getAttributeValue(node, QStringLiteral("DelaunayVacancy.cluster_count")).toLongLong() << "clusters,"
        << "in_domain" << state.getAttributeValue(node, QStringLiteral("DelaunayVacancy.in_domain")).toBool()
        << "lattice_fraction" << state.getAttributeValue(node, QStringLiteral("DelaunayVacancy.lattice_fraction")).toDouble() << ","
        << QString(state.status().text()).replace(QLatin1Char('\n'), QLatin1Char(' '));
}

/******************************************************************************
* Runs all checks.
******************************************************************************/
bool DelaunayVacancySelfTestService::runTest()
{
    QTemporaryDir dir;
    if(!dir.isValid())
        throw Exception(QStringLiteral("Cannot create a temporary directory."));

    bool ok = checkSavedMode();
    if(StandaloneApplication::instance()->cmdLineParser().value(QStringLiteral("delaunay-vacancy-method")) == QStringLiteral("combined"))
        ok &= checkNativeV4() & checkOrientationAndWidth();
    for(const Crystal* c : {&BCC_FE, &FCC_CU}) {
        // Positions in units of a0. The divacancy removes a site and its first neighbor.
        const double d1 = (c->lattice == DelaunayVacancyModifier::BCC) ? 0.5 : 0.5;
        const bool bcc = (c->lattice == DelaunayVacancyModifier::BCC);
        // Third neighbors: sqrt(2) a0 in BCC, sqrt(3/2) a0 in FCC. The 2NN cluster cutoff lies between a0 and this distance.
        const std::array<double,3> third = bcc ? std::array<double,3>{3.0, 3.0, 2.0} : std::array<double,3>{2.5, 3.0, 2.5};
        const std::vector<Case> cases = {
            {"perfect crystal", {}},
            {"single vacancy", {{2.0, 2.0, 2.0}}},
            {"first-neighbor divacancy", {{2.0, 2.0, 2.0}, {2.0 + d1, 2.0 + d1, 2.0 + (bcc ? d1 : 0.0)}}},
            {"three isolated vacancies", {{1.0, 1.0, 1.0}, {3.0, 4.0, 1.0}, {4.0, 1.0, 3.0}}},
            {"second-neighbor divacancy", {{2.0, 2.0, 2.0}, {3.0, 2.0, 2.0}}},
            {"third-neighbor pair", {{2.0, 2.0, 2.0}, third}},
            {"vacancies near periodic boundary", {{0.0, 0.0, 0.0}, {3.0, 3.0, 3.0}}},
            {"stretched periodic pair", {{2., 2., 0.}, {2., 2., c->n - 1.}}, 1., 1.3},
        };
        const QString path = dir.filePath(QStringLiteral("delaunay_vacancy_test_%1.dump").arg(c->n));
        writeDump(path, *c, cases);
        const QUrl url = QUrl::fromLocalFile(path);
        if(StandaloneApplication::instance()->cmdLineParser().value(QStringLiteral("delaunay-vacancy-method")) == QStringLiteral("combined"))
            ok &= checkMLVacV4(url, *c);
        ok &= checkCase(url, *c, cases[0], 0, true, 0, 0);
        ok &= checkCase(url, *c, cases[1], 1, true, 1, 1);
        ok &= checkCase(url, *c, cases[1], 1, false, 1, 1);
        ok &= checkCase(url, *c, cases[2], 2, true, 2, 1);
        ok &= checkCase(url, *c, cases[3], 3, true, 3, 3);
        ok &= checkCase(url, *c, cases[4], 4, true, 2, 1);
        ok &= checkCase(url, *c, cases[5], 5, true, 2, 2);
        // Rows are "vacancies per cluster, clusters", including sizes that do not occur.
        ok &= checkClusterChartExport(url, *c, 2, {QStringLiteral("1 0"), QStringLiteral("2 1")});
        ok &= checkClusterChartExport(url, *c, 3, {QStringLiteral("1 3")});
        ok &= checkClusterChartExport(url, *c, 0, {});
        ok &= checkAtomProperties(url, *c, 0, 0);
        ok &= checkAtomProperties(url, *c, 6, 2);
        ok &= checkVisualization(url, *c, false);
        ok &= checkVisualization(url, *c, true);
        ok &= checkWrongLattice(url, *c, bcc ? DelaunayVacancyModifier::FCC : DelaunayVacancyModifier::BCC);
        ok &= checkAutomaticLatticeConstant(dir.filePath(QStringLiteral("delaunay_scale_%1.dump").arg(c->n)), *c);
    }

    ok &= checkOpenTetrahedron(dir.filePath(QStringLiteral("open_tetrahedron.dump")));
    ok &= checkCircumsphereCoverage(dir.filePath(QStringLiteral("periodic_coverage.dump")), false);
    ok &= checkCircumsphereCoverage(dir.filePath(QStringLiteral("triclinic_coverage.dump")), true);
    qInfo().noquote() << (ok ? "Delaunay vacancy self-test: ALL PASSED" : "Delaunay vacancy self-test: FAILED");
    return ok;
}

}   // End of namespace
