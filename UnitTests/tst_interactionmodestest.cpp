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
#include "pdfdrawwidget.h"
#include "pdfdrawspacecontroller.h"
#include "pdfwidgetannotation.h"
#include "pdfwidgettool.h"
#include "pdfcms.h"
#include "pdfprogress.h"

#include <QtTest>
#include <QAction>

#include <array>

using namespace pdf;

/// Tests of the mouse tools of the page view: Pan (the annotations are not changed),
/// Zoom (click, Alt / Ctrl + click, rectangle), temporary pan by the Space key and by
/// the middle mouse button, and the rubber band selection without modifiers of the
/// Select tool. Events are sent to the draw widget, as by the user.
class InteractionModesTest : public QObject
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
    void defaultModes();
    void zoomToolClick();
    void zoomToolRectangle();
    void panModeDoesNotChangeAnnotations();
    void spaceKeyPansTemporarily();
    void middleButtonDragPans();
    void selectModeRubberBandWithoutModifier();
    void selectModeWithoutRubberBandPans();
    void toolManagerReportsActiveTool();
};

/// Widget with a single page document with one square annotation
struct InteractionFixture
{
    PDFDocumentPointer document;
    PDFObjectReference square;
    PDFCMSManager cms{ nullptr };
    PDFProgress progress{ nullptr };
    PDFWidget widget{ &cms, RendererEngine::QPainter, nullptr };
    PDFWidgetAnnotationManager annotations{ widget.getDrawWidgetProxy(), nullptr };
    std::array<QAction, 10> actions;
    PDFToolManager tools{ widget.getDrawWidgetProxy(),
        { &actions[0], &actions[1], &actions[2], &actions[3], &actions[4], &actions[5],
          &actions[6], &actions[7], &actions[8], &actions[9] }, nullptr, &widget };
    int modificationCount = 0;

    InteractionFixture()
    {
        PDFDocumentBuilder builder;
        const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 400, 400));
        square = builder.createAnnotationSquare(page, QRectF(150, 150, 100, 60), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
        document.reset(new PDFDocument(builder.build()));

        widget.resize(800, 800);
        drawWidget()->resize(800, 800);
        widget.setAnnotationManager(&annotations);
        widget.setToolManager(&tools);
        widget.getDrawWidgetProxy()->setProgress(&progress);
        apply(PDFModifiedDocument(document, nullptr));

        // Scroll ranges of the view are valid only for a shown widget
        widget.show();
        widget.resize(800, 800);
        QApplication::processEvents();
        proxy()->zoom(1.0);

        QObject::connect(&annotations, &PDFWidgetAnnotationManager::documentModified, &annotations, [this](PDFModifiedDocument)
        {
            ++modificationCount;
        });
    }

    ~InteractionFixture()
    {
        tools.setDocument(PDFModifiedDocument());
        annotations.setDocument(PDFModifiedDocument());
        widget.setDocument(PDFModifiedDocument(), {});
        widget.setAnnotationManager(nullptr);
        widget.setToolManager(nullptr);
    }

    void apply(PDFModifiedDocument modified)
    {
        widget.setDocument(modified, {});
        annotations.setDocument(modified);
        tools.setDocument(modified);
    }

    QWidget* drawWidget() const { return widget.getDrawWidget()->getWidget(); }

    /// Zooms so the given point of the page stays at its place in the view
    void zoomAt(PDFReal zoom, const QPointF& pagePoint)
    {
        proxy()->zoom(zoom, QPointF(device(pagePoint)));
    }
    PDFDrawWidgetProxy* proxy() const { return widget.getDrawWidgetProxy(); }

    QPoint device(const QPointF& pagePoint) const
    {
        const PDFWidgetSnapshot snapshot = proxy()->getSnapshot();
        const QTransform pageToDevice = snapshot.items.empty() ? QTransform() : snapshot.items.front().pageToDeviceMatrix;
        return pageToDevice.map(pagePoint).toPoint();
    }

    void mouse(QEvent::Type type, QPoint position, Qt::MouseButton button, Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        QMouseEvent event(type, position, drawWidget()->mapToGlobal(position), button, buttons, modifiers);
        QApplication::sendEvent(drawWidget(), &event);
    }

    void drag(QPoint from, QPoint to, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        mouse(QEvent::MouseButtonPress, from, button, button, modifiers);
        mouse(QEvent::MouseMove, (from + to) / 2, Qt::NoButton, button, modifiers);
        mouse(QEvent::MouseMove, to, Qt::NoButton, button, modifiers);
        mouse(QEvent::MouseButtonRelease, to, button, Qt::NoButton, modifiers);
    }

    void click(QPoint position, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        mouse(QEvent::MouseButtonPress, position, Qt::LeftButton, Qt::LeftButton, modifiers);
        mouse(QEvent::MouseButtonRelease, position, Qt::LeftButton, Qt::NoButton, modifiers);
    }

    void key(QEvent::Type type, int key)
    {
        QKeyEvent event(type, key, Qt::NoModifier, key == Qt::Key_Space ? QString(" ") : QString());
        QApplication::sendEvent(drawWidget(), &event);
    }
};

void InteractionModesTest::defaultModes()
{
    InteractionFixture fixture;
    QCOMPARE(fixture.widget.getInteractionMode(), PDFInteractionMode::Select);
    QVERIFY(!fixture.annotations.isRubberBandWithoutModifier());

    fixture.widget.setInteractionMode(PDFInteractionMode::Zoom);
    QCOMPARE(fixture.widget.getInteractionMode(), PDFInteractionMode::Zoom);
}

void InteractionModesTest::zoomToolClick()
{
    InteractionFixture fixture;
    fixture.proxy()->zoom(1.0);
    fixture.widget.setInteractionMode(PDFInteractionMode::Zoom);

    const PDFReal step = PDFDrawWidgetProxy::ZOOM_STEP * PDFDrawWidgetProxy::ZOOM_STEP;
    const QPoint position(400, 400);

    // The point under the cursor stays at its place
    const QPointF pagePoint = fixture.device(QPointF(200, 200));
    fixture.click(position);
    QVERIFY(qFuzzyCompare(fixture.proxy()->getZoom(), step));

    fixture.click(position, Qt::ControlModifier);
    QVERIFY(qFuzzyCompare(fixture.proxy()->getZoom(), 1.0));

    fixture.click(position, Qt::AltModifier);
    QVERIFY(qFuzzyCompare(fixture.proxy()->getZoom(), 1.0 / step));
    Q_UNUSED(pagePoint);

    // A click on the annotation does not select it in the zoom mode
    QVERIFY(fixture.annotations.getSelectedAnnotations().empty());
}

void InteractionModesTest::zoomToolRectangle()
{
    InteractionFixture fixture;
    fixture.proxy()->zoom(1.0);
    fixture.widget.setInteractionMode(PDFInteractionMode::Zoom);

    // Rectangle around the annotation fills the view
    const QPoint topLeft = fixture.device(QPointF(150, 210));
    const QPoint bottomRight = fixture.device(QPointF(250, 150));
    const QRect rectangle = QRect(topLeft, bottomRight).normalized();
    const QPointF rectangleCenterPage(200, 180);

    // Size of the view, before the scroll bars of the zoomed page are shown
    const QSize sizeBeforeZoom = fixture.drawWidget()->size();
    fixture.drag(rectangle.topLeft(), rectangle.bottomRight());

    const QSize size = fixture.drawWidget()->size();
    const PDFReal expectedZoom = qMin(PDFReal(sizeBeforeZoom.width()) / rectangle.width(), PDFReal(sizeBeforeZoom.height()) / rectangle.height());
    QVERIFY(qAbs(fixture.proxy()->getZoom() - expectedZoom) < 0.01 * expectedZoom);

    // Center of the rectangle is in the center of the view
    const QPoint center = fixture.device(rectangleCenterPage);
    // (the view can be narrowed by the scroll bars shown after the zoom)
    const int toleranceX = 2 + (sizeBeforeZoom.width() - size.width());
    const int toleranceY = 2 + (sizeBeforeZoom.height() - size.height());
    QVERIFY(qAbs(center.x() - sizeBeforeZoom.width() / 2) <= toleranceX);
    QVERIFY(qAbs(center.y() - sizeBeforeZoom.height() / 2) <= toleranceY);
    QVERIFY(fixture.annotations.getSelectedAnnotations().empty());
}

void InteractionModesTest::panModeDoesNotChangeAnnotations()
{
    InteractionFixture fixture;
    fixture.zoomAt(4.0, QPointF(200, 180));
    fixture.widget.setInteractionMode(PDFInteractionMode::Pan);

    // Drag starts on the annotation - the view is moved, the annotation is not selected nor moved
    const QPoint start = fixture.device(QPointF(200, 180));
    QVERIFY(QRect(QPoint(0, 0), fixture.drawWidget()->size()).contains(start));
    fixture.drag(start, start + QPoint(-100, -60));

    const QPoint moved = fixture.device(QPointF(200, 180));
    QCOMPARE(moved, start + QPoint(-100, -60));
    QVERIFY(fixture.annotations.getSelectedAnnotations().empty());
    QCOMPARE(fixture.modificationCount, 0);
}

void InteractionModesTest::spaceKeyPansTemporarily()
{
    InteractionFixture fixture;
    fixture.zoomAt(4.0, QPointF(200, 180));
    fixture.annotations.setRubberBandWithoutModifier(true);

    const QPoint start = fixture.device(QPointF(200, 180));
    fixture.key(QEvent::KeyPress, Qt::Key_Space);
    fixture.drag(start, start + QPoint(50, 40));
    fixture.key(QEvent::KeyRelease, Qt::Key_Space);

    QCOMPARE(fixture.device(QPointF(200, 180)), start + QPoint(50, 40));
    QVERIFY(fixture.annotations.getSelectedAnnotations().empty());
    QCOMPARE(fixture.modificationCount, 0);

    // After the Space key is released, the click selects the annotation again
    const QPoint annotationPoint = fixture.device(QPointF(200, 180));
    fixture.click(annotationPoint);
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(1));
}

void InteractionModesTest::middleButtonDragPans()
{
    InteractionFixture fixture;
    fixture.zoomAt(4.0, QPointF(200, 180));

    const QPoint start = fixture.device(QPointF(200, 180));
    fixture.drag(start, start + QPoint(-30, 70), Qt::MiddleButton);

    QCOMPARE(fixture.device(QPointF(200, 180)), start + QPoint(-30, 70));
    QVERIFY(fixture.annotations.getSelectedAnnotations().empty());
}

void InteractionModesTest::selectModeRubberBandWithoutModifier()
{
    InteractionFixture fixture;
    fixture.proxy()->zoom(1.0);
    fixture.annotations.setRubberBandWithoutModifier(true);

    // Drag from an empty area around the annotation selects it, the view is not moved
    const QPoint from = fixture.device(QPointF(100, 260));
    const QPoint to = fixture.device(QPointF(300, 100));
    fixture.drag(from, to);
    QCOMPARE(fixture.device(QPointF(100, 260)), from);
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(1));
    QCOMPARE(fixture.annotations.getSelectedAnnotations().front(), fixture.square);

    // Drag on an empty area, which does not contain the annotation, clears the selection
    fixture.drag(fixture.device(QPointF(20, 380)), fixture.device(QPointF(80, 320)));
    QVERIFY(fixture.annotations.getSelectedAnnotations().empty());
    QCOMPARE(fixture.modificationCount, 0);
}

void InteractionModesTest::selectModeWithoutRubberBandPans()
{
    InteractionFixture fixture;
    fixture.zoomAt(4.0, QPointF(60, 340));
    QVERIFY(!fixture.annotations.isRubberBandWithoutModifier());

    // Default behaviour: drag on an empty area of the page pans the view
    const QPoint start = fixture.device(QPointF(60, 340));
    fixture.drag(start, start + QPoint(40, 40));
    QVERIFY(fixture.annotations.getSelectedAnnotations().empty());
    QCOMPARE(fixture.device(QPointF(60, 340)), start + QPoint(40, 40));
}

void InteractionModesTest::toolManagerReportsActiveTool()
{
    InteractionFixture fixture;
    QSignalSpy spy(&fixture.tools, &PDFToolManager::activeToolChanged);

    PDFWidgetTool* magnifier = fixture.tools.getMagnifierTool();
    QVERIFY(magnifier);
    fixture.tools.setActiveTool(magnifier);
    QVERIFY(spy.count() >= 1);
    QCOMPARE(fixture.tools.getActiveTool(), magnifier);

    const int count = spy.count();
    fixture.tools.setActiveTool(nullptr);
    QVERIFY(spy.count() > count);
    QVERIFY(!fixture.tools.getActiveTool());
}

QTEST_MAIN(InteractionModesTest)

#include "tst_interactionmodestest.moc"
