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

#include "pdfpageoperations.h"
#include "pdfdocumentmanipulator.h"
#include "pdfdocumentbuilder.h"
#include "pdfnumbertreeloader.h"
#include "pdfexception.h"

#include <map>

#include "pdfdbgheap.h"

namespace pdf
{

PDFOperationResult PDFPageOperations::checkDocument(const PDFDocument* document, const PDFDocument* result)
{
    if (!document || !result)
    {
        return tr("Invalid document.");
    }

    if (document->getCatalog()->getPageCount() == 0)
    {
        return tr("Document has no pages.");
    }

    return true;
}

PDFOperationResult PDFPageOperations::normalizePages(const PDFDocument* document, std::vector<PDFInteger>& pages)
{
    std::sort(pages.begin(), pages.end());
    pages.erase(std::unique(pages.begin(), pages.end()), pages.end());

    if (pages.empty())
    {
        return tr("No page is selected.");
    }

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    if (pages.front() < 0 || pages.back() >= pageCount)
    {
        return tr("Invalid page index.");
    }

    return true;
}

PDFOperationResult PDFPageOperations::insertBlankPages(const PDFDocument* document,
                                                       PDFInteger position,
                                                       PDFInteger count,
                                                       QSizeF pageSizeMM,
                                                       PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    if (position < 0 || position > pageCount)
    {
        return tr("Invalid page index.");
    }

    if (count <= 0)
    {
        return tr("Number of pages must be positive.");
    }

    if (pageSizeMM.isEmpty())
    {
        return tr("Invalid page size.");
    }

    PDFDocumentManipulator::AssembledPages pages = PDFDocumentManipulator::createAllDocumentPages(0, document);
    PDFDocumentManipulator::AssembledPages blankPages(count, PDFDocumentManipulator::createBlankPage(pageSizeMM, PageRotation::None));
    pages.insert(std::next(pages.begin(), position), blankPages.cbegin(), blankPages.cend());

    PDFDocumentManipulator manipulator;
    manipulator.addDocument(0, document);
    PDFOperationResult assembleResult = manipulator.assemble(pages);
    if (assembleResult)
    {
        *result = manipulator.takeAssembledDocument();
    }
    return assembleResult;
}

PDFOperationResult PDFPageOperations::insertPages(const PDFDocument* document,
                                                  PDFInteger position,
                                                  const PDFDocument* sourceDocument,
                                                  const std::vector<PDFInteger>& sourcePages,
                                                  PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    if (PDFOperationResult check = checkDocument(sourceDocument, result); !check)
    {
        return check;
    }

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    const PDFInteger sourcePageCount = PDFInteger(sourceDocument->getCatalog()->getPageCount());
    if (position < 0 || position > pageCount)
    {
        return tr("Invalid page index.");
    }

    if (sourcePages.empty())
    {
        return tr("No page is selected.");
    }

    PDFDocumentManipulator::AssembledPages allSourcePages = PDFDocumentManipulator::createAllDocumentPages(1, sourceDocument);
    PDFDocumentManipulator::AssembledPages insertedPages;
    insertedPages.reserve(sourcePages.size());
    for (PDFInteger sourcePage : sourcePages)
    {
        if (sourcePage < 0 || sourcePage >= sourcePageCount)
        {
            return tr("Invalid page index.");
        }

        insertedPages.push_back(allSourcePages[sourcePage]);
    }

    PDFDocumentManipulator::AssembledPages pages = PDFDocumentManipulator::createAllDocumentPages(0, document);
    pages.insert(std::next(pages.begin(), position), insertedPages.cbegin(), insertedPages.cend());

    PDFDocumentManipulator manipulator;
    manipulator.setOutlineMode(PDFDocumentManipulator::OutlineMode::Join);
    manipulator.addDocument(0, document);
    manipulator.addDocument(1, sourceDocument);
    PDFOperationResult assembleResult = manipulator.assemble(pages);
    if (assembleResult)
    {
        *result = manipulator.takeAssembledDocument();
    }
    return assembleResult;
}

PDFOperationResult PDFPageOperations::removePages(const PDFDocument* document,
                                                  const std::vector<PDFInteger>& pages,
                                                  PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    std::vector<PDFInteger> removedPages = pages;
    if (PDFOperationResult check = normalizePages(document, removedPages); !check)
    {
        return check;
    }

    PDFDocumentManipulator::AssembledPages allPages = PDFDocumentManipulator::createAllDocumentPages(0, document);
    if (removedPages.size() >= allPages.size())
    {
        return tr("All pages of the document can't be deleted.");
    }

    PDFDocumentManipulator::AssembledPages keptPages;
    keptPages.reserve(allPages.size() - removedPages.size());
    for (size_t i = 0; i < allPages.size(); ++i)
    {
        if (!std::binary_search(removedPages.cbegin(), removedPages.cend(), PDFInteger(i)))
        {
            keptPages.push_back(allPages[i]);
        }
    }

    PDFDocumentManipulator manipulator;
    manipulator.addDocument(0, document);
    PDFOperationResult assembleResult = manipulator.assemble(keptPages);
    if (assembleResult)
    {
        *result = manipulator.takeAssembledDocument();
    }
    return assembleResult;
}

PDFOperationResult PDFPageOperations::extractPages(const PDFDocument* document,
                                                   const std::vector<PDFInteger>& pages,
                                                   PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    std::vector<PDFInteger> extractedPages = pages;
    if (PDFOperationResult check = normalizePages(document, extractedPages); !check)
    {
        return check;
    }

    PDFDocumentManipulator::AssembledPages allPages = PDFDocumentManipulator::createAllDocumentPages(0, document);
    PDFDocumentManipulator::AssembledPages assembledPages;
    assembledPages.reserve(extractedPages.size());
    for (PDFInteger pageIndex : extractedPages)
    {
        assembledPages.push_back(allPages[pageIndex]);
    }

    PDFDocumentManipulator manipulator;
    manipulator.addDocument(0, document);
    PDFOperationResult assembleResult = manipulator.assemble(assembledPages);
    if (assembleResult)
    {
        *result = manipulator.takeAssembledDocument();
    }
    return assembleResult;
}

PDFOperationResult PDFPageOperations::replacePages(const PDFDocument* document,
                                                   const std::vector<PDFInteger>& pages,
                                                   const PDFDocument* sourceDocument,
                                                   const std::vector<PDFInteger>& sourcePages,
                                                   PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    if (PDFOperationResult check = checkDocument(sourceDocument, result); !check)
    {
        return check;
    }

    std::vector<PDFInteger> replacedPages = pages;
    if (PDFOperationResult check = normalizePages(document, replacedPages); !check)
    {
        return check;
    }

    if (sourcePages.empty())
    {
        return tr("No page is selected.");
    }

    const PDFInteger sourcePageCount = PDFInteger(sourceDocument->getCatalog()->getPageCount());
    PDFDocumentManipulator::AssembledPages allSourcePages = PDFDocumentManipulator::createAllDocumentPages(1, sourceDocument);
    PDFDocumentManipulator::AssembledPages insertedPages;
    insertedPages.reserve(sourcePages.size());
    for (PDFInteger sourcePage : sourcePages)
    {
        if (sourcePage < 0 || sourcePage >= sourcePageCount)
        {
            return tr("Invalid page index.");
        }

        insertedPages.push_back(allSourcePages[sourcePage]);
    }

    PDFDocumentManipulator::AssembledPages allPages = PDFDocumentManipulator::createAllDocumentPages(0, document);
    PDFDocumentManipulator::AssembledPages assembledPages;
    assembledPages.reserve(allPages.size() + insertedPages.size());
    for (size_t i = 0; i < allPages.size(); ++i)
    {
        if (PDFInteger(i) == replacedPages.front())
        {
            assembledPages.insert(assembledPages.end(), insertedPages.cbegin(), insertedPages.cend());
        }

        if (!std::binary_search(replacedPages.cbegin(), replacedPages.cend(), PDFInteger(i)))
        {
            assembledPages.push_back(allPages[i]);
        }
    }

    PDFDocumentManipulator manipulator;
    manipulator.setOutlineMode(PDFDocumentManipulator::OutlineMode::Join);
    manipulator.addDocument(0, document);
    manipulator.addDocument(1, sourceDocument);
    PDFOperationResult assembleResult = manipulator.assemble(assembledPages);
    if (assembleResult)
    {
        *result = manipulator.takeAssembledDocument();
    }
    return assembleResult;
}

PDFOperationResult PDFPageOperations::rotatePages(const PDFDocument* document,
                                                  const std::vector<PDFInteger>& pages,
                                                  int angle,
                                                  PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    std::vector<PDFInteger> rotatedPages = pages;
    if (PDFOperationResult check = normalizePages(document, rotatedPages); !check)
    {
        return check;
    }

    if (angle % 90 != 0)
    {
        return tr("Pages can be rotated only by a multiple of 90 degrees.");
    }

    const int quarterTurns = ((angle / 90) % 4 + 4) % 4;
    if (quarterTurns == 0)
    {
        *result = *document;
        return true;
    }

    try
    {
        PDFDocumentBuilder builder(document);
        for (PDFInteger pageIndex : rotatedPages)
        {
            const PDFPage* page = document->getCatalog()->getPage(pageIndex);
            int currentQuarterTurns = 0;
            switch (page->getPageRotation())
            {
                case PageRotation::None:
                    currentQuarterTurns = 0;
                    break;
                case PageRotation::Rotate90:
                    currentQuarterTurns = 1;
                    break;
                case PageRotation::Rotate180:
                    currentQuarterTurns = 2;
                    break;
                case PageRotation::Rotate270:
                    currentQuarterTurns = 3;
                    break;
            }

            static constexpr PageRotation rotations[] = { PageRotation::None, PageRotation::Rotate90, PageRotation::Rotate180, PageRotation::Rotate270 };
            builder.setPageRotation(page->getPageReference(), rotations[(currentQuarterTurns + quarterTurns) % 4]);
        }

        *result = builder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

PDFOperationResult PDFPageOperations::setPageLabel(const PDFDocument* document,
                                                   PDFInteger pageIndex,
                                                   const QString& label,
                                                   PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    if (pageIndex < 0 || pageIndex >= pageCount)
    {
        return tr("Invalid page index.");
    }

    try
    {
        // Current ranges of the labels. When the document has no labels,
        // pages are labeled by their numbers, i.e. a single decimal range.
        std::map<PDFInteger, PDFPageLabel> ranges;
        const PDFDictionary* catalogDictionary = document->getDictionaryFromObject(document->getTrailerDictionary()->get("Root"));
        if (catalogDictionary && catalogDictionary->hasKey("PageLabels"))
        {
            for (const PDFPageLabel& pageLabel : PDFNumberTreeLoader<PDFPageLabel>::parse(&document->getStorage(), catalogDictionary->get("PageLabels")))
            {
                ranges[pageLabel.getPageIndex()] = pageLabel;
            }
        }

        if (ranges.empty())
        {
            ranges[0] = PDFPageLabel(PDFPageLabel::NumberingStyle::DecimalArabic, QString(), 0, 1);
        }

        // Range continuing after the page - pages after the page keep their labels
        const PDFInteger nextPageIndex = pageIndex + 1;
        if (nextPageIndex < pageCount && !ranges.count(nextPageIndex))
        {
            auto it = ranges.upper_bound(nextPageIndex);
            if (it != ranges.cbegin())
            {
                const PDFPageLabel& previousRange = std::prev(it)->second;
                const PDFInteger startNumber = previousRange.getPageStartNumber() + (nextPageIndex - previousRange.getPageIndex());
                ranges[nextPageIndex] = PDFPageLabel(previousRange.getNumberingStyle(), previousRange.getPrefix(), nextPageIndex, startNumber);
            }
        }

        // Label of the page is held in the prefix of a range without numbering
        ranges[pageIndex] = PDFPageLabel(PDFPageLabel::NumberingStyle::None, label, pageIndex, 1);

        PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem("Nums");
        factory.beginArray();
        for (const auto& range : ranges)
        {
            const PDFPageLabel& pageLabel = range.second;
            factory << range.first;
            factory.beginDictionary();

            const char* styleName = nullptr;
            switch (pageLabel.getNumberingStyle())
            {
                case PDFPageLabel::NumberingStyle::None:
                    break;
                case PDFPageLabel::NumberingStyle::DecimalArabic:
                    styleName = "D";
                    break;
                case PDFPageLabel::NumberingStyle::UppercaseRoman:
                    styleName = "R";
                    break;
                case PDFPageLabel::NumberingStyle::LowercaseRoman:
                    styleName = "r";
                    break;
                case PDFPageLabel::NumberingStyle::UppercaseLetters:
                    styleName = "A";
                    break;
                case PDFPageLabel::NumberingStyle::LowercaseLetters:
                    styleName = "a";
                    break;
            }

            if (styleName)
            {
                factory.beginDictionaryItem("S");
                factory << WrapName(styleName);
                factory.endDictionaryItem();
            }

            if (!pageLabel.getPrefix().isEmpty())
            {
                factory.beginDictionaryItem("P");
                factory << pageLabel.getPrefix();
                factory.endDictionaryItem();
            }

            if (pageLabel.getPageStartNumber() != 1)
            {
                factory.beginDictionaryItem("St");
                factory << pageLabel.getPageStartNumber();
                factory.endDictionaryItem();
            }

            factory.endDictionary();
        }
        factory.endArray();
        factory.endDictionaryItem();
        factory.endDictionary();

        PDFDocumentBuilder builder(document);
        const PDFObjectReference pageLabelsReference = builder.addObject(factory.takeObject());

        PDFObjectFactory catalogFactory;
        catalogFactory.beginDictionary();
        catalogFactory.beginDictionaryItem("PageLabels");
        catalogFactory << pageLabelsReference;
        catalogFactory.endDictionaryItem();
        catalogFactory.endDictionary();
        builder.mergeTo(builder.getCatalogReference(), catalogFactory.takeObject());

        *result = builder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

PDFOperationResult PDFPageOperations::resetPageLabels(const PDFDocument* document, PDFDocument* result)
{
    if (PDFOperationResult check = checkDocument(document, result); !check)
    {
        return check;
    }

    try
    {
        PDFDocumentBuilder builder(document);

        PDFObjectFactory catalogFactory;
        catalogFactory.beginDictionary();
        catalogFactory.beginDictionaryItem("PageLabels");
        catalogFactory << PDFObject();
        catalogFactory.endDictionaryItem();
        catalogFactory.endDictionary();
        builder.mergeTo(builder.getCatalogReference(), catalogFactory.takeObject());

        *result = builder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

QString PDFPageOperations::getPageLabelOrNumber(const PDFDocument* document, PDFInteger pageIndex)
{
    QString label = document ? document->getCatalog()->getPageLabel(pageIndex) : QString();
    if (label.isEmpty())
    {
        label = QString::number(pageIndex + 1);
    }
    return label;
}

}   // namespace pdf
