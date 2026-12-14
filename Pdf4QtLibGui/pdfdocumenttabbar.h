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

#ifndef PDFDOCUMENTTABBAR_H
#define PDFDOCUMENTTABBAR_H

#include "pdfviewerglobal.h"

#include <QTabBar>

namespace pdfviewer
{

/// Tab bar of the opened documents. Tabs can be reordered by dragging,
/// closed by the close button (or by the middle mouse button) and a tab dragged
/// out of the tab bar is detached into its own window.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFDocumentTabBar : public QTabBar
{
    Q_OBJECT

private:
    using BaseClass = QTabBar;

public:
    explicit PDFDocumentTabBar(QWidget* parent);

    /// Returns true, if a tab dragged to the given position (in coordinates
    /// of the tab bar) is far enough from the tab bar to be detached.
    /// \param position Position in the tab bar coordinates
    bool isDetachPosition(QPoint position) const;

signals:
    /// Tab was dragged out of the tab bar and should be opened in its own window
    /// \param index Index of the tab
    /// \param globalPosition Position of the mouse cursor in the global coordinates
    void tabDetachRequested(int index, QPoint globalPosition);

protected:
    virtual void mousePressEvent(QMouseEvent* event) override;
    virtual void mouseMoveEvent(QMouseEvent* event) override;
    virtual void mouseReleaseEvent(QMouseEvent* event) override;

private:
    bool m_isDragging = false;
};

}   // namespace pdfviewer

#endif // PDFDOCUMENTTABBAR_H
