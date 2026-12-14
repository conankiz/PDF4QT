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

#include "pdfpageoperations.h"
#include "pdfdocumentbuilder.h"
#include "pdfdocumentwriter.h"
#include "pdfeditormainwindow.h"
#include "pdfprogramcontroller.h"
#include "pdfdocumenttabbar.h"
#include "pdfsidebarwidget.h"
#include "pdfrecentfilemanager.h"

#include <QtTest>
#include <QListWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QTemporaryDir>

using namespace pdf;
using namespace pdfviewer;

/// Tests of the page operations offered by the thumbnails of the sidebar
/// (\p PDFPageOperations) and of the sidebar pages: File Access with the
/// recent files, the page chosen by the user is kept for the next documents.
class PageOperationsTest : public QObject
{
    Q_OBJECT

public:
    static void initMain()
    {
        if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        {
            qputenv("QT_QPA_PLATFORM", "offscreen");
        }
    }

private slots:
    void initTestCase();
    void insertBlankPages();
    void insertPages();
    void removePages();
    void extractPages();
    void replacePages();
    void rotatePages();
    void pageLabels();
    void sidebarPages();
    void thumbnailActions();

private:
    /// Creates a document, page i has width 100 + i (pages are identified by their widths)
    static PDFDocument createDocument(int pageCount, int widthOffset = 100, QByteArray pageMode = QByteArray());
    static std::vector<int> getPageWidths(const PDFDocument& document);
    QString writeDocument(const QString& name, const PDFDocument& document);

    QTemporaryDir m_settingsDirectory;
    QTemporaryDir m_documentDirectory;
};

void PageOperationsTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QVERIFY(m_documentDirectory.isValid());
    QCoreApplication::setOrganizationName("PDF4QT-Tests");
    QCoreApplication::setApplicationName("PageOperations");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
}

PDFDocument PageOperationsTest::createDocument(int pageCount, int widthOffset, QByteArray pageMode)
{
    PDFDocumentBuilder builder;
    for (int i = 0; i < pageCount; ++i)
    {
        builder.appendPage(QRectF(0, 0, widthOffset + i, 400));
    }

    if (!pageMode.isEmpty())
    {
        PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem("PageMode");
        factory << WrapName(pageMode);
        factory.endDictionaryItem();
        factory.endDictionary();
        builder.mergeTo(builder.getCatalogReference(), factory.takeObject());
    }

    return builder.build();
}

std::vector<int> PageOperationsTest::getPageWidths(const PDFDocument& document)
{
    std::vector<int> widths;
    for (size_t i = 0; i < document.getCatalog()->getPageCount(); ++i)
    {
        widths.push_back(qRound(document.getCatalog()->getPage(i)->getMediaBox().width()));
    }
    return widths;
}

QString PageOperationsTest::writeDocument(const QString& name, const PDFDocument& document)
{
    const QString fileName = m_documentDirectory.filePath(name);
    PDFDocumentWriter writer(nullptr);
    const PDFOperationResult result = writer.write(fileName, &document, false);
    return result ? fileName : QString();
}

void PageOperationsTest::insertBlankPages()
{
    PDFDocument document = createDocument(3);
    PDFDocument result;

    QVERIFY(PDFPageOperations::insertBlankPages(&document, 1, 2, QSizeF(210, 297), &result));
    QCOMPARE(result.getCatalog()->getPageCount(), size_t(5));
    const std::vector<int> widths = getPageWidths(result);
    QCOMPARE(widths[0], 100);
    QCOMPARE(qRound(result.getCatalog()->getPage(1)->getMediaBoxMM().width()), 210);
    QCOMPARE(qRound(result.getCatalog()->getPage(2)->getMediaBoxMM().height()), 297);
    QCOMPARE(widths[3], 101);
    QCOMPARE(widths[4], 102);

    // At the end of the document
    QVERIFY(PDFPageOperations::insertBlankPages(&document, 3, 1, QSizeF(100, 100), &result));
    QCOMPARE(result.getCatalog()->getPageCount(), size_t(4));

    // Invalid arguments
    QVERIFY(!PDFPageOperations::insertBlankPages(&document, 4, 1, QSizeF(100, 100), &result));
    QVERIFY(!PDFPageOperations::insertBlankPages(&document, 0, 0, QSizeF(100, 100), &result));
    QVERIFY(!PDFPageOperations::insertBlankPages(&document, 0, 1, QSizeF(), &result));
    QVERIFY(!PDFPageOperations::insertBlankPages(nullptr, 0, 1, QSizeF(100, 100), &result));
}

void PageOperationsTest::insertPages()
{
    PDFDocument document = createDocument(3);
    PDFDocument source = createDocument(4, 200);
    PDFDocument result;

    QVERIFY(PDFPageOperations::insertPages(&document, 1, &source, { 3, 0 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 100, 203, 200, 101, 102 }));

    QVERIFY(PDFPageOperations::insertPages(&document, 0, &source, { 1 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 201, 100, 101, 102 }));

    QVERIFY(PDFPageOperations::insertPages(&document, 3, &source, { 2 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 100, 101, 102, 202 }));

    // Pages of the same document (paste of copied pages)
    QVERIFY(PDFPageOperations::insertPages(&document, 3, &document, { 0 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 100, 101, 102, 100 }));

    QVERIFY(!PDFPageOperations::insertPages(&document, 1, &source, { 4 }, &result));
    QVERIFY(!PDFPageOperations::insertPages(&document, 1, &source, { }, &result));
}

void PageOperationsTest::removePages()
{
    PDFDocument document = createDocument(4);
    PDFDocument result;

    QVERIFY(PDFPageOperations::removePages(&document, { 2, 0, 2 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 101, 103 }));

    QVERIFY(!PDFPageOperations::removePages(&document, { 0, 1, 2, 3 }, &result));
    QVERIFY(!PDFPageOperations::removePages(&document, { }, &result));
    QVERIFY(!PDFPageOperations::removePages(&document, { 4 }, &result));
}

void PageOperationsTest::extractPages()
{
    PDFDocument document = createDocument(4);
    PDFDocument result;

    QVERIFY(PDFPageOperations::extractPages(&document, { 3, 1 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 101, 103 }));

    // Extracted document can be written and read back
    QVERIFY(!writeDocument("extracted.pdf", result).isEmpty());
    QVERIFY(!PDFPageOperations::extractPages(&document, { -1 }, &result));
}

void PageOperationsTest::replacePages()
{
    PDFDocument document = createDocument(4);
    PDFDocument source = createDocument(3, 200);
    PDFDocument result;

    // Source pages are placed at the first replaced page, other replaced pages are removed
    QVERIFY(PDFPageOperations::replacePages(&document, { 1, 3 }, &source, { 0, 1, 2 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 100, 200, 201, 202, 102 }));

    QVERIFY(PDFPageOperations::replacePages(&document, { 0, 1, 2, 3 }, &source, { 2 }, &result));
    QCOMPARE(getPageWidths(result), std::vector<int>({ 202 }));

    QVERIFY(!PDFPageOperations::replacePages(&document, { 1 }, &source, { 3 }, &result));
}

void PageOperationsTest::rotatePages()
{
    PDFDocument document = createDocument(3);
    PDFDocument result;

    QVERIFY(PDFPageOperations::rotatePages(&document, { 0, 2 }, 90, &result));
    QCOMPARE(result.getCatalog()->getPage(0)->getPageRotation(), PageRotation::Rotate90);
    QCOMPARE(result.getCatalog()->getPage(1)->getPageRotation(), PageRotation::None);
    QCOMPARE(result.getCatalog()->getPage(2)->getPageRotation(), PageRotation::Rotate90);

    PDFDocument rotatedBack;
    QVERIFY(PDFPageOperations::rotatePages(&result, { 0 }, -90, &rotatedBack));
    QCOMPARE(rotatedBack.getCatalog()->getPage(0)->getPageRotation(), PageRotation::None);
    QVERIFY(PDFPageOperations::rotatePages(&result, { 2 }, 180, &rotatedBack));
    QCOMPARE(rotatedBack.getCatalog()->getPage(2)->getPageRotation(), PageRotation::Rotate270);
    QVERIFY(PDFPageOperations::rotatePages(&result, { 2 }, -270, &rotatedBack));
    QCOMPARE(rotatedBack.getCatalog()->getPage(2)->getPageRotation(), PageRotation::Rotate180);

    QVERIFY(!PDFPageOperations::rotatePages(&document, { 0 }, 45, &result));
}

void PageOperationsTest::pageLabels()
{
    PDFDocument document = createDocument(5);
    QCOMPARE(document.getCatalog()->getPageLabel(0), QString());
    QCOMPARE(PDFPageOperations::getPageLabelOrNumber(&document, 3), QString("4"));

    // Label of a single page, the other pages keep their numbers
    PDFDocument labeled;
    QVERIFY(PDFPageOperations::setPageLabel(&document, 2, "A-101", &labeled));
    QCOMPARE(labeled.getCatalog()->getPageLabel(0), QString("1"));
    QCOMPARE(labeled.getCatalog()->getPageLabel(1), QString("2"));
    QCOMPARE(labeled.getCatalog()->getPageLabel(2), QString("A-101"));
    QCOMPARE(labeled.getCatalog()->getPageLabel(3), QString("4"));
    QCOMPARE(labeled.getCatalog()->getPageLabel(4), QString("5"));

    // Labels survive writing and reading of the document
    PDFDocument relabeled;
    QVERIFY(PDFPageOperations::setPageLabel(&labeled, 3, "A-102", &relabeled));
    QCOMPARE(relabeled.getCatalog()->getPageLabel(2), QString("A-101"));
    QCOMPARE(relabeled.getCatalog()->getPageLabel(3), QString("A-102"));
    QCOMPARE(relabeled.getCatalog()->getPageLabel(4), QString("5"));

    // Last page
    QVERIFY(PDFPageOperations::setPageLabel(&relabeled, 4, "Cover", &labeled));
    QCOMPARE(labeled.getCatalog()->getPageLabel(4), QString("Cover"));
    QCOMPARE(labeled.getCatalog()->getPageLabel(0), QString("1"));

    // Reset
    PDFDocument reset;
    QVERIFY(PDFPageOperations::resetPageLabels(&labeled, &reset));
    QCOMPARE(reset.getCatalog()->getPageLabel(2), QString());
    QCOMPARE(PDFPageOperations::getPageLabelOrNumber(&reset, 2), QString("3"));

    QVERIFY(!PDFPageOperations::setPageLabel(&document, 5, "X", &labeled));
}

void PageOperationsTest::sidebarPages()
{
    const QString first = writeDocument("sidebar-first.pdf", createDocument(2));
    const QString second = writeDocument("sidebar-second.pdf", createDocument(3, 100, "UseOutlines"));
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    PDFEditorMainWindow window;
    PDFProgramController* controller = window.getProgramController();
    PDFSidebarWidget* sidebar = window.findChild<PDFSidebarWidget*>();
    QVERIFY(sidebar);
    QToolButton* fileAccessButton = sidebar->findChild<QToolButton*>("fileAccessButton");
    QToolButton* thumbnailsButton = sidebar->findChild<QToolButton*>("thumbnailsButton");
    QToolButton* outlineButton = sidebar->findChild<QToolButton*>("outlineButton");
    QListWidget* recentFiles = sidebar->findChild<QListWidget*>("recentFilesListWidget");
    QVERIFY(fileAccessButton && thumbnailsButton && outlineButton && recentFiles);

    // File Access is the first button, Thumbnails the second one
    QVBoxLayout* buttonLayout = sidebar->findChild<QVBoxLayout*>("verticalLayout");
    QVERIFY(buttonLayout);
    QCOMPARE(buttonLayout->indexOf(fileAccessButton), 0);
    QCOMPARE(buttonLayout->indexOf(thumbnailsButton), 1);
    QCOMPARE(buttonLayout->indexOf(outlineButton), 2);

    // Thumbnails are shown by default, even if the document prefers the outline
    controller->openDocument(first);
    QTRY_VERIFY_WITH_TIMEOUT(controller->getDocument() != nullptr, 10000);
    QVERIFY(thumbnailsButton->isChecked());
    QTRY_COMPARE(recentFiles->count(), 1);

    controller->openDocument(second);
    QTRY_COMPARE_WITH_TIMEOUT(controller->getDocumentTabBar()->count(), 2, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(controller->getDocument()->getCatalog()->getPageCount(), size_t(3), 10000);
    QVERIFY(thumbnailsButton->isChecked());
    QCOMPARE(recentFiles->count(), 2);
    QVERIFY(recentFiles->item(0)->text().startsWith("sidebar-second.pdf"));

    // Page chosen by the user is kept, when the tabs are switched
    fileAccessButton->click();
    QVERIFY(fileAccessButton->isChecked());
    controller->getDocumentTabBar()->setCurrentIndex(0);
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(2));
    QVERIFY(fileAccessButton->isChecked());
    outlineButton->click();
    controller->getDocumentTabBar()->setCurrentIndex(1);
    QVERIFY(outlineButton->isChecked());

    // Choice is stored in the settings for the next windows
    {
        PDFEditorMainWindow otherWindow;
        PDFProgramController* otherController = otherWindow.getProgramController();
        otherController->openDocument(first);
        QTRY_VERIFY_WITH_TIMEOUT(otherController->getDocument() != nullptr, 10000);
        QVERIFY(otherWindow.findChild<PDFSidebarWidget*>()->findChild<QToolButton*>("outlineButton")->isChecked());
        otherController->closeAllDocuments();
    }

    // Clicking a recent file requests its opening (it is already opened, its tab is activated)
    QSignalSpy spy(sidebar, &PDFSidebarWidget::fileOpenRequested);
    thumbnailsButton->click();
    fileAccessButton->click();
    QListWidgetItem* firstItem = recentFiles->item(1);
    QCOMPARE(firstItem->data(Qt::UserRole).toString(), first);
    Q_EMIT recentFiles->itemClicked(firstItem);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(controller->getDocumentTabBar()->count(), 2);
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(2));

    controller->getRecentFileManager()->clearRecentFiles();
    QCOMPARE(recentFiles->count(), 0);
    QVERIFY(!fileAccessButton->isEnabled());
    QVERIFY(!fileAccessButton->isChecked());

    controller->closeAllDocuments();
}

void PageOperationsTest::thumbnailActions()
{
    const QString fileName = writeDocument("thumbnails.pdf", createDocument(3));

    PDFEditorMainWindow window;
    PDFProgramController* controller = window.getProgramController();
    PDFSidebarWidget* sidebar = window.findChild<PDFSidebarWidget*>();
    controller->openDocument(fileName);
    QTRY_VERIFY_WITH_TIMEOUT(controller->getDocument() != nullptr, 10000);

    auto findAction = [sidebar](const QString& name) -> QAction*
    {
        for (QAction* action : sidebar->getThumbnailActions())
        {
            if (action->objectName() == name)
            {
                return action;
            }
        }
        return nullptr;
    };

    QAction* rotateAction = findAction("actionPagesRotateClockwise");
    QAction* copyAction = findAction("actionPagesCopy");
    QAction* pasteAction = findAction("actionPagesPaste");
    QAction* deleteAction = findAction("actionPagesDelete");
    QVERIFY(rotateAction && copyAction && pasteAction && deleteAction);
    QCOMPARE(deleteAction->shortcut(), QKeySequence("Ctrl+Shift+D"));
    QVERIFY(window.actions().contains(deleteAction));
    QVERIFY(rotateAction->isEnabled());
    QVERIFY(!pasteAction->isEnabled());

    // Rotation of the selected pages, undo restores the document
    sidebar->setSelectedPages({ 1, 2 });
    QCOMPARE(sidebar->getSelectedPages(), std::vector<PDFInteger>({ 1, 2 }));
    rotateAction->trigger();
    QCOMPARE(controller->getDocument()->getCatalog()->getPage(0)->getPageRotation(), PageRotation::None);
    QCOMPARE(controller->getDocument()->getCatalog()->getPage(1)->getPageRotation(), PageRotation::Rotate90);
    QCOMPARE(controller->getDocument()->getCatalog()->getPage(2)->getPageRotation(), PageRotation::Rotate90);
    QCOMPARE(sidebar->getSelectedPages(), std::vector<PDFInteger>({ 1, 2 }));

    QAction* undoAction = window.findChild<QAction*>("actionUndo");
    QVERIFY(undoAction && undoAction->isEnabled());
    undoAction->trigger();
    QCOMPARE(controller->getDocument()->getCatalog()->getPage(1)->getPageRotation(), PageRotation::None);

    // Copy and paste of a page (pasted after the selected page)
    sidebar->setSelectedPages({ 0 });
    copyAction->trigger();
    QVERIFY(pasteAction->isEnabled());
    sidebar->setSelectedPages({ 2 });
    pasteAction->trigger();
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(4));
    QCOMPARE(getPageWidths(*controller->getDocument()), std::vector<int>({ 100, 101, 102, 100 }));
    QCOMPARE(sidebar->getSelectedPages(), std::vector<PDFInteger>({ 3 }));

    controller->closeAllDocuments();
}

QTEST_MAIN(PageOperationsTest)

#include "tst_pageoperationstest.moc"
