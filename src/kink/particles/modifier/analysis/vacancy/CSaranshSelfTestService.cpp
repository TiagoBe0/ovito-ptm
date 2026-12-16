////////////////////////////////////////////////////////////////////////////////////////
//
//  Regression test and batch mode of the Kink port of the defect detection of CSaransh
//  (https://github.com/haptork/csaransh, csaransh_pp at commit 3480ae8). Available ONLY under the terms of the GNU General
//  Public License version 3 (see LICENSE.GPL.txt), not under the MIT license.
//
//  This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
//  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//
////////////////////////////////////////////////////////////////////////////////////////

#include <kink/particles/Particles.h>
#include <kink/particles/modifier/analysis/vacancy/CSaranshDefectModifier.h>
#include <kink/particles/objects/Particles.h>
#include <kink/stdobj/table/DataTable.h>
#include <kink/core/app/StandaloneApplication.h>
#include <kink/core/dataset/io/FileImporter.h>
#include <kink/core/dataset/io/FileSource.h>
#include <kink/core/dataset/io/FileSourceImporter.h>
#include <kink/core/dataset/pipeline/ModificationNode.h>
#include <kink/core/dataset/pipeline/PipelineEvaluationRequest.h>
#include <kink/core/dataset/scene/Pipeline.h>
#include <kink/core/utilities/Exception.h>
#include <kink/core/utilities/concurrent/MainThreadOperation.h>
#include "CSaranshSelfTestService.h"
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QTextStream>
#include <cstdio>
#include <random>

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(CSaranshSelfTestService);

namespace {

constexpr double A0 = 2.866;    // Fe
constexpr int NCELLS = 10;

using Vec = std::array<double,3>;

/// A test frame: lattice sites to remove and atoms to add, in units of a0.
struct Case {
    const char* name;
    std::vector<Vec> removed;
    std::vector<Vec> added;
};

const std::vector<Case> CASES = {
    {"perfect crystal", {}, {}},
    {"interior vacancy", {{5, 5, 5}}, {}},
    {"distant Frenkel pair", {{5, 5, 5}}, {{2.6, 2.55, 7.12}}},
    {"close Frenkel pair", {{5, 5, 5}}, {{5.15, 5.35, 5.6}}},
    {"boundary vacancy", {{0, 5, 5}}, {}},
    {"stray atom far outside the crystal", {}, {{350, 350, 350}}},
    {"unwrapped atom", {{5, 5, 5}}, {{5 - NCELLS, 5, 5}}},
    // Same pair geometry along +z and -z: csaransh-pp recombines the vacancy but exports the interstitial along +z.
    {"close Frenkel pair along +z", {{5, 5, 5}}, {{5, 5, 5.8}}},
    {"close Frenkel pair along -z", {{5, 5, 5}}, {{5, 5, 4.2}}},
    {"divacancy", {{5, 5, 5}, {5, 5, 6}}, {}},
};

/// Writes one dump frame per case: a BCC crystal of NCELLS^3 cells with uniform displacements of up to 0.02 a0.
void writeDump(const QString& path)
{
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(QStringLiteral("Cannot write test dump %1").arg(path));
    QTextStream out(&file);
    out.setRealNumberPrecision(10);
    const double L = NCELLS * A0;
    for(size_t frame = 0; frame < CASES.size(); frame++) {
        const Case& c = CASES[frame];
        std::mt19937 rng(4242 + (unsigned)frame);
        std::uniform_real_distribution<double> noise(-0.02 * A0, 0.02 * A0);
        std::vector<Vec> atoms;
        for(int i = 0; i < NCELLS; i++) for(int j = 0; j < NCELLS; j++) for(int k = 0; k < NCELLS; k++) {
            for(double b : {0.0, 0.5}) {
                const Vec site{i + b, j + b, k + b};
                if(std::find(c.removed.begin(), c.removed.end(), site) != c.removed.end()) continue;
                atoms.push_back({site[0] * A0 + noise(rng), site[1] * A0 + noise(rng), site[2] * A0 + noise(rng)});
            }
        }
        for(const Vec& a : c.added)
            atoms.push_back({a[0] * A0, a[1] * A0, a[2] * A0});
        out << "ITEM: TIMESTEP\n" << frame << "\nITEM: NUMBER OF ATOMS\n" << atoms.size() << "\nITEM: BOX BOUNDS pp pp pp\n";
        for(int dim = 0; dim < 3; dim++)
            out << "0 " << L << "\n";
        out << "ITEM: ATOMS id type x y z\n";
        for(size_t i = 0; i < atoms.size(); i++)
            out << (i + 1) << " 1 " << atoms[i][0] << " " << atoms[i][1] << " " << atoms[i][2] << "\n";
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

struct Options {
    double a0 = A0;
    double thresholdFactor = 0.345;
    bool ignoreBoundary = true;
    bool safeChecks = false;
    bool addThresholdDefects = true;
    bool filterZeroSizeClusters = false;
    bool outputDefects = true;
    bool faithful = false;
};

/// Builds a pipeline that applies a freshly created modifier to the given file. The attributes of the output are keyed
/// by the modification node, which lives only as long as the pipeline.
OORef<Pipeline> makePipeline(const QUrl& url, const Options& options, ModificationNode*& node, OORef<FileSource>& source)
{
    OORef<FileSourceImporter> importer = dynamic_object_cast<FileSourceImporter>(FileImporter::autodetectFileFormat(url).blockForResult());
    if(!importer)
        throw Exception(QStringLiteral("Could not detect the format of the input file."));
    importer->setMultiTimestepFile(true);
    source = OORef<FileSource>::create();
    source->setSource({url}, std::move(importer), false);
    (void) source->updateListOfFrames().blockForResult();
    OORef<Pipeline> pipeline = OORef<Pipeline>::create();
    pipeline->setHead(source);
    OORef<CSaranshDefectModifier> mod = OORef<CSaranshDefectModifier>::create();
    mod->setLatticeConstant(options.a0);
    mod->setIgnoreBoundaryDefects(options.ignoreBoundary);
    mod->setSafeRunChecks(options.safeChecks);
    mod->setThresholdFactor(options.thresholdFactor);
    mod->setAddThresholdDefects(options.addThresholdDefects);
    mod->setFilterZeroSizeClusters(options.filterZeroSizeClusters);
    mod->setOutputDefects(options.outputDefects);
    mod->setFaithfulToCSaransh(options.faithful);
    node = pipeline->applyModifier(AnimationTime::fromFrame(0), false, mod);
    return pipeline;
}

/// Evaluates the pipeline; returns false and the error text if the modifier failed.
bool evaluate(Pipeline* pipeline, int frame, PipelineFlowState& state, QString& error)
{
    try {
        state = pipeline->evaluatePipeline(PipelineEvaluationRequest(AnimationTime::fromFrame(frame), true, false)).blockForResult();
    }
    catch(const Exception& ex) {
        error = ex.messages().join(QStringLiteral(" "));
        return false;
    }
    if(state.status().type() == PipelineStatus::Error) {
        error = state.status().text();
        return false;
    }
    return true;
}

qlonglong attribute(const PipelineFlowState& state, ModificationNode* node, const char* name)
{
    const QVariant value = state.getAttributeValue(node, QLatin1String(name));
    if(!value.isValid())
        throw Exception(QStringLiteral("The attribute %1 is missing from the pipeline output: %2").arg(QLatin1String(name)).arg(state.status().text()));
    return value.toLongLong();
}

/// Checks the surviving vacancies and interstitials of one frame and their positions.
bool checkCase(const QUrl& url, int frame, const Options& options, size_t expectedVacancies, size_t expectedInterstitials, bool expectRecombined)
{
    const Case& c = CASES[frame];
    const QString label = QStringLiteral("%1%2%3%4").arg(c.name).arg(options.ignoreBoundary ? "" : ", boundary defects kept")
        .arg(options.addThresholdDefects ? "" : ", no threshold pairs").arg(options.faithful ? ", faithful to csaransh-pp" : "");
    ModificationNode* node = nullptr;
    OORef<FileSource> source;
    OORef<Pipeline> pipeline = makePipeline(url, options, node, source);
    PipelineFlowState state;
    QString error;
    if(!evaluate(pipeline, frame, state, error))
        return check(label, false, QStringLiteral("evaluation failed: %1").arg(error));

    const qlonglong vacancies = attribute(state, node, "CSaransh.vacancy_count");
    const qlonglong interstitials = attribute(state, node, "CSaransh.interstitial_count");
    const qlonglong defects = attribute(state, node, "CSaransh.defect_count");
    bool ok = check(label + QStringLiteral(" counts"), vacancies == (qlonglong)expectedVacancies && interstitials == (qlonglong)expectedInterstitials,
        QStringLiteral("%1 vacancies, %2 interstitials surviving of %3 defects (expected %4, %5)").arg(vacancies).arg(interstitials).arg(defects).arg(expectedVacancies).arg(expectedInterstitials));

    // Surviving vacancies must sit on the removed sites, surviving interstitials on the added atoms.
    const Particles* out = state.expectObject<Particles>();
    BufferReadAccess<Point3> pos(out->expectProperty(Particles::PositionProperty));
    BufferReadAccess<int32_t> inter(out->expectProperty(QStringLiteral("Interstitial"), Property::Int32));
    BufferReadAccess<int32_t> surv(out->expectProperty(QStringLiteral("Surviving"), Property::Int32));
    if(expectRecombined) {
        size_t recombinedVacancies = 0, recombinedInterstitials = 0;
        for(size_t i = 0; i < pos.size(); i++)
            if(!surv[i]) (inter[i] ? recombinedInterstitials : recombinedVacancies)++;
        ok &= check(label + QStringLiteral(" recombined pair"), recombinedVacancies >= 1 && recombinedInterstitials >= 1,
            QStringLiteral("%1 vacancies and %2 interstitials marked as not surviving").arg(recombinedVacancies).arg(recombinedInterstitials));
    }
    ok &= check(label + QStringLiteral(" defect particles"), (qlonglong)pos.size() == defects, QStringLiteral("%1 particles").arg(pos.size()));
    for(size_t i = 0; i < pos.size(); i++) {
        if(!surv[i]) continue;
        const std::vector<Vec>& targets = inter[i] ? c.added : c.removed;
        const double tolerance = inter[i] ? 1e-6 : 0.1 * A0;
        double best = 1e30;
        for(const Vec& t : targets)
            best = std::min(best, std::sqrt(std::pow(pos[i].x() - t[0] * A0, 2) + std::pow(pos[i].y() - t[1] * A0, 2) + std::pow(pos[i].z() - t[2] * A0, 2)));
        ok &= check(label + (inter[i] ? QStringLiteral(" interstitial position") : QStringLiteral(" vacancy position")), best < tolerance,
            QStringLiteral("%1 A from the expected position (tolerance %2 A)").arg(best).arg(tolerance));
    }
    return ok;
}

/// Checks the attribute in_cluster_V (surviving vacancies in clusters, percent) of one frame.
bool checkInClusterV(const QUrl& url, int frame, const Options& options, double expected)
{
    const QString label = QStringLiteral("%1 in_cluster_V%2").arg(CASES[frame].name).arg(options.faithful ? ", faithful to csaransh-pp" : "");
    ModificationNode* node = nullptr;
    OORef<FileSource> source;
    OORef<Pipeline> pipeline = makePipeline(url, options, node, source);
    PipelineFlowState state;
    QString error;
    if(!evaluate(pipeline, frame, state, error))
        return check(label, false, QStringLiteral("evaluation failed: %1").arg(error));
    const double value = state.getAttributeValue(node, QStringLiteral("CSaransh.in_cluster_V")).toDouble();
    const qlonglong clusters = attribute(state, node, "CSaransh.cluster_count");
    return check(label, std::abs(value - expected) < 1e-9 && clusters == 1,
        QStringLiteral("%1 % in %2 clusters (expected %3 % in 1 cluster)").arg(value).arg(clusters).arg(expected));
}

/// The modifier must fail on the given frame with the given options.
bool checkFailure(const QUrl& url, int frame, const Options& options, const QString& name, const QString& expectedText = {})
{
    ModificationNode* node = nullptr;
    OORef<FileSource> source;
    OORef<Pipeline> pipeline = makePipeline(url, options, node, source);
    PipelineFlowState state;
    QString error;
    const bool evaluated = evaluate(pipeline, frame, state, error);
    return check(name, !evaluated && error.contains(expectedText), evaluated ? QStringLiteral("no error, status: %1").arg(state.status().text()) : error);
}

/// With outputDefects off the atoms must be kept and the counts still reported.
bool checkKeepAtoms(const QUrl& url, int frame, size_t expectedAtoms)
{
    Options options;
    options.outputDefects = false;
    ModificationNode* node = nullptr;
    OORef<FileSource> source;
    OORef<Pipeline> pipeline = makePipeline(url, options, node, source);
    PipelineFlowState state;
    QString error;
    if(!evaluate(pipeline, frame, state, error))
        return check(QStringLiteral("atoms kept without defect output"), false, QStringLiteral("evaluation failed: %1").arg(error));
    const size_t n = state.expectObject<Particles>()->elementCount();
    const qlonglong vacancies = attribute(state, node, "CSaransh.vacancy_count");
    const qlonglong interstitials = attribute(state, node, "CSaransh.interstitial_count");
    return check(QStringLiteral("atoms kept without defect output"), n == expectedAtoms && vacancies == 1 && interstitials == 1,
        QStringLiteral("%1 particles (expected %2), %3 vacancies, %4 interstitials").arg(n).arg(expectedAtoms).arg(vacancies).arg(interstitials));
}

/// The modifier must succeed on the given frame with a warning that contains the given text.
bool checkWarning(const QUrl& url, int frame, const QString& name, const QString& expectedText)
{
    ModificationNode* node = nullptr;
    OORef<FileSource> source;
    OORef<Pipeline> pipeline = makePipeline(url, Options{}, node, source);
    PipelineFlowState state;
    QString error;
    if(!evaluate(pipeline, frame, state, error))
        return check(name, false, QStringLiteral("evaluation failed: %1").arg(error));
    const PipelineStatus& status = state.status();
    return check(name, status.type() == PipelineStatus::Warning && status.text().contains(expectedText),
        QStringLiteral("status %1: %2").arg((int)status.type()).arg(status.text()));
}

}   // End of anonymous namespace

/******************************************************************************
* Registers the command-line options handled by this service.
******************************************************************************/
void CSaranshSelfTestService::registerCommandLineOptions(QCommandLineParser& cmdLineParser)
{
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-selftest")},
        tr("Run the in-process regression test for the CSaransh defect analysis modifier and exit (0 on success, 1 on any failed check).")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-run")},
        tr("Run the CSaransh defect analysis modifier on the last frame of the given file and write the defects (see --csaransh-out)."), tr("file")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-out")},
        tr("Output text file of --csaransh-run: one 'x y z interstitial cluster surviving' line per defect and a final 'SUMMARY key=value ...' line, or a single 'ERROR message' line."), tr("file")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-a0")},
        tr("BCC lattice constant used by --csaransh-run."), tr("length")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-keep-boundary")},
        tr("--csaransh-run: do not ignore boundary defects (csaransh-pp -sb).")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-safe-checks")},
        tr("--csaransh-run: reject frames with anomalous defect counts, as csaransh-pp does without -sc.")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-no-threshold-defects")},
        tr("--csaransh-run: do not add pairs for displaced atoms (csaransh-pp -sd).")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-filter-zero")},
        tr("--csaransh-run: drop fully recombined clusters (csaransh-pp -sz).")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-threshold")},
        tr("--csaransh-run: displacement threshold in units of a0 (csaransh-pp -pt, default 0.345)."), tr("factor")));
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("csaransh-faithful")},
        tr("--csaransh-run: reproduce csaransh-pp exactly, without correcting the recombination of free interstitials and in_cluster_V.")));
}

/******************************************************************************
* Runs the self-test after the application has entered the main event loop.
******************************************************************************/
void CSaranshSelfTestService::applicationStarted()
{
    const QCommandLineParser& parser = StandaloneApplication::instance()->cmdLineParser();
    if(!parser.isSet(QStringLiteral("csaransh-run")) && !parser.isSet(QStringLiteral("csaransh-selftest")))
        return;

    // Run as a non-interactive operation, like a script, so that the modifier starts from its documented
    // defaults instead of the parameter values saved as defaults in the GUI.
    MainThreadOperation operation(*this_task::ui(), MainThreadOperation::Isolated, false);

    if(parser.isSet(QStringLiteral("csaransh-run"))) {
        runBatch(parser);
        QCoreApplication::exit(0);
        return;
    }

    bool ok = false;
    try {
        ok = runTest();
    }
    catch(const Exception& ex) {
        qCritical().noquote() << "CSaransh self-test: FAILED with an exception:";
        for(const QString& msg : ex.messages())
            qCritical().noquote() << msg;
        ok = false;
    }
    catch(const std::exception& ex) {
        qCritical().noquote() << "CSaransh self-test: FAILED with an exception:" << QString::fromLocal8Bit(ex.what());
        ok = false;
    }
    // In --nogui mode QCoreApplication::exit() has no effect here; throwing yields exit code 1.
    if(!ok)
        throw Exception(tr("CSaransh self-test failed."));
    QCoreApplication::exit(0);
}

/******************************************************************************
* Batch mode: runs the modifier on a file and writes the detected defects.
******************************************************************************/
void CSaranshSelfTestService::runBatch(const QCommandLineParser& parser)
{
    if(!parser.isSet(QStringLiteral("csaransh-out")) || !parser.isSet(QStringLiteral("csaransh-a0")))
        throw Exception(tr("--csaransh-run requires --csaransh-out and --csaransh-a0."));
    Options options;
    bool parsed = false;
    options.a0 = parser.value(QStringLiteral("csaransh-a0")).toDouble(&parsed);
    if(!parsed || !(options.a0 > 0) || !std::isfinite(options.a0))
        throw Exception(tr("--csaransh-a0 must be a positive number."));
    options.ignoreBoundary = !parser.isSet(QStringLiteral("csaransh-keep-boundary"));
    options.safeChecks = parser.isSet(QStringLiteral("csaransh-safe-checks"));
    options.addThresholdDefects = !parser.isSet(QStringLiteral("csaransh-no-threshold-defects"));
    options.filterZeroSizeClusters = parser.isSet(QStringLiteral("csaransh-filter-zero"));
    options.faithful = parser.isSet(QStringLiteral("csaransh-faithful"));
    if(parser.isSet(QStringLiteral("csaransh-threshold"))) {
        options.thresholdFactor = parser.value(QStringLiteral("csaransh-threshold")).toDouble(&parsed);
        if(!parsed || !(options.thresholdFactor >= 0))
            throw Exception(tr("--csaransh-threshold must be a non-negative number."));
    }

    ModificationNode* node = nullptr;
    OORef<FileSource> source;
    OORef<Pipeline> pipeline = makePipeline(QUrl::fromLocalFile(parser.value(QStringLiteral("csaransh-run"))), options, node, source);
    const int lastFrame = std::max(0, source->numberOfSourceFrames() - 1);
    PipelineFlowState state;
    QString error;
    const bool evaluated = evaluate(pipeline, lastFrame, state, error);

    QFile file(parser.value(QStringLiteral("csaransh-out")));
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(tr("Cannot write %1").arg(file.fileName()));
    QTextStream out(&file);
    if(!evaluated) {
        out << "ERROR " << QString(error).replace(QLatin1Char('\n'), QLatin1Char(' ')) << "\n";
        out.flush();
        if(out.status() != QTextStream::Ok || file.error() != QFileDevice::NoError)
            throw Exception(tr("Error writing %1").arg(file.fileName()));
        qInfo().noquote() << "CSaransh: frame" << lastFrame << "->" << error;
        return;
    }
    const Particles* defects = state.expectObject<Particles>();
    BufferReadAccess<Point3> pos(defects->expectProperty(Particles::PositionProperty));
    BufferReadAccess<int32_t> inter(defects->expectProperty(QStringLiteral("Interstitial"), Property::Int32));
    BufferReadAccess<int64_t> cluster(defects->expectProperty(Particles::ClusterProperty));
    BufferReadAccess<int32_t> surv(defects->expectProperty(QStringLiteral("Surviving"), Property::Int32));
    char line[160];
    for(size_t i = 0; i < pos.size(); i++) {
        std::snprintf(line, sizeof(line), "%.17g %.17g %.17g %d %lld %d\n", (double)pos[i].x(), (double)pos[i].y(), (double)pos[i].z(), inter[i], (long long)cluster[i], surv[i]);
        out << line;
    }
    // Summary in the terms of the csaransh-pp JSON output: clusterSizes = net size per cluster id.
    out << "SUMMARY n_defects=" << state.getAttributeValue(node, QStringLiteral("CSaransh.interstitial_count")).toLongLong()
        << " n_clusters=" << state.getAttributeValue(node, QStringLiteral("CSaransh.cluster_count")).toLongLong()
        << " max_cluster_size_I=" << state.getAttributeValue(node, QStringLiteral("CSaransh.max_cluster_size_I")).toLongLong()
        << " max_cluster_size_V=" << state.getAttributeValue(node, QStringLiteral("CSaransh.max_cluster_size_V")).toLongLong();
    for(const char* name : {"in_cluster_I", "in_cluster_V"}) {
        std::snprintf(line, sizeof(line), " %s=%.17g", name, state.getAttributeValue(node, QStringLiteral("CSaransh.") + QLatin1String(name)).toDouble());
        out << line;
    }
    out << " clusterSizes=";
    if(const DataTable* table = state.getObjectBy<DataTable>(node, QStringLiteral("csaransh-clusters"))) {
        BufferReadAccess<int64_t> ids(table->expectProperty(QStringLiteral("Cluster"), Property::Int64));
        BufferReadAccess<int32_t> net(table->expectProperty(QStringLiteral("Net Size"), Property::Int32));
        for(size_t i = 0; i < ids.size(); i++)
            out << (i ? "," : "") << ids[i] << ":" << net[i];
    }
    out << "\n";
    out.flush();
    if(out.status() != QTextStream::Ok || file.error() != QFileDevice::NoError)
        throw Exception(tr("Error writing %1").arg(file.fileName()));
    qInfo().noquote() << "CSaransh: frame" << lastFrame << "->" << pos.size() << "defects,"
        << QString(state.status().text()).replace(QLatin1Char('\n'), QLatin1Char(' '));
}

/******************************************************************************
* Runs all checks.
******************************************************************************/
bool CSaranshSelfTestService::runTest()
{
    QTemporaryDir dir;
    if(!dir.isValid())
        throw Exception(QStringLiteral("Cannot create a temporary directory."));
    const QString path = dir.filePath(QStringLiteral("csaransh_test.dump"));
    writeDump(path);
    const QUrl url = QUrl::fromLocalFile(path);

    Options keepBoundary;
    keepBoundary.ignoreBoundary = false;
    Options safeChecks;
    safeChecks.safeChecks = true;
    Options noLatticeConstant;
    noLatticeConstant.a0 = 0;

    bool ok = true;
    ok &= checkCase(url, 0, Options{}, 0, 0, false);
    ok &= checkCase(url, 0, keepBoundary, 0, 0, false);
    ok &= checkCase(url, 1, Options{}, 1, 0, false);
    ok &= checkCase(url, 2, Options{}, 1, 1, false);
    ok &= checkCase(url, 3, Options{}, 0, 0, true);
    // Without threshold pairs, the only non-surviving pair is the one recombined by clean().
    Options noThresholdPairs;
    noThresholdPairs.addThresholdDefects = false;
    ok &= checkCase(url, 3, noThresholdPairs, 0, 0, true);
    ok &= checkCase(url, 4, Options{}, 0, 0, false);
    ok &= checkCase(url, 4, keepBoundary, 1, 0, false);
    ok &= checkFailure(url, 1, noLatticeConstant, QStringLiteral("missing lattice constant"));
    ok &= checkFailure(url, 1, safeChecks, QStringLiteral("safe-run checks reject a vacancy without interstitial"));
    ok &= checkFailure(url, 5, Options{}, QStringLiteral("stray atom far outside the crystal stops at the defect limit"), QStringLiteral("Too many defects for a crystal"));
    Options tinyLatticeConstant;
    tinyLatticeConstant.a0 = 0.05;
    ok &= checkFailure(url, 0, tinyLatticeConstant, QStringLiteral("absurd lattice constant stops at the defect limit"), QStringLiteral("Too many defects for a crystal"));
    ok &= checkKeepAtoms(url, 2, 2 * NCELLS * NCELLS * NCELLS);
    // Corrected by default: the pair recombines in both directions and in_cluster_V counts the vacancies.
    // faithfulToCSaransh reproduces csaransh-pp, including both of its flaws.
    Options faithful;
    faithful.faithful = true;
    ok &= checkCase(url, 7, Options{}, 0, 0, true);
    ok &= checkCase(url, 8, Options{}, 0, 0, true);
    ok &= checkCase(url, 7, faithful, 0, 1, false);
    ok &= checkCase(url, 8, faithful, 0, 0, true);
    ok &= checkInClusterV(url, 9, Options{}, 100.0);
    ok &= checkInClusterV(url, 9, faithful, 0.0);
    ok &= checkWarning(url, 6, QStringLiteral("unwrapped atom is reported"), QStringLiteral("outside the simulation cell"));

    qInfo().noquote() << (ok ? "CSaransh self-test: ALL PASSED" : "CSaransh self-test: FAILED");
    return ok;
}

}   // End of namespace
