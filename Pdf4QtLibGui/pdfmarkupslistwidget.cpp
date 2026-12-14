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

#include "pdfmarkupslistwidget.h"

#include "pdfannotation.h"
#include "pdfdocument.h"
#include "pdfdrawspacecontroller.h"
#include "pdfwidgetutils.h"

#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTableView>
#include <QTextStream>
#include <QVBoxLayout>

namespace pdfviewer
{

/// Filter of the markups list - by the type and by a text contained in any column
class PDFMarkupsListFilterModel : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setFilter(QString type, QString text)
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        beginFilterChange();
        m_type = qMove(type);
        m_text = qMove(text);
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
        m_type = qMove(type);
        m_text = qMove(text);
        invalidateRowsFilter();
#endif
    }

protected:
    virtual bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        const QAbstractItemModel* model = sourceModel();

        if (!m_type.isEmpty() && model->index(sourceRow, TypeColumn, sourceParent).data().toString() != m_type)
        {
            return false;
        }

        if (m_text.isEmpty())
        {
            return true;
        }

        for (int column = 0; column < model->columnCount(sourceParent); ++column)
        {
            if (model->index(sourceRow, column, sourceParent).data().toString().contains(m_text, Qt::CaseInsensitive))
            {
                return true;
            }
        }

        return false;
    }

public:
    enum Column
    {
        PageColumn,
        TypeColumn,
        SubjectColumn,
        ContentsColumn,
        ValueColumn,
        UnitColumn,
        AuthorColumn,
        ModifiedColumn,
        ColorColumn,
        ColumnCount
    };

private:
    QString m_type;
    QString m_text;
};

PDFMarkupsListWidget::PDFMarkupsListWidget(pdf::PDFDrawWidgetProxy* proxy, QWidget* parent) :
    BaseClass(parent),
    m_proxy(proxy),
    m_document(nullptr),
    m_isDirty(true),
    m_searchEdit(nullptr),
    m_typeComboBox(nullptr),
    m_summaryLabel(nullptr),
    m_tableView(nullptr),
    m_model(nullptr),
    m_filterModel(nullptr)
{
    setObjectName("markupsListWidget");

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName("markupsListSearchEdit");
    m_searchEdit->setPlaceholderText(tr("Search markups..."));
    m_searchEdit->setClearButtonEnabled(true);

    m_typeComboBox = new QComboBox(this);
    m_typeComboBox->setObjectName("markupsListTypeComboBox");
    m_typeComboBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);

    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setObjectName("markupsListSummaryLabel");

    QPushButton* exportButton = new QPushButton(tr("Export CSV..."), this);
    exportButton->setObjectName("markupsListExportButton");
    exportButton->setToolTip(tr("Export the displayed markups to a CSV file, which can be opened in Excel"));

    QHBoxLayout* toolLayout = new QHBoxLayout();
    toolLayout->addWidget(m_searchEdit, 1);
    toolLayout->addWidget(m_typeComboBox);
    toolLayout->addWidget(m_summaryLabel);
    toolLayout->addWidget(exportButton);

    m_model = new QStandardItemModel(0, PDFMarkupsListFilterModel::ColumnCount, this);
    m_model->setHorizontalHeaderLabels({ tr("Page"), tr("Type"), tr("Subject"), tr("Contents"), tr("Value"), tr("Unit"),
                                         tr("Author"), tr("Modified"), tr("Color") });

    PDFMarkupsListFilterModel* filterModel = new PDFMarkupsListFilterModel(this);
    filterModel->setSourceModel(m_model);
    filterModel->setSortRole(Qt::UserRole + 1);
    m_filterModel = filterModel;

    m_tableView = new QTableView(this);
    m_tableView->setObjectName("markupsListTableView");
    m_tableView->setModel(m_filterModel);
    m_tableView->setSortingEnabled(true);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableView->setAlternatingRowColors(true);
    m_tableView->verticalHeader()->hide();
    m_tableView->horizontalHeader()->setStretchLastSection(false);
    m_tableView->horizontalHeader()->setSectionResizeMode(PDFMarkupsListFilterModel::ContentsColumn, QHeaderView::Stretch);
    m_tableView->sortByColumn(PDFMarkupsListFilterModel::PageColumn, Qt::AscendingOrder);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(toolLayout);
    layout->addWidget(m_tableView);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &PDFMarkupsListWidget::updateFilter);
    connect(m_typeComboBox, &QComboBox::currentIndexChanged, this, &PDFMarkupsListWidget::updateFilter);
    connect(exportButton, &QPushButton::clicked, this, &PDFMarkupsListWidget::onExportClicked);
    connect(m_tableView, &QTableView::doubleClicked, this, &PDFMarkupsListWidget::onRowDoubleClicked);

    updateList();
}

PDFMarkupsListWidget::~PDFMarkupsListWidget()
{

}

void PDFMarkupsListWidget::setDocument(const pdf::PDFModifiedDocument& document)
{
    m_document = document.getDocument();
    m_isDirty = true;

    // The list is rebuilt only when it is visible, the annotations of all pages
    // must be read to build it
    if (isVisible())
    {
        updateList();
    }
}

void PDFMarkupsListWidget::showEvent(QShowEvent* event)
{
    BaseClass::showEvent(event);

    if (m_isDirty)
    {
        updateList();
    }
}

std::vector<PDFMarkupsListItem> PDFMarkupsListWidget::collectItems(const pdf::PDFDocument* document)
{
    std::vector<PDFMarkupsListItem> items;

    if (!document)
    {
        return items;
    }

    const pdf::PDFObjectStorage& storage = document->getStorage();
    const pdf::PDFCatalog* catalog = document->getCatalog();

    for (size_t pageIndex = 0; pageIndex < catalog->getPageCount(); ++pageIndex)
    {
        const pdf::PDFPage* page = catalog->getPage(pageIndex);

        for (const pdf::PDFObjectReference& reference : page->getAnnotations())
        {
            pdf::PDFAnnotationPtr annotation = pdf::PDFAnnotation::parse(&storage, reference);
            if (!annotation)
            {
                continue;
            }

            const pdf::PDFMarkupAnnotation* markupAnnotation = annotation->asMarkupAnnotation();
            if (!markupAnnotation || markupAnnotation->isReplyTo())
            {
                // Only markups are listed (not links, form fields or popup windows),
                // replies belong to their markup
                continue;
            }

            PDFMarkupsListItem item;
            item.pageIndex = pdf::PDFInteger(pageIndex);

            // The caption starts with the localized type, the contents follow it
            QString caption = annotation->getGUICaption();
            item.type = caption.section(QLatin1String(" | "), 0, 0);
            if (!annotation->getContents().isEmpty() && item.type == annotation->getContents())
            {
                item.type.clear();
            }

            item.subject = markupAnnotation->getSubject();
            item.contents = annotation->getContents();
            item.author = markupAnnotation->getWindowTitle();
            item.modified = annotation->getLastModifiedDateTime();
            item.color = pdf::PDFAnnotation::getDrawColorFromAnnotationColor(annotation->getColor(), 1.0);

            pdf::PDFReal value = 0.0;
            QString unit;
            const bool isMeasurement = markupAnnotation->getIntent().endsWith("Dimension") ||
                                       item.contents.startsWith(QLatin1String("Count"), Qt::CaseInsensitive);
            if (isMeasurement && parseMeasurement(item.contents, value, unit))
            {
                item.value = value;
                item.unit = unit;
            }

            items.push_back(qMove(item));
        }
    }

    return items;
}

bool PDFMarkupsListWidget::parseMeasurement(const QString& text, pdf::PDFReal& value, QString& unit)
{
    // The measured value is the last number in the text, optionally followed by a unit,
    // for example "12.50 m", "p = 12,50 m", "A = 1 234,5 sq. m", "V = 3.2 m³", "Count = 7"
    static const QRegularExpression expression(QStringLiteral("([-+]?\\d(?:[\\d\\x{00A0}\\x{202F} .,']*\\d)?)\\s*([^\\d=]*)$"));

    QRegularExpressionMatch match = expression.match(text.trimmed());
    if (!match.hasMatch())
    {
        return false;
    }

    QString number = match.captured(1);
    unit = match.captured(2).trimmed();

    // Spaces and apostrophes are always group separators
    number.remove(QChar(0x00A0));
    number.remove(QChar(0x202F));
    number.remove(QChar(' '));
    number.remove(QChar('\''));

    // The text can be written in any locale. If both the comma and the dot are used,
    // the last of them is the decimal separator. If only one of them is used, it is
    // the decimal separator, when it occurs only once (the values are displayed with
    // a fixed count of decimals), otherwise it separates the groups of digits.
    const qsizetype lastComma = number.lastIndexOf(QChar(','));
    const qsizetype lastDot = number.lastIndexOf(QChar('.'));
    QChar decimalSeparator;

    if (lastComma >= 0 && lastDot >= 0)
    {
        decimalSeparator = lastComma > lastDot ? QChar(',') : QChar('.');
    }
    else if (lastComma >= 0)
    {
        decimalSeparator = number.count(QChar(',')) == 1 ? QChar(',') : QChar();
    }
    else if (lastDot >= 0)
    {
        decimalSeparator = number.count(QChar('.')) == 1 ? QChar('.') : QChar();
    }

    QString normalizedNumber;
    for (const QChar character : number)
    {
        if (character == decimalSeparator)
        {
            normalizedNumber += QChar('.');
        }
        else if (character != QChar(',') && character != QChar('.'))
        {
            normalizedNumber += character;
        }
    }

    bool ok = false;
    value = QLocale::c().toDouble(normalizedNumber, &ok);
    return ok;
}

bool PDFMarkupsListWidget::exportToCsv(const QString& fileName, const std::vector<PDFMarkupsListItem>& items, const QLocale& locale)
{
    QFile file(fileName);
    if (!file.open(QFile::WriteOnly | QFile::Truncate | QFile::Text))
    {
        return false;
    }

    // Excel splits the columns by the list separator of the regional settings, which is
    // a semicolon in the locales with the decimal comma and a comma otherwise
    const QChar separator = locale.decimalPoint() == QLatin1String(",") ? QChar(';') : QChar(',');

    auto escape = [separator](const QString& text)
    {
        if (text.contains(separator) || text.contains(QChar('"')) || text.contains(QChar('\n')) || text.contains(QChar('\r')))
        {
            QString escapedText = text;
            escapedText.replace(QChar('"'), QLatin1String("\"\""));
            return QString("\"%1\"").arg(escapedText);
        }
        return text;
    };

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream.setGenerateByteOrderMark(true);

    QStringList header = { tr("Page"), tr("Type"), tr("Subject"), tr("Contents"), tr("Value"), tr("Unit"), tr("Author"), tr("Modified"), tr("Color") };
    for (QString& field : header)
    {
        field = escape(field);
    }
    stream << header.join(separator) << "\n";

    for (const PDFMarkupsListItem& item : items)
    {
        // The value is written in the given locale, so the spreadsheet of the user
        // recognizes it as a number
        QStringList row = { QString::number(qlonglong(item.pageIndex) + 1),
                            item.type,
                            item.subject,
                            item.contents,
                            item.value ? locale.toString(*item.value, 'f', 4).remove(locale.groupSeparator()) : QString(),
                            item.unit,
                            item.author,
                            item.modified.isValid() ? item.modified.toString(Qt::ISODate) : QString(),
                            item.color.isValid() ? item.color.name() : QString() };

        for (QString& field : row)
        {
            field = escape(field);
        }

        stream << row.join(separator) << "\n";
    }

    file.close();
    return file.error() == QFile::NoError;
}

void PDFMarkupsListWidget::updateList()
{
    m_isDirty = false;
    m_items = collectItems(m_document);

    const QLocale locale;
    m_model->removeRows(0, m_model->rowCount());

    for (size_t i = 0; i < m_items.size(); ++i)
    {
        const PDFMarkupsListItem& item = m_items[i];

        auto createItem = [](const QString& text, const QVariant& sortValue)
        {
            QStandardItem* standardItem = new QStandardItem(text);
            standardItem->setData(sortValue, Qt::UserRole + 1);
            return standardItem;
        };

        QList<QStandardItem*> row;
        row << createItem(QString::number(qlonglong(item.pageIndex) + 1), qlonglong(item.pageIndex));
        row << createItem(item.type, item.type);
        row << createItem(item.subject, item.subject);
        row << createItem(item.contents, item.contents);
        row << createItem(item.value ? locale.toString(*item.value, 'f', 2) : QString(), item.value ? QVariant(*item.value) : QVariant(-std::numeric_limits<double>::max()));
        row << createItem(item.unit, item.unit);
        row << createItem(item.author, item.author);
        row << createItem(item.modified.isValid() ? locale.toString(item.modified, QLocale::ShortFormat) : QString(), item.modified);

        QStandardItem* colorItem = createItem(item.color.isValid() ? item.color.name() : QString(), item.color.isValid() ? item.color.name() : QString());
        if (item.color.isValid())
        {
            colorItem->setData(item.color, Qt::DecorationRole);
        }
        row << colorItem;

        row.front()->setData(qulonglong(i), Qt::UserRole);
        m_model->appendRow(row);
    }

    updateTypeFilter();
    updateFilter();
    m_tableView->resizeColumnsToContents();
    m_tableView->horizontalHeader()->setSectionResizeMode(PDFMarkupsListFilterModel::ContentsColumn, QHeaderView::Stretch);
}

void PDFMarkupsListWidget::updateTypeFilter()
{
    const QString currentType = m_typeComboBox->currentData().toString();

    QStringList types;
    for (const PDFMarkupsListItem& item : m_items)
    {
        if (!item.type.isEmpty() && !types.contains(item.type))
        {
            types << item.type;
        }
    }
    types.sort(Qt::CaseInsensitive);

    QSignalBlocker blocker(m_typeComboBox);
    m_typeComboBox->clear();
    m_typeComboBox->addItem(tr("All types"), QString());
    for (const QString& type : types)
    {
        m_typeComboBox->addItem(type, type);
    }

    const int index = m_typeComboBox->findData(currentType);
    m_typeComboBox->setCurrentIndex(index >= 0 ? index : 0);
}

void PDFMarkupsListWidget::updateFilter()
{
    static_cast<PDFMarkupsListFilterModel*>(m_filterModel)->setFilter(m_typeComboBox->currentData().toString(), m_searchEdit->text().trimmed());

    // Sums of the measured values of the displayed markups, grouped by the unit
    std::map<QString, pdf::PDFReal> sums;
    for (const PDFMarkupsListItem& item : getVisibleItems())
    {
        if (item.value)
        {
            sums[item.unit] += *item.value;
        }
    }

    const QLocale locale;
    QStringList sumTexts;
    for (const auto& [unit, sum] : sums)
    {
        sumTexts << QString("%1 %2").arg(locale.toString(sum, 'f', 2), unit).trimmed();
    }

    QString summary = tr("%1 of %2 markups").arg(m_filterModel->rowCount()).arg(m_items.size());
    if (!sumTexts.isEmpty())
    {
        summary += tr(", total: %1").arg(sumTexts.join(QLatin1String(", ")));
    }
    m_summaryLabel->setText(summary);
}

std::vector<PDFMarkupsListItem> PDFMarkupsListWidget::getVisibleItems() const
{
    std::vector<PDFMarkupsListItem> items;

    for (int row = 0; row < m_filterModel->rowCount(); ++row)
    {
        const QModelIndex sourceIndex = m_filterModel->mapToSource(m_filterModel->index(row, 0));
        const size_t itemIndex = m_model->item(sourceIndex.row(), 0)->data(Qt::UserRole).toULongLong();

        if (itemIndex < m_items.size())
        {
            items.push_back(m_items[itemIndex]);
        }
    }

    return items;
}

void PDFMarkupsListWidget::onExportClicked()
{
    std::vector<PDFMarkupsListItem> items = getVisibleItems();

    if (items.empty())
    {
        QMessageBox::information(this, tr("Export Markups"), tr("There are no markups to export."));
        return;
    }

    QString fileName = QFileDialog::getSaveFileName(this, tr("Export Markups"), QString(), tr("Comma separated values (*.csv)"));
    if (fileName.isEmpty())
    {
        return;
    }

    if (!exportToCsv(fileName, items, QLocale::system()))
    {
        QMessageBox::critical(this, tr("Export Markups"), tr("File '%1' cannot be written.").arg(fileName));
    }
}

void PDFMarkupsListWidget::onRowDoubleClicked(const QModelIndex& index)
{
    const QModelIndex sourceIndex = m_filterModel->mapToSource(index);
    const size_t itemIndex = m_model->item(sourceIndex.row(), 0)->data(Qt::UserRole).toULongLong();

    if (itemIndex < m_items.size())
    {
        m_proxy->goToPage(m_items[itemIndex].pageIndex);
    }
}

}   // namespace pdfviewer
