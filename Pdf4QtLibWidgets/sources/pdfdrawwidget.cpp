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

#include "pdfdrawwidget.h"
#include "pdfdrawspacecontroller.h"
#include "pdfcompiler.h"
#include "pdfwidgettool.h"
#include "pdfannotation.h"
#include "pdfwidgetannotation.h"
#include "pdfwidgetformmanager.h"
#include "pdfblpainter.h"
#include "pdfpagecontentelements.h"

#include <QPainter>
#include <QGridLayout>
#include <QKeyEvent>
#include <QApplication>
#include <QPixmapCache>
#include <QColorSpace>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QRubberBand>

#include "pdfdbgheap.h"

namespace pdf
{

PDFWidget::PDFWidget(const PDFCMSManager* cmsManager, RendererEngine engine, QWidget* parent) :
    QWidget(parent),
    m_cmsManager(cmsManager),
    m_toolManager(nullptr),
    m_annotationManager(nullptr),
    m_formManager(nullptr),
    m_drawWidget(nullptr),
    m_horizontalScrollBar(nullptr),
    m_verticalScrollBar(nullptr),
    m_proxy(nullptr),
    m_rendererEngine(engine)
{
    m_drawWidget = new PDFDrawWidget(this, this);
    m_horizontalScrollBar = new QScrollBar(Qt::Horizontal, this);
    m_verticalScrollBar = new QScrollBar(Qt::Vertical, this);

    QGridLayout* layout = new QGridLayout(this);
    layout->setSpacing(0);
    layout->addWidget(m_drawWidget->getWidget(), 0, 0);
    layout->addWidget(m_horizontalScrollBar, 1, 0);
    layout->addWidget(m_verticalScrollBar, 0, 1);
    layout->setContentsMargins(QMargins());

    setLayout(layout);
    setFocusProxy(m_drawWidget->getWidget());

    m_proxy = new PDFDrawWidgetProxy(this);
    m_proxy->init(this);
    m_proxy->updateRenderer(m_rendererEngine);
    connect(m_proxy, &PDFDrawWidgetProxy::renderingError, this, &PDFWidget::onRenderingError);
    connect(m_proxy, &PDFDrawWidgetProxy::repaintNeeded, m_drawWidget->getWidget(), QOverload<>::of(&QWidget::update));
    connect(m_proxy, &PDFDrawWidgetProxy::pageImageChanged, this, &PDFWidget::onPageImageChanged);
}

PDFWidget::~PDFWidget()
{

}

bool PDFWidget::event(QEvent* event)
{
    switch (event->type())
    {
        case QEvent::ScreenChangeInternal:
        case QEvent::DevicePixelRatioChange:
        {
            // Conversion between the device space (millimeters) and the pixels depends
            // on the screen, on which the widget is displayed. We must recalculate the
            // draw space, otherwise the pages would keep the size (and the zoom modes
            // the zoom) calculated for the previous screen.
            if (m_proxy)
            {
                m_proxy->update();
            }
            break;
        }

        default:
            break;
    }

    return BaseClass::event(event);
}

bool PDFWidget::focusNextPrevChild(bool next)
{
    if (m_formManager && m_formManager->focusNextPrevFormField(next))
    {
        return true;
    }

    return QWidget::focusNextPrevChild(next);
}

void PDFWidget::setDocument(const PDFModifiedDocument& document, std::vector<PDFSignatureVerificationResult> signatureVerificationResult)
{
    m_proxy->setDocument(document, std::move(signatureVerificationResult));
    m_pageRenderingErrors.clear();
    m_drawWidget->getWidget()->update();
}

void PDFWidget::updateRenderer(RendererEngine engine)
{
    m_rendererEngine = engine;
    m_proxy->updateRenderer(m_rendererEngine);
}

void PDFWidget::updateCacheLimits(qsizetype compiledPageCacheLimit, int thumbnailsCacheLimit, int fontCacheLimit, int instancedFontCacheLimit)
{
    m_proxy->getCompiler()->setCacheLimit(compiledPageCacheLimit);
    QPixmapCache::setCacheLimit(qMax(thumbnailsCacheLimit, 16384));
    m_proxy->getFontCache()->setCacheLimits(fontCacheLimit, instancedFontCacheLimit);
}

void PDFWidget::setSmoothWheelScrolling(bool enabled)
{
    if (PDFDrawWidget* drawWidget = dynamic_cast<PDFDrawWidget*>(m_drawWidget))
    {
        drawWidget->setSmoothWheelScrolling(enabled);
    }
}

void PDFWidget::setWheelMode(PDFWheelMode mode)
{
    if (PDFDrawWidget* drawWidget = dynamic_cast<PDFDrawWidget*>(m_drawWidget))
    {
        drawWidget->setWheelMode(mode);
    }
}

void PDFWidget::setInteractionMode(PDFInteractionMode mode)
{
    if (PDFDrawWidget* drawWidget = dynamic_cast<PDFDrawWidget*>(m_drawWidget))
    {
        drawWidget->setInteractionMode(mode);
    }
}

PDFInteractionMode PDFWidget::getInteractionMode() const
{
    if (const PDFDrawWidget* drawWidget = dynamic_cast<const PDFDrawWidget*>(m_drawWidget))
    {
        return drawWidget->getInteractionMode();
    }

    return PDFInteractionMode::Select;
}

void PDFWidget::setWheelScrollSpeed(int horizontalPercent, int verticalPercent)
{
    if (PDFDrawWidget* drawWidget = dynamic_cast<PDFDrawWidget*>(m_drawWidget))
    {
        drawWidget->setWheelScrollSpeed(horizontalPercent, verticalPercent);
    }
}

int PDFWidget::getPageRenderingErrorCount() const
{
    int count = 0;
    for (const auto& item : m_pageRenderingErrors)
    {
        count += item.second.size();
    }
    return count;
}

void PDFWidget::onRenderingError(PDFInteger pageIndex, const QList<PDFRenderError>& errors)
{
    // Empty list of error should not be reported!
    Q_ASSERT(!errors.empty());
    m_pageRenderingErrors[pageIndex] = errors;
    Q_EMIT pageRenderingErrorsChanged(pageIndex, errors.size());
}

void PDFWidget::onPageImageChanged(bool all, const std::vector<PDFInteger>& pages)
{
    if (all)
    {
        m_drawWidget->getWidget()->update();
    }
    else
    {
        std::vector<PDFInteger> currentPages = m_drawWidget->getCurrentPages();

        Q_ASSERT(std::is_sorted(pages.cbegin(), pages.cend()));
        for (PDFInteger pageIndex : currentPages)
        {
            if (std::binary_search(pages.cbegin(), pages.cend(), pageIndex))
            {
                m_drawWidget->getWidget()->update();
                return;
            }
        }
    }
}

void PDFWidget::onSceneActiveStateChanged(bool)
{
    Q_EMIT sceneActivityChanged();
}

void PDFWidget::removeInputInterface(IDrawWidgetInputInterface* inputInterface)
{
    auto it = std::find(m_inputInterfaces.begin(), m_inputInterfaces.end(), inputInterface);
    if (it != m_inputInterfaces.end())
    {
        m_inputInterfaces.erase(it);
    }

    PDFPageContentScene* scene = dynamic_cast<PDFPageContentScene*>(inputInterface);
    if (scene)
    {
        auto itScene = std::find(m_scenes.begin(), m_scenes.end(), inputInterface);
        if (itScene != m_scenes.end())
        {
            m_scenes.erase(itScene);
            disconnect(scene, &PDFPageContentScene::sceneActiveStateChanged, this, &PDFWidget::onSceneActiveStateChanged);
        }
    }
}

void PDFWidget::addInputInterface(IDrawWidgetInputInterface* inputInterface)
{
    if (inputInterface)
    {
        m_inputInterfaces.push_back(inputInterface);
        std::sort(m_inputInterfaces.begin(), m_inputInterfaces.end(), IDrawWidgetInputInterface::Comparator());

        PDFPageContentScene* scene = dynamic_cast<PDFPageContentScene*>(inputInterface);
        if (scene)
        {
            m_scenes.push_back(scene);
            connect(scene, &PDFPageContentScene::sceneActiveStateChanged, this, &PDFWidget::onSceneActiveStateChanged);
        }
    }
}

bool PDFWidget::isAnySceneActive(PDFPageContentScene* sceneToSkip) const
{
    for (PDFPageContentScene* scene : m_scenes)
    {
        if (scene->isActive() && scene != sceneToSkip)
        {
            return true;
        }
    }

    return false;
}

PDFWidgetFormManager* PDFWidget::getFormManager() const
{
    return m_formManager;
}

void PDFWidget::setFormManager(PDFWidgetFormManager* formManager)
{
    removeInputInterface(m_formManager);
    m_formManager = formManager;
    addInputInterface(m_formManager);
}

void PDFWidget::setToolManager(PDFToolManager* toolManager)
{
    removeInputInterface(m_toolManager);
    m_toolManager = toolManager;
    addInputInterface(m_toolManager);
}

void PDFWidget::setAnnotationManager(PDFWidgetAnnotationManager* annotationManager)
{
    removeInputInterface(m_annotationManager);
    m_annotationManager = annotationManager;
    addInputInterface(m_annotationManager);
}

PDFDrawWidget::PDFDrawWidget(PDFWidget* widget, QWidget* parent) :
    BaseClass(parent),
    m_widget(widget),
    m_mouseOperation(MouseOperation::None)
{
    this->setFocusPolicy(Qt::StrongFocus);
    this->setMouseTracking(true);
    this->setAcceptDrops(true);

    QObject::connect(&m_autoScrollTimer, &QTimer::timeout, this, &PDFDrawWidget::onAutoScrollTimeout);
    QObject::connect(&m_wheelScrollTimer, &QTimer::timeout, this, &PDFDrawWidget::onWheelScrollTimeout);
}

void PDFDrawWidget::setWheelMode(PDFWheelMode mode)
{
    m_wheelMode = mode;
}

void PDFDrawWidget::setInteractionMode(PDFInteractionMode mode)
{
    if (m_interactionMode == mode)
    {
        return;
    }

    m_interactionMode = mode;

    if (m_isExclusiveMouseOperation && m_mouseOperation == MouseOperation::ZoomRectangle)
    {
        m_isExclusiveMouseOperation = false;
        m_mouseOperation = MouseOperation::None;
    }

    if (m_zoomRubberBand)
    {
        m_zoomRubberBand->hide();
    }

    setToolTip(QString());
    updateCursor();
}

bool PDFDrawWidget::isNavigationModeActive() const
{
    return m_isSpacePanActive || m_interactionMode != PDFInteractionMode::Select;
}

bool PDFDrawWidget::beginNavigationMouseOperation(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
    {
        return false;
    }

    const bool isZoom = !m_isSpacePanActive && m_interactionMode == PDFInteractionMode::Zoom;
    m_mouseOperation = isZoom ? MouseOperation::ZoomRectangle : MouseOperation::Translate;
    m_isExclusiveMouseOperation = true;
    m_exclusiveMouseButton = Qt::LeftButton;
    m_mousePressPosition = event->pos();
    m_lastMousePosition = event->pos();
    return true;
}

void PDFDrawWidget::startAutoScroll(QPoint position)
{
    m_mouseOperation = MouseOperation::AutoScroll;
    m_autoScrollMousePosition = position;
    m_autoScrollLastElapsedTimer.restart();
    m_autoScrollOffset = QPointF(0.0, 0.0);
    m_lastMousePosition = position;
    m_autoScrollTimer.setInterval(10);
    m_autoScrollTimer.start();
}

void PDFDrawWidget::performZoomTool(QPoint startPosition, QPoint endPosition, Qt::KeyboardModifiers modifiers)
{
    PDFDrawWidgetProxy* proxy = m_widget->getDrawWidgetProxy();
    const QRect rectangle = QRect(startPosition, endPosition).normalized();
    const int dragDistance = QApplication::startDragDistance();

    if (rectangle.width() >= dragDistance && rectangle.height() >= dragDistance && width() > 0 && height() > 0)
    {
        // Zoom to the rectangle - the rectangle fills the view and its center is in the center of the view
        const PDFReal factor = qMin(PDFReal(width()) / PDFReal(rectangle.width()), PDFReal(height()) / PDFReal(rectangle.height()));
        const QPointF rectangleCenter = QRectF(rectangle).center();
        proxy->zoom(proxy->getZoom() * factor, rectangleCenter);

        const QPointF widgetCenter(width() * 0.5, height() * 0.5);
        proxy->scrollByPixels((widgetCenter - rectangleCenter).toPoint());
    }
    else
    {
        // Click - zoom in, or zoom out with Alt / Ctrl, the point under the cursor stays
        const bool zoomOut = modifiers.testFlag(Qt::AltModifier) || modifiers.testFlag(Qt::ControlModifier);
        const PDFReal step = PDFDrawWidgetProxy::ZOOM_STEP * PDFDrawWidgetProxy::ZOOM_STEP;
        const PDFReal zoom = zoomOut ? proxy->getZoom() / step : proxy->getZoom() * step;
        proxy->zoom(zoom, QPointF(endPosition));
    }
}

QCursor PDFDrawWidget::createZoomCursor(bool zoomIn)
{
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);

    {
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);

        const QPointF center(12.0, 12.0);
        const qreal radius = 8.0;

        // White outline under the black drawing, so the cursor is visible on dark and light areas
        for (int pass = 0; pass < 2; ++pass)
        {
            const bool isOutline = pass == 0;
            QPen pen(isOutline ? Qt::white : Qt::black, isOutline ? 4.0 : 2.0);
            pen.setCapStyle(Qt::RoundCap);
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);

            painter.drawEllipse(center, radius, radius);
            painter.drawLine(QPointF(18.0, 18.0), QPointF(27.0, 27.0));
            painter.drawLine(QPointF(8.0, 12.0), QPointF(16.0, 12.0));
            if (zoomIn)
            {
                painter.drawLine(QPointF(12.0, 8.0), QPointF(12.0, 16.0));
            }
        }
    }

    return QCursor(pixmap, 12, 12);
}

void PDFDrawWidget::setSmoothWheelScrolling(bool enabled)
{
    m_smoothWheelScrolling = enabled;
    if (!m_smoothWheelScrolling)
    {
        m_wheelScrollTimer.stop();
        m_wheelScrollPendingOffset = QPointF(0.0, 0.0);
    }
}

void PDFDrawWidget::setWheelScrollSpeed(int horizontalPercent, int verticalPercent)
{
    m_horizontalWheelScrollSpeed = qMax(PDFReal(0.01), PDFReal(horizontalPercent) / PDFReal(100.0));
    m_verticalWheelScrollSpeed = qMax(PDFReal(0.01), PDFReal(verticalPercent) / PDFReal(100.0));
}

std::vector<PDFInteger> PDFDrawWidget::getCurrentPages() const
{
    return this->m_widget->getDrawWidgetProxy()->getPagesIntersectingRect(this->rect());
}

QSize PDFDrawWidget::minimumSizeHint() const
{
    return QSize(200, 200);
}

bool PDFDrawWidget::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride)
    {
        return processEvent<QKeyEvent, &IDrawWidgetInputInterface::shortcutOverrideEvent>(static_cast<QKeyEvent*>(event));
    }

    return BaseClass::event(event);
}

void PDFDrawWidget::performMouseOperation(QPoint currentMousePosition)
{
    switch (m_mouseOperation)
    {
        case MouseOperation::None:
            // No operation performed
            break;

        case MouseOperation::Translate:
        {
            QPoint difference = currentMousePosition - m_lastMousePosition;
            m_widget->getDrawWidgetProxy()->scrollByPixels(difference);
            m_lastMousePosition = currentMousePosition;
            break;
        }

        case MouseOperation::AutoScroll:
        {
            m_lastMousePosition = currentMousePosition;
            onAutoScrollTimeout();
            break;
        }

        case MouseOperation::ZoomRectangle:
            // Rectangle is updated in the mouse move event
            break;

        default:
            Q_ASSERT(false);
    }
}

template<typename Event, void (IDrawWidgetInputInterface::* Function)(QWidget*, Event*)>
bool PDFDrawWidget::processEvent(Event* event)
{
    QString tooltip;
    for (IDrawWidgetInputInterface* inputInterface : m_widget->getInputInterfaces())
    {
        (inputInterface->*Function)(this, event);

        // Update tooltip
        if (tooltip.isEmpty())
        {
            tooltip = inputInterface->getTooltip();
        }

        // If event is accepted, then update cursor/tooltip and return
        if (event->isAccepted())
        {
            this->setToolTip(tooltip);
            this->updateCursor();
            return true;
        }
    }
    this->setToolTip(tooltip);

    return false;
}

void PDFDrawWidget::keyPressEvent(QKeyEvent* event)
{
    event->ignore();

    if (processEvent<QKeyEvent, &IDrawWidgetInputInterface::keyPressEvent>(event))
    {
        return;
    }

    // Holding the Space key pans the view temporarily
    if (event->key() == Qt::Key_Space && event->modifiers() == Qt::NoModifier)
    {
        if (!event->isAutoRepeat())
        {
            m_isSpacePanActive = true;
            setToolTip(QString());
        }

        updateCursor();
        event->accept();
        return;
    }

    // Vertical navigation
    QScrollBar* verticalScrollbar = m_widget->getVerticalScrollbar();
    if (verticalScrollbar->isVisible())
    {
        constexpr std::pair<QKeySequence::StandardKey, PDFDrawWidgetProxy::Operation> keyToOperations[] =
        {
            { QKeySequence::MoveToStartOfDocument, PDFDrawWidgetProxy::NavigateDocumentStart },
            { QKeySequence::MoveToEndOfDocument, PDFDrawWidgetProxy::NavigateDocumentEnd },
            { QKeySequence::MoveToNextPage, PDFDrawWidgetProxy::NavigateNextPage },
            { QKeySequence::MoveToPreviousPage, PDFDrawWidgetProxy::NavigatePreviousPage },
            { QKeySequence::MoveToNextLine, PDFDrawWidgetProxy::NavigateNextStep },
            { QKeySequence::MoveToPreviousLine, PDFDrawWidgetProxy::NavigatePreviousStep }
        };

        for (const std::pair<QKeySequence::StandardKey, PDFDrawWidgetProxy::Operation>& keyToOperation : keyToOperations)
        {
            if (event->matches(keyToOperation.first))
            {
                m_widget->getDrawWidgetProxy()->performOperation(keyToOperation.second);
                event->accept();
            }
        }
    }

    updateCursor();
}

void PDFDrawWidget::keyReleaseEvent(QKeyEvent* event)
{
    event->ignore();

    if (m_isSpacePanActive && event->key() == Qt::Key_Space && !event->isAutoRepeat())
    {
        // A drag started with the Space key continues until the mouse button is released
        m_isSpacePanActive = false;
        updateCursor();
        event->accept();
        return;
    }

    if (processEvent<QKeyEvent, &IDrawWidgetInputInterface::keyReleaseEvent>(event))
    {
        return;
    }

    // Zoom cursor follows the Alt / Ctrl modifiers
    updateCursor();
    event->accept();
}

void PDFDrawWidget::mousePressEvent(QMouseEvent* event)
{
    event->ignore();

    if (m_isExclusiveMouseOperation)
    {
        // Another button during the pan / zoom is ignored
        event->accept();
        return;
    }

    if (isNavigationModeActive() && beginNavigationMouseOperation(event))
    {
        updateCursor();
        event->accept();
        return;
    }

    if (processEvent<QMouseEvent, &IDrawWidgetInputInterface::mousePressEvent>(event))
    {
        return;
    }

    if (event->button() == Qt::LeftButton)
    {
        m_mouseOperation = MouseOperation::Translate;
        m_lastMousePosition = event->pos();
    }

    if (event->button() == Qt::MiddleButton)
    {
        if (m_mouseOperation == MouseOperation::AutoScroll)
        {
            m_mouseOperation = MouseOperation::None;
            m_autoScrollTimer.stop();
            m_autoScrollLastElapsedTimer.restart();
            m_autoScrollOffset = QPointF(0.0, 0.0);
        }
        else
        {
            // Dragging with the middle button pans the view, a click (without
            // a movement) starts the automatic scrolling, see mouseReleaseEvent
            m_mouseOperation = MouseOperation::Translate;
            m_isExclusiveMouseOperation = true;
            m_exclusiveMouseButton = Qt::MiddleButton;
            m_mousePressPosition = event->pos();
            m_lastMousePosition = event->pos();
        }
    }

    updateCursor();
    event->accept();
}

void PDFDrawWidget::mouseDoubleClickEvent(QMouseEvent* event)
{
    event->ignore();

    if (m_isExclusiveMouseOperation || isNavigationModeActive())
    {
        // Second click of the pan / zoom tool is handled as a normal click
        if (!m_isExclusiveMouseOperation)
        {
            beginNavigationMouseOperation(event);
        }

        updateCursor();
        event->accept();
        return;
    }

    if (processEvent<QMouseEvent, &IDrawWidgetInputInterface::mouseDoubleClickEvent>(event))
    {
        return;
    }
}

void PDFDrawWidget::mouseReleaseEvent(QMouseEvent* event)
{
    event->ignore();

    if (m_isExclusiveMouseOperation)
    {
        if (event->button() == m_exclusiveMouseButton)
        {
            const MouseOperation operation = m_mouseOperation;
            m_isExclusiveMouseOperation = false;
            m_mouseOperation = MouseOperation::None;

            if (operation == MouseOperation::ZoomRectangle)
            {
                if (m_zoomRubberBand)
                {
                    m_zoomRubberBand->hide();
                }
                performZoomTool(m_mousePressPosition, event->pos(), event->modifiers());
            }
            else
            {
                QPoint difference = event->pos() - m_lastMousePosition;
                m_widget->getDrawWidgetProxy()->scrollByPixels(difference);

                const bool isClick = (event->pos() - m_mousePressPosition).manhattanLength() < QApplication::startDragDistance();
                if (m_exclusiveMouseButton == Qt::MiddleButton && isClick)
                {
                    startAutoScroll(event->pos());
                }
            }

            m_exclusiveMouseButton = Qt::NoButton;
        }

        updateCursor();
        event->accept();
        return;
    }

    if (isNavigationModeActive())
    {
        updateCursor();
        event->accept();
        return;
    }

    if (processEvent<QMouseEvent, &IDrawWidgetInputInterface::mouseReleaseEvent>(event))
    {
        return;
    }

    performMouseOperation(event->pos());

    switch (m_mouseOperation)
    {
        case MouseOperation::None:
            break;

        case MouseOperation::Translate:
        {
            if (event->button() != Qt::MiddleButton)
            {
                m_mouseOperation = MouseOperation::None;
            }
            break;
        }

        case MouseOperation::AutoScroll:
            break;

        default:
            Q_ASSERT(false);
            break;
    }

    updateCursor();
    event->accept();
}

void PDFDrawWidget::mouseMoveEvent(QMouseEvent* event)
{
    event->ignore();

    if (m_isExclusiveMouseOperation)
    {
        if (m_mouseOperation == MouseOperation::ZoomRectangle)
        {
            if (!m_zoomRubberBand)
            {
                m_zoomRubberBand = new QRubberBand(QRubberBand::Rectangle, this);
            }

            const QRect rectangle = QRect(m_mousePressPosition, event->pos()).normalized();
            m_zoomRubberBand->setGeometry(rectangle);
            m_zoomRubberBand->setVisible((event->pos() - m_mousePressPosition).manhattanLength() >= QApplication::startDragDistance());
        }
        else
        {
            performMouseOperation(event->pos());
        }

        updateCursor();
        event->accept();
        return;
    }

    if (isNavigationModeActive())
    {
        // Annotations and forms are not highlighted under the cursor
        setToolTip(QString());
        updateCursor();
        event->accept();
        return;
    }

    if (processEvent<QMouseEvent, &IDrawWidgetInputInterface::mouseMoveEvent>(event))
    {
        return;
    }

    performMouseOperation(event->pos());
    updateCursor();
    event->accept();
}

void PDFDrawWidget::dragEnterEvent(QDragEnterEvent* event)
{
    event->ignore();

    PDFWidgetAnnotationManager* annotationManager = m_widget->getAnnotationManager();
    if (annotationManager && annotationManager->canAcceptAnnotationDrag(event->mimeData()))
    {
        const Qt::DropAction action = event->modifiers().testFlag(Qt::ControlModifier) ? Qt::CopyAction : Qt::MoveAction;
        event->setDropAction(action);
        event->accept();
    }
}

void PDFDrawWidget::dragMoveEvent(QDragMoveEvent* event)
{
    event->ignore();

    PDFWidgetAnnotationManager* annotationManager = m_widget->getAnnotationManager();
    if (annotationManager && annotationManager->canAcceptAnnotationDrag(event->mimeData()))
    {
        const Qt::DropAction action = event->modifiers().testFlag(Qt::ControlModifier) ? Qt::CopyAction : Qt::MoveAction;
        event->setDropAction(action);
        event->accept();

        // Snapping is disabled by Shift (Ctrl copies the annotations)
        annotationManager->updateAnnotationDropFeedback(event->mimeData(), event->position().toPoint(), !event->modifiers().testFlag(Qt::ShiftModifier));
    }
}

void PDFDrawWidget::dragLeaveEvent(QDragLeaveEvent* event)
{
    if (PDFWidgetAnnotationManager* annotationManager = m_widget->getAnnotationManager())
    {
        annotationManager->clearAnnotationDropFeedback();
    }

    event->accept();
}

void PDFDrawWidget::dropEvent(QDropEvent* event)
{
    event->ignore();

    PDFWidgetAnnotationManager* annotationManager = m_widget->getAnnotationManager();
    if (annotationManager && annotationManager->canAcceptAnnotationDrag(event->mimeData()))
    {
        const Qt::DropAction action = event->modifiers().testFlag(Qt::ControlModifier) ? Qt::CopyAction : Qt::MoveAction;
        if (annotationManager->handleAnnotationDrop(event->mimeData(), event->position().toPoint(), action, !event->modifiers().testFlag(Qt::ShiftModifier)))
        {
            event->setDropAction(action);
            event->accept();
        }
    }
}

void PDFDrawWidget::updateCursor()
{
    std::optional<QCursor> cursor;

    if (m_isExclusiveMouseOperation)
    {
        cursor = m_mouseOperation == MouseOperation::ZoomRectangle ? createZoomCursor(true) : QCursor(Qt::ClosedHandCursor);
    }
    else if (m_isSpacePanActive || m_interactionMode == PDFInteractionMode::Pan)
    {
        cursor = QCursor(Qt::OpenHandCursor);
    }
    else if (m_interactionMode == PDFInteractionMode::Zoom)
    {
        const Qt::KeyboardModifiers modifiers = QApplication::queryKeyboardModifiers();
        cursor = createZoomCursor(!modifiers.testFlag(Qt::AltModifier) && !modifiers.testFlag(Qt::ControlModifier));
    }
    else
    {
        for (IDrawWidgetInputInterface* inputInterface : m_widget->getInputInterfaces())
        {
            cursor = inputInterface->getCursor();

            if (cursor)
            {
                // We have found cursor
                break;
            }
        }
    }

    if (!cursor)
    {
        switch (m_mouseOperation)
        {
            case MouseOperation::None:
                cursor = QCursor(Qt::OpenHandCursor);
                break;

            case MouseOperation::Translate:
                cursor = QCursor(Qt::ClosedHandCursor);
                break;

            case MouseOperation::AutoScroll:
            case MouseOperation::ZoomRectangle:
                cursor = QCursor(Qt::SizeAllCursor);
                break;

            default:
                Q_ASSERT(false);
                break;
        }
    }

    if (cursor)
    {
        this->setCursor(*cursor);
    }
    else
    {
        this->unsetCursor();
    }
}

void PDFDrawWidget::onAutoScrollTimeout()
{
    if (m_mouseOperation != MouseOperation::AutoScroll)
    {
        return;
    }

    QPointF offset = m_autoScrollMousePosition - m_lastMousePosition;
    QPointF scrollOffset = m_autoScrollOffset;

    qreal secondsElapsed = qreal(m_autoScrollLastElapsedTimer.nsecsElapsed()) * 0.000000001;
    m_autoScrollLastElapsedTimer.restart();
    scrollOffset += offset * secondsElapsed;

    int scrollX = qFloor(scrollOffset.x());
    int scrollY = qFloor(scrollOffset.y());

    scrollOffset -= QPointF(scrollX, scrollY);
    m_autoScrollOffset = scrollOffset;

    PDFDrawWidgetProxy* proxy = m_widget->getDrawWidgetProxy();
    proxy->scrollByPixels(QPoint(scrollX, scrollY));
}

void PDFDrawWidget::onWheelScrollTimeout()
{
    if (m_wheelScrollPendingOffset.isNull())
    {
        m_wheelScrollTimer.stop();
        return;
    }

    QPointF stepOffset = m_wheelScrollPendingOffset * 0.35;
    int stepX = qRound(stepOffset.x());
    int stepY = qRound(stepOffset.y());

    if (stepX == 0 && !qFuzzyIsNull(m_wheelScrollPendingOffset.x()))
    {
        stepX = (m_wheelScrollPendingOffset.x() > 0.0) ? 1 : -1;
    }
    if (stepY == 0 && !qFuzzyIsNull(m_wheelScrollPendingOffset.y()))
    {
        stepY = (m_wheelScrollPendingOffset.y() > 0.0) ? 1 : -1;
    }

    PDFDrawWidgetProxy* proxy = m_widget->getDrawWidgetProxy();
    const QPoint scrollStep(stepX, stepY);
    const QPoint appliedOffset = proxy->scrollByPixels(scrollStep);

    if (appliedOffset.y() == 0 && scrollStep.y() != 0 && proxy->isBlockMode())
    {
        // We must move to another block (we are in block mode)
        const bool up = scrollStep.y() > 0;

        QScrollBar* verticalScrollbar = m_widget->getVerticalScrollbar();
        const int newValue = verticalScrollbar->value() + (up ? -1 : 1);

        if (newValue >= verticalScrollbar->minimum() && newValue <= verticalScrollbar->maximum())
        {
            verticalScrollbar->setValue(newValue);
            proxy->scrollByPixels(QPoint(0, up ? std::numeric_limits<int>::min() : std::numeric_limits<int>::max()));
        }
    }

    if (appliedOffset.x() == 0 && scrollStep.x() != 0)
    {
        m_wheelScrollPendingOffset.setX(0.0);
    }
    else
    {
        m_wheelScrollPendingOffset.setX(m_wheelScrollPendingOffset.x() - appliedOffset.x());
    }

    if (appliedOffset.y() == 0 && scrollStep.y() != 0)
    {
        m_wheelScrollPendingOffset.setY(0.0);
    }
    else
    {
        m_wheelScrollPendingOffset.setY(m_wheelScrollPendingOffset.y() - appliedOffset.y());
    }

    if (qAbs(m_wheelScrollPendingOffset.x()) < 0.5)
    {
        m_wheelScrollPendingOffset.setX(0.0);
    }
    if (qAbs(m_wheelScrollPendingOffset.y()) < 0.5)
    {
        m_wheelScrollPendingOffset.setY(0.0);
    }

    if (m_wheelScrollPendingOffset.isNull())
    {
        m_wheelScrollTimer.stop();
    }
}

void PDFDrawWidget::wheelEvent(QWheelEvent* event)
{
    event->ignore();

    if (processEvent<QWheelEvent, &IDrawWidgetInputInterface::wheelEvent>(event))
    {
        return;
    }

    Qt::KeyboardModifiers keyboardModifiers = QApplication::keyboardModifiers();
    const bool shiftModifier = keyboardModifiers.testFlag(Qt::ShiftModifier);
    const bool controlModifier = keyboardModifiers.testFlag(Qt::ControlModifier);

    PDFDrawWidgetProxy* proxy = m_widget->getDrawWidgetProxy();

    // The plain wheel either zooms or scrolls, Ctrl + wheel performs the other action.
    // In the block mode (single page or two pages layout) the whole pages are displayed,
    // so the wheel zooms there in the mode ZoomInSinglePageLayout. Shift + wheel always
    // scrolls horizontally.
    bool wheelZooms = false;
    switch (m_wheelMode)
    {
        case PDFWheelMode::Scroll:
            wheelZooms = false;
            break;

        case PDFWheelMode::Zoom:
            wheelZooms = true;
            break;

        case PDFWheelMode::ZoomInSinglePageLayout:
            wheelZooms = proxy->isBlockMode();
            break;
    }

    const bool zoomByWheel = wheelZooms ? (!controlModifier && !shiftModifier) : controlModifier;

    if (zoomByWheel)
    {
        // Zoom in/Zoom out
        const int angleDeltaY = event->angleDelta().y();
        const PDFReal zoom = m_widget->getDrawWidgetProxy()->getZoom();
        const PDFReal zoomStep = std::pow(PDFDrawWidgetProxy::ZOOM_STEP, static_cast<PDFReal>(angleDeltaY) / static_cast<PDFReal>(QWheelEvent::DefaultDeltasPerStep));
        const PDFReal newZoom = zoom * zoomStep;
        proxy->zoom(newZoom, event->position());
    }
    else
    {
        // Move Up/Down. Angle is negative, if wheel is scrolled down. First we try to scroll by pixel delta.
        // Otherwise we compute scroll using angle.
        QPoint scrollByPixels = event->pixelDelta();
        if (!scrollByPixels.isNull() && shiftModifier)
        {
            if (scrollByPixels.x() == 0)
            {
                scrollByPixels.setX(scrollByPixels.y());
            }
            scrollByPixels.setY(0);
        }

        if (scrollByPixels.isNull())
        {
            QPoint angleDelta = event->angleDelta();
            if (shiftModifier)
            {
                if (angleDelta.x() == 0)
                {
                    angleDelta.setX(angleDelta.y());
                }
                angleDelta.setY(0);
            }

            int stepVertical = 0;
            int stepHorizontal = 0;

            if (proxy->isBlockMode())
            {
                // In block mode, we must calculate pixel offsets differently - scrollbars corresponds to indices of blocks,
                // not to the pixels.
                QRect boundingBox = proxy->getPagesIntersectingRectBoundingBox(this->rect());

                if (boundingBox.isEmpty())
                {
                    // This occurs, when we have not opened a document
                    boundingBox = this->rect();
                }

                stepVertical = shiftModifier ? qMax(boundingBox.height(), 1) : qMax(boundingBox.height() / 10, 1);
                stepHorizontal = shiftModifier ? qMax(boundingBox.width(), 1) : qMax(boundingBox.width() / 10, 1);
            }
            else
            {
                stepVertical = shiftModifier ? m_widget->getVerticalScrollbar()->pageStep() : m_widget->getVerticalScrollbar()->singleStep();
                stepHorizontal = shiftModifier ? m_widget->getHorizontalScrollbar()->pageStep() : m_widget->getHorizontalScrollbar()->singleStep();
            }

            const int scrollVertical = stepVertical * static_cast<PDFReal>(angleDelta.y()) / static_cast<PDFReal>(QWheelEvent::DefaultDeltasPerStep);
            const int scrollHorizontal = stepHorizontal * static_cast<PDFReal>(angleDelta.x()) / static_cast<PDFReal>(QWheelEvent::DefaultDeltasPerStep);

            scrollByPixels = QPoint(scrollHorizontal, scrollVertical);
        }

        scrollByPixels.setX(qRound(static_cast<PDFReal>(scrollByPixels.x()) * m_horizontalWheelScrollSpeed));
        scrollByPixels.setY(qRound(static_cast<PDFReal>(scrollByPixels.y()) * m_verticalWheelScrollSpeed));

        if (m_smoothWheelScrolling)
        {
            m_wheelScrollPendingOffset += QPointF(scrollByPixels);
            if (!m_wheelScrollTimer.isActive())
            {
                m_wheelScrollTimer.setInterval(10);
                m_wheelScrollTimer.start();
            }
            onWheelScrollTimeout();
        }
        else
        {
            QPoint offset = proxy->scrollByPixels(scrollByPixels);

            if (offset.y() == 0 && scrollByPixels.y() != 0 && proxy->isBlockMode())
            {
                // We must move to another block (we are in block mode)
                bool up = scrollByPixels.y() > 0;

                QScrollBar* verticalScrollbar = m_widget->getVerticalScrollbar();
                const int newValue = verticalScrollbar->value() + (up ? -1 : 1);

                if (newValue >= verticalScrollbar->minimum() && newValue <= verticalScrollbar->maximum())
                {
                    verticalScrollbar->setValue(newValue);
                    proxy->scrollByPixels(QPoint(0, up ? std::numeric_limits<int>::min() : std::numeric_limits<int>::max()));
                }
            }
        }
    }

    event->accept();
}

void PDFDrawWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    RendererEngine rendererEngine = getPDFWidget()->getDrawWidgetProxy()->getRendererEngine();
    switch (rendererEngine)
    {
        case RendererEngine::Blend2D_MultiThread:
        case RendererEngine::Blend2D_SingleThread:
        {
            QRect rect = this->rect();

            qreal devicePixelRatio = devicePixelRatioF();
            m_blend2DframeBuffer.setDevicePixelRatio(devicePixelRatio);

            qreal dpmX = logicalDpiX() / 0.0254;
            qreal dpmY = logicalDpiY() / 0.0254;
            m_blend2DframeBuffer.setDotsPerMeterX(qCeil(dpmX));
            m_blend2DframeBuffer.setDotsPerMeterY(qCeil(dpmY));

            QSize requiredSize = rect.size() * devicePixelRatio;
            if (m_blend2DframeBuffer.size() != requiredSize)
            {
                m_blend2DframeBuffer = QImage(requiredSize, QImage::Format_ARGB32_Premultiplied);
            }

            const bool multithreaded = rendererEngine == RendererEngine::Blend2D_MultiThread;
            PDFBLPaintDevice blPaintDevice(m_blend2DframeBuffer, multithreaded);
            QPainter blPainter;

            if (blPainter.begin(&blPaintDevice))
            {
                getPDFWidget()->getDrawWidgetProxy()->draw(&blPainter, rect);
                blPainter.end();
            }

            QPainter painter(this);
            painter.drawImage(QPoint(0, 0), m_blend2DframeBuffer);
            break;
        }

        case RendererEngine::QPainter:
        {
            QPainter painter(this);
            getPDFWidget()->getDrawWidgetProxy()->draw(&painter, this->rect());
            m_blend2DframeBuffer = QImage();
            break;
        }

        default:
            Q_ASSERT(false);
            break;
    }
}

void PDFDrawWidget::resizeEvent(QResizeEvent* event)
{
    BaseClass::resizeEvent(event);

    getPDFWidget()->getDrawWidgetProxy()->update();
}

}   // namespace pdf
