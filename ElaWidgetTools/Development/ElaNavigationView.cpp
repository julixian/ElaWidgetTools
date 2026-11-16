#include "ElaNavigationView.h"

#include <QApplication>
#include <QDebug>
#include <QHeaderView>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <algorithm>

#include "ElaMenu.h"
#include "ElaNavigationModel.h"
#include "ElaNavigationNode.h"
#include "ElaNavigationStyle.h"
#include "ElaScrollBar.h"
#include "ElaToolTip.h"
ElaNavigationView::ElaNavigationView(QWidget* parent)
    : QTreeView(parent)
{
    setObjectName("ElaNavigationView");
    setStyleSheet("#ElaNavigationView{background-color:transparent;}");
    setAnimated(true);
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setExpandsOnDoubleClick(false);
    setAutoScroll(false);
    setMouseTracking(true);
    setSelectionMode(QAbstractItemView::NoSelection);

    // 滚动条设置
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    ElaScrollBar* vScrollBar = new ElaScrollBar(this);
    connect(vScrollBar, &ElaScrollBar::rangeAnimationFinished, this, [=]() {
        doItemsLayout();
    });
    setVerticalScrollBar(vScrollBar);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ElaScrollBar* floatVScrollBar = new ElaScrollBar(vScrollBar, this);
    floatVScrollBar->setIsAnimation(true);
    floatVScrollBar->installEventFilter(this);

    _navigationStyle = new ElaNavigationStyle(this->style());
    _navigationStyle->setNavigationView(this);
    setStyle(_navigationStyle);

    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &ElaNavigationView::customContextMenuRequested, this, &ElaNavigationView::onCustomContextMenuRequested);
}

ElaNavigationView::~ElaNavigationView()
{
}

void ElaNavigationView::navigationNodeStateChange(const QVariantMap& data)
{
    this->_navigationStyle->navigationNodeStateChange(data);
}

void ElaNavigationView::setSpinnerActive(bool active)
{
    _navigationStyle->setSpinnerActive(active);
}

void ElaNavigationView::onCustomContextMenuRequested(const QPoint& pos)
{
    QModelIndex posIndex = indexAt(pos);
    if (!posIndex.isValid())
    {
        return;
    }
    ElaNavigationNode* posNode = static_cast<ElaNavigationNode*>(posIndex.internalPointer());
    if (!posNode)
    {
        return;
    }
    Q_EMIT navigationNodeContextMenuRequested(posNode->getNodeKey(), viewport()->mapToGlobal(pos));
    if (!_pNavigationBarPrivate->_pIsAllowPageOpenInNewWindow)
    {
        return;
    }
    if (!posNode->getIsExpanderNode() && !posNode->getIsCategoryNode())
    {
        ElaMenu menu;
        menu.setMenuItemHeight(27);
        QAction* openAction = menu.addElaIconAction(ElaIconType::ObjectGroup, "在新窗口中打开");
        connect(openAction, &QAction::triggered, this, [=]() {
            Q_EMIT navigationOpenNewWindow(posNode->getNodeKey());
        });
        menu.exec(mapToGlobal(pos));
    }
}

void ElaNavigationView::mousePressEvent(QMouseEvent* event)
{
    QTreeView::mousePressEvent(event);
    _dragCandidateNode = nullptr;
    _isDraggingNode = false;
    _dragInsertSlot = -1;
    if (event->button() == Qt::LeftButton)
    {
        const QModelIndex pressIdx = indexAt(event->pos());
        _navigationStyle->setPressIndex(pressIdx);
        viewport()->update();
        _pressPos = event->pos();
        if (_pNavigationBarPrivate &&
            _pNavigationBarPrivate->_currentDisplayMode == ElaNavigationType::NavigationDisplayMode::Maximal &&
            pressIdx.isValid())
        {
            ElaNavigationNode* node = static_cast<ElaNavigationNode*>(pressIdx.internalPointer());
            if (node && node->getIsReorderable() && node->getParentNode() &&
                node->getParentNode()->getChildrenNodes().count() > 1)
            {
                _dragCandidateNode = node;
            }
        }
    }
}

void ElaNavigationView::mouseMoveEvent(QMouseEvent* event)
{
    if (_dragCandidateNode)
    {
        if (!(event->buttons() & Qt::LeftButton))
        {
            _dragCandidateNode = nullptr;
            _isDraggingNode = false;
            _dragInsertSlot = -1;
            _navigationStyle->clearDropIndicator();
            viewport()->update();
        }
        else
        {
            if (!_isDraggingNode && (event->pos() - _pressPos).manhattanLength() >= QApplication::startDragDistance())
            {
                _isDraggingNode = true;
                _navigationStyle->setPressIndex(QModelIndex());
            }
            if (_isDraggingNode)
            {
                if (event->pos().y() < 24)
                {
                    verticalScrollBar()->setValue(verticalScrollBar()->value() - 8);
                }
                else if (event->pos().y() > viewport()->height() - 24)
                {
                    verticalScrollBar()->setValue(verticalScrollBar()->value() + 8);
                }
                ElaNavigationNode* parentNode = _dragCandidateNode->getParentNode();
                if (parentNode)
                {
                    const auto siblings = parentNode->getChildrenNodes();
                    int slot = siblings.count();
                    for (int i = 0; i < siblings.count(); ++i)
                    {
                        const QRect rect = visualRect(siblings[i]->getModelIndex());
                        if (event->pos().y() < rect.center().y())
                        {
                            slot = i;
                            break;
                        }
                    }
                    _dragInsertSlot = slot;
                    _navigationStyle->setDropIndicator(parentNode->getModelIndex(), slot);
                    viewport()->update();
                    return;
                }
            }
        }
    }
    _doCompactToolTip();
    QTreeView::mouseMoveEvent(event);
}

void ElaNavigationView::mouseDoubleClickEvent(QMouseEvent* event)
{
    _navigationStyle->setPressIndex(indexAt(event->pos()));
    viewport()->update();
    QTreeView::mouseDoubleClickEvent(event);
}

void ElaNavigationView::mouseReleaseEvent(QMouseEvent* event)
{
    QTreeView::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton && _isDraggingNode && _dragCandidateNode)
    {
        ElaNavigationNode* parentNode = _dragCandidateNode->getParentNode();
        const int fromIndex = _dragCandidateNode->getRow();
        const int siblingCount = parentNode ? parentNode->getChildrenNodes().count() : 0;
        const QString key = _dragCandidateNode->getNodeKey();
        int targetIndex = _dragInsertSlot > fromIndex ? _dragInsertSlot - 1 : _dragInsertSlot;
        _isDraggingNode = false;
        _dragCandidateNode = nullptr;
        _dragInsertSlot = -1;
        _navigationStyle->clearDropIndicator();
        _navigationStyle->setPressIndex(QModelIndex());
        viewport()->update();
        if (siblingCount > 1)
        {
            targetIndex = std::clamp(targetIndex, 0, siblingCount - 1);
            if (targetIndex != fromIndex)
            {
                Q_EMIT navigationNodeReorderRequested(key, targetIndex);
            }
        }
        return;
    }
    _isDraggingNode = false;
    _dragCandidateNode = nullptr;
    _dragInsertSlot = -1;
    if (event->button() == Qt::LeftButton)
    {
        QModelIndex index = indexAt(event->pos());
        if (index.isValid())
        {
            Q_EMIT navigationClicked(index);
        }
        _navigationStyle->setPressIndex(QModelIndex());
    }
}

bool ElaNavigationView::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type())
    {
    case QEvent::MouseMove:
    case QEvent::HoverMove:
    {
        _doCompactToolTip();
        break;
    }
    default:
    {
        break;
    }
    }
    return QAbstractItemView::eventFilter(watched, event);
}

void ElaNavigationView::_doCompactToolTip()
{
    if (_pNavigationBarPrivate->_currentDisplayMode == ElaNavigationType::NavigationDisplayMode::Compact)
    {
        if (!_compactToolTip)
        {
            _compactToolTip = new ElaToolTip(this);
        }
        QModelIndex posIndex = indexAt(mapFromGlobal(QCursor::pos()));
        if (!posIndex.isValid())
        {
            _compactToolTip->hide();
            return;
        }
        ElaNavigationNode* posNode = static_cast<ElaNavigationNode*>(posIndex.internalPointer());
        _compactToolTip->setToolTip(posNode->getNodeTitle());
        _compactToolTip->updatePos();
        _compactToolTip->show();
    }
    else
    {
        if (_compactToolTip)
        {
            _compactToolTip->deleteLater();
            _compactToolTip = nullptr;
        }
    }
}
