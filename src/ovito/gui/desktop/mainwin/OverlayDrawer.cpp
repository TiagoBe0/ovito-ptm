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

#include <ovito/gui/desktop/GUI.h>
#include "OverlayDrawer.h"

namespace Ovito {

/// Gap between the drawer and the edges of the viewer area, in pixels.
static constexpr int DrawerMargin = 6;

/// Thickness of the resize grip on the inner edge of the drawer, in pixels.
static constexpr int GripThickness = 6;

/// Smallest width or height the user can shrink a drawer to, in pixels.
static constexpr int MinimumExtent = 160;

/******************************************************************************
* Constructs the drawer as a hidden child of the given viewer area.
******************************************************************************/
OverlayDrawer::OverlayDrawer(Edge edge, const QString& settingsKey, int defaultExtent, QWidget* viewerArea) : QFrame(viewerArea),
    _edge(edge), _settingsKey(settingsKey)
{
    setObjectName(QStringLiteral("KinkDrawer"));
    setFrameShape(QFrame::StyledPanel);

    QSettings settings;
    _extent = std::max(MinimumExtent, settings.value(QStringLiteral("app/drawers/") + _settingsKey, defaultExtent).toInt());

    QBoxLayout* outerLayout = new QBoxLayout(edge == LeftEdge ? QBoxLayout::LeftToRight : QBoxLayout::BottomToTop, this);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);
    _contentLayout = new QVBoxLayout();
    _contentLayout->setContentsMargins(0, 0, 0, 0);
    _contentLayout->setSpacing(0);
    outerLayout->addLayout(_contentLayout, 1);

    // The grip sits on the edge that faces the viewports.
    _grip = new QWidget();
    _grip->setObjectName(QStringLiteral("KinkDrawerGrip"));
    _grip->setAttribute(Qt::WA_StyledBackground);
    _grip->setAttribute(Qt::WA_Hover);
    _grip->setCursor(edge == LeftEdge ? Qt::SizeHorCursor : Qt::SizeVerCursor);
    if(edge == LeftEdge)
        _grip->setFixedWidth(GripThickness);
    else
        _grip->setFixedHeight(GripThickness);
    _grip->installEventFilter(this);
    outerLayout->addWidget(_grip);

    QShortcut* closeShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
    connect(closeShortcut, &QShortcut::activated, this, &OverlayDrawer::closeDrawer);

    viewerArea->installEventFilter(this);
    hide();
}

/******************************************************************************
* Sets the widget shown inside the drawer.
******************************************************************************/
void OverlayDrawer::setContentWidget(QWidget* widget)
{
    _contentLayout->addWidget(widget);
}

/******************************************************************************
* Opens or closes the drawer.
******************************************************************************/
void OverlayDrawer::setOpen(bool open)
{
    if(open == isOpen())
        return;
    if(open) {
        updatePlacement();
        show();
        raise();
    }
    else {
        // Hand the keyboard focus back to the viewports before the focused child disappears.
        if(isAncestorOf(QApplication::focusWidget()))
            parentWidget()->setFocus(Qt::OtherFocusReason);
        hide();
    }
    Q_EMIT openChanged(open);
}

/******************************************************************************
* Places the drawer along its edge of the viewer area.
******************************************************************************/
void OverlayDrawer::updatePlacement()
{
    const QRect area = parentWidget()->rect().adjusted(DrawerMargin, DrawerMargin, -DrawerMargin, -DrawerMargin);
    if(_edge == LeftEdge) {
        int width = std::clamp(_extent, std::min(MinimumExtent, area.width()), std::max(MinimumExtent, area.width() * 4 / 5));
        setGeometry(area.left(), area.top(), width, area.height());
    }
    else {
        int height = std::clamp(_extent, std::min(MinimumExtent, area.height()), std::max(MinimumExtent, area.height() * 4 / 5));
        setGeometry(area.left(), area.bottom() + 1 - height, area.width(), height);
    }
}

/******************************************************************************
* Changes the width (left edge) or height (bottom edge) of the drawer.
******************************************************************************/
void OverlayDrawer::setExtent(int extent)
{
    _extent = std::max(MinimumExtent, extent);
    updatePlacement();
}

/******************************************************************************
* Tracks size changes of the viewer area and drags of the resize grip.
******************************************************************************/
bool OverlayDrawer::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == parentWidget()) {
        if(event->type() == QEvent::Resize && isOpen())
            updatePlacement();
    }
    else if(watched == _grip) {
        switch(event->type()) {
        case QEvent::MouseButtonPress: {
            QMouseEvent* mouseEvent = static_cast<QMouseEvent*>(event);
            if(mouseEvent->button() == Qt::LeftButton) {
                _dragStart = mouseEvent->globalPosition().toPoint();
                _dragStartExtent = (_edge == LeftEdge) ? width() : height();
                return true;
            }
            break;
        }
        case QEvent::MouseMove: {
            QMouseEvent* mouseEvent = static_cast<QMouseEvent*>(event);
            if(mouseEvent->buttons() & Qt::LeftButton) {
                QPoint delta = mouseEvent->globalPosition().toPoint() - _dragStart;
                setExtent(_edge == LeftEdge ? _dragStartExtent + delta.x() : _dragStartExtent - delta.y());
                return true;
            }
            break;
        }
        case QEvent::MouseButtonRelease: {
            // Remember the size at the end of a drag with the left button.
            if(static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
                QSettings settings;
                settings.setValue(QStringLiteral("app/drawers/") + _settingsKey, _extent);
                return true;
            }
            break;
        }
        default:
            break;
        }
    }
    return QFrame::eventFilter(watched, event);
}

}   // End of namespace
