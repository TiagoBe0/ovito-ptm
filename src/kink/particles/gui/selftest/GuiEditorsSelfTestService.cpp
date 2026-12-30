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

#include <kink/particles/gui/ParticlesGui.h>
#include <kink/particles/modifier/modify/CreateBondsModifier.h>
#include <kink/gui/desktop/mainwin/MainWindow.h>
#include <kink/gui/desktop/mainwin/MainWindowUI.h>
#include <kink/gui/desktop/mainwin/cmdpanel/CommandPanel.h>
#include <kink/gui/desktop/mainwin/cmdpanel/ModifyCommandPage.h>
#include <kink/gui/desktop/mainwin/data_inspector/DataInspectorPanel.h>
#include <kink/gui/desktop/mainwin/OverlayDrawer.h>
#include <kink/gui/base/actions/ActionManager.h>
#include <kink/particles/objects/Particles.h>
#include <kink/gui/desktop/properties/PropertiesPanel.h>
#include <kink/gui/desktop/properties/PropertiesEditor.h>
#include <kink/gui/desktop/properties/DefaultPropertiesEditor.h>
#include <kink/gui/base/mainwin/AvailableModifiersModel.h>
#include <kink/gui/base/mainwin/PipelineListModel.h>
#include <kink/gui/base/mainwin/PipelineListItem.h>
#include <kink/stdobj/gui/widgets/DataTablePlotWidget.h>
#include <kink/stdobj/gui/io/DataTablePlotExporter.h>
#include <kink/core/dataset/scene/Scene.h>
#include <kink/core/app/StandaloneApplication.h>
#include <kink/core/viewport/ViewportSettings.h>
#include <kink/core/dataset/pipeline/ModificationNode.h>
#include <kink/core/dataset/pipeline/PipelineEvaluationRequest.h>
#include <kink/core/dataset/scene/Pipeline.h>
#include <kink/core/utilities/concurrent/MainThreadOperation.h>
#include "GuiEditorsSelfTestService.h"

#include <QCommandLineParser>
#include <QCheckBox>
#include <QImage>
#include <QPushButton>
#include <kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.h>
#include <QTextStream>
#include <QCompleter>
#include <QTemporaryDir>
#include <QSettings>

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(GuiEditorsSelfTestService);

namespace {

/// 64-bit LCG, uniform in [0,1).
struct Random {
    uint64_t state = 123456789;
    double operator()() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return (double)(state >> 11) / (double)(1ULL << 53);
    }
};

/// Diamond-cubic carbon, 4x4x4 unit cells (512 atoms), three frames with small random displacements.
/// Atom 1 is missing from frames 1 and 2, so that they contain one vacancy relative to frame 0.
void writeCarbonDump(const QString& path)
{
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(QStringLiteral("Cannot write test data file %1").arg(path));
    QTextStream out(&file);
    const double a = 3.567;
    const int n = 4;
    static const double basis[8][3] = {{0,0,0},{0,0.5,0.5},{0.5,0,0.5},{0.5,0.5,0},
                                       {0.25,0.25,0.25},{0.25,0.75,0.75},{0.75,0.25,0.75},{0.75,0.75,0.25}};
    Random random;
    for(int frame = 0; frame < 3; frame++) {
        out << "ITEM: TIMESTEP\n" << frame * 100 << "\n";
        out << "ITEM: NUMBER OF ATOMS\n" << 8 * n * n * n - (frame == 0 ? 0 : 1) << "\n";
        out << "ITEM: BOX BOUNDS pp pp pp\n";
        for(int d = 0; d < 3; d++) out << "0 " << a * n << "\n";
        out << "ITEM: ATOMS id element x y z\n";
        int id = 1;
        for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) for(int k = 0; k < n; k++) for(const auto& b : basis) {
            const double noise = frame == 0 ? 0.0 : 0.05;
            const double x = a * (i + b[0]) + noise * (random() - 0.5);
            const double y = a * (j + b[1]) + noise * (random() - 0.5);
            const double z = a * (k + b[2]) + noise * (random() - 0.5);
            if(id == 1 && frame != 0) {
                id++;
                continue;
            }
            out << QString::asprintf("%d C %.6f %.6f %.6f\n", id++, x, y, z);
        }
    }
}

/// Gaussian cube file (bohr units) with two atoms and a sum of two Gaussian densities on a 20^3 grid.
void writeCube(const QString& path)
{
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw Exception(QStringLiteral("Cannot write test data file %1").arg(path));
    QTextStream out(&file);
    const int n = 20;
    const double h = 0.5;
    const double atoms[2][3] = {{3.1, 4.0, 5.2}, {6.3, 5.1, 4.4}};
    out << "GUI editors self-test\nTwo Gaussian densities\n";
    out << "2 0.0 0.0 0.0\n";
    for(int d = 0; d < 3; d++)
        out << n << " " << (d == 0 ? h : 0.0) << " " << (d == 1 ? h : 0.0) << " " << (d == 2 ? h : 0.0) << "\n";
    for(const auto& p : atoms)
        out << QString::asprintf("1 1.0 %.6f %.6f %.6f\n", p[0], p[1], p[2]);
    int column = 0;
    for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) for(int k = 0; k < n; k++) {
        double rho = 0;
        for(const auto& p : atoms) {
            const double dx = i * h - p[0], dy = j * h - p[1], dz = k * h - p[2];
            rho += std::exp(-(dx*dx + dy*dy + dz*dz) / 1.2);
        }
        out << QString::asprintf("%.8e ", rho);
        if(++column % 6 == 0) out << "\n";
    }
    out << "\n";
}

}   // End of anonymous namespace

/******************************************************************************
* Registers the command-line options handled by this service.
******************************************************************************/
void GuiEditorsSelfTestService::registerCommandLineOptions(QCommandLineParser& cmdLineParser)
{
    cmdLineParser.addOption(QCommandLineOption(QStringList{QStringLiteral("gui-editors-selftest")},
        tr("Run the GUI smoke test of the modifier editors on generated data ('particles' or 'grid') and exit "
           "(0 on success, 1 on any failure)."), QStringLiteral("mode")));
}

/******************************************************************************
* Starts the test after the main window has been created.
******************************************************************************/
void GuiEditorsSelfTestService::applicationStarted()
{
    const QCommandLineParser& parser = StandaloneApplication::instance()->cmdLineParser();
    if(!parser.isSet(QStringLiteral("gui-editors-selftest")))
        return;
    _ui = dynamic_object_cast<MainWindowUI>(this_task::ui()).get();
    if(!_ui)
        throw Exception(tr("The GUI editors self-test requires the graphical user interface (do not pass --nogui)."));

    // The widgets are created all the same while the window is hidden. Painting is not needed, and on Qt's
    // offscreen platform flushing the OpenGL viewport widgets crashes inside Qt. Without a visible window,
    // Qt would leave the event loop as soon as the task manager releases its QEventLoopLocker.
    QGuiApplication::setQuitOnLastWindowClosed(false);
    QCoreApplication::setQuitLockEnabled(false);
    _ui->mainWindow()->hide();

    QString dataFile;
    const QString mode = parser.value(QStringLiteral("gui-editors-selftest"));
    if(mode == QStringLiteral("particles")) {
        dataFile = _dir.filePath(QStringLiteral("carbon.dump"));
        writeCarbonDump(dataFile);
        _steps = {
            {"TimeSeriesModifier"}, {"TimeAveragingModifier"}, {"ReducePropertyModifier"},
            {"DifferenceBetweenFramesModifier"}, {"SpatialBinningModifier"},
            {"IdentifyFCCPlanarFaultsModifier", true},      // Requires a structure identification upstream.
            {"CalculateLocalEntropyModifier"}, {"BondLengthDistributionModifier"}, {"BondAngleDistributionModifier"},
            {"FindRingsModifier"}, {"StructureFactorModifier"}, {"ShrinkWrapBoxModifier"},
            {"RenderLAMMPSRegionsModifier"}, {"BondOrderModifier"},
            {"ColorByTypeModifier"}, {"SliceModifier"}, {"ConstructSurfaceModifier"}, {"DislocationAnalysisModifier"},
            {"VacancyAnalysisModifier", false, true},       // Evaluated at the last frame, which has a vacancy.
            {"DelaunayVacancyModifier"},
            {"CSaranshDefectModifier", true},              // Requires the lattice constant, which has no default.
            {"IdentifyAmorphousRegionsModifier"},
        };
    }
    else if(mode == QStringLiteral("grid")) {
        dataFile = _dir.filePath(QStringLiteral("density.cube"));
        writeCube(dataFile);
        _steps = { {"BaderChargeIntegrationModifier"}, {"CreateIsosurfaceModifier"} };
    }
    else {
        throw Exception(tr("Unknown mode for --gui-editors-selftest: '%1' (expected 'particles' or 'grid').").arg(mode));
    }

    // Watchdog: a modal dialog (e.g. an unexpected error message box) would block the test forever.
    QTimer::singleShot(std::chrono::minutes(5), qApp, []() {
        qCritical().noquote() << "GUI editors self-test: FAILED, timed out (a modal dialog may be blocking the event loop)";
        std::_Exit(1);
    });

    qInfo().noquote() << "GUI editors self-test: importing" << dataFile;
    _ui->importFiles({QUrl::fromLocalFile(dataFile)});

    _timer.setInterval(50);
    QObject::connect(&_timer, &QTimer::timeout, &_timer, [this]() {
        try {
            tick();
        }
        catch(const Exception& ex) {
            qCritical().noquote() << "GUI editors self-test: FAILED with an exception:" << ex.messages().join(QStringLiteral(" "));
            _failures++;
            finish();
        }
    });
    _timer.start();
}

/******************************************************************************
* Finds the pipeline node holding a modifier of the given class.
******************************************************************************/
ModificationNode* GuiEditorsSelfTestService::findNode(const QString& className) const
{
    Pipeline* pipeline = _ui->mainWindow()->commandPanel()->modifyPage()->pipelineListModel()->selectedPipeline();
    if(!pipeline)
        return nullptr;
    for(PipelineNode* node = pipeline->head(); node; ) {
        ModificationNode* modNode = dynamic_object_cast<ModificationNode>(node);
        if(!modNode)
            break;
        if(modNode->modifier() && modNode->modifier()->getOOClass().name() == className)
            return modNode;
        node = modNode->input();
    }
    return nullptr;
}

/******************************************************************************
* Checks the vacancy cluster chart in the editor and its export to an image file.
******************************************************************************/
void GuiEditorsSelfTestService::checkClusterChart(ModificationNode* node)
{
    PropertiesEditor* editor = findEditor(node);
    auto* chart = editor ? editor->container()->findChild<DataTablePlotWidget*>(QStringLiteral("clusterChart")) : nullptr;
    auto* button = editor ? editor->container()->findChild<QPushButton*>(QStringLiteral("exportClusterChart")) : nullptr;
    const DataTable* table = chart ? chart->table() : nullptr;
    bool ok = button && table && table->elementCount() != 0 && table->identifier() == QStringLiteral("delaunay-vacancy-clusters")
        && button->isEnabled();
    if(ok) {
        const QString path = _dir.filePath(QStringLiteral("clusters.png"));
        MainThreadOperation operation(*_ui, MainThreadOperation::Isolated);
        auto exporter = OORef<DataTablePlotExporter>::create();
        exporter->setOutputFilename(path);
        exporter->setSceneToExport(_ui->datasetContainer().activeScene());
        exporter->setPipelineToExport(_ui->mainWindow()->commandPanel()->modifyPage()->pipelineListModel()->selectedPipeline());
        exporter->selectDefaultExportableData(_ui->datasetContainer().currentSet(), _ui->datasetContainer().activeScene());
        exporter->setDataObjectToExport(DataObjectReference(&DataTable::OOClass(), table->identifier(), table->title()));
        exporter->performExport().waitForFinished();
        ok = !QImage(path).isNull();
    }
    _report << QStringLiteral("  %1 vacancy cluster chart and image export, %2 bars").arg(ok ? "PASS" : "FAIL", -5).arg(table ? table->elementCount() : 0);
    if(!ok) _failures++;
    qInfo().noquote() << _report.back();
}

/******************************************************************************
* Starts a pipeline evaluation at the current animation time.
******************************************************************************/
void GuiEditorsSelfTestService::startEvaluation()
{
    Pipeline* pipeline = _ui->mainWindow()->commandPanel()->modifyPage()->pipelineListModel()->selectedPipeline();
    MainThreadOperation operation(*_ui, MainThreadOperation::Isolated);
    _evaluation = pipeline->evaluatePipeline(PipelineEvaluationRequest(_ui->datasetContainer().currentAnimationTime()));
}

/******************************************************************************
* Advances the test state machine.
******************************************************************************/
void GuiEditorsSelfTestService::tick()
{
    ModifyCommandPage* page = _ui->mainWindow()->commandPanel()->modifyPage();
    PipelineListModel* pipelineModel = page->pipelineListModel();
    _ticksInPhase++;

    // The panels must start closed, leaving the viewports the whole window. The data inspector lives in a
    // drawer that its own open() and collapse() requests show and hide.
    if(!_inspectorChecked) {
        _inspectorChecked = true;
        const QList<OverlayDrawer*> drawers = _ui->mainWindow()->findChildren<OverlayDrawer*>();
        DataInspectorPanel* inspector = _ui->mainWindow()->findChild<DataInspectorPanel*>();
        OverlayDrawer* inspectorDrawer = nullptr;
        for(OverlayDrawer* drawer : drawers) {
            if(inspector && drawer->isAncestorOf(inspector))
                inspectorDrawer = drawer;
        }
        if(drawers.size() < 2 || !inspectorDrawer) {
            qCritical().noquote() << "  FAIL panels: expected the command panel and data inspector drawers, found" << drawers.size() << "drawer(s)";
            _failures++;
        }
        else if(std::any_of(drawers.begin(), drawers.end(), [](OverlayDrawer* drawer) { return drawer->isOpen(); })) {
            qCritical().noquote() << "  FAIL panels closed at startup: at least one drawer is open";
            _failures++;
        }
        else {
            inspector->open();
            bool openedByInspector = inspectorDrawer->isOpen();
            inspector->collapse();
            bool closedByInspector = !inspectorDrawer->isOpen();
            if(!openedByInspector || !closedByInspector) {
                qCritical().noquote() << "  FAIL data inspector drawer: open() opened it:" << openedByInspector << ", collapse() closed it:" << closedByInspector;
                _failures++;
            }
            else {
                qInfo().noquote() << "  PASS panels closed at startup;" << drawers.size() << "drawers; data inspector opens and closes its drawer";
            }

            // Inserting a modifier, overlay or utility switches pages through the command panel actions. These must
            // open the drawer, so that the new editor is seen, and keep the side rail's page buttons in step.
            OverlayDrawer* commandDrawer = nullptr;
            for(OverlayDrawer* drawer : drawers) {
                if(drawer != inspectorDrawer)
                    commandDrawer = drawer;
            }
            auto railChecked = [&](MainWindow::CommandPanelPage page) {
                const QAction* rail = _ui->mainWindow()->findChild<QAction*>(QStringLiteral("KinkRailPage%1").arg((int)page));
                return rail && rail->isChecked();
            };
            _ui->actionManager()->getAction(ACTION_COMMAND_PANEL_MODIFY)->trigger();
            const bool modifyShown = commandDrawer->isOpen() && _ui->mainWindow()->currentCommandPanelPage() == MainWindow::MODIFY_PAGE && railChecked(MainWindow::MODIFY_PAGE);
            _ui->actionManager()->getAction(ACTION_COMMAND_PANEL_RENDER)->trigger();
            const bool renderShown = commandDrawer->isOpen() && _ui->mainWindow()->currentCommandPanelPage() == MainWindow::RENDER_PAGE
                && railChecked(MainWindow::RENDER_PAGE) && !railChecked(MainWindow::MODIFY_PAGE);
            commandDrawer->closeDrawer();
            if(!modifyShown || !renderShown) {
                qCritical().noquote() << "  FAIL command panel actions: pipeline page shown in the open drawer:" << modifyShown << ", rendering page:" << renderShown;
                _failures++;
            }
            else {
                qInfo().noquote() << "  PASS command panel actions open the drawer on their page and check its rail button";
            }
        }
    }

    switch(_phase) {
    case Phase::WaitForImport:
        if(!pipelineModel->selectedPipeline()) {
            if(_ticksInPhase > 400)
                throw Exception(tr("The imported data file did not produce a selected pipeline."));
            return;
        }
        if(!_evaluation)
            startEvaluation();
        if(!_evaluation.isFinished())
            return;
        if(const DataCollection* data = _evaluation.result().data()) {
            if(const Particles* particles = data->getObject<Particles>())
                _expectedParticleCount = (qlonglong)particles->elementCount();
        }
        _evaluation.reset();
        _phase = Phase::WaitForMetrics;
        _ticksInPhase = 0;
        [[fallthrough]];

    case Phase::WaitForMetrics: {
        // The metrics strip on the right of the viewports must be visible without opening anything and show the
        // particle count of the pipeline output and a histogram with data.
        const QWidget* strip = _ui->mainWindow()->findChild<QWidget*>(QStringLiteral("KinkMetricsStrip"));
        const QLabel* summary = _ui->mainWindow()->findChild<QLabel*>(QStringLiteral("KinkMetricsSummary"));
        const QLabel* stats = _ui->mainWindow()->findChild<QLabel*>(QStringLiteral("KinkMetricsHistogramStats"));
        const QString expectedCount = QStringLiteral("<b>%1</b>").arg(QLocale().toString(_expectedParticleCount));
        const bool shown = strip && strip->isVisibleTo(_ui->mainWindow()) && summary && stats;
        const bool countShown = shown && (_expectedParticleCount < 0 || summary->text().contains(expectedCount));
        const bool histogramShown = shown && !stats->text().isEmpty();
        if(!countShown || !histogramShown) {
            if(_ticksInPhase <= 200)
                return;
            _failures++;
            _report << QStringLiteral("  FAIL  metrics strip: shown %1, particle count %2 shown %3, histogram filled %4 (summary: %5)")
                .arg(shown).arg(_expectedParticleCount).arg(countShown).arg(histogramShown).arg(summary ? summary->text() : QString());
            qCritical().noquote() << _report.back();
        }
        else {
            qInfo().noquote() << "  PASS metrics strip shows" << _expectedParticleCount << "particles and the histogram:" << stats->text();
        }
        // The side rail button hides and shows the metrics strip, and the choice is remembered.
        if(strip) {
            QAction* toggle = _ui->mainWindow()->findChild<QAction*>(QStringLiteral("KinkMetricsStripToggle"));
            bool startsShown = toggle && toggle->isChecked();
            bool hidden = false, hiddenStored = false, reshown = false, shownStored = false;
            if(toggle) {
                toggle->trigger();
                hidden = !toggle->isChecked() && !strip->isVisibleTo(_ui->mainWindow());
                hiddenStored = !QSettings().value(QStringLiteral("kink/metrics_strip_visible"), true).toBool();
                toggle->trigger();
                reshown = toggle->isChecked() && strip->isVisibleTo(_ui->mainWindow());
                shownStored = QSettings().value(QStringLiteral("kink/metrics_strip_visible"), false).toBool();
            }
            if(!startsShown || !hidden || !hiddenStored || !reshown || !shownStored) {
                _failures++;
                _report << QStringLiteral("  FAIL  metrics strip toggle: button found and checked %1, hidden %2 (stored %3), shown again %4 (stored %5)")
                    .arg(startsShown).arg(hidden).arg(hiddenStored).arg(reshown).arg(shownStored);
                qCritical().noquote() << _report.back();
            }
            else {
                qInfo().noquote() << "  PASS metrics strip toggle hides and shows the strip and remembers the choice";
            }
        }
        // The bundled typefaces resolve: IBM Plex Sans for the interface, IBM Plex Mono for numeric read-outs.
        if(stats) {
            const QString uiFamily = QFontInfo(summary->font()).family();
            const QString dataFamily = QFontInfo(stats->font()).family();
            if(uiFamily != QStringLiteral("IBM Plex Sans") || dataFamily != QStringLiteral("IBM Plex Mono")) {
                _failures++;
                _report << QStringLiteral("  FAIL  fonts: interface '%1' (expected IBM Plex Sans), data '%2' (expected IBM Plex Mono)").arg(uiFamily, dataFamily);
                qCritical().noquote() << _report.back();
            }
            else {
                qInfo().noquote() << "  PASS fonts: interface" << uiFamily << "and data" << dataFamily;
            }
        }
        checkViewerColors();
        checkModifierQuickBar();
        _phase = Phase::Setup;
        _ticksInPhase = 0;
        [[fallthrough]];
    }

    case Phase::Setup:
        if(_steps.front().className != QStringLiteral("BaderChargeIntegrationModifier") && !findNode(QStringLiteral("CreateBondsModifier"))) {
            // The bond-based modifiers need bonds. Insert Create bonds first; it stays in the pipeline.
            _steps.insert(_steps.begin(), Step{QStringLiteral("CreateBondsModifier")});
        }
        _phase = Phase::Insert;
        _ticksInPhase = 0;
        return;

    case Phase::Insert:
        insertCurrentModifier();
        return;

    case Phase::WaitForEditor: {
        ModificationNode* node = findNode(_steps[_current].className);
        if(!node)
            throw Exception(tr("Modifier %1 disappeared from the pipeline.").arg(_steps[_current].className));
        if(PropertiesEditor* editor = findEditor(node)) {
            qInfo().noquote() << "GUI editors self-test: inserted" << _steps[_current].className << "with editor" << editor->getOOClass().name();
            // The default editor shows no parameter fields: the modifier would run with its defaults only.
            if(dynamic_object_cast<DefaultPropertiesEditor>(editor)) {
                _failures++;
                _report << QStringLiteral("  FAIL  %1 has only the default editor, without parameter fields").arg(_steps[_current].className, -34);
                qCritical().noquote() << _report.back();
            }
            if(auto* dl = dynamic_object_cast<DelaunayVacancyModifier>(node->modifier())) {
                auto* toggle = editor->container()->findChild<QCheckBox*>(QStringLiteral("useMLVacV4"));
                auto* refine = editor->container()->findChild<QCheckBox*>(QStringLiteral("refineWithLocalLattice"));
                auto* verify = editor->container()->findChild<QCheckBox*>(QStringLiteral("verifyWithDelaunay"));
                auto* view = editor->container()->findChild<QWidget*>(QStringLiteral("mlvacView"));
                auto* bonds = editor->container()->findChild<QCheckBox*>(QStringLiteral("showV4Bonds"));
                auto* predictions = editor->container()->findChild<QCheckBox*>(QStringLiteral("showV4Predictions"));
                auto* assignments = editor->container()->findChild<QCheckBox*>(QStringLiteral("showV4Assignments"));
                auto* doubtful = editor->container()->findChild<QCheckBox*>(QStringLiteral("showDoubtfulSites"));
                bool ok = view && !view->isHidden() && bonds && predictions && assignments
                    && doubtful && doubtful->isChecked() && !doubtful->isHidden()
                    && toggle && refine && verify && toggle->isChecked() && refine->isHidden() && !verify->isHidden();
                if(ok) {
                    const bool original = dl->refineWithLocalLattice();
                    ok = dl->useMLVacV4() && refine->isHidden() && !verify->isHidden() && verify->isChecked();
                    verify->click();
                    ok &= !dl->verifyWithDelaunay() && !view->isHidden();
                    bonds->click();
                    predictions->click();
                    assignments->click();
                    ok &= dl->showV4Bonds() && dl->showV4Predictions() && dl->showV4Assignments();
                    toggle->click();
                    ok &= view->isHidden() && doubtful->isHidden() && !dl->useMLVacV4() && verify->isHidden() && !refine->isHidden() && dl->refineWithLocalLattice() == original;
                }
                if(!ok) {
                    _failures++;
                    _report << QStringLiteral("  FAIL  Delaunay and ML-VAC v4 mode controls");
                    qCritical().noquote() << _report.back();
                }
                // A short lattice constant turns the open diamond structure into voids, which fills the cluster chart.
                dl->setLatticeConstant(1.8);
            }
            beginEvaluation();
        }
        else if(_ticksInPhase > 100) {
            _failures++;
            _report << QStringLiteral("  FAIL  %1 has no properties editor in the command panel").arg(_steps[_current].className, -34);
            qCritical().noquote() << _report.back();
            _phase = Phase::Delete;
            _ticksInPhase = 0;
        }
        return;
    }

    case Phase::Evaluate: {
        ModificationNode* node = findNode(_steps[_current].className);
        if(!node)
            throw Exception(tr("Modifier %1 disappeared from the pipeline.").arg(_steps[_current].className));
        if(!_evaluation)
            startEvaluation();
        if(!_evaluation.isFinished())
            return;
        _evaluation.reset();
        // Trajectory modifiers (time series, time averaging) keep working in the background and update their
        // status when done. Wait until the status text has been the same for 10 evaluations in a row.
        const QString status = QStringLiteral("%1|%2").arg((int)node->status().type()).arg(node->status().text());
        if(status != _lastStatus) {
            _lastStatus = status;
            _stableTicks = 0;
        }
        if(++_stableTicks < 10 && _stepClock.elapsed() < 60000)
            return;

        const Step& step = _steps[_current];
        const PipelineStatus& s = node->status();
        const char* typeName = s.type() == PipelineStatus::Error ? "ERROR" : (s.type() == PipelineStatus::Warning ? "warning" : "ok");
        const bool failed = s.type() == PipelineStatus::Error && !step.errorExpected;
        if(failed) _failures++;
        _report << QStringLiteral("  %1 %2 [%3, %4 ms] %5").arg(failed ? "FAIL" : "PASS", -5).arg(step.className, -34)
            .arg(QString::fromLatin1(typeName)).arg(_stepClock.elapsed()).arg(s.text().simplified().left(160));
        qInfo().noquote() << _report.back();

        if(step.className == QStringLiteral("DelaunayVacancyModifier"))
            checkClusterChart(node);

        // The editor's plots must show the data tables the modifier produced.
        if(step.plotsExpected) {
            for(DataTablePlotWidget* plot : _ui->mainWindow()->commandPanel()->findChildren<DataTablePlotWidget*>()) {
                const DataTable* table = plot->table();
                if(!table || !table->y() || table->y()->size() == 0) {
                    _failures++;
                    _report << QStringLiteral("  FAIL  %1 shows an empty plot").arg(step.className, -34);
                    qCritical().noquote() << _report.back();
                    continue;
                }
                QStringList values;
                table->y()->forAnyType([&](auto _) {
                    using T = decltype(_);
                    BufferReadAccess<T*> y(table->y());
                    for(size_t i = 0; i < y.size(); i++)
                        values << QString::number((double)y.get(i, 0));
                });
                qInfo().noquote() << QStringLiteral("        plot '%1': %2").arg(table->objectTitle(), values.join(QStringLiteral(" ")));
            }
        }

        if(step.className == QStringLiteral("CreateBondsModifier")) {
            _current++;
            _phase = Phase::Insert;
        }
        else {
            _phase = Phase::Delete;
        }
        _ticksInPhase = 0;
        return;
    }

    case Phase::Delete: {
        // Select the modifier's list item and delete it like the user does with the delete button.
        ModificationNode* node = findNode(_steps[_current].className);
        if(node) {
            for(int row = 0; row < pipelineModel->rowCount(); row++) {
                PipelineListItem* item = pipelineModel->item(row);
                if(item && item->object() == node) {
                    pipelineModel->deleteItems({item});
                    break;
                }
            }
            if(findNode(_steps[_current].className)) {
                _failures++;
                _report << QStringLiteral("  FAIL  %1 could not be deleted from the pipeline").arg(_steps[_current].className);
            }
        }
        _current++;
        _phase = Phase::Insert;
        _ticksInPhase = 0;
        return;
    }
    }
}

/******************************************************************************
* Checks the factory viewer colors and the migration of stored ones.
******************************************************************************/
void GuiEditorsSelfTestService::checkViewerColors()
{
    auto check = [&](bool ok, const QString& what) {
        if(ok) {
            qInfo().noquote() << "  PASS viewer colors:" << what;
        }
        else {
            _failures++;
            _report << QStringLiteral("  FAIL  viewer colors: ") + what;
            qCritical().noquote() << _report.back();
        }
    };
    auto same = [](const Color& a, const Color& b) {
        return std::abs(a.r() - b.r()) < 2e-3 && std::abs(a.g() - b.g()) < 2e-3 && std::abs(a.b() - b.b()) < 2e-3;
    };
    const Color white(1, 1, 1);
    const Color gradientBottom(0xE3 / 255.0, 0xE8 / 255.0, 0xF0 / 255.0);
    const Color kinkBlue(0x25 / 255.0, 0x63 / 255.0, 0xEB / 255.0);

    // Factory scheme: white-to-#E3E8F0 gradient, Kink blue for the active viewport.
    const ViewportSettings defaults;
    check(same(defaults.viewportColor(ViewportSettings::COLOR_VIEWPORT_BKG), white)
        && same(defaults.viewportColor(ViewportSettings::COLOR_VIEWPORT_BKG_BOTTOM), gradientBottom),
        QStringLiteral("default background is a white to #E3E8F0 gradient"));
    check(same(defaults.viewportColor(ViewportSettings::COLOR_ACTIVE_VIEWPORT_BORDER), kinkBlue),
        QStringLiteral("default active viewport border is Kink blue"));

    // Stored settings written before the gradient existed (no COLOR_VIEWPORT_BKG_BOTTOM key).
    QTemporaryDir tmpDir;
    auto loadFrom = [&](const QString& name, auto&& prepare) {
        QSettings store(tmpDir.filePath(name), QSettings::IniFormat);
        prepare(store);
        store.sync();
        ViewportSettings loaded;
        loaded.load(store);
        return std::make_pair(loaded.viewportColor(ViewportSettings::COLOR_VIEWPORT_BKG),
                              loaded.viewportColor(ViewportSettings::COLOR_VIEWPORT_BKG_BOTTOM));
    };
    ViewportSettings legacy;
    legacy.restoreKinkViewportColors();
    const auto [migratedTop, migratedBottom] = loadFrom(QStringLiteral("legacy.ini"), [&](QSettings& store) {
        legacy.save(store);
        store.remove(QStringLiteral("Colors/COLOR_VIEWPORT_BKG_BOTTOM"));
    });
    check(same(migratedTop, white) && same(migratedBottom, gradientBottom),
        QStringLiteral("stored Kink factory colors migrate to the Kink scheme"));

    // The white scheme of the previous Kink build is Kink's former "Light" preset.
    const auto [oldLightTop, oldLightBottom] = loadFrom(QStringLiteral("oldlight.ini"), [&](QSettings& store) {
        const std::pair<const char*, QColor> oldLight[] = {
            {"COLOR_VIEWPORT_BKG", QColor(255, 255, 255)}, {"COLOR_GRID", QColor(153, 153, 153)},
            {"COLOR_GRID_INTENS", QColor(128, 128, 128)}, {"COLOR_GRID_AXIS", QColor(102, 102, 102)},
            {"COLOR_VIEWPORT_CAPTION", QColor(0, 0, 0)}, {"COLOR_SELECTION", QColor(0, 0, 0)},
            {"COLOR_UNSELECTED", QColor(128, 128, 255)}, {"COLOR_ACTIVE_VIEWPORT_BORDER", QColor(255, 255, 0)},
            {"COLOR_ANIMATION_MODE", QColor(255, 0, 0)}, {"COLOR_CAMERAS", QColor(128, 128, 255)}};
        for(const auto& [key, color] : oldLight)
            store.setValue(QStringLiteral("Colors/") + QLatin1String(key), color);
    });
    check(same(oldLightTop, white) && same(oldLightBottom, gradientBottom),
        QStringLiteral("stored former Light preset migrates to the Kink scheme"));

    ViewportSettings custom;
    custom.restoreKinkViewportColors();
    custom.setViewportColor(ViewportSettings::COLOR_VIEWPORT_BKG, Color(0.2, 0, 0));
    const auto [keptTop, keptBottom] = loadFrom(QStringLiteral("custom.ini"), [&](QSettings& store) {
        custom.save(store);
        store.remove(QStringLiteral("Colors/COLOR_VIEWPORT_BKG_BOTTOM"));
    });
    check(same(keptTop, Color(0.2, 0, 0)) && same(keptBottom, Color(0.2, 0, 0)),
        QStringLiteral("stored custom colors are kept, without gradient"));

    // The Dark scheme chosen in Kink's preferences survives a restart.
    const auto [darkTop, darkBottom] = loadFrom(QStringLiteral("dark.ini"), [&](QSettings& store) { legacy.save(store); });
    check(same(darkTop, Color(0, 0, 0)) && same(darkBottom, Color(0, 0, 0)),
        QStringLiteral("a saved Dark scheme is kept"));
}

/******************************************************************************
* Checks the quick bar of pinned and editing modifiers and the modifier search
* field of the pipeline page. Runs once a pipeline with particles is selected.
******************************************************************************/
void GuiEditorsSelfTestService::checkModifierQuickBar()
{
    const int failuresBefore = _failures;
    auto fail = [&](const QString& message) {
        _failures++;
        _report << QStringLiteral("  FAIL  modifier quick bar: %1").arg(message);
        qCritical().noquote() << _report.back();
    };
    ModifyCommandPage* page = _ui->mainWindow()->commandPanel()->modifyPage();
    if(!page->findChild<QWidget*>(QStringLiteral("KinkModifierQuickBar")))
        return fail(QStringLiteral("not found on the pipeline page"));

    // Without a saved choice, the most used analysis modifiers are pinned as labeled buttons.
    if(!QSettings().contains(QStringLiteral("kink/pinned_modifiers"))) {
        const std::pair<const char*, const char*> pinned[] = {
            {"DislocationAnalysisModifier", "DXA"}, {"PolyhedralTemplateMatchingModifier", "PTM"},
            {"WignerSeitzAnalysisModifier", "WS"}, {"DelaunayVacancyModifier", "Delaunay"}, {"CoordinationAnalysisModifier", "CN"},
            {"CommonNeighborAnalysisModifier", "CNA"}, {"ClusterAnalysisModifier", "Cluster"} };
        for(const auto& [className, label] : pinned) {
            const QToolButton* button = page->findChild<QToolButton*>(QStringLiteral("KinkPinned.") + QLatin1String(className));
            if(!button || button->text() != QLatin1String(label))
                fail(QStringLiteral("no pinned button %1 for %2").arg(QLatin1String(label), QLatin1String(className)));
        }
    }

    // The selection and editing modifiers are icon buttons.
    const char* editing[] = { "ExpressionSelectionModifier", "SelectTypeModifier", "ManualSelectionModifier", "InvertSelectionModifier",
        "ClearSelectionModifier", "DeleteSelectedModifier", "SliceModifier", "ReplicateModifier", "AffineTransformationModifier" };
    for(const char* className : editing) {
        const QToolButton* button = page->findChild<QToolButton*>(QStringLiteral("KinkEdit.") + QLatin1String(className));
        if(!button || button->icon().isNull() || button->toolTip().isEmpty())
            fail(QStringLiteral("no icon button with tooltip for %1").arg(QLatin1String(className)));
    }

    // Clicking a button inserts its modifier into the selected pipeline.
    if(QToolButton* button = page->findChild<QToolButton*>(QStringLiteral("KinkEdit.ClearSelectionModifier"))) {
        button->click();
        ModificationNode* node = findNode(QStringLiteral("ClearSelectionModifier"));
        if(!node)
            fail(QStringLiteral("the Clear selection button did not insert its modifier"));
        PipelineListModel* pipelineModel = page->pipelineListModel();
        for(int row = 0; node && row < pipelineModel->rowCount(); row++) {
            PipelineListItem* item = pipelineModel->item(row);
            if(item && item->object() == node) {
                pipelineModel->deleteItems({item});
                break;
            }
        }
    }

    // The search field finds modifiers by abbreviation, by a word of their name and by Spanish keywords.
    QLineEdit* search = page->findChild<QLineEdit*>(QStringLiteral("KinkModifierSearch"));
    if(!search || !search->completer())
        return fail(QStringLiteral("no search field with completer"));
    auto matches = [&](const QString& query) {
        QCompleter* completer = search->completer();
        completer->setCompletionPrefix(query);
        QStringList names;
        for(int row = 0; row < completer->completionModel()->rowCount(); row++)
            names << completer->completionModel()->index(row, 0).data(Qt::DisplayRole).toString();
        return names;
    };
    const std::pair<const char*, const char*> queries[] = {
        {"ws", "Wigner-Seitz defect analysis"}, {"dxa", "Dislocation analysis (DXA)"}, {"vacan", "Wigner-Seitz defect analysis"},
        {"borrar", "Delete selected"}, {"coordination", "Coordination analysis"},
        {"vacan", "Vacancy analysis (Delaunay)"}, {"cascada", "Vacancy analysis (Delaunay)"},
        {"csaransh", "Defect analysis (CSaransh)"}, {"frenkel", "Defect analysis (CSaransh)"} };
    for(const auto& [query, expected] : queries) {
        const QStringList names = matches(QLatin1String(query));
        if(!names.contains(QLatin1String(expected)))
            fail(QStringLiteral("search '%1' does not list %2 (got: %3)").arg(QLatin1String(query), QLatin1String(expected), names.join(QStringLiteral(", "))));
    }
    if(!matches(QStringLiteral("zzqx")).isEmpty())
        fail(QStringLiteral("search 'zzqx' lists modifiers"));

    // Enter in the search field inserts the first match.
    search->setText(QStringLiteral("clear sel"));
    search->completer()->setCompletionPrefix(search->text());
    QMetaObject::invokeMethod(search, "returnPressed");
    if(ModificationNode* node = findNode(QStringLiteral("ClearSelectionModifier"))) {
        PipelineListModel* pipelineModel = page->pipelineListModel();
        for(int row = 0; row < pipelineModel->rowCount(); row++) {
            PipelineListItem* item = pipelineModel->item(row);
            if(item && item->object() == node) {
                pipelineModel->deleteItems({item});
                break;
            }
        }
    }
    else {
        fail(QStringLiteral("Enter in the search field did not insert Clear selection"));
    }
    if(_failures == failuresBefore)
        qInfo().noquote() << "  PASS modifier quick bar: pinned analyses, editing icons, insertion by click and search with aliases";
}

/******************************************************************************
* Inserts the modifier of the current step and checks its editor.
******************************************************************************/
void GuiEditorsSelfTestService::insertCurrentModifier()
{
    if(_current >= _steps.size()) {
        finish();
        return;
    }
    const Step& step = _steps[_current];
    ModifyCommandPage* page = _ui->mainWindow()->commandPanel()->modifyPage();
    AvailableModifiersModel* modifiersModel = page->availableModifiersModel();

    auto fail = [&](const QString& message) {
        _failures++;
        _report << QStringLiteral("  FAIL  %1 %2").arg(step.className, -34).arg(message);
        qCritical().noquote() << _report.back();
        _current++;
    };

    // Refresh which modifiers apply to the pipeline, as the drop-down list does when it opens.
    modifiersModel->updateActionState();

    // Find the menu entry of the modifier.
    ModifierAction* action = nullptr;
    int index = -1;
    for(int row = 0; row < modifiersModel->rowCount(QModelIndex()); row++) {
        ModifierAction* candidate = modifiersModel->actionFromIndex(row);
        if(candidate && candidate->modifierClass() && candidate->modifierClass()->name() == step.className) {
            action = candidate;
            index = row;
            break;
        }
    }
    if(!action)
        return fail(tr("is not listed in the modifier menu"));
    if(!action->isEnabled())
        return fail(tr("is disabled in the modifier menu (not applicable to the input data)"));

    if(step.plotsExpected) {
        // Move to the last animation frame, where the test data differs from the reference frame.
        _ui->datasetContainer().activeAnimationSettings()->jumpToAnimationEnd();
    }

    _stepClock.start();
    modifiersModel->insertModifierByIndex(index);
    ModificationNode* node = findNode(step.className);
    if(!node)
        return fail(tr("was not inserted into the pipeline by its menu action"));

    if(step.className == QStringLiteral("CreateBondsModifier")) {
        // Nearest neighbors of diamond are 1.545 apart, second neighbors 2.52.
        _ui->performTransaction(tr("Set cutoff"), [&]() {
            CreateBondsModifier* createBonds = static_object_cast<CreateBondsModifier>(node->modifier());
            createBonds->setCutoffMode(CreateBondsModifier::UniformCutoff);
            createBonds->setUniformCutoff(1.8);
        });
    }

    // The new modifier gets selected in the pipeline editor, which opens its editor in the command panel.
    _phase = Phase::WaitForEditor;
    _ticksInPhase = 0;
}

/******************************************************************************
* Returns the properties editor of the given modifier shown in the command panel.
******************************************************************************/
PropertiesEditor* GuiEditorsSelfTestService::findEditor(ModificationNode* node) const
{
    for(PropertiesPanel* panel : _ui->mainWindow()->findChildren<PropertiesPanel*>()) {
        PropertiesEditor* editor = panel->editor();
        if(!editor)
            continue;
        if(editor->editObject() == node->modifier())
            return editor;
        if(editor->editObject() == node) {
            // The modification node gets the default editor, which opens the modifier's editor as a sub-editor.
            if(DefaultPropertiesEditor* defaultEditor = dynamic_object_cast<DefaultPropertiesEditor>(editor)) {
                for(const OORef<PropertiesEditor>& subEditor : defaultEditor->subEditors())
                    if(subEditor->editObject() == node->modifier())
                        return subEditor.get();
            }
        }
    }
    return nullptr;
}

/******************************************************************************
* Starts waiting for the evaluation of the inserted modifier.
******************************************************************************/
void GuiEditorsSelfTestService::beginEvaluation()
{
    _phase = Phase::Evaluate;
    _lastStatus.clear();
    _stableTicks = 0;
    _ticksInPhase = 0;
}

/******************************************************************************
* Prints the summary and leaves the event loop.
******************************************************************************/
void GuiEditorsSelfTestService::finish()
{
    _timer.stop();
    qInfo().noquote() << "GUI editors self-test summary:";
    for(const QString& line : _report)
        qInfo().noquote() << line;
    qInfo().noquote() << (_failures == 0 ? "GUI editors self-test: ALL PASSED" : QStringLiteral("GUI editors self-test: %1 FAILURE(S)").arg(_failures));
    QCoreApplication::exit(_failures == 0 ? 0 : 1);
}

}   // End of namespace
