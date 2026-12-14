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

#ifndef PDFPAGEOPERATIONS_H
#define PDFPAGEOPERATIONS_H

#include "pdfdocument.h"
#include "pdfutils.h"

#include <QSizeF>
#include <QCoreApplication>

namespace pdf
{

/// Operations with the pages of a document, as they are offered by the page
/// thumbnails: inserting of blank pages or pages of another document, removal,
/// extraction, replacement and rotation of pages and editing of page labels.
/// Documents are immutable, so each operation creates a new document. Page
/// indices are zero based, lists of pages may be unsorted and contain
/// duplicates, they are sorted and made unique by the operations.
class PDF4QTLIBCORESHARED_EXPORT PDFPageOperations
{
    Q_DECLARE_TR_FUNCTIONS(pdf::PDFPageOperations)

public:
    PDFPageOperations() = delete;

    /// Inserts \p count blank pages of size \p pageSizeMM (in millimeters)
    /// before the page with index \p position (page count means at the end).
    static PDFOperationResult insertBlankPages(const PDFDocument* document,
                                               PDFInteger position,
                                               PDFInteger count,
                                               QSizeF pageSizeMM,
                                               PDFDocument* result);

    /// Inserts pages \p sourcePages of the document \p sourceDocument before
    /// the page with index \p position (page count means at the end). Order
    /// of the source pages is kept as given (pages can be repeated).
    static PDFOperationResult insertPages(const PDFDocument* document,
                                          PDFInteger position,
                                          const PDFDocument* sourceDocument,
                                          const std::vector<PDFInteger>& sourcePages,
                                          PDFDocument* result);

    /// Removes given pages from the document. All pages can't be removed.
    static PDFOperationResult removePages(const PDFDocument* document,
                                          const std::vector<PDFInteger>& pages,
                                          PDFDocument* result);

    /// Creates a new document from the given pages (in the document order)
    static PDFOperationResult extractPages(const PDFDocument* document,
                                           const std::vector<PDFInteger>& pages,
                                           PDFDocument* result);

    /// Replaces given pages by the pages \p sourcePages of the document
    /// \p sourceDocument. Source pages are placed at the position of the
    /// first replaced page, the other replaced pages are removed.
    static PDFOperationResult replacePages(const PDFDocument* document,
                                           const std::vector<PDFInteger>& pages,
                                           const PDFDocument* sourceDocument,
                                           const std::vector<PDFInteger>& sourcePages,
                                           PDFDocument* result);

    /// Rotates given pages by \p angle degrees clockwise. Angle must be
    /// a multiple of 90 degrees, it can be negative.
    static PDFOperationResult rotatePages(const PDFDocument* document,
                                          const std::vector<PDFInteger>& pages,
                                          int angle,
                                          PDFDocument* result);

    /// Sets label of a single page. Labels of the other pages are kept.
    static PDFOperationResult setPageLabel(const PDFDocument* document,
                                           PDFInteger pageIndex,
                                           const QString& label,
                                           PDFDocument* result);

    /// Removes all page labels, pages are labeled by their numbers again
    static PDFOperationResult resetPageLabels(const PDFDocument* document, PDFDocument* result);

    /// Returns label of the page, or its number, when document has no page labels
    static QString getPageLabelOrNumber(const PDFDocument* document, PDFInteger pageIndex);

private:
    /// Sorts the pages, removes duplicates and checks, that the pages are valid
    static PDFOperationResult normalizePages(const PDFDocument* document, std::vector<PDFInteger>& pages);

    /// Checks, that \p document and \p result are valid
    static PDFOperationResult checkDocument(const PDFDocument* document, const PDFDocument* result);
};

}   // namespace pdf

#endif // PDFPAGEOPERATIONS_H
