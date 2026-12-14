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

#ifndef PDFDRAWWIDGET_H
#define PDFDRAWWIDGET_H

#include "pdfsignaturehandler.h"
#include "pdfwidgetsglobal.h"
#include "pdfglobal.h"
#include "pdfrenderer.h"

#include <QWidget>
#include <QScrollBar>
#include <QTimer>
#include <QElapsedTimer>

class QRubberBand;

namespace pdf
{
class PDFDocument;
class PDFCMSManager;
class PDFToolManager;
class PDFDrawWidget;
class PDFWidgetFormManager;
class PDFDrawWidgetProxy;
class PDFModifiedDocument;
class PDFWidgetAnnotationManager;
class IDrawWidgetInputInterface;
class PDFPageContentScene;

class IDrawWidget
{
public:
    virtual ~IDrawWidget() = default;

    virtual QWidget* getWidget() = 0;

    /// Returns page indices, which are currently displayed in the widget
    virtual std::vector<PDFInteger> getCurrentPages() const = 0;

    /// Runs event on this widget
    virtual bool doEvent(QEvent* event) = 0;
};

/// Action of the plain mouse wheel in the page view
enum class PDFWheelMode
{
    Scroll,                 ///< Wheel scrolls, Ctrl + wheel zooms
    Zoom,                   ///< Wheel zooms around the cursor, Ctrl + wheel scrolls (as in CAD applications)
    ZoomInSinglePageLayout  ///< Wheel zooms in the page layouts showing whole pages (single page, two pages),
                            ///< and scrolls in the continuous (scrolling) layouts
};

/// Action of the left mouse button in the page view, when no tool is active.
/// The view can be always panned temporarily by holding the Space key or by
/// dragging with the middle mouse button.
enum class PDFInteractionMode
{
    Select, ///< Annotations (markups), form fields and links are selected and edited
    Pan,    ///< The left mouse button pans the view, annotations and form fields are not changed
    Zoom    ///< Click zooms in, Alt / Ctrl + click zooms out, drag zooms to the dragged rectangle
};

class PDF4QTLIBWIDGETSSHARED_EXPORT PDFWidget : public QWidget
{
    Q_OBJECT

private:
    using BaseClass = QWidget;

public:
    /// Constructs new PDFWidget.
    /// \param cmsManager Color management system manager
    /// \param engine Rendering engine type
    explicit PDFWidget(const PDFCMSManager* cmsManager, RendererEngine engine, QWidget* parent);
    virtual ~PDFWidget() override;

    virtual bool focusNextPrevChild(bool next) override;

    using PageRenderingErrors = std::map<PDFInteger, QList<PDFRenderError>>;

    /// Sets the document to be viewed in this widget. Document can be nullptr,
    /// in that case, widget contents are cleared. Optional content activity can be nullptr,
    /// if this occurs, no content is suppressed.
    /// \param document Document
    void setDocument(const PDFModifiedDocument& document, std::vector<PDFSignatureVerificationResult> signatureVerificationResult);

    /// Update rendering engine according the settings
    /// \param engine Engine type
    void updateRenderer(RendererEngine engine);

    /// Updates cache limits
    /// \param compiledPageCacheLimit Compiled page cache limit [bytes]
    /// \param thumbnailsCacheLimit Thumbnail image cache limit [kB]
    /// \param fontCacheLimit Font cache limit [-]
    /// \param instancedFontCacheLimit Instanced font cache limit [-]
    void updateCacheLimits(qsizetype compiledPageCacheLimit, int thumbnailsCacheLimit, int fontCacheLimit, int instancedFontCacheLimit);

    /// Enables/disables smooth scrolling animation for mouse wheel input.
    /// When enabled, wheel deltas are applied gradually over time.
    /// \param enabled True to enable smooth wheel scrolling, false for immediate scrolling
    void setSmoothWheelScrolling(bool enabled);

    /// Sets the action of the plain mouse wheel. Ctrl + wheel always performs
    /// the other action (zoom or scroll), Shift + wheel scrolls horizontally.
    /// \param mode Wheel mode
    void setWheelMode(PDFWheelMode mode);

    /// Sets the action of the left mouse button (when no tool is active)
    /// \param mode Interaction mode
    void setInteractionMode(PDFInteractionMode mode);

    /// Returns the action of the left mouse button (when no tool is active)
    PDFInteractionMode getInteractionMode() const;

    /// Sets mouse wheel scrolling speed multipliers in percent.
    /// The value 100 means default speed, values above 100 increase speed,
    /// and values below 100 decrease speed.
    /// \param horizontalPercent Horizontal wheel scrolling speed in percent
    /// \param verticalPercent Vertical wheel scrolling speed in percent
    void setWheelScrollSpeed(int horizontalPercent, int verticalPercent);

    const PDFCMSManager* getCMSManager() const { return m_cmsManager; }
    PDFToolManager* getToolManager() const { return m_toolManager; }
    PDFWidgetAnnotationManager* getAnnotationManager() const { return m_annotationManager; }
    IDrawWidget* getDrawWidget() const { return m_drawWidget; }
    QScrollBar* getHorizontalScrollbar() const { return m_horizontalScrollBar; }
    QScrollBar* getVerticalScrollbar() const { return m_verticalScrollBar; }
    PDFDrawWidgetProxy* getDrawWidgetProxy() const { return m_proxy; }
    const PageRenderingErrors* getPageRenderingErrors() const { return &m_pageRenderingErrors; }
    int getPageRenderingErrorCount() const;
    const std::vector<IDrawWidgetInputInterface*>& getInputInterfaces() const { return m_inputInterfaces; }

    void setToolManager(PDFToolManager* toolManager);
    void setAnnotationManager(PDFWidgetAnnotationManager* annotationManager);

    PDFWidgetFormManager* getFormManager() const;
    void setFormManager(PDFWidgetFormManager* formManager);

    void removeInputInterface(IDrawWidgetInputInterface* inputInterface);
    void addInputInterface(IDrawWidgetInputInterface* inputInterface);

    /// Returns true, if any scene is active
    bool isAnySceneActive(PDFPageContentScene* sceneToSkip) const;

signals:
    void sceneActivityChanged();
    void pageRenderingErrorsChanged(pdf::PDFInteger pageIndex, int errorsCount);

protected:
    virtual bool event(QEvent* event) override;

private:
    void onRenderingError(PDFInteger pageIndex, const QList<PDFRenderError>& errors);
    void onPageImageChanged(bool all, const std::vector<PDFInteger>& pages);
    void onSceneActiveStateChanged(bool);

    const PDFCMSManager* m_cmsManager;
    PDFToolManager* m_toolManager;
    PDFWidgetAnnotationManager* m_annotationManager;
    PDFWidgetFormManager* m_formManager;
    IDrawWidget* m_drawWidget;
    QScrollBar* m_horizontalScrollBar;
    QScrollBar* m_verticalScrollBar;
    PDFDrawWidgetProxy* m_proxy;
    PageRenderingErrors m_pageRenderingErrors;
    std::vector<IDrawWidgetInputInterface*> m_inputInterfaces;
    std::vector<PDFPageContentScene*> m_scenes;
    RendererEngine m_rendererEngine;
};

class PDFDrawWidget : public QWidget, public IDrawWidget
{
    Q_OBJECT

private:
    using BaseClass = QWidget;

public:
    explicit PDFDrawWidget(PDFWidget* widget, QWidget* parent);
    virtual ~PDFDrawWidget() override = default;

    /// Enables/disables smooth scrolling animation for mouse wheel input.
    /// \param enabled True to enable smooth wheel scrolling, false for immediate scrolling
    void setSmoothWheelScrolling(bool enabled);

    /// Sets the action of the plain mouse wheel. Ctrl + wheel always performs
    /// the other action (zoom or scroll), Shift + wheel scrolls horizontally.
    /// \param mode Wheel mode
    void setWheelMode(PDFWheelMode mode);

    /// Sets the action of the left mouse button (when no tool is active)
    /// \param mode Interaction mode
    void setInteractionMode(PDFInteractionMode mode);

    /// Returns the action of the left mouse button
    PDFInteractionMode getInteractionMode() const { return m_interactionMode; }

    /// Sets mouse wheel scrolling speed multipliers in percent.
    /// The value 100 means default speed, values above 100 increase speed,
    /// and values below 100 decrease speed.
    /// \param horizontalPercent Horizontal wheel scrolling speed in percent
    /// \param verticalPercent Vertical wheel scrolling speed in percent
    void setWheelScrollSpeed(int horizontalPercent, int verticalPercent);

    /// Returns page indices, which are currently displayed in the widget
    virtual std::vector<PDFInteger> getCurrentPages() const override;

    virtual QSize minimumSizeHint() const override;
    virtual QWidget* getWidget() override { return this; }
    virtual bool doEvent(QEvent* event) override { return this->event(event); }

protected:
    virtual bool event(QEvent* event) override;
    virtual void keyPressEvent(QKeyEvent* event) override;
    virtual void keyReleaseEvent(QKeyEvent* event) override;
    virtual void mousePressEvent(QMouseEvent* event) override;
    virtual void mouseDoubleClickEvent(QMouseEvent *event) override;
    virtual void mouseReleaseEvent(QMouseEvent* event) override;
    virtual void mouseMoveEvent(QMouseEvent* event) override;
    virtual void wheelEvent(QWheelEvent* event) override;
    virtual void dragEnterEvent(QDragEnterEvent* event) override;
    virtual void dragMoveEvent(QDragMoveEvent* event) override;
    virtual void dragLeaveEvent(QDragLeaveEvent* event) override;
    virtual void dropEvent(QDropEvent* event) override;
    virtual void paintEvent(QPaintEvent* event) override;
    virtual void resizeEvent(QResizeEvent* event) override;

    PDFWidget* getPDFWidget() const { return m_widget; }

private:
    void updateCursor();
    void onAutoScrollTimeout();
    void onWheelScrollTimeout();

    template<typename Event, void(IDrawWidgetInputInterface::* Function)(QWidget*, Event*)>
    bool processEvent(Event* event);

    enum class MouseOperation
    {
        None,
        Translate,
        AutoScroll,
        ZoomRectangle
    };

    /// Returns true, if the mouse is used for the navigation only (pan or zoom),
    /// so the mouse events are not passed to the annotations, forms and tools.
    bool isNavigationModeActive() const;

    /// Starts the pan / zoom by the left mouse button in the navigation mode
    /// \returns True, if the operation was started
    bool beginNavigationMouseOperation(QMouseEvent* event);

    /// Starts the automatic scrolling (middle mouse button click)
    void startAutoScroll(QPoint position);

    /// Zooms in (or out) by a click, or zooms to the dragged rectangle
    void performZoomTool(QPoint startPosition, QPoint endPosition, Qt::KeyboardModifiers modifiers);

    /// Creates cursor of the zoom tool (magnifier with a plus or minus sign)
    static QCursor createZoomCursor(bool zoomIn);

    /// Performs the mouse operation (under the current mouse position)
    /// \param currentMousePosition Current position of the mouse
    void performMouseOperation(QPoint currentMousePosition);

    PDFWidget* m_widget;
    QPoint m_lastMousePosition;
    QPoint m_autoScrollMousePosition;
    MouseOperation m_mouseOperation;
    QTimer m_autoScrollTimer;
    QPointF m_autoScrollOffset;
    QElapsedTimer m_autoScrollLastElapsedTimer;
    QTimer m_wheelScrollTimer;
    QPointF m_wheelScrollPendingOffset;
    QImage m_blend2DframeBuffer;
    bool m_smoothWheelScrolling = true;
    PDFWheelMode m_wheelMode = PDFWheelMode::Scroll;
    PDFInteractionMode m_interactionMode = PDFInteractionMode::Select;
    bool m_isSpacePanActive = false;
    bool m_isExclusiveMouseOperation = false;
    Qt::MouseButton m_exclusiveMouseButton = Qt::NoButton;
    QPoint m_mousePressPosition;
    QRubberBand* m_zoomRubberBand = nullptr;
    PDFReal m_horizontalWheelScrollSpeed = 1.0;
    PDFReal m_verticalWheelScrollSpeed = 1.0;
};

}   // namespace pdf

#endif // PDFDRAWWIDGET_H
