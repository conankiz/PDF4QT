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

#ifndef PDFANNOTATIONPROPERTIESTOOLBAR_H
#define PDFANNOTATIONPROPERTIESTOOLBAR_H

#include "pdfviewerglobal.h"
#include "pdfwidgetannotation.h"

#include <QToolBar>

#include <functional>

class QComboBox;
class QToolButton;
class QDoubleSpinBox;
class QFontComboBox;

namespace pdfviewer
{

/// Toolbar with the properties of the selected annotations (Bluebeam like): color,
/// style and width of the line, line ending (arrow), fill color, opacity and the
/// font of the text. Changes are applied to all selected annotations at once.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFAnnotationPropertiesToolBar : public QToolBar
{
    Q_OBJECT

private:
    using BaseClass = QToolBar;

public:
    explicit PDFAnnotationPropertiesToolBar(pdf::PDFWidgetAnnotationManager* annotationManager, QWidget* parent);

    /// Shows the properties of the selected annotation
    void updateFromSelection();

    /// Returns the line style shown in the given item of the line style combo box
    static pdf::PDFWidgetAnnotationManager::LineStyle getLineStyle(int index);

    /// Creates the icon with a sample of the line style
    static QIcon createLineStyleIcon(pdf::PDFWidgetAnnotationManager::LineStyle style, const QSize& size);

    /// Creates the icon of a color (invalid color is shown as 'no color')
    static QIcon createColorIcon(const QColor& color, const QSize& size);

private:
    using ColorCallback = std::function<void(const QColor&)>;

    QToolButton* createColorButton(const QString& objectName, const QString& toolTip, bool allowNoColor, ColorCallback callback);
    void setButtonColor(QToolButton* button, const QColor& color);

    void onLineStyleChanged(int index);
    void onLineWidthChanged(double width);
    void onLineEndingChanged(int index);
    void onOpacityChanged(double opacity);
    void onFontChanged(const QFont& font);
    void onFontSizeChanged(double size);

    pdf::PDFWidgetAnnotationManager* m_annotationManager;
    QToolButton* m_lineColorButton;
    QComboBox* m_lineStyleComboBox;
    QDoubleSpinBox* m_lineWidthSpinBox;
    QComboBox* m_lineEndingComboBox;
    QToolButton* m_fillColorButton;
    QDoubleSpinBox* m_opacitySpinBox;
    QFontComboBox* m_fontComboBox;
    QDoubleSpinBox* m_fontSizeSpinBox;
    QToolButton* m_textColorButton;
    bool m_isUpdating;
};

}   // namespace pdfviewer

#endif // PDFANNOTATIONPROPERTIESTOOLBAR_H
