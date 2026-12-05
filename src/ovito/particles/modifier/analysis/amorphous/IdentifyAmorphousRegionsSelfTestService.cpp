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
#include <ovito/particles/modifier/analysis/amorphous/IdentifyAmorphousRegionsModifier.h>
#include <ovito/particles/modifier/analysis/ptm/PolyhedralTemplateMatchingModifier.h>
#include <ovito/particles/objects/Particles.h>
#include <ovito/core/app/StandaloneApplication.h>
#include <ovito/core/dataset/io/FileImporter.h>
#include <ovito/core/dataset/io/FileSource.h>
#include <ovito/core/dataset/io/FileSourceImporter.h>
#include <ovito/core/dataset/pipeline/ModificationNode.h>
#include <ovito/core/dataset/pipeline/PipelineEvaluationRequest.h>
#include <ovito/core/dataset/scene/Pipeline.h>
#include <ovito/core/utilities/Exception.h>
#include <ovito/core/utilities/concurrent/MainThreadOperation.h>
#include <ovito/stdobj/properties/Property.h>
#include <ovito/stdobj/table/DataTable.h>
#include "IdentifyAmorphousRegionsSelfTestService.h"
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUrl>
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace Ovito {

IMPLEMENT_CREATABLE_OVITO_CLASS(IdentifyAmorphousRegionsSelfTestService);

namespace {

constexpr double TOLERANCE = 1e-6;

struct Crystal {
    std::vector<std::array<double, 3>> positions;
    std::array<double, 3> box;
};

/// Periodic crystal from a basis in fractional coordinates of an orthogonal unit cell (as in steinhardt_reference.py).
Crystal lattice(const std::vector<std::array<double, 3>>& basis, std::array<double, 3> cell, std::array<int, 3> reps)
{
    Crystal c;
    for(int i = 0; i < reps[0]; i++) for(int j = 0; j < reps[1]; j++) for(int k = 0; k < reps[2]; k++)
        for(const auto& b : basis)
            c.positions.push_back({(i + b[0]) * cell[0], (j + b[1]) * cell[1], (k + b[2]) * cell[2]});
    for(int d = 0; d < 3; d++)
        c.box[d] = cell[d] * reps[d];
    return c;
}

/// 13-atom icosahedral cluster (center first, edge 2.885) in a periodic box of 40 (as in steinhardt_reference.py).
Crystal icosahedron()
{
    const double phi = (1 + std::sqrt(5.0)) / 2;
    const double scale = 2.885 / 2;   // the unscaled edge length is 2
    Crystal c;
    c.box = {40, 40, 40};
    c.positions.push_back({20, 20, 20});
    for(double s1 : {-1, 1}) for(double s2 : {-1, 1}) c.positions.push_back({20, 20 + scale * s1, 20 + scale * s2 * phi});
    for(double s1 : {-1, 1}) for(double s2 : {-1, 1}) c.positions.push_back({20 + scale * s1, 20 + scale * s2 * phi, 20});
    for(double s1 : {-1, 1}) for(double s2 : {-1, 1}) c.positions.push_back({20 + scale * s2 * phi, 20, 20 + scale * s1});
    return c;
}

/// Atom id gets amplitude * (sin(1.3 id), sin(2.1 id + 0.5), cos(0.7 id)).
Crystal displace(Crystal c, double amplitude)
{
    for(size_t i = 0; i < c.positions.size(); i++) {
        const double id = i + 1;
        c.positions[i][0] += amplitude * std::sin(1.3 * id);
        c.positions[i][1] += amplitude * std::sin(2.1 * id + 0.5);
        c.positions[i][2] += amplitude * std::cos(0.7 * id);
    }
    return c;
}

/// Writes a LAMMPS dump; with a selection, adds a "selection" column (mapped to the Selection property).
void writeDump(const QString& path, const Crystal& c, const std::vector<char>* selection = nullptr)
{
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(QStringLiteral("Cannot write test dump %1").arg(path));
    QTextStream out(&file);
    out.setRealNumberPrecision(17);
    out << "ITEM: TIMESTEP\n0\n";
    out << "ITEM: NUMBER OF ATOMS\n" << c.positions.size() << "\n";
    out << "ITEM: BOX BOUNDS pp pp pp\n";
    for(double l : c.box)
        out << "0 " << l << "\n";
    out << (selection ? "ITEM: ATOMS id type x y z selection\n" : "ITEM: ATOMS id type x y z\n");
    for(size_t i = 0; i < c.positions.size(); i++) {
        out << (i + 1) << " 1 " << c.positions[i][0] << " " << c.positions[i][1] << " " << c.positions[i][2];
        if(selection)
            out << " " << int((*selection)[i]);
        out << "\n";
    }
}

bool check(const QString& name, double actual, double expected, double tolerance = TOLERANCE)
{
    const bool ok = std::abs(actual - expected) <= tolerance * std::max(1.0, std::abs(expected));
    if(ok)
        qInfo().noquote() << "  PASS" << name << ":" << QString::number(actual, 'g', 12);
    else
        qCritical().noquote() << "  FAIL" << name << ": got" << QString::number(actual, 'g', 12) << "expected" << QString::number(expected, 'g', 12);
    return ok;
}

/// Per-particle outputs ordered by particle id, and the global attributes.
struct Features {
    std::vector<double> coordination, q4, q6, q4avg, q6avg, connected, structureType, depth, region;
    qlonglong regionCount = -1, largestRegion = -1;
    int maxDepth = -2;
    double amorphousFraction = -1;
    /// First row of the region table: particles, core particles, max depth, R1, R2, R3 (empty without regions).
    std::vector<double> firstRegion;
    PipelineStatus status;
};

class Harness
{
public:
    explicit Harness(const QString& dir) : _dir(dir) {}

    /// Runs the modifier on the crystal with the given parameters.
    Features run(const QString& name, const Crystal& crystal, double cutoff, double threshold = 0.5, const std::vector<char>* selection = nullptr, int minConnectedBonds = 7)
    {
        const QString path = QDir(_dir).filePath(name + QStringLiteral(".dump"));
        writeDump(path, crystal, selection);
        QUrl url = QUrl::fromLocalFile(path);
        OORef<FileSourceImporter> importer = dynamic_object_cast<FileSourceImporter>(FileImporter::autodetectFileFormat(url).blockForResult());
        if(!importer)
            throw Exception(QStringLiteral("Could not detect the format of the test dump."));
        OORef<FileSource> source = OORef<FileSource>::create();
        source->setSource({url}, std::move(importer), false);
        (void) source->updateListOfFrames().blockForResult();
        OORef<Pipeline> pipeline = OORef<Pipeline>::create();
        pipeline->setHead(source);

        // Every parameter is set explicitly, so that defaults memorized in the user's settings file cannot leak in.
        OORef<IdentifyAmorphousRegionsModifier> modifier = OORef<IdentifyAmorphousRegionsModifier>::create();
        modifier->setCutoff(cutoff);
        modifier->setConnectionThreshold(threshold);
        modifier->setMinConnectedBonds(minConnectedBonds);
        modifier->setMinDepth(3);
        modifier->setMinRegionSize(50);
        modifier->setMinCoordination(10);
        modifier->setOnlySelectedParticles(selection != nullptr);
        pipeline->applyModifier(AnimationTime::fromFrame(0), false, modifier);

        PipelineFlowState state = pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(0), true, false)).blockForResult();
        Features f;
        f.status = state.status();
        const Particles* particles = state.getObject<Particles>();
        if(!particles)
            throw Exception(QStringLiteral("No particles in the pipeline output."));
        BufferReadAccess<IdentifierIntType> ids(particles->expectProperty(Particles::IdentifierProperty));
        auto read = [&](std::vector<double>& out, const Property* property) {
            if(!property)
                return;
            out.resize(property->size());
            if(property->dataType() == Property::Int32) {
                BufferReadAccess<int32_t> values(property);
                for(size_t i = 0; i < values.size(); i++) out[ids[i] - 1] = values[i];
            }
            else {
                BufferReadAccess<FloatType> values(property);
                for(size_t i = 0; i < values.size(); i++) out[ids[i] - 1] = values[i];
            }
        };
        read(f.coordination, particles->getProperty(Particles::CoordinationProperty));
        read(f.q4, particles->getProperty(QStringLiteral("q4")));
        read(f.q6, particles->getProperty(QStringLiteral("q6")));
        read(f.q4avg, particles->getProperty(QStringLiteral("Averaged q4")));
        read(f.q6avg, particles->getProperty(QStringLiteral("Averaged q6")));
        read(f.connected, particles->getProperty(QStringLiteral("Connected Bonds")));
        read(f.structureType, particles->getProperty(Particles::StructureTypeProperty));
        read(f.depth, particles->getProperty(QStringLiteral("Disorder Depth")));
        read(f.region, particles->getProperty(QStringLiteral("Amorphous Region")));
        f.regionCount = state.getAttributeValue(QStringLiteral("IdentifyAmorphousRegions.region_count"), -1).toLongLong();
        f.largestRegion = state.getAttributeValue(QStringLiteral("IdentifyAmorphousRegions.largest_region_size"), -1).toLongLong();
        f.maxDepth = state.getAttributeValue(QStringLiteral("IdentifyAmorphousRegions.max_depth"), -2).toInt();
        f.amorphousFraction = state.getAttributeValue(QStringLiteral("IdentifyAmorphousRegions.amorphous_fraction"), -1).toDouble();
        const DataTable* t = static_object_cast<DataTable>(state.data()->getLeafObject(DataTable::OOClass(), QStringLiteral("amorphous-regions")));
        if(t && t->elementCount() != 0) {
            f.firstRegion.push_back(BufferReadAccess<int64_t>(t->getProperty(QStringLiteral("Particles")))[0]);
            f.firstRegion.push_back(BufferReadAccess<int64_t>(t->getProperty(QStringLiteral("Core Particles")))[0]);
            f.firstRegion.push_back(BufferReadAccess<int32_t>(t->getProperty(QStringLiteral("Max Depth")))[0]);
            const Vector3 radii = BufferReadAccess<Vector3>(t->getProperty(QStringLiteral("Gyration Radii")))[0];
            for(int d = 0; d < 3; d++)
                f.firstRegion.push_back(radii[d]);
        }
        return f;
    }

private:
    QString _dir;
};

double sum(const std::vector<double>& v) { return std::accumulate(v.begin(), v.end(), 0.0); }

/// True iff every feature was produced for every particle.
bool checkPresent(const Features& f, size_t count)
{
    for(const auto* v : {&f.coordination, &f.q4, &f.q6, &f.q4avg, &f.q6avg, &f.connected}) {
        if(v->size() != count) {
            qCritical().noquote() << "  FAIL output properties missing:" << f.status.text();
            return false;
        }
    }
    return true;
}

/// Ideal crystal: every particle has the same features; q_l equals its averaged version and the literature value.
bool checkIdeal(const Features& f, size_t count, int neighbors, double q4, double q6, double q4Literature, double q6Literature)
{
    if(!checkPresent(f, count))
        return false;
    bool ok = true;
    auto [lo4, hi4] = std::ranges::minmax(f.q4avg);
    auto [lo6, hi6] = std::ranges::minmax(f.q6avg);
    ok &= check(QStringLiteral("coordination sum"), sum(f.coordination), double(neighbors) * count);
    ok &= check(QStringLiteral("connected bonds sum"), sum(f.connected), double(neighbors) * count);
    ok &= check(QStringLiteral("q4 sum"), sum(f.q4), q4 * count);
    ok &= check(QStringLiteral("q6 sum"), sum(f.q6), q6 * count);
    ok &= check(QStringLiteral("averaged q4 min"), lo4, q4);
    ok &= check(QStringLiteral("averaged q4 max"), hi4, q4);
    ok &= check(QStringLiteral("averaged q6 min"), lo6, q6);
    ok &= check(QStringLiteral("averaged q6 max"), hi6, q6);
    ok &= check(QStringLiteral("q4 vs literature"), f.q4[0], q4Literature, 1e-5);
    ok &= check(QStringLiteral("q6 vs literature"), f.q6[0], q6Literature, 1e-5);
    return ok;
}

struct Reference {
    double coordination, q4, q6, q4avg, q6avg, connected;
};

/// Compares sums and particles 1 and 50 with the NumPy reference.
bool checkReference(const Features& f, size_t count, const Reference& total, const Reference& atom1, const Reference& atom50)
{
    if(!checkPresent(f, count))
        return false;
    bool ok = true;
    auto compare = [&](const QString& what, const std::vector<double>& v, double Reference::* field) {
        ok &= check(what + QStringLiteral(" sum"), sum(v), total.*field);
        ok &= check(what + QStringLiteral(" atom 1"), v[0], atom1.*field);
        ok &= check(what + QStringLiteral(" atom 50"), v[49], atom50.*field);
    };
    compare(QStringLiteral("coordination"), f.coordination, &Reference::coordination);
    compare(QStringLiteral("q4"), f.q4, &Reference::q4);
    compare(QStringLiteral("q6"), f.q6, &Reference::q6);
    compare(QStringLiteral("averaged q4"), f.q4avg, &Reference::q4avg);
    compare(QStringLiteral("averaged q6"), f.q6avg, &Reference::q6avg);
    compare(QStringLiteral("connected bonds"), f.connected, &Reference::connected);
    return ok;
}

/// Expected outcome of a classification case (from amorphous_reference.py).
struct Classification {
    std::array<int, 7> typeCounts;  ///< Other, Crystalline, Amorphous, Planar, Linear, Point, Surface.
    int maxDepth;
    qlonglong regionCount;
    qlonglong largestRegion;
};

bool checkClassification(const Features& f, const Classification& expected)
{
    static const std::array<const char*, 7> names = {"Other", "Crystalline", "Amorphous", "Planar defect", "Linear defect", "Point defect", "Surface"};
    if(f.structureType.empty() || f.depth.empty() || f.region.empty()) {
        qCritical().noquote() << "  FAIL classification outputs missing";
        return false;
    }
    bool ok = true;
    for(int t = 0; t < 7; t++)
        ok &= check(QStringLiteral("%1 count").arg(names[t]), std::ranges::count(f.structureType, double(t)), expected.typeCounts[t]);
    ok &= check(QStringLiteral("max depth"), f.maxDepth, expected.maxDepth);
    ok &= check(QStringLiteral("amorphous regions"), f.regionCount, expected.regionCount);
    ok &= check(QStringLiteral("largest region"), f.largestRegion, expected.largestRegion);
    // Region ids mark exactly the amorphous particles.
    size_t mismatched = 0;
    for(size_t i = 0; i < f.region.size(); i++)
        mismatched += (f.region[i] > 0) != (f.structureType[i] == 2);
    ok &= check(QStringLiteral("region ids only on amorphous particles (mismatches)"), mismatched, 0);
    return ok;
}

/// Displaces (amplitude 0.7) only the particles in mask, as disorder() in amorphous_reference.py.
Crystal disorder(const Crystal& c, const std::vector<char>& mask)
{
    Crystal displaced = displace(c, 0.7);
    for(size_t i = 0; i < c.positions.size(); i++)
        if(!mask[i])
            displaced.positions[i] = c.positions[i];
    return displaced;
}

}   // End of anonymous namespace

/******************************************************************************
* Registers the command-line options handled by this service.
******************************************************************************/
void IdentifyAmorphousRegionsSelfTestService::registerCommandLineOptions(QCommandLineParser& cmdLineParser)
{
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("amorphous-regions-selftest")},
        tr("Run the in-process regression test for the Identify amorphous regions modifier and exit "
           "(0 on success, 1 on any failed check).")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("amorphous-regions-run")},
        tr("Apply the Identify amorphous regions modifier to the last frame of a file (batch mode for the calibration)."), tr("file")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("amorphous-regions-set")},
        tr("Parameter values for --amorphous-regions-run, as name=v1,v2,... (cutoff, connectionThreshold, minConnectedBonds, "
           "minDepth, minRegionSize, minCoordination); may be repeated. Every combination is evaluated."), tr("name=values")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("amorphous-regions-summary")},
        tr("CSV file to which --amorphous-regions-run appends one row of counts per parameter combination."), tr("file")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("amorphous-regions-out")},
        tr("CSV file for the per-particle outputs of --amorphous-regions-run (first parameter combination)."), tr("file")));
}

/******************************************************************************
* Runs the self-test after the application has entered the main event loop.
******************************************************************************/
void IdentifyAmorphousRegionsSelfTestService::applicationStarted()
{
    const QCommandLineParser& parser = StandaloneApplication::instance()->cmdLineParser();
    if(parser.isSet(QStringLiteral("amorphous-regions-run"))) {
        // Run as a non-interactive operation, like a script, so that the modifiers start from their documented
        // defaults instead of the parameter values saved as defaults in the GUI.
        MainThreadOperation operation(*this_task::ui(), MainThreadOperation::Isolated, false);
        runBatch(parser);
        QCoreApplication::exit(0);
        return;
    }
    if(!parser.isSet(QStringLiteral("amorphous-regions-selftest")))
        return;

    bool ok = false;
    try {
        ok = runTest();
    }
    catch(const Exception& ex) {
        qCritical().noquote() << "Amorphous regions self-test: FAILED with an exception:";
        for(const QString& msg : ex.messages())
            qCritical().noquote() << msg;
        ok = false;
    }
    catch(const std::exception& ex) {
        qCritical().noquote() << "Amorphous regions self-test: FAILED with an exception:" << QString::fromLocal8Bit(ex.what());
        ok = false;
    }
    // In --nogui mode QCoreApplication::exit() has no effect at this point; throwing yields exit code 1.
    if(!ok)
        throw Exception(tr("Amorphous regions self-test failed."));
    QCoreApplication::exit(0);
}

/******************************************************************************
* Runs all checks.
******************************************************************************/
bool IdentifyAmorphousRegionsSelfTestService::runTest()
{
    QTemporaryDir dir;
    if(!dir.isValid())
        throw Exception(QStringLiteral("Cannot create a temporary directory."));
    Harness harness(dir.path());

    const double aHcp = 2.885;
    const double cHcp = std::sqrt(8.0 / 3.0) * aHcp;
    const Crystal fcc = lattice({{0, 0, 0}, {.5, .5, 0}, {.5, 0, .5}, {0, .5, .5}}, {4.08, 4.08, 4.08}, {4, 4, 4});
    const Crystal bcc = lattice({{0, 0, 0}, {.5, .5, .5}}, {3.3, 3.3, 3.3}, {4, 4, 4});
    const Crystal sc = lattice({{0, 0, 0}}, {3.0, 3.0, 3.0}, {5, 5, 5});
    const Crystal hcp = lattice({{0, 0, 0}, {.5, .5, 0}, {.5, 1.0 / 6, .5}, {0, 2.0 / 3, .5}}, {aHcp, aHcp * std::sqrt(3.0), cHcp}, {4, 3, 3});

    bool ok = true;

    // Ideal crystals. Literature values: Steinhardt et al. (1983), Lechner & Dellago (2008).
    qInfo().noquote() << "Amorphous regions self-test: ideal fcc, 12 neighbors";
    ok &= checkIdeal(harness.run(QStringLiteral("fcc"), fcc, 3.5), 256, 12, 0.19094065395649326, 0.5745242597140698, 0.19094, 0.57452);
    qInfo().noquote() << "Amorphous regions self-test: ideal bcc, 14 neighbors";
    ok &= checkIdeal(harness.run(QStringLiteral("bcc"), bcc, 3.6), 128, 14, 0.036369648372665375, 0.510688230856951, 0.03637, 0.51069);
    qInfo().noquote() << "Amorphous regions self-test: ideal bcc, 8 neighbors";
    ok &= checkIdeal(harness.run(QStringLiteral("bcc8"), bcc, 3.0), 128, 8, 0.5091750772173156, 0.628539361054709, 0.50918, 0.62854);
    qInfo().noquote() << "Amorphous regions self-test: ideal sc, 6 neighbors";
    ok &= checkIdeal(harness.run(QStringLiteral("sc"), sc, 3.5), 125, 6, 0.7637626158259732, 0.3535533905932738, 0.76376, 0.35355);
    qInfo().noquote() << "Amorphous regions self-test: ideal hcp, 12 neighbors";
    ok &= checkIdeal(harness.run(QStringLiteral("hcp"), hcp, 3.5), 144, 12, 0.09722222222222254, 0.4847616852236833, 0.09722, 0.48476);

    // Icosahedron: only the center has a complete shell. The vertices (closest pair distance to the cutoff 0.015) see the
    // center and 5 vertices, and no pair has a correlated q6 environment.
    qInfo().noquote() << "Amorphous regions self-test: icosahedral cluster, center atom";
    {
        Features f = harness.run(QStringLiteral("icosahedron"), icosahedron(), 2.9);
        if(checkPresent(f, 13)) {
            ok &= check(QStringLiteral("center coordination"), f.coordination[0], 12);
            ok &= check(QStringLiteral("center q4"), f.q4[0], 0, 1e-9);
            ok &= check(QStringLiteral("center q6"), f.q6[0], 0.6633249580710798);
            ok &= check(QStringLiteral("center q6 vs literature"), f.q6[0], 0.66332, 1e-5);
            ok &= check(QStringLiteral("coordination sum"), sum(f.coordination), 84);
            ok &= check(QStringLiteral("q6 sum"), sum(f.q6), 8.07314110525081);
            ok &= check(QStringLiteral("connected bonds sum"), sum(f.connected), 0);
        }
        else ok = false;
    }

    // Displaced crystals against the NumPy reference. In the strongly displaced fcc the closest pair distance to the
    // cutoff and the closest normalized q6 product to the threshold are 3.8e-5 and 3.7e-5 away, far above rounding errors.
    qInfo().noquote() << "Amorphous regions self-test: displaced fcc";
    ok &= checkReference(harness.run(QStringLiteral("fcc_displaced"), displace(fcc, 0.05), 3.5), 256,
        {3072, 48.9019952448017, 146.1940965491488, 48.75607752059193, 146.06886465623793, 3072},
        {12, 0.1917276808599947, 0.5712120286597816, 0.1904703830690608, 0.5707677332566266, 12},
        {12, 0.1909199198365777, 0.5716209776995452, 0.19051296009490065, 0.5708764444784915, 12});
    qInfo().noquote() << "Amorphous regions self-test: displaced hcp";
    ok &= checkReference(harness.run(QStringLiteral("hcp_displaced"), displace(hcp, 0.05), 3.5), 144,
        {1728, 14.221210805073722, 69.65108879605732, 14.027527071370208, 69.53013557126445, 1728},
        {12, 0.09625921353856955, 0.4831056168753836, 0.09441064124067837, 0.4821216407523363, 12},
        {12, 0.09819693621466682, 0.48403934903941365, 0.10019365687721304, 0.4835050995069611, 12});
    qInfo().noquote() << "Amorphous regions self-test: strongly displaced fcc (disordered)";
    ok &= checkReference(harness.run(QStringLiteral("fcc_disordered"), displace(fcc, 0.7), 3.5), 256,
        {2656, 65.22192090785121, 82.63507049363554, 26.96060759560782, 33.05978815284833, 262},
        {11, 0.1771479245474227, 0.265158440111866, 0.11868134670538207, 0.12110827626423659, 0},
        {10, 0.2107955611164066, 0.3806456022964529, 0.11337157766997678, 0.18006372462974765, 2});

    // No particle has a neighbor within the cutoff: every feature is zero (no NaN from the q6 normalization).
    qInfo().noquote() << "Amorphous regions self-test: no neighbors within the cutoff";
    {
        Features f = harness.run(QStringLiteral("fcc_isolated"), fcc, 2.0);
        if(checkPresent(f, 256)) {
            for(const auto* v : {&f.coordination, &f.q4, &f.q6, &f.q4avg, &f.q6avg, &f.connected}) {
                auto [lo, hi] = std::ranges::minmax(*v);
                ok &= check(QStringLiteral("feature min"), lo, 0) && check(QStringLiteral("feature max"), hi, 0);
            }
        }
        else ok = false;
    }

    // Both isolated components exceed the minimum region size and have no crystalline seed.
    for(bool sheet : {false, true}) {
        Crystal c;
        c.box = {220, 80, 80};
        for(int x = 0; x < (sheet ? 10 : 60); x++)
            for(int y = 0; y < (sheet ? 8 : 1); y++)
                c.positions.push_back({5.0 + 3*x, 5.0 + 2.4*y, 5.0 + 1.8*y});
        const auto name = sheet ? QStringLiteral("tilted_monolayer") : QStringLiteral("isolated_chain");
        Features f = harness.run(name, c, 3.5);
        ok &= check(name + QStringLiteral(" region count"), f.regionCount, 0);
        ok &= check(name + QStringLiteral(" defect particles"), std::ranges::count(f.structureType,
            double(sheet ? IdentifyAmorphousRegionsModifier::PLANAR_DEFECT : IdentifyAmorphousRegionsModifier::LINEAR_DEFECT)), c.positions.size());
    }

    // Invalid cutoff: the pipeline evaluation fails with the modifier's message.
    qInfo().noquote() << "Amorphous regions self-test: zero cutoff is rejected";
    {
        QString message;
        try {
            harness.run(QStringLiteral("fcc_zero_cutoff"), fcc, 0.0);
        }
        catch(const Exception& ex) {
            message = ex.messages().join(QStringLiteral(" "));
        }
        const bool rejected = message.contains(QStringLiteral("Invalid neighbor cutoff"));
        if(rejected)
            qInfo().noquote() << "  PASS error:" << message;
        else
            qCritical().noquote() << "  FAIL zero cutoff was not rejected";
        ok &= rejected;
    }

    // Classification of synthetic disordered regions in an 8x8x8 fcc block (2048 atoms), default thresholds. Expected
    // values from research/amorphous_detection/scripts/amorphous_reference.py. The disorder is the strong displacement
    // (0.7) applied only inside the region; the regions are defined on the ideal positions relative to the box center.
    {
        const Crystal block = lattice({{0, 0, 0}, {.5, .5, 0}, {.5, 0, .5}, {0, .5, .5}}, {4.08, 4.08, 4.08}, {8, 8, 8});
        const size_t n = block.positions.size();
        auto mask = [&](auto&& inside) {
            std::vector<char> m(n);
            for(size_t i = 0; i < n; i++) {
                const auto& p = block.positions[i];
                m[i] = inside(p[0] - block.box[0] / 2, p[1] - block.box[1] / 2, p[2] - block.box[2] / 2);
            }
            return m;
        };
        auto radius = [](double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); };
        const auto slab = mask([](double, double, double z) { return std::abs(z) < 3.0; });
        const auto column = mask([](double x, double y, double) { return std::sqrt(x * x + y * y) < 3.0; });
        const auto cluster = mask([&](double x, double y, double z) { return radius(x, y, z) < 3.0; });
        const auto sphere = mask([&](double x, double y, double z) { return radius(x, y, z) < 10.0; });
        const auto sphereSlab = mask([&](double x, double y, double z) { return radius(x, y, z) < 10.0 || std::abs(z) < 3.0; });
        const auto all = mask([](double, double, double) { return true; });

        qInfo().noquote() << "Amorphous regions self-test: classification, ideal fcc";
        ok &= checkClassification(harness.run(QStringLiteral("block_ideal"), block, 3.5), {{0, 2048, 0, 0, 0, 0, 0}, 0, 0, 0});
        qInfo().noquote() << "Amorphous regions self-test: classification, disordered slab of 2 layers (planar defect)";
        const auto slab2 = mask([](double, double, double z) { return z > -2.5 && z < 0.5; });
        ok &= checkClassification(harness.run(QStringLiteral("block_slab2"), disorder(block, slab2), 3.5), {{0, 1814, 0, 226, 0, 0, 8}, 1, 0, 0});
        qInfo().noquote() << "Amorphous regions self-test: classification, disordered slab of 3 layers (planar defect)";
        ok &= checkClassification(harness.run(QStringLiteral("block_slab"), disorder(block, slab), 3.5), {{0, 1681, 0, 363, 0, 0, 4}, 2, 0, 0});
        qInfo().noquote() << "Amorphous regions self-test: classification, disordered column of radius 3 (linear defect)";
        ok &= checkClassification(harness.run(QStringLiteral("block_column"), disorder(block, column), 3.5), {{0, 1996, 0, 0, 51, 1, 0}, 2, 0, 0});
        qInfo().noquote() << "Amorphous regions self-test: classification, disordered cluster of radius 3 (point defect)";
        ok &= checkClassification(harness.run(QStringLiteral("block_cluster"), disorder(block, cluster), 3.5), {{0, 2042, 0, 0, 0, 6, 0}, 1, 0, 0});
        qInfo().noquote() << "Amorphous regions self-test: classification, disordered sphere of radius 10 (amorphous)";
        {
            Features f = harness.run(QStringLiteral("block_sphere"), disorder(block, sphere), 3.5);
            ok &= checkClassification(f, {{0, 1816, 220, 0, 0, 8, 4}, 3, 1, 220});
            ok &= check(QStringLiteral("amorphous fraction"), f.amorphousFraction, 220.0 / 2048);
            if(f.firstRegion.size() == 6) {
                ok &= check(QStringLiteral("region table: particles"), f.firstRegion[0], 220);
                ok &= check(QStringLiteral("region table: core particles"), f.firstRegion[1], 20);
                ok &= check(QStringLiteral("region table: max depth"), f.firstRegion[2], 3);
                ok &= check(QStringLiteral("region table: R1"), f.firstRegion[3], 4.56432294, 1e-6);
                ok &= check(QStringLiteral("region table: R2"), f.firstRegion[4], 4.31757477, 1e-6);
                ok &= check(QStringLiteral("region table: R3"), f.firstRegion[5], 4.15093655, 1e-6);
            }
            else {
                qCritical().noquote() << "  FAIL region table missing";
                ok = false;
            }
        }
        qInfo().noquote() << "Amorphous regions self-test: classification, sphere crossed by a slab (slab absorbed only near the sphere)";
        ok &= checkClassification(harness.run(QStringLiteral("block_sphere_slab"), disorder(block, sphereSlab), 3.5), {{0, 1533, 312, 196, 0, 2, 5}, 4, 1, 312});
        qInfo().noquote() << "Amorphous regions self-test: classification, fully disordered";
        const Crystal disordered = disorder(block, all);
        ok &= checkClassification(harness.run(QStringLiteral("block_disordered"), disordered, 3.5), {{0, 1, 2047, 0, 0, 0, 0}, 12, 1, 2047});

        qInfo().noquote() << "Amorphous regions self-test: classification, fcc film with free surfaces";
        Crystal film = lattice({{0, 0, 0}, {.5, .5, 0}, {.5, 0, .5}, {0, .5, .5}}, {4.08, 4.08, 4.08}, {8, 8, 6});
        film.box[2] += 12.0;
        ok &= checkClassification(harness.run(QStringLiteral("film"), film, 3.5), {{0, 1280, 0, 0, 0, 0, 256}, 0, 0, 0});

        // No crystalline particle reaches the threshold: every depth is -1 and the 3D core grows through the block.
        qInfo().noquote() << "Amorphous regions self-test: classification, no crystalline particle reachable";
        ok &= checkClassification(harness.run(QStringLiteral("block_unreachable"), disordered, 3.5, 0.5, nullptr, 13), {{0, 0, 2048, 0, 0, 0, 0}, -1, 1, 2048});

        // Only the lower half of the fully disordered block is analyzed; the other particles are Other and not neighbors.
        qInfo().noquote() << "Amorphous regions self-test: classification, only selected particles";
        std::vector<char> lower(n);
        for(size_t i = 0; i < n; i++)
            lower[i] = disordered.positions[i][2] < block.box[2] / 2;
        ok &= checkClassification(harness.run(QStringLiteral("block_selected"), disordered, 3.5, 0.5, &lower), {{960, 1, 1087, 0, 0, 0, 0}, 10, 1, 1087});
    }

    qInfo().noquote() << (ok ? "Amorphous regions self-test: ALL PASSED" : "Amorphous regions self-test: FAILED");
    return ok;
}

/******************************************************************************
* Batch mode: classification counts against the ground truth stored in the input particle type.
******************************************************************************/
void IdentifyAmorphousRegionsSelfTestService::runBatch(const QCommandLineParser& parser)
{
    if(!parser.isSet(QStringLiteral("amorphous-regions-summary")) && !parser.isSet(QStringLiteral("amorphous-regions-out")))
        throw Exception(tr("--amorphous-regions-run requires --amorphous-regions-summary and/or --amorphous-regions-out."));

    // Parameter grid.
    const QStringList names = {QStringLiteral("cutoff"), QStringLiteral("connectionThreshold"), QStringLiteral("minConnectedBonds"),
                               QStringLiteral("minDepth"), QStringLiteral("minRegionSize"), QStringLiteral("minCoordination")};
    OORef<IdentifyAmorphousRegionsModifier> modifier = OORef<IdentifyAmorphousRegionsModifier>::create();
    std::vector<std::vector<double>> grid = {{modifier->cutoff()}, {modifier->connectionThreshold()}, {double(modifier->minConnectedBonds())},
                                             {double(modifier->minDepth())}, {double(modifier->minRegionSize())}, {double(modifier->minCoordination())}};
    for(const QString& assignment : parser.values(QStringLiteral("amorphous-regions-set"))) {
        const qsizetype eq = assignment.indexOf(QLatin1Char('='));
        const qsizetype index = (eq > 0) ? names.indexOf(assignment.left(eq)) : -1;
        if(index < 0)
            throw Exception(tr("Invalid --amorphous-regions-set '%1': expected name=v1,v2,... with name one of %2.").arg(assignment, names.join(QStringLiteral(", "))));
        grid[index].clear();
        for(const QString& token : assignment.mid(eq + 1).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            bool parsed = false;
            grid[index].push_back(token.toDouble(&parsed));
            if(!parsed)
                throw Exception(tr("Invalid value '%1' in --amorphous-regions-set '%2'.").arg(token, assignment));
        }
        if(grid[index].empty())
            throw Exception(tr("No values in --amorphous-regions-set '%1'.").arg(assignment));
    }

    const QString inputPath = parser.value(QStringLiteral("amorphous-regions-run"));
    auto makePipeline = [&](OORef<Modifier> mod, int& lastFrame) {
        const QUrl url = QUrl::fromLocalFile(inputPath);
        OORef<FileSourceImporter> importer = dynamic_object_cast<FileSourceImporter>(FileImporter::autodetectFileFormat(url).blockForResult());
        if(!importer)
            throw Exception(tr("Could not detect the format of the input file."));
        importer->setMultiTimestepFile(true);
        OORef<FileSource> source = OORef<FileSource>::create();
        source->setSource({url}, std::move(importer), false);
        (void) source->updateListOfFrames().blockForResult();
        OORef<Pipeline> pipeline = OORef<Pipeline>::create();
        pipeline->setHead(source);
        pipeline->applyModifier(AnimationTime::fromFrame(0), false, mod);
        lastFrame = std::max(0, source->numberOfSourceFrames() - 1);
        return pipeline;
    };
    auto readInts = [](const Particles* particles, const Property* property) {
        std::vector<int> values(particles->elementCount());
        if(property) {
            BufferReadAccess<int32_t> acc(property);
            std::ranges::copy(acc, values.begin());
        }
        return values;
    };

    // Reference: PTM with its documented defaults.
    int lastFrame = 0;
    OORef<PolyhedralTemplateMatchingModifier> ptm = OORef<PolyhedralTemplateMatchingModifier>::create();
    OORef<Pipeline> ptmPipeline = makePipeline(ptm, lastFrame);
    PipelineFlowState ptmState = ptmPipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(lastFrame), true, false)).blockForResult();
    const Particles* ptmParticles = ptmState.expectObject<Particles>();
    const std::vector<int> ptmTypes = readInts(ptmParticles, ptmParticles->expectProperty(Particles::StructureTypeProperty));
    const std::vector<int> truth = readInts(ptmParticles, ptmParticles->getProperty(Particles::TypeProperty));
    const size_t count = truth.size();

    OORef<Pipeline> pipeline = makePipeline(modifier, lastFrame);
    QFile summary(parser.value(QStringLiteral("amorphous-regions-summary")));
    std::unique_ptr<QTextStream> summaryOut;
    if(parser.isSet(QStringLiteral("amorphous-regions-summary"))) {
        const bool writeHeader = !summary.exists() || summary.size() == 0;
        if(!summary.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
            throw Exception(tr("Cannot write %1").arg(summary.fileName()));
        summaryOut = std::make_unique<QTextStream>(&summary);
        if(writeHeader) {
            *summaryOut << "file," << names.join(QLatin1Char(','));
            for(int t = 1; t <= 2; t++) {
                *summaryOut << ",n_type" << t << ",ptm_other_type" << t;
                for(const char* s : {"other", "crystalline", "amorphous", "planar", "linear", "point", "surface"})
                    *summaryOut << "," << s << "_type" << t;
            }
            *summaryOut << ",region_count,largest_region,max_depth\n";
        }
    }

    // Cartesian product of the grid.
    std::array<size_t, 6> pick = {};
    bool first = true;
    while(true) {
        std::array<double, 6> v;
        for(int k = 0; k < 6; k++)
            v[k] = grid[k][pick[k]];
        modifier->setCutoff(v[0]);
        modifier->setConnectionThreshold(v[1]);
        modifier->setMinConnectedBonds(int(v[2]));
        modifier->setMinDepth(int(v[3]));
        modifier->setMinRegionSize(int(v[4]));
        modifier->setMinCoordination(int(v[5]));
        PipelineFlowState state = pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(lastFrame), true, false)).blockForResult();
        const Particles* particles = state.expectObject<Particles>();
        if(particles->elementCount() != count)
            throw Exception(tr("The two pipelines disagree on the number of particles."));
        const std::vector<int> stype = readInts(particles, particles->expectProperty(Particles::StructureTypeProperty));

        if(summaryOut) {
            std::array<std::array<int64_t, 9>, 3> counts = {};    // [type][0] = n, [1] = PTM Other, [2 + s] = structure s
            for(size_t i = 0; i < count; i++) {
                const int t = (truth[i] == 2) ? 2 : 1;
                counts[t][0]++;
                counts[t][1] += (ptmTypes[i] == 0);
                if(stype[i] >= 0 && stype[i] < 7)
                    counts[t][2 + stype[i]]++;
            }
            *summaryOut << QFileInfo(inputPath).fileName();
            for(double x : v)
                *summaryOut << "," << x;
            for(int t = 1; t <= 2; t++)
                for(int64_t c : counts[t])
                    *summaryOut << "," << c;
            *summaryOut << "," << state.getAttributeValue(QStringLiteral("IdentifyAmorphousRegions.region_count")).toLongLong()
                        << "," << state.getAttributeValue(QStringLiteral("IdentifyAmorphousRegions.largest_region_size")).toLongLong()
                        << "," << state.getAttributeValue(QStringLiteral("IdentifyAmorphousRegions.max_depth")).toInt() << "\n";
        }

        if(first && parser.isSet(QStringLiteral("amorphous-regions-out"))) {
            QFile file(parser.value(QStringLiteral("amorphous-regions-out")));
            if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
                throw Exception(tr("Cannot write %1").arg(file.fileName()));
            QTextStream out(&file);
            out << "id,input_type,structure,ptm,coordination,connected_bonds,averaged_q6,depth,region\n";
            BufferReadAccess<IdentifierIntType> ids(particles->expectProperty(Particles::IdentifierProperty));
            const std::vector<int> coordination = readInts(particles, particles->expectProperty(Particles::CoordinationProperty));
            const std::vector<int> connected = readInts(particles, particles->getProperty(QStringLiteral("Connected Bonds")));
            const std::vector<int> depth = readInts(particles, particles->getProperty(QStringLiteral("Disorder Depth")));
            const std::vector<int> region = readInts(particles, particles->getProperty(QStringLiteral("Amorphous Region")));
            BufferReadAccess<FloatType> q6(particles->getProperty(QStringLiteral("Averaged q6")));
            for(size_t i = 0; i < count; i++)
                out << ids[i] << "," << truth[i] << "," << stype[i] << "," << ptmTypes[i] << "," << coordination[i] << ","
                    << connected[i] << "," << q6[i] << "," << depth[i] << "," << region[i] << "\n";
        }
        first = false;

        int k = 0;
        while(k < 6 && ++pick[k] == grid[k].size())
            pick[k++] = 0;
        if(k == 6)
            break;
    }
    qInfo().noquote() << "Amorphous regions batch:" << inputPath << "frame" << lastFrame << "," << count << "particles";
}

}   // End of namespace
