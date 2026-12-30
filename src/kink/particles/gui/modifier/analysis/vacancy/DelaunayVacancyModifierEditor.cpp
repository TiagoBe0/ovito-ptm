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


#include <kink/particles/gui/ParticlesGui.h>
#include <kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.h>
#include <kink/gui/desktop/properties/BooleanParameterUI.h>
#include <kink/gui/desktop/properties/IntegerParameterUI.h>
#include <kink/gui/desktop/properties/IntegerRadioButtonParameterUI.h>
#include <kink/gui/desktop/properties/FloatParameterUI.h>
#include <kink/gui/desktop/properties/ObjectStatusDisplay.h>
#include <kink/gui/desktop/properties/OpenDataInspectorButton.h>
#include <kink/gui/desktop/dialogs/HistoryFileDialog.h>
#include <kink/gui/desktop/dialogs/FileExporterSettingsDialog.h>
#include <kink/gui/desktop/utilities/concurrent/ProgressDialog.h>
#include <kink/stdobj/gui/io/DataTablePlotExporter.h>
#include <kink/stdobj/io/DataTableExporter.h>
#include <kink/core/dataset/DataSetContainer.h>
#include <kink/core/dataset/pipeline/ModificationNode.h>
#include "DelaunayVacancyModifierEditor.h"

namespace Kink {

IMPLEMENT_CREATABLE_KINK_CLASS(DelaunayVacancyModifierEditor);
SET_KINK_OBJECT_EDITOR(DelaunayVacancyModifier, DelaunayVacancyModifierEditor);

/******************************************************************************
* Sets up the UI widgets of the editor.
******************************************************************************/
void DelaunayVacancyModifierEditor::createUI(const RolloutInsertionParameters& rolloutParams)
{
    QWidget* rollout = createRollout(tr("Vacancy analysis (Delaunay)"), rolloutParams);

    QVBoxLayout* layout = new QVBoxLayout(rollout);
    layout->setContentsMargins(4,4,4,4);
    layout->setSpacing(4);

    // --- Lattice. ---
    QGroupBox* latticeGroupBox = new QGroupBox(tr("Crystal lattice"));
    layout->addWidget(latticeGroupBox);
    QGridLayout* sublayout = new QGridLayout(latticeGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);
    sublayout->setColumnStretch(1, 1);

    IntegerRadioButtonParameterUI* latticeUI = createParamUI<IntegerRadioButtonParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::lattice));
    sublayout->addWidget(latticeUI->addRadioButton(DelaunayVacancyModifier::BCC, tr("BCC")), 0, 0);
    sublayout->addWidget(latticeUI->addRadioButton(DelaunayVacancyModifier::FCC, tr("FCC")), 0, 1);

    FloatParameterUI* a0UI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::latticeConstant));
    a0UI->label()->setText(tr("Lattice constant (0 = auto):"));
    a0UI->label()->setToolTip(tr("0 estimates a0 for each frame by fitting the selected crystal template to local atomic environments. With too few matches, it uses first-neighbor distances and reports a warning. Enter a positive value to use a fixed lattice constant."));
    sublayout->addWidget(a0UI->label(), 1, 0);
    sublayout->addLayout(a0UI->createFieldLayout(), 1, 1);

    // --- Detection. ---
    QGroupBox* detectionGroupBox = new QGroupBox(tr("Detection"));
    layout->addWidget(detectionGroupBox);
    sublayout = new QGridLayout(detectionGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);

    auto* v4UI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::useMLVacV4));
    v4UI->checkBox()->setObjectName(QStringLiteral("useMLVacV4"));
    v4UI->checkBox()->setToolTip(tr("Number the periodic BCC or FCC crystal using atomic bonds. A crystal that flowed is numbered in a patch around each hole, and the count is an estimate. The choice is automatic. Requires an axis-aligned periodic box with lengths in angstroms."));
    sublayout->addWidget(v4UI->checkBox(), 0, 0);

    auto* verifyUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::verifyWithDelaunay));
    verifyUI->checkBox()->setObjectName(QStringLiteral("verifyWithDelaunay"));
    verifyUI->checkBox()->setToolTip(tr("Compare with the ML-VAC Delaunay detector. Every site must match one-to-one within 1.2 Å. The output and its status always come from SBA. Disable to skip this extra calculation."));
    sublayout->addWidget(verifyUI->checkBox(), 1, 0);

    BooleanParameterUI* refineUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::refineWithLocalLattice));
    refineUI->checkBox()->setToolTip(tr("Fits a lattice around each group of voids and reports every empty lattice site, so divacancies and vacancy clusters are counted site by site."));
    refineUI->checkBox()->setObjectName(QStringLiteral("refineWithLocalLattice"));
    sublayout->addWidget(refineUI->checkBox(), 1, 0);
    auto switchMode = [refineUI, verifyUI](bool v4) {
        refineUI->checkBox()->setVisible(!v4);
        verifyUI->checkBox()->setVisible(v4);
    };
    connect(v4UI->checkBox(), &QCheckBox::toggled, this, switchMode);
    switchMode(v4UI->checkBox()->isChecked());

    BooleanParameterUI* outputUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::outputVacancySites));
    outputUI->checkBox()->setToolTip(tr("Replaces the atoms with vacancy sites. Classic Delaunay without a local fit outputs void centers instead. Turn this off to keep the atoms and add their coordination and nearby void and vacancy properties. The neighborhood radius is 2.1 times the lattice constant."));
    sublayout->addWidget(outputUI->checkBox(), 2, 0);

    auto* doubtfulUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showDoubtfulSites));
    doubtfulUI->checkBox()->setObjectName(QStringLiteral("showDoubtfulSites"));
    doubtfulUI->checkBox()->setToolTip(tr("In a crystal that flowed, marks in yellow the sites that may be vacancies or free volume. They are not counted."));
    sublayout->addWidget(doubtfulUI->checkBox(), 3, 0);
    connect(v4UI->checkBox(), &QCheckBox::toggled, doubtfulUI->checkBox(), &QWidget::setVisible);
    doubtfulUI->checkBox()->setVisible(v4UI->checkBox()->isChecked());

    // --- SBA diagnostics. ---
    auto* view = new QGroupBox(tr("SBA neighborhood"));
    view->setObjectName(QStringLiteral("mlvacView"));
    layout->addWidget(view);
    connect(v4UI->checkBox(), &QCheckBox::toggled, view, &QWidget::setVisible);
    view->setVisible(v4UI->checkBox()->isChecked());
    sublayout = new QGridLayout(view);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);
    sublayout->setColumnStretch(2, 1);

    auto addLayer = [&](int row, BooleanParameterUI* ui, const QString& name, const QString& color, const QString& tip) {
        QCheckBox* box = ui->checkBox();
        box->setObjectName(name);
        box->setToolTip(tip);
        sublayout->addWidget(new QLabel(QStringLiteral("<font color='%1'>●</font>").arg(color)), row, 0);
        sublayout->addWidget(box, row, 1, 1, 2);
        return box;
    };
    auto* bonds = addLayer(0, createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showV4Bonds)),
        QStringLiteral("showV4Bonds"), QStringLiteral("#05c7e6"),
        tr("Blue lines join atoms that recognize each other as neighbors. Cyan highlights the tree used to number lattice sites."));
    auto* predictions = addLayer(1, createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showV4Predictions)),
        QStringLiteral("showV4Predictions"), QStringLiteral("#ff960d"),
        tr("Each orange line points to an expected neighbor before grouping and filtering. Several lines may predict the same vacancy."));
    auto* assignments = addLayer(2, createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showV4Assignments)),
        QStringLiteral("showV4Assignments"), QStringLiteral("#ab5cff"),
        tr("Violet marks the fitted sites assigned to nearby atoms during local matching. Displacements are drawn at actual scale."));

    auto* focus = createParamUI<IntegerParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::v4Focus));
    focus->label()->setToolTip(tr("Show atoms within 1.5 lattice constants of this vacancy in the strain-corrected crystal. "
        "Numbering starts at 1 in each frame and stops at the last vacancy. Without vacancies, the view uses the first extra atom or the cell center."));
    sublayout->addWidget(focus->label(), 3, 0, 1, 2);
    sublayout->addLayout(focus->createFieldLayout(), 3, 2);

    auto* key = new QLabel();
    key->setWordWrap(true);
    key->setTextFormat(Qt::RichText);
    sublayout->addWidget(key, 4, 0, 1, 3);
    auto updateKey = [=]() {
        const bool active = bonds->isChecked() || predictions->isChecked() || assignments->isChecked();
        focus->setEnabled(active);
        key->setVisible(active);
        QStringList lines;
        lines << tr("<font color='#388fdb'>●</font> Atom &nbsp; <font color='#0ace7a'>●</font> Focused vacancy")
              << tr("<font color='#fa296b'>●</font> Atom without a site");
        if(bonds->isChecked())
            lines << tr("Cyan links trace how SBA numbers the crystal.");
        if(predictions->isChecked())
            lines << tr("Orange lines can converge on one vacancy.");
        if(assignments->isChecked())
            lines << tr("Violet sites can overlap atoms in a perfect fit.");
        if(!outputUI->checkBox()->isChecked())
            lines << tr("Replace atoms with detected sites for a clearer view.");
        key->setText(lines.join(QStringLiteral("<br>")));
    };
    for(auto* box : {bonds, predictions, assignments, outputUI->checkBox()})
        connect(box, &QCheckBox::toggled, view, updateKey);
    updateKey();

    // --- Geometry visualization. ---
    QGroupBox* visualizationGroupBox = new QGroupBox(tr("Visualization"));
    layout->addWidget(visualizationGroupBox);
    sublayout = new QGridLayout(visualizationGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);
    sublayout->setColumnStretch(1, 1);

    BooleanParameterUI* meshUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showDelaunayMesh));
    meshUI->checkBox()->setToolTip(tr("Displays the unique triangular facets of the primary Delaunay tetrahedra. Hover over a face to see its facet ID. This can use substantial memory for large systems."));
    sublayout->addWidget(meshUI->checkBox(), 0, 0, 1, 2);

    BooleanParameterUI* centersUI = createParamUI<BooleanParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::showVoidCenters));
    centersUI->checkBox()->setToolTip(tr("Displays the void centers left after the detector's radius threshold and merging. With replacement enabled and the local fit disabled, it styles those same centers."));
    sublayout->addWidget(centersUI->checkBox(), 1, 0, 1, 2);

    FloatParameterUI* markerRadiusUI = createParamUI<FloatParameterUI>(PROPERTY_FIELD(DelaunayVacancyModifier::voidCenterMarkerRadius));
    sublayout->addWidget(markerRadiusUI->label(), 2, 0);
    sublayout->addLayout(markerRadiusUI->createFieldLayout(), 2, 1);
    connect(centersUI->checkBox(), &QCheckBox::toggled, markerRadiusUI, &ParameterUI::setEnabled);
    markerRadiusUI->setEnabled(centersUI->checkBox()->isChecked());

    // Status label.
    layout->addSpacing(6);
    layout->addWidget(createParamUI<ObjectStatusDisplay>()->statusWidget());

    // --- Cluster sizes. ---
    QGroupBox* clusterGroupBox = new QGroupBox(tr("Cluster sizes"));
    layout->addWidget(clusterGroupBox);
    sublayout = new QGridLayout(clusterGroupBox);
    sublayout->setContentsMargins(4,4,4,4);
    sublayout->setSpacing(4);

    _clusterChart = new DataTablePlotWidget();
    _clusterChart->setObjectName(QStringLiteral("clusterChart"));
    _clusterChart->setMinimumHeight(180);
    _clusterChart->setMaximumHeight(180);
    sublayout->addWidget(_clusterChart, 0, 0);

    _exportChartButton = new QPushButton(tr("Export chart..."));
    _exportChartButton->setObjectName(QStringLiteral("exportClusterChart"));
    _exportChartButton->setToolTip(tr("Saves the bar chart as a PNG or PDF image, or its values as a text table."));
    connect(_exportChartButton, &QPushButton::clicked, this, &DelaunayVacancyModifierEditor::exportClusterChart);
    sublayout->addWidget(_exportChartButton, 1, 0);
    sublayout->addWidget(new OpenDataInspectorButton(this, tr("Show in data inspector"), QStringLiteral("delaunay-vacancy-clusters")), 2, 0);

    connect(this, &PropertiesEditor::pipelineOutputChanged, this, &DelaunayVacancyModifierEditor::updateClusterChart);
}

/******************************************************************************
* Updates the bar chart of the cluster sizes computed by the modifier.
******************************************************************************/
void DelaunayVacancyModifierEditor::updateClusterChart()
{
    handleExceptions([&]() {
        const PipelineFlowState& state = getPipelineOutput();
        _clusterChart->setTable(state ? state.getObjectBy<DataTable>(modificationNode(), QStringLiteral("delaunay-vacancy-clusters")) : nullptr);
        _exportChartButton->setEnabled(_clusterChart->table() && _clusterChart->table()->elementCount() != 0);
    });
}

/******************************************************************************
* Lets the user save the bar chart as an image or a text table.
******************************************************************************/
void DelaunayVacancyModifierEditor::exportClusterChart()
{
    handleExceptions([&]() {
        const DataTable* table = _clusterChart->table();
        if(!table || !selectedPipeline())
            return;
        const DataObjectReference tableRef(&DataTable::OOClass(), table->identifier(), table->title());

        HistoryFileDialog dialog(QStringLiteral("export"), parentWindow(), tr("Export cluster sizes"));
        const QStringList filters{tr("PNG image (*.png)"), tr("PDF document (*.pdf)"), tr("Text table (*.txt)")};
        const QStringList suffixes{QStringLiteral("png"), QStringLiteral("pdf"), QStringLiteral("txt")};
        dialog.setOption(QFileDialog::DontUseNativeDialog);
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setFileMode(QFileDialog::AnyFile);
        dialog.setNameFilters(filters);
        dialog.setDefaultSuffix(suffixes.front());
        connect(&dialog, &QFileDialog::filterSelected, &dialog, [&](const QString& filter) {
            dialog.setDefaultSuffix(suffixes.value(filters.indexOf(filter)));
        });
        dialog.selectFile(QStringLiteral("vacancy_clusters"));
        if(!dialog.exec() || dialog.selectedFiles().empty())
            return;
        const QString path = dialog.selectedFiles().front();
        const QString suffix = QFileInfo(path).suffix().toLower();
        if(!suffixes.contains(suffix))
            throw Exception(tr("Unsupported chart format '%1'. Use png, pdf or txt.").arg(suffix));

        OORef<FileExporter> exporter;
        if(suffix == QStringLiteral("txt"))
            exporter = OORef<DataTableExporter>::create();
        else
            exporter = OORef<DataTablePlotExporter>::create();
        exporter->setOutputFilename(path);
        exporter->setSceneToExport(selectedSceneNode()->scene());
        exporter->setPipelineToExport(selectedPipeline());
        exporter->selectDefaultExportableData(datasetContainer().currentSet(), selectedSceneNode()->scene());
        exporter->setDataObjectToExport(tableRef);

        FileExporterSettingsDialog settingsDialog(ui(), *exporter->sceneToExport(), exporter, parentWindow());
        if(settingsDialog.exec() != QDialog::Accepted)
            return;
        ProgressDialog::showForFuture(exporter->performExport(), ui(), tr("File export"));
    });
}

}   // End of namespace
