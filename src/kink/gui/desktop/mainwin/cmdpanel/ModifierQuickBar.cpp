////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 Kink contributors
//
//  This file is part of Kink, which is based on OVITO (Open Visualization Tool).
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

#include <kink/gui/desktop/GUI.h>
#include <kink/core/dataset/pipeline/Modifier.h>
#include <kink/gui/base/actions/ActionManager.h>
#include <kink/gui/base/mainwin/AvailableModifiersModel.h>
#include <kink/gui/base/mainwin/PipelineListModel.h>
#include "ModifierQuickBar.h"

namespace Kink {

namespace {

/// Short labels and search keywords of frequently used modifiers. The keywords add abbreviations and
/// Spanish terms that do not appear in the modifier names.
struct ModifierShortcut {
    const char* className;
    const char* label;
    const char* keywords;
};
const ModifierShortcut modifierShortcuts[] = {
    { "DislocationAnalysisModifier", "DXA", "dxa dislocation dislocacion dislocaciones burgers" },
    { "PolyhedralTemplateMatchingModifier", "PTM", "ptm structure estructura" },
    { "WignerSeitzAnalysisModifier", "WS", "ws wigner seitz vacancy vacancies vacancia vacancias interstitial intersticial frenkel" },
    { "DelaunayVacancyModifier", "Delaunay", "delaunay ml-vac mlvac v4 sba site balance vacancy vacancies vacancia vacancias cluster clusters cascada cascade sin referencia reference-free" },
    { "CSaranshDefectModifier", "CSaransh", "csaransh vacancy vacancies vacancia vacancias interstitial intersticial frenkel cascada cascade bcc sin referencia reference-free" },
    { "CoordinationAnalysisModifier", "CN", "cn coordination coordinacion rdf radial" },
    { "CommonNeighborAnalysisModifier", "CNA", "cna a-cna structure estructura" },
    { "ClusterAnalysisModifier", "Cluster", "cluster clusters agrupamiento" },
    { "ExpressionSelectionModifier", "Expr", "expression expresion seleccion select" },
    { "SelectTypeModifier", "Type", "type tipo seleccion select" },
    { "ManualSelectionModifier", "Manual", "manual seleccion select pick" },
    { "InvertSelectionModifier", "Invert", "invert invertir seleccion" },
    { "ClearSelectionModifier", "Clear", "clear limpiar seleccion deselect" },
    { "DeleteSelectedModifier", "Delete", "delete borrar eliminar remove" },
    { "SliceModifier", "Slice", "slice corte cortar plano" },
    { "ReplicateModifier", "Replicate", "replicate replicar pbc supercell" },
    { "AffineTransformationModifier", "Affine", "affine transformar transformacion rotate rotar scale" },
    { "ConstructSurfaceModifier", "Surface", "surface superficie mesh malla poro poros" },
    { "CalculateDisplacementsModifier", "Disp", "displacement desplazamiento desplazamientos msd" },
    { "AtomicStrainModifier", "Strain", "strain deformacion von mises" },
    { "ComputePropertyModifier", "Compute", "compute calcular propiedad" },
    { "CreateBondsModifier", "Bonds", "bonds enlaces" },
};

/// The analysis modifiers pinned until the user chooses others.
const char* defaultPinnedModifiers[] = { "DislocationAnalysisModifier", "PolyhedralTemplateMatchingModifier",
    "WignerSeitzAnalysisModifier", "DelaunayVacancyModifier", "CoordinationAnalysisModifier", "CommonNeighborAnalysisModifier", "ClusterAnalysisModifier" };

/// The selection and editing modifiers shown as icon buttons, with the names of their icons.
const std::pair<const char*, const char*> editingModifiers[] = {
    { "ExpressionSelectionModifier", "select_expression" }, { "SelectTypeModifier", "select_type" },
    { "ManualSelectionModifier", "select_manual" }, { "InvertSelectionModifier", "select_invert" },
    { "ClearSelectionModifier", "select_clear" }, { "DeleteSelectedModifier", "delete_selected" },
    { "SliceModifier", "slice" }, { "ReplicateModifier", "replicate" }, { "AffineTransformationModifier", "affine_transformation" } };

const ModifierShortcut* findShortcut(const QString& className)
{
    for(const ModifierShortcut& shortcut : modifierShortcuts)
        if(className == QLatin1String(shortcut.className))
            return &shortcut;
    return nullptr;
}

const QString pinnedSettingsKey = QStringLiteral("kink/pinned_modifiers");

/// Model roles of the search list.
constexpr int SearchKeyRole = Qt::UserRole;
constexpr int ActionIdRole = Qt::UserRole + 1;

}

/******************************************************************************
* Creates the bar for the given model of available modifiers.
******************************************************************************/
ModifierQuickBar::ModifierQuickBar(ActionManager* actionManager, AvailableModifiersModel* modifiersModel, PipelineListModel* pipelineListModel, QWidget* parent) : QWidget(parent),
    _actionManager(actionManager), _modifiersModel(modifiersModel), _pipelineListModel(pipelineListModel)
{
    setObjectName(QStringLiteral("KinkModifierQuickBar"));
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);

    // Row of pinned analysis modifiers, followed by the button that changes the choice.
    QHBoxLayout* pinnedRow = new QHBoxLayout();
    pinnedRow->setSpacing(3);
    _pinnedLayout = new QHBoxLayout();
    _pinnedLayout->setSpacing(3);
    pinnedRow->addLayout(_pinnedLayout);
    QToolButton* pinButton = new QToolButton();
    pinButton->setObjectName(QStringLiteral("KinkPinMenu"));
    pinButton->setText(QStringLiteral("+"));
    pinButton->setToolTip(tr("Choose the modifiers pinned to this bar"));
    pinButton->setPopupMode(QToolButton::InstantPopup);
    QMenu* pinMenu = new QMenu(pinButton);
    connect(pinMenu, &QMenu::aboutToShow, this, [this, pinMenu]() { fillPinMenu(pinMenu); });
    pinButton->setMenu(pinMenu);
    pinnedRow->addWidget(pinButton);
    pinnedRow->addStretch(1);
    layout->addLayout(pinnedRow);

    // Row of selection and editing modifiers.
    QHBoxLayout* editingRow = new QHBoxLayout();
    editingRow->setSpacing(1);
    for(const auto& [className, iconName] : editingModifiers) {
        ModifierAction* action = findModifierAction(QLatin1String(className));
        if(!action)
            continue;
        QToolButton* button = new QToolButton();
        button->setObjectName(QStringLiteral("KinkEdit.") + QLatin1String(className));
        button->setIcon(QIcon(QStringLiteral(":/gui/mainwin/modifiers/%1.svg").arg(QLatin1String(iconName))));
        button->setIconSize(QSize(20, 20));
        button->setAutoRaise(true);
        button->setToolTip(action->text());
        connect(button, &QToolButton::clicked, this, [this, action, button]() { insertModifier(action, button); });
        editingRow->addWidget(button);
    }
    editingRow->addStretch(1);
    layout->addLayout(editingRow);

    // Search field over all modifiers and templates.
    _search = new QLineEdit();
    _search->setObjectName(QStringLiteral("KinkModifierSearch"));
    _search->setPlaceholderText(tr("Search modifiers (dxa, ws, slice, ...)"));
    _search->setClearButtonEnabled(true);
    _searchModel = new QStandardItemModel(this);
    QCompleter* completer = new QCompleter(_searchModel, _search);
    completer->setCompletionRole(SearchKeyRole);
    completer->setFilterMode(Qt::MatchContains);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setCompletionMode(QCompleter::PopupCompletion);
    completer->setMaxVisibleItems(14);
    _search->setCompleter(completer);
    connect(completer, qOverload<const QModelIndex&>(&QCompleter::activated), this, &ModifierQuickBar::insertSearchResult);
    connect(_search, &QLineEdit::returnPressed, this, [this, completer]() {
        // Enter without picking an entry inserts the first match.
        if(!_search->text().isEmpty() && completer->completionCount() > 0) {
            completer->setCurrentRow(0);
            insertSearchResult(completer->currentIndex());
        }
    });
    layout->addWidget(_search);

    rebuildPinnedButtons();
    rebuildSearchModel();
    // Modifier templates and modifiers of plugins loaded later change the list.
    connect(_modifiersModel, &QAbstractItemModel::modelReset, this, &ModifierQuickBar::rebuildSearchModel);
}

/******************************************************************************
* Returns the class names of the pinned modifiers.
******************************************************************************/
QStringList ModifierQuickBar::pinnedClassNames()
{
    QSettings settings;
    if(settings.contains(pinnedSettingsKey))
        return settings.value(pinnedSettingsKey).toStringList();
    QStringList classNames;
    for(const char* className : defaultPinnedModifiers)
        classNames << QLatin1String(className);
    return classNames;
}

/******************************************************************************
* Stores the class names of the pinned modifiers.
******************************************************************************/
void ModifierQuickBar::setPinnedClassNames(const QStringList& classNames)
{
    QSettings().setValue(pinnedSettingsKey, classNames);
}

/******************************************************************************
* Returns the action that inserts the built-in modifier class with the given name.
******************************************************************************/
ModifierAction* ModifierQuickBar::findModifierAction(const QString& className) const
{
    for(ModifierAction* action : _actionManager->findChildren<ModifierAction*>(Qt::FindDirectChildrenOnly)) {
        if(action->modifierClass() && action->modifierClass()->name() == className)
            return action;
    }
    return nullptr;
}

/******************************************************************************
* Inserts the modifier of the given action if it applies to the current pipeline.
******************************************************************************/
void ModifierQuickBar::insertModifier(ModifierAction* action, QWidget* origin)
{
    auto showMessage = [&](const QString& message) { QToolTip::showText(origin->mapToGlobal(QPoint(0, origin->height())), message, origin); };
    if(!_pipelineListModel->selectedPipeline())
        return showMessage(tr("Import data or select a pipeline first."));
    // With an item selected in the pipeline editor, the modifier goes right above it and must apply to the data there.
    // The enabled state of the actions is only refreshed on demand. Without a selected item, the modifier goes to
    // the end of the pipeline, where the model has no input to check; the modifier reports itself if it does not apply.
    if(_pipelineListModel->selectedItem()) {
        _modifiersModel->updateActionState();
        if(!action->isEnabled())
            return showMessage(tr("%1 does not apply to the data at the selected pipeline item.").arg(action->text()));
    }
    else {
        // A disabled action does not trigger; its state may be left over from an earlier selection.
        // The model recomputes it at its next update.
        action->setEnabled(true);
    }
    action->trigger();
}

/******************************************************************************
* Recreates the buttons of the pinned modifiers.
******************************************************************************/
void ModifierQuickBar::rebuildPinnedButtons()
{
    while(QLayoutItem* item = _pinnedLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    for(const QString& className : pinnedClassNames()) {
        ModifierAction* action = findModifierAction(className);
        if(!action)
            continue;
        const ModifierShortcut* shortcut = findShortcut(className);
        QToolButton* button = new QToolButton();
        button->setObjectName(QStringLiteral("KinkPinned.") + className);
        button->setProperty("kinkChip", true);
        button->setText(shortcut ? QString::fromLatin1(shortcut->label) : action->text());
        button->setToolTip(tr("%1\nRight-click to unpin.").arg(action->text()));
        button->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(button, &QToolButton::clicked, this, [this, action, button]() { insertModifier(action, button); });
        connect(button, &QToolButton::customContextMenuRequested, this, [this, className, button](const QPoint& pos) {
            QMenu menu;
            QAction* unpin = menu.addAction(tr("Unpin from the bar"));
            if(menu.exec(button->mapToGlobal(pos)) == unpin) {
                QStringList classNames = pinnedClassNames();
                classNames.removeAll(className);
                setPinnedClassNames(classNames);
                // Deleting the button inside its own signal handler is not allowed.
                QMetaObject::invokeMethod(this, &ModifierQuickBar::rebuildPinnedButtons, Qt::QueuedConnection);
            }
        });
        _pinnedLayout->addWidget(button);
    }
}

/******************************************************************************
* Fills the menu that pins and unpins modifiers.
******************************************************************************/
void ModifierQuickBar::fillPinMenu(QMenu* menu)
{
    menu->clear();
    const QStringList pinned = pinnedClassNames();
    std::map<QString, std::vector<ModifierAction*>> byCategory;
    for(ModifierAction* action : _actionManager->findChildren<ModifierAction*>(Qt::FindDirectChildrenOnly)) {
        if(action->modifierClass())
            byCategory[action->category()].push_back(action);
    }
    for(auto& [category, actions] : byCategory) {
        std::sort(actions.begin(), actions.end(), [](ModifierAction* a, ModifierAction* b) { return QString::localeAwareCompare(a->text(), b->text()) < 0; });
        QMenu* submenu = menu->addMenu(category);
        for(ModifierAction* action : actions) {
            const QString className = action->modifierClass()->name();
            QAction* item = submenu->addAction(action->text());
            item->setCheckable(true);
            item->setChecked(pinned.contains(className));
            connect(item, &QAction::toggled, this, [this, className](bool on) {
                QStringList classNames = pinnedClassNames();
                classNames.removeAll(className);
                if(on)
                    classNames << className;
                setPinnedClassNames(classNames);
                rebuildPinnedButtons();
            });
        }
    }
    menu->addSeparator();
    QAction* reset = menu->addAction(tr("Restore default buttons"));
    connect(reset, &QAction::triggered, this, [this]() {
        QSettings().remove(pinnedSettingsKey);
        rebuildPinnedButtons();
    });
}

/******************************************************************************
* Rebuilds the list searched by the search field.
******************************************************************************/
void ModifierQuickBar::rebuildSearchModel()
{
    _searchModel->clear();
    std::vector<ModifierAction*> actions;
    for(ModifierAction* action : _actionManager->findChildren<ModifierAction*>(Qt::FindDirectChildrenOnly))
        actions.push_back(action);
    std::sort(actions.begin(), actions.end(), [](ModifierAction* a, ModifierAction* b) { return QString::localeAwareCompare(a->text(), b->text()) < 0; });
    for(ModifierAction* action : actions) {
        QStandardItem* item = new QStandardItem(action->icon(), action->text());
        QString key = action->text() + QLatin1Char(' ') + action->category();
        if(action->modifierClass()) {
            key += QLatin1Char(' ') + action->modifierClass()->name();
            if(const ModifierShortcut* shortcut = findShortcut(action->modifierClass()->name()))
                key += QLatin1Char(' ') + QLatin1String(shortcut->keywords);
        }
        else {
            key += QLatin1Char(' ') + tr("template");
        }
        item->setData(key, SearchKeyRole);
        item->setData(action->objectName(), ActionIdRole);
        item->setToolTip(action->statusTip());
        _searchModel->appendRow(item);
    }
}

/******************************************************************************
* Inserts the modifier of a search result.
******************************************************************************/
void ModifierQuickBar::insertSearchResult(const QModelIndex& index)
{
    if(ModifierAction* action = qobject_cast<ModifierAction*>(_actionManager->findAction(index.data(ActionIdRole).toString())))
        insertModifier(action, _search);
    // The completer writes the search key of the entry into the field after this signal.
    QMetaObject::invokeMethod(_search, &QLineEdit::clear, Qt::QueuedConnection);
}

}   // End of namespace
