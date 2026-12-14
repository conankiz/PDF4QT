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

#include <QtTest>

#include <QFile>
#include <QTemporaryDir>

#include "pdfmarkupslistwidget.h"

#include "pdfdocumentbuilder.h"

class MarkupsListTest : public QObject
{
    Q_OBJECT

private slots:
    void test_parse_measurement_data();
    void test_parse_measurement();
    void test_parse_measurement_rejected();
    void test_collect_items();
    void test_export_csv_decimal_point();
    void test_export_csv_decimal_comma();

private:
    static pdf::PDFDocument createDocument();
    static QStringList readLines(const QString& fileName);
};

void MarkupsListTest::test_parse_measurement_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<double>("value");
    QTest::addColumn<QString>("unit");

    QTest::newRow("plain") << "12.50 m" << 12.5 << "m";
    QTest::newRow("decimal comma") << "12,50 m" << 12.5 << "m";
    QTest::newRow("perimeter") << "p = 3.25 m" << 3.25 << "m";
    QTest::newRow("area with groups") << "A = 1 234,50 sq. m" << 1234.5 << "sq. m";
    QTest::newRow("area with comma groups") << "A = 1,234.50 sq. m" << 1234.5 << "sq. m";
    QTest::newRow("area with dot groups") << "A = 1.234,50 sq. m" << 1234.5 << "sq. m";
    QTest::newRow("volume") << QString::fromUtf8("V = 3.20 m³") << 3.2 << QString::fromUtf8("m³");
    QTest::newRow("count") << "Count = 7" << 7.0 << "";
    QTest::newRow("integer groups") << "Count = 1,234,567" << 1234567.0 << "";
    QTest::newRow("angle") << QString::fromUtf8("45.00 °") << 45.0 << QString::fromUtf8("°");
}

void MarkupsListTest::test_parse_measurement()
{
    QFETCH(QString, text);
    QFETCH(double, value);
    QFETCH(QString, unit);

    pdf::PDFReal parsedValue = 0.0;
    QString parsedUnit;
    QVERIFY(pdfviewer::PDFMarkupsListWidget::parseMeasurement(text, parsedValue, parsedUnit));
    QCOMPARE(parsedValue, value);
    QCOMPARE(parsedUnit, unit);
}

void MarkupsListTest::test_parse_measurement_rejected()
{
    pdf::PDFReal value = 0.0;
    QString unit;
    QVERIFY(!pdfviewer::PDFMarkupsListWidget::parseMeasurement(QString(), value, unit));
    QVERIFY(!pdfviewer::PDFMarkupsListWidget::parseMeasurement("Check the beam", value, unit));
}

pdf::PDFDocument MarkupsListTest::createDocument()
{
    pdf::PDFDocumentBuilder builder;
    const pdf::PDFObjectReference page1 = builder.appendPage(QRectF(0, 0, 400, 400));
    const pdf::PDFObjectReference page2 = builder.appendPage(QRectF(0, 0, 400, 400));

    // Measurement - a polygon with the dimension intent
    QPolygonF polygon;
    polygon << QPointF(10, 10) << QPointF(110, 10) << QPointF(110, 60) << QPointF(10, 60);
    const pdf::PDFObjectReference area = builder.createAnnotationPolygon(page1, polygon, 1.0, QColor(), Qt::blue, "Engineer", "Area", "A = 25,40 sq. m");

    pdf::PDFObjectFactory factory;
    factory.beginDictionary();
    factory.beginDictionaryItem("IT");
    factory << pdf::WrapName("PolygonDimension");
    factory.endDictionaryItem();
    factory.endDictionary();
    builder.mergeTo(area, factory.takeObject());

    // Ordinary markups
    builder.createAnnotationSquare(page2, QRectF(10, 10, 50, 50), 1.0, QColor(), Qt::red, "Engineer", "Cloud", "Check the beam 12");
    builder.createAnnotationLine(page2, QRectF(0, 0, 200, 100), QPointF(10, 10), QPointF(110, 60), 1.0, Qt::red, Qt::red,
                                 "Engineer", "Arrow", "Not a dimension 5 m", pdf::AnnotationLineEnding::None, pdf::AnnotationLineEnding::OpenArrow);

    return builder.build();
}

QStringList MarkupsListTest::readLines(const QString& fileName)
{
    QFile file(fileName);
    if (!file.open(QFile::ReadOnly | QFile::Text))
    {
        return QStringList();
    }

    QString text = QString::fromUtf8(file.readAll());
    if (text.startsWith(QChar(0xFEFF)))
    {
        text.remove(0, 1);
    }
    return text.split(QChar('\n'), Qt::SkipEmptyParts);
}

void MarkupsListTest::test_collect_items()
{
    const pdf::PDFDocument document = createDocument();
    const std::vector<pdfviewer::PDFMarkupsListItem> items = pdfviewer::PDFMarkupsListWidget::collectItems(&document);

    QCOMPARE(items.size(), size_t(3));

    QCOMPARE(items[0].pageIndex, pdf::PDFInteger(0));
    QCOMPARE(items[0].subject, QString("Area"));
    QCOMPARE(items[0].author, QString("Engineer"));
    QVERIFY(items[0].value.has_value());
    QCOMPARE(*items[0].value, 25.4);
    QCOMPARE(items[0].unit, QString("sq. m"));

    // Only measurements have a value, numbers in the ordinary markups are ignored
    QCOMPARE(items[1].pageIndex, pdf::PDFInteger(1));
    QVERIFY(!items[1].value.has_value());
    QVERIFY(!items[2].value.has_value());

    QVERIFY(pdfviewer::PDFMarkupsListWidget::collectItems(nullptr).empty());
}

void MarkupsListTest::test_export_csv_decimal_point()
{
    const pdf::PDFDocument document = createDocument();
    const std::vector<pdfviewer::PDFMarkupsListItem> items = pdfviewer::PDFMarkupsListWidget::collectItems(&document);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("markups.csv");

    QVERIFY(pdfviewer::PDFMarkupsListWidget::exportToCsv(fileName, items, QLocale(QLocale::English, QLocale::UnitedStates)));

    const QStringList lines = readLines(fileName);
    QCOMPARE(lines.size(), 4);
    QVERIFY(lines[0].startsWith("Page,Type,Subject,Contents,Value,Unit"));
    QVERIFY(lines[1].startsWith("1,"));
    QVERIFY(lines[1].contains(",25.4000,sq. m,"));
}

void MarkupsListTest::test_export_csv_decimal_comma()
{
    const pdf::PDFDocument document = createDocument();
    const std::vector<pdfviewer::PDFMarkupsListItem> items = pdfviewer::PDFMarkupsListWidget::collectItems(&document);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("markups.csv");

    QVERIFY(pdfviewer::PDFMarkupsListWidget::exportToCsv(fileName, items, QLocale(QLocale::Vietnamese, QLocale::Vietnam)));

    const QStringList lines = readLines(fileName);
    QCOMPARE(lines.size(), 4);
    QVERIFY(lines[0].startsWith("Page;Type;Subject;Contents;Value;Unit"));
    QVERIFY(lines[1].contains(";25,4000;sq. m;"));
}

QTEST_MAIN(MarkupsListTest)

#include "tst_markupslisttest.moc"
