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

#ifndef PDFBOTTOMTOOLBAR_H
#define PDFBOTTOMTOOLBAR_H

#include "pdfviewerglobal.h"
#include "pdfcatalog.h"

#include <QToolBar>

#include <vector>

class QAction;
class QLabel;
class QSpinBox;
class QMainWindow;

namespace pdf
{
class PDFWidget;
}

namespace pdfviewer
{
class PDFActionManager;

/// Tool bar at the bottom of the main window (similar to the status bar of the
/// CAD/takeoff applications). It contains the page arrangement (single page or
/// two pages side by side), the display mode (one full page or scrolling pages),
/// the page navigation and the size of the current page.
///
/// The arrangement and the display mode together select the page layout:
/// single page + one full page = SinglePage, single page + scrolling = OneColumn,
/// side by side + one full page = TwoPages, side by side + scrolling = TwoColumns.
class PDFBottomToolBar : public QToolBar
{
    Q_OBJECT

private:
    using BaseClass = QToolBar;

public:
    explicit PDFBottomToolBar(QMainWindow* mainWindow, PDFActionManager* actionManager, pdf::PDFWidget* widget);

    /// Updates the displayed state from the widget (page layout, current page,
    /// page count and size of the current page)
    void updateUI();

    /// Inserts the actions of the mouse tools (pan, select, select text, zoom)
    /// before the page navigation
    /// \param actions Actions
    void setInteractionModeActions(const std::vector<QAction*>& actions);

    /// Returns the page layout for the given arrangement and display mode
    /// \param sideBySide Two pages side by side (otherwise a single page)
    /// \param scrolling Continuous scrolling (otherwise one full page at a time)
    /// \param firstPageOnRightSide The first page is displayed on the right side
    static pdf::PageLayout getPageLayout(bool sideBySide, bool scrolling, bool firstPageOnRightSide);

    /// Returns the text describing the page size, for example "420 x 297 mm (A3)"
    /// \param widthMM Width of the page in millimeters
    /// \param heightMM Height of the page in millimeters
    static QString getPageSizeText(pdf::PDFReal widthMM, pdf::PDFReal heightMM);

private:
    void onLayoutActionTriggered();
    void onOneFullPageTriggered();
    void onPageNumberEditingFinished();

    PDFActionManager* m_actionManager;
    pdf::PDFWidget* m_widget;

    QAction* m_singlePageAction;
    QAction* m_sideBySideAction;
    QAction* m_oneFullPageAction;
    QAction* m_scrollingPagesAction;
    QSpinBox* m_pageNumberSpinBox;
    QAction* m_leftSpacerAction = nullptr;
    QLabel* m_pageCountLabel;
    QLabel* m_pageSizeLabel;
    bool m_isUpdatingUI;
};

}   // namespace pdfviewer

#endif // PDFBOTTOMTOOLBAR_H
