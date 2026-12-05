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

/**
 * \brief A panel that slides out over the viewports from one edge of the viewer area.
 *
 * The drawer is a child of the viewer area but not part of its layout, so opening it
 * does not shrink the viewports. It keeps itself attached to its edge when the viewer
 * area is resized. The user resizes it with a grip on its inner edge; the size is
 * remembered in the settings store. Pressing Esc inside the drawer closes it.
 */
class OVITO_GUI_EXPORT OverlayDrawer : public QFrame
{
    Q_OBJECT

public:

    enum Edge { LeftEdge, BottomEdge };

    /// Constructs the drawer as a hidden child of the given viewer area.
    OverlayDrawer(Edge edge, const QString& settingsKey, int defaultExtent, QWidget* viewerArea);

    /// Sets the widget shown inside the drawer.
    void setContentWidget(QWidget* widget);

    /// Returns whether the drawer is currently open.
    bool isOpen() const { return !isHidden(); }

public Q_SLOTS:

    /// Opens the drawer.
    void openDrawer() { setOpen(true); }

    /// Closes the drawer.
    void closeDrawer() { setOpen(false); }

    /// Opens or closes the drawer.
    void setOpen(bool open);

Q_SIGNALS:

    /// Is emitted when the drawer has been opened or closed.
    void openChanged(bool open);

protected:

    /// Tracks size changes of the viewer area.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:

    /// Places the drawer along its edge of the viewer area.
    void updatePlacement();

    /// Changes the width (left edge) or height (bottom edge) of the drawer.
    void setExtent(int extent);

    Edge _edge;
    QString _settingsKey;
    int _extent;
    QWidget* _grip;
    QVBoxLayout* _contentLayout;
    QPoint _dragStart;
    int _dragStartExtent = 0;
};

}   // End of namespace
