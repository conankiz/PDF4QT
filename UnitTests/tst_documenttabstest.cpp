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

#include "pdfdocumentbuilder.h"
#include "pdfdocumentwriter.h"

#include "pdfeditormainwindow.h"
#include "pdfprogramcontroller.h"
#include "pdfdocumenttabbar.h"
#include "pdfundoredomanager.h"

#include <QtTest>
#include <QTemporaryDir>

using namespace pdf;
using namespace pdfviewer;

/// Tests of the documents opened in tabs of the editor main window: opening of multiple
/// documents (one after another), switching of the tabs with their own history (undo/redo)
/// and view, reordering, closing, opening of an already opened file and moving of a tab
/// into a new window (tab dragged out of the tab bar).
class DocumentTabsTest : public QObject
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
    void undoRedoStateRoundTrip();
    void detachPosition();
    void openSwitchAndClose();
    void undoRedoIsKeptPerTab();
    void detachIntoNewWindow();

private:
    QString createDocument(const QString& name, int pageCount);
    static void waitForTabs(PDFProgramController* controller, int count);
    static QString currentTabText(PDFProgramController* controller);

    QTemporaryDir m_settingsDirectory;
    QTemporaryDir m_documentDirectory;
};

void DocumentTabsTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QVERIFY(m_documentDirectory.isValid());
    QCoreApplication::setOrganizationName("PDF4QT-Tests");
    QCoreApplication::setApplicationName("DocumentTabs");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
}

QString DocumentTabsTest::createDocument(const QString& name, int pageCount)
{
    PDFDocumentBuilder builder;
    for (int i = 0; i < pageCount; ++i)
    {
        builder.appendPage(QRectF(0, 0, 300, 400));
    }
    PDFDocument document = builder.build();

    const QString fileName = m_documentDirectory.filePath(name);
    PDFDocumentWriter writer(nullptr);
    const PDFOperationResult result = writer.write(fileName, &document, false);
    return result ? fileName : QString();
}

void DocumentTabsTest::waitForTabs(PDFProgramController* controller, int count)
{
    QTRY_COMPARE_WITH_TIMEOUT(controller->getDocumentTabBar()->count(), count, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(controller->getDocument() != nullptr, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(controller->canClose(), 10000);
}

QString DocumentTabsTest::currentTabText(PDFProgramController* controller)
{
    PDFDocumentTabBar* tabBar = controller->getDocumentTabBar();
    return tabBar->tabText(tabBar->currentIndex());
}

void DocumentTabsTest::undoRedoStateRoundTrip()
{
    PDFUndoRedoManager manager(nullptr);
    manager.setMaximumSteps(10, 10);

    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 100, 100));
    PDFDocumentPointer first(new PDFDocument(builder.build()));
    PDFDocumentPointer second(new PDFDocument(builder.build()));
    manager.createUndo(PDFModifiedDocument(second, nullptr, PDFModifiedDocument::Annotation), first);
    QVERIFY(manager.canUndo());
    QVERIFY(!manager.isCurrentSaved());

    PDFUndoRedoManager::State state = manager.getState();
    manager.clear();
    manager.setIsCurrentSaved(true);
    QVERIFY(!manager.canUndo());

    QSignalSpy spy(&manager, &PDFUndoRedoManager::undoRedoStateChanged);
    manager.setState(state);
    QCOMPARE(spy.count(), 1);
    QVERIFY(manager.canUndo());
    QVERIFY(!manager.canRedo());
    QVERIFY(!manager.isCurrentSaved());
    QCOMPARE(manager.getState().undoSteps.front().oldDocument, first);
}

void DocumentTabsTest::detachPosition()
{
    PDFDocumentTabBar tabBar(nullptr);
    tabBar.addTab("A");
    tabBar.addTab("B");
    tabBar.resize(400, 30);

    QVERIFY(tabBar.isMovable());
    QVERIFY(tabBar.tabsClosable());
    QVERIFY(!tabBar.isDetachPosition(QPoint(10, 10)));
    QVERIFY(!tabBar.isDetachPosition(QPoint(10, 40)));
    QVERIFY(tabBar.isDetachPosition(QPoint(10, 200)));
    QVERIFY(tabBar.isDetachPosition(QPoint(10, -200)));
}

void DocumentTabsTest::openSwitchAndClose()
{
    const QString first = createDocument("first.pdf", 1);
    const QString second = createDocument("second.pdf", 3);
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    PDFEditorMainWindow window;
    PDFProgramController* controller = window.getProgramController();
    PDFDocumentTabBar* tabBar = controller->getDocumentTabBar();
    QVERIFY(tabBar);
    QCOMPARE(tabBar->count(), 0);

    // The second document is requested while the first one is being read
    controller->openDocument(first);
    controller->openDocument(second);
    waitForTabs(controller, 2);
    QTRY_COMPARE_WITH_TIMEOUT(controller->getDocument()->getCatalog()->getPageCount(), size_t(3), 10000);
    QCOMPARE(currentTabText(controller), QString("second.pdf"));
    QCOMPARE(tabBar->tabToolTip(1), QFileInfo(second).absoluteFilePath());

    // Switch to the first document
    tabBar->setCurrentIndex(0);
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(1));
    QCOMPARE(controller->getOriginalFileName(), first);

    // Opening of an already opened document activates its tab
    controller->openDocument(second);
    QCOMPARE(tabBar->count(), 2);
    QCOMPARE(tabBar->currentIndex(), 1);
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(3));

    // Reordering does not change the active document
    tabBar->moveTab(1, 0);
    QCOMPARE(tabBar->currentIndex(), 0);
    QCOMPARE(currentTabText(controller), QString("second.pdf"));
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(3));

    // Closing of the active tab activates the remaining one
    Q_EMIT tabBar->tabCloseRequested(0);
    QCOMPARE(tabBar->count(), 1);
    QVERIFY(controller->getDocument());
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(1));
    QCOMPARE(currentTabText(controller), QString("first.pdf"));

    controller->closeDocument();
    QCOMPARE(tabBar->count(), 0);
    QVERIFY(!controller->getDocument());
    QVERIFY(!tabBar->isVisible());
}

void DocumentTabsTest::undoRedoIsKeptPerTab()
{
    const QString first = createDocument("undo-first.pdf", 1);
    const QString second = createDocument("undo-second.pdf", 1);

    PDFEditorMainWindow window;
    PDFProgramController* controller = window.getProgramController();
    PDFDocumentTabBar* tabBar = controller->getDocumentTabBar();
    controller->openDocument(first);
    controller->openDocument(second);
    waitForTabs(controller, 2);

    // Modify the first document (a page is added)
    tabBar->setCurrentIndex(0);
    PDFDocumentBuilder builder(controller->getDocument());
    builder.appendPage(QRectF(0, 0, 300, 400));
    PDFDocumentPointer modified(new PDFDocument(builder.build()));
    controller->onDocumentModified(PDFModifiedDocument(modified, nullptr, PDFModifiedDocument::ModificationFlags(PDFModifiedDocument::Reset | PDFModifiedDocument::PreserveUndoRedo)));
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(2));
    QCOMPARE(currentTabText(controller), QString("undo-first.pdf*"));

    QAction* undoAction = window.findChild<QAction*>("actionUndo");
    QVERIFY(undoAction);
    QVERIFY(undoAction->isEnabled());

    // The second document has its own (empty) history
    tabBar->setCurrentIndex(1);
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(1));
    QVERIFY(!undoAction->isEnabled());
    QCOMPARE(tabBar->tabText(0), QString("undo-first.pdf*"));
    QCOMPARE(currentTabText(controller), QString("undo-second.pdf"));

    // History of the first document is restored and the undo works
    tabBar->setCurrentIndex(0);
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(2));
    QVERIFY(undoAction->isEnabled());
    undoAction->trigger();
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(1));

    controller->closeAllDocuments();
    QCOMPARE(tabBar->count(), 0);
    QVERIFY(!controller->getDocument());
}

void DocumentTabsTest::detachIntoNewWindow()
{
    const QString first = createDocument("detach-first.pdf", 1);
    const QString second = createDocument("detach-second.pdf", 2);

    PDFEditorMainWindow window;
    window.resize(800, 600);
    window.show();
    PDFProgramController* controller = window.getProgramController();
    PDFDocumentTabBar* tabBar = controller->getDocumentTabBar();
    controller->openDocument(first);
    controller->openDocument(second);
    waitForTabs(controller, 2);

    const QWidgetList topLevelWidgets = QApplication::topLevelWidgets();
    const QSet<QWidget*> windowsBefore(topLevelWidgets.cbegin(), topLevelWidgets.cend());

    // The active tab (second document) is dragged out of the tab bar
    QCOMPARE(tabBar->currentIndex(), 1);
    Q_EMIT tabBar->tabDetachRequested(1, QPoint(200, 200));

    QCOMPARE(tabBar->count(), 1);
    QCOMPARE(controller->getDocument()->getCatalog()->getPageCount(), size_t(1));

    PDFEditorMainWindow* newWindow = nullptr;
    for (QWidget* widget : QApplication::topLevelWidgets())
    {
        if (!windowsBefore.contains(widget))
        {
            if (PDFEditorMainWindow* editorWindow = qobject_cast<PDFEditorMainWindow*>(widget))
            {
                newWindow = editorWindow;
            }
        }
    }
    QVERIFY(newWindow);
    QVERIFY(newWindow->isVisible());
    QVERIFY(newWindow->testAttribute(Qt::WA_DeleteOnClose));

    PDFProgramController* newController = newWindow->getProgramController();
    QCOMPARE(newController->getDocumentTabBar()->count(), 1);
    QVERIFY(newController->getDocument());
    QCOMPARE(newController->getDocument()->getCatalog()->getPageCount(), size_t(2));
    QCOMPARE(newController->getOriginalFileName(), second);
    QCOMPARE(currentTabText(newController), QString("detach-second.pdf"));

    // The last tab can't be detached
    Q_EMIT tabBar->tabDetachRequested(0, QPoint(200, 200));
    QCOMPARE(tabBar->count(), 1);

    newController->closeAllDocuments();
    newWindow->close();
    controller->closeAllDocuments();
}

QTEST_MAIN(DocumentTabsTest)

#include "tst_documenttabstest.moc"
