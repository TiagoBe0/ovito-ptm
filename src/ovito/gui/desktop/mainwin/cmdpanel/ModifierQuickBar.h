////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 Kink contributors
//
//  This file is part of Kink, which is based on OVITO (Open Visualization Tool).
//
//  Kink is free software; you can redistribute it and/or modify it either under the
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

#pragma once


#include <ovito/gui/desktop/GUI.h>

namespace Ovito {

class ModifierAction;               // defined in AvailableModifiersModel.h
class AvailableModifiersModel;      // defined in AvailableModifiersModel.h
class PipelineListModel;            // defined in PipelineListModel.h

/**
 * \brief Quick access to modifiers at the top of the pipeline page.
 *
 * Three rows: labeled buttons for the analysis modifiers the user pins (DXA, PTM, WS, ... by default;
 * the choice is kept in the settings store), icon buttons for the selection and editing modifiers,
 * and a search field that finds any modifier or template by a word of its name, its abbreviation or
 * a keyword. All buttons insert the modifier through its action in the ActionManager, like the
 * drop-down list of all modifiers.
 */
class OVITO_GUI_EXPORT ModifierQuickBar : public QWidget
{
    Q_OBJECT

public:

    /// Creates the bar for the given model of available modifiers.
    ModifierQuickBar(ActionManager* actionManager, AvailableModifiersModel* modifiersModel, PipelineListModel* pipelineListModel, QWidget* parent = nullptr);

    /// Returns the class names of the pinned modifiers.
    static QStringList pinnedClassNames();

    /// Stores the class names of the pinned modifiers.
    static void setPinnedClassNames(const QStringList& classNames);

private:

    /// Returns the action that inserts the built-in modifier class with the given name.
    ModifierAction* findModifierAction(const QString& className) const;

    /// Inserts the modifier of the given action if it applies to the current pipeline.
    void insertModifier(ModifierAction* action, QWidget* origin);

    /// Recreates the buttons of the pinned modifiers.
    void rebuildPinnedButtons();

    /// Fills the menu that pins and unpins modifiers.
    void fillPinMenu(QMenu* menu);

    /// Rebuilds the list searched by the search field.
    void rebuildSearchModel();

    /// Inserts the modifier of a search result.
    void insertSearchResult(const QModelIndex& index);

    ActionManager* _actionManager;
    AvailableModifiersModel* _modifiersModel;
    PipelineListModel* _pipelineListModel;
    QHBoxLayout* _pinnedLayout;
    QLineEdit* _search;
    QStandardItemModel* _searchModel;
};

}   // End of namespace
