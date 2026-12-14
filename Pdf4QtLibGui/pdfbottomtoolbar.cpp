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

#include "pdfbottomtoolbar.h"
#include "pdfprogramcontroller.h"
#include "pdfdrawwidget.h"
#include "pdfdrawspacecontroller.h"
#include "pdfdocument.h"
#include "pdfwidgetutils.h"

#include <QActionGroup>
#include <QLabel>
#include <QMainWindow>
#include <QSpinBox>

#include <array>

namespace pdfviewer
{

PDFBottomToolBar::PDFBottomToolBar(QMainWindow* mainWindow, PDFActionManager* actionManager, pdf::PDFWidget* widget) :
    BaseClass(tr("Page Navigation"), mainWindow),
    m_actionManager(actionManager),
    m_widget(widget),
    m_singlePageAction(nullptr),
    m_sideBySideAction(nullptr),
    m_oneFullPageAction(nullptr),
    m_scrollingPagesAction(nullptr),
    m_pageNumberSpinBox(nullptr),
    m_pageCountLabel(nullptr),
    m_pageSizeLabel(nullptr),
    m_isUpdatingUI(false)
{
    setObjectName("bottomToolBar");
    setMovable(false);
    setIconSize(pdf::PDFWidgetUtils::scaleDPI(this, QSize(20, 20)));

    m_singlePageAction = new QAction(QIcon(":/resources/page-single.svg"), tr("Single Page"), this);
    m_sideBySideAction = new QAction(QIcon(":/resources/page-side-by-side.svg"), tr("Side by Side"), this);
    m_oneFullPageAction = new QAction(QIcon(":/resources/page-one-full.svg"), tr("One Full Page"), this);
    m_scrollingPagesAction = new QAction(QIcon(":/resources/page-scrolling.svg"), tr("Scrolling Pages"), this);

    m_singlePageAction->setObjectName("bottomToolBarSinglePageAction");
    m_sideBySideAction->setObjectName("bottomToolBarSideBySideAction");
    m_oneFullPageAction->setObjectName("bottomToolBarOneFullPageAction");
    m_scrollingPagesAction->setObjectName("bottomToolBarScrollingPagesAction");

    m_oneFullPageAction->setToolTip(tr("One Full Page - the whole page is displayed, the mouse wheel zooms"));
    m_scrollingPagesAction->setToolTip(tr("Scrolling Pages - pages are scrolled continuously, the mouse wheel scrolls"));

    QActionGroup* arrangementGroup = new QActionGroup(this);
    QActionGroup* modeGroup = new QActionGroup(this);

    for (QAction* action : { m_singlePageAction, m_sideBySideAction })
    {
        action->setCheckable(true);
        arrangementGroup->addAction(action);
        connect(action, &QAction::triggered, this, &PDFBottomToolBar::onLayoutActionTriggered);
    }

    for (QAction* action : { m_oneFullPageAction, m_scrollingPagesAction })
    {
        action->setCheckable(true);
        modeGroup->addAction(action);
    }

    connect(m_oneFullPageAction, &QAction::triggered, this, &PDFBottomToolBar::onOneFullPageTriggered);
    connect(m_scrollingPagesAction, &QAction::triggered, this, &PDFBottomToolBar::onLayoutActionTriggered);

    if (pdf::PDFWidgetUtils::isDarkTheme())
    {
        // Icons of the layouts are drawn in black, they are converted for the dark theme
        const std::array<QAction*, 4> layoutActions = { m_singlePageAction, m_sideBySideAction, m_oneFullPageAction, m_scrollingPagesAction };
        pdf::PDFWidgetUtils::convertActionsForDarkTheme(layoutActions, iconSize(), devicePixelRatioF());
    }

    addAction(m_singlePageAction);
    addAction(m_sideBySideAction);
    addSeparator();
    addAction(m_oneFullPageAction);
    addAction(m_scrollingPagesAction);
    addSeparator();

    QWidget* leftSpacer = new QWidget(this);
    leftSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_leftSpacerAction = addWidget(leftSpacer);

    auto addManagerAction = [this](PDFActionManager::Action type)
    {
        if (QAction* action = m_actionManager->getAction(type))
        {
            addAction(action);
        }
    };

    addManagerAction(PDFActionManager::GoToDocumentStart);
    addManagerAction(PDFActionManager::GoToPreviousPage);

    m_pageNumberSpinBox = new QSpinBox(this);
    m_pageNumberSpinBox->setObjectName("bottomToolBarPageNumberSpinBox");
    m_pageNumberSpinBox->setAlignment(Qt::AlignCenter);
    m_pageNumberSpinBox->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_pageNumberSpinBox->setFixedWidth(pdf::PDFWidgetUtils::scaleDPI_x(this, 60));
    connect(m_pageNumberSpinBox, &QSpinBox::editingFinished, this, &PDFBottomToolBar::onPageNumberEditingFinished);
    addWidget(m_pageNumberSpinBox);

    m_pageCountLabel = new QLabel(this);
    m_pageCountLabel->setObjectName("bottomToolBarPageCountLabel");
    addWidget(m_pageCountLabel);

    addManagerAction(PDFActionManager::GoToNextPage);
    addManagerAction(PDFActionManager::GoToDocumentEnd);

    QWidget* rightSpacer = new QWidget(this);
    rightSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    addWidget(rightSpacer);

    m_pageSizeLabel = new QLabel(this);
    m_pageSizeLabel->setObjectName("bottomToolBarPageSizeLabel");
    m_pageSizeLabel->setContentsMargins(pdf::PDFWidgetUtils::scaleDPI_x(this, 8), 0, pdf::PDFWidgetUtils::scaleDPI_x(this, 8), 0);
    addWidget(m_pageSizeLabel);

    pdf::PDFDrawWidgetProxy* proxy = m_widget->getDrawWidgetProxy();
    connect(proxy, &pdf::PDFDrawWidgetProxy::drawSpaceChanged, this, &PDFBottomToolBar::updateUI);
    connect(proxy, &pdf::PDFDrawWidgetProxy::pageLayoutChanged, this, &PDFBottomToolBar::updateUI);

    updateUI();
}

void PDFBottomToolBar::setInteractionModeActions(const std::vector<QAction*>& actions)
{
    // Mouse tools are placed just before the page navigation (as in the review applications)
    const QList<QAction*> toolBarActions = this->actions();
    const qsizetype spacerIndex = toolBarActions.indexOf(m_leftSpacerAction);
    QAction* before = (spacerIndex != -1 && spacerIndex + 1 < toolBarActions.size()) ? toolBarActions[spacerIndex + 1] : nullptr;

    for (QAction* action : actions)
    {
        insertAction(before, action);
    }
    insertSeparator(before);
}

void PDFBottomToolBar::updateUI()
{
    m_isUpdatingUI = true;

    pdf::PDFDrawWidgetProxy* proxy = m_widget->getDrawWidgetProxy();

    switch (proxy->getPageLayout())
    {
        case pdf::PageLayout::SinglePage:
            m_singlePageAction->setChecked(true);
            m_oneFullPageAction->setChecked(true);
            break;

        case pdf::PageLayout::OneColumn:
            m_singlePageAction->setChecked(true);
            m_scrollingPagesAction->setChecked(true);
            break;

        case pdf::PageLayout::TwoPagesLeft:
        case pdf::PageLayout::TwoPagesRight:
            m_sideBySideAction->setChecked(true);
            m_oneFullPageAction->setChecked(true);
            break;

        case pdf::PageLayout::TwoColumnLeft:
        case pdf::PageLayout::TwoColumnRight:
            m_sideBySideAction->setChecked(true);
            m_scrollingPagesAction->setChecked(true);
            break;

        default:
            break;
    }

    const pdf::PDFDocument* document = proxy->getDocument();
    const size_t pageCount = document ? document->getCatalog()->getPageCount() : 0;
    const bool hasPages = pageCount > 0;

    m_pageNumberSpinBox->setEnabled(hasPages);
    m_pageSizeLabel->clear();

    if (hasPages)
    {
        m_pageNumberSpinBox->setRange(1, int(pageCount));
        m_pageCountLabel->setText(tr(" of %1 ").arg(pageCount));

        std::vector<pdf::PDFInteger> currentPages = m_widget->getDrawWidget()->getCurrentPages();
        if (!currentPages.empty())
        {
            const pdf::PDFInteger pageIndex = currentPages.front();
            if (!m_pageNumberSpinBox->hasFocus())
            {
                m_pageNumberSpinBox->setValue(int(pageIndex + 1));
            }

            if (const pdf::PDFPage* page = document->getCatalog()->getPage(pageIndex))
            {
                const QSizeF size = page->getRotatedCropBox().size() * (pdf::PDF_POINT_TO_MM * page->getUserUnit());
                m_pageSizeLabel->setText(getPageSizeText(size.width(), size.height()));
            }
        }
    }
    else
    {
        m_pageNumberSpinBox->setRange(0, 0);
        m_pageCountLabel->setText(QString(" "));
    }

    m_isUpdatingUI = false;
}

pdf::PageLayout PDFBottomToolBar::getPageLayout(bool sideBySide, bool scrolling, bool firstPageOnRightSide)
{
    if (!sideBySide)
    {
        return scrolling ? pdf::PageLayout::OneColumn : pdf::PageLayout::SinglePage;
    }

    if (scrolling)
    {
        return firstPageOnRightSide ? pdf::PageLayout::TwoColumnRight : pdf::PageLayout::TwoColumnLeft;
    }

    return firstPageOnRightSide ? pdf::PageLayout::TwoPagesRight : pdf::PageLayout::TwoPagesLeft;
}

QString PDFBottomToolBar::getPageSizeText(pdf::PDFReal widthMM, pdf::PDFReal heightMM)
{
    struct PaperSize
    {
        const char* name;
        pdf::PDFReal shortSide;
        pdf::PDFReal longSide;
    };

    static constexpr std::array paperSizes = {
        PaperSize{ "A0", 841.0, 1189.0 },
        PaperSize{ "A1", 594.0, 841.0 },
        PaperSize{ "A2", 420.0, 594.0 },
        PaperSize{ "A3", 297.0, 420.0 },
        PaperSize{ "A4", 210.0, 297.0 },
        PaperSize{ "A5", 148.0, 210.0 },
        PaperSize{ "Letter", 215.9, 279.4 },
        PaperSize{ "Legal", 215.9, 355.6 },
        PaperSize{ "Tabloid", 279.4, 431.8 },
    };

    // Tolerance of the paper size in millimeters (the sizes are rounded in the documents)
    constexpr pdf::PDFReal tolerance = 2.0;

    const pdf::PDFReal shortSide = qMin(widthMM, heightMM);
    const pdf::PDFReal longSide = qMax(widthMM, heightMM);

    QString text = tr("%1 x %2 mm").arg(qRound(widthMM)).arg(qRound(heightMM));

    for (const PaperSize& paperSize : paperSizes)
    {
        if (qAbs(shortSide - paperSize.shortSide) <= tolerance && qAbs(longSide - paperSize.longSide) <= tolerance)
        {
            text += QString(" (%1)").arg(QString::fromLatin1(paperSize.name));
            break;
        }
    }

    return text;
}

void PDFBottomToolBar::onLayoutActionTriggered()
{
    if (m_isUpdatingUI)
    {
        return;
    }

    QAction* firstPageOnRightSideAction = m_actionManager->getAction(PDFActionManager::PageLayoutFirstPageOnRightSide);
    const bool firstPageOnRightSide = firstPageOnRightSideAction && firstPageOnRightSideAction->isChecked();
    const pdf::PageLayout pageLayout = getPageLayout(m_sideBySideAction->isChecked(), m_scrollingPagesAction->isChecked(), firstPageOnRightSide);
    m_widget->getDrawWidgetProxy()->setPageLayout(pageLayout);
}

void PDFBottomToolBar::onOneFullPageTriggered()
{
    onLayoutActionTriggered();

    // One full page displays the whole page, so the page is fitted into the view
    if (QAction* fitPageAction = m_actionManager->getAction(PDFActionManager::FitPage))
    {
        fitPageAction->trigger();
    }
}

void PDFBottomToolBar::onPageNumberEditingFinished()
{
    if (m_isUpdatingUI || !m_pageNumberSpinBox->isEnabled())
    {
        return;
    }

    m_widget->getDrawWidgetProxy()->goToPage(m_pageNumberSpinBox->value() - 1);
}

}   // namespace pdfviewer
