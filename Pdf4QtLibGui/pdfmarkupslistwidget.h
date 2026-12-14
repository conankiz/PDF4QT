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

#ifndef PDFMARKUPSLISTWIDGET_H
#define PDFMARKUPSLISTWIDGET_H

#include "pdfglobal.h"
#include "pdfviewerglobal.h"

#include <QColor>
#include <QDateTime>
#include <QWidget>

#include <optional>

class QComboBox;
class QLabel;
class QLineEdit;
class QSortFilterProxyModel;
class QStandardItemModel;
class QTableView;

namespace pdf
{
class PDFDocument;
class PDFDrawWidgetProxy;
class PDFModifiedDocument;
}

namespace pdfviewer
{

/// Single row of the markups list - one markup annotation of the document
struct PDFMarkupsListItem
{
    pdf::PDFInteger pageIndex = -1;
    QString type;
    QString subject;
    QString contents;
    QString author;
    QDateTime modified;
    QColor color;

    /// Numerical value of a measurement (length, area, volume, count),
    /// parsed from the displayed text of the measurement
    std::optional<pdf::PDFReal> value;
    QString unit;
};

/// List of the markups (annotations) of the document in a table, similar to the
/// markups list of the takeoff applications. The list can be filtered by text
/// and by type, sorted by any column and exported to a CSV file, which can be
/// opened in a spreadsheet. Double click on a row displays the page of the markup.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFMarkupsListWidget : public QWidget
{
    Q_OBJECT

private:
    using BaseClass = QWidget;

public:
    explicit PDFMarkupsListWidget(pdf::PDFDrawWidgetProxy* proxy, QWidget* parent = nullptr);
    virtual ~PDFMarkupsListWidget() override;

    void setDocument(const pdf::PDFModifiedDocument& document);

    /// Collects the markup annotations of the document
    static std::vector<PDFMarkupsListItem> collectItems(const pdf::PDFDocument* document);

    /// Parses the numerical value and the unit from the text of a measurement,
    /// for example "A = 12,50 sq. m" gives 12.5 and "sq. m", "Count = 7" gives 7.
    /// The number can be written with a comma or a dot as the decimal separator.
    /// Returns false, if the text does not contain a measured value.
    /// \param text Text of the measurement
    /// \param value Parsed value
    /// \param unit Parsed unit (can be empty)
    static bool parseMeasurement(const QString& text, pdf::PDFReal& value, QString& unit);

    /// Writes the items to the CSV file (UTF-8 with BOM, so the spreadsheet applications
    /// recognize the encoding). The values are separated by a semicolon, if the locale
    /// uses the decimal comma, otherwise by a comma - as Excel expects it.
    static bool exportToCsv(const QString& fileName, const std::vector<PDFMarkupsListItem>& items, const QLocale& locale);

protected:
    virtual void showEvent(QShowEvent* event) override;

private:
    void updateList();
    void updateTypeFilter();
    void updateFilter();
    void onExportClicked();
    void onRowDoubleClicked(const QModelIndex& index);

    /// Returns the items of the rows, which are currently visible (not filtered out)
    std::vector<PDFMarkupsListItem> getVisibleItems() const;

    pdf::PDFDrawWidgetProxy* m_proxy;
    const pdf::PDFDocument* m_document;
    bool m_isDirty;

    std::vector<PDFMarkupsListItem> m_items;

    QLineEdit* m_searchEdit;
    QComboBox* m_typeComboBox;
    QLabel* m_summaryLabel;
    QTableView* m_tableView;
    QStandardItemModel* m_model;
    QSortFilterProxyModel* m_filterModel;
};

}   // namespace pdfviewer

#endif // PDFMARKUPSLISTWIDGET_H
