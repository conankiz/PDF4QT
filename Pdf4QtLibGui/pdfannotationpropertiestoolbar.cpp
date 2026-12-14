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

#include "pdfannotationpropertiestoolbar.h"
#include "pdfwidgetutils.h"

#include <QMenu>
#include <QLabel>
#include <QPainter>
#include <QComboBox>
#include <QToolButton>
#include <QGridLayout>
#include <QColorDialog>
#include <QWidgetAction>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QPainterPath>
#include <QStandardItemModel>

#include <array>

#include "pdfdbgheap.h"

namespace pdfviewer
{

PDFAnnotationPropertiesToolBar::PDFAnnotationPropertiesToolBar(pdf::PDFWidgetAnnotationManager* annotationManager, QWidget* parent) :
    BaseClass(tr("Properties"), parent),
    m_annotationManager(annotationManager),
    m_lineColorButton(nullptr),
    m_lineStyleComboBox(nullptr),
    m_lineWidthSpinBox(nullptr),
    m_lineEndingComboBox(nullptr),
    m_fillColorButton(nullptr),
    m_opacitySpinBox(nullptr),
    m_fontComboBox(nullptr),
    m_fontSizeSpinBox(nullptr),
    m_textColorButton(nullptr),
    m_isUpdating(false)
{
    setObjectName("AnnotationPropertiesToolBar");

    const QSize iconSize = pdf::PDFWidgetUtils::scaleDPI(this, QSize(48, 16));

    // Line
    addWidget(new QLabel(tr("Line"), this));
    m_lineColorButton = createColorButton("lineColorButton", tr("Line color"), false, [this](const QColor& color) { m_annotationManager->setSelectedAnnotationsColor(color); });
    addWidget(m_lineColorButton);

    m_lineStyleComboBox = new QComboBox(this);
    m_lineStyleComboBox->setObjectName("lineStyleComboBox");
    m_lineStyleComboBox->setToolTip(tr("Line style"));
    m_lineStyleComboBox->setIconSize(iconSize);
    const QStringList lineStyleNames = { tr("Solid"), tr("Dashed 1"), tr("Dashed 2"), tr("Dashed 3"), tr("Dashed 4"), tr("Dashed 5"), tr("Dashed 6"), tr("Cloud") };
    for (int i = 0; i < lineStyleNames.size(); ++i)
    {
        m_lineStyleComboBox->addItem(createLineStyleIcon(getLineStyle(i), iconSize), lineStyleNames[i]);
    }
    addWidget(m_lineStyleComboBox);

    m_lineWidthSpinBox = new QDoubleSpinBox(this);
    m_lineWidthSpinBox->setObjectName("lineWidthSpinBox");
    m_lineWidthSpinBox->setToolTip(tr("Line width"));
    m_lineWidthSpinBox->setRange(0.0, 50.0);
    m_lineWidthSpinBox->setSingleStep(0.5);
    m_lineWidthSpinBox->setDecimals(2);
    m_lineWidthSpinBox->setSuffix(tr(" pt"));
    m_lineWidthSpinBox->setKeyboardTracking(false);
    addWidget(m_lineWidthSpinBox);

    m_lineEndingComboBox = new QComboBox(this);
    m_lineEndingComboBox->setObjectName("lineEndingComboBox");
    m_lineEndingComboBox->setToolTip(tr("Arrow at the end of the line (tip of the leaders of a callout)"));
    m_lineEndingComboBox->addItem(tr("None"), int(pdf::AnnotationLineEnding::None));
    m_lineEndingComboBox->addItem(tr("Open arrow"), int(pdf::AnnotationLineEnding::OpenArrow));
    m_lineEndingComboBox->addItem(tr("Closed arrow"), int(pdf::AnnotationLineEnding::ClosedArrow));
    m_lineEndingComboBox->addItem(tr("Reversed open arrow"), int(pdf::AnnotationLineEnding::ROpenArrow));
    m_lineEndingComboBox->addItem(tr("Reversed closed arrow"), int(pdf::AnnotationLineEnding::RClosedArrow));
    m_lineEndingComboBox->addItem(tr("Circle"), int(pdf::AnnotationLineEnding::Circle));
    m_lineEndingComboBox->addItem(tr("Square"), int(pdf::AnnotationLineEnding::Square));
    m_lineEndingComboBox->addItem(tr("Diamond"), int(pdf::AnnotationLineEnding::Diamond));
    m_lineEndingComboBox->addItem(tr("Butt"), int(pdf::AnnotationLineEnding::Butt));
    m_lineEndingComboBox->addItem(tr("Slash"), int(pdf::AnnotationLineEnding::Slash));
    addWidget(m_lineEndingComboBox);

    // Fill
    addSeparator();
    addWidget(new QLabel(tr("Fill"), this));
    m_fillColorButton = createColorButton("fillColorButton", tr("Fill color"), true, [this](const QColor& color) { m_annotationManager->setSelectedAnnotationsFillColor(color); });
    addWidget(m_fillColorButton);

    m_opacitySpinBox = new QDoubleSpinBox(this);
    m_opacitySpinBox->setObjectName("opacitySpinBox");
    m_opacitySpinBox->setToolTip(tr("Opacity"));
    m_opacitySpinBox->setRange(0.0, 100.0);
    m_opacitySpinBox->setSingleStep(10.0);
    m_opacitySpinBox->setDecimals(0);
    m_opacitySpinBox->setSuffix(tr(" %"));
    m_opacitySpinBox->setKeyboardTracking(false);
    addWidget(m_opacitySpinBox);

    // Text
    addSeparator();
    m_fontComboBox = new QFontComboBox(this);
    m_fontComboBox->setObjectName("fontComboBox");
    m_fontComboBox->setToolTip(tr("Font"));
    m_fontComboBox->setMaximumWidth(pdf::PDFWidgetUtils::scaleDPI_x(this, 160));
    addWidget(m_fontComboBox);

    m_fontSizeSpinBox = new QDoubleSpinBox(this);
    m_fontSizeSpinBox->setObjectName("fontSizeSpinBox");
    m_fontSizeSpinBox->setToolTip(tr("Font size"));
    m_fontSizeSpinBox->setRange(1.0, 512.0);
    m_fontSizeSpinBox->setDecimals(1);
    m_fontSizeSpinBox->setSuffix(tr(" pt"));
    m_fontSizeSpinBox->setKeyboardTracking(false);
    addWidget(m_fontSizeSpinBox);

    m_textColorButton = createColorButton("textColorButton", tr("Text color"), false, [this](const QColor& color) { m_annotationManager->setSelectedAnnotationsTextStyle(QString(), 0.0, color); });
    addWidget(m_textColorButton);

    connect(m_lineStyleComboBox, &QComboBox::currentIndexChanged, this, &PDFAnnotationPropertiesToolBar::onLineStyleChanged);
    connect(m_lineWidthSpinBox, &QDoubleSpinBox::valueChanged, this, &PDFAnnotationPropertiesToolBar::onLineWidthChanged);
    connect(m_lineEndingComboBox, &QComboBox::currentIndexChanged, this, &PDFAnnotationPropertiesToolBar::onLineEndingChanged);
    connect(m_opacitySpinBox, &QDoubleSpinBox::valueChanged, this, &PDFAnnotationPropertiesToolBar::onOpacityChanged);
    connect(m_fontComboBox, &QFontComboBox::currentFontChanged, this, &PDFAnnotationPropertiesToolBar::onFontChanged);
    connect(m_fontSizeSpinBox, &QDoubleSpinBox::valueChanged, this, &PDFAnnotationPropertiesToolBar::onFontSizeChanged);

    if (m_annotationManager)
    {
        connect(m_annotationManager, &pdf::PDFWidgetAnnotationManager::selectionChanged, this, &PDFAnnotationPropertiesToolBar::updateFromSelection);
        connect(m_annotationManager, &pdf::PDFWidgetAnnotationManager::selectedAnnotationsModified, this, &PDFAnnotationPropertiesToolBar::updateFromSelection);
    }

    updateFromSelection();
}

void PDFAnnotationPropertiesToolBar::updateFromSelection()
{
    const pdf::PDFWidgetAnnotationManager::SelectionStyle style = m_annotationManager ? m_annotationManager->getSelectionStyle() : pdf::PDFWidgetAnnotationManager::SelectionStyle();

    m_isUpdating = true;

    m_lineColorButton->setEnabled(style.isValid);
    m_lineStyleComboBox->setEnabled(style.hasBorder);
    m_lineWidthSpinBox->setEnabled(style.hasBorder);
    m_lineEndingComboBox->setEnabled(style.hasLineEnding);
    m_fillColorButton->setEnabled(style.hasFill);
    m_opacitySpinBox->setEnabled(style.isValid);
    m_fontComboBox->setEnabled(style.hasText);
    m_fontSizeSpinBox->setEnabled(style.hasText);
    m_textColorButton->setEnabled(style.hasText);

    // Cloud is offered only for the annotations, which can have a cloudy border
    const int cloudIndex = int(pdf::PDFWidgetAnnotationManager::LineStyle::Cloud);
    if (QStandardItemModel* model = qobject_cast<QStandardItemModel*>(m_lineStyleComboBox->model()))
    {
        if (QStandardItem* item = model->item(cloudIndex))
        {
            item->setEnabled(style.hasCloud);
        }
    }

    setButtonColor(m_lineColorButton, style.isValid ? style.lineColor : QColor());
    setButtonColor(m_fillColorButton, style.fillColor);
    setButtonColor(m_textColorButton, style.hasText ? style.textColor : QColor());
    m_lineStyleComboBox->setCurrentIndex(int(style.lineStyle));
    m_lineWidthSpinBox->setValue(style.width);
    m_opacitySpinBox->setValue(style.opacity * 100.0);

    const int lineEndingIndex = m_lineEndingComboBox->findData(int(style.lineEnding));
    m_lineEndingComboBox->setCurrentIndex(qMax(lineEndingIndex, 0));

    if (style.hasText)
    {
        m_fontComboBox->setCurrentFont(QFont(style.fontFamily));
        m_fontSizeSpinBox->setValue(style.fontSize);
    }
    else
    {
        m_fontSizeSpinBox->setValue(pdf::PDFFreeTextStyle().fontSize);
    }

    m_isUpdating = false;
}

pdf::PDFWidgetAnnotationManager::LineStyle PDFAnnotationPropertiesToolBar::getLineStyle(int index)
{
    using LineStyle = pdf::PDFWidgetAnnotationManager::LineStyle;
    return LineStyle(qBound(int(LineStyle::Solid), index, int(LineStyle::Cloud)));
}

QIcon PDFAnnotationPropertiesToolBar::createLineStyleIcon(pdf::PDFWidgetAnnotationManager::LineStyle style, const QSize& size)
{
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QPen pen(QColor(128, 128, 128));
    pen.setWidthF(1.5);

    const qreal y = size.height() * 0.5;
    if (style == pdf::PDFWidgetAnnotationManager::LineStyle::Cloud)
    {
        // Row of the bumps of the cloud
        const qreal radius = size.height() * 0.25;
        QPainterPath path;
        path.moveTo(1.0, y + radius * 0.5);
        for (qreal x = 1.0; x + 2.0 * radius <= size.width() - 1.0; x += 2.0 * radius)
        {
            path.arcTo(QRectF(x, y - radius * 0.5, 2.0 * radius, 2.0 * radius), 180.0, -180.0);
        }
        painter.setPen(pen);
        painter.drawPath(path);
    }
    else
    {
        const std::vector<pdf::PDFReal> dashPattern = pdf::PDFWidgetAnnotationManager::getLineStyleDashPattern(style);
        if (!dashPattern.empty())
        {
            QList<qreal> pattern;
            for (pdf::PDFReal value : dashPattern)
            {
                pattern << value / pen.widthF() * 1.5;
            }
            pen.setDashPattern(pattern);
        }
        painter.setPen(pen);
        painter.drawLine(QPointF(1.0, y), QPointF(size.width() - 1.0, y));
    }

    painter.end();
    return QIcon(pixmap);
}

QIcon PDFAnnotationPropertiesToolBar::createColorIcon(const QColor& color, const QSize& size)
{
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF rectangle = QRectF(QPointF(0, 0), size).adjusted(1.0, 1.0, -1.0, -1.0);
    painter.setPen(QPen(QColor(128, 128, 128), 1.0));

    if (color.isValid())
    {
        painter.setBrush(color);
        painter.drawRect(rectangle);
    }
    else
    {
        // No color - white square crossed by a red line
        painter.setBrush(Qt::white);
        painter.drawRect(rectangle);
        painter.setPen(QPen(Qt::red, 1.5));
        painter.drawLine(rectangle.bottomLeft(), rectangle.topRight());
    }

    painter.end();
    return QIcon(pixmap);
}

QToolButton* PDFAnnotationPropertiesToolBar::createColorButton(const QString& objectName, const QString& toolTip, bool allowNoColor, ColorCallback callback)
{
    QToolButton* button = new QToolButton(this);
    button->setObjectName(objectName);
    button->setToolTip(toolTip);
    button->setPopupMode(QToolButton::InstantPopup);

    QMenu* menu = new QMenu(button);
    menu->setObjectName(objectName + "Menu");

    // Palette of the basic colors
    QWidget* paletteWidget = new QWidget(menu);
    QGridLayout* paletteLayout = new QGridLayout(paletteWidget);
    paletteLayout->setContentsMargins(4, 4, 4, 4);
    paletteLayout->setSpacing(2);

    const std::array<QColor, 16> colors = { QColor(Qt::black), QColor(64, 64, 64), QColor(128, 128, 128), QColor(192, 192, 192),
                                            QColor(Qt::white), QColor(Qt::red), QColor(255, 128, 0), QColor(Qt::yellow),
                                            QColor(Qt::green), QColor(0, 128, 0), QColor(Qt::cyan), QColor(Qt::blue),
                                            QColor(0, 0, 128), QColor(Qt::magenta), QColor(128, 0, 128), QColor(128, 64, 0) };

    const QSize swatchSize = pdf::PDFWidgetUtils::scaleDPI(this, QSize(18, 18));
    for (size_t i = 0; i < colors.size(); ++i)
    {
        const QColor color = colors[i];
        QToolButton* colorButton = new QToolButton(paletteWidget);
        colorButton->setObjectName(QString("%1Color%2").arg(objectName).arg(color.name(QColor::HexRgb).mid(1)));
        colorButton->setAutoRaise(true);
        colorButton->setIconSize(swatchSize);
        colorButton->setIcon(createColorIcon(color, swatchSize));
        colorButton->setToolTip(color.name(QColor::HexRgb));
        paletteLayout->addWidget(colorButton, int(i / 8), int(i % 8));
        connect(colorButton, &QToolButton::clicked, this, [menu, callback, color]()
        {
            menu->close();
            callback(color);
        });
    }

    QWidgetAction* paletteAction = new QWidgetAction(menu);
    paletteAction->setDefaultWidget(paletteWidget);
    menu->addAction(paletteAction);
    menu->addSeparator();

    if (allowNoColor)
    {
        QAction* noColorAction = menu->addAction(createColorIcon(QColor(), swatchSize), tr("No Fill"));
        noColorAction->setObjectName(objectName + "NoColor");
        connect(noColorAction, &QAction::triggered, this, [callback]() { callback(QColor()); });
    }

    QAction* moreColorsAction = menu->addAction(tr("More Colors..."));
    moreColorsAction->setObjectName(objectName + "MoreColors");
    connect(moreColorsAction, &QAction::triggered, this, [this, button, toolTip, callback]()
    {
        const QColor color = QColorDialog::getColor(button->property("color").value<QColor>(), this, toolTip);
        if (color.isValid())
        {
            callback(color);
        }
    });

    button->setMenu(menu);
    return button;
}

void PDFAnnotationPropertiesToolBar::setButtonColor(QToolButton* button, const QColor& color)
{
    button->setProperty("color", color);
    button->setIcon(createColorIcon(color, pdf::PDFWidgetUtils::scaleDPI(this, QSize(18, 18))));
}

void PDFAnnotationPropertiesToolBar::onLineStyleChanged(int index)
{
    if (!m_isUpdating && m_annotationManager && index >= 0)
    {
        m_annotationManager->setSelectedAnnotationsLineStyle(getLineStyle(index));
    }
}

void PDFAnnotationPropertiesToolBar::onLineWidthChanged(double width)
{
    if (!m_isUpdating && m_annotationManager)
    {
        // The dash pattern is scaled by the width of the line, so it is
        // recreated for the new width.
        const pdf::PDFWidgetAnnotationManager::LineStyle lineStyle = getLineStyle(m_lineStyleComboBox->currentIndex());
        m_annotationManager->setSelectedAnnotationsBorderWidth(width);
        if (lineStyle != pdf::PDFWidgetAnnotationManager::LineStyle::Solid &&
            lineStyle != pdf::PDFWidgetAnnotationManager::LineStyle::Cloud)
        {
            m_annotationManager->setSelectedAnnotationsLineStyle(lineStyle);
        }
    }
}

void PDFAnnotationPropertiesToolBar::onLineEndingChanged(int index)
{
    if (!m_isUpdating && m_annotationManager && index >= 0)
    {
        m_annotationManager->setSelectedAnnotationsLineEnding(pdf::AnnotationLineEnding(m_lineEndingComboBox->itemData(index).toInt()));
    }
}

void PDFAnnotationPropertiesToolBar::onOpacityChanged(double opacity)
{
    if (!m_isUpdating && m_annotationManager)
    {
        m_annotationManager->setSelectedAnnotationsOpacity(opacity / 100.0);
    }
}

void PDFAnnotationPropertiesToolBar::onFontChanged(const QFont& font)
{
    if (!m_isUpdating && m_annotationManager)
    {
        m_annotationManager->setSelectedAnnotationsTextStyle(font.family(), 0.0, QColor());
    }
}

void PDFAnnotationPropertiesToolBar::onFontSizeChanged(double size)
{
    if (!m_isUpdating && m_annotationManager)
    {
        m_annotationManager->setSelectedAnnotationsTextStyle(QString(), size, QColor());
    }
}

}   // namespace pdfviewer
