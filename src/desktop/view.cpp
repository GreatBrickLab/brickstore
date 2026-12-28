#include <QPainterPath>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <cmath>
#include <algorithm>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include <QStyle>
#include <QStyleFactory>
#include <QStyledItemDelegate>
#include <QProxyStyle>
#include <QLayout>
#include "flowlayout.h"
#include <QLabel>
#include <QApplication>
#include <QValidator>
#include <QClipboard>
#include <QCursor>
#include <QTableView>
#include <QStackedWidget>
#include <QListWidget>
#include <QLineEdit>
#include <QScrollArea>
#include <QSizeGrip>
#include <QSlider>
#include <QWheelEvent>
#include <QHideEvent>
#include <QShowEvent>
#include <QBuffer>
#if defined(BS_HAS_QT_MULTIMEDIA)
#include <QAudioFormat>
#include <QAudioSink>
#include <QMediaDevices>
#include <QAudioDevice>
#endif
#include <functional>
#include <QHeaderView>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QPrinter>
#include <QPrintDialog>
#include <QScrollBar>
#include <QMenu>
#include <QAction>
#include <QPainter>
#include <QRegularExpression>
#include <QDebug>
#include <QColorDialog>
#include <QProgressBar>
#include <QStackedLayout>
#include <QButtonGroup>
#include <QCompleter>
#include <QStringListModel>
#include <QFileInfo>
#include <QMessageBox>
#include <QMenu>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QPixmap>
#include <QFrame>
#include <QPointer>

#include <QCoro/QCoroSignal>

#include "bricklink/io.h"
#include "common/actionmanager.h"
#include "common/config.h"
#include "common/document.h"
#include "common/documentmodel.h"
#include "common/documentio.h"
#include "common/uihelpers.h"
#include "common/script.h"
#include "utility/exception.h"
#include "utility/utility.h"
#include "databaseresetguard.h"
#include "documentdelegate.h"
#include "mainwindow.h"
#include "headerview.h"
#include <QWidgetAction>
#include "bricklink/core.h"
#include "bricklink/picture.h"
#include "bricklink/priceguide.h"
#include "bricklink/relationship.h"
#include "common/currency.h"
#include <QGridLayout>
#include <QToolButton>
#include <QCheckBox>
#include "view.h"
#include "cockpitsounds.h"
#include "view_p.h"

#include "printdialog.h"
#include "selectdocumentdialog.h"
#include "settopriceguidedialog.h"
#include "incdecpricesdialog.h"
#include "tierpricesdialog.h"
#include "importinventorydialog.h"


using namespace std::chrono_literals;
using namespace std::placeholders;


///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////


ColumnChangeWatcher::ColumnChangeWatcher(View *view, HeaderView *header)
    : QObject(view)
    , m_view(view)
    , m_header(header)
{
    // UI -> Document
    // redirect the signals, so that we can block them while we are applying new values
    connect(header, &HeaderView::sectionMoved,
            this, &ColumnChangeWatcher::internalColumnMoved);
    connect(this, &ColumnChangeWatcher::internalColumnMoved,
            this, [this](int logical, int oldVisual, int newVisual) {
        Q_ASSERT(!m_moving);
        m_moving = true;
        m_view->document()->moveColumn(logical, oldVisual, newVisual);
    });
    connect(header, &HeaderView::sectionResized,
            this, &ColumnChangeWatcher::internalColumnResized);
    connect(this, &ColumnChangeWatcher::internalColumnResized,
            this, [this](int logical, int oldSize, int newSize) {
        if (oldSize && newSize) {
            Q_ASSERT(!m_resizing);
            m_resizing = true;
            m_view->document()->resizeColumn(logical, oldSize, newSize);
        } else {
            Q_ASSERT(!m_hiding);
            m_hiding = true;
            m_view->document()->hideColumn(logical, oldSize == 0, newSize == 0);
        }
    });

    // Document -> UI
    connect(view->document(), &Document::columnPositionChanged,
            this, &ColumnChangeWatcher::moveColumn);
    connect(view->document(), &Document::columnSizeChanged,
            this, &ColumnChangeWatcher::resizeColumn);
    connect(view->document(), &Document::columnHiddenChanged,
            this, &ColumnChangeWatcher::hideColumn);

    // Set initial state in the HeaderView
    m_header->setSortColumns(view->model()->sortColumns());
    auto columnData = view->document()->columnLayout();

    for (int vi = 0; vi < DocumentModel::FieldCount; ++vi) {
        int li;
        for (li = 0; li < columnData.count(); ++li) {
            if (columnData.value(li).m_visualIndex == vi)
                break;
        }
        if (li >= columnData.count()) // ignore columns that we don't know about yet
            continue;

        const auto &data = columnData.value(li);

        moveColumn(li, data.m_visualIndex);
        resizeColumn(li, data.m_size);
        hideColumn(li, data.m_hidden);
    }
    // hide columns that got added after this was saved
    for (int li = int(columnData.count()); li < DocumentModel::FieldCount; ++li)
        hideColumn(li, true);

    QVector<int> v2l, l2v;
    v2l.resize(columnData.count());
    l2v.resize(columnData.count());

    for (int li = 0; li < columnData.size(); ++li) {
        l2v[li] = columnData[li].m_visualIndex;
        v2l[l2v[li]] = li;
    }
}

void ColumnChangeWatcher::moveColumn(int logical, int newVisual)
{
    if (m_moving) {
        m_moving = false;
        return;
    }
    disable();
    m_header->moveSection(m_header->visualIndex(logical), newVisual);
    enable();
}

void ColumnChangeWatcher::resizeColumn(int logical, int newSize)
{
    if (m_resizing) {
        m_resizing = false;
        return;
    }
    disable();
    m_header->resizeSection(logical, newSize);
    enable();
}

void ColumnChangeWatcher::hideColumn(int logical, bool newHidden)
{
    if (m_hiding) {
        m_hiding = false;
        return;
    }
    disable();
    m_header->setSectionHidden(logical, newHidden);
    enable();
}

void ColumnChangeWatcher::enable()
{
    blockSignals(false);
}

void ColumnChangeWatcher::disable()
{
    blockSignals(true);
}


///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////


TableView::TableView(QWidget *parent)
    : QTableView(parent)
    , m_view(qobject_cast<View *>(parent))
{
    updateMinimumSectionSize();
}

void TableView::editCurrentItem(int column)
{
    auto idx = currentIndex();
    if (!idx.isValid())
        return;
    idx = idx.siblingAtColumn(column);
    QKeyEvent kp(QEvent::KeyPress, Qt::Key_Execute, Qt::NoModifier);
    edit(idx, AllEditTriggers, &kp);
}

void TableView::updateMinimumSectionSize()

{
    int s = std::max(16, fontMetrics().height() * 2);
    horizontalHeader()->setMinimumSectionSize(s);
    setIconSize({ s, s });
}

void TableView::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::FontChange)
        updateMinimumSectionSize();
    QTableView::changeEvent(e);
}

bool TableView::event(QEvent *e)
{
    // In Sorting Cockpit, Del soft-deletes. The window-wide edit_delete shortcut
    // would otherwise consume Del first and permanently remove the row.
    if (e->type() == QEvent::ShortcutOverride && m_view && m_view->isCockpitMode()) {
        auto *ke = static_cast<QKeyEvent *>(e);
        if (ke->key() == Qt::Key_Delete && ke->modifiers() == Qt::NoModifier && state() != EditingState) {
            e->accept();
            return true;
        }
    }
    return QTableView::event(e);
}

void TableView::keyPressEvent(QKeyEvent *e)
{

    // QAbstractItemView thinks it is a good idea to handle 'copy', but we don't want that
    if (e == QKeySequence::Copy) {
        e->ignore();
        return;
    }

    // Fast Sorting Cockpit keyboard stepping when no cell editor is open
    if (m_view && m_view->isCockpitMode() && (state() != EditingState)
        && (e->modifiers() == Qt::NoModifier || e->modifiers() == Qt::ShiftModifier || e->modifiers() == Qt::KeypadModifier)) {
        const int key = e->key();
        if (key == Qt::Key_Plus || key == Qt::Key_Equal) {
            if (m_view->stepSelectedLotQuantity(+1)) {
                e->accept();
                return;
            }
        } else if (key == Qt::Key_Minus || key == Qt::Key_Underscore) {
            if (m_view->stepSelectedLotQuantity(-1)) {
                e->accept();
                return;
            }
        } else if (key == Qt::Key_C && e->modifiers() == Qt::NoModifier) {
            m_view->requestColorSearch();
            e->accept();
            return;
        } else if (key == Qt::Key_Delete) {
            if (m_view->softDeleteSelectedLots()) {
                e->accept();
                return;
            }
        } else if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            bool handled = false;
            emit m_view->confirmPreviewSwapRequested(&handled);
            if (handled) {
                e->accept();
                return;
            }
        }
    }

    QTableView::keyPressEvent(e);

#if !defined(Q_OS_MACOS)
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        if (state() != EditingState) {
            if (edit(currentIndex(), EditKeyPressed, e))
                e->accept();
        }
    }
#endif
}

QModelIndex TableView::moveCursor(CursorAction cursorAction, Qt::KeyboardModifiers modifiers)
{
    // QTableView maps Home/End to left/right, but we want top/bottom instead
    if (cursorAction == MoveHome || cursorAction == MoveEnd)
        modifiers ^= Qt::ControlModifier;

    return QTableView::moveCursor(cursorAction, modifiers);
}


///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////


void View::setActive(bool active)
{
    Q_ASSERT(active == !m_actionConnectionContext);

    if (active) {
        m_actionConnectionContext = ActionManager::inst()->connectActionTable(m_actionTable);

        connect(m_document, &Document::ensureVisible,
                m_actionConnectionContext, [this](const QModelIndex &idx, bool centerItem) {
            m_table->scrollTo(idx, centerItem ? QAbstractItemView::PositionAtCenter
                                             : QAbstractItemView::EnsureVisible);
        });
        deselectHiddenRows(); // the selection is shared with the other views on this document

    } else {
        delete m_actionConnectionContext;
        m_actionConnectionContext = nullptr;
    }
    m_table->setAutoScroll(active);
}

const QHeaderView *View::headerView() const
{
    return m_header;
}

void View::setLatestRow(int row)
{
    if (row >= 0) {
        m_latest_row = row;
        m_latest_timer->start();
    }
}


View::View(Document *document, QWidget *parent)
    : QWidget(parent)
    , m_document(document)
    , m_sizeGrip(new QSizeGrip(this))
{
    Q_ASSERT(document && document->model());

    //qWarning() << "+" << this;

    m_model = document->model();

    connect(m_document, &Document::closeAllViewsForDocument,
            this, [this]() { delete this; });

    m_latest_row = -1;
    m_latest_timer = new QTimer(this);
    m_latest_timer->setSingleShot(true);
    m_latest_timer->setInterval(100ms);

    m_actionTable = {
        { "edit_partoutitems", [this](bool) { partOutItems(); } },
        { "edit_copy_fields", [this](bool) -> QCoro::Task<> {
              QPointer<SelectCopyMergeDialog> dlg = new SelectCopyMergeDialog(
                  model(),
                  tr("Select the document that should serve as a source to fill in the corresponding fields in the current document"),
                  tr("Choose how fields are getting copied or merged."), this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->show();

              int result = co_await qCoro(dlg.get(), &QDialog::finished);
              if (!dlg)
                  co_return;
              dlg->deleteLater();
              if (result == QDialog::Accepted) {
                  LotList lots = dlg->lots();
                  if (!lots.empty()) {
                      m_model->adjustLotCurrencyToModel(lots, dlg->currencyCode());
                      m_document->copyFields(lots, dlg->fieldMergeModes());
                  }
                  qDeleteAll(lots);
              }
          } },
        { "edit_subtractitems", [this](bool) -> QCoro::Task<> {
              QPointer<SelectDocumentDialog> dlg = new SelectDocumentDialog(
                  model(), tr("Which items should be subtracted from the current document:"), this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->show();

              int result = co_await qCoro(dlg.get(), &QDialog::finished);
              if (!dlg)
                  co_return;
              dlg->deleteLater();
              if (result == QDialog::Accepted) {
                  LotList lots = dlg->lots();
                  if (!lots.empty())
                      m_document->subtractItems(lots);
                  qDeleteAll(lots);
              }
          } },
        { "edit_price_to_priceguide", [this](bool) -> QCoro::Task<> {
              Q_ASSERT(!selectedLots().isEmpty());
              //Q_ASSERT(m_setToPG.isNull());

              QPointer<SetToPriceGuideDialog> dlg = new SetToPriceGuideDialog(this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->show();

              int result = co_await qCoro(dlg.get(), &QDialog::finished);
              if (!dlg)
                  co_return;
              dlg->deleteLater();
              if (result == QDialog::Accepted) {
                  m_document->setPriceToGuide(dlg->time(), dlg->price(), dlg->forceUpdate(),
                                              dlg->noPriceGuideOption());
              }
          } },
        { "edit_price_inc_dec", [this](bool) -> QCoro::Task<> {
              bool showTiers = !m_header->isSectionHidden(DocumentModel::TierQ1);
              QPointer<IncDecPricesDialog> dlg = new IncDecPricesDialog(
                  tr("Increase or decrease the prices of the selected items by"),
                  showTiers, m_model->currencyCode(), this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->show();

              int result = co_await qCoro(dlg.get(), &QDialog::finished);
              if (!dlg)
                  co_return;
              dlg->deleteLater();
              if (result == QDialog::Accepted)
                  m_document->priceAdjust(dlg->isFixed(), dlg->value(), dlg->applyToTiers());
          } },
        { "edit_tierprice_relative", [this](bool) -> QCoro::Task<> {
             Q_ASSERT(!selectedLots().isEmpty());

             QPointer<TierPricesDialog> dlg = new TierPricesDialog(this);
             dlg->setWindowModality(Qt::ApplicationModal);
             dlg->show();

             int result = co_await qCoro(dlg.get(), &QDialog::finished);
             if (!dlg)
                 co_return;
             dlg->deleteLater();
             if (result == QDialog::Accepted)
                 m_document->setRelativeTierPrices(dlg->percentagesOff());
         } },
        { "edit_cost_inc_dec", [this](bool) -> QCoro::Task<> {
              QPointer<IncDecPricesDialog> dlg = new IncDecPricesDialog(
                  tr("Increase or decrease the costs of the selected items by"),
                  false, m_model->currencyCode(), this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->show();

              int result = co_await qCoro(dlg.get(), &QDialog::finished);
              if (!dlg)
                  co_return;
              dlg->deleteLater();
              if (result == QDialog::Accepted)
                  m_document->costAdjust(dlg->isFixed(), dlg->value());
          } },
        { "edit_color", [this](bool) { m_table->editCurrentItem(DocumentModel::Color); } },
        { "edit_item", [this](bool) { m_table->editCurrentItem(DocumentModel::Description); } },

        { "document_print", [this](bool) { print(false); } },
        { "document_print_pdf", [this](bool) { print(true); } },
    };

    setupGroupingUi();

    m_table = new TableView(this);
    m_header = new HeaderView(Qt::Horizontal, m_table);
    m_header->setConfigurable(true);
    m_header->setHighlightSections(false);
    m_header->setSortIndicatorShown(false);
    m_table->setHorizontalHeader(m_header);
    m_table->setCursor(Qt::ArrowCursor);
    m_table->viewport()->setCursor(Qt::ArrowCursor);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->setAutoFillBackground(false);
    m_table->setTabKeyNavigation(true);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    setFocusProxy(m_table);

    m_table->setModel(m_model);
    m_table->setSelectionModel(document->selectionModel());
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this]() {
        // Select All and range selections don't know about rows hidden by the drawer filter or by
        // collapsed groups, but all the bulk actions rely on the selection.
        deselectHiddenRows();
        emit lotSelectionChanged();
    });

    connect(m_header, &HeaderView::isSortedChanged,
            this, [this](bool b) {
        if (b && !model()->isSorted()) {
            model()->reSort();
            m_table->scrollTo(m_document->currentIndex());
        }
    });
    connect(m_model, &DocumentModel::isSortedChanged,
            m_header, [this](bool b) {
        if (b != m_header->isSorted())
            m_header->setSorted(b);
    });
    m_header->setSorted(m_model->isSorted());

    connect(m_header, &HeaderView::sortColumnsChanged,
            this, [this](const QVector<QPair<int, Qt::SortOrder>> &sortColumns) {
        if (model()->sortColumns() != sortColumns) {
            model()->multiSort(sortColumns);
            m_table->scrollTo(m_document->currentIndex());
        }
    });
    connect(m_model, &DocumentModel::sortColumnsChanged,
            m_header, [this](const QVector<QPair<int, Qt::SortOrder>> &sortColumns) {
        if (m_header->sortColumns() != sortColumns)
            m_header->setSortColumns(sortColumns);
    });
    connect(m_header, &HeaderView::visualColumnOrderChanged,
            this, &View::currentColumnOrderChanged);

    connect(m_document, &Document::resizeColumnsToContents,
            m_table, &QTableView::resizeColumnsToContents);

    auto *dd = new DocumentDelegate(m_table);
    dd->setCockpitView(this);
    m_delegate = dd;
    m_table->setItemDelegate(dd);
    m_table->viewport()->setMouseTracking(true);
    m_table->viewport()->installEventFilter(this);
    m_table->verticalHeader()->setDefaultSectionSize(dd->defaultItemHeight(m_table));

    m_blockOverlay = new QFrame(this);
    m_blockOverlay->setAutoFillBackground(true);
    m_blockOverlay->setFrameStyle(int(QFrame::StyledPanel) | int(QFrame::Raised));
    m_blockOverlay->hide();

    auto blockLayout = new QGridLayout(m_blockOverlay);
    blockLayout->setColumnStretch(0, 1);
    m_blockTitle = new QLabel();
    blockLayout->addWidget(m_blockTitle, 0, 0, 1, 2, Qt::AlignCenter);
    m_blockProgress = new QProgressBar();
    blockLayout->addWidget(m_blockProgress, 1, 0);
    m_blockCancel = new QToolButton();
    m_blockCancel->setIcon(QIcon::fromTheme(u"process-stop"_qs));
    m_blockCancel->setProperty("iconScaling", true);
    blockLayout->addWidget(m_blockCancel, 1, 1);

    connect(m_latest_timer, &QTimer::timeout,
            this, &View::ensureLatestVisible);
    connect(m_table, &QWidget::customContextMenuRequested,
            this, &View::contextMenu);

    connect(Config::inst(), &Config::measurementSystemChanged,
            m_table->viewport(), QOverload<>::of(&QWidget::update));

    connect(m_document, &Document::titleChanged,
            this, &View::updateCaption);
    connect(m_document, &Document::filePathChanged,
            this, &View::updateCaption);
    connect(m_model, &DocumentModel::modificationChanged,
            this, &View::updateCaption);

    m_ccw = new ColumnChangeWatcher(this, m_header);

    connect(m_document, &Document::blockingOperationActiveChanged,
            this, [this](bool blocked) {
        if (blocked) {
            m_blockTitle->setText(m_document->blockingOperationTitle());
            m_blockProgress->setRange(0, 0);
        } else {
            m_blockTitle->clear();
            m_blockProgress->reset();
        }
        repositionBlockOverlay();
    repositionMinifigBreakdownPanel();
        m_blockOverlay->setVisible(blocked);
        m_blockOverlay->updateGeometry();
        m_blockOverlay->repaint();
        if (blocked)
            m_table->clearFocus();
        else
            m_table->setFocus();
        m_table->setEnabled(!blocked);
    });
    connect(m_document, &Document::blockingOperationTitleChanged,
            this, [this](const QString &t) {
        m_blockTitle->setText(t);
        repositionBlockOverlay();
    });
    connect(m_document, &Document::blockingOperationCancelableChanged,
            this, [this](bool b) { m_blockCancel->setEnabled(b); });
    connect(m_document, &Document::blockingOperationProgress,
            this, [this](int done, int total) {
        if (m_blockProgress->maximum() != total)
            m_blockProgress->setRange(0, total);
        m_blockProgress->setValue(done);
    });
    connect(m_blockCancel, &QToolButton::clicked,
            this, [this]() { m_document->cancelBlockingOperation(); });

    auto rhp = Config::inst()->rowHeightPercent();
    if (rhp != 100)
        m_rowHeightFactor = double(rhp) / 100.;
    connect(Config::inst(), &Config::rowHeightPercentChanged,
            this, [this, dd](int) {
        m_table->verticalHeader()->setDefaultSectionSize(dd->defaultItemHeight(m_table));
    });
    new EventFilter(m_table->viewport(), { QEvent::Wheel, QEvent::NativeGesture },
                    std::bind(&View::zoomFilter, this, _1, _2));
    connect(m_table->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() { repositionMinifigBreakdownPanel(); });
    connect(m_table->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this]() { repositionMinifigBreakdownPanel(); });

    connect(m_model, &QAbstractItemModel::layoutAboutToBeChanged, this, [this]() { noteSelectionBeforeLayoutChange(); });
    auto scheduleRebuildGroups = [this]() {
        pruneLotScanMeta();
        selectRowAfterDelete();
        autoRestoreActiveDrawerFromModel();
        if (m_groupBy != GroupBy::None)
            rebuildGroups();
        else if (m_drawerFilter.has_value())
            applyGroupRowVisibility();
    };
    m_autoPriceEnabled = Config::inst()->value(u"MainWindow/SortingCockpit/AutoPrice"_qs, true).toBool();
    m_autoPriceTime = savedAutoPriceTime();
    m_autoPriceType = savedAutoPriceType();
    m_autoPriceConditionMode = savedAutoPriceConditionMode();
    m_drawerModeEnabled = Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool();
    m_remarkLockEnabled = Config::inst()->value(u"MainWindow/SortingCockpit/RemarkLock"_qs, false).toBool();
    m_autoApplyColorEnabled = Config::inst()->value(u"MainWindow/SortingCockpit/AutoApplyBrickognizeColor"_qs, false).toBool();

    connect(m_table, &QTableView::clicked, this, [this](const QModelIndex &idx) {
        if (!m_cockpitMode || !idx.isValid())
            return;
        if (idx.column() == DocumentModel::Color) {
            showQuickColorPopup(idx);
        } else if (idx.column() == DocumentModel::Picture) {
            showAlternatePartPopup(idx);
        } else if (idx.column() == DocumentModel::Status) {
            if (auto *lot = m_model->lot(idx))
                toggleSoftDeleteLot(lot);
        } else if (idx.column() == DocumentModel::Description) {
            if (auto *lot = m_model->lot(idx); lot && lot->item()) {
                const QRect cellRect = m_table->visualRect(idx);
                const QPoint vpPos = m_table->viewport()->mapFromGlobal(QCursor::pos());
                const bool hasMinifig = (lot->item()->itemTypeId() == 'M' && lot->item()->hasInventory());
                if (m_delegate && m_delegate->seeSimilarButtonRect(cellRect, hasMinifig).contains(vpPos)) {
                    emit showInCatalogRequested(lot->item());
                } else if (hasMinifig && vpPos.x() >= (cellRect.right() - 36) && cellRect.contains(vpPos)) {
                    toggleMinifigBreakdown(lot);
                }
            }
        }
    });
    connect(this, &View::lotAdded, this, [this](BrickLink::Lot *lot) {
        if (!m_cockpitMode || !m_autoPriceEnabled || !lot || !m_model || !m_model->index(lot).isValid())
            return;
        if (!qFuzzyIsNull(lot->price()) || m_manualPriceLots.contains(lot))
            return;
        QTimer::singleShot(0, this, [this, lot]() {
            if (m_cockpitMode && m_autoPriceEnabled && m_model && m_model->index(lot).isValid()
                && qFuzzyIsNull(lot->price()) && !m_manualPriceLots.contains(lot)) {
                requestAutoPriceForLot(lot, false);
            }
        });
    });

    connect(m_model, &QAbstractItemModel::rowsInserted, this, [this, scheduleRebuildGroups](const QModelIndex &, int first, int last) {
        scheduleRebuildGroups();
        if (m_cockpitMode && m_model) {
            for (int row = first; row <= last; ++row) {
                if (auto *lot = m_model->lot(m_model->index(row, 0))) {
                    if (m_autoPriceEnabled && qFuzzyIsNull(lot->price()) && !m_manualPriceLots.contains(lot)) {
                        QTimer::singleShot(0, this, [this, lot]() {
                            if (m_cockpitMode && m_autoPriceEnabled && m_model && m_model->index(lot).isValid()
                                && qFuzzyIsNull(lot->price()) && !m_manualPriceLots.contains(lot)) {
                                requestAutoPriceForLot(lot, false);
                            }
                        });
                    }
                }
            }
        }
    });
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, scheduleRebuildGroups);
    connect(m_model, &QAbstractItemModel::dataChanged, this, [this, scheduleRebuildGroups]() {
        scheduleRebuildGroups();
        trackPriceChanges();
    });
    // This is also emitted from within QUndoCommand::redo() and undo(), so nothing in here may push
    // an undo command. The color lock is applied by applyColorLockBeforeAdd() for that reason.
    connect(m_model, &QAbstractItemModel::layoutChanged, this, [this, scheduleRebuildGroups]() {
        QVector<BrickLink::Lot *> newlyAdded;
        if (m_cockpitMode && m_model) {
            for (BrickLink::Lot *lot : m_model->lots()) {
                if (lot && !m_lotsBeforeLayoutChange.contains(lot)) {
                    if (m_autoPriceEnabled && qFuzzyIsNull(lot->price()) && !m_manualPriceLots.contains(lot))
                        newlyAdded.append(lot);
                }
            }
        }
        scheduleRebuildGroups();
        for (BrickLink::Lot *lot : newlyAdded) {
            QTimer::singleShot(0, this, [this, lot]() {
                if (m_cockpitMode && m_autoPriceEnabled && m_model && m_model->index(lot).isValid()
                    && qFuzzyIsNull(lot->price()) && !m_manualPriceLots.contains(lot)) {
                    requestAutoPriceForLot(lot, false);
                }
            });
        }
    });
    connect(m_model, &QAbstractItemModel::modelReset, this, scheduleRebuildGroups);

    m_autoPriceTimer = new QTimer(this);
    m_autoPriceTimer->setSingleShot(true);
    m_autoPriceTimer->setInterval(0);
    connect(m_autoPriceTimer, &QTimer::timeout, this, &View::pushResolvedAutoPrices);
    connect(m_model->undoStack(), &QUndoStack::indexChanged, this, [this]() {
        if (!m_resolvedAutoPrices.isEmpty())
            m_autoPriceTimer->start();
    });
    m_priceStatesCurrency = m_model->currencyCode();
    pruneLotScanMeta(); // also records the initial price states

    autoRestoreActiveDrawerFromModel();
    updateCaption();

    languageChange();
}

View::~View()
{
    delete m_actionConnectionContext;
    m_actionConnectionContext = nullptr;
    //qWarning() << "~" << this;
}

const BrickLink::LotList &View::selectedLots() const
{
    return m_document->selectedLots();
}

void View::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange)
        languageChange();
    else if (e->type() == QEvent::ApplicationPaletteChange && m_cockpitMode)
        applyCockpitTableStyle();
    QWidget::changeEvent(e);
}

void View::languageChange()
{
    m_blockCancel->setToolTip(tr("Cancel the currently running blocking operation"));
    if (m_groupByLabel)
        m_groupByLabel->setText(tr("Group by:"));
    if (m_groupCombo) {
        m_groupCombo->setItemText(0, tr("None"));
        m_groupCombo->setItemText(1, tr("Drawer (Remarks)"));
        m_groupCombo->setItemText(2, tr("Color"));
        m_groupCombo->setItemText(3, tr("Category"));
        m_groupCombo->setItemText(4, tr("Condition"));
        m_groupCombo->setItemText(5, tr("Item Type"));
    }
    if (m_expandAllBtn)
        m_expandAllBtn->setText(tr("Expand All"));
    if (m_collapseAllBtn)
        m_collapseAllBtn->setText(tr("Collapse All"));
    if (m_groupBy != GroupBy::None)
        rebuildGroups();
    updateCaption();
}

void View::updateCaption()
{
    QString cap = m_document->filePathOrTitle();
    if (cap.isEmpty())
        cap = tr("Untitled");

    cap += u"[*]";

    setWindowTitle(cap);
    setWindowModified(m_model->isModified());
}

void View::ensureLatestVisible()
{
    if (m_latest_row >= 0) {
        int xOffset = m_table->horizontalScrollBar()->value();
        m_table->scrollTo(m_model->index(m_latest_row, m_header->logicalIndexAt(-xOffset)));
        m_latest_row = -1;
    }
}

QCoro::Task<> View::partOutItems()
{
    const auto selection = selectedLots();

    if (selection.count() >= 1) {
        auto pom = Config::inst()->partOutMode();
        bool inplace = (pom == Config::PartOutMode::InPlace);
        int oldCurrentColumn = m_document->currentIndex().column();

        if (pom == Config::PartOutMode::Ask) {
            switch (co_await UIHelpers::question(tr("Should the selected items be parted out into the current document, replacing the selected items?"),
                                                 UIHelpers::Yes | UIHelpers::No | UIHelpers::Cancel,
                                                 UIHelpers::Yes)) {
            case UIHelpers::Cancel:
                co_return;
            case UIHelpers::Yes:
                inplace = true;
                break;
            default:
                break;
            }
        }

        if (inplace)
            m_model->beginMacro();

        int partcount = 0;
        BrickLink::LotList inplaceLots;

        for (Lot *lot : selection) {
            if (!lot->item() || !lot->item()->hasInventory())
                continue;

            BrickLink::Status status = lot->status();
            int quantity = lot->quantity();
            auto condition = lot->condition();
            BrickLink::PartOutTraits partOutTraits = { };
            BrickLink::Status extraParts = BrickLink::Status::Extra;

            if (lot->item()->partOutTraits()) {
                QPointer<ImportInventoryDialog> dlg = new ImportInventoryDialog(
                    lot->item(), quantity, condition, this);
                dlg->setWindowModality(Qt::ApplicationModal);
                dlg->show();
                int result = co_await qCoro(dlg.get(), &QDialog::finished);
                if (!dlg)
                    co_return;
                dlg->deleteLater();
                if (result != QDialog::Accepted)
                    continue;

                quantity = dlg->quantity();
                condition = dlg->condition();
                partOutTraits = dlg->partOutTraits();
                extraParts = dlg->extraParts();
            }

            if (inplace) {
                if (quantity) {
                    auto pr = BrickLink::IO::fromPartInventory(lot->item(), lot->color(), quantity,
                                                               condition, extraParts, partOutTraits,
                                                               status);
                    auto newLots = pr.takeLots();
                    if (!newLots.isEmpty()) {
                        inplaceLots.append(newLots);
                        m_model->insertLotsAfter(lot, std::move(newLots));
                        m_model->removeLot(lot);
                        partcount++;
                    }
                }
            } else {
                Document::fromPartInventory(lot->item(), lot->color(), quantity, condition,
                                            extraParts, partOutTraits, status);
            }
        }
        if (inplace) {
            m_model->endMacro(tr("Parted out %n item(s)", nullptr, partcount));

            if (!inplaceLots.isEmpty())
                m_document->selectLots(inplaceLots, inplaceLots.constFirst(), oldCurrentColumn);
        }
    }
    else
        QApplication::beep();
}


void View::contextMenu(const QPoint &pos)
{
    if (!m_contextMenu)
        m_contextMenu = new QMenu(this);
    m_contextMenu->clear();
    QAction *defaultAction = nullptr;

    auto idx = m_table->indexAt(pos);
    if (idx.isValid()) {
        QVector<QByteArray> actionNames;

        switch (idx.column()) {
        case DocumentModel::Status:
            actionNames = { "edit_status_include", "edit_status_exclude", "edit_status_extra", "-",
                            "edit_status_toggle" };
            break;
        case DocumentModel::Picture:
        case DocumentModel::PartNo:
        case DocumentModel::Description:
            actionNames = { "edit_item" };
            break;
        case DocumentModel::Condition:
            actionNames = { "edit_cond_new", "edit_cond_used", "-", "edit_subcond_none",
                            "edit_subcond_sealed", "edit_subcond_complete",
                            "edit_subcond_incomplete" };
            break;
        case DocumentModel::Color:
            actionNames = { "edit_color" };
            break;
        case DocumentModel::QuantityOrig:
        case DocumentModel::QuantityDiff:
        case DocumentModel::Quantity:
            actionNames = { "edit_qty_set", "edit_qty_multiply", "edit_qty_divide" };
            break;
        case DocumentModel::PriceOrig:
        case DocumentModel::PriceDiff:
        case DocumentModel::Price:
        case DocumentModel::Total:
            actionNames = { "edit_price_set", "edit_price_inc_dec", "edit_price_round",
                            "edit_price_to_priceguide" };
            break;
        case DocumentModel::Cost:
            actionNames = { "edit_cost_set", "edit_cost_inc_dec", "edit_cost_round",
                            "edit_cost_spread_price", "edit_cost_spread_weight" };
            break;
        case DocumentModel::Bulk:
            actionNames = { "edit_bulk" };
            break;
        case DocumentModel::Sale:
            actionNames = { "edit_sale" };
            break;
        case DocumentModel::Comments:
            actionNames = { "edit_comment_set", "edit_comment_add", "edit_comment_rem",
                            "edit_comment_clear" };
            break;
        case DocumentModel::Remarks:
            actionNames = { "edit_remark_set", "edit_remark_add", "edit_remark_rem",
                            "edit_remark_clear" };
            break;
        case DocumentModel::Retain:
            actionNames = { "edit_retain_yes", "edit_retain_no", "-", "edit_retain_toggle" };
            break;
        case DocumentModel::Stockroom:
            actionNames = { "edit_stockroom_no", "-", "edit_stockroom_a", "edit_stockroom_b",
                            "edit_stockroom_c" };
            break;
        case DocumentModel::Reserved:
            actionNames = { "edit_reserved" };
            break;
        case DocumentModel::Marker:
            actionNames = { "edit_marker_text", "edit_marker_color", "-", "edit_marker_clear" };
            break;
        case DocumentModel::LotId:
            actionNames = { "edit_lotid_copy", "edit_lotid_clear" };
            break;
        case DocumentModel::TierP1:
        case DocumentModel::TierP2:
        case DocumentModel::TierP3:
            actionNames = { "edit_tierprice_relative" };
            break;
        case DocumentModel::AlternateIds:
            actionNames = { "edit_altid_copy" };
            break;
        }
        for (const auto &actionName : std::as_const(actionNames)) {
            if (actionName == "-")
                m_contextMenu->addSeparator();
            else
                m_contextMenu->addAction(ActionManager::inst()->qAction(actionName.constData()));
        }
    }

    if (idx.isValid()) {
        if (const auto *lot = m_model ? m_model->lot(idx) : nullptr; lot && lot->item()) {
            if (!m_contextMenu->isEmpty())
                m_contextMenu->addSeparator();
            auto *catAct = m_contextMenu->addAction(tr("Show in Catalog (Category & Nearby)"));
            catAct->setObjectName(u"ViewShowInCatalogAction"_qs);
            const auto *itemPtr = lot->item();
            connect(catAct, &QAction::triggered, this, [this, itemPtr]() {
                emit showInCatalogRequested(itemPtr);
            });
        }
    }

    if (!m_contextMenu->isEmpty())
        m_contextMenu->addSeparator();

    const auto actions = MainWindow::inst()->contextMenuActions();
    for (auto action : std::as_const(actions)) {
        if (action)
            m_contextMenu->addAction(action);
        else
            m_contextMenu->addSeparator();
    }
    m_contextMenu->popup(m_table->viewport()->mapToGlobal(pos), defaultAction);
}

void View::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    updateLayoutGeometry();
    repositionBlockOverlay();

    // check if the view borders the windows' bottom right corner
    QPoint listBR = m_table->mapTo(m_table->window(), m_table->rect().bottomRight());
    if ((listBR - m_table->window()->rect().bottomRight()).manhattanLength() < 10)
        m_table->setCornerWidget(m_sizeGrip);
    else
        m_table->setCornerWidget(nullptr);
}

void View::setActiveDrawer(const QString &drawer)
{
    const QString trimmed = drawer.trimmed();
    if (!trimmed.isEmpty()) {
        if (!m_knownDrawers.contains(trimmed))
            m_knownDrawers.append(trimmed);
        m_allowEmptyDrawer = false;
        m_drawerClearedByUser = false;
    } else {
        // Without any remarks in the file, there is nothing that could be restored by mistake
        const bool hasRemarks = m_model && std::any_of(m_model->lots().cbegin(), m_model->lots().cend(),
                                                       [](const BrickLink::Lot *lot) {
            return lot && !lot->remarks().trimmed().isEmpty();
        });
        if (!hasRemarks)
            m_drawerClearedByUser = false;
        else if (!m_activeDrawer.isEmpty())
            m_drawerClearedByUser = true;
    }
    if (m_activeDrawer == trimmed)
        return;
    const bool hadDrawer = !m_activeDrawer.isEmpty();
    m_activeDrawer = trimmed;
    emit activeDrawerChanged(m_activeDrawer);
    if (m_cockpitMode && !trimmed.isEmpty()) {
        bool existsInFile = false;
        if (m_model) {
            for (const BrickLink::Lot *lot : m_model->lots()) {
                if (lot && lot->status() != BrickLink::Status::Exclude
                    && lot->remarks().trimmed().compare(trimmed, Qt::CaseInsensitive) == 0) {
                    existsInFile = true;
                    break;
                }
            }
        }
        if (!existsInFile)
            playFeedbackTone(FeedbackTone::NewDrawer);
        else if (hadDrawer)
            playFeedbackTone(FeedbackTone::DrawerSwitched);
    }
    if (m_groupBy == GroupBy::Remarks)
        rebuildGroups();
}

QString View::suggestNextDrawer(const QString &previous)
{
    const QString trimmed = previous.trimmed();
    if (trimmed.isEmpty())
        return { };

    // Case 1: digits followed by trailing single letter, e.g. a0001-1a -> a0001-1b, a0001-1z -> a0001-2a
    static const QRegularExpression digitsPlusLetter(uR"(^(.*?)([0-9]+)([A-Za-z])$)"_qs);
    if (const auto m = digitsPlusLetter.match(trimmed); m.hasMatch()) {
        const QString prefix = m.captured(1);
        const QString digits = m.captured(2);
        const QChar ch = m.captured(3).at(0);
        const bool isUpper = ch.isUpper();
        const QChar base = isUpper ? QLatin1Char('A') : QLatin1Char('a');
        const QChar last = isUpper ? QLatin1Char('Z') : QLatin1Char('z');

        if (ch < last) {
            return prefix + digits + QChar(ch.unicode() + 1);
        }
        bool ok = false;
        const qint64 num = digits.toLongLong(&ok);
        if (!ok)
            return { };
        return prefix
                + QStringLiteral("%1").arg(num + 1, static_cast<int>(digits.length()), 10, QLatin1Char('0'))
                + base;
    }

    // Case 2: trailing digits, e.g. A1-04 -> A1-05
    static const QRegularExpression trailingDigits(uR"(^(.*?)([0-9]+)$)"_qs);
    if (const auto m = trailingDigits.match(trimmed); m.hasMatch()) {
        const QString prefix = m.captured(1);
        const QString digits = m.captured(2);
        bool ok = false;
        const qint64 num = digits.toLongLong(&ok);
        if (!ok)
            return { };
        return prefix + QStringLiteral("%1").arg(num + 1, static_cast<int>(digits.length()), 10, QLatin1Char('0'));
    }

    // Case 3: trailing standalone letter after a separator, e.g. Bin-a -> Bin-b
    static const QRegularExpression trailingLetter(uR"(^(.+[-_ ])([A-Za-z])$)"_qs);
    if (const auto m = trailingLetter.match(trimmed); m.hasMatch()) {
        const QString prefix = m.captured(1);
        const QChar ch = m.captured(2).at(0);
        const bool isUpper = ch.isUpper();
        const QChar base = isUpper ? QLatin1Char('A') : QLatin1Char('a');
        const QChar last = isUpper ? QLatin1Char('Z') : QLatin1Char('z');
        if (ch < last)
            return prefix + QChar(ch.unicode() + 1);
        return prefix + QString(2, base);
    }

    return { };
}

BrickLink::Lot *View::addComesInItem(const BrickLink::Item *item, const BrickLink::Color *color,
                                    BrickLink::Condition condition, const QString &targetDrawer)
{
    if (!item || !m_model)
        return nullptr;
    const BrickLink::Color *useColor = color;
    if (View::itemUsesNotApplicableColor(item) || !item->itemType() || !item->itemType()->hasColors()) {
        useColor = BrickLink::core()->color(0);
    } else {
        const auto known = item->knownColors();
        if (known.size() == 1) {
            useColor = known.constFirst();
        } else if (!useColor || useColor->id() == 0) {
            if (isColorLockEnabled() && lockedColor())
                useColor = lockedColor();
            else
                useColor = item->defaultColor() ? item->defaultColor() : BrickLink::core()->color(0);
        }
    }
    auto *lot = new BrickLink::Lot(item, useColor);
    lot->setQuantity(1);
    lot->setCondition(condition);
    if (item->itemType() && item->itemType()->hasSubConditions())
        lot->setSubCondition(BrickLink::SubCondition::Complete);
    if (!targetDrawer.isEmpty())
        lot->setRemarks(targetDrawer);
    if (!addLotWithDrawer(lot, true))
        return nullptr; // lot deleted by the empty-drawer guard
    return lastAddedLot();
}

bool View::addLotWithDrawer(BrickLink::Lot *lot, bool merge)
{
    if (!lot || !m_model)
        return false;

    m_lastAddMergedQuantity = 0;

    if (m_cockpitMode && m_drawerModeEnabled && m_activeDrawer.isEmpty() && lot->remarks().isEmpty()
        && !confirmDrawerBeforeAdd()) {
        delete lot;
        return false;
    }

    if ((!m_cockpitMode || m_drawerModeEnabled) && lot->remarks().isEmpty() && !m_activeDrawer.isEmpty())
        lot->setRemarks(m_activeDrawer);

    // This has to happen before the merge matching below, which depends on the final color
    applyColorLockBeforeAdd(lot);

    const QString targetGroupKey = (m_groupBy != GroupBy::None) ? groupKeyForLot(lot) : QString();
    if (!targetGroupKey.isEmpty())
        m_collapsedGroups.remove(targetGroupKey);

    // When a drawer (Remarks) is set and Merge is enabled, only merge into an existing lot
    // in the SAME drawer so parts never silently merge across different drawers. In the Cockpit's
    // Drawer Mode, "no drawer" is a drawer of its own.
    const bool perDrawer = m_cockpitMode && m_drawerModeEnabled;
    if (merge && (perDrawer || !lot->remarks().isEmpty())) {
        const auto &existingLots = m_model->lots();
        for (int i = static_cast<int>(existingLots.size()) - 1; i >= 0; --i) {
            BrickLink::Lot *existing = existingLots.at(i);
            if (DocumentModel::canLotsBeMerged(*lot, *existing)
                && (perDrawer ? (existing->remarks().trimmed() == lot->remarks().trimmed())
                              : (existing->remarks() == lot->remarks()))) {
                const int addedQty = lot->quantity();
                BrickLink::Lot updated(*existing);
                updated.setQuantity(existing->quantity() + addedQty);
                m_model->changeLot(existing, updated);
                delete lot;
                m_lastAddedLot = existing;
                m_lastAddMergedQuantity = addedQty;
                emit lotAdded(existing);
                const QModelIndex idx = m_model->index(existing);
                if (idx.isValid())
                    setLatestRow(idx.row());
                if (m_groupBy != GroupBy::None)
                    rebuildGroups();
                else if (m_drawerFilter.has_value())
                    applyGroupRowVisibility();
                if (m_cockpitMode) {
                    flashLotRow(existing, tr("+%1 (now %2)").arg(addedQty).arg(existing->quantity()));
                    playFeedbackTone(FeedbackTone::MergedPart);
                }
                return true;
            }
        }
        // No matching lot in the same drawer: add as a new row rather than merging into another drawer
        m_lastAddedLot = lot;
        m_model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew)
            .then([view = QPointer<View>(this)](int lastAddedRow) {
                if (view && lastAddedRow >= 0) {
                    view->setLatestRow(lastAddedRow);
                    if (auto *added = view->model()->lot(view->model()->index(lastAddedRow, 0))) {
                        view->m_lastAddedLot = added;
                        emit view->lotAdded(added);
                        if (view->m_cockpitMode) {
                            view->flashLotRow(added, tr("Added %1× %2").arg(added->quantity())
                                .arg(added->item() ? QString::fromLatin1(added->item()->id()) : QString()));
                            playFeedbackTone(FeedbackTone::NewPart);
                        }
                    }
                    if (view->m_drawerFilter.has_value())
                        view->applyGroupRowVisibility();
                }
            });
        return true;
    }

    const auto mode = merge ? DocumentModel::AddLotMode::ConsolidateWithExisting
                            : DocumentModel::AddLotMode::AddAsNew;
    m_lastAddedLot = (mode == DocumentModel::AddLotMode::AddAsNew) ? lot : nullptr;
    if (merge) {
        // addLots() doesn't report merges, so look for the lot that it is going to pick
        const auto &sortedLots = m_model->sortedLots();
        const auto it = std::find_if(sortedLots.crbegin(), sortedLots.crend(), [lot](const auto *other) {
            return DocumentModel::canLotsBeMerged(*lot, *other);
        });
        if (it != sortedLots.crend()) {
            m_lastAddedLot = *it;
            m_lastAddMergedQuantity = lot->quantity();
        }
    }
    m_model->addLots({ lot }, mode)
        .then([view = QPointer<View>(this)](int lastAddedRow) {
            if (view && lastAddedRow >= 0) {
                view->setLatestRow(lastAddedRow);
                if (auto *added = view->model()->lot(view->model()->index(lastAddedRow, 0))) {
                    view->m_lastAddedLot = added;
                    emit view->lotAdded(added);
                }
                if (view->m_drawerFilter.has_value())
                    view->applyGroupRowVisibility();
            }
        });
    return true;
}

void View::setupGroupingUi()
{
    m_groupControlBar = new QFrame(this);
    m_groupControlBar->setObjectName(u"ViewGroupControlBar"_qs);
    m_groupControlBar->setFrameShape(QFrame::NoFrame);
    m_groupControlBar->setStyleSheet(u"QFrame#ViewGroupControlBar { border-bottom: 1px solid palette(midlight); }"_qs);

    auto *barLayout = new QHBoxLayout(m_groupControlBar);
    barLayout->setContentsMargins(6, 2, 6, 2);
    barLayout->setSpacing(6);

    m_groupByLabel = new QLabel(m_groupControlBar);
    m_groupCombo = new QComboBox(m_groupControlBar);
    m_groupCombo->setObjectName(u"viewGroupByCombo"_qs);
    m_groupCombo->addItem(QString(), int(GroupBy::None));
    m_groupCombo->addItem(QString(), int(GroupBy::Remarks));
    m_groupCombo->addItem(QString(), int(GroupBy::Color));
    m_groupCombo->addItem(QString(), int(GroupBy::Category));
    m_groupCombo->addItem(QString(), int(GroupBy::Condition));
    m_groupCombo->addItem(QString(), int(GroupBy::ItemType));
    m_groupCombo->setMinimumWidth(135);

    m_expandAllBtn = new QToolButton(m_groupControlBar);
    m_expandAllBtn->setAutoRaise(true);
    m_expandAllBtn->setVisible(false);

    m_collapseAllBtn = new QToolButton(m_groupControlBar);
    m_collapseAllBtn->setAutoRaise(true);
    m_collapseAllBtn->setVisible(false);

    m_groupSummaryLabel = new QLabel(m_groupControlBar);
    m_groupSummaryLabel->setVisible(false);

    barLayout->addWidget(m_groupByLabel);
    barLayout->addWidget(m_groupCombo);
    barLayout->addWidget(m_expandAllBtn);
    barLayout->addWidget(m_collapseAllBtn);
    barLayout->addStretch(1);
    barLayout->addWidget(m_groupSummaryLabel);

    m_groupListScroll = new QScrollArea(this);
    m_groupListScroll->setObjectName(u"ViewGroupListScroll"_qs);
    m_groupListScroll->setWidgetResizable(true);
    m_groupListScroll->setFrameShape(QFrame::NoFrame);
    m_groupListScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_groupListScroll->setStyleSheet(u"QScrollArea#ViewGroupListScroll { border-bottom: 1px solid palette(mid); }"_qs);
    m_groupListScroll->setVisible(false);

    m_groupListContainer = new QWidget(m_groupListScroll);
    m_groupListLayout = new QVBoxLayout(m_groupListContainer);
    m_groupListLayout->setContentsMargins(6, 3, 6, 3);
    m_groupListLayout->setSpacing(2);
    m_groupListScroll->setWidget(m_groupListContainer);

    connect(m_groupCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0)
            setGroupBy(static_cast<GroupBy>(m_groupCombo->itemData(idx).toInt()));
    });
    connect(m_expandAllBtn, &QToolButton::clicked, this, &View::expandAllGroups);
    connect(m_collapseAllBtn, &QToolButton::clicked, this, &View::collapseAllGroups);
}

void View::setDrawerFilter(const QString &drawer)
{
    const QString key = drawer.trimmed().isEmpty() ? u"__EMPTY__"_qs : drawer.trimmed();
    if (m_drawerFilter.has_value() && *m_drawerFilter == key)
        return;
    m_drawerFilter = key;
    applyGroupRowVisibility();
    emit drawerFilterChanged(key, true);
}

void View::clearDrawerFilter()
{
    if (!m_drawerFilter.has_value())
        return;
    m_drawerFilter.reset();
    applyGroupRowVisibility();
    emit drawerFilterChanged(QString(), false);
}

void View::setGroupControlBarHidden(bool hidden)
{
    if (m_groupControlBarHidden == hidden)
        return;
    m_groupControlBarHidden = hidden;
    if (m_groupControlBar)
        m_groupControlBar->setVisible(!hidden);
    if (m_groupListScroll)
        m_groupListScroll->setVisible(!hidden && m_groupBy != GroupBy::None);
    updateLayoutGeometry();
}

void View::autoRestoreActiveDrawerFromModel()
{
    if (!m_activeDrawer.isEmpty() || m_drawerClearedByUser || !m_model)
        return;
    const auto &lots = m_model->lots();
    for (int i = static_cast<int>(lots.size()) - 1; i >= 0; --i) {
        if (const auto *lot = lots.at(i)) {
            const QString rem = lot->remarks().trimmed();
            if (!rem.isEmpty()) {
                setActiveDrawer(rem);
                return;
            }
        }
    }
}

void View::setCockpitMode(bool enabled)
{
    if (m_cockpitMode == enabled)
        return;
    m_cockpitMode = enabled;
    // Nothing that a mode switch does to the columns may end up on the undo stack. This includes
    // the resizes that Qt does on its own, when a font change raises the minimum section size.
    const QSignalBlocker noColumnCommands(m_ccw);
    if (m_table)
        m_table->setProperty("cockpitMode", enabled);
    updateRemarksHeaderTitle();
    if (!enabled)
        closeMinifigBreakdown();

    if (m_header && m_document) {
        if (enabled) {
            if (m_table && !m_hasSavedClassicFont) {
                m_savedClassicTableFont = m_table->font();
                m_hasSavedClassicFont = true;
            }
            m_savedClassicColumnState = m_document->saveColumnsState();
            const QString customLayoutId = Config::inst()->value(u"MainWindow/SortingCockpit/ColumnLayoutId"_qs).toString();
            if (!customLayoutId.isEmpty() && (customLayoutId != u"@@sorting-cockpit"_qs)) {
                applyCockpitColumnLayoutFromId(customLayoutId);
            } else {
                applySortingCockpitColumnLayout();
            }
            const double savedZoom = Config::inst()->value(u"MainWindow/SortingCockpit/ZoomFactor"_qs, 1.0).toDouble();
            const int savedTextPt = Config::inst()->value(u"MainWindow/SortingCockpit/TextSizePt"_qs, 10).toInt();
            setCockpitTextSizePt(savedTextPt);
            setCockpitZoomFactor(savedZoom);
        } else {
            if (m_table && m_hasSavedClassicFont)
                m_table->setFont(m_savedClassicTableFont);
            setLargeThumbs(false);
            if (!m_savedClassicColumnState.isEmpty()) {
                try {
                    auto [columnData, sortColumns] = Document::parseColumnsState(m_savedClassicColumnState);
                    const int colCount = std::min(m_header->count(), static_cast<int>(columnData.size()));
                    QVector<QPair<int, int>> order;
                    order.reserve(colCount);
                    for (int li = 0; li < colCount; ++li)
                        order.append({ columnData.at(li).m_visualIndex, li });
                    std::sort(order.begin(), order.end());
                    for (int vi = 0; vi < order.size(); ++vi) {
                        const int li = order.at(vi).second;
                        const int curVi = m_header->visualIndex(li);
                        if (curVi != vi && curVi >= 0)
                            m_header->moveSection(curVi, vi);
                    }
                    for (int li = 0; li < colCount; ++li) {
                        m_header->setSectionHidden(li, columnData.at(li).m_hidden);
                        if (columnData.at(li).m_size > 0)
                            m_header->resizeSection(li, columnData.at(li).m_size);
                    }
                    Q_UNUSED(sortColumns)
                } catch (const Exception &) {
                }
                m_savedClassicColumnState.clear();
            }
        }
    }

    applyCockpitTableStyle();
    autoRestoreActiveDrawerFromModel();
}

void View::applySortingCockpitColumnLayout()
{
    if (m_header && m_document)
        applyColumnLayoutToHeader(m_document->sortingCockpitColumnLayout());
}

// Only changes the header: the document's layout and its undo stack stay as they are
void View::applyCockpitColumnLayoutFromId(const QString &layoutId)
{
    const auto clc = Document::columnLayoutCommandFromId(layoutId);

    switch (clc) {
    case Document::ColumnLayoutCommand::BrickStoreDefault:
    case Document::ColumnLayoutCommand::BrickStoreSimpleDefault:
        applyColumnLayoutToHeader(m_document->defaultColumnLayout(
                clc == Document::ColumnLayoutCommand::BrickStoreSimpleDefault));
        break;
    case Document::ColumnLayoutCommand::SortingCockpit:
        applySortingCockpitColumnLayout();
        break;
    case Document::ColumnLayoutCommand::AutoResize: {
        const QSignalBlocker blocker(m_ccw);
        m_table->resizeColumnsToContents();
        break;
    }
    case Document::ColumnLayoutCommand::UserDefault:
    case Document::ColumnLayoutCommand::User: {
        const QByteArray userLayout = Config::inst()->columnLayout(layoutId);
        if (userLayout.isEmpty()) {
            if (clc == Document::ColumnLayoutCommand::UserDefault)
                applyColumnLayoutToHeader(m_document->defaultColumnLayout(false));
            break;
        }
        try {
            const auto [columnData, sortColumns] = Document::parseColumnsState(userLayout);
            Q_UNUSED(sortColumns)
            applyColumnLayoutToHeader(columnData);
        } catch (const Exception &) {
        }
        break;
    }
    }
}

void View::applyColumnLayoutToHeader(const QVector<ColumnData> &cd)
{
    const int colCount = std::min(m_header->count(), static_cast<int>(cd.size()));
    const QSignalBlocker blocker(m_ccw);
    QVector<QPair<int, int>> order;
    order.reserve(colCount);
    for (int li = 0; li < colCount; ++li)
        order.append({ cd.at(li).m_visualIndex, li });
    std::sort(order.begin(), order.end());
    for (int vi = 0; vi < order.size(); ++vi) {
        const int li = order.at(vi).second;
        const int curVi = m_header->visualIndex(li);
        if (curVi != vi && curVi >= 0)
            m_header->moveSection(curVi, vi);
    }
    for (int li = 0; li < colCount; ++li) {
        m_header->setSectionHidden(li, cd.at(li).m_hidden);
        if (!cd.at(li).m_hidden && cd.at(li).m_size > 0)
            m_header->resizeSection(li, cd.at(li).m_size);
    }
}

void View::setLargeThumbs(bool large)
{
    m_largeThumbs = large;
    if (m_cockpitMode)
        Config::inst()->setValue(u"MainWindow/SortingCockpit/LargeThumbs"_qs, large);
    if (m_table) {
        if (auto *dd = qobject_cast<DocumentDelegate *>(m_table->itemDelegate())) {
            const int baseH = dd->defaultItemHeight(m_table);
            m_table->verticalHeader()->setDefaultSectionSize(large ? std::max(68, baseH * 2) : baseH);
        }
        if (m_header && !m_header->isSectionHidden(DocumentModel::Picture)) {
            const QSignalBlocker blocker(m_ccw); // programmatic: no undo command
            m_header->resizeSection(DocumentModel::Picture, large ? 82 : 58);
        }
    }
    emit largeThumbsChanged(large);
}

bool View::assignActiveDrawerToSelectedLots()
{
    if (!m_model || m_activeDrawer.isEmpty())
        return false;
    const auto lots = selectedLots();
    if (lots.isEmpty())
        return false;
    m_model->undoStack()->beginMacro(tr("Assign drawer %1").arg(m_activeDrawer));
    for (BrickLink::Lot *lot : lots) {
        if (!lot || lot->remarks() == m_activeDrawer)
            continue;
        if (m_remarkLockEnabled && !lot->remarks().trimmed().isEmpty())
            continue;
        BrickLink::Lot updated(*lot);
        updated.setRemarks(m_activeDrawer);
        m_model->changeLot(lot, updated);
    }
    m_model->undoStack()->endMacro();
    return true;
}

bool View::stepSelectedLotQuantity(int delta)
{
    if (!m_model || delta == 0)
        return false;
    return stepLotQuantity(selectedRowLot(), delta);
}

bool View::stepLotQuantity(BrickLink::Lot *lot, int delta)
{
    if (!m_model || delta == 0 || !lot || !m_model->index(lot).isValid())
        return false;
    const int nextQty = std::max(1, lot->quantity() + delta);
    if (nextQty == lot->quantity())
        return false;
    BrickLink::Lot updated(*lot);
    updated.setQuantity(nextQty);
    m_model->changeLot(lot, updated);
    flashLotRow(lot, tr("Qty %1").arg(nextQty));
    return true;
}

void View::flashLotRow(BrickLink::Lot *lot, const QString &badgeText)
{
    emit rowFlashed(lot, badgeText);
    if (!m_table || !m_model || !lot)
        return;
    const QModelIndex idx = m_model->index(lot);
    if (!idx.isValid())
        return;
    m_flashLot = lot;
    m_flashStep = 0;
    if (!m_flashOverlay) {
        m_flashOverlay = new QFrame(m_table->viewport());
        m_flashOverlay->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_flashOverlay->setFrameShape(QFrame::NoFrame);
    }
    if (!m_flashTimer) {
        m_flashTimer = new QTimer(this);
        m_flashTimer->setInterval(55);
        connect(m_flashTimer, &QTimer::timeout, this, [this]() {
            if (!m_flashOverlay || !m_flashLot || !m_model || !m_table) {
                if (m_flashOverlay)
                    m_flashOverlay->hide();
                m_flashTimer->stop();
                return;
            }
            ++m_flashStep;
            if (m_flashStep >= 11) {
                m_flashOverlay->hide();
                m_flashTimer->stop();
                m_flashLot = nullptr;
                return;
            }
            const QModelIndex cur = m_model->index(m_flashLot);
            if (!cur.isValid()) {
                m_flashOverlay->hide();
                m_flashTimer->stop();
                return;
            }
            const int alpha = std::max(0, 95 - m_flashStep * 9);
            const QRect vr = m_table->visualRect(cur);
            m_flashOverlay->setGeometry(0, vr.top(), m_table->viewport()->width(), vr.height());
            m_flashOverlay->setStyleSheet(QStringLiteral("background: rgba(238, 172, 40, %1);").arg(alpha));
            m_flashOverlay->show();
            m_flashOverlay->raise();
        });
    }
    const QRect vr = m_table->visualRect(idx);
    m_flashOverlay->setGeometry(0, vr.top(), m_table->viewport()->width(), vr.height());
    m_flashOverlay->setStyleSheet(u"background: rgba(238, 172, 40, 95);"_qs);
    m_flashOverlay->show();
    m_flashOverlay->raise();
    m_flashTimer->start();
}

bool View::isAudioMuted()
{
    return Config::inst()->value(u"MainWindow/SortingCockpit/AudioMuted"_qs, false).toBool();
}

void View::setAudioMuted(bool muted)
{
    Config::inst()->setValue(u"MainWindow/SortingCockpit/AudioMuted"_qs, muted);
}

static int s_feedbackToneCounts[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };

int View::feedbackToneCount(FeedbackTone tone)
{
    const int idx = static_cast<int>(tone);
    return (idx >= 0 && idx < 9) ? s_feedbackToneCounts[idx] : 0;
}

void View::resetFeedbackToneCounts()
{
    for (int &c : s_feedbackToneCounts)
        c = 0;
}

bool View::shouldPlayVariantOrLowConfidenceCue(const BrickLink::Lot *lot,
                                               double topScore,
                                               double secondScore) const
{
    if (topScore < 0.70)
        return true;
    if (secondScore > 0.0 && (topScore - secondScore) <= 0.10)
        return true;
    if (lot && alternateItemsForLot(lot).size() > 1)
        return true;
    return false;
}

void View::setCockpitZoomFactor(double factor)
{
    factor = std::clamp(factor, 0.75, 2.20);
    m_cockpitZoomFactor = factor;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/ZoomFactor"_qs, factor);
    m_rowHeightFactor = factor;
    if (m_table) {
        const int baseH = std::max(28, QFontMetrics(m_table->font()).height() + 14);
        const int rowH = std::clamp(int(std::lround(baseH * factor)), 24, 120);
        m_table->verticalHeader()->setDefaultSectionSize(rowH);
        const int picW = std::clamp(int(std::lround(60.0 * factor)), 46, 136);
        const QSignalBlocker blocker(m_ccw); // programmatic: no undo command
        m_table->setColumnWidth(DocumentModel::Picture, picW);
        m_table->viewport()->update();
    }
    emit cockpitZoomChanged(factor);
}

void View::setCockpitTextSizePt(int pt)
{
    pt = std::clamp(pt, 8, 16);
    m_cockpitTextSizePt = pt;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/TextSizePt"_qs, pt);
    if (m_table) {
        QFont f = m_table->font();
        f.setPointSize(pt);
        const QSignalBlocker blocker(m_ccw); // the font can raise the minimum section size
        m_table->setFont(f);
        const int baseH = std::max(28, QFontMetrics(f).height() + 14);
        const int rowH = std::clamp(int(std::lround(baseH * m_cockpitZoomFactor)), 24, 120);
        m_table->verticalHeader()->setDefaultSectionSize(rowH);
        m_table->viewport()->update();
    }
    emit cockpitTextSizeChanged(pt);
}

bool View::softDeleteLot(BrickLink::Lot *lot)
{
    if (!m_model || !lot || !m_model->index(lot).isValid())
        return false;
    if (m_expandedMinifigLot == lot)
        closeMinifigBreakdown();
    if (lot->status() == BrickLink::Status::Exclude)
        return false;
    BrickLink::Lot updated(*lot);
    updated.setStatus(BrickLink::Status::Exclude);
    m_model->changeLot(lot, updated);
    if (m_cockpitMode)
        playFeedbackTone(FeedbackTone::RowDeleted);
    if (m_table)
        m_table->viewport()->update();
    return true;
}

bool View::restoreSoftDeletedLot(BrickLink::Lot *lot)
{
    if (!m_model || !lot || !m_model->index(lot).isValid())
        return false;
    if (lot->status() != BrickLink::Status::Exclude)
        return false;
    if (m_partOutAddedLots.contains(lot))
        return restorePartOutFig(lot);
    BrickLink::Lot updated(*lot);
    updated.setStatus(BrickLink::Status::Include);
    m_model->changeLot(lot, updated);
    if (m_cockpitMode)
        playFeedbackTone(FeedbackTone::RowUndone);
    if (m_table)
        m_table->viewport()->update();
    return true;
}

bool View::toggleSoftDeleteLot(BrickLink::Lot *lot)
{
    if (!lot)
        return false;
    return (lot->status() == BrickLink::Status::Exclude)
        ? restoreSoftDeletedLot(lot)
        : softDeleteLot(lot);
}

bool View::softDeleteSelectedLots()
{
    if (!m_model || !m_document)
        return false;
    const auto sel = selectedLots();
    if (sel.isEmpty())
        return false;
    int changed = 0;
    for (BrickLink::Lot *lot : sel) {
        if (lot && lot->status() != BrickLink::Status::Exclude) {
            BrickLink::Lot updated(*lot);
            updated.setStatus(BrickLink::Status::Exclude);
            m_model->changeLot(lot, updated);
            ++changed;
        }
    }
    if (changed > 0) {
        if (m_cockpitMode)
            playFeedbackTone(FeedbackTone::RowDeleted);
        if (m_table)
            m_table->viewport()->update();
    }
    return changed > 0;
}

QByteArray View::feedbackSoundPcm(FeedbackTone tone, int /*sampleRate*/)
{
    // v2.5.5: tones come from the built-in sound library using the user's per-action choice.
    return CockpitSounds::clipToPcm(CockpitSounds::clipForChoice(CockpitSounds::soundFor(tone), tone));
}

void View::playFeedbackTone(FeedbackTone tone)
{
    if (isAudioMuted())
        return;
    const int toneIdx = static_cast<int>(tone);
    if (toneIdx >= 0 && toneIdx < 9)
        ++s_feedbackToneCounts[toneIdx];
    // v2.5.6: same format-matched playback path as the Sorting Sounds dialog previews.
    const auto clip = CockpitSounds::applyVolume(
        CockpitSounds::clipForChoice(CockpitSounds::soundFor(tone), tone), CockpitSounds::masterVolume());
    CockpitSounds::playClip(clip);
}

void View::applyCockpitTableStyle()
{
    if (!m_table)
        return;
    // Always keep normal arrow cursor on table cells and header sections (never stuck SizeAllCursor).
    m_table->setCursor(Qt::ArrowCursor);
    m_table->viewport()->setCursor(Qt::ArrowCursor);

    if (!m_cockpitMode) {
        m_table->setStyleSheet(QString());
        if (m_header)
            m_header->setPalette(QApplication::palette("QHeaderView"));
        return;
    }

    // Do NOT apply a QHeaderView::section QSS rule here: QStyleSheetStyle replaces
    // BrickStoreProxyStyle on HeaderView, hiding multi-column sort arrows and breaking header UX.
    // Style the table via QSS for QTableView only, and style HeaderView via QPalette.
    const bool isDark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    if (isDark) {
        m_table->setStyleSheet(uR"(
            QTableView {
                background: #1b1f24;
                alternate-background-color: #20252c;
                color: #e6edf3;
                gridline-color: #2d333b;
                border: none;
                selection-background-color: #0b5b75;
                selection-color: #ffffff;
            }
        )"_qs);
        if (m_header) {
            QPalette hp = QApplication::palette("QHeaderView");
            hp.setColor(QPalette::Button, QColor(u"#22272e"_qs));
            hp.setColor(QPalette::Window, QColor(u"#22272e"_qs));
            hp.setColor(QPalette::ButtonText, QColor(u"#c9d1d9"_qs));
            hp.setColor(QPalette::Text, QColor(u"#c9d1d9"_qs));
            m_header->setPalette(hp);
        }
    } else {
        m_table->setStyleSheet(uR"(
            QTableView {
                background: #ffffff;
                alternate-background-color: #f8fafc;
                color: #0f172a;
                gridline-color: #e2e8f0;
                border: none;
                selection-background-color: #033d4f;
                selection-color: #ffffff;
            }
        )"_qs);
        if (m_header) {
            QPalette hp = QApplication::palette("QHeaderView");
            hp.setColor(QPalette::Button, QColor(u"#f6f8fa"_qs));
            hp.setColor(QPalette::Window, QColor(u"#f6f8fa"_qs));
            hp.setColor(QPalette::ButtonText, QColor(u"#334155"_qs));
            hp.setColor(QPalette::Text, QColor(u"#334155"_qs));
            m_header->setPalette(hp);
        }
    }
    if (m_header) {
        m_header->setConfigurable(true);
        m_header->setSectionsClickable(true);
        m_header->setSectionsMovable(true);
        m_header->unsetCursor();
    }
}

namespace {
void showLookAlikeSetsDialog(QWidget *parent);

enum class ColorTintFamily : int {
    Blues = 0,
    Teals,
    Greens,
    Limes,
    Yellows,
    Oranges,
    Reds,
    Purples,
    Browns,
    Tans,
    WBGrays,
    Count
};

struct TintFamilyMeta {
    ColorTintFamily family;
    const char *label;
    const char *arcLabel;
    const char *dotHex;
};

static const TintFamilyMeta kTintFamilies[] = {
    { ColorTintFamily::Blues,   "Blues",     "Blues",  "#2B7DE9" },
    { ColorTintFamily::Teals,   "Teals",     "Teals",  "#00A3A6" },
    { ColorTintFamily::Greens,  "Greens",    "Greens", "#2E7D32" },
    { ColorTintFamily::Limes,   "Limes",     "Limes",  "#A5D610" },
    { ColorTintFamily::Yellows, "Yellows",   "Yellow", "#F4C430" },
    { ColorTintFamily::Oranges, "Oranges",   "Orange", "#F57C00" },
    { ColorTintFamily::Reds,    "Reds",      "Reds",   "#D32F2F" },
    { ColorTintFamily::Purples, "Purples",   "Purple", "#8E24AA" },
    { ColorTintFamily::Browns,  "Browns",    "Browns", "#6D4C41" },
    { ColorTintFamily::Tans,    "Tans",      "Tans",   "#D7B889" },
    { ColorTintFamily::WBGrays, "W/B/Grays", "W/B/G",  "#F1F5F9" },
};

static ColorTintFamily classifyColorFamily(const BrickLink::Color *col)
{
    if (!col)
        return ColorTintFamily::WBGrays;
    const QString name = col->name().toLower();
    const QColor c = col->color();
    int h = 0, sat = 0, l = 0;
    c.getHsl(&h, &sat, &l);

    if (col->id() == 1 || col->id() == 11 || col->id() == 86 || col->id() == 85)
        return ColorTintFamily::WBGrays;
    if (col->isTransparent() && (sat < 35 || name.contains(u"clear"_qs) || name.contains(u"black"_qs)))
        return ColorTintFamily::WBGrays;
    if (sat < 26 || l < 24 || l > 240
        || name.contains(u"gray"_qs) || name.contains(u"grey"_qs)
        || name.contains(u"white"_qs) || name.contains(u"black"_qs)
        || name.contains(u"silver"_qs) || name.contains(u"chrome"_qs))
        return ColorTintFamily::WBGrays;

    if (name.contains(u"tan"_qs) || name.contains(u"nougat"_qs) || name.contains(u"flesh"_qs)
        || (name.contains(u"sand"_qs) && (h >= 20 && h <= 55)))
        return ColorTintFamily::Tans;
    if (name.contains(u"brown"_qs) || name.contains(u"sienna"_qs) || name.contains(u"umber"_qs))
        return ColorTintFamily::Browns;
    if (name.contains(u"turquoise"_qs) || name.contains(u"teal"_qs) || name.contains(u"aqua"_qs)
        || (h >= 165 && h < 196))
        return ColorTintFamily::Teals;
    if (name.contains(u"lime"_qs) || name.contains(u"yellowish green"_qs) || name.contains(u"olive"_qs)
        || (h >= 66 && h < 105))
        return ColorTintFamily::Limes;

    if (h >= 196 && h < 258)
        return ColorTintFamily::Blues;
    if (h >= 105 && h < 165)
        return ColorTintFamily::Greens;
    if (h >= 44 && h < 66)
        return ColorTintFamily::Yellows;
    if (h >= 18 && h < 44) {
        if (l < 95)
            return ColorTintFamily::Browns;
        if (sat < 120 && l > 155)
            return ColorTintFamily::Tans;
        return ColorTintFamily::Oranges;
    }
    if (h >= 258 && h < 342)
        return ColorTintFamily::Purples;
    return ColorTintFamily::Reds;
}

static QIcon makeColorSquareIcon(const BrickLink::Color *col, int sz = 14)
{
    QPixmap pm(sz, sz);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(col ? col->color() : QColor(u"#64748b"_qs));
    p.setPen(QPen(QColor(255, 255, 255, 90), 1.0));
    p.drawRoundedRect(QRectF(0.5, 0.5, sz - 1.0, sz - 1.0), 3.0, 3.0);
    return QIcon(pm);
}

static QIcon makeSplitWBIcon(int sz = 12)
{
    QPixmap pm(sz, sz);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r(1.0, 1.0, sz - 2.0, sz - 2.0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(u"#ffffff"_qs));
    p.drawPie(r, 90 * 16, 180 * 16);
    p.setBrush(QColor(u"#111827"_qs));
    p.drawPie(r, 270 * 16, 180 * 16);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(u"#94a3b8"_qs), 1.0));
    p.drawEllipse(r);
    return QIcon(pm);
}

class CockpitColorSwatchButton : public QToolButton
{
public:
    CockpitColorSwatchButton(const BrickLink::Color *col, int setCount, bool isCurrent, bool isSuggested,
                             QSize fixedSz = QSize(48, 36), const QString &objPrefix = u"CockpitColorSwatch_"_qs,
                             QWidget *parent = nullptr)
        : QToolButton(parent)
        , m_color(col)
        , m_setCount(setCount)
        , m_isCurrent(isCurrent)
        , m_isSuggested(isSuggested)
    {
        setObjectName(objPrefix + QString::number(col ? col->id() : 0));
        setProperty("colorId", col ? col->id() : 0);
        setProperty("setCount", setCount);
        setProperty("isSuggested", isSuggested);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(fixedSz);
        setAutoRaise(true);
        setToolTip(QString());
    }

    const BrickLink::Color *brickColor() const { return m_color; }
    int setCount() const { return m_setCount; }

    std::function<void(const BrickLink::Color *, int)> onHover;

protected:
    void enterEvent(QEnterEvent *e) override
    {
        if (onHover && m_color)
            onHover(m_color, m_setCount);
        QToolButton::enterEvent(e);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(2.0, 2.0, -2.0, -2.0);
        QColor fill = m_color ? m_color->color() : QColor(u"#475569"_qs);
        if (m_setCount == 0)
            fill.setAlphaF(0.38f);

        p.setBrush(fill);
        if (m_isSuggested) {
            p.setPen(QPen(QColor(u"#EEAC28"_qs), 2.3));
        } else if (m_isCurrent) {
            p.setPen(QPen(QColor(u"#38bdf8"_qs), 2.2));
        } else if (m_setCount == 0) {
            QPen dashed(QColor(u"#6e7681"_qs), 1.1, Qt::DashLine);
            p.setPen(dashed);
        } else if (underMouse()) {
            p.setPen(QPen(QColor(u"#ffffff"_qs), 1.8));
        } else {
            p.setPen(QPen(QColor(255, 255, 255, 55), 1.0));
        }
        p.drawRoundedRect(r, 6.5, 6.5);

        const double luma = 0.299 * fill.red() + 0.587 * fill.green() + 0.114 * fill.blue();
        QColor txt = (m_setCount == 0)
            ? QColor(u"#94a3b8"_qs)
            : ((luma > 148.0) ? QColor(u"#0f172a"_qs) : QColor(u"#f8fafc"_qs));
        QFont f = font();
        f.setBold(true);
        f.setPointSize(height() < 30 ? 8 : 9);
        p.setFont(f);
        p.setPen(txt);
        p.drawText(r, Qt::AlignCenter, QString::number(m_setCount));

        if (m_isSuggested) {
            QFont sf = font();
            sf.setBold(true);
            sf.setPointSize(8);
            p.setFont(sf);
            p.setPen(QColor(u"#111827"_qs));
            p.drawText(QRectF(r.left() + 2.5, r.top() + 0.5, 11, 11), Qt::AlignCenter, u"★"_qs);
            p.setPen(QColor(u"#EEAC28"_qs));
            p.drawText(QRectF(r.left() + 1.8, r.top() - 0.2, 11, 11), Qt::AlignCenter, u"★"_qs);
        }

        if (m_setCount >= 1 && m_setCount <= 5) {
            p.setPen(QPen(QColor(u"#111827"_qs), 1.0));
            p.setBrush(QColor(u"#EEAC28"_qs));
            p.drawEllipse(QPointF(r.right() - 5.5, r.top() + 5.5), 3.0, 3.0);
        }
    }

private:
    const BrickLink::Color *m_color = nullptr;
    int m_setCount = 0;
    bool m_isCurrent = false;
    bool m_isSuggested = false;
};

// Fully responsive QPainter-drawn circular radial color wheel widget
class CockpitRadialColorWheelWidget : public QWidget
{
public:
    struct WedgeHit {
        const BrickLink::Color *color = nullptr;
        int setCount = 0;
        double startDeg = 0.0;
        double spanDeg = 0.0;
        double rInnerFrac = 0.0; // fraction of outerR
        double rOuterFrac = 0.0; // fraction of outerR
    };

    explicit CockpitRadialColorWheelWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(u"CockpitRadialColorWheelWidget"_qs);
        setMouseTracking(true);
        setMinimumSize(260, 240);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::PointingHandCursor);
        for (bool &b : m_familyHasKnown)
            b = true;
    }

    QSize sizeHint() const override { return QSize(368, 308); }
    QSize minimumSizeHint() const override { return QSize(260, 240); }

    void setWheelData(ColorTintFamily activeFamily,
                      const QVector<const BrickLink::Color *> &familyColors,
                      const QHash<const BrickLink::Color *, int> &setCounts,
                      const BrickLink::Color *currentColor,
                      const BrickLink::Color *suggestedColor,
                      bool showAll,
                      const std::array<bool, int(ColorTintFamily::Count)> &familyHasKnown)
    {
        m_activeFamily = activeFamily;
        m_familyColors = familyColors;
        m_setCounts = setCounts;
        m_currentColor = currentColor;
        m_suggestedColor = suggestedColor;
        m_showAll = showAll;
        m_familyHasKnown = familyHasKnown;
        m_hoveredWedge = -1;
        m_hoveredFamily = -1;
        rebuildGeometry();
        update();
    }

    std::function<void(ColorTintFamily)> onFamilyClicked;
    std::function<void(const BrickLink::Color *)> onColorClicked;
    std::function<void(const BrickLink::Color *, int)> onColorHovered;

    int wedgeCount() const { return static_cast<int>(m_wedges.size()); }

protected:
    void leaveEvent(QEvent *e) override
    {
        m_hoveredWedge = -1;
        m_hoveredFamily = -1;
        update();
        QWidget::leaveEvent(e);
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QPointF pt = e->position();
        int newFam = -1;
        int newWedge = -1;
        hitTest(pt, newFam, newWedge);
        if (newFam != m_hoveredFamily || newWedge != m_hoveredWedge) {
            m_hoveredFamily = newFam;
            m_hoveredWedge = newWedge;
            if (newWedge >= 0 && newWedge < m_wedges.size() && onColorHovered)
                onColorHovered(m_wedges[newWedge].color, m_wedges[newWedge].setCount);
            update();
        }
        QWidget::mouseMoveEvent(e);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) {
            QWidget::mousePressEvent(e);
            return;
        }
        int fam = -1;
        int wedge = -1;
        hitTest(e->position(), fam, wedge);
        if (wedge >= 0 && wedge < m_wedges.size()) {
            if (onColorClicked && m_wedges[wedge].color)
                onColorClicked(m_wedges[wedge].color);
            return;
        }
        if (fam >= 0 && fam < int(ColorTintFamily::Count)) {
            if (onFamilyClicked)
                onFamilyClicked(static_cast<ColorTintFamily>(fam));
            return;
        }
        QWidget::mousePressEvent(e);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QPointF center(width() / 2.0, height() / 2.0);
        const double outerR = computeOuterRadius();
        const double outerInR = outerR * 0.775;
        const double hubR = outerR * 0.285;
        const double scale = outerR / 148.0;

        const int famCount = int(ColorTintFamily::Count);
        const double famSpan = 360.0 / double(famCount);

        auto makeAnnularPath = [&](double rIn, double rOut, double startDeg, double spanDeg) -> QPainterPath {
            QPainterPath path;
            const QRectF ro(center.x() - rOut, center.y() - rOut, rOut * 2.0, rOut * 2.0);
            const QRectF ri(center.x() - rIn, center.y() - rIn, rIn * 2.0, rIn * 2.0);
            path.arcMoveTo(ro, startDeg);
            path.arcTo(ro, startDeg, spanDeg);
            path.arcTo(ri, startDeg + spanDeg, -spanDeg);
            path.closeSubpath();
            return path;
        };

        // 1. Outer ring: 11 tint families (dim empty arcs in Known mode!)
        for (int i = 0; i < famCount; ++i) {
            const auto &meta = kTintFamilies[i];
            const double startDeg = 90.0 - double(i) * famSpan - famSpan + 1.2;
            const double spanDeg = famSpan - 2.4;
            const bool isActive = (meta.family == m_activeFamily);
            const bool isHover = (i == m_hoveredFamily);
            const bool isDimmed = (!m_showAll && !m_familyHasKnown[size_t(i)]);

            const QPainterPath arcPath = makeAnnularPath(outerInR, isActive ? outerR + 3.0 * scale : outerR, startDeg, spanDeg);
            QColor fill(QString::fromLatin1(meta.dotHex));
            if (isDimmed) {
                fill.setAlphaF(0.26f);
            } else if (!isActive && !isHover) {
                fill = fill.darker(115);
            }

            p.setBrush(fill);
            if (isActive) {
                p.setPen(QPen(QColor(u"#EEAC28"_qs), std::max(1.8, 2.5 * scale)));
            } else if (isDimmed) {
                p.setPen(QPen(QColor(110, 118, 129, 95), 1.0));
            } else if (meta.family == ColorTintFamily::WBGrays) {
                p.setPen(QPen(QColor(u"#334155"_qs), 1.4));
            } else if (isHover) {
                p.setPen(QPen(QColor(u"#ffffff"_qs), 1.6));
            } else {
                p.setPen(QPen(QColor(u"#1c2128"_qs), 1.2));
            }
            p.drawPath(arcPath);

            const double midRad = qDegreesToRadians(startDeg + spanDeg * 0.5);
            const double lr = (outerInR + outerR) * 0.5;
            const QPointF lp(center.x() + lr * std::cos(midRad), center.y() - lr * std::sin(midRad));
            const double luma = 0.299 * fill.red() + 0.587 * fill.green() + 0.114 * fill.blue();
            QFont lf = font();
            lf.setBold(isActive);
            lf.setPointSizeF(std::clamp(7.0 * scale, 6.0, 10.0));
            p.setFont(lf);
            QColor labelCol = isDimmed
                ? QColor(148, 163, 184, 130)
                : (luma > 145.0 ? QColor(u"#0f172a"_qs) : QColor(u"#f8fafc"_qs));
            p.setPen(labelCol);
            const double boxW = 46.0 * scale;
            const double boxH = 16.0 * scale;
            p.drawText(QRectF(lp.x() - boxW * 0.5, lp.y() - boxH * 0.5, boxW, boxH), Qt::AlignCenter,
                       QString::fromLatin1(meta.arcLabel));
        }

        // 2. Inner radial ring(s): active family color wedges
        for (int i = 0; i < m_wedges.size(); ++i) {
            const auto &w = m_wedges.at(i);
            const double rIn = w.rInnerFrac * outerR;
            const double rOut = w.rOuterFrac * outerR;
            const bool isSugg = (w.color && w.color == m_suggestedColor);
            const bool isCur = (w.color && w.color == m_currentColor);
            const bool isHover = (i == m_hoveredWedge);

            const QPainterPath wPath = makeAnnularPath(rIn, rOut, w.startDeg, w.spanDeg);
            QColor fill = w.color ? w.color->color() : QColor(u"#475569"_qs);
            if (w.setCount == 0)
                fill.setAlphaF(0.36f);

            p.setBrush(fill);
            if (isSugg) {
                p.setPen(QPen(QColor(u"#EEAC28"_qs), std::max(1.8, 2.5 * scale)));
            } else if (isCur) {
                p.setPen(QPen(QColor(u"#38bdf8"_qs), std::max(1.6, 2.2 * scale)));
            } else if (isHover) {
                p.setPen(QPen(QColor(u"#ffffff"_qs), 1.8));
            } else if (w.setCount == 0) {
                p.setPen(QPen(QColor(u"#6e7681"_qs), 1.0, Qt::DashLine));
            } else {
                p.setPen(QPen(QColor(u"#1c2128"_qs), 1.2));
            }
            p.drawPath(wPath);

            const double midRad = qDegreesToRadians(w.startDeg + w.spanDeg * 0.5);
            const double mr = (rIn + rOut) * 0.5;
            const QPointF mp(center.x() + mr * std::cos(midRad), center.y() - mr * std::sin(midRad));
            const double luma = 0.299 * fill.red() + 0.587 * fill.green() + 0.114 * fill.blue();
            const QColor txt = (w.setCount == 0)
                ? QColor(u"#94a3b8"_qs)
                : ((luma > 148.0) ? QColor(u"#0f172a"_qs) : QColor(u"#f8fafc"_qs));
            QFont wf = font();
            wf.setBold(true);
            const double basePt = ((rOut - rIn) < 34.0 * scale) ? 8.0 : 9.0;
            wf.setPointSizeF(std::clamp(basePt * scale, 7.0, 12.0));
            p.setFont(wf);
            p.setPen(txt);
            p.drawText(QRectF(mp.x() - 22.0 * scale, mp.y() - 9.0 * scale, 44.0 * scale, 18.0 * scale),
                       Qt::AlignCenter, QString::number(w.setCount));

            if (isSugg) {
                const double sr = rOut - 8.5 * scale;
                const QPointF sp(center.x() + sr * std::cos(midRad), center.y() - sr * std::sin(midRad));
                QFont sf = font();
                sf.setBold(true);
                sf.setPointSizeF(std::clamp(8.0 * scale, 7.0, 11.0));
                p.setFont(sf);
                p.setPen(QColor(u"#111827"_qs));
                p.drawText(QRectF(sp.x() - 6.0, sp.y() - 6.0, 12.0, 12.0), Qt::AlignCenter, u"★"_qs);
                p.setPen(QColor(u"#EEAC28"_qs));
                p.drawText(QRectF(sp.x() - 6.6, sp.y() - 6.6, 12.0, 12.0), Qt::AlignCenter, u"★"_qs);
            }

            if (w.setCount >= 1 && w.setCount <= 5) {
                const double dr = rIn + 7.0 * scale;
                const QPointF dp(center.x() + dr * std::cos(midRad), center.y() - dr * std::sin(midRad));
                p.setPen(QPen(QColor(u"#111827"_qs), 0.9));
                p.setBrush(QColor(u"#EEAC28"_qs));
                p.drawEllipse(dp, 2.8 * scale, 2.8 * scale);
            }
        }

        // 3. Center hub
        p.setBrush(QColor(u"#161b22"_qs));
        p.setPen(QPen(QColor(u"#373e47"_qs), 1.5));
        p.drawEllipse(center, hubR, hubR);

        if (m_hoveredWedge >= 0 && m_hoveredWedge < m_wedges.size()) {
            const auto &hw = m_wedges.at(m_hoveredWedge);
            p.setBrush(hw.color ? hw.color->color() : QColor(u"#475569"_qs));
            p.setPen(QPen(QColor(255, 255, 255, 90), 1.0));
            p.drawEllipse(QPointF(center.x(), center.y() - 10.0 * scale), 10.5 * scale, 10.5 * scale);
            QFont hf = font();
            hf.setBold(true);
            hf.setPointSizeF(std::clamp(8.5 * scale, 7.0, 11.5));
            p.setFont(hf);
            p.setPen(QColor(u"#e6edf3"_qs));
            p.drawText(QRectF(center.x() - hubR, center.y() + 3.0 * scale, hubR * 2.0, 18.0 * scale), Qt::AlignCenter,
                       QString::number(hw.setCount) + u" sets"_qs);
        } else {
            const auto &meta = kTintFamilies[int(m_activeFamily)];
            QFont hf = font();
            hf.setBold(true);
            hf.setPointSizeF(std::clamp(9.0 * scale, 7.5, 12.0));
            p.setFont(hf);
            p.setPen(QColor(u"#e6edf3"_qs));
            p.drawText(QRectF(center.x() - hubR, center.y() - 15.0 * scale, hubR * 2.0, 16.0 * scale), Qt::AlignCenter,
                       QString::fromLatin1(meta.label));
            QFont sf = font();
            sf.setPointSizeF(std::clamp(8.0 * scale, 6.8, 10.5));
            p.setFont(sf);
            p.setPen(QColor(u"#8b949e"_qs));
            const int wc = static_cast<int>(m_wedges.size());
            const QString countStr = (wc == 1) ? tr("1 color") : tr("%1 colors").arg(wc);
            p.drawText(QRectF(center.x() - hubR, center.y() + 2.0 * scale, hubR * 2.0, 16.0 * scale), Qt::AlignCenter,
                       countStr);
        }
    }

private:
    double computeOuterRadius() const
    {
        return std::max(84.0, std::min(double(width()), double(height())) * 0.465);
    }

    void rebuildGeometry()
    {
        m_wedges.clear();
        const int n = static_cast<int>(m_familyColors.size());
        if (n <= 0)
            return;

        if (n <= 12) {
            const double gap = (n > 1) ? 1.8 : 0.0;
            const double span = 360.0 / double(n);
            for (int i = 0; i < n; ++i) {
                const auto *col = m_familyColors.at(i);
                WedgeHit wh;
                wh.color = col;
                wh.setCount = m_setCounts.value(col, 0);
                wh.startDeg = 90.0 - double(i + 1) * span + gap * 0.5;
                wh.spanDeg = std::max(4.0, span - gap);
                wh.rInnerFrac = 0.31;
                wh.rOuterFrac = 0.735;
                m_wedges.append(wh);
            }
        } else {
            const int capped = std::min(n, 30);
            const int outerCount = (capped * 3 + 2) / 5;
            const int innerCount = capped - outerCount;
            const double outerSpan = 360.0 / double(outerCount);
            const double innerSpan = 360.0 / double(std::max(1, innerCount));
            for (int i = 0; i < outerCount; ++i) {
                const auto *col = m_familyColors.at(i);
                WedgeHit wh;
                wh.color = col;
                wh.setCount = m_setCounts.value(col, 0);
                wh.startDeg = 90.0 - double(i + 1) * outerSpan + 0.8;
                wh.spanDeg = std::max(4.0, outerSpan - 1.6);
                wh.rInnerFrac = 0.535;
                wh.rOuterFrac = 0.735;
                m_wedges.append(wh);
            }
            for (int i = 0; i < innerCount; ++i) {
                const auto *col = m_familyColors.at(outerCount + i);
                WedgeHit wh;
                wh.color = col;
                wh.setCount = m_setCounts.value(col, 0);
                wh.startDeg = 90.0 - double(i + 1) * innerSpan + 1.0;
                wh.spanDeg = std::max(4.0, innerSpan - 2.0);
                wh.rInnerFrac = 0.31;
                wh.rOuterFrac = 0.515;
                m_wedges.append(wh);
            }
        }
    }

    void hitTest(const QPointF &pt, int &outFamily, int &outWedge) const
    {
        outFamily = -1;
        outWedge = -1;
        const QPointF center(width() / 2.0, height() / 2.0);
        const double outerR = computeOuterRadius();
        const double dx = pt.x() - center.x();
        const double dy = center.y() - pt.y();
        const double dist = std::hypot(dx, dy);
        double deg = qRadiansToDegrees(std::atan2(dy, dx));
        if (deg < 0.0)
            deg += 360.0;

        auto angleInSpan = [](double a, double startDeg, double spanDeg) -> bool {
            double s = std::fmod(startDeg, 360.0);
            if (s < 0.0)
                s += 360.0;
            double rel = std::fmod(a - s, 360.0);
            if (rel < 0.0)
                rel += 360.0;
            return rel >= 0.0 && rel <= spanDeg;
        };

        for (int i = 0; i < m_wedges.size(); ++i) {
            const auto &w = m_wedges.at(i);
            if (dist >= w.rInnerFrac * outerR && dist <= w.rOuterFrac * outerR
                && angleInSpan(deg, w.startDeg, w.spanDeg)) {
                outWedge = i;
                return;
            }
        }

        if (dist >= outerR * 0.76 && dist <= outerR * 1.03) {
            const int famCount = int(ColorTintFamily::Count);
            const double famSpan = 360.0 / double(famCount);
            for (int i = 0; i < famCount; ++i) {
                const double startDeg = 90.0 - double(i) * famSpan - famSpan;
                if (angleInSpan(deg, startDeg, famSpan)) {
                    outFamily = i;
                    return;
                }
            }
        }
    }

    ColorTintFamily m_activeFamily = ColorTintFamily::Blues;
    QVector<const BrickLink::Color *> m_familyColors;
    QHash<const BrickLink::Color *, int> m_setCounts;
    const BrickLink::Color *m_currentColor = nullptr;
    const BrickLink::Color *m_suggestedColor = nullptr;
    bool m_showAll = false;
    std::array<bool, int(ColorTintFamily::Count)> m_familyHasKnown {};
    QVector<WedgeHit> m_wedges;
    int m_hoveredWedge = -1;
    int m_hoveredFamily = -1;
};

} // namespace

struct CockpitColorPickerWidget::Impl {
    enum Mode { ModeWheel = 0, ModeGroups = 1, ModeList = 2 };

    QPointer<View> view;
    BrickLink::Lot *lot = nullptr;
    const BrickLink::Color *suggested = nullptr;
    const BrickLink::Color *mostCommon = nullptr;
    QHash<const BrickLink::Color *, int> setCounts;
    QVector<const BrickLink::Color *> knownWithSets; // strict setCount > 0
    QVector<const BrickLink::Color *> allColors;
    bool showAll = false;
    bool closeOnPick = false;
    bool horizontalMode = false;
    ColorTintFamily activeFamily = ColorTintFamily::Blues;

    QBoxLayout *rootLayout = nullptr;
    QWidget *headerPanel = nullptr;
    QBoxLayout *headerLayout = nullptr;
    QHBoxLayout *headerTopBar = nullptr;
    QHBoxLayout *shorthandRow = nullptr;
    QWidget *verticalBody = nullptr;
    QScrollArea *horizStripScroll = nullptr;
    QWidget *horizStripContainer = nullptr;
    FlowLayout *horizStripLayout = nullptr;

    QToolButton *knownAllBtn = nullptr;
    QToolButton *wheelModeBtn = nullptr;
    QToolButton *groupsModeBtn = nullptr;
    QToolButton *listModeBtn = nullptr;
    QWidget *recHost = nullptr;
    QHBoxLayout *recLayout = nullptr;
    QWidget *quickStripHost = nullptr;
    QHBoxLayout *quickStripLayout = nullptr;
    QStackedWidget *stack = nullptr;
    CockpitRadialColorWheelWidget *radialWheel = nullptr;
    QVector<QToolButton *> familyButtons;
    QWidget *swatchContainer = nullptr;
    QGridLayout *swatchGrid = nullptr;
    QLabel *hoverReadout = nullptr;
    QLineEdit *searchEdit = nullptr;
    QListWidget *listWidget = nullptr;

    QWidget *smartHost = nullptr;
    QWidget *photoHost = nullptr;
    QLabel *photoThumb = nullptr;
    QVector<QToolButton *> photoRows;
    QWidget *eraHost = nullptr;
    QVBoxLayout *eraColumn = nullptr;
    QWidget *recentHost = nullptr;
    QHBoxLayout *recentLayout = nullptr;
    QToolButton *lockBtn = nullptr;
    QLineEdit *shorthandEdit = nullptr;
    QLabel *shorthandHint = nullptr;
    QToolButton *customizeBtn = nullptr;
    QVector<const BrickLink::Color *> photoMatches;

    CockpitColorPickerWidget *q = nullptr;
    DatabaseResetGuard *resetGuard = nullptr;

    // Database updates: no Color or Lot pointer may survive those
    bool isDatabaseResetting() const { return resetGuard && resetGuard->isResetting(); }

    void reloadAllColors()
    {
        allColors.clear();
        if (!isDatabaseResetting()) {
            for (const BrickLink::Color &col : BrickLink::core()->colors())
                allColors.append(&col);
        }
    }

    int setCountFor(const BrickLink::Color *col) const
    {
        return col ? setCounts.value(col, 0) : 0;
    }

    void setMode(Mode mode)
    {
        stack->setCurrentIndex(int(mode));
        wheelModeBtn->setChecked(mode == ModeWheel);
        groupsModeBtn->setChecked(mode == ModeGroups);
        listModeBtn->setChecked(mode == ModeList);
        const bool showQuick = Config::inst()->value(u"MainWindow/SortingCockpit/ColorsPanel/ShowQuickStrip"_qs, true).toBool();
        quickStripHost->setVisible(showQuick);
        const bool showVisualExtras = (mode != ModeList);
        hoverReadout->setVisible(showVisualExtras);
        const QString key = (mode == ModeGroups) ? u"groups"_qs : ((mode == ModeList) ? u"list"_qs : u"wheel"_qs);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, key);
        if (mode == ModeList) {
            // Never steal keyboard focus into a hidden Colors panel: a hidden
            // QLineEdit still receives Del and Ctrl+Z, so the table shortcuts stop working.
            if (searchEdit && searchEdit->isVisible() && q->isVisible())
                searchEdit->setFocus();
            listWidget->scrollToTop();
        }
    }

    void updateFamilyButtons()
    {
        for (int i = 0; i < familyButtons.size(); ++i)
            familyButtons[i]->setChecked(i == int(activeFamily));
    }

    void updateHoverReadout(const BrickLink::Color *col, int count)
    {
        if (!hoverReadout)
            return;
        if (!col) {
            hoverReadout->setText(QObject::tr("Select a row or hover a color"));
            return;
        }
        QString html = u"<b>"_qs + col->name().toHtmlEscaped() + u"</b> &mdash; "_qs + QString::number(count);
        if (count >= 1 && count <= 5) {
            html += u" &mdash; <span style='background:#EEAC28;color:#111827;font-weight:700;padding:1px 6px;border-radius:4px;'>rare</span>"_qs;
        }
        hoverReadout->setText(html);
    }

    void pickColor(const BrickLink::Color *col)
    {
        if (view && view->model() && lot && col && view->model()->index(lot).isValid()) {
            BrickLink::Lot updated(*lot);
            updated.setColor(col);
            view->model()->changeLot(lot, updated);
        }
        if (view && col)
            view->noteRecentColor(col);
        if (lot && col && lot->item() && View::colorSetCount(lot->item(), col) == 0)
            View::noteObservedColor(lot->item(), col);
        emit q->colorPicked(col);
    }

    void rebuildRecommendedBar()
    {
        while (QLayoutItem *li = recLayout->takeAt(0)) {
            delete li->widget();
            delete li;
        }
        if (suggested && suggested->id() != 0) {
            auto *suggBtn = new QToolButton(recHost);
            suggBtn->setObjectName(u"CockpitColorSuggestedChip"_qs);
            suggBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            suggBtn->setIcon(makeColorSquareIcon(suggested, 14));
            suggBtn->setIconSize(QSize(14, 14));
            const int sc = setCountFor(suggested);
            suggBtn->setText(QObject::tr("★ Recommended: %1 (%2 sets)").arg(suggested->name()).arg(sc));
            suggBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            suggBtn->setStyleSheet(
                u"QToolButton { background: #2b2416; color: #EEAC28; border: 1.5px solid #EEAC28; border-radius: 7px; padding: 4px 10px; font-size: 11px; font-weight: 700; text-align: left; } "
                "QToolButton:hover { background: #3b301c; }"_qs);
            QObject::connect(suggBtn, &QToolButton::clicked, q, [this]() { pickColor(suggested); });
            recLayout->addWidget(suggBtn);
            recHost->setVisible(true);
        } else if (mostCommon && mostCommon->id() != 0) {
            auto *commonBtn = new QToolButton(recHost);
            commonBtn->setObjectName(u"CockpitColorMostCommonChip"_qs);
            commonBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            commonBtn->setIcon(makeColorSquareIcon(mostCommon, 14));
            commonBtn->setIconSize(QSize(14, 14));
            const int mc = setCountFor(mostCommon);
            commonBtn->setText(QObject::tr("Most common: %1 (%2 sets)").arg(mostCommon->name()).arg(mc));
            commonBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            commonBtn->setStyleSheet(
                u"QToolButton { background: #21262d; color: #c9d1d9; border: 1px solid #373e47; border-radius: 7px; padding: 4px 10px; font-size: 11px; font-weight: 600; text-align: left; } "
                "QToolButton:hover { background: #2b313a; color: #ffffff; }"_qs);
            QObject::connect(commonBtn, &QToolButton::clicked, q, [this]() { pickColor(mostCommon); });
            recLayout->addWidget(commonBtn);
            recHost->setVisible(true);
        } else {
            recHost->setVisible(false);
        }
    }

    void rebuildQuickStrip()
    {
        while (QLayoutItem *li = quickStripLayout->takeAt(0)) {
            delete li->widget();
            delete li;
        }
        if (isDatabaseResetting())
            return;
        auto *lbl = new QLabel(QObject::tr("Quick:"), quickStripHost);
        lbl->setStyleSheet(u"QLabel { color: #8b949e; font-size: 10px; font-weight: 700; }"_qs);
        quickStripLayout->addWidget(lbl);

        static constexpr uint kQuickIds[] = { 1, 11, 86, 85, 5, 7 }; // White, Black, LBG, DBG, Red, Blue
        QVector<const BrickLink::Color *> quickCols;
        for (uint cid : kQuickIds) {
            const auto *col = BrickLink::core()->color(cid);
            if (!col)
                continue;
            if (showAll || knownWithSets.contains(col))
                quickCols.append(col);
        }
        if (quickCols.isEmpty()) {
            for (uint cid : kQuickIds) {
                if (const auto *col = BrickLink::core()->color(cid))
                    quickCols.append(col);
            }
        }
        for (const auto *col : quickCols) {
            const int cnt = setCountFor(col);
            const bool isCur = (lot && lot->color() == col);
            const bool isSugg = (suggested && suggested == col);
            auto *btn = new CockpitColorSwatchButton(col, cnt, isCur, isSugg, QSize(44, 26),
                                                     u"CockpitQuickSwatch_"_qs, quickStripHost);
            btn->onHover = [this](const BrickLink::Color *hc, int hcnt) { updateHoverReadout(hc, hcnt); };
            QObject::connect(btn, &QToolButton::clicked, q, [this, col]() { pickColor(col); });
            quickStripLayout->addWidget(btn);
        }
        quickStripLayout->addStretch(1);
    }

    QVector<const BrickLink::Color *> colorsForFamily(ColorTintFamily fam) const
    {
        const QVector<const BrickLink::Color *> &source = showAll ? allColors : knownWithSets;
        QVector<const BrickLink::Color *> familyColors;
        for (const auto *col : source) {
            if (col && classifyColorFamily(col) == fam)
                familyColors.append(col);
        }
        std::sort(familyColors.begin(), familyColors.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
            int ha = 0, sa = 0, la = 0, hb = 0, sb = 0, lb = 0;
            a->color().getHsl(&ha, &sa, &la);
            b->color().getHsl(&hb, &sb, &lb);
            if (ha != hb)
                return ha < hb;
            return la > lb;
        });
        return familyColors;
    }

    void rebuildWheelAndGroups()
    {
        std::array<bool, int(ColorTintFamily::Count)> famHasKnown {};
        for (const auto *col : std::as_const(knownWithSets)) {
            if (col)
                famHasKnown[size_t(classifyColorFamily(col))] = true;
        }

        const auto familyColors = colorsForFamily(activeFamily);
        if (radialWheel)
            radialWheel->setWheelData(activeFamily, familyColors, setCounts,
                                      lot ? lot->color() : nullptr, suggested, showAll, famHasKnown);

        // Update family pill enabled/dim appearance in Groups view
        for (int i = 0; i < familyButtons.size(); ++i) {
            const bool emptyInKnown = (!showAll && !famHasKnown[size_t(i)]);
            familyButtons[i]->setProperty("emptyFamily", emptyInKnown);
        }

        while (QLayoutItem *li = swatchGrid->takeAt(0)) {
            delete li->widget();
            delete li;
        }
        constexpr int cols = 7;
        const int limit = std::min<int>(static_cast<int>(familyColors.size()), 28);
        for (int i = 0; i < limit; ++i) {
            const auto *col = familyColors.at(i);
            const int cnt = setCountFor(col);
            const bool isCur = (lot && lot->color() == col);
            const bool isSugg = (suggested && suggested == col);
            auto *btn = new CockpitColorSwatchButton(col, cnt, isCur, isSugg, QSize(48, 36),
                                                     u"CockpitColorSwatch_"_qs, swatchContainer);
            btn->onHover = [this](const BrickLink::Color *hc, int hcnt) { updateHoverReadout(hc, hcnt); };
            QObject::connect(btn, &QToolButton::clicked, q, [this, col]() { pickColor(col); });
            swatchGrid->addWidget(btn, i / cols, i % cols);
        }
    }

    void rebuildHorizontalStrip()
    {
        if (!horizStripLayout || !horizStripContainer)
            return;
        while (QLayoutItem *li = horizStripLayout->takeAt(0)) {
            delete li->widget();
            delete li;
        }
        if (isDatabaseResetting())
            return;
        const QString filter = shorthandEdit ? shorthandEdit->text().trimmed().toLower() : QString();
        const BrickLink::Color *aliasCol = filter.isEmpty() ? nullptr : View::resolveColorShorthand(filter);
        QVector<const BrickLink::Color *> src = (showAll || knownWithSets.isEmpty()) ? allColors : knownWithSets;
        int added = 0;
        auto addChip = [this, &added](const BrickLink::Color *col) {
            if (!col || added >= 80)
                return;
            auto *btn = new QToolButton(horizStripContainer);
            btn->setObjectName(u"CockpitHorizSwatch_"_qs + QString::number(col->id()));
            btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            btn->setIcon(QIcon(QPixmap::fromImage(col->sampleImage(14, 14))));
            btn->setIconSize(QSize(14, 14));
            btn->setText(View::colorShortName(col));
            btn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            btn->setCursor(Qt::PointingHandCursor);
            const int sets = setCountFor(col);
            btn->setToolTip(sets > 0 ? QObject::tr("%1 (%2 sets)").arg(col->name()).arg(sets) : col->name());
            const bool isCur = (lot && lot->color() == col);
            if (isCur) {
                btn->setStyleSheet(
                    u"QToolButton { background: #12263a; color: #ffffff; border: 1.5px solid #EEAC28; border-radius: 6px; padding: 4px 8px; font-size: 11px; font-weight: 700; }"
                    "QToolButton:hover { background: #12263a; color: #ffffff; }"_qs);
            } else {
                btn->setStyleSheet(
                    u"QToolButton { background: #ffffff; color: #1f2328; border: 1px solid #8c959f; border-radius: 6px; padding: 4px 8px; font-size: 11px; font-weight: 600; }"
                    "QToolButton:hover { background: #eaeef2; color: #1f2328; border-color: #1a7f8a; }"_qs);
            }
            QObject::connect(btn, &QToolButton::clicked, q, [this, col]() { pickColor(col); });
            horizStripLayout->addWidget(btn);
            ++added;
        };
        if (aliasCol)
            addChip(aliasCol);
        for (const auto *col : std::as_const(src)) {
            if (!col || col == aliasCol)
                continue;
            if (!filter.isEmpty() && !col->name().toLower().contains(filter))
                continue;
            addChip(col);
        }
    }

    void rebuildList()
    {
        if (horizontalMode)
            rebuildHorizontalStrip();
        listWidget->clear();
        if (isDatabaseResetting())
            return;
        QString filter = searchEdit ? searchEdit->text().trimmed().toLower() : QString();
        if (const auto *alias = View::resolveColorShorthand(filter))
            filter = alias->name().toLower();
        const QVector<const BrickLink::Color *> &source = showAll ? allColors : knownWithSets;

        QVector<const BrickLink::Color *> ordered;
        if (suggested && (suggested->id() != 0 || knownWithSets.contains(suggested)) && (showAll || knownWithSets.contains(suggested)))
            ordered.append(suggested);
        const QSet<uint> pinned = Config::inst()->pinnedColorIds();
        for (uint pid : pinned) {
            if (const auto *c = BrickLink::core()->color(pid)) {
                if ((showAll || knownWithSets.contains(c)) && !ordered.contains(c))
                    ordered.append(c);
            }
        }
        // Sort remaining by descending set count so top-count colors are right at the top
        QVector<const BrickLink::Color *> rest;
        for (const auto *c : source) {
            if (c && !ordered.contains(c))
                rest.append(c);
        }
        std::sort(rest.begin(), rest.end(), [this](const BrickLink::Color *a, const BrickLink::Color *b) {
            const int ca = setCountFor(a);
            const int cb = setCountFor(b);
            if (ca != cb)
                return ca > cb;
            return a->name() < b->name();
        });
        ordered.append(rest);

        for (const auto *col : ordered) {
            if (!filter.isEmpty() && !col->name().toLower().contains(filter))
                continue;
            const int cnt = setCountFor(col);
            QString label = col->name();
            if (col == suggested)
                label += u"  ★ Recommended"_qs;
            label += u"  ("_qs + QString::number(cnt) + u")"_qs;
            if (cnt == 0 && lot && lot->item() && View::isObservedColor(lot->item(), col))
                label += u"  ★ Custom"_qs;
            auto *it = new QListWidgetItem(QIcon(QPixmap::fromImage(col->sampleImage(16, 16))), label, listWidget);
            it->setData(Qt::UserRole, col->id());
            it->setData(Qt::UserRole + 1, cnt);
            const bool isCur = (lot && lot->color() == col);
            if (col == suggested) {
                it->setBackground(QColor(u"#2b2416"_qs));
                it->setForeground(QColor(u"#EEAC28"_qs));
                QFont bf = it->font();
                bf.setBold(true);
                it->setFont(bf);
            } else if (isCur) {
                it->setBackground(QColor(u"#0b5b75"_qs));
                it->setForeground(QColor(u"#ffffff"_qs));
                QFont bf = it->font();
                bf.setBold(true);
                it->setFont(bf);
            }
            if (isCur)
                listWidget->setCurrentItem(it);
        }
        // Always scroll to top so ★ Recommended / top-count colors are visible first!
        listWidget->scrollToTop();
    }
};

static QVector<QPointer<CockpitColorPickerWidget>> &liveColorPickers()
{
    static QVector<QPointer<CockpitColorPickerWidget>> s_pickers;
    return s_pickers;
}

CockpitColorPickerWidget::CockpitColorPickerWidget(QWidget *parent)
    : QWidget(parent)
    , d(std::make_unique<Impl>())
{
    d->q = this;
    liveColorPickers().append(this);
    setObjectName(u"CockpitColorPickerWidget"_qs);
    setFocusPolicy(Qt::StrongFocus);
    setStyleSheet(
        u"QWidget#CockpitColorPickerWidget { background: #1c2128; color: #e6edf3; } "
        "QToolButton { background: #262c34; color: #c9d1d9; border: 1px solid #373e47; border-radius: 6px; padding: 3px 7px; font-size: 11px; font-weight: 600; } "
        "QToolButton:hover { background: #2f3640; color: #ffffff; } "
        "QToolButton:checked { background: #0b5b75; color: #ffffff; border-color: #1f8fb3; } "
        "QLineEdit { background: #161b22; color: #e6edf3; border: 1px solid #373e47; border-radius: 6px; padding: 4px 8px; font-size: 12px; } "
        "QListWidget { background: #161b22; color: #e6edf3; border: 1px solid #30363d; border-radius: 6px; } "
        "QListWidget::item { padding: 4px 6px; border-radius: 4px; } "
        "QListWidget::item:selected, QListWidget::item:hover { background: #0b5b75; color: #ffffff; }"_qs);

    d->resetGuard = new DatabaseResetGuard(this,
        [this]() { // drop
            d->reloadAllColors();
            setTarget(d->view, nullptr);
            d->rebuildHorizontalStrip(); // still has its old buttons if it is hidden
        },
        [this]() { // restore
            d->reloadAllColors();
            setTarget(d->view, nullptr);
        });
    d->reloadAllColors();

    d->rootLayout = new QBoxLayout(QBoxLayout::TopToBottom, this);
    d->rootLayout->setContentsMargins(8, 6, 8, 6);
    d->rootLayout->setSpacing(6);

    d->headerPanel = new QWidget(this);
    d->headerPanel->setObjectName(u"CockpitColorHeaderPanel"_qs);
    auto *hdrLay = new QVBoxLayout(d->headerPanel);
    d->headerLayout = hdrLay;
    hdrLay->setContentsMargins(0, 0, 0, 0);
    hdrLay->setSpacing(4);

    // Row 1: Known/All + Wheel | Groups | List + ⚙
    auto *topBar = new QHBoxLayout();
    d->headerTopBar = topBar;
    topBar->setContentsMargins(0, 0, 0, 0);
    topBar->setSpacing(4);

    d->knownAllBtn = new QToolButton(this);
    d->knownAllBtn->setObjectName(u"CockpitColorKnownAllBtn"_qs);
    d->knownAllBtn->setCheckable(true);
    d->knownAllBtn->setText(tr("Known"));
    connect(d->knownAllBtn, &QToolButton::toggled, this, [this](bool all) {
        d->showAll = all;
        d->knownAllBtn->setText(all ? tr("All") : tr("Known"));
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerShowAll"_qs, all);
        d->rebuildQuickStrip();
        d->rebuildWheelAndGroups();
        d->rebuildList();
        auto &pickers = liveColorPickers();
        pickers.removeIf([](const QPointer<CockpitColorPickerWidget> &p) { return p.isNull(); });
        for (const auto &other : std::as_const(pickers)) {
            if (other && other != this && other->d && other->d->showAll != all) {
                if (!all && other->d->knownWithSets.isEmpty())
                    continue;
                other->d->showAll = all;
                if (other->d->knownAllBtn) {
                    const QSignalBlocker b(other->d->knownAllBtn);
                    other->d->knownAllBtn->setChecked(all);
                    other->d->knownAllBtn->setText(all ? tr("All") : tr("Known"));
                }
                other->d->rebuildQuickStrip();
                other->d->rebuildWheelAndGroups();
                other->d->rebuildList();
            }
        }
    });
    topBar->addWidget(d->knownAllBtn);
    topBar->addStretch(1);

    d->wheelModeBtn = new QToolButton(this);
    d->wheelModeBtn->setObjectName(u"CockpitColorWheelBtn"_qs);
    d->wheelModeBtn->setText(tr("Wheel"));
    d->wheelModeBtn->setCheckable(true);

    d->groupsModeBtn = new QToolButton(this);
    d->groupsModeBtn->setObjectName(u"CockpitColorGroupsBtn"_qs);
    d->groupsModeBtn->setText(tr("Groups"));
    d->groupsModeBtn->setCheckable(true);

    d->listModeBtn = new QToolButton(this);
    d->listModeBtn->setObjectName(u"CockpitColorListBtn"_qs);
    d->listModeBtn->setText(tr("List"));
    d->listModeBtn->setCheckable(true);

    connect(d->wheelModeBtn, &QToolButton::clicked, this, [this]() { d->setMode(Impl::ModeWheel); });
    connect(d->groupsModeBtn, &QToolButton::clicked, this, [this]() { d->setMode(Impl::ModeGroups); });
    connect(d->listModeBtn, &QToolButton::clicked, this, [this]() { d->setMode(Impl::ModeList); });
    topBar->addWidget(d->wheelModeBtn);
    topBar->addWidget(d->groupsModeBtn);
    topBar->addWidget(d->listModeBtn);
    d->customizeBtn = new QToolButton(this);
    d->customizeBtn->setObjectName(u"CockpitColorCustomizeBtn"_qs);
    d->customizeBtn->setText(u"⚙"_qs);
    d->customizeBtn->setToolTip(tr("Customize Smart Colors sections"));
    d->customizeBtn->setPopupMode(QToolButton::InstantPopup);
    auto *custMenu = new QMenu(d->customizeBtn);
    custMenu->setObjectName(u"CockpitColorCustomizeMenu"_qs);
    auto addToggle = [this, custMenu](const QString &label, const QString &key, const QString &obj) {
        auto *act = custMenu->addAction(label);
        act->setObjectName(obj);
        act->setCheckable(true);
        act->setChecked(Config::inst()->value(key, true).toBool());
        connect(act, &QAction::toggled, this, [this, key](bool on) {
            Config::inst()->setValue(key, on);
            refreshSmartSections();

        });
        return act;
    };
    addToggle(tr("Photo Match (Top 3)"), u"MainWindow/SortingCockpit/ColorsPanel/ShowPhotoMatch"_qs, u"CockpitColorTogglePhotoMatch"_qs);
    addToggle(tr("Look-Alike Era Compare"), u"MainWindow/SortingCockpit/ColorsPanel/ShowEraCompare"_qs, u"CockpitColorToggleEraCompare"_qs);
    addToggle(tr("Recent Colors && Lock"), u"MainWindow/SortingCockpit/ColorsPanel/ShowRecentAndLock"_qs, u"CockpitColorToggleRecentLock"_qs);
    addToggle(tr("Quick Swatches"), u"MainWindow/SortingCockpit/ColorsPanel/ShowQuickStrip"_qs, u"CockpitColorToggleQuickStrip"_qs);
    auto *editSetsAct = custMenu->addAction(tr("Edit Look-Alike Sets…"));
    editSetsAct->setObjectName(u"CockpitColorEditLookAlikeSets"_qs);
    connect(editSetsAct, &QAction::triggered, this, [this]() { showLookAlikeSetsDialog(window()); });
    custMenu->addSeparator();
    auto *resetAct = custMenu->addAction(tr("Reset Defaults"));
    resetAct->setObjectName(u"CockpitColorResetDefaults"_qs);
    connect(resetAct, &QAction::triggered, this, [this, custMenu]() {
        for (const auto *k : { u"MainWindow/SortingCockpit/ColorsPanel/ShowPhotoMatch",
                               u"MainWindow/SortingCockpit/ColorsPanel/ShowEraCompare",
                               u"MainWindow/SortingCockpit/ColorsPanel/ShowRecentAndLock",
                               u"MainWindow/SortingCockpit/ColorsPanel/ShowQuickStrip" }) {
            Config::inst()->setValue(k, true);
        }
        for (QAction *a : custMenu->actions()) {
            if (a->isCheckable()) {
                const QSignalBlocker b(a);
                a->setChecked(true);
            }
        }
        refreshSmartSections();
    });
    d->customizeBtn->setMenu(custMenu);
    for (auto *tb : { d->knownAllBtn, d->wheelModeBtn, d->groupsModeBtn, d->listModeBtn, d->customizeBtn }) {
        if (tb)
            tb->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
    topBar->addWidget(d->customizeBtn);
    hdrLay->addLayout(topBar);
    d->rootLayout->addWidget(d->headerPanel, 0);

    d->verticalBody = new QWidget(this);
    d->verticalBody->setObjectName(u"CockpitColorVerticalBody"_qs);
    auto *root = new QVBoxLayout(d->verticalBody);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(5);

    // Row 2: Recommended / Most common bar
    d->recHost = new QWidget(this);
    d->recLayout = new QHBoxLayout(d->recHost);
    d->recLayout->setContentsMargins(0, 0, 0, 0);
    d->recLayout->setSpacing(0);
    root->addWidget(d->recHost);

    // Row 3: Fast Quick-Color Strip
    d->quickStripHost = new QWidget(this);
    d->quickStripHost->setObjectName(u"CockpitQuickColorStrip"_qs);
    d->quickStripLayout = new QHBoxLayout(d->quickStripHost);
    d->quickStripLayout->setContentsMargins(0, 0, 0, 0);
    d->quickStripLayout->setSpacing(5);
    root->addWidget(d->quickStripHost);

    // v2.5 Smart Colors sections (customizable via the gear menu)
    d->smartHost = new QWidget(this);
    d->smartHost->setObjectName(u"CockpitSmartColorsHost"_qs);
    auto *smartLay = new QVBoxLayout(d->smartHost);
    smartLay->setContentsMargins(0, 0, 0, 0);
    smartLay->setSpacing(6);

    d->photoHost = new QWidget(d->smartHost);
    d->photoHost->setObjectName(u"CockpitPhotoMatchSection"_qs);
    auto *photoLay = new QVBoxLayout(d->photoHost);
    photoLay->setContentsMargins(0, 0, 0, 0);
    photoLay->setSpacing(3);
    auto *photoTitle = new QLabel(tr("CAMERA MATCH · TOP 3 KNOWN"), d->photoHost);
    photoTitle->setStyleSheet(u"QLabel { color: #8b949e; font-size: 10px; font-weight: 700; }"_qs);
    photoLay->addWidget(photoTitle);
    auto *photoRow = new QHBoxLayout();
    photoRow->setContentsMargins(0, 0, 0, 0);
    photoRow->setSpacing(6);
    d->photoThumb = new QLabel(tr("Photo"), d->photoHost);
    d->photoThumb->setObjectName(u"CockpitPhotoMatchThumb"_qs);
    d->photoThumb->setFixedSize(64, 64);
    d->photoThumb->setAlignment(Qt::AlignCenter);
    d->photoThumb->setStyleSheet(u"QLabel { background: #161b22; color: #8b949e; border: 1px solid #30363d; border-radius: 6px; font-size: 10px; }"_qs);
    photoRow->addWidget(d->photoThumb, 0);
    auto *photoCol = new QVBoxLayout();
    photoCol->setContentsMargins(0, 0, 0, 0);
    photoCol->setSpacing(3);
    for (int i = 0; i < 3; ++i) {
        auto *btn = new QToolButton(d->photoHost);
        btn->setObjectName(u"CockpitPhotoMatch_"_qs + QString::number(i + 1));
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setIconSize(QSize(14, 14));
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QToolButton::clicked, this, [this, i]() {
            if (i < d->photoMatches.size())
                d->pickColor(d->photoMatches.at(i));
        });
        d->photoRows.append(btn);
        photoCol->addWidget(btn);
    }
    photoRow->addLayout(photoCol, 1);
    photoLay->addLayout(photoRow);
    smartLay->addWidget(d->photoHost);

    d->eraHost = new QWidget(d->smartHost);
    d->eraHost->setObjectName(u"CockpitEraCompareSection"_qs);
    auto *eraOuter = new QVBoxLayout(d->eraHost);
    eraOuter->setContentsMargins(0, 0, 0, 0);
    eraOuter->setSpacing(3);
    auto *eraTitle = new QLabel(tr("LOOK-ALIKE ERA COMPARE"), d->eraHost);
    eraTitle->setStyleSheet(u"QLabel { color: #8b949e; font-size: 10px; font-weight: 700; }"_qs);
    eraOuter->addWidget(eraTitle);
    d->eraColumn = new QVBoxLayout();
    d->eraColumn->setContentsMargins(0, 0, 0, 0);
    d->eraColumn->setSpacing(6);
    eraOuter->addLayout(d->eraColumn);
    smartLay->addWidget(d->eraHost);

    d->recentHost = new QWidget(d->smartHost);
    d->recentHost->setObjectName(u"CockpitRecentLockSection"_qs);
    auto *recentOuter = new QVBoxLayout(d->recentHost);
    recentOuter->setContentsMargins(0, 0, 0, 0);
    recentOuter->setSpacing(3);
    auto *recentTitle = new QLabel(tr("RECENT & BATCH LOCK"), d->recentHost);
    recentTitle->setStyleSheet(u"QLabel { color: #8b949e; font-size: 10px; font-weight: 700; }"_qs);
    recentOuter->addWidget(recentTitle);
    d->recentLayout = new QHBoxLayout();
    d->recentLayout->setContentsMargins(0, 0, 0, 0);
    d->recentLayout->setSpacing(4);
    recentOuter->addLayout(d->recentLayout);
    smartLay->addWidget(d->recentHost);
    root->addWidget(d->smartHost);

    // Always-available shorthand search
    auto *shortRow = new QHBoxLayout();
    d->shorthandRow = shortRow;
    shortRow->setContentsMargins(0, 0, 0, 0);
    shortRow->setSpacing(6);
    d->shorthandEdit = new QLineEdit(this);
    d->shorthandEdit->setObjectName(u"CockpitColorShorthandEdit"_qs);
    d->shorthandEdit->setPlaceholderText(tr("Filter colors or type shorthand (lbg, dbg, rb, tan)..."));
    d->shorthandHint = new QLabel(this);
    d->shorthandHint->setObjectName(u"CockpitColorShorthandHint"_qs);
    d->shorthandHint->setStyleSheet(u"QLabel { color: #79c0ff; font-size: 11px; font-weight: 700; }"_qs);
    shortRow->addWidget(d->shorthandEdit, 1);
    shortRow->addWidget(d->shorthandHint, 0);
    hdrLay->addLayout(shortRow);

    connect(d->shorthandEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        const auto *alias = View::resolveColorShorthand(text);
        if (alias) {
            d->shorthandHint->setText(u"↵ "_qs + alias->name());
        } else {
            d->shorthandHint->clear();
        }
        d->rebuildList();
    });
    connect(d->shorthandEdit, &QLineEdit::returnPressed, this, [this]() {
        const QString text = d->shorthandEdit->text().trimmed();
        const BrickLink::Color *col = View::resolveColorShorthand(text);
        if (!col && !text.isEmpty() && d->listWidget && d->listWidget->count() > 0) {
            const uint cid = d->listWidget->item(0)->data(Qt::UserRole).toUInt();
            col = BrickLink::core()->color(cid);
        }
        if (col)
            d->pickColor(col);
        d->shorthandEdit->clear();
        if (d->view && d->view->tableView())
            d->view->tableView()->setFocus(Qt::OtherFocusReason);
    });

    d->stack = new QStackedWidget(this);

    // Page 0: Responsive Radial Wheel
    auto *wheelPage = new QWidget(d->stack);
    auto *wheelLay = new QVBoxLayout(wheelPage);
    wheelLay->setContentsMargins(0, 0, 0, 0);
    wheelLay->setSpacing(2);
    d->radialWheel = new CockpitRadialColorWheelWidget(wheelPage);
    d->radialWheel->onFamilyClicked = [this](ColorTintFamily fam) {
        d->activeFamily = fam;
        d->updateFamilyButtons();
        d->rebuildWheelAndGroups();
    };
    d->radialWheel->onColorClicked = [this](const BrickLink::Color *col) { d->pickColor(col); };
    d->radialWheel->onColorHovered = [this](const BrickLink::Color *col, int cnt) { d->updateHoverReadout(col, cnt); };
    wheelLay->addWidget(d->radialWheel, 1);
    d->stack->addWidget(wheelPage);

    // Page 1: Groups
    auto *groupsPage = new QWidget(d->stack);
    auto *groupsLay = new QVBoxLayout(groupsPage);
    groupsLay->setContentsMargins(0, 0, 0, 0);
    groupsLay->setSpacing(8);
    auto *famGrid = new QGridLayout();
    famGrid->setContentsMargins(0, 0, 0, 0);
    famGrid->setHorizontalSpacing(4);
    famGrid->setVerticalSpacing(4);
    for (int i = 0; i < int(ColorTintFamily::Count); ++i) {
        const auto &meta = kTintFamilies[i];
        auto *fb = new QToolButton(groupsPage);
        fb->setObjectName(u"CockpitColorFamily_"_qs + QString::fromLatin1(meta.label));
        fb->setText(QString::fromLatin1(meta.label));
        fb->setCheckable(true);
        if (meta.family == ColorTintFamily::WBGrays) {
            fb->setIcon(makeSplitWBIcon(11));
            fb->setIconSize(QSize(11, 11));
        } else {
            QPixmap dot(10, 10);
            dot.fill(Qt::transparent);
            QPainter dp(&dot);
            dp.setRenderHint(QPainter::Antialiasing, true);
            dp.setPen(Qt::NoPen);
            dp.setBrush(QColor(QString::fromLatin1(meta.dotHex)));
            dp.drawEllipse(1, 1, 8, 8);
            fb->setIcon(QIcon(dot));
            fb->setIconSize(QSize(10, 10));
        }
        fb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        fb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(fb, &QToolButton::clicked, this, [this, fam = meta.family]() {
            d->activeFamily = fam;
            d->updateFamilyButtons();
            d->rebuildWheelAndGroups();
        });
        d->familyButtons.append(fb);
        famGrid->addWidget(fb, i / 4, i % 4);
    }
    groupsLay->addLayout(famGrid);

    d->swatchContainer = new QWidget(groupsPage);
    d->swatchGrid = new QGridLayout(d->swatchContainer);
    d->swatchGrid->setContentsMargins(0, 2, 0, 2);
    d->swatchGrid->setHorizontalSpacing(6);
    d->swatchGrid->setVerticalSpacing(6);
    groupsLay->addWidget(d->swatchContainer);
    groupsLay->addStretch(1);
    d->stack->addWidget(groupsPage);

    // Page 2: List
    auto *listPage = new QWidget(d->stack);
    auto *listLay = new QVBoxLayout(listPage);
    listLay->setContentsMargins(0, 0, 0, 0);
    listLay->setSpacing(6);
    d->searchEdit = d->shorthandEdit;

    d->listWidget = new QListWidget(listPage);
    d->listWidget->setObjectName(u"CockpitColorListWidget"_qs);
    d->listWidget->setMinimumHeight(210);
    connect(d->listWidget, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        if (!it)
            return;
        const uint cid = it->data(Qt::UserRole).toUInt();
        if (const auto *col = BrickLink::core()->color(cid))
            d->pickColor(col);
    });
    listLay->addWidget(d->listWidget, 1);
    d->stack->addWidget(listPage);

    root->addWidget(d->stack, 1);

    // Bottom 1-line hover readout bar
    d->hoverReadout = new QLabel(this);
    d->hoverReadout->setObjectName(u"CockpitColorHoverReadout"_qs);
    d->hoverReadout->setTextFormat(Qt::RichText);
    d->hoverReadout->setFixedHeight(26);
    d->hoverReadout->setStyleSheet(
        u"QLabel { background: #161b22; color: #c9d1d9; border: 1px solid #30363d; border-radius: 6px; padding: 3px 8px; font-size: 12px; }"_qs);
    root->addWidget(d->hoverReadout);
    d->rootLayout->addWidget(d->verticalBody, 1);

    // Multi-row wrapping swatch grid (shown when docked Top/Bottom)
    d->horizStripScroll = new QScrollArea(this);
    d->horizStripScroll->setObjectName(u"CockpitColorHorizStrip"_qs);
    d->horizStripScroll->setFrameShape(QFrame::NoFrame);
    d->horizStripScroll->setWidgetResizable(true);
    d->horizStripScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    d->horizStripScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    d->horizStripScroll->setStyleSheet(u"QScrollArea { background: transparent; }"_qs);
    d->horizStripContainer = new QWidget(d->horizStripScroll);
    d->horizStripContainer->setStyleSheet(u"background: transparent;"_qs);
    d->horizStripLayout = new FlowLayout(d->horizStripContainer, FlowLayout::HorizontalFirst, 4, 6, 6);
    d->horizStripScroll->setWidget(d->horizStripContainer);
    d->horizStripScroll->setVisible(false);
    d->rootLayout->addWidget(d->horizStripScroll, 1);

    const QString savedMode = Config::inst()->value(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs).toString();
    Impl::Mode initMode = Impl::ModeWheel;
    if (savedMode == u"groups"_qs)
        initMode = Impl::ModeGroups;
    else if (savedMode == u"list"_qs)
        initMode = Impl::ModeList;
    d->setMode(initMode);
    d->updateHoverReadout(nullptr, 0);
}

CockpitColorPickerWidget::~CockpitColorPickerWidget() = default;

void CockpitColorPickerWidget::setCloseOnPick(bool closeOnPick)
{
    d->closeOnPick = closeOnPick;
}

void CockpitColorPickerWidget::setHorizontalMode(bool horizontal)
{
    if (d->horizontalMode == horizontal)
        return;
    d->horizontalMode = horizontal;
    if (d->rootLayout)
        d->rootLayout->setDirection(QBoxLayout::TopToBottom);
    if (d->headerPanel) {
        d->headerPanel->setMinimumWidth(0);
        d->headerPanel->setMaximumWidth(QWIDGETSIZE_MAX);
        d->headerPanel->setSizePolicy(QSizePolicy::Preferred, horizontal ? QSizePolicy::Maximum : QSizePolicy::Preferred);
    }
    if (d->headerLayout)
        d->headerLayout->setDirection(horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    if (d->headerTopBar && d->shorthandEdit && d->shorthandRow) {
        if (horizontal) {
            d->headerTopBar->insertWidget(1, d->shorthandEdit);
            d->shorthandEdit->setMinimumWidth(220);
            d->shorthandEdit->setMaximumWidth(300);
            d->shorthandEdit->setPlaceholderText(tr("Filter colors or type shorthand…"));
        } else {
            d->shorthandRow->insertWidget(0, d->shorthandEdit);
            d->shorthandEdit->setMinimumWidth(0);
            d->shorthandEdit->setMaximumWidth(QWIDGETSIZE_MAX);
            d->shorthandEdit->setPlaceholderText(tr("Filter colors or type shorthand (lbg, dbg, rb, tan)..."));
        }
    }
    if (d->rootLayout)
        d->rootLayout->setAlignment(d->headerPanel, Qt::Alignment());
    if (d->horizStripScroll) {
        d->horizStripScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        d->horizStripScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    }
    if (d->customizeBtn) {
        d->customizeBtn->setVisible(true);
        d->customizeBtn->setStyleSheet(horizontal
            ? u"QToolButton::menu-indicator { image: none; width: 0px; }"_qs
            : QString());
    }
    // Keep the sidebar Colors layout when the dock is on the bottom shelf.
    // The chip strip hid that layout and drew shorthand labels in a pale color
    // on a light chip, which became white and unreadable on hover.
    for (auto *tb : { d->wheelModeBtn, d->groupsModeBtn, d->listModeBtn }) {
        if (tb)
            tb->setVisible(true);
    }
    if (d->verticalBody)
        d->verticalBody->setVisible(true);
    if (d->horizStripScroll)
        d->horizStripScroll->setVisible(false);
}

bool CockpitColorPickerWidget::isHorizontalMode() const
{
    return d->horizontalMode;
}

void CockpitColorPickerWidget::handleTypeToFilter(const QString &text)
{
    if (d->stack->currentIndex() != Impl::ModeList)
        d->setMode(Impl::ModeList);
    d->searchEdit->setFocus();
    d->searchEdit->setText(d->searchEdit->text() + text);
}

void CockpitColorPickerWidget::setTarget(View *view, BrickLink::Lot *lot)
{
    if (d->isDatabaseResetting())
        lot = nullptr;
    d->view = view;
    d->lot = lot;
    if (QWidget *fw = QApplication::focusWidget(); fw && !fw->isVisible() && view && view->tableView())
        view->tableView()->setFocus(Qt::OtherFocusReason);
    d->setCounts.clear();
    d->knownWithSets.clear();
    d->mostCommon = nullptr;
    d->suggested = (view && lot) ? view->suggestedColorForLot(lot) : nullptr;

    const BrickLink::Item *item = lot ? lot->item() : nullptr;
    if (item) {
        const auto appears = item->appearsIn();
        int bestCount = 0;
        for (auto it = appears.cbegin(); it != appears.cend(); ++it) {
            if (it.key() && it.key()->id() != 0) {
                const int cnt = static_cast<int>(it.value().size());
                d->setCounts.insert(it.key(), cnt);
                if (cnt > 0) {
                    d->knownWithSets.append(it.key());
                    if (cnt > bestCount) {
                        bestCount = cnt;
                        d->mostCommon = it.key();
                    }
                }
            }
        }
    }

    if (item && View::itemUsesNotApplicableColor(item)) {
        if (const auto *na = BrickLink::core()->color(0); na && !d->knownWithSets.contains(na))
            d->knownWithSets.append(na);
    }

    if (item) {
        for (const auto *obs : View::observedColorsForItem(item)) {
            if (obs && !d->knownWithSets.contains(obs))
                d->knownWithSets.append(obs);
        }
    }

    // Strict Known vs All: honor synced preference, but if the part has 0 colors with setCount > 0, auto-switch to All so never empty
    const bool prefShowAll = Config::inst()->value(u"MainWindow/SortingCockpit/ColorPickerShowAll"_qs, false).toBool();
    d->showAll = d->knownWithSets.isEmpty() || prefShowAll;
    d->knownAllBtn->blockSignals(true);
    d->knownAllBtn->setChecked(d->showAll);
    d->knownAllBtn->setText(d->showAll ? tr("All") : tr("Known"));
    d->knownAllBtn->blockSignals(false);

    const BrickLink::Color *focusCol = (lot && lot->color() && lot->color()->id() != 0)
        ? lot->color()
        : (d->suggested ? d->suggested : d->mostCommon);
    d->activeFamily = focusCol ? classifyColorFamily(focusCol) : ColorTintFamily::Blues;

    // Sync saved mode
    const QString savedMode = Config::inst()->value(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs).toString();
    Impl::Mode m = Impl::ModeWheel;
    if (savedMode == u"groups"_qs)
        m = Impl::ModeGroups;
    else if (savedMode == u"list"_qs)
        m = Impl::ModeList;
    d->setMode(m);

    d->updateFamilyButtons();
    d->rebuildRecommendedBar();
    d->rebuildQuickStrip();
    d->rebuildWheelAndGroups();
    d->rebuildList();
    d->updateHoverReadout(focusCol, focusCol ? d->setCountFor(focusCol) : 0);
    refreshSmartSections();
}

namespace {

class CockpitColorWheelPopup : public QFrame
{
public:
    CockpitColorWheelPopup(View *view, BrickLink::Lot *lot, QWidget *parent = nullptr)
        : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint)
    {
        setObjectName(u"CockpitColorWheelPopup"_qs);
        setAttribute(Qt::WA_DeleteOnClose);
        setFixedWidth(412);
        setStyleSheet(u"QFrame#CockpitColorWheelPopup { background: #1c2128; border: 1px solid #373e47; border-radius: 10px; }"_qs);

        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        m_picker = new CockpitColorPickerWidget(this);
        m_picker->setCloseOnPick(true);
        m_picker->setTarget(view, lot);
        lay->addWidget(m_picker);

        connect(m_picker, &CockpitColorPickerWidget::colorPicked, this, [this]() { close(); });
    }

protected:
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Escape) {
            close();
            return;
        }
        if (e->modifiers() == Qt::NoModifier || e->modifiers() == Qt::KeypadModifier) {
            const int key = e->key();
            if (key >= Qt::Key_1 && key <= Qt::Key_3) {
                QWidget *fw = focusWidget();
                const bool typing = fw && qobject_cast<QLineEdit *>(fw);
                if (!typing && m_picker->applyPhotoMatchIndex(key - Qt::Key_1)) {
                    e->accept();
                    return;
                }
            }
        }
        const QString t = e->text();
        if (!t.isEmpty() && t.at(0).isPrint() && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
            m_picker->handleTypeToFilter(t);
            e->accept();
            return;
        }
        QFrame::keyPressEvent(e);
    }

private:
    CockpitColorPickerWidget *m_picker = nullptr;
};

} // namespace

void View::showQuickColorPopup(const QModelIndex &index)
{
    if (!m_table || !m_model || !index.isValid())
        return;
    BrickLink::Lot *lot = m_model->lot(index);
    if (!lot || !lot->item())
        return;
    if (lot->itemType() && !lot->itemType()->hasColors())
        return;

    auto *popup = new CockpitColorWheelPopup(this, lot, this);
    const QRect cellRect = m_table->visualRect(index);
    QPoint pos = m_table->viewport()->mapToGlobal(cellRect.bottomLeft() + QPoint(0, 4));
    popup->adjustSize();
    if (const QScreen *scr = QGuiApplication::screenAt(pos)) {
        const QRect avail = scr->availableGeometry();
        if (pos.x() + popup->width() > avail.right() - 8)
            pos.setX(std::max(avail.left() + 8, avail.right() - popup->width() - 8));
        if (pos.y() + popup->height() > avail.bottom() - 8)
            pos.setY(std::max(avail.top() + 8, m_table->viewport()->mapToGlobal(cellRect.topLeft()).y() - popup->height() - 4));
    }
    popup->move(pos);
    popup->show();
}

void View::setLotScanCandidates(const BrickLink::Lot *lot,
                                const QVector<LotScanCandidate> &candidates,
                                const QImage &capturedPhoto)
{
    if (!lot || candidates.isEmpty())
        return;
    LotScanMeta meta;
    meta.candidates = candidates;
    meta.capturedPhoto = capturedPhoto;
    const BrickLink::Color *sugg = nullptr;
    for (const auto &cand : candidates) {
        if (cand.color && (cand.color->id() != 0)) {
            sugg = cand.color;
            break;
        }
    }
    if (!sugg) {
        const auto prev = m_lotScanMeta.constFind(lot);
        if (prev != m_lotScanMeta.cend() && prev.value().suggestedColor)
            sugg = prev.value().suggestedColor;
    }
    if (!sugg && lot->color() && (lot->color()->id() != 0))
        sugg = lot->color();
    meta.suggestedColor = sugg;
    m_lotScanMeta.insert(lot, meta);
    emit lotScanMetaChanged(lot);
}

bool View::hasLotScanCandidates(const BrickLink::Lot *lot) const
{
    return lot && m_lotScanMeta.contains(lot) && !m_lotScanMeta.value(lot).candidates.isEmpty();
}

void View::pruneLotScanMeta()
{
    if (!m_model)
        return;
    const auto &lots = m_model->lots();
    const QSet<const BrickLink::Lot *> live(lots.cbegin(), lots.cend());
    for (auto it = m_altSeen.begin(); it != m_altSeen.end(); ) {
        if (!live.contains(it.key()))
            it = m_altSeen.erase(it);
        else
            ++it;
    }
    for (auto it = m_manualPriceLots.begin(); it != m_manualPriceLots.end(); ) {
        if (!live.contains(*it))
            it = m_manualPriceLots.erase(it);
        else
            ++it;
    }
    m_autoPrices.removeIf([&live](const auto &it) { return !live.contains(it.key()); });
    m_resolvedAutoPrices.removeIf([&live](const auto &it) { return !live.contains(it.key()); });
    m_priceStates.removeIf([&live](const auto &it) { return !live.contains(it.key()); });
    for (const BrickLink::Lot *lot : lots) {
        if (lot && !m_priceStates.contains(lot)) {
            auto state = priceStateOf(lot);
            // This is called from within the command, which gets the current index when it is done
            state.changedBy = m_model->undoStack()->index();
            m_priceStates.insert(lot, state);
        }
    }
    m_pendingAutoPrice.removeIf([&live](const PendingAutoPrice &p) {
        return !p.lot || !live.contains(p.lot);
    });
    if (m_expandedMinifigLot && !live.contains(m_expandedMinifigLot))
        closeMinifigBreakdown();

    // Lots that are gone can be freed and their address reused: drop all references to them
    m_partOutAddedLots.removeIf([&live](const auto &it) { return !live.contains(it.key()); });
    for (auto &parts : m_partOutAddedLots)
        parts.removeIf([&live](const PartOutLot &p) { return !live.contains(p.lot); });
    m_minifigInsertAfter.removeIf([&live](const auto &it) {
        return !live.contains(it.key()) || !live.contains(it.value());
    });
    if (m_lastPhoneScan.lot && !live.contains(m_lastPhoneScan.lot))
        m_lastPhoneScan.lot = nullptr;
    if (m_lastPhoneScan.mergedInto && !live.contains(m_lastPhoneScan.mergedInto))
        m_lastPhoneScan.mergedInto = nullptr;

    // Archive scan data of lots that left the model (delete), so undo can restore it.
    for (auto it = m_lotScanMeta.begin(); it != m_lotScanMeta.end(); ) {
        const BrickLink::Lot *lot = it.key();
        if (!live.contains(lot)) {
            DeletedRowScan d;
            d.lot = lot;
            d.itemTypeId = lot->itemTypeId();
            d.itemId = lot->item() ? QByteArray(lot->item()->id()) : QByteArray();
            d.colorId = lot->color() ? lot->color()->id() : 0;
            d.remarks = lot->remarks();
            d.meta = it.value();
            m_deletedRowScans.append(d);
            it = m_lotScanMeta.erase(it);
        } else {
            ++it;
        }
    }
    constexpr qsizetype MaxArchived = 200;
    while (m_deletedRowScans.size() > MaxArchived)
        m_deletedRowScans.removeFirst();

    if (m_deletedRowScans.isEmpty())
        return;
    bool restoredAny = false;
    for (const BrickLink::Lot *lot : lots) {
        if (!lot || m_lotScanMeta.contains(lot))
            continue;
        const char typeId = lot->itemTypeId();
        const QByteArray itemId = lot->item() ? QByteArray(lot->item()->id()) : QByteArray();
        const uint colorId = lot->color() ? lot->color()->id() : 0;
        int match = -1;
        for (int i = int(m_deletedRowScans.size()) - 1; i >= 0 && match < 0; --i) {
            const auto &d = m_deletedRowScans.at(i);
            if (d.lot == lot && d.itemTypeId == typeId && d.itemId == itemId)
                match = i;
        }
        for (int i = int(m_deletedRowScans.size()) - 1; i >= 0 && match < 0; --i) {
            const auto &d = m_deletedRowScans.at(i);
            if ((d.itemTypeId == typeId) && (d.itemId == itemId) && (d.colorId == colorId) && (d.remarks == lot->remarks()))
                match = i;
        }
        for (int i = int(m_deletedRowScans.size()) - 1; i >= 0 && match < 0; --i) {
            const auto &d = m_deletedRowScans.at(i);
            if ((d.itemTypeId == typeId) && (d.itemId == itemId) && (d.remarks == lot->remarks()))
                match = i;
        }
        if (match < 0)
            continue;
        m_lotScanMeta.insert(lot, m_deletedRowScans.at(match).meta);
        m_deletedRowScans.remove(match);
        restoredAny = true;
        emit lotScanMetaChanged(lot);
        emit lotScanMetaRestored(lot);
    }
    if (restoredAny && m_table)
        m_table->viewport()->update();
}

bool View::swapLotToCandidate(BrickLink::Lot *lot, int candidateIndex)
{
    if (!lot || !m_model || !m_model->index(lot).isValid())
        return false;
    const auto it = m_lotScanMeta.constFind(lot);
    if (it == m_lotScanMeta.cend())
        return false;
    const auto &cands = it.value().candidates;
    if (candidateIndex < 0 || candidateIndex >= cands.size())
        return false;
    const auto &cand = cands.at(candidateIndex);
    if (!cand.item)
        return false;

    BrickLink::Lot updated(*lot);
    updated.setItem(cand.item);
    const bool hasColors = cand.item->itemType() && cand.item->itemType()->hasColors();
    if (!hasColors)
        updated.setColor(BrickLink::core()->color(0));
    else if (cand.color && cand.color->id() != 0)
        updated.setColor(cand.color);
    // Preserve active drawer (Remarks), Qty, Condition, and Price in-place (undoable!)
    m_model->changeLot(lot, updated);
    return true;
}

namespace {

constexpr int AltPopupMinTile = 76;
constexpr int AltPopupMaxTile = 200;
constexpr int AltPopupSpacing = 6;

// In-process fallback alongside Config so rapid reopen never loses the user's size/zoom.
int s_lastAltPopupTile = 0;
QSize s_lastAltPopupSize;

// Picture-only alternate parts / mold variants popout. The user can resize it with the
// corner grip, the Small <-> Large slider, or Ctrl+Wheel; photos scale with the tile size
// and the grid reflows to the popup width. The chosen tile and popup size are remembered.
class AltPartGridPopup : public QFrame
{
public:
    AltPartGridPopup(View *view, BrickLink::Lot *lot, const QVector<const BrickLink::Item *> &items,
                     std::function<void(const BrickLink::Lot *)> onClosed)
        : QFrame(view, Qt::Popup)
        , m_view(view)
        , m_lot(lot)
        , m_items(items)
        , m_onClosed(std::move(onClosed))
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setObjectName(u"AltPartGridPopup"_qs);
        const bool isDark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        setStyleSheet(isDark
            ? u"QFrame#AltPartGridPopup { background: #22272e; border: 1px solid #373e47; border-radius: 8px; }"_qs
            : u"QFrame#AltPartGridPopup { background: #ffffff; border: 1px solid #dce3ea; border-radius: 8px; }"_qs);
        setMinimumSize(AltPopupMinTile + 40, AltPopupMinTile + 70);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(8, 8, 8, 4);
        outer->setSpacing(4);

        auto *bar = new QHBoxLayout();
        bar->setContentsMargins(0, 0, 0, 0);
        bar->setSpacing(6);
        auto *small = new QLabel(tr("Small"), this);
        auto *large = new QLabel(tr("Large"), this);
        for (auto *l : { small, large })
            l->setStyleSheet(u"QLabel { font-size: 10px; color: palette(window-text); border: none; background: transparent; }"_qs);
        m_slider = new QSlider(Qt::Horizontal, this);
        m_slider->setObjectName(u"AltPartSizeSlider"_qs);
        m_slider->setRange(AltPopupMinTile, AltPopupMaxTile);
        m_slider->setAccessibleName(tr("Photo size"));
        m_slider->setToolTip(tr("Photo size (Ctrl+Wheel)"));
        m_slider->setFixedHeight(18);
        bar->addWidget(small);
        bar->addWidget(m_slider, 1);
        bar->addWidget(large);
        outer->addLayout(bar);

        m_scroll = new QScrollArea(this);
        m_scroll->setWidgetResizable(true);
        m_scroll->setFrameShape(QFrame::NoFrame);
        m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_host = new QWidget(m_scroll);
        m_grid = new QGridLayout(m_host);
        m_grid->setContentsMargins(0, 0, 0, 0);
        m_grid->setSpacing(AltPopupSpacing);
        m_scroll->setWidget(m_host);
        m_scroll->viewport()->installEventFilter(this);
        m_host->installEventFilter(this);
        outer->addWidget(m_scroll, 1);

        auto *bottom = new QHBoxLayout();
        bottom->setContentsMargins(0, 0, 0, 0);
        bottom->addStretch(1);
        auto *grip = new QSizeGrip(this);
        grip->setObjectName(u"AltPartSizeGrip"_qs);
        bottom->addWidget(grip, 0, Qt::AlignRight | Qt::AlignBottom);
        outer->addLayout(bottom);

        const BrickLink::Color *lotColor = lot->color();
        const int maxTiles = std::min(24, static_cast<int>(items.size()));
        for (int i = 0; i < maxTiles; ++i) {
            const BrickLink::Item *cand = items.at(i);
            auto *tile = new QToolButton(m_host);
            tile->setObjectName(u"AltPartTile"_qs);
            tile->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            tile->setCursor(Qt::PointingHandCursor);
            tile->setText(QString::fromLatin1(cand->id()));
            tile->setToolTip(QString::fromLatin1(cand->id()) + u"  "_qs + cand->name());
            tile->setAccessibleName(QString::fromLatin1(cand->id()) + u" "_qs + cand->name());
            const bool current = (cand == lot->item());
            tile->setStyleSheet(QStringLiteral(
                "QToolButton { background: %1; border: %2px solid %3; border-radius: 6px; font-size: 9px; color: %4; padding: 1px; }"
                "QToolButton:hover { border-color: #EEAC28; }")
                .arg(isDark ? u"#1b1f24"_qs : u"#f8fafc"_qs)
                .arg(current ? 2 : 1)
                .arg(current ? u"#EEAC28"_qs : (isDark ? u"#373e47"_qs : u"#dce3ea"_qs))
                .arg(isDark ? u"#8b949e"_qs : u"#475569"_qs));

            auto refreshIcon = [this, tile, cand, lotColor]() {
                if (!BrickLink::core() || !BrickLink::core()->pictureCache())
                    return;
                const BrickLink::Color *picColor = View::variantPictureColor(cand, lotColor);
                auto pic = BrickLink::core()->pictureCache()->picture(cand, picColor, true);
                if (pic && pic->isValid() && !pic->image().isNull()) {
                    const QSize icon = tile->iconSize();
                    QImage img = pic->image();
                    if (icon.isValid() && (img.width() != icon.width() || img.height() != icon.height()))
                        img = img.scaled(icon, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                    tile->setIcon(QIcon(QPixmap::fromImage(img)));
                }
            };
            m_refreshers.append(refreshIcon);
            refreshIcon();
            if (BrickLink::core() && BrickLink::core()->pictureCache()) {
                connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                        tile, [refreshIcon]() { refreshIcon(); });
            }
            tile->installEventFilter(this);
            connect(tile, &QToolButton::clicked, this, [this, cand]() {
                applyCandidate(cand, true);
            });
            m_tiles.append(tile);
        }

        // Restore tile size from Config (falling back to in-memory cache)
        int cfgTile = Config::inst()->value(u"MainWindow/SortingCockpit/AltPopupTile"_qs, 0).toInt();
        if (cfgTile < AltPopupMinTile && s_lastAltPopupTile >= AltPopupMinTile)
            cfgTile = s_lastAltPopupTile;
        m_tile = std::clamp(cfgTile > 0 ? cfgTile : AltPopupMinTile, AltPopupMinTile, AltPopupMaxTile);
        {
            const QSignalBlocker blocker(m_slider);
            m_slider->setValue(m_tile);
        }
        connect(m_slider, &QSlider::valueChanged, this, [this](int v) {
            if (!m_restoring)
                setTileSize(v, true);
        });

        applyTileSize();

        // Restore popup size from explicit W/H keys, QSize key, or in-memory cache
        const int cfgW = Config::inst()->value(u"MainWindow/SortingCockpit/AltPopupWidth"_qs, 0).toInt();
        const int cfgH = Config::inst()->value(u"MainWindow/SortingCockpit/AltPopupHeight"_qs, 0).toInt();
        QSize saved = (cfgW > 0 && cfgH > 0)
            ? QSize(cfgW, cfgH)
            : Config::inst()->value(u"MainWindow/SortingCockpit/AltPopupSize"_qs).toSize();
        if ((!saved.isValid() || saved.width() <= 0 || saved.height() <= 0) && s_lastAltPopupSize.isValid())
            saved = s_lastAltPopupSize;

        const int n = static_cast<int>(m_tiles.size());
        const int cols = std::min(n, 4);
        const int rows = (n + cols - 1) / cols;
        if (saved.isValid() && (saved.width() > 0) && (saved.height() > 0))
            m_targetSize = saved.expandedTo(minimumSize());
        else
            m_targetSize = QSize(cols * (m_tile + AltPopupSpacing) + 34,
                                 std::min(rows, 4) * (m_tile + AltPopupSpacing) + 64).expandedTo(minimumSize());
        resize(m_targetSize);
        reflow();
    }

    int tileSize() const { return m_tile; }

    void setTileSize(int t, bool resizePopup)
    {
        t = std::clamp(t, AltPopupMinTile, AltPopupMaxTile);
        if (t == m_tile)
            return;
        const int old = m_tile;
        m_tile = t;
        if (m_slider->value() != t) {
            const QSignalBlocker b(m_slider);
            m_slider->setValue(t);
        }
        applyTileSize();
        if (resizePopup) {
            const double f = double(t) / double(old);
            const QSize next = QSize(qRound(width() * f), qRound(height() * f)).expandedTo(minimumSize());
            resize(next);
            m_targetSize = next;
        }
        reflow();
        savePrefs();
    }

protected:
    void showEvent(QShowEvent *e) override
    {
        QFrame::showEvent(e);
        if (m_restoring) {
            if (m_targetSize.isValid() && size() != m_targetSize)
                resize(m_targetSize);
            reflow();
            QTimer::singleShot(0, this, [this]() {
                if (m_targetSize.isValid() && size() != m_targetSize)
                    resize(m_targetSize);
                reflow();
                m_restoring = false;
            });
        }
    }

    void resizeEvent(QResizeEvent *e) override
    {
        QFrame::resizeEvent(e);
        reflow();
        if (!m_restoring && isVisible()) {
            m_targetSize = size();
            savePrefs();
        }
    }

    void hideEvent(QHideEvent *e) override
    {
        if (!m_restoring)
            savePrefs();
        if (!m_closedNotified) {
            m_closedNotified = true;
            if (m_onClosed)
                m_onClosed(m_lot);
        }
        QFrame::hideEvent(e);
    }

    void closeEvent(QCloseEvent *e) override
    {
        if (!m_restoring)
            savePrefs();
        if (!m_closedNotified) {
            m_closedNotified = true;
            if (m_onClosed)
                m_onClosed(m_lot);
        }
        QFrame::closeEvent(e);
    }

    bool eventFilter(QObject *watched, QEvent *e) override
    {
        if (e->type() == QEvent::Wheel && watched != m_slider) {
            auto *we = static_cast<QWheelEvent *>(e);
            if (we->modifiers() & Qt::ControlModifier) {
                const int dy = we->angleDelta().y();
                if (dy != 0)
                    setTileSize(m_tile + ((dy > 0) ? 12 : -12), true);
                we->accept();
                return true;
            }
            const int dy = we->angleDelta().y();
            if (dy != 0) {
                stepVariant(dy < 0 ? 1 : -1);
                we->accept();
                return true;
            }
        }
        return QFrame::eventFilter(watched, e);
    }

    void wheelEvent(QWheelEvent *e) override
    {
        // Keep scroll-wheel working normally over the Small/Large zoom slider
        if (m_slider && m_slider->geometry().contains(e->position().toPoint())) {
            QFrame::wheelEvent(e);
            return;
        }
        if (e->modifiers() & Qt::ControlModifier) {
            const int dy = e->angleDelta().y();
            if (dy != 0)
                setTileSize(m_tile + ((dy > 0) ? 12 : -12), true);
            e->accept();
            return;
        }
        const int dy = e->angleDelta().y();
        if (dy != 0) {
            stepVariant(dy < 0 ? 1 : -1);
            e->accept();
            return;
        }
        QFrame::wheelEvent(e);
    }

    void applyCandidate(const BrickLink::Item *cand, bool closeAfter)
    {
        if (closeAfter)
            close();
        View *view = m_view;
        if (!view || !view->model() || !m_lot || !view->model()->index(m_lot).isValid() || !cand)
            return;
        if (m_lot->item() != cand) {
            BrickLink::Lot updated(*m_lot);
            updated.setItem(cand);
            if (cand->itemType() && !cand->itemType()->hasColors())
                updated.setColor(BrickLink::core()->color(0));
            view->model()->changeLot(m_lot, updated);
        }
        if (!closeAfter)
            refreshActiveTileHighlight();
    }

    void stepVariant(int delta)
    {
        const int count = std::min(static_cast<int>(m_tiles.size()), static_cast<int>(m_items.size()));
        if (count <= 1 || !m_lot)
            return;
        int cur = 0;
        for (int i = 0; i < count; ++i) {
            if (m_items.at(i) == m_lot->item()) {
                cur = i;
                break;
            }
        }
        const int next = (cur + delta % count + count) % count;
        applyCandidate(m_items.at(next), false);
        if (m_scroll && next < m_tiles.size())
            m_scroll->ensureWidgetVisible(m_tiles.at(next), 8, 8);
    }

    void refreshActiveTileHighlight()
    {
        const bool isDark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        const int count = std::min(static_cast<int>(m_tiles.size()), static_cast<int>(m_items.size()));
        for (int i = 0; i < count; ++i) {
            const bool current = m_lot && (m_items.at(i) == m_lot->item());
            m_tiles.at(i)->setStyleSheet(QStringLiteral(
                "QToolButton { background: %1; border: %2px solid %3; border-radius: 6px; font-size: 9px; color: %4; padding: 1px; }"
                "QToolButton:hover { border-color: #EEAC28; }")
                .arg(isDark ? u"#1b1f24"_qs : u"#f8fafc"_qs)
                .arg(current ? 2 : 1)
                .arg(current ? u"#EEAC28"_qs : (isDark ? u"#373e47"_qs : u"#dce3ea"_qs))
                .arg(isDark ? u"#8b949e"_qs : u"#475569"_qs));
        }
    }

private:
    void applyTileSize()
    {
        for (auto *tile : std::as_const(m_tiles)) {
            tile->setFixedSize(m_tile, m_tile);
            const int labelH = std::clamp(m_tile / 4, 18, 40);
            tile->setIconSize(QSize(m_tile - 10, m_tile - labelH - 4));
            QFont f = tile->font();
            f.setPixelSize(std::clamp(m_tile / 8, 9, 18));
            tile->setFont(f);
        }
        for (const auto &r : std::as_const(m_refreshers))
            r();
    }

    void reflow()
    {
        if (m_tiles.isEmpty() || !m_scroll)
            return;
        const int avail = std::max(m_tile, m_scroll->viewport()->width());
        const int cols = std::max(1, (avail + AltPopupSpacing) / (m_tile + AltPopupSpacing));
        if (cols == m_cols)
            return;
        m_cols = cols;
        for (auto *tile : std::as_const(m_tiles))
            m_grid->removeWidget(tile);
        for (int i = 0; i < m_tiles.size(); ++i)
            m_grid->addWidget(m_tiles.at(i), i / cols, i % cols, Qt::AlignLeft | Qt::AlignTop);
        for (int c = 0; c < 24; ++c)
            m_grid->setColumnStretch(c, (c == cols) ? 1 : 0);
    }

    void savePrefs() const
    {
        s_lastAltPopupTile = m_tile;
        s_lastAltPopupSize = size();
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupTile"_qs, m_tile);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupWidth"_qs, width());
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupHeight"_qs, height());
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupSize"_qs, size());
    }

    View *m_view;
    BrickLink::Lot *m_lot;
    QVector<const BrickLink::Item *> m_items;
    std::function<void(const BrickLink::Lot *)> m_onClosed;
    QVector<QToolButton *> m_tiles;
    QVector<std::function<void()>> m_refreshers;
    QSlider *m_slider = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_host = nullptr;
    QGridLayout *m_grid = nullptr;
    int m_tile = AltPopupMinTile;
    int m_cols = 0;
    QSize m_targetSize;
    bool m_restoring = true;
    bool m_closedNotified = false;
};

} // namespace

void View::showAlternatePartPopup(const QModelIndex &index)
{
    if (!m_table || !m_model || !index.isValid())
        return;
    BrickLink::Lot *lot = m_model->lot(index);
    if (!lot || !lot->item())
        return;

    // Clicking the exact same image cell right after its popout closed toggles it closed
    // instead of immediately reopening it.
    if ((lot == m_lastAltPopupLot) && m_lastAltPopupClosed.isValid() && (m_lastAltPopupClosed.elapsed() < 350)) {
        m_lastAltPopupLot = nullptr;
        return;
    }

    const auto items = alternateItemsForLot(lot);
    if (items.size() <= 1)
        return; // nothing else this row could have been

    auto *popup = new AltPartGridPopup(this, lot, items, [this](const BrickLink::Lot *closedLot) {
        m_lastAltPopupLot = closedLot;
        m_lastAltPopupClosed.restart();
    });
    const QPoint pos = m_table->viewport()->mapToGlobal(m_table->visualRect(index).bottomLeft());
    popup->move(pos);
    popup->show();
}

void View::updateLayoutGeometry()
{
    const QRect r = rect();
    int top = r.top();

    if (m_groupControlBar && !m_groupControlBarHidden) {
        const int barH = std::max(26, m_groupControlBar->sizeHint().height());
        m_groupControlBar->setGeometry(r.left(), top, r.width(), barH);
        top += barH;
    }

    if (m_groupListScroll && !m_groupControlBarHidden && m_groupListScroll->isVisible()) {
        if (m_groupListContainer)
            m_groupListContainer->adjustSize();
        const int rowsH = std::max(1, static_cast<int>(m_groupOrder.size())) * 26 + 10;
        const int scrollH = std::clamp(rowsH, 30, 140);
        m_groupListScroll->setGeometry(r.left(), top, r.width(), scrollH);
        top += scrollH;
    }

    if (m_table)
        m_table->setGeometry(r.left(), top, r.width(), std::max(0, r.bottom() - top + 1));
}

QString View::groupKeyForLot(const BrickLink::Lot *lot) const
{
    if (!lot)
        return { };

    switch (m_groupBy) {
    case GroupBy::None:
        return { };
    case GroupBy::Remarks: {
        const QString r = lot->remarks().trimmed();
        return r.isEmpty() ? u"__EMPTY__"_qs : r;
    }
    case GroupBy::Color:
        return lot->color() ? lot->color()->name() : tr("Not Applicable");
    case GroupBy::Category:
        return (lot->item() && lot->item()->category()) ? lot->item()->category()->name() : tr("(No Category)");
    case GroupBy::Condition:
        return (lot->condition() == BrickLink::Condition::New) ? tr("New") : tr("Used");
    case GroupBy::ItemType:
        return (lot->item() && lot->item()->itemType()) ? lot->item()->itemType()->name() : tr("(Unknown)");
    }
    return { };
}

QString View::groupDisplayTitle(const QString &groupKey) const
{
    if (m_groupBy == GroupBy::Remarks) {
        if (groupKey == u"__EMPTY__"_qs)
            return tr("(No Drawer)");
        return tr("Drawer: %1").arg(groupKey);
    }
    return groupKey;
}

void View::setGroupBy(GroupBy mode)
{
    if (m_groupBy == mode)
        return;

    m_groupBy = mode;
    m_collapsedGroups.clear();

    if (m_groupCombo) {
        const int idx = m_groupCombo->findData(int(mode));
        if (idx >= 0 && m_groupCombo->currentIndex() != idx) {
            m_groupCombo->blockSignals(true);
            m_groupCombo->setCurrentIndex(idx);
            m_groupCombo->blockSignals(false);
        }
    }

    const bool grouped = (mode != GroupBy::None);
    if (m_expandAllBtn)
        m_expandAllBtn->setVisible(grouped);
    if (m_collapseAllBtn)
        m_collapseAllBtn->setVisible(grouped);
    if (m_groupSummaryLabel)
        m_groupSummaryLabel->setVisible(grouped);

    if (grouped) {
        DocumentModel::Field sortField = DocumentModel::Remarks;
        switch (mode) {
        case GroupBy::Remarks:   sortField = DocumentModel::Remarks; break;
        case GroupBy::Color:     sortField = DocumentModel::Color; break;
        case GroupBy::Category:  sortField = DocumentModel::Category; break;
        case GroupBy::Condition: sortField = DocumentModel::Condition; break;
        case GroupBy::ItemType:  sortField = DocumentModel::ItemType; break;
        case GroupBy::None:      break;
        }
        m_model->multiSort({ { int(sortField), Qt::AscendingOrder } });
        rebuildGroups();
    } else {
        m_groupOrder.clear();
        if (m_groupListScroll)
            m_groupListScroll->setVisible(false);
        if (m_table && m_model) {
            for (int r = 0; r < m_model->rowCount(); ++r)
                m_table->setRowHidden(r, false);
        }
        updateLayoutGeometry();
    }

    emit groupByChanged(mode);
}

void View::setGroupCollapsed(const QString &groupKey, bool collapsed)
{
    if (collapsed)
        m_collapsedGroups.insert(groupKey);
    else
        m_collapsedGroups.remove(groupKey);
    if (m_groupBy != GroupBy::None)
        rebuildGroups();
}

void View::toggleGroupCollapsed(const QString &groupKey)
{
    setGroupCollapsed(groupKey, !m_collapsedGroups.contains(groupKey));
}

bool View::isGroupCollapsed(const QString &groupKey) const
{
    return m_collapsedGroups.contains(groupKey);
}

void View::soloGroup(const QString &groupKey)
{
    m_collapsedGroups.clear();
    for (const QString &k : std::as_const(m_groupOrder)) {
        if (k != groupKey)
            m_collapsedGroups.insert(k);
    }
    if (m_groupBy != GroupBy::None)
        rebuildGroups();
}

void View::expandAllGroups()
{
    m_collapsedGroups.clear();
    if (m_groupBy != GroupBy::None)
        rebuildGroups();
}

void View::collapseAllGroups()
{
    m_collapsedGroups = QSet<QString>(m_groupOrder.cbegin(), m_groupOrder.cend());
    if (m_groupBy != GroupBy::None)
        rebuildGroups();
}

bool View::isTableRowHidden(int row) const
{
    return m_table ? m_table->isRowHidden(row) : false;
}

void View::rebuildGroups()
{
    if (!m_model || !m_groupListLayout || !m_groupListScroll)
        return;

    struct GroupStats {
        int lotCount = 0;
        int pieceCount = 0;
        const BrickLink::Color *color = nullptr;
    };

    QStringList order;
    QHash<QString, GroupStats> stats;

    const int rows = m_model->rowCount();
    for (int r = 0; r < rows; ++r) {
        const auto *lot = m_model->lot(m_model->index(r, 0));
        if (!lot)
            continue;
        const QString key = groupKeyForLot(lot);
        if (!stats.contains(key))
            order.append(key);
        auto &st = stats[key];
        st.lotCount += 1;
        st.pieceCount += lot->quantity();
        if (!st.color && m_groupBy == GroupBy::Color)
            st.color = lot->color();
    }
    m_groupOrder = order;

    // Clear existing group header rows
    while (QLayoutItem *item = m_groupListLayout->takeAt(0)) {
        if (QWidget *w = item->widget())
            delete w;
        delete item;
    }

    int expandedCount = 0;
    const bool isDark = palette().color(QPalette::Window).lightness() < 128;

    for (const QString &key : std::as_const(order)) {
        const bool collapsed = m_collapsedGroups.contains(key);
        if (!collapsed)
            ++expandedCount;

        const auto &st = stats[key];
        const bool isActiveDrawer = (m_groupBy == GroupBy::Remarks)
                && !m_activeDrawer.isEmpty()
                && (key == m_activeDrawer);

        auto *rowFrame = new QFrame(m_groupListContainer);
        rowFrame->setFrameShape(QFrame::NoFrame);
        rowFrame->setFixedHeight(24);
        if (isActiveDrawer) {
            rowFrame->setStyleSheet(isDark
                    ? u"QFrame { background: rgba(74, 222, 128, 0.12); border-radius: 3px; }"_qs
                    : u"QFrame { background: rgba(26, 127, 55, 0.10); border-radius: 3px; }"_qs);
        }

        auto *rowLayout = new QHBoxLayout(rowFrame);
        rowLayout->setContentsMargins(4, 1, 4, 1);
        rowLayout->setSpacing(6);

        auto *toggleBtn = new QToolButton(rowFrame);
        toggleBtn->setText(collapsed ? u"+"_qs : u"−"_qs);
        toggleBtn->setFixedSize(20, 20);
        toggleBtn->setToolTip(collapsed ? tr("Expand group") : tr("Collapse group"));
        QFont bf = toggleBtn->font();
        bf.setBold(true);
        toggleBtn->setFont(bf);
        connect(toggleBtn, &QToolButton::clicked, this, [this, key]() {
            toggleGroupCollapsed(key);
        });
        rowLayout->addWidget(toggleBtn);

        if (st.color) {
            auto *swatch = new QLabel(rowFrame);
            swatch->setPixmap(QPixmap::fromImage(st.color->sampleImage(12, 12)));
            rowLayout->addWidget(swatch);
        }

        auto *titleBtn = new QToolButton(rowFrame);
        titleBtn->setAutoRaise(true);
        titleBtn->setText(groupDisplayTitle(key));
        QFont tf = titleBtn->font();
        tf.setBold(true);
        titleBtn->setFont(tf);
        connect(titleBtn, &QToolButton::clicked, this, [this, key]() {
            toggleGroupCollapsed(key);
        });
        rowLayout->addWidget(titleBtn);

        if (isActiveDrawer) {
            auto *badge = new QLabel(tr("Active"), rowFrame);
            badge->setStyleSheet(isDark
                    ? u"QLabel { color: #4ade80; font-weight: bold; padding: 0 4px; }"_qs
                    : u"QLabel { color: #1a7f37; font-weight: bold; padding: 0 4px; }"_qs);
            rowLayout->addWidget(badge);
        }

        auto *counts = new QLabel(tr("%1 · %2 pcs").arg(st.lotCount == 1 ? tr("1 lot") : tr("%1 lots").arg(st.lotCount)).arg(st.pieceCount), rowFrame);
        rowLayout->addWidget(counts);
        rowLayout->addStretch(1);

        auto *onlyBtn = new QToolButton(rowFrame);
        onlyBtn->setAutoRaise(true);
        onlyBtn->setText(tr("Only"));
        onlyBtn->setToolTip(tr("Collapse all other groups and show only this one"));
        connect(onlyBtn, &QToolButton::clicked, this, [this, key]() {
            soloGroup(key);
        });
        rowLayout->addWidget(onlyBtn);

        m_groupListLayout->addWidget(rowFrame);
    }

    if (order.isEmpty()) {
        auto *emptyLbl = new QLabel(tr("No items in this document yet."), m_groupListContainer);
        emptyLbl->setAlignment(Qt::AlignCenter);
        m_groupListLayout->addWidget(emptyLbl);
    }

    m_groupListScroll->setVisible(!m_groupControlBarHidden && m_groupBy != GroupBy::None);
    if (m_groupSummaryLabel) {
        m_groupSummaryLabel->setText(tr("%1 groups · %2 expanded").arg(order.size()).arg(expandedCount));
    }

    applyGroupRowVisibility();
    updateLayoutGeometry();
}

void View::applyGroupRowVisibility()
{
    if (!m_table || !m_model)
        return;

    const int rows = m_model->rowCount();
    if (m_groupBy == GroupBy::None && !m_drawerFilter.has_value()) {
        for (int r = 0; r < rows; ++r)
            m_table->setRowHidden(r, false);
        return;
    }

    for (int r = 0; r < rows; ++r) {
        const auto *lot = m_model->lot(m_model->index(r, 0));
        bool hide = false;
        if (m_drawerFilter.has_value()) {
            const QString rem = lot ? lot->remarks().trimmed() : QString();
            const QString drawerKey = rem.isEmpty() ? u"__EMPTY__"_qs : rem;
            if (drawerKey != *m_drawerFilter)
                hide = true;
        }
        if (!hide && m_groupBy != GroupBy::None) {
            const QString key = groupKeyForLot(lot);
            if (m_collapsedGroups.contains(key))
                hide = true;
        }
        m_table->setRowHidden(r, hide);
    }
    deselectHiddenRows();
}

void View::deselectHiddenRows()
{
    // Only the active view may do this, as other views on this document share the selection
    if (!m_table || !m_model || !m_actionConnectionContext
            || ((m_groupBy == GroupBy::None) && !m_drawerFilter.has_value())) {
        return;
    }
    QItemSelection hidden;
    const int lastColumn = m_model->columnCount() - 1;
    const auto selection = m_table->selectionModel()->selection();
    for (const auto &range : selection) {
        for (int first = range.top(); first <= range.bottom(); ++first) {
            if (!m_table->isRowHidden(first))
                continue;
            int last = first;
            while ((last < range.bottom()) && m_table->isRowHidden(last + 1))
                ++last;
            hidden.append(QItemSelectionRange(m_model->index(first, 0), m_model->index(last, lastColumn)));
            first = last;
        }
    }
    if (!hidden.isEmpty())
        m_table->selectionModel()->select(hidden, QItemSelectionModel::Deselect);
}

void View::repositionBlockOverlay()
{
    m_blockOverlay->resize(m_blockOverlay->sizeHint());
    auto p = rect().center() - QPoint(m_blockOverlay->width(), m_blockOverlay->height()) / 2;
    m_blockOverlay->move(p);
}

EventFilter::Result View::zoomFilter(QObject *o, QEvent *e)
{
    if ((e->type() == QEvent::Wheel) && (o == m_table->viewport())) {
        const auto *we = static_cast<QWheelEvent *>(e);
        if (we->modifiers() == Qt::ControlModifier) {
            double z = std::pow(1.001, we->angleDelta().y());
            setRowHeightFactor(m_rowHeightFactor * z);
            e->accept();
            return EventFilter::StopEventProcessing;
        }
    } else if ((e->type() == QEvent::NativeGesture) && (o == m_table->viewport())) {
        const auto *nge = static_cast<QNativeGestureEvent *>(e);
        if (nge->gestureType() == Qt::ZoomNativeGesture) {
            double z = 1 + nge->value();
            setRowHeightFactor(m_rowHeightFactor * z);
            e->accept();
            return EventFilter::StopEventProcessing;
        }
    }
    return EventFilter::ContinueEventProcessing;
}

double View::rowHeightFactor() const
{
    return m_rowHeightFactor;
}

void View::setRowHeightFactor(double factor)
{
    if (!Config::inst()->liveEditRowHeight())
        return;

    factor = std::clamp(factor, .5, 2.);

    if (!qFuzzyCompare(factor, m_rowHeightFactor)) {
        m_rowHeightFactor = factor;
        Config::inst()->setRowHeightPercent(int(factor * 100));
    }
}


void View::print(bool asPdf)
{
    if (m_model->filteredLots().isEmpty())
        return;

    auto *dlg = new PrintDialog(asPdf, this);
    connect(dlg, &PrintDialog::paintRequested,
            this, [=, this](QPrinter *previewPrt, const QList<uint> &pages, double scaleFactor,
            uint *maxPageCount, double *maxWidth) {
        printPages(previewPrt, (previewPrt->printRange() == QPrinter::Selection)
                   ? selectedLots() : model()->filteredLots(),
                   pages, scaleFactor, maxPageCount, maxWidth);
    });
    dlg->setWindowModality(Qt::ApplicationModal);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
}

void View::printScriptAction(PrintingScriptAction *printingAction)
{
    auto *dlg = new PrintDialog(false /*asPdf*/, this);
    dlg->setWindowModality(Qt::ApplicationModal);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setProperty("bsFailOnce", false);

    connect(dlg, &PrintDialog::paintRequested,
            this, [=, this](QPrinter *previewPrt, const QList<uint> &pages, double scaleFactor,
            uint *maxPageCount, double *maxWidth) {
        try {
            Q_UNUSED(scaleFactor)
            Q_UNUSED(maxWidth)
            previewPrt->setFullPage(true);
            printingAction->executePrint(previewPrt, document(),
                                         previewPrt->printRange() == QPrinter::Selection,
                                         pages, maxPageCount);
        } catch (const Exception &e) {
            if (!dlg->property("bsFailOnce").toBool()) {
                dlg->setProperty("bsFailOnce", true);

                QString msg = e.errorString();
                if (msg.isEmpty())
                    msg = tr("Printing failed.");
                else
                    msg.replace(u"\n"_qs, u"<br>"_qs);

                QMetaObject::invokeMethod(this, [=]() {
                    UIHelpers::warning(msg);
                }, Qt::QueuedConnection);

                dlg->deleteLater();
            }
        }
    });
    dlg->show();
}

bool View::printPages(QPrinter *prt, const LotList &lots, const QList<uint> &pages,
                      double scaleFactor, uint *maxPageCount, double *maxWidth)
{
    if (maxPageCount)
        *maxPageCount = 0;
    if (maxWidth) // add a safety margin for rounding errors
        *maxWidth = 0.001;

    if (!prt)
        return false;

    prt->setDocName(document()->fileNameOrTitle()); // no absolute paths allowed

    QPainter p;
    if (!p.begin(prt))
        return false;

    double prtDpi = double(prt->logicalDpiX() + prt->logicalDpiY()) / 2;
    double winDpi = double(m_table->logicalDpiX() + m_table->logicalDpiX()) / 2 * m_table->devicePixelRatioF();

    QRectF pageRect = prt->pageLayout().paintRect(QPageLayout::Inch);
    pageRect = QRectF(QPointF(), pageRect.size() * prtDpi);

    double rowHeight = double(m_table->verticalHeader()->defaultSectionSize()) * prtDpi / winDpi * scaleFactor;
    int rowsPerPage = int((pageRect.height() - /* all headers and footers */ 2 * rowHeight) / rowHeight);

    if (rowsPerPage <= 0)
        return false;

    int pagesDown = (int(lots.size()) + rowsPerPage - 1) / rowsPerPage;

    QMap<int, QPair<DocumentModel::Field, double>> colWidths;
    for (int f = DocumentModel::Index; f < DocumentModel::FieldCount; ++f) {
        if (m_header->isSectionHidden(f))
            continue;
        int cw = m_header->sectionSize(f);
        if (cw <= 0)
            continue;
        double fcw = cw * prtDpi / winDpi;
        if (maxWidth)
            *maxWidth += fcw;
        colWidths.insert(m_header->visualIndex(f), qMakePair(DocumentModel::Field(f), fcw * scaleFactor));
    }

    QVector<QVector<QPair<DocumentModel::Field, double>>> colWidthsPerPageAcross;
    QVector<QPair<DocumentModel::Field, double>> curPageColWidths;
    curPageColWidths.reserve(colWidths.size());
    double cwUsed = 0;
    for (const auto &cw : colWidths) {
        if (!qFuzzyIsNull(cwUsed) && ((cwUsed + cw.second) > pageRect.width())) {
            colWidthsPerPageAcross.append(curPageColWidths);
            curPageColWidths.clear();
            cwUsed = 0;
        }
        auto cwClamped = qMakePair(cw.first, std::min(cw.second, double(pageRect.width())));
        cwUsed += cwClamped.second;
        curPageColWidths.append(cwClamped);
    }
    if (!curPageColWidths.isEmpty())
        colWidthsPerPageAcross.append(curPageColWidths);

    int pagesAcross = int(colWidthsPerPageAcross.size());
    int pageCount = 0;
    bool needNewPage = false;

    auto *dd = static_cast<DocumentDelegate *>(m_table->itemDelegate());

    QFont f = m_table->font();
    f.setPointSizeF(f.pointSizeF() * scaleFactor / m_table->devicePixelRatioF());
    p.setFont(f);

    QPen gridPen(Qt::darkGray, prtDpi / 96 * scaleFactor);
    QColor headerTextColor(Qt::white);
    double margin = 2 * prtDpi / 96 * scaleFactor;

    if (maxPageCount)
        *maxPageCount = uint(pagesDown * pagesAcross);

    for (int pd = 0; pd < pagesDown; ++pd) {
        for (int pa = 0; pa < pagesAcross; ++pa) {
            pageCount++;

            if (!pages.isEmpty() && !pages.contains(uint(pageCount)))
                continue;

            if (needNewPage)
                prt->newPage();
            else
                needNewPage = true;

            // print footer
            {
                QRectF footerRect(pageRect);
                footerRect.setTop(footerRect.bottom() - rowHeight);

                p.setPen(gridPen);
                QRectF boundingRect;
                p.drawText(footerRect, Qt::AlignRight | Qt::AlignBottom, tr("Page %1/%2")
                           .arg(pageCount).arg(pagesAcross * pagesDown), &boundingRect);
                footerRect.setWidth(footerRect.width() - boundingRect.width() - 5 * margin);
                p.drawText(footerRect, Qt::AlignLeft | Qt::AlignBottom, document()->filePathOrTitle());
            }

            const auto &colWidthsAcross = colWidthsPerPageAcross.at(pa);
            double dx = pageRect.left();
            bool firstColumn = true;

            for (const auto &cw : colWidthsAcross) {
                QString title = model()->headerData(cw.first, Qt::Horizontal).toString();
                Qt::Alignment align = Qt::Alignment(model()->headerData(cw.first, Qt::Horizontal,
                                                                        Qt::TextAlignmentRole).toInt());
                double w = cw.second;

                double dy = pageRect.top();

                // print header
                QRectF headerRect(dx, dy, w, rowHeight);
                p.setPen(gridPen);
                p.fillRect(headerRect, gridPen.color());
                p.drawRect(headerRect);

                p.setPen(headerTextColor);
                headerRect = headerRect.marginsRemoved({ margin, 0, margin, 0});
                p.drawText(headerRect, int(align), title);

                dy += rowHeight;

                int li = pd * rowsPerPage; // start at lot index
                for (int l = li; l < std::min(li + rowsPerPage, int(lots.size())); ++l) {
                    const Lot *lot = lots.at(l);
                    QModelIndex idx = model()->index(lot, cw.first);

                    QStyleOptionViewItem options;
                    m_table->initViewItemOption(&options);

                    options.rect = QRectF(dx, dy, w, rowHeight).toRect();
                    options.decorationSize *= (prtDpi / winDpi) * scaleFactor;
                    options.font = p.font();
                    options.fontMetrics = p.fontMetrics();
                    options.index = idx;
                    options.state.setFlag(QStyle::State_Selected, false);
                    options.palette = QPalette(Qt::lightGray);

                    dd->paint(&p, options, idx);

                    p.setPen(gridPen);
                    p.drawLine(options.rect.topRight(), options.rect.bottomRight());
                    p.drawLine(options.rect.bottomRight(), options.rect.bottomLeft());
                    if (firstColumn)
                        p.drawLine(options.rect.topLeft(), options.rect.bottomLeft());

                    dy += rowHeight;
                }
                dx += w;
                firstColumn = false;
            }
        }
    }
    return true;
}

#include "moc_view.cpp"
#include "moc_view_p.cpp"

namespace {

struct AfterDrawerPrompt
{
    QPointer<QObject> context;
    std::function<void()> fn;
};

int s_openDrawerPrompts = 0;
QVector<AfterDrawerPrompt> s_afterDrawerPrompt;

} // namespace

bool View::isDrawerPromptOpen()
{
    return s_openDrawerPrompts != 0;
}

void View::runAfterDrawerPrompt(QObject *context, const std::function<void()> &fn)
{
    if (isDrawerPromptOpen())
        s_afterDrawerPrompt.append(AfterDrawerPrompt { context, fn });
    else
        QTimer::singleShot(0, context, fn);
}

bool View::confirmDrawerBeforeAdd()
{
    if (!m_cockpitMode || !m_activeDrawer.isEmpty() || m_allowEmptyDrawer)
        return true;
    if (!m_interactiveEmptyDrawerPrompt)
        return false;

    QDialog dlg(window());
    dlg.setWindowTitle(tr("No Drawer Assigned"));
    auto *lay = new QVBoxLayout(&dlg);
    auto *msg = new QLabel(tr("No Drawer Assigned — Are you sure you want to leave the drawer (Remarks) empty?"), &dlg);
    msg->setWordWrap(true);
    lay->addWidget(msg);
    auto *edit = new QLineEdit(&dlg);
    edit->setPlaceholderText(tr("Drawer code, e.g. a0001-1a"));
    edit->setAccessibleName(tr("Drawer code"));
    lay->addWidget(edit);

    auto *buttons = new QDialogButtonBox(&dlg);
    auto *setBtn = buttons->addButton(tr("Set Drawer && Add"), QDialogButtonBox::AcceptRole);
    auto *leaveBtn = buttons->addButton(tr("Leave Empty"), QDialogButtonBox::DestructiveRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    setBtn->setDefault(true);
    setBtn->setEnabled(false);
    lay->addWidget(buttons);

    int choice = 0; // 0 cancel, 1 set, 2 leave, 3 auto-set externally (e.g. phone barcode scan)
    connect(edit, &QLineEdit::textChanged, setBtn, [setBtn](const QString &txt) {
        setBtn->setEnabled(!txt.trimmed().isEmpty());
    });
    connect(setBtn, &QPushButton::clicked, &dlg, [&]() { choice = 1; dlg.accept(); });
    connect(leaveBtn, &QPushButton::clicked, &dlg, [&]() { choice = 2; dlg.accept(); });
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(edit, &QLineEdit::returnPressed, &dlg, [&]() {
        if (!edit->text().trimmed().isEmpty()) {
            choice = 1;
            dlg.accept();
        }
    });
    const auto extConn = connect(this, &View::activeDrawerChanged, &dlg, [&](const QString &dr) {
        if (!dr.trimmed().isEmpty()) {
            choice = 3;
            dlg.accept();
        }
    });
    edit->setFocus();
    ++s_openDrawerPrompts;
    dlg.exec();
    --s_openDrawerPrompts;
    disconnect(extConn);

    if (!isDrawerPromptOpen()) {
        const auto waiting = std::exchange(s_afterDrawerPrompt, { });
        for (const auto &w : waiting) {
            if (w.context)
                QTimer::singleShot(0, w.context.data(), w.fn);
        }
    }

    if (choice == 3)
        return !m_activeDrawer.isEmpty();
    if (choice == 1) {
        setActiveDrawer(edit->text());
        return !m_activeDrawer.isEmpty();
    }
    if (choice == 2) {
        m_allowEmptyDrawer = true;
        m_drawerClearedByUser = true;
        return true;
    }
    return false;
}

void View::selectLot(BrickLink::Lot *lot)
{
    if (!lot || !m_model || !m_table || !m_table->selectionModel())
        return;
    const QModelIndex idx = m_model->index(lot);
    if (!idx.isValid())
        return;
    m_table->setCurrentIndex(idx);
    m_table->selectionModel()->select(idx, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_table->scrollTo(idx);
}

bool View::deleteLotUndoable(BrickLink::Lot *lot)
{
    if (!lot || !m_model || !m_model->index(lot).isValid())
        return false;
    if (m_lastAddedLot == lot)
        m_lastAddedLot = nullptr;
    m_pendingDeleteRow = m_model->index(lot).row();
    m_model->removeLots({ lot });
    selectRowAfterDelete();
    return true;
}

bool View::deleteSelectedLotsUndoable()
{
    if (!m_model)
        return false;
    LotList lots;
    int firstRow = -1;
    for (auto *lot : selectedLots()) {
        if (lot && m_model->index(lot).isValid()) {
            lots.append(lot);
            const int r = m_model->index(lot).row();
            firstRow = (firstRow < 0) ? r : std::min(firstRow, r);
        }
    }
    if (lots.isEmpty())
        return false;
    m_lastAddedLot = nullptr;
    m_pendingDeleteRow = firstRow;
    m_model->removeLots(lots);
    selectRowAfterDelete();
    return true;
}

BrickLink::Lot *View::selectedRowLot() const
{
    if (!m_model)
        return nullptr;
    const auto &sel = selectedLots();
    if (sel.size() == 1 && sel.constFirst() && m_model->index(sel.constFirst()).isValid())
        return sel.constFirst();
    return nullptr;
}

void View::selectRowAfterDelete()
{
    if (!m_model || !m_table)
        return;
    if ((m_pendingDeleteRow < 0) && (m_pendingDeleteRowCandidate >= 0) && !m_lotsBeforeLayoutChange.isEmpty()) {
        // Keyboard Delete (or other removal): advance only if a previously selected lot is gone.
        const auto &lotsNow = m_model->lots();
        const QSet<const BrickLink::Lot *> live(lotsNow.cbegin(), lotsNow.cend());
        bool removedSelected = false;
        if (m_table->selectionModel()) {
            for (const auto &idx : m_table->selectionModel()->selectedRows()) {
                const auto *l = m_model->lot(idx);
                if (l && !m_lotsBeforeLayoutChange.contains(l))
                    removedSelected = false;
            }
        }
        for (const auto *l : std::as_const(m_lotsBeforeLayoutChange)) {
            if (!live.contains(l)) {
                removedSelected = true;
                break;
            }
        }
        const bool selectionLost = !m_table->selectionModel() || m_table->selectionModel()->selectedRows().isEmpty();
        if (removedSelected && selectionLost)
            m_pendingDeleteRow = m_pendingDeleteRowCandidate;
        m_pendingDeleteRowCandidate = -1;
        m_lotsBeforeLayoutChange.clear();
    }
    if (m_pendingDeleteRow < 0)
        return;
    const int row = m_pendingDeleteRow;
    m_pendingDeleteRow = -1;
    const int count = m_model->rowCount();
    auto *sm = m_table->selectionModel();
    if (!sm)
        return;
    if (count <= 0) {
        sm->clear();
        sm->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
        emit lotSelectionChanged();
        return;
    }
    // Skip rows hidden by the drawer filter, searching downward first.
    int target = std::min(row, count - 1);
    auto hidden = [this](int r) { return m_table->isRowHidden(r); };
    if (hidden(target)) {
        int found = -1;
        for (int r = target; r < count && found < 0; ++r) {
            if (!hidden(r))
                found = r;
        }
        for (int r = target - 1; r >= 0 && found < 0; --r) {
            if (!hidden(r))
                found = r;
        }
        if (found >= 0)
            target = found;
    }
    const int col = std::max(0, m_table->currentIndex().column());
    const QModelIndex idx = m_model->index(target, col);
    m_table->setCurrentIndex(idx);
    sm->select(idx, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_table->scrollTo(idx);
    emit lotSelectionChanged();
}

void View::noteSelectionBeforeLayoutChange()
{
    if (!m_cockpitMode || !m_model || !m_table || !m_table->selectionModel())
        return;
    // The layoutChanged handler treats every lot missing from this set as newly added, so it has to
    // be current for every change, even if a delete already knows which row to select afterwards.
    m_lotsBeforeLayoutChange.clear();
    for (const auto *lot : m_model->lots())
        m_lotsBeforeLayoutChange.insert(lot);
    if (m_pendingDeleteRow >= 0)
        return;
    const auto rows = m_table->selectionModel()->selectedRows();
    int sel = -1;
    for (const auto &idx : rows)
        sel = (sel < 0) ? idx.row() : std::min(sel, idx.row());
    m_pendingDeleteRowCandidate = sel;
}


const BrickLink::Color *View::suggestedColorForLot(const BrickLink::Lot *lot) const
{
    if (!lot)
        return nullptr;
    return m_lotScanMeta.value(lot).suggestedColor;
}

const BrickLink::Color *View::variantPictureColor(const BrickLink::Item *item, const BrickLink::Color *lotColor)
{
    if (!item || !lotColor || !item->itemType() || !item->itemType()->hasColors())
        return lotColor;
    const auto known = item->knownColors();
    if (known.isEmpty() || known.contains(lotColor))
        return lotColor;
    const BrickLink::Color *fb = item->defaultColor();
    if (!fb || (fb->id() == 0) || !known.contains(fb))
        fb = known.constFirst();
    return fb ? fb : lotColor;
}

bool View::eventFilter(QObject *watched, QEvent *event)
{
    if (m_table && watched == m_table->viewport()) {
        if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent *>(event);
            const QModelIndex idx = m_table->indexAt(me->pos());
            const int nr = idx.isValid() ? idx.row() : -1;
            const int nc = idx.isValid() ? idx.column() : -1;
            if (nr != m_hoveredRow || nc != m_hoveredCol) {
                const int oldRow = m_hoveredRow;
                m_hoveredRow = nr;
                m_hoveredCol = nc;
                if (m_delegate)
                    m_delegate->setHoveredCell(nr, nc);
                if (oldRow >= 0 || nr >= 0)
                    m_table->viewport()->update();
            }
            if (m_cockpitMode && idx.isValid() && m_model) {
                bool pointing = false;
                if (const auto *lot = m_model->lot(idx); lot && lot->item()) {
                    if (idx.column() == DocumentModel::Picture) {
                        pointing = (variantCountForLot(lot) > 0);
                    } else if (idx.column() == DocumentModel::Description && m_delegate) {
                        const bool hasMinifig = (lot->item()->itemTypeId() == 'M' && lot->item()->hasInventory());
                        pointing = m_delegate->seeSimilarButtonRect(m_table->visualRect(idx), hasMinifig).contains(me->pos());
                    }
                }
                m_table->viewport()->setCursor(pointing ? Qt::PointingHandCursor : Qt::ArrowCursor);
            } else {
                m_table->viewport()->setCursor(Qt::ArrowCursor);
            }
        } else if (event->type() == QEvent::Leave) {
            if (m_hoveredRow >= 0 || m_hoveredCol >= 0) {
                m_hoveredRow = -1;
                m_hoveredCol = -1;
                if (m_delegate)
                    m_delegate->setHoveredCell(-1, -1);
                m_table->viewport()->setCursor(Qt::ArrowCursor);
                m_table->viewport()->update();
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

int View::variantCountForItem(const BrickLink::Item *item)
{
    if (!item)
        return 0;
    QSet<const BrickLink::Item *> others;
    for (const auto *rm : item->relationshipMatches()) {
        if (!rm)
            continue;
        for (const auto *it : rm->items()) {
            if (it && it != item)
                others.insert(it);
        }
    }
    return int(others.size());
}

int View::variantCountForLot(const BrickLink::Lot *lot) const
{
    if (!lot || !lot->item())
        return 0;
    const auto items = alternateItemsForLot(lot);
    return std::max(0, int(items.size()) - 1);
}

QVector<const BrickLink::Item *> View::alternateItemsForLot(const BrickLink::Lot *lot) const
{
    QVector<const BrickLink::Item *> out;
    if (!lot)
        return out;
    auto add = [&out](const BrickLink::Item *it) {
        if (it && !out.contains(it))
            out.append(it);
    };
    const auto meta = m_lotScanMeta.value(lot);
    // Deterministic order that does not depend on which variant the row currently holds:
    // Brickognize candidates in scan order, then every related mold variant sorted by id.
    for (const auto &c : meta.candidates)
        add(c.item);
    const int candidateCount = static_cast<int>(out.size());

    QVector<const BrickLink::Item *> seeds = out;
    auto addSeed = [&seeds](const BrickLink::Item *it) {
        if (it && !seeds.contains(it))
            seeds.append(it);
    };
    addSeed(lot->item());
    for (const auto *prev : m_altSeen.value(lot))
        addSeed(prev);
    QVector<const BrickLink::Item *> related;
    for (const auto *seed : std::as_const(seeds)) {
        for (const auto *rm : seed->relationshipMatches()) {
            if (!rm)
                continue;
            for (const auto *it : rm->items()) {
                if (it && !related.contains(it))
                    related.append(it);
            }
        }
    }
    for (const auto *seed : std::as_const(seeds)) {
        if (!related.contains(seed))
            related.append(seed);
    }
    std::sort(related.begin(), related.end(), [](const BrickLink::Item *a, const BrickLink::Item *b) {
        if (a->itemTypeId() != b->itemTypeId())
            return a->itemTypeId() < b->itemTypeId();
        return Utility::naturalCompare(QString::fromLatin1(a->id()), QString::fromLatin1(b->id()))
               == std::strong_ordering::less;
    });
    for (const auto *it : std::as_const(related))
        add(it);
    Q_UNUSED(candidateCount)
    // Remember everything shown so swapping to a variant never drops earlier tiles.
    m_altSeen.insert(lot, out);
    return out;
}

// ── Sorting Cockpit v2.4: Auto-Price (BrickStore built-in Price Guide) ──────────

BrickLink::Time View::savedAutoPriceTime()
{
    const int v = Config::inst()->value(u"MainWindow/SortingCockpit/AutoPriceTime"_qs,
                                        int(BrickLink::Time::PastSix)).toInt();
    return (v == int(BrickLink::Time::Current)) ? BrickLink::Time::Current : BrickLink::Time::PastSix;
}

BrickLink::Price View::savedAutoPriceType()
{
    const int v = Config::inst()->value(u"MainWindow/SortingCockpit/AutoPriceType"_qs,
                                        int(BrickLink::Price::Average)).toInt();
    if (v >= int(BrickLink::Price::Lowest) && v < int(BrickLink::Price::Count))
        return static_cast<BrickLink::Price>(v);
    return BrickLink::Price::Average;
}

View::AutoPriceConditionMode View::savedAutoPriceConditionMode()
{
    const int v = Config::inst()->value(u"MainWindow/SortingCockpit/AutoPriceCondition"_qs,
                                        int(AutoPriceConditionMode::MatchLot)).toInt();
    if (v == int(AutoPriceConditionMode::ForceUsed))
        return AutoPriceConditionMode::ForceUsed;
    if (v == int(AutoPriceConditionMode::ForceNew))
        return AutoPriceConditionMode::ForceNew;
    return AutoPriceConditionMode::MatchLot;
}

void View::setAutoPriceOption(BrickLink::Time time, BrickLink::Price price, AutoPriceConditionMode condMode)
{
    Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPriceTime"_qs, int(time));
    Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPriceType"_qs, int(price));
    Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPriceCondition"_qs, int(condMode));
    const bool changed = (m_autoPriceTime != time || m_autoPriceType != price || m_autoPriceConditionMode != condMode);
    m_autoPriceTime = time;
    m_autoPriceType = price;
    m_autoPriceConditionMode = condMode;
    if (changed) {
        emit autoPriceOptionChanged();
        if (m_autoPriceEnabled && m_cockpitMode && m_model) {
            for (BrickLink::Lot *lot : m_model->lots()) {
                if (lot && !m_manualPriceLots.contains(lot))
                    requestAutoPriceForLot(lot, /*allowOverwriteAuto=*/true);
            }
        }
    }
}

void View::setAutoPriceEnabled(bool enabled)
{
    if (m_autoPriceEnabled == enabled)
        return;
    m_autoPriceEnabled = enabled;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPrice"_qs, enabled);
    emit autoPriceChanged(enabled);
}

void View::updateRemarksHeaderTitle()
{
    if (!m_model)
        return;
    m_model->setRemarksHeaderTitle((m_cockpitMode && m_drawerModeEnabled) ? tr("Remarks / Drawer") : QString());
}

void View::setDrawerModeEnabled(bool enabled)
{
    if (m_drawerModeEnabled == enabled)
        return;
    m_drawerModeEnabled = enabled;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/DrawerMode"_qs, enabled);
    updateRemarksHeaderTitle();
    emit drawerModeChanged(enabled);
}

void View::setRemarkLockEnabled(bool enabled)
{
    if (m_remarkLockEnabled == enabled)
        return;
    m_remarkLockEnabled = enabled;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/RemarkLock"_qs, enabled);
    emit remarkLockChanged(enabled);
}

void View::setAutoApplyColorEnabled(bool enabled)
{
    if (m_autoApplyColorEnabled == enabled)
        return;
    m_autoApplyColorEnabled = enabled;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoApplyBrickognizeColor"_qs, enabled);
    emit autoApplyColorChanged(enabled);
}

void View::applyResolvedAutoPrice(BrickLink::Lot *lot, double unitPrice, bool allowOverwriteAuto)
{
    if (!lot || !m_model || !m_model->index(lot).isValid())
        return;
    if (unitPrice <= 0.0 || std::isnan(unitPrice))
        return;
    if (m_manualPriceLots.contains(lot))
        return;
    if (!allowOverwriteAuto && !qFuzzyIsNull(lot->price()))
        return;
    if (qAbs(lot->price() - unitPrice) < 0.0005)
        return;

    m_resolvedAutoPrices.insert(lot, ResolvedAutoPrice { priceStateOf(lot), m_model->currencyCode(),
                                                         unitPrice, allowOverwriteAuto });
    m_autoPriceTimer->start();
}

View::PriceState View::priceStateOf(const BrickLink::Lot *lot)
{
    return PriceState { lot->item(), lot->color(), lot->condition(), lot->price() };
}

bool View::isAutoPrice(const BrickLink::Lot *lot, double price) const
{
    const auto prices = m_autoPrices.value(lot);
    return std::any_of(prices.cbegin(), prices.cend(), [price](double autoPrice) {
        return qAbs(price - autoPrice) < 0.0005;
    });
}

void View::trackPriceChanges()
{
    // dataChanged() is delayed, merged into one big rectangle and also used for simple repaints:
    // the only way to find the lots that were really edited is to compare them.
    if (!m_model)
        return;

    const QString currency = m_model->currencyCode();
    const bool currencyChanged = (std::exchange(m_priceStatesCurrency, currency) != currency);

    for (BrickLink::Lot *lot : m_model->lots()) {
        const auto it = m_priceStates.find(lot);
        if (it == m_priceStates.end())
            continue;

        const PriceState before = std::exchange(*it, priceStateOf(lot));
        const bool priceChanged = (qAbs(before.price - it->price) >= 0.0005);
        const bool keyChanged = !before.hasSameKey(*it);
        it->changedBy = before.changedBy;
        if (!priceChanged && !keyChanged)
            continue;

        const bool hasPrice = !qFuzzyIsNull(it->price);
        if (keyChanged || !hasPrice) {
            const auto *undo = m_model->undoStack();
            const bool isMacro = (undo->index() < undo->count()) && !undo->canRedo();
            it->changedBy = isMacro ? undo->index() : (undo->index() - 1);
        }
        if (currencyChanged && hasPrice && isAutoPrice(lot, before.price))
            m_autoPrices[lot].append(it->price); // still the same price, just converted

        if (hasPrice && !isAutoPrice(lot, it->price))
            m_manualPriceLots.insert(lot);
        else
            m_manualPriceLots.remove(lot);

        // Clearing a price is a request for a new one, but undoing an auto-price is not
        const bool priceCleared = priceChanged && !hasPrice && !m_model->undoStack()->canRedo();
        if ((keyChanged || priceCleared) && m_cockpitMode && m_autoPriceEnabled
                && !m_manualPriceLots.contains(lot)) {
            QTimer::singleShot(0, this, [this, lot]() {
                if (m_cockpitMode && m_autoPriceEnabled && m_model && m_model->index(lot).isValid()
                        && !m_manualPriceLots.contains(lot)) {
                    requestAutoPriceForLot(lot, true);
                }
            });
        }
    }
}

void View::pushResolvedAutoPrices()
{
    if (m_resolvedAutoPrices.isEmpty() || !m_model)
        return;

    // The index is only at the end if there is no macro being recorded and if there is nothing to
    // redo, which would be lost by pushing now. QUndoStack::indexChanged() starts another attempt.
    const auto *undo = m_model->undoStack();
    if (undo->index() < undo->count()) {
        if (undo->canRedo()) { // the next command will replace the one that asked for the price
            for (auto it = m_resolvedAutoPrices.cbegin(); it != m_resolvedAutoPrices.cend(); ++it) {
                if (auto state = m_priceStates.find(it.key()); state != m_priceStates.end())
                    state->changedBy = -1;
            }
        }
        return;
    }

    const auto resolved = std::exchange(m_resolvedAutoPrices, { });
    // A price belongs to the edit that asked for it, if that is still the last one: a single undo
    // reverts both. All other prices get their own undo step.
    std::vector<std::pair<BrickLink::Lot *, BrickLink::Lot>> amendments;
    std::vector<std::pair<BrickLink::Lot *, BrickLink::Lot>> changes;
    for (auto it = resolved.cbegin(); it != resolved.cend(); ++it) {
        BrickLink::Lot *lot = it.key();
        if (!m_model->index(lot).isValid() || !it->pricedFor.hasSameKey(priceStateOf(lot)))
            continue;
        if (it->currency != m_model->currencyCode()) {
            requestAutoPriceForLot(lot, it->allowOverwriteAuto);
            continue;
        }
        if (!qFuzzyIsNull(lot->price())
                && (!it->allowOverwriteAuto || !isAutoPrice(lot, lot->price()))) {
            continue;
        }
        if (qAbs(lot->price() - it->unitPrice) < 0.0005)
            continue;

        BrickLink::Lot updated(*lot);
        updated.setPrice(it->unitPrice);
        const bool isLastEdit = (m_priceStates.value(lot).changedBy == (undo->index() - 1));
        (isLastEdit ? amendments : changes).emplace_back(lot, updated);
        m_autoPrices[lot].append(it->unitPrice);
    }
    if (!m_model->amendLastCommand(amendments))
        changes.insert(changes.end(), amendments.cbegin(), amendments.cend());
    if (changes.empty())
        return;

    const int count = int(changes.size());
    m_model->beginMacro();
    m_model->changeLots(changes, DocumentModel::Price);
    m_model->endMacro(tr("Auto-priced %n item(s)", nullptr, count));
}

bool View::applyAutoPriceFromGuide(BrickLink::Lot *lot, const BrickLink::PriceGuide *pg,
                                   bool allowOverwriteAuto)
{
    if (!lot || !pg || !pg->isValid() || !m_model || !m_model->index(lot).isValid())
        return false;
    if (m_manualPriceLots.contains(lot))
        return false;

    const auto cond = (m_autoPriceConditionMode == AutoPriceConditionMode::ForceUsed)
        ? BrickLink::Condition::Used
        : ((m_autoPriceConditionMode == AutoPriceConditionMode::ForceNew)
               ? BrickLink::Condition::New
               : lot->condition());
    const auto fallbackTime = (m_autoPriceTime == BrickLink::Time::PastSix)
        ? BrickLink::Time::Current : BrickLink::Time::PastSix;
    double basePrice = pg->price(m_autoPriceTime, cond, m_autoPriceType);
    if (qFuzzyIsNull(basePrice))
        basePrice = pg->price(fallbackTime, cond, m_autoPriceType);
    if (qFuzzyIsNull(basePrice) && m_autoPriceType != BrickLink::Price::Average)
        basePrice = pg->price(m_autoPriceTime, cond, BrickLink::Price::Average);
    if (basePrice <= 0.0)
        return false;

    const double rate = Currency::inst() ? Currency::inst()->rate(m_model->currencyCode()) : 1.0;
    const double converted = basePrice * (rate > 0.0 ? rate : 1.0);
    applyResolvedAutoPrice(lot, converted, allowOverwriteAuto);
    return true;
}

void View::requestAutoPriceForLot(BrickLink::Lot *lot, bool allowOverwriteAuto)
{
    if (!m_autoPriceEnabled || !lot || !lot->item() || !lot->color() || !m_model || !m_model->index(lot).isValid())
        return;
    if (m_manualPriceLots.contains(lot))
        return;
    if (!allowOverwriteAuto && !qFuzzyIsNull(lot->price()))
        return;

    if (m_autoPriceResolverForTesting) {
        const double resolved = m_autoPriceResolverForTesting(lot->item(), lot->color(), lot->condition());
        if (resolved > 0.0)
            applyResolvedAutoPrice(lot, resolved, allowOverwriteAuto);
        return;
    }

    if (!BrickLink::core() || !BrickLink::core()->priceGuideCache())
        return;

    auto *pgCache = BrickLink::core()->priceGuideCache();
    BrickLink::PriceGuideRef pg = pgCache->priceGuide(lot->item(), lot->color());
    if (!pg)
        return;

    if (pg->updateStatus() == BrickLink::UpdateStatus::Ok && pg->isValid()) {
        applyAutoPriceFromGuide(lot, pg.get(), allowOverwriteAuto);
        return;
    }

    if (pg->updateStatus() == BrickLink::UpdateStatus::UpdateFailed && pg->isValid()) {
        applyAutoPriceFromGuide(lot, pg.get(), allowOverwriteAuto);
        return;
    }

    if (pg->updateStatus() == BrickLink::UpdateStatus::UpdateFailed
        || (pg->updateStatus() == BrickLink::UpdateStatus::Ok && !pg->isValid())) {
        pgCache->updatePriceGuide(pg);
    }

    if (pg->updateStatus() == BrickLink::UpdateStatus::Loading
        || pg->updateStatus() == BrickLink::UpdateStatus::Updating
        || pg->updateStatus() == BrickLink::UpdateStatus::Ok
        || pg->updateStatus() == BrickLink::UpdateStatus::UpdateFailed) {
        if (!m_pgCacheConn) {
            m_pgCacheConn = connect(pgCache, &BrickLink::PriceGuideCache::priceGuideUpdated,
                                    this, [this](const BrickLink::PriceGuideRef &updatedPg) {
                if (!updatedPg || m_pendingAutoPrice.isEmpty())
                    return;
                const auto st = updatedPg->updateStatus();
                // Disk load reports Ok, then may immediately start a download (Updating).
                // Keep the pending lots until that download finishes.
                if (st == BrickLink::UpdateStatus::Loading || st == BrickLink::UpdateStatus::Updating)
                    return;
                QVector<PendingAutoPrice> matched;
                m_pendingAutoPrice.removeIf([&](const PendingAutoPrice &entry) {
                    if (entry.pg == updatedPg) {
                        matched.append(entry);
                        return true;
                    }
                    return false;
                });
                if (updatedPg->isValid() && (st == BrickLink::UpdateStatus::Ok
                                             || st == BrickLink::UpdateStatus::UpdateFailed)) {
                    for (const auto &entry : matched) {
                        if (entry.lot && m_model && m_model->index(entry.lot).isValid()
                            && entry.lot->item() == updatedPg->item()
                            && entry.lot->color() == updatedPg->color()) {
                            applyAutoPriceFromGuide(entry.lot, updatedPg.get(), entry.allowOverwriteAuto);
                        }
                    }
                }
            });
        }
        m_pendingAutoPrice.removeIf([lot](const PendingAutoPrice &p) { return p.lot == lot; });
        m_pendingAutoPrice.append(PendingAutoPrice { pg, lot, allowOverwriteAuto });
    }
}

// ── Sorting Cockpit v2.4: Non-Destructive Minifig '+' Expand-and-Review ─────────

void View::closeMinifigBreakdown()
{
    const bool hadOpen = (m_expandedMinifigLot != nullptr) || (m_minifigBreakdownPanel != nullptr);
    m_expandedMinifigLot = nullptr;
    if (m_minifigBreakdownPanel) {
        m_minifigBreakdownPanel->hide();
        m_minifigBreakdownPanel->deleteLater();
        m_minifigBreakdownPanel = nullptr;
    }
    if (m_table) {
        m_table->setProperty("cockpitExpandedMinifigLot", QVariant::fromValue<quintptr>(0));
        m_table->viewport()->update();
    }
    if (hadOpen)
        emit minifigBreakdownChanged(nullptr);
}

void View::repositionMinifigBreakdownPanel()
{
    if (!m_minifigBreakdownPanel || !m_expandedMinifigLot || !m_table || !m_model)
        return;
    const QModelIndex idx = m_model->index(m_expandedMinifigLot, DocumentModel::Description);
    if (!idx.isValid()) {
        closeMinifigBreakdown();
        return;
    }
    const QRect cellVp = m_table->visualRect(idx);
    const QPoint topLeftInView = m_table->viewport()->mapTo(this, cellVp.bottomLeft());
    const int panelW = std::clamp(width() - 36, 360, 560);
    const int partCount = std::max(1, m_minifigBreakdownPanel->property("partCount").toInt());
    const int idealH = 44 + partCount * 62 + 16;
    const int maxH = std::min(380, std::max(180, height() - 40));
    const int panelH = std::clamp(idealH, 110, maxH);
    int x = std::clamp(topLeftInView.x(), 12, std::max(12, width() - panelW - 12));
    int y = topLeftInView.y() + 2;
    if (y + panelH > height() - 12) {
        const QPoint aboveInView = m_table->viewport()->mapTo(this, cellVp.topLeft());
        y = std::max(12, aboveInView.y() - panelH - 2);
    }
    m_minifigBreakdownPanel->setGeometry(x, y, panelW, panelH);
    m_minifigBreakdownPanel->raise();
}

void View::toggleMinifigBreakdown(BrickLink::Lot *lot)
{
    if (!lot || !lot->item() || lot->item()->itemTypeId() != 'M' || !lot->item()->hasInventory()) {
        closeMinifigBreakdown();
        return;
    }
    if (m_expandedMinifigLot == lot && m_minifigBreakdownPanel) {
        closeMinifigBreakdown();
        return;
    }

    closeMinifigBreakdown();
    m_expandedMinifigLot = lot;
    if (m_table) {
        m_table->setProperty("cockpitExpandedMinifigLot",
                             QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(lot)));
        m_table->viewport()->update();
    }

    const bool isDark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    auto *panel = new QFrame(this);
    panel->setObjectName(u"CockpitMinifigBreakdownPanel"_qs);
    panel->setFrameShape(QFrame::NoFrame);
    panel->setStyleSheet(isDark
        ? QStringLiteral(
            "QFrame#CockpitMinifigBreakdownPanel { background: #1c2128; border: 1px solid #388bfd; border-radius: 10px; }"
            "QLabel#CockpitMinifigHeaderTitle { color: #e6edf3; font-size: 12px; font-weight: 700; }"
            "QLabel#CockpitMinifigBadge { background: #1f334d; color: #79c0ff; border-radius: 6px; padding: 2px 7px; font-size: 10px; font-weight: 700; }"
            "QLabel#CockpitMinifigReadOnly { background: #262c36; color: #8b949e; border-radius: 6px; padding: 2px 7px; font-size: 10px; }"
            "QToolButton#CockpitMinifigCollapseBtn { background: #262c36; color: #e6edf3; border: 1px solid #3d444d; border-radius: 6px; padding: 2px 9px; font-weight: 700; }"
            "QToolButton#CockpitMinifigCollapseBtn:hover { background: #30363d; }"
            "QFrame#CockpitMinifigPartRow { background: #161b22; border: 1px solid #2d333b; border-radius: 7px; }"
            "QLabel#CockpitMinifigPartId { color: #79c0ff; font-size: 11px; font-weight: 700; }"
            "QLabel#CockpitMinifigPartName { color: #e6edf3; font-size: 11px; }"
            "QLabel#CockpitMinifigPartColor { color: #8b949e; font-size: 10px; }"
            "QLabel#CockpitMinifigPartQty { background: #262c36; color: #EEAC28; border-radius: 5px; padding: 2px 6px; font-size: 11px; font-weight: 700; }")
        : QStringLiteral(
            "QFrame#CockpitMinifigBreakdownPanel { background: #ffffff; border: 1px solid #2563eb; border-radius: 10px; }"
            "QLabel#CockpitMinifigHeaderTitle { color: #0f172a; font-size: 12px; font-weight: 700; }"
            "QLabel#CockpitMinifigBadge { background: #dbeafe; color: #1d4ed8; border-radius: 6px; padding: 2px 7px; font-size: 10px; font-weight: 700; }"
            "QLabel#CockpitMinifigReadOnly { background: #f1f5f9; color: #64748b; border-radius: 6px; padding: 2px 7px; font-size: 10px; }"
            "QToolButton#CockpitMinifigCollapseBtn { background: #f1f5f9; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 6px; padding: 2px 9px; font-weight: 700; }"
            "QToolButton#CockpitMinifigCollapseBtn:hover { background: #e2e8f0; }"
            "QFrame#CockpitMinifigPartRow { background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 7px; }"
            "QLabel#CockpitMinifigPartId { color: #1d4ed8; font-size: 11px; font-weight: 700; }"
            "QLabel#CockpitMinifigPartName { color: #0f172a; font-size: 11px; }"
            "QLabel#CockpitMinifigPartColor { color: #475569; font-size: 10px; }"
            "QLabel#CockpitMinifigPartQty { background: #fef3c7; color: #92400e; border-radius: 5px; padding: 2px 6px; font-size: 11px; font-weight: 700; }"));

    auto *root = new QVBoxLayout(panel);
    root->setContentsMargins(10, 8, 10, 10);
    root->setSpacing(6);

    const auto consists = lot->item()->consistsOf();
    int visibleCount = 0;
    for (const auto &c : consists) {
        if (!c.isAlternate() && c.item())
            ++visibleCount;
    }

    auto *hdr = new QHBoxLayout();
    hdr->setContentsMargins(0, 0, 0, 0);
    hdr->setSpacing(8);
    auto *titleLbl = new QLabel(QString::fromLatin1(lot->item()->id()) + u" — "_qs + lot->item()->name(), panel);
    titleLbl->setObjectName(u"CockpitMinifigHeaderTitle"_qs);
    titleLbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *countBadge = new QLabel(visibleCount == 1 ? tr("1 part") : tr("%1 parts").arg(visibleCount), panel);
    countBadge->setObjectName(u"CockpitMinifigBadge"_qs);
    auto *priceBadge = new QLabel(panel);
    priceBadge->setObjectName(u"CockpitMinifigPriceCompare"_qs);
    auto *partOutBtn = new QToolButton(panel);
    partOutBtn->setObjectName(u"CockpitMinifigPartOutBtn"_qs);
    partOutBtn->setText(tr("Part Out"));
    partOutBtn->setToolTip(tr("Add every checked component to the active drawer"));
    partOutBtn->setCursor(Qt::PointingHandCursor);
    partOutBtn->setPopupMode(QToolButton::MenuButtonPopup);
    auto *partOutMenu = new QMenu(partOutBtn);
    auto *keepFigAct = partOutMenu->addAction(tr("Part Out (Keep Fig)"));
    keepFigAct->setObjectName(u"CockpitMinifigPartOutKeep"_qs);
    auto *removeFigAct = partOutMenu->addAction(tr("Part Out && Remove Fig"));
    removeFigAct->setObjectName(u"CockpitMinifigPartOutRemove"_qs);
    keepFigAct->setCheckable(true);
    removeFigAct->setCheckable(true);
    const bool preferRemove = Config::inst()->value(u"MainWindow/SortingCockpit/MinifigPartOutRemoveFig"_qs, false).toBool();
    keepFigAct->setChecked(!preferRemove);
    removeFigAct->setChecked(preferRemove);
    partOutMenu->setMinimumWidth(220);
    partOutBtn->setMenu(partOutMenu);
    auto *collapseBtn = new QToolButton(panel);
    collapseBtn->setObjectName(u"CockpitMinifigCollapseBtn"_qs);
    collapseBtn->setText(u"−"_qs);
    collapseBtn->setToolTip(tr("Collapse minifig breakdown"));
    collapseBtn->setCursor(Qt::PointingHandCursor);
    connect(collapseBtn, &QToolButton::clicked, this, [this]() { closeMinifigBreakdown(); });

    hdr->addWidget(titleLbl, 1);
    hdr->addWidget(countBadge, 0);
    hdr->addWidget(priceBadge, 0);
    hdr->addWidget(partOutBtn, 0);
    hdr->addWidget(collapseBtn, 0);
    root->addLayout(hdr);

    auto *scroll = new QScrollArea(panel);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(u"QScrollArea { background: transparent; }"_qs);
    auto *listHost = new QWidget(scroll);
    listHost->setStyleSheet(u"background: transparent;"_qs);
    auto *listLay = new QVBoxLayout(listHost);
    listLay->setContentsMargins(0, 0, 2, 0);
    listLay->setSpacing(5);

    for (const auto &comp : consists) {
        if (comp.isAlternate() || !comp.item())
            continue;
        const BrickLink::Item *cItem = comp.item();
        const BrickLink::Color *cColor = comp.color() ? comp.color() : BrickLink::core()->color(0);

        auto *rowFrame = new QFrame(listHost);
        rowFrame->setObjectName(u"CockpitMinifigPartRow"_qs);
        auto *rLay = new QHBoxLayout(rowFrame);
        rLay->setContentsMargins(6, 5, 8, 5);
        rLay->setSpacing(8);

        auto *thumb = new QToolButton(rowFrame);
        thumb->setObjectName(u"CockpitMinifigPartThumb"_qs);
        thumb->setFixedSize(36, 36);
        thumb->setIconSize(QSize(34, 34));
        thumb->setAutoRaise(true);
        auto updateThumb = [thumb, cItem, cColor]() {
            if (!BrickLink::core() || !BrickLink::core()->pictureCache())
                return;
            if (auto pic = BrickLink::core()->pictureCache()->picture(cItem, cColor, true);
                pic && pic->isValid() && !pic->image().isNull()) {
                thumb->setIcon(QIcon(QPixmap::fromImage(
                    pic->image().scaled(34, 34, Qt::KeepAspectRatio, Qt::SmoothTransformation))));
            }
        };
        updateThumb();
        if (BrickLink::core() && BrickLink::core()->pictureCache()) {
            connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                    thumb, [updateThumb]() { updateThumb(); });
        }

        auto *infoCol = new QVBoxLayout();
        infoCol->setContentsMargins(0, 0, 0, 0);
        infoCol->setSpacing(2);

        auto *topLine = new QHBoxLayout();
        topLine->setContentsMargins(0, 0, 0, 0);
        topLine->setSpacing(6);
        auto *idLbl = new QLabel(QString::fromLatin1(cItem->id()), rowFrame);
        idLbl->setObjectName(u"CockpitMinifigPartId"_qs);
        auto *nameLbl = new QLabel(cItem->name(), rowFrame);
        nameLbl->setObjectName(u"CockpitMinifigPartName"_qs);
        nameLbl->setWordWrap(true);
        nameLbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        topLine->addWidget(idLbl, 0);
        topLine->addWidget(nameLbl, 1);

        auto *colLine = new QHBoxLayout();
        colLine->setContentsMargins(0, 0, 0, 0);
        colLine->setSpacing(5);
        auto *swatch = new QLabel(rowFrame);
        swatch->setFixedSize(11, 11);
        const QColor qc = cColor ? cColor->color() : QColor(u"#94a3b8"_qs);
        swatch->setStyleSheet(QStringLiteral("background: %1; border: 1px solid #484f58; border-radius: 2px;").arg(qc.name()));
        auto *colLbl = new QLabel(cColor ? cColor->name() : tr("Not Applicable"), rowFrame);
        colLbl->setObjectName(u"CockpitMinifigPartColor"_qs);
        if (comp.isExtra())
            colLbl->setText(colLbl->text() + u" · Extra"_qs);
        colLine->addWidget(swatch, 0);
        colLine->addWidget(colLbl, 1);

        infoCol->addLayout(topLine);
        infoCol->addLayout(colLine);

        auto *qtyLbl = new QLabel(QStringLiteral("%1×").arg(comp.quantity()), rowFrame);
        qtyLbl->setObjectName(u"CockpitMinifigPartQty"_qs);

        auto *check = new QCheckBox(rowFrame);
        check->setObjectName(u"CockpitMinifigPartCheck"_qs);
        check->setChecked(true);
        check->setToolTip(tr("Include this component when parting out"));

        auto *priceLbl = new QLabel(tr("—"), rowFrame);
        priceLbl->setObjectName(u"CockpitMinifigPartPrice"_qs);
        priceLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto *addBtn = new QToolButton(rowFrame);
        addBtn->setObjectName(u"CockpitMinifigPartAdd"_qs);
        addBtn->setText(tr("+ Add"));
        addBtn->setCursor(Qt::PointingHandCursor);
        addBtn->setToolTip(tr("Add this component in its color to the active drawer"));

        thumb->setCursor(Qt::PointingHandCursor);
        thumb->setToolTip(tr("Open catalog"));

        rLay->addWidget(check, 0);
        rLay->addWidget(thumb, 0);
        rLay->addLayout(infoCol, 1);
        rLay->addWidget(priceLbl, 0);
        rLay->addWidget(qtyLbl, 0);
        rLay->addWidget(addBtn, 0);
        listLay->addWidget(rowFrame);

        const int compQty = std::max(1, comp.quantity()) * std::max(1, lot->quantity());
        rowFrame->setProperty("compItem", QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(cItem)));
        rowFrame->setProperty("compColor", QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(cColor)));
        rowFrame->setProperty("compQty", compQty);
        connect(thumb, &QToolButton::clicked, this, [cItem, cColor]() {
            QDesktopServices::openUrl(BrickLink::Core::urlForCatalogInfo(cItem, cColor));
        });

        connect(addBtn, &QToolButton::clicked, this, [this, lot, cItem, cColor, compQty]() {
            if (m_model && m_model->index(lot).isValid())
                addMinifigComponent(lot, cItem, cColor, compQty);
        });
    }
    listLay->addStretch(1);
    scroll->setWidget(listHost);
    root->addWidget(scroll, 1);

    auto refreshPrices = [this, panel, priceBadge, lot]() {
        if (!panel || !lot || !m_model || !m_model->index(lot).isValid())
            return;
        const QString code = m_model->currencyCode();
        double partsTotal = 0.0;
        const auto rows = panel->findChildren<QFrame *>(u"CockpitMinifigPartRow"_qs);
        for (auto *row : rows) {
            const auto *item = reinterpret_cast<const BrickLink::Item *>(row->property("compItem").value<quintptr>());
            const auto *color = reinterpret_cast<const BrickLink::Color *>(row->property("compColor").value<quintptr>());
            const int qty = row->property("compQty").toInt();
            auto *priceLbl = row->findChild<QLabel *>(u"CockpitMinifigPartPrice"_qs);
            auto *check = row->findChild<QCheckBox *>(u"CockpitMinifigPartCheck"_qs);
            const double unit = priceGuideValueFor(item, color, lot->condition());
            if (priceLbl) {
                priceLbl->setText(unit > 0.0
                    ? Currency::toDisplayString(unit * std::max(1, qty), code, 2)
                    : tr("—"));
            }
            if (unit > 0.0 && (!check || check->isChecked()))
                partsTotal += unit * std::max(1, qty);
        }
        double figPrice = lot->price();
        if (qFuzzyIsNull(figPrice))
            figPrice = priceGuideValueFor(lot->item(), lot->color(), lot->condition());
        const QString partsText = partsTotal > 0.0 ? Currency::toDisplayString(partsTotal, code, 2) : tr("—");
        const QString figText = figPrice > 0.0 ? Currency::toDisplayString(figPrice, code, 2) : tr("—");
        priceBadge->setText(tr("Parts: %1 vs Fig: %2").arg(partsText, figText));
    };
    refreshPrices();
    for (auto *check : panel->findChildren<QCheckBox *>(u"CockpitMinifigPartCheck"_qs))
        connect(check, &QCheckBox::toggled, panel, [refreshPrices](bool) { refreshPrices(); });
    if (BrickLink::core() && BrickLink::core()->priceGuideCache()) {
        connect(BrickLink::core()->priceGuideCache(), &BrickLink::PriceGuideCache::priceGuideUpdated,
                panel, [refreshPrices](BrickLink::PriceGuideRef) { refreshPrices(); });
    }

    auto partOutChecked = [this, panel, lot](bool removeFig) {
        if (!lot || !m_model || !m_model->index(lot).isValid())
            return;
        m_model->beginMacro(removeFig ? tr("Part Out && Remove Fig") : tr("Part Out"));
        QVector<PartOutLot> addedLots;
        int added = 0;
        const auto rows = panel->findChildren<QFrame *>(u"CockpitMinifigPartRow"_qs);
        for (auto *row : rows) {
            auto *check = row->findChild<QCheckBox *>(u"CockpitMinifigPartCheck"_qs);
            if (check && !check->isChecked())
                continue;
            const auto *item = reinterpret_cast<const BrickLink::Item *>(row->property("compItem").value<quintptr>());
            const auto *color = reinterpret_cast<const BrickLink::Color *>(row->property("compColor").value<quintptr>());
            const int qty = row->property("compQty").toInt();
            if (auto *addedLot = addMinifigComponent(lot, item, color, qty)) {
                addedLots.append({ addedLot, qty });
                ++added;
            }
        }
        if (removeFig && added > 0 && m_model->index(lot).isValid()) {
            m_partOutAddedLots[lot].append(addedLots);
            softDeleteLot(lot);
        }
        m_model->endMacro();
    };
    connect(partOutBtn, &QToolButton::clicked, this, [partOutChecked]() {
        const bool removeFig = Config::inst()->value(u"MainWindow/SortingCockpit/MinifigPartOutRemoveFig"_qs, false).toBool();
        partOutChecked(removeFig);
    });
    connect(keepFigAct, &QAction::triggered, this, [partOutChecked, keepFigAct, removeFigAct]() {
        Config::inst()->setValue(u"MainWindow/SortingCockpit/MinifigPartOutRemoveFig"_qs, false);
        keepFigAct->setChecked(true);
        removeFigAct->setChecked(false);
        partOutChecked(false);
    });
    connect(removeFigAct, &QAction::triggered, this, [partOutChecked, keepFigAct, removeFigAct]() {
        Config::inst()->setValue(u"MainWindow/SortingCockpit/MinifigPartOutRemoveFig"_qs, true);
        keepFigAct->setChecked(false);
        removeFigAct->setChecked(true);
        partOutChecked(true);
    });

    panel->setProperty("partCount", visibleCount);
    m_minifigBreakdownPanel = panel;
    repositionMinifigBreakdownPanel();
    panel->show();
    emit minifigBreakdownChanged(lot);
}


BrickLink::Lot *View::addMinifigComponent(BrickLink::Lot *fig, const BrickLink::Item *item,
                                         const BrickLink::Color *color, int quantity)
{
    if (!m_model || !item || quantity <= 0)
        return nullptr;
    auto *lot = new BrickLink::Lot(item, color ? color : BrickLink::core()->color(0));
    lot->setQuantity(quantity);
    if (fig)
        lot->setCondition(fig->condition());
    const QString drawer = activeDrawer();
    if (!drawer.isEmpty())
        lot->setRemarks(drawer);
    BrickLink::Lot *after = fig;
    if (fig) {
        if (auto *prev = m_minifigInsertAfter.value(fig, nullptr))
            if (m_model->index(prev).isValid())
                after = prev;
    }
    if (after && m_model->index(after).isValid())
        m_model->insertLotsAfter(after, BrickLink::LotList { lot });
    else
        m_model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
    if (fig && m_model->index(lot).isValid())
        m_minifigInsertAfter.insert(fig, lot);
    if (!m_model->index(lot).isValid())
        return nullptr;
    return lot;
}

int View::partOutMinifig(BrickLink::Lot *fig, bool removeFig)
{
    if (!fig || !fig->item() || !m_model || !m_model->index(fig).isValid())
        return 0;
    int added = 0;
    const int figQty = std::max(1, fig->quantity());
    const auto consists = fig->item()->consistsOf();
    for (const auto &comp : consists) {
        if (comp.isAlternate() || !comp.item())
            continue;
        if (addMinifigComponent(fig, comp.item(), comp.color(), std::max(1, comp.quantity()) * figQty))
            ++added;
    }
    if (removeFig && added > 0)
        softDeleteLot(fig);
    return added;
}

double View::priceGuideValueFor(const BrickLink::Item *item, const BrickLink::Color *color,
                                BrickLink::Condition condition)
{
    if (!item || !BrickLink::core() || !BrickLink::core()->priceGuideCache())
        return 0.0;
    if (m_autoPriceResolverForTesting)
        return m_autoPriceResolverForTesting(item, color, condition);
    BrickLink::PriceGuideRef pg = BrickLink::core()->priceGuideCache()->priceGuide(item, color);
    if (!pg || !pg->isValid())
        return 0.0;
    const auto effCond = (m_autoPriceConditionMode == AutoPriceConditionMode::ForceUsed)
        ? BrickLink::Condition::Used
        : ((m_autoPriceConditionMode == AutoPriceConditionMode::ForceNew)
               ? BrickLink::Condition::New
               : condition);
    const auto fallbackTime = (m_autoPriceTime == BrickLink::Time::PastSix)
        ? BrickLink::Time::Current : BrickLink::Time::PastSix;
    double base = pg->price(m_autoPriceTime, effCond, m_autoPriceType);
    if (qFuzzyIsNull(base))
        base = pg->price(fallbackTime, effCond, m_autoPriceType);
    if (qFuzzyIsNull(base) && m_autoPriceType != BrickLink::Price::Average)
        base = pg->price(m_autoPriceTime, effCond, BrickLink::Price::Average);
    if (base <= 0.0)
        return 0.0;
    const double rate = (Currency::inst() && m_model) ? Currency::inst()->rate(m_model->currencyCode()) : 1.0;
    return base * ((rate > 0.0) ? rate : 1.0);
}


bool View::restorePartOutFig(BrickLink::Lot *fig)
{
    if (!m_model || !fig || !m_model->index(fig).isValid())
        return false;
    const auto added = m_partOutAddedLots.take(fig);
    m_model->beginMacro(tr("Undo part out"));
    if (fig->status() == BrickLink::Status::Exclude) {
        BrickLink::Lot updated(*fig);
        updated.setStatus(BrickLink::Status::Include);
        m_model->changeLot(fig, updated);
    }
    BrickLink::LotList remove;
    for (const auto &[part, addedQuantity] : added) {
        if (!part || !m_model->index(part).isValid())
            continue;
        if (part->quantity() > addedQuantity) {
            BrickLink::Lot updated(*part);
            updated.setQuantity(part->quantity() - addedQuantity);
            m_model->changeLot(part, updated);
        } else {
            remove.append(part);
        }
    }
    if (!remove.isEmpty())
        m_model->removeLots(remove);
    m_model->endMacro(tr("Undo part out"));
    if (m_cockpitMode)
        playFeedbackTone(FeedbackTone::RowUndone);
    if (m_table)
        m_table->viewport()->update();
    return true;
}

// ── Sorting Cockpit v2.5: Smart Colors helpers ─────────────────────────────────

namespace {

struct ShorthandAlias { const char *alias; uint colorId; };

const ShorthandAlias kShorthandAliases[] = {
    { "lbg", 86 }, { "dbg", 85 }, { "lg", 9 }, { "dg", 10 }, { "rb", 88 }, { "br", 8 },
    { "w", 1 }, { "b", 11 }, { "blk", 11 }, { "r", 5 }, { "dr", 59 }, { "bl", 7 },
    { "db", 63 }, { "mb", 42 }, { "da", 153 }, { "y", 3 }, { "blo", 110 }, { "o", 4 },
    { "do", 68 }, { "g", 6 }, { "dg2", 80 }, { "dgr", 80 }, { "lime", 34 }, { "tan", 2 },
    { "na", 0 }, { "n/a", 0 },
    { "dt", 69 }, { "tc", 12 }, { "tr", 17 }, { "tb", 14 }, { "ty", 19 }, { "tg", 20 },
};

void rgbToLab(const QColor &c, double &L, double &a, double &bb)
{
    auto lin = [](double u) {
        u /= 255.0;
        return (u <= 0.04045) ? (u / 12.92) : std::pow((u + 0.055) / 1.055, 2.4);
    };
    const double r = lin(c.red());
    const double g = lin(c.green());
    const double b = lin(c.blue());
    const double x = (r * 0.4124564 + g * 0.3575761 + b * 0.1804375) / 0.95047;
    const double y = (r * 0.2126729 + g * 0.7151522 + b * 0.0721750);
    const double z = (r * 0.0193339 + g * 0.1191920 + b * 0.9503041) / 1.08883;
    auto f = [](double t) { return (t > 0.008856) ? std::cbrt(t) : (7.787 * t + 16.0 / 116.0); };
    const double fx = f(x), fy = f(y), fz = f(z);
    L = 116.0 * fy - 16.0;
    a = 500.0 * (fx - fy);
    bb = 200.0 * (fy - fz);
}

int setCountOf(const BrickLink::Item *item, const BrickLink::Color *col)
{
    if (!item || !col)
        return 0;
    return static_cast<int>(item->appearsIn().value(col).size());
}

} // namespace

bool View::itemUsesNotApplicableColor(const BrickLink::Item *item)
{
    if (!item || !BrickLink::core())
        return false;
    const auto *na = BrickLink::core()->color(0);
    if (!item->itemType() || !item->itemType()->hasColors())
        return true;
    if (item->defaultColor() && item->defaultColor()->id() == 0)
        return true;
    if (na && item->knownColors().contains(na))
        return true;
    if (item->id().toLower().contains("stk"))
        return true;
    if (item->category() && item->category()->name().contains(u"Sticker"_qs, Qt::CaseInsensitive))
        return true;
    return false;
}

const BrickLink::Color *View::resolveColorShorthand(const QString &text)
{
    const QString key = text.trimmed().toLower();
    if (key.isEmpty() || !BrickLink::core())
        return nullptr;
    for (const auto &a : kShorthandAliases) {
        if (key == QLatin1String(a.alias))
            return BrickLink::core()->color(a.colorId);
    }
    return nullptr;
}

QString View::colorShortName(const BrickLink::Color *color)
{
    if (!color)
        return { };
    for (const auto &a : kShorthandAliases) {
        if (a.colorId == color->id() && QLatin1String(a.alias) != QLatin1String("blk"))
            return QString::fromLatin1(a.alias).toUpper();
    }
    return color->name();
}

QColor View::samplePhotoPatchColor(const QImage &photo)
{
    if (photo.isNull())
        return { };
    const QImage img = photo.convertToFormat(QImage::Format_RGB32);
    const int side = std::min(img.width(), img.height());
    if (side <= 0)
        return { };
    const int crop = std::clamp(std::min(96, side), 1, side);
    const int x0 = (img.width() - crop) / 2;
    const int y0 = (img.height() - crop) / 2;
    qint64 r = 0, g = 0, b = 0, n = 0;
    for (int y = y0; y < y0 + crop; ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = x0; x < x0 + crop; ++x) {
            r += qRed(line[x]);
            g += qGreen(line[x]);
            b += qBlue(line[x]);
            ++n;
        }
    }
    if (n == 0)
        return { };
    return QColor(int(r / n), int(g / n), int(b / n));
}

double View::labDeltaE(const QColor &a, const QColor &b)
{
    if (!a.isValid() || !b.isValid())
        return 1.0e9;
    double l1, a1, b1, l2, a2, b2;
    rgbToLab(a, l1, a1, b1);
    rgbToLab(b, l2, a2, b2);
    return std::sqrt((l1 - l2) * (l1 - l2) + (a1 - a2) * (a1 - a2) + (b1 - b2) * (b1 - b2));
}

QVector<const BrickLink::Color *> View::photoMatchTopColors(const BrickLink::Item *item,
                                                           const QImage &photo, int count)
{
    QVector<const BrickLink::Color *> result;
    if (!item || count <= 0)
        return result;

    struct Cand { const BrickLink::Color *col; int sets; double dist; };
    QVector<Cand> known;
    const auto appears = item->appearsIn();
    for (auto it = appears.cbegin(); it != appears.cend(); ++it) {
        if (it.key() && it.key()->id() != 0) {
            const int cnt = static_cast<int>(it.value().size());
            if (cnt > 0)
                known.append(Cand { it.key(), cnt, 0.0 });
        }
    }
    for (const auto *obs : observedColorsForItem(item)) {
        bool present = false;
        for (const auto &c : known) {
            if (c.col == obs) { present = true; break; }
        }
        if (!present)
            known.append(Cand { obs, 0, 0.0 });
    }
    if (known.isEmpty())
        return result;

    const QColor sample = samplePhotoPatchColor(photo);
    if (sample.isValid()) {
        for (auto &c : known)
            c.dist = labDeltaE(sample, c.col->color());
        std::sort(known.begin(), known.end(), [](const Cand &x, const Cand &y) {
            // When perceptual distances are very close, prefer the color seen in more sets.
            if (std::abs(x.dist - y.dist) < 2.5 && x.sets != y.sets)
                return x.sets > y.sets;
            if (std::abs(x.dist - y.dist) >= 0.001)
                return x.dist < y.dist;
            return x.sets > y.sets;
        });
    } else {
        std::sort(known.begin(), known.end(), [](const Cand &x, const Cand &y) {
            if (x.sets != y.sets)
                return x.sets > y.sets;
            return x.col->name() < y.col->name();
        });
    }
    for (int i = 0; i < known.size() && result.size() < count; ++i)
        result.append(known.at(i).col);
    return result;
}

QVector<View::LookAlikePair> View::lookAlikePairsForItem(const BrickLink::Item *item)
{
    QVector<LookAlikePair> out;
    if (!item || !BrickLink::core())
        return out;
    static constexpr uint kPairs[][2] = {
        { 9, 86 },   // Light Gray <-> Light Bluish Gray
        { 10, 85 },  // Dark Gray <-> Dark Bluish Gray
        { 8, 88 },   // Brown <-> Reddish Brown
        { 3, 110 },  // Yellow <-> Bright Light Orange
        { 5, 59 },   // Red <-> Dark Red
        { 7, 42 },   // Blue <-> Medium Blue
        { 7, 153 },  // Blue <-> Dark Azure
    };
    for (const auto &p : kPairs) {
        const auto *a = BrickLink::core()->color(p[0]);
        const auto *b = BrickLink::core()->color(p[1]);
        if (!a || !b)
            continue;
        const int sa = setCountOf(item, a);
        const int sb = setCountOf(item, b);
        if (sa > 0 && sb > 0)
            out.append(LookAlikePair { a, b, sa, sb });
    }
    return out;
}

QVector<QVector<uint>> View::defaultLookAlikeColorSets()
{
    return {
        { 9, 86 },     // Light Gray / Light Bluish Gray
        { 10, 85 },    // Dark Gray / Dark Bluish Gray
        { 8, 88 },     // Brown / Reddish Brown
        { 3, 110 },    // Yellow / Bright Light Orange
        { 5, 59 },     // Red / Dark Red
        { 7, 42, 153 }, // Blue / Medium Blue / Dark Azure
    };
}

QVector<QVector<uint>> View::lookAlikeColorSets()
{
    const QString key = u"MainWindow/SortingCockpit/LookAlikeColorSets"_qs;
    if (!Config::inst()->contains(key))
        return defaultLookAlikeColorSets();
    QVector<QVector<uint>> out;
    const QStringList rows = Config::inst()->value(key, QStringList()).toStringList();
    for (const QString &row : rows) {
        QVector<uint> ids;
        for (const QString &part : row.split(u',', Qt::SkipEmptyParts)) {
            bool ok = false;
            const uint id = part.trimmed().toUInt(&ok);
            if (ok && BrickLink::core()->color(id) && !ids.contains(id))
                ids.append(id);
        }
        if (ids.size() >= 2)
            out.append(ids);
    }
    return out;
}

void View::setLookAlikeColorSets(const QVector<QVector<uint>> &sets)
{
    QStringList rows;
    for (const auto &set : sets) {
        QStringList ids;
        for (uint id : set)
            ids << QString::number(id);
        if (ids.size() >= 2)
            rows << ids.join(u',');
    }
    Config::inst()->setValue(u"MainWindow/SortingCockpit/LookAlikeColorSets"_qs, rows);
}

void View::resetLookAlikeColorSets()
{
    Config::inst()->remove(u"MainWindow/SortingCockpit/LookAlikeColorSets"_qs);
}

void View::refreshAllColorPickers()
{
    auto &pickers = liveColorPickers();
    pickers.removeIf([](const QPointer<CockpitColorPickerWidget> &p) { return p.isNull(); });
    for (const auto &p : std::as_const(pickers)) {
        if (p)
            p->refreshSmartSections();
    }
}

namespace {

QIcon lookAlikeSwatch(const BrickLink::Color *c)
{
    return c ? QIcon(QPixmap::fromImage(c->sampleImage(16, 16))) : QIcon();
}

// Lets the user pick one color (searchable combo with swatches). Returns 0 when cancelled.
bool pickLookAlikeColor(QWidget *parent, uint &outId)
{
    QDialog dlg(parent);
    dlg.setObjectName(u"CockpitLookAlikeColorPickDialog"_qs);
    dlg.setWindowTitle(QObject::tr("Pick Color"));
    auto *lay = new QVBoxLayout(&dlg);
    auto *combo = new QComboBox(&dlg);
    combo->setEditable(true);
    combo->setInsertPolicy(QComboBox::NoInsert);
    combo->setIconSize(QSize(16, 16));
    QVector<const BrickLink::Color *> colors;
    for (const auto &c : BrickLink::core()->colors())
        colors.append(&c);
    std::sort(colors.begin(), colors.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });
    for (const auto *c : std::as_const(colors))
        combo->addItem(lookAlikeSwatch(c), c->name(), c->id());
    combo->completer()->setFilterMode(Qt::MatchContains);
    combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    lay->addWidget(combo);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    lay->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted)
        return false;
    const int idx = combo->findText(combo->currentText(), Qt::MatchFixedString);
    if (idx < 0)
        return false;
    outId = combo->itemData(idx).toUInt();
    return true;
}

// Add/Edit one set: list of colors with Add Color / Remove Color.
bool editLookAlikeSet(QWidget *parent, QVector<uint> &set)
{
    QDialog dlg(parent);
    dlg.setObjectName(u"CockpitLookAlikeSetDialog"_qs);
    dlg.setWindowTitle(QObject::tr("Look-Alike Set"));
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QObject::tr("Colors in this set (2 or more):"), &dlg));
    auto *list = new QListWidget(&dlg);
    list->setIconSize(QSize(16, 16));
    lay->addWidget(list);
    auto refill = [&]() {
        list->clear();
        for (uint id : std::as_const(set)) {
            const auto *c = BrickLink::core()->color(id);
            auto *it = new QListWidgetItem(lookAlikeSwatch(c), c ? c->name() : QString::number(id), list);
            it->setData(Qt::UserRole, id);
        }
    };
    refill();
    auto *row = new QHBoxLayout();
    auto *addBtn = new QPushButton(QObject::tr("Add Color…"), &dlg);
    auto *rmBtn = new QPushButton(QObject::tr("Remove Color"), &dlg);
    row->addWidget(addBtn);
    row->addWidget(rmBtn);
    row->addStretch(1);
    lay->addLayout(row);
    QObject::connect(addBtn, &QPushButton::clicked, &dlg, [&]() {
        uint id = 0;
        if (pickLookAlikeColor(&dlg, id) && !set.contains(id)) {
            set.append(id);
            refill();
        }
    });
    QObject::connect(rmBtn, &QPushButton::clicked, &dlg, [&]() {
        if (auto *cur = list->currentItem()) {
            set.removeAll(cur->data(Qt::UserRole).toUInt());
            refill();
        }
    });
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    lay->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, [&]() {
        if (set.size() < 2) {
            QMessageBox::information(&dlg, QObject::tr("Look-Alike Set"),
                                     QObject::tr("A Look-Alike Set needs at least 2 colors."));
            return;
        }
        dlg.accept();
    });
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlg.resize(320, 300);
    return dlg.exec() == QDialog::Accepted;
}

void showLookAlikeSetsDialog(QWidget *parent)
{
    QDialog dlg(parent);
    dlg.setObjectName(u"CockpitLookAlikeSetsDialog"_qs);
    dlg.setWindowTitle(QObject::tr("Edit Look-Alike Sets"));
    dlg.setStyleSheet(u"QDialog { background: #1c2128; color: #e6edf3; } "
                      "QLabel { color: #e6edf3; } "
                      "QListWidget { background: #161b22; color: #e6edf3; border: 1px solid #30363d; border-radius: 6px; } "
                      "QListWidget::item { padding: 4px 6px; } "
                      "QListWidget::item:selected { background: #0b5b75; color: #ffffff; } "
                      "QPushButton { background: #262c34; color: #c9d1d9; border: 1px solid #373e47; border-radius: 6px; padding: 4px 10px; } "
                      "QPushButton:hover { background: #2f3640; color: #ffffff; }"_qs);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QObject::tr("Look-Alike Era Compare shows the set that contains the current color."), &dlg));
    auto *list = new QListWidget(&dlg);
    list->setObjectName(u"CockpitLookAlikeSetsList"_qs);
    list->setIconSize(QSize(16, 16));
    lay->addWidget(list);
    QVector<QVector<uint>> sets = View::lookAlikeColorSets();
    auto refill = [&]() {
        list->clear();
        for (const auto &set : std::as_const(sets)) {
            QStringList names;
            for (uint id : set) {
                if (const auto *c = BrickLink::core()->color(id))
                    names << c->name();
            }
            auto *it = new QListWidgetItem(set.isEmpty() ? QIcon() : lookAlikeSwatch(BrickLink::core()->color(set.constFirst())),
                                           names.join(u"   /   "_qs), list);
            it->setToolTip(names.join(u", "_qs));
        }
    };
    refill();
    auto save = [&]() {
        View::setLookAlikeColorSets(sets);
        View::refreshAllColorPickers();
    };
    auto *row = new QHBoxLayout();
    auto *addBtn = new QPushButton(QObject::tr("Add Set…"), &dlg);
    auto *editBtn = new QPushButton(QObject::tr("Edit Set…"), &dlg);
    auto *rmBtn = new QPushButton(QObject::tr("Remove Set"), &dlg);
    auto *resetBtn = new QPushButton(QObject::tr("Reset Defaults"), &dlg);
    addBtn->setObjectName(u"CockpitLookAlikeAddSet"_qs);
    editBtn->setObjectName(u"CockpitLookAlikeEditSet"_qs);
    rmBtn->setObjectName(u"CockpitLookAlikeRemoveSet"_qs);
    resetBtn->setObjectName(u"CockpitLookAlikeResetDefaults"_qs);
    row->addWidget(addBtn);
    row->addWidget(editBtn);
    row->addWidget(rmBtn);
    row->addStretch(1);
    row->addWidget(resetBtn);
    lay->addLayout(row);
    QObject::connect(addBtn, &QPushButton::clicked, &dlg, [&]() {
        QVector<uint> set;
        if (editLookAlikeSet(&dlg, set)) {
            sets.append(set);
            refill();
            save();
        }
    });
    QObject::connect(editBtn, &QPushButton::clicked, &dlg, [&]() {
        const int r = list->currentRow();
        if (r < 0 || r >= sets.size())
            return;
        QVector<uint> set = sets.at(r);
        if (editLookAlikeSet(&dlg, set)) {
            sets[r] = set;
            refill();
            save();
        }
    });
    QObject::connect(rmBtn, &QPushButton::clicked, &dlg, [&]() {
        const int r = list->currentRow();
        if (r < 0 || r >= sets.size())
            return;
        sets.removeAt(r);
        refill();
        save();
    });
    QObject::connect(resetBtn, &QPushButton::clicked, &dlg, [&]() {
        View::resetLookAlikeColorSets();
        sets = View::lookAlikeColorSets();
        refill();
        View::refreshAllColorPickers();
    });
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    lay->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlg.resize(460, 360);
    dlg.exec();
}

} // namespace

QImage View::photoPatchForLot(const BrickLink::Lot *lot) const
{
    if (!lot)
        return { };
    return m_lotScanMeta.value(lot).capturedPhoto;
}

bool View::applyColorToLot(BrickLink::Lot *lot, const BrickLink::Color *color)
{
    if (!lot || !color || !m_model || !m_model->index(lot).isValid())
        return false;
    if (lot->color() == color) {
        noteRecentColor(color);
        return true;
    }
    BrickLink::Lot updated(*lot);
    updated.setColor(color);
    m_model->changeLot(lot, updated);
    noteRecentColor(color);
    return true;
}

void View::setLastPhoneScanLot(BrickLink::Lot *lot, int mergedQuantity)
{
    m_lastPhoneScan = { };
    if (lot && (mergedQuantity > 0) && (lot->quantity() > mergedQuantity)) {
        m_lastPhoneScan.mergedInto = lot;
        m_lastPhoneScan.mergedQuantity = mergedQuantity;
        m_lastPhoneScan.mergedTotal = lot->quantity();
    } else {
        m_lastPhoneScan.lot = lot;
    }
}

BrickLink::Lot *View::lastPhoneScanLot() const
{
    if (!m_model)
        return nullptr;
    const auto &scan = m_lastPhoneScan;
    if (scan.lot && m_model->index(scan.lot).isValid())
        return scan.lot;
    // A lower quantity means that the scanned pieces are not in there anymore
    if (scan.mergedInto && m_model->index(scan.mergedInto).isValid()
            && (scan.mergedInto->quantity() >= scan.mergedTotal)) {
        return scan.mergedInto;
    }
    return nullptr;
}

bool View::changeLastPhoneScanLot(const BrickLink::Item *item, const BrickLink::Color *color)
{
    BrickLink::Lot *lot = lastPhoneScanLot();
    if (!lot || !item || !color)
        return false;
    if ((lot->item() == item) && (lot->color() == color))
        return true;

    if (lot != m_lastPhoneScan.mergedInto) {
        BrickLink::Lot updated(*lot);
        updated.setItem(item);
        updated.setColor(color);
        m_model->changeLot(lot, updated);
        return true;
    }

    // The scan only contributed its quantity to the merged lot, so the price, the lot id, etc.
    // belong to the pieces that were already there.
    auto *scanned = new BrickLink::Lot(item, color);
    scanned->setQuantity(m_lastPhoneScan.mergedQuantity);
    scanned->setCondition(lot->condition());
    scanned->setSubCondition(lot->subCondition());
    scanned->setStatus(lot->status());
    scanned->setRemarks(lot->remarks());
    scanned->setDateAdded(QDateTime::currentDateTimeUtc());
    BrickLink::Lot remaining(*lot);
    remaining.setQuantity(lot->quantity() - m_lastPhoneScan.mergedQuantity);
    const LotScanMeta meta = m_lotScanMeta.value(lot);

    m_model->beginMacro();
    m_model->changeLot(lot, remaining);
    m_model->insertLotsAfter(lot, BrickLink::LotList { scanned });
    m_model->endMacro(tr("Changed the last scan"));

    m_lastPhoneScan.lot = scanned;
    m_lastAddedLot = scanned;
    setLotScanCandidates(scanned, meta.candidates, meta.capturedPhoto);
    return true;
}

void View::noteRecentColor(const BrickLink::Color *color)
{
    if (!color || color->id() == 0)
        return;
    QVector<uint> ids = recentColorIds();
    ids.removeAll(color->id());
    ids.prepend(color->id());
    while (ids.size() > 6)
        ids.removeLast();
    QStringList stored;
    for (uint id : std::as_const(ids))
        stored.append(QString::number(id));
    Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorsPanel/RecentColors"_qs, stored.join(u','));
    emit recentColorsChanged();
}

QVector<uint> View::recentColorIds()
{
    QVector<uint> ids;
    const QString stored = Config::inst()->value(u"MainWindow/SortingCockpit/ColorsPanel/RecentColors"_qs).toString();
    for (const QString &part : stored.split(u',', Qt::SkipEmptyParts)) {
        bool ok = false;
        const uint id = part.toUInt(&ok);
        if (ok && id != 0 && !ids.contains(id))
            ids.append(id);
    }
    return ids;
}

void View::setColorLock(bool locked, const BrickLink::Color *color)
{
    const BrickLink::Color *next = color ? color : m_lockedColor;
    if (!locked)
        next = m_lockedColor;
    if (locked && !next)
        return;
    if (m_colorLockEnabled == locked && m_lockedColor == next)
        return;
    m_colorLockEnabled = locked;
    if (locked)
        m_lockedColor = next;
    emit colorLockChanged(isColorLockEnabled(), m_lockedColor);
}

void View::applyColorLockBeforeAdd(BrickLink::Lot *lot) const
{
    if (!m_cockpitMode || !isColorLockEnabled() || !lot || !lot->item())
        return;
    if (itemUsesNotApplicableColor(lot->item()))
        return;
    lot->setColor(m_lockedColor);
}

void View::requestColorSearch()
{
    emit colorSearchRequested();
}

void CockpitColorPickerWidget::keyPressEvent(QKeyEvent *event)
{
    if (event && (event->modifiers() == Qt::NoModifier || event->modifiers() == Qt::KeypadModifier)) {
        const int key = event->key();
        if (key >= Qt::Key_1 && key <= Qt::Key_3) {
            QWidget *fw = focusWidget();
            const bool typing = fw && (qobject_cast<QLineEdit *>(fw) || fw->inherits("QTextEdit") || fw->inherits("QPlainTextEdit"));
            if (!typing && applyPhotoMatchIndex(key - Qt::Key_1)) {
                event->accept();
                return;
            }
        }
    }
    QWidget::keyPressEvent(event);
}

void CockpitColorPickerWidget::focusColorSearch()
{
    if (!d->shorthandEdit)
        return;
    d->shorthandEdit->setFocus(Qt::ShortcutFocusReason);
    d->shorthandEdit->selectAll();
}

bool CockpitColorPickerWidget::applyPhotoMatchIndex(int index)
{
    if (index < 0 || index >= d->photoMatches.size())
        return false;
    if (!Config::inst()->value(u"MainWindow/SortingCockpit/ColorsPanel/ShowPhotoMatch"_qs, true).toBool())
        return false;
    d->pickColor(d->photoMatches.at(index));
    return true;
}

void CockpitColorPickerWidget::refreshSmartSections()
{
    if (d->lot && !(d->view && d->view->model() && d->view->model()->index(d->lot).isValid()))
        d->lot = nullptr;
    const bool showPhoto = Config::inst()->value(u"MainWindow/SortingCockpit/ColorsPanel/ShowPhotoMatch"_qs, true).toBool();
    const bool showEra = Config::inst()->value(u"MainWindow/SortingCockpit/ColorsPanel/ShowEraCompare"_qs, true).toBool();
    const bool showRecent = Config::inst()->value(u"MainWindow/SortingCockpit/ColorsPanel/ShowRecentAndLock"_qs, true).toBool();
    const bool showQuick = Config::inst()->value(u"MainWindow/SortingCockpit/ColorsPanel/ShowQuickStrip"_qs, true).toBool();

    if (d->quickStripHost) {
        d->quickStripHost->setVisible(showQuick);
    }

    d->photoMatches.clear();
    const BrickLink::Item *item = (d->lot) ? d->lot->item() : nullptr;
    if (showPhoto && item && d->view) {
        d->photoMatches = View::photoMatchTopColors(item, d->view->photoPatchForLot(d->lot), 3);
    }
    if (d->photoHost)
        d->photoHost->setVisible(showPhoto && !d->photoMatches.isEmpty());
    if (d->photoThumb) {
        const QImage photo = (d->view && d->lot) ? d->view->photoPatchForLot(d->lot) : QImage();
        if (!photo.isNull()) {
            d->photoThumb->setPixmap(QPixmap::fromImage(photo.scaled(60, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            d->photoThumb->setText(QString());
        } else {
            d->photoThumb->setPixmap(QPixmap());
            d->photoThumb->setText(tr("Photo"));
        }
    }
    for (int i = 0; i < d->photoRows.size(); ++i) {
        auto *btn = d->photoRows.at(i);
        if (i < d->photoMatches.size()) {
            const auto *col = d->photoMatches.at(i);
            btn->setVisible(true);
            btn->setIcon(QIcon(QPixmap::fromImage(col->sampleImage(14, 14))));
            const int sets = d->setCountFor(col);
            btn->setText(tr("[%1]  %2    %3 sets").arg(i + 1).arg(col->name()).arg(sets));
            const bool current = d->lot && d->lot->color() == col;
            btn->setStyleSheet(current
                ? u"QToolButton { background: #2b2416; color: #EEAC28; border: 1.5px solid #EEAC28; border-radius: 6px; padding: 3px 6px; text-align: left; font-size: 11px; font-weight: 700; }"_qs
                : u"QToolButton { background: #161b22; color: #e6edf3; border: 1px solid #30363d; border-radius: 6px; padding: 3px 6px; text-align: left; font-size: 11px; }"_qs);
        } else {
            btn->setVisible(false);
        }
    }

    if (d->eraColumn) {
        while (QLayoutItem *li = d->eraColumn->takeAt(0)) {
            if (QLayout *child = li->layout()) {
                while (QLayoutItem *ci = child->takeAt(0)) {
                    delete ci->widget();
                    delete ci;
                }
            }
            delete li->widget();
            delete li;
        }
    }
    // Smart Look-Alike Sets: only the set(s) containing the lot's current color, or the #1
    // photo-matched color when this lot has a camera photo. Otherwise the section stays hidden.
    QVector<QVector<const BrickLink::Color *>> eraRows;
    if (showEra && item) {
        QVector<uint> focus;
        if (d->lot && d->lot->color())
            focus.append(d->lot->color()->id());
        if (d->lot && d->view) {
            const QImage photo = d->view->photoPatchForLot(d->lot);
            if (!photo.isNull()) {
                const auto top = View::photoMatchTopColors(item, photo, 1);
                if (!top.isEmpty() && top.constFirst() && !focus.contains(top.constFirst()->id()))
                    focus.append(top.constFirst()->id());
            }
        }
        const auto sets = View::lookAlikeColorSets();
        for (const auto &set : sets) {
            bool hit = false;
            for (uint f : std::as_const(focus)) {
                if (set.contains(f)) { hit = true; break; }
            }
            if (!hit)
                continue;
            QVector<const BrickLink::Color *> row;
            for (uint id : set) {
                const auto *c = BrickLink::core()->color(id);
                if (!c)
                    continue;
                // Known mode: only colors this part comes in. All mode: every color in the set.
                if (d->showAll || setCountOf(item, c) > 0 || (d->lot && d->lot->color() == c))
                    row.append(c);
            }
            if (row.size() >= 2)
                eraRows.append(row);
        }
    }
    if (d->eraHost)
        d->eraHost->setVisible(!eraRows.isEmpty());
    if (!eraRows.isEmpty() && d->eraColumn) {
        auto makeCard = [this](const BrickLink::Color *col, int sets) {
            auto *btn = new QToolButton(d->eraHost);
            btn->setObjectName(u"CockpitEraCard_"_qs + QString::number(col->id()));
            btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            btn->setIcon(QIcon(QPixmap::fromImage(col->sampleImage(16, 16))));
            btn->setIconSize(QSize(16, 16));
            btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            btn->setCursor(Qt::PointingHandCursor);
            const int y0 = col->yearReleased();
            const int y1 = col->yearLastProduced();
            QString years;
            if (y0 > 0 && y1 > 0 && y1 < 2050)
                years = tr("%1–%2").arg(y0).arg(y1);
            else if (y0 > 0)
                years = tr("%1–now").arg(y0);
            btn->setText(col->name() + (years.isEmpty() ? QString() : (u"\n"_qs + years))
                         + u"\n"_qs + tr("%1 sets").arg(sets));
            const bool current = d->lot && d->lot->color() == col;
            btn->setStyleSheet(current
                ? u"QToolButton { background: #12263a; color: #e6edf3; border: 1.5px solid #38bdf8; border-radius: 7px; padding: 5px 7px; text-align: left; font-size: 10px; font-weight: 700; }"_qs
                : u"QToolButton { background: #161b22; color: #c9d1d9; border: 1px solid #30363d; border-radius: 7px; padding: 5px 7px; text-align: left; font-size: 10px; }"_qs);
            connect(btn, &QToolButton::clicked, this, [this, col]() { d->pickColor(col); });
            return btn;
        };
        for (const auto &colors : std::as_const(eraRows)) {
            // Up to 3 colors in one compact row; 4+ wrap into rows of 2.
            const int perRow = colors.size() <= 3 ? colors.size() : 2;
            for (int i = 0; i < colors.size(); i += perRow) {
                auto *row = new QHBoxLayout();
                row->setContentsMargins(0, 0, 0, 0);
                row->setSpacing(6);
                for (int j = i; j < std::min<int>(i + perRow, colors.size()); ++j)
                    row->addWidget(makeCard(colors.at(j), setCountOf(item, colors.at(j))), 1);
                d->eraColumn->addLayout(row);
            }
        }
    }

    if (d->recentLayout) {
        while (QLayoutItem *li = d->recentLayout->takeAt(0)) {
            delete li->widget();
            delete li;
        }
    }
    if (d->recentHost)
        d->recentHost->setVisible(showRecent);
    if (showRecent && d->recentLayout && !d->isDatabaseResetting()) {
        const auto ids = View::recentColorIds();
        for (uint id : ids) {
            const auto *col = BrickLink::core()->color(id);
            if (!col)
                continue;
            auto *btn = new QToolButton(d->recentHost);
            btn->setObjectName(u"CockpitRecentColor_"_qs + QString::number(id));
            btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            btn->setIcon(QIcon(QPixmap::fromImage(col->sampleImage(12, 12))));
            btn->setIconSize(QSize(12, 12));
            btn->setText(View::colorShortName(col));
            btn->setCursor(Qt::PointingHandCursor);
            btn->setToolTip(col->name());
            connect(btn, &QToolButton::clicked, this, [this, col]() { d->pickColor(col); });
            d->recentLayout->addWidget(btn);
        }
        d->recentLayout->addStretch(1);
        d->lockBtn = new QToolButton(d->recentHost);
        d->lockBtn->setObjectName(u"CockpitColorLockBtn"_qs);
        d->lockBtn->setCheckable(true);
        d->lockBtn->setCursor(Qt::PointingHandCursor);
        const bool locked = d->view && d->view->isColorLockEnabled();
        d->lockBtn->setChecked(locked);
        if (locked && d->view->lockedColor())
            d->lockBtn->setText(tr("🔒 Lock: %1").arg(View::colorShortName(d->view->lockedColor())));
        else
            d->lockBtn->setText(tr("🔒 Lock"));
        d->lockBtn->setStyleSheet(locked
            ? u"QToolButton { background: #143627; color: #4ade80; border: 1px solid #22c55e; border-radius: 6px; padding: 3px 7px; font-weight: 700; }"_qs
            : QString());
        connect(d->lockBtn, &QToolButton::clicked, this, [this](bool on) {
            if (!d->view)
                return;
            const BrickLink::Color *col = (d->lot && d->lot->color()) ? d->lot->color() : d->view->lockedColor();
            d->view->setColorLock(on, col);
            refreshSmartSections();
        });
        d->recentLayout->addWidget(d->lockBtn);
    }

    if (d->smartHost) {
        const bool photoOn = showPhoto && !d->photoMatches.isEmpty();
        const bool eraOn = d->eraHost && !d->eraHost->isHidden();
        d->smartHost->setVisible(photoOn || eraOn || showRecent);
    }
}

namespace {
QString observedKey(const BrickLink::Item *item)
{
    if (!item)
        return { };
    return QString(QChar::fromLatin1(item->itemTypeId())) + u":"_qs + QString::fromLatin1(item->id());
}

QJsonObject observedMap()
{
    const QString raw = Config::inst()->value(u"MainWindow/SortingCockpit/CustomKnownColors"_qs).toString();
    if (raw.isEmpty())
        return { };
    const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
    return doc.isObject() ? doc.object() : QJsonObject();
}
} // namespace

int View::colorSetCount(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (!item || !color)
        return 0;
    return static_cast<int>(item->appearsIn().value(color).size());
}

void View::noteObservedColor(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (!item || !color || color->id() == 0)
        return;
    if (colorSetCount(item, color) > 0)
        return;
    QJsonObject map = observedMap();
    const QString key = observedKey(item);
    QJsonArray arr = map.value(key).toArray();
    for (const auto &v : std::as_const(arr)) {
        if (uint(v.toInt()) == color->id())
            return;
    }
    arr.append(int(color->id()));
    map.insert(key, arr);
    Config::inst()->setValue(u"MainWindow/SortingCockpit/CustomKnownColors"_qs,
                             QString::fromUtf8(QJsonDocument(map).toJson(QJsonDocument::Compact)));
}

QVector<const BrickLink::Color *> View::observedColorsForItem(const BrickLink::Item *item)
{
    QVector<const BrickLink::Color *> out;
    if (!item || !BrickLink::core())
        return out;
    const QJsonArray arr = observedMap().value(observedKey(item)).toArray();
    for (const auto &v : arr) {
        if (const auto *c = BrickLink::core()->color(uint(v.toInt()))) {
            if (c->id() != 0 && !out.contains(c))
                out.append(c);
        }
    }
    return out;
}

bool View::isObservedColor(const BrickLink::Item *item, const BrickLink::Color *color)
{
    return color && observedColorsForItem(item).contains(color);
}
