// MIT License
//
// Copyright (c) 2018-2026 Jakub Melka and Contributors
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pdfdocumenttabbar.h"
#include "pdfwidgetutils.h"

#include <QApplication>
#include <QMouseEvent>

#include "pdfdbgheap.h"

namespace pdfviewer
{

PDFDocumentTabBar::PDFDocumentTabBar(QWidget* parent) :
    BaseClass(parent)
{
    setObjectName("documentTabBar");
    setMovable(true);
    setTabsClosable(true);
    setDocumentMode(true);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideMiddle);
    setFocusPolicy(Qt::NoFocus);
    setSelectionBehaviorOnRemove(QTabBar::SelectPreviousTab);

    if (pdf::PDFWidgetUtils::isDarkTheme())
    {
        setStyleSheet(QStringLiteral(
            "QTabBar { background: #2d2d30; }"
            "QTabBar::tab { background: #3c3c3c; color: #d4d4d4; padding: 6px 12px; margin-right: 1px;"
            "               border: 1px solid #2a2a2a; border-bottom: none; min-width: 120px; max-width: 280px; }"
            "QTabBar::tab:selected { background: #555555; color: #ffffff; }"
            "QTabBar::tab:hover:!selected { background: #474747; }"));
    }
}

bool PDFDocumentTabBar::isDetachPosition(QPoint position) const
{
    const int distance = qMax(height(), QApplication::startDragDistance() * 4);
    return !rect().adjusted(-distance, -distance, distance, distance).contains(position);
}

void PDFDocumentTabBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton)
    {
        const int index = tabAt(event->position().toPoint());
        if (index != -1)
        {
            Q_EMIT tabCloseRequested(index);
            event->accept();
            return;
        }
    }

    m_isDragging = event->button() == Qt::LeftButton && tabAt(event->position().toPoint()) != -1;
    BaseClass::mousePressEvent(event);
}

void PDFDocumentTabBar::mouseMoveEvent(QMouseEvent* event)
{
    if (m_isDragging && event->buttons().testFlag(Qt::LeftButton) && count() > 1 && isDetachPosition(event->position().toPoint()))
    {
        // The dragged tab is always the current tab (the tab is activated by the mouse press),
        // its index can be changed when it was moved inside the tab bar before.
        const int index = currentIndex();
        m_isDragging = false;

        // Finish the movement of the tab in the tab bar before the tab is removed
        QMouseEvent releaseEvent(QEvent::MouseButtonRelease, event->position(), event->globalPosition(), Qt::LeftButton, Qt::NoButton, event->modifiers());
        BaseClass::mouseReleaseEvent(&releaseEvent);

        if (index != -1)
        {
            Q_EMIT tabDetachRequested(index, event->globalPosition().toPoint());
        }
        return;
    }

    BaseClass::mouseMoveEvent(event);
}

void PDFDocumentTabBar::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        m_isDragging = false;
    }

    BaseClass::mouseReleaseEvent(event);
}

}   // namespace pdfviewer
