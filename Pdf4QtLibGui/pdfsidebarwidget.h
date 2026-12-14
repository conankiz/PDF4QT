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

#ifndef PDFSIDEBARWIDGET_H
#define PDFSIDEBARWIDGET_H

#include "pdfglobal.h"
#include "pdfviewerglobal.h"
#include "pdfbookmarkmanager.h"
#include "pdfutils.h"

#include <QSharedPointer>

#include <QWidget>
#include <QAbstractItemDelegate>

class QAction;
class QPushButton;
class QToolButton;
class QWidget;
class QStandardItemModel;
class QListWidget;
class QListWidgetItem;
class QSortFilterProxyModel;

namespace Ui
{
class PDFSidebarWidget;
}

namespace pdf
{
class PDFAction;
class PDFDocument;
class PDFCertificateInfo;
class PDFDrawWidgetProxy;
class PDFCertificateStore;
class PDFModifiedDocument;
class PDFThumbnailsItemModel;
class PDFOutlineTreeItemModel;
class PDFOptionalContentActivity;
class PDFAttachmentsTreeItemModel;
class PDFSignatureVerificationResult;
class PDFOptionalContentTreeItemModel;
}

namespace pdfviewer
{
class PDFTextToSpeech;
class PDFViewerSettings;
class PDFBookmarkItemModel;
class PDFRecentFileManager;

class PDF4QTLIBGUILIBSHARED_EXPORT PDFSidebarWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PDFSidebarWidget(pdf::PDFDrawWidgetProxy* proxy,
                              PDFTextToSpeech* textToSpeech,
                              pdf::PDFCertificateStore* certificateStore,
                              PDFBookmarkManager* bookmarkManager,
                              PDFViewerSettings* settings,
                              bool editableOutline,
                              QWidget* parent);
    virtual ~PDFSidebarWidget() override;

    enum Page
    {
        Invalid,
        _BEGIN,
        FileAccess = _BEGIN,
        Thumbnails,
        Outline,
        OptionalContent,
        Attachments,
        Speech,
        Signatures,
        Bookmarks,
        Notes,
        _END
    };
    Q_ENUM(Page)

    void setDocument(const pdf::PDFModifiedDocument& document, const std::vector<pdf::PDFSignatureVerificationResult>& signatures);

    /// Returns true, if all items in sidebar are empty
    bool isEmpty() const;

    /// Returns true, if page is empty
    bool isEmpty(Page page) const;

    /// Selects current page
    void selectPage(Page page);

    /// Returns list of valid pages (nonempty pages)
    std::vector<Page> getValidPages() const;

    /// Sets current pages (for example, selects the correct thumbnail)
    void setCurrentPages(const std::vector<pdf::PDFInteger>& currentPages);

    /// Returns list of actions operating on the currently selected outline item
    /// (available only when outline editing is enabled). These are the same
    /// actions used to build the outline item's context menu, so they can be
    /// registered with the action manager to make them remappable/persistent.
    std::vector<QAction*> getOutlineActions() const;

    /// Returns the action creating a new outline item at the current view
    /// position, or nullptr, when outline editing is disabled. The action is
    /// intended to be also placed into the main window's menu, so that new
    /// outline items can be created without leaving the page being read.
    QAction* getOutlineNewItemAction() const { return m_outlineActionInsert; }

    /// Sets the manager of the recent files, which are listed on the
    /// File Access page. Clicking a file emits \p fileOpenRequested.
    void setRecentFileManager(PDFRecentFileManager* recentFileManager);

    /// Returns the actions operating on the selected pages of the thumbnails
    /// (insert, delete, extract, replace, rotate pages, page labels...). They
    /// have window shortcuts, so the main window should add them to itself.
    std::vector<QAction*> getThumbnailActions() const { return m_thumbnailActions; }

    /// Sets the actions of the application, which are offered in the context
    /// menu of the thumbnails, together with the page actions. Null action
    /// creates a separator.
    void setThumbnailAdditionalActions(std::vector<QAction*> actions);

    /// Returns pages selected in the thumbnails, or the current page, when
    /// no thumbnail is selected. Pages are sorted.
    std::vector<pdf::PDFInteger> getSelectedPages() const;

    /// Selects pages in the thumbnails
    void setSelectedPages(const std::vector<pdf::PDFInteger>& pages);

signals:
    void actionTriggered(const pdf::PDFAction* action);
    void documentModified(pdf::PDFModifiedDocument document);

    /// Emitted, when the sidebar must become visible, because the user is about
    /// to work with it - for example a new outline item has been created and its
    /// title is being edited in place.
    void sidebarVisibilityRequested();

    /// Emitted, when the user wants to open a file from the File Access page
    void fileOpenRequested(QString fileName);

private:
    void updateGUI(Page preferredPage);
    void updateButtons();
    void updatePageButtonIconSize();
    void updateSignatures(const std::vector<pdf::PDFSignatureVerificationResult>& signatures);
    void updateNotes();

    void onOutlineSearchText();
    void onNotesSearchText();
    void onPageButtonClicked();
    void onOutlineItemClicked(const QModelIndex& index);
    void onThumbnailsSizeChanged(int size);
    void onAttachmentDoubleClicked(const QModelIndex& index);
    void onAttachmentCustomContextMenuRequested(const QPoint& pos);
    void onThumbnailClicked(const QModelIndex& index);
    void onSignatureCustomContextMenuRequested(const QPoint& pos);
    void onOutlineTreeViewContextMenuRequested(const QPoint& pos);
    void onNotesTreeViewContextMenuRequested(const QPoint& pos);
    void onOutlineItemsChanged();
    void onBookmarkActivated(int index, PDFBookmarkManager::Bookmark bookmark);
    void onBookmarsCurrentIndexChanged(const QModelIndex& current, const QModelIndex& previous);
    void onBookmarkClicked(const QModelIndex& index);
    void onNotesItemClicked(const QModelIndex& index);
    void onNotesSelectionChanged();
    void onAnnotationSelectionChanged();

    // File Access page
    void createFileAccessPage();
    void updateRecentFiles();
    void onRecentFileActivated(QListWidgetItem* item);

    // Page operations of the thumbnails
    void createThumbnailActions();
    void updateThumbnailActions();
    void onThumbnailsContextMenuRequested(const QPoint& pos);
    void onThumbnailActionCutPages();
    void onThumbnailActionCopyPages();
    void onThumbnailActionPastePages();
    void onThumbnailActionInsertBlankPages();
    void onThumbnailActionInsertPages();
    void onThumbnailActionExtractPages();
    void onThumbnailActionReplacePages();
    void onThumbnailActionDeletePages();
    void rotateSelectedPages(int angle);
    void onThumbnailActionRenamePageLabel();
    void onThumbnailActionResetPageLabels();

    /// Opens a PDF document chosen by the user and asks for its pages.
    /// Returns false, when the user cancelled the operation.
    bool chooseSourcePages(const QString& title, QSharedPointer<pdf::PDFDocument>& sourceDocument, std::vector<pdf::PDFInteger>& sourcePages);

    /// Shows the error of the operation, or sends the modified document
    /// and selects \p selectedPages in the thumbnails
    void finishPageOperation(const pdf::PDFOperationResult& result, pdf::PDFDocument&& document, std::vector<pdf::PDFInteger> selectedPages);

    // Outline item actions (created once, shared between the context menu and,
    // once registered with the action manager, keyboard shortcuts)
    void createOutlineActions();
    void updateOutlineActions();
    QModelIndex getCurrentOutlineSourceIndex() const;
    int countInheritableZoomLinks() const;

    void onOutlineActionFollow();
    void onOutlineActionInsert();
    void onOutlineActionDelete();
    void onOutlineActionRename();
    void onOutlineActionMoveUp();
    void onOutlineActionMoveDown();
    void onOutlineActionMoveLeft();
    void onOutlineActionMoveRight();
    void onOutlineItemEditorClosed(QWidget* editor, QAbstractItemDelegate::EndEditHint hint);
    void onOutlineModelAboutToBeReset();
    void onOutlineActionFontBold();
    void onOutlineActionFontItalic();
    void onOutlineActionSetTargetNamedDestination();
    void onOutlineActionSetTargetByType();
    void onOutlineActionInheritZoom();
    void onOutlineActionInheritZoomForAllChapters();

    /// Creates a new outline item pointing to the currently viewed page, places
    /// it after the currently selected item (or at the end of the outline, when
    /// nothing is selected) and starts editing of its title.
    void insertOutlineItem();

    /// Moves the currently selected outline item, so it becomes a child
    /// of \p destinationSourceParent at the given row.
    void moveOutlineItem(const QModelIndex& destinationSourceParent, int destinationRow);

    /// Returns text selected in the document, adjusted to be used as a title
    /// of the outline item. Empty string is returned, when nothing is selected.
    /// \param pageIndices Pages, on which the selected text is accepted. Text
    ///        selected on other pages is ignored, because the selection
    ///        survives scrolling to a completely different page.
    QString getSelectedTextAsOutlineItemTitle(const std::vector<pdf::PDFInteger>& pageIndices) const;

    /// Finishes the creation of an outline item, which is being named by the
    /// user. Item is either committed to the document, or, when the naming has
    /// been cancelled or no title has been given, removed again. Does nothing,
    /// when no item is being created.
    /// \param hint Hint, with which the item's editor has been closed
    void finishOutlineItemCreation(QAbstractItemDelegate::EndEditHint hint);

    /// Propagates outline changes, which have been deferred while a new item
    /// was being created, to the document.
    void commitOutlineChanges();

    /// Clears the outline search filter, so that all outline items are visible.
    /// Outline is edited in the source model, so items hidden by the filter
    /// would be modified without the user seeing it.
    void clearOutlineFilter();

    struct PageInfo
    {
        QToolButton* button = nullptr;
        QWidget* page = nullptr;
    };

    bool saveAttachmentToFile(const pdf::PDFFileSpecification* fileSpecification, const QString& fileName);
    void openAttachment(const pdf::PDFFileSpecification* fileSpecification);

    Ui::PDFSidebarWidget* ui;
    pdf::PDFDrawWidgetProxy* m_proxy;
    PDFTextToSpeech* m_textToSpeech;
    pdf::PDFCertificateStore* m_certificateStore;
    PDFBookmarkManager* m_bookmarkManager;
    PDFViewerSettings* m_settings;
    pdf::PDFOutlineTreeItemModel* m_outlineTreeModel;
    QSortFilterProxyModel* m_outlineSortProxyTreeModel;
    pdf::PDFThumbnailsItemModel* m_thumbnailsModel;
    pdf::PDFOptionalContentTreeItemModel* m_optionalContentTreeModel;
    PDFBookmarkItemModel* m_bookmarkItemModel;
    QStandardItemModel* m_notesTreeModel;
    QSortFilterProxyModel* m_notesSortProxyTreeModel;
    const pdf::PDFDocument* m_document;
    pdf::PDFOptionalContentActivity* m_optionalContentActivity;
    pdf::PDFAttachmentsTreeItemModel* m_attachmentsTreeModel;
    std::map<Page, PageInfo> m_pageInfo;
    std::vector<pdf::PDFSignatureVerificationResult> m_signatures;
    std::vector<pdf::PDFCertificateInfo> m_certificateInfos;
    std::vector<std::pair<pdf::PDFObjectReference, pdf::PDFInteger>> m_markupAnnotations;
    Page m_currentPage = Invalid;

    /// Page chosen by the user. It is kept for the next documents (it is also
    /// stored in the settings), so the sidebar doesn't jump to the page
    /// preferred by the document (for example, Visibility of a CAD drawing).
    Page m_userSelectedPage = Thumbnails;
    bool m_editable = false;

    // File Access page
    PDFRecentFileManager* m_recentFileManager = nullptr;
    QToolButton* m_fileAccessButton = nullptr;
    QWidget* m_fileAccessPage = nullptr;
    QListWidget* m_recentFilesListWidget = nullptr;

    // Page operations of the thumbnails
    QAction* m_thumbnailActionCut = nullptr;
    QAction* m_thumbnailActionCopy = nullptr;
    QAction* m_thumbnailActionPaste = nullptr;
    QAction* m_thumbnailActionInsertBlank = nullptr;
    QAction* m_thumbnailActionInsertPages = nullptr;
    QAction* m_thumbnailActionExtract = nullptr;
    QAction* m_thumbnailActionReplace = nullptr;
    QAction* m_thumbnailActionDelete = nullptr;
    QAction* m_thumbnailActionRotateClockwise = nullptr;
    QAction* m_thumbnailActionRotateCounterclockwise = nullptr;
    QAction* m_thumbnailActionRotate180 = nullptr;
    QAction* m_thumbnailActionRenameLabel = nullptr;
    QAction* m_thumbnailActionResetLabels = nullptr;
    std::vector<QAction*> m_thumbnailActions;
    std::vector<QAction*> m_thumbnailAdditionalActions;

    /// Pages copied by Cut / Copy Pages (document is immutable, so the copied
    /// version of the document is kept together with the page indices)
    QSharedPointer<pdf::PDFDocument> m_pageClipboardDocument;
    std::vector<pdf::PDFInteger> m_pageClipboardPages;
    bool m_bookmarkChangeInProgress = false;
    bool m_notesSelectionChangeInProgress = false;

    // Outline item actions (valid only when outline editing is enabled)
    QAction* m_outlineActionFollow = nullptr;
    QAction* m_outlineActionDelete = nullptr;
    QAction* m_outlineActionInsert = nullptr;
    QAction* m_outlineActionRename = nullptr;
    QAction* m_outlineActionMoveUp = nullptr;
    QAction* m_outlineActionMoveDown = nullptr;
    QAction* m_outlineActionMoveLeft = nullptr;
    QAction* m_outlineActionMoveRight = nullptr;
    QAction* m_outlineActionFontBold = nullptr;
    QAction* m_outlineActionFontItalic = nullptr;
    QAction* m_outlineActionSetTargetNamedDestination = nullptr;
    QAction* m_outlineActionSetTargetFitPage = nullptr;
    QAction* m_outlineActionSetTargetFitPageHorizontally = nullptr;
    QAction* m_outlineActionSetTargetFitPageVertically = nullptr;
    QAction* m_outlineActionSetTargetFitRectangle = nullptr;
    QAction* m_outlineActionSetTargetFitBoundingBox = nullptr;
    QAction* m_outlineActionSetTargetFitBoundingBoxHorizontally = nullptr;
    QAction* m_outlineActionSetTargetFitBoundingBoxVertically = nullptr;
    QAction* m_outlineActionSetTargetXYZ = nullptr;
    QAction* m_outlineActionInheritZoom = nullptr;
    QAction* m_outlineActionInheritZoomForAllChapters = nullptr;
    std::vector<QAction*> m_outlineSetTargetActions;
    std::vector<QAction*> m_outlineActions;

    /// Item, which has just been created and is being named by the user. When
    /// the user cancels the editing, or leaves the title empty, then the item
    /// is removed again, so an accidentally triggered action leaves no trace.
    QPersistentModelIndex m_newOutlineItemIndex;

    /// True, when a new outline item is being inserted into the outline model.
    /// Together with the index of the created item it marks the period, in
    /// which the outline changes are not propagated to the document.
    bool m_isOutlineItemBeingCreated = false;

    /// True, when the outline has been changed, but the change hasn't been
    /// propagated to the document yet, because a new item is being created.
    bool m_isOutlineChangeDeferred = false;
};

}   // namespace pdfviewer

#endif // PDFSIDEBARWIDGET_H
