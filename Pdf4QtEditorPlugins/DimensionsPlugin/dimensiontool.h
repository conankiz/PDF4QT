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

#ifndef DIMENSIONTOOL_H
#define DIMENSIONTOOL_H

#include "dimensionunits.h"

#include "pdfwidgettool.h"

#include <QAction>
#include <QPolygonF>

class Dimension
{
public:

    enum Type
    {
        Linear,
        Perimeter,
        Area,
        Angular,
        Polylength, ///< Length of an open polyline (sum of its segments)
        Count,      ///< Count of picked marks, the polygon contains the marks
        Volume      ///< Area of a closed polygon multiplied by a depth
    };

    inline explicit Dimension() = default;
    inline explicit Dimension(Type type, pdf::PDFInteger pageIndex, pdf::PDFReal measuredValue, std::vector<QPointF> polygon) :
        m_type(type),
        m_pageIndex(pageIndex),
        m_measuredValue(measuredValue),
        m_polygon(qMove(polygon))
    {

    }

    Type getType() const { return m_type; }
    pdf::PDFInteger getPageIndex() const { return m_pageIndex; }
    pdf::PDFReal getMeasuredValue() const { return m_measuredValue; }
    const std::vector<QPointF>& getPolygon() const { return m_polygon; }

    /// Returns the scale, which is prescribed for this dimension by the document
    /// itself. It is set only for the dimensions measured inside a viewport, which
    /// defines its own measure - such a dimension must not be affected by the scale
    /// selected by the user. An invalid scale means, that the scale currently
    /// selected in the plugin applies.
    const DimensionScale& getScale() const { return m_scale; }
    void setScale(DimensionScale scale) { m_scale = qMove(scale); }

    /// Returns the depth of a volume measurement. The depth is a real world
    /// length (the scale is not applied to it) in the default user space units.
    pdf::PDFReal getDepth() const { return m_depth; }
    void setDepth(pdf::PDFReal depth) { m_depth = depth; }

    /// Returns true, if the dimension is defined by an open sequence of points,
    /// which is finished explicitly by the user (Enter key or double click)
    static bool isOpenEndedType(Type type) { return type == Polylength || type == Count; }

    /// Maximal distance [pt] of the closing point of a polygon from its first point
    static constexpr pdf::PDFReal CLOSING_POINT_TOLERANCE = 0.01;

    /// Returns true, if definition fo given type is complete
    static bool isComplete(Type type, const std::vector<QPointF>& polygon);

private:
    Type m_type = Linear;
    pdf::PDFInteger m_pageIndex = -1;
    pdf::PDFReal m_measuredValue = 0.0;
    std::vector<QPointF> m_polygon;
    DimensionScale m_scale;
    pdf::PDFReal m_depth = 0.0;
};

class DimensionTool : public pdf::PDFWidgetTool
{
    Q_OBJECT

private:
    using BaseClass = pdf::PDFWidgetTool;

public:

    enum Style
    {
        LinearHorizontal,
        LinearVertical,
        Linear,
        Polylength, ///< Open polyline, finished by Enter or double click
        Perimeter,
        RectanglePerimeter,
        Area,
        RectangleArea,
        Volume,     ///< Area multiplied by a depth entered by the user
        Angle,
        Count,      ///< Counts picked marks, finished by Enter or double click
        Calibrate,  ///< Picks a line of a known real length to calibrate the scale
        LastStyle
    };


    explicit DimensionTool(Style style, pdf::PDFDrawWidgetProxy* proxy, QAction* action, QObject* parent);

    void drawPage(QPainter* painter,
                  pdf::PDFInteger pageIndex,
                  const pdf::PDFPrecompiledPage* compiledPage,
                  pdf::PDFTextLayoutGetter& layoutGetter,
                  const QTransform& pagePointToDevicePointMatrix,
                  const pdf::PDFColorConvertor& convertor,
                  QList<pdf::PDFRenderError>& errors) const override;

    virtual void keyPressEvent(QWidget* widget, QKeyEvent* event) override;
    virtual void mouseDoubleClickEvent(QWidget* widget, QMouseEvent* event) override;

signals:
    void dimensionCreated(Dimension dimension);

    /// Emitted by the calibration tool, when the user picks a line, which has
    /// a known real length. The measured length is in points, i.e. the UserUnit
    /// of the page is already applied to it, exactly as in the measured value
    /// of a dimension.
    void calibrationLinePicked(pdf::PDFReal measuredLength);

private:
    void onPointPicked(pdf::PDFInteger pageIndex, QPointF pagePoint);
    void onRectanglePicked(pdf::PDFInteger pageIndex, QRectF pageRectangle);

    /// Finishes an open ended dimension (polylength, count) from the points
    /// picked so far. Returns true, if a dimension was created.
    bool finishOpenEndedDimension();

    /// Returns true, if the dimension is a closed polygon (perimeter, area, volume)
    bool isClosedType() const;

    /// Returns true, if the last picked point closes the polygon, i.e. it lies
    /// (within a tolerance of a few pixels) at the first picked point
    bool isClosingPointPicked() const;

    QPointF adjustPagePoint(QPointF pagePoint) const;
    Dimension::Type getDimensionType() const;
    pdf::PDFReal getMeasuredValue(pdf::PDFInteger pageIndex, const std::vector<QPointF>& pickedPoints) const;

    Style m_style;
    int m_previewPointPixelSize;
    pdf::PDFPickTool* m_pickTool;
};

#endif // DIMENSIONTOOL_H
