#include "ElaNavigationView.h"

#include <QApplication>
#include <QDebug>
#include <QHeaderView>
#include <QKeyEvent>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTimer>
#include <algorithm>

#include "ElaMenu.h"
#include "ElaNavigationModel.h"
#include "ElaNavigationNode.h"
#include "ElaNavigationStyle.h"
#include "ElaScrollBar.h"
#include "ElaTheme.h"
#include "ElaToolTip.h"
ElaNavigationView::ElaNavigationView(QWidget* parent)
    : QTreeView(parent)
{
    setObjectName("ElaNavigationView");
    setStyleSheet("#ElaNavigationView{background-color:transparent;}");
    setAnimated(true);
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setIndentation(16);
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

    _dragAutoScrollTimer = new QTimer(this);
    _dragAutoScrollTimer->setInterval(30);
    connect(_dragAutoScrollTimer, &QTimer::timeout, this, [this]() {
        if (!_isDraggingNode || !_dragCandidateNode)
        {
            _dragAutoScrollTimer->stop();
            return;
        }
        const QPoint pos = viewport()->mapFromGlobal(QCursor::pos());
        constexpr int kEdgeZone = 28;
        constexpr int kScrollStep = 8;
        bool scrolled = false;
        if (pos.y() < kEdgeZone && verticalScrollBar()->value() > verticalScrollBar()->minimum())
        {
            verticalScrollBar()->setValue(verticalScrollBar()->value() - kScrollStep);
            scrolled = true;
        }
        else if (pos.y() > viewport()->height() - kEdgeZone && verticalScrollBar()->value() < verticalScrollBar()->maximum())
        {
            verticalScrollBar()->setValue(verticalScrollBar()->value() + kScrollStep);
            scrolled = true;
        }
        if (scrolled)
        {
            _updateDragTarget(pos);
            viewport()->update();
        }
    });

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

void ElaNavigationView::clearNodeReferences(ElaNavigationNode* node)
{
    if (!node)
    {
        return;
    }
    if (_dragCandidateNode == node || _dropTargetParent == node || _dropIntoNode == node)
    {
        _cancelDrag();
    }
    if (_navigationStyle)
    {
        _navigationStyle->clearNodeReferences(node);
    }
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
    _cancelDrag();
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
            if (node && node->getIsReorderable() && node->getParentNode())
            {
                ElaNavigationNode* scopeRoot = _findCrossContainerDragRoot(node);
                if (scopeRoot)
                {
                    const int catCount = _expanderChildCount(scopeRoot);
                    if (node->getIsExpanderNode())
                    {
                        if (node->getParentNode() == scopeRoot && catCount > 1)
                        {
                            _dragCandidateNode = node;
                        }
                    }
                    else
                    {
                        if (catCount > 0 || node->getParentNode()->getChildrenNodes().count() > 1)
                        {
                            _dragCandidateNode = node;
                        }
                    }
                }
                else if (node->getParentNode()->getChildrenNodes().count() > 1)
                {
                    _dragCandidateNode = node;
                }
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
            _cancelDrag();
        }
        else
        {
            if (!_isDraggingNode && (event->pos() - _pressPos).manhattanLength() >= QApplication::startDragDistance())
            {
                _isDraggingNode = true;
                _navigationStyle->setPressIndex(QModelIndex());
                _dragAutoScrollTimer->start();
            }
            if (_isDraggingNode)
            {
                if (event->pos().y() < 28 && verticalScrollBar()->value() > verticalScrollBar()->minimum())
                {
                    verticalScrollBar()->setValue(verticalScrollBar()->value() - 8);
                }
                else if (event->pos().y() > viewport()->height() - 28 && verticalScrollBar()->value() < verticalScrollBar()->maximum())
                {
                    verticalScrollBar()->setValue(verticalScrollBar()->value() + 8);
                }
                _updateDragTarget(event->pos());
                viewport()->update();
                return;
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
        ElaNavigationNode* draggedNode = _dragCandidateNode;
        ElaNavigationNode* fromParent = draggedNode->getParentNode();
        ElaNavigationNode* dropInto = _dropIntoNode;
        ElaNavigationNode* dropParent = _dropTargetParent;
        const int dropSlot = _dropInsertSlot;
        const int fromIndex = draggedNode->getRow();
        const QString key = draggedNode->getNodeKey();
        const QString fromParentKey = fromParent ? fromParent->getNodeKey() : QString();
        ElaNavigationNode* scopeRoot = _findCrossContainerDragRoot(draggedNode);
        _cancelDrag();
        _navigationStyle->setPressIndex(QModelIndex());

        if (dropInto && fromParent)
        {
            const QString targetParentKey = dropInto->getNodeKey();
            if (targetParentKey != fromParentKey)
            {
                const int targetIndex = dropInto->getChildrenNodes().count();
                const bool expandTarget = (dropInto != scopeRoot);
                Q_EMIT navigationNodeReparentRequested(key, targetParentKey, targetIndex, expandTarget);
            }
        }
        else if (dropParent && dropSlot >= 0 && fromParent)
        {
            if (dropParent == fromParent)
            {
                const int siblingCount = fromParent->getChildrenNodes().count();
                int targetIndex = dropSlot > fromIndex ? dropSlot - 1 : dropSlot;
                if (scopeRoot && fromParent == scopeRoot)
                {
                    const int catCount = _expanderChildCount(scopeRoot);
                    if (draggedNode->getIsExpanderNode())
                    {
                        targetIndex = std::clamp(targetIndex, 0, std::max(0, catCount - 1));
                    }
                    else
                    {
                        targetIndex = std::clamp(targetIndex, catCount, std::max(catCount, siblingCount - 1));
                    }
                }
                else
                {
                    targetIndex = std::clamp(targetIndex, 0, std::max(0, siblingCount - 1));
                }
                if (siblingCount > 1 && targetIndex != fromIndex)
                {
                    if (scopeRoot)
                    {
                        Q_EMIT navigationNodeReparentRequested(key, fromParentKey, targetIndex, false);
                    }
                    else
                    {
                        Q_EMIT navigationNodeReorderRequested(key, targetIndex);
                    }
                }
            }
            else if (scopeRoot)
            {
                int targetIndex = dropSlot;
                if (dropParent == scopeRoot)
                {
                    const int catCount = _expanderChildCount(scopeRoot);
                    const int totalCount = scopeRoot->getChildrenNodes().count();
                    targetIndex = std::clamp(targetIndex, catCount, totalCount);
                }
                else
                {
                    targetIndex = std::clamp(targetIndex, 0, static_cast<int>(dropParent->getChildrenNodes().count()));
                }
                Q_EMIT navigationNodeReparentRequested(key, dropParent->getNodeKey(), targetIndex, false);
            }
        }
        return;
    }
    _cancelDrag();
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

void ElaNavigationView::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && (_isDraggingNode || _dragCandidateNode))
    {
        _cancelDrag();
        event->accept();
        return;
    }
    QTreeView::keyPressEvent(event);
}

void ElaNavigationView::paintEvent(QPaintEvent* event)
{
    QTreeView::paintEvent(event);
    if (!_isDraggingNode)
    {
        return;
    }
    const QColor primary = ElaThemeColor(eTheme->getThemeMode(), PrimaryNormal);
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing);

    if (_dropIntoNode)
    {
        QRect targetRect = visualRect(_dropIntoNode->getModelIndex());
        if (targetRect.isValid())
        {
            targetRect.adjust(2, 2, -2, -2);
            QColor fillColor = primary;
            fillColor.setAlpha(36);
            QPainterPath path;
            path.addRoundedRect(targetRect, 5, 5);
            painter.fillPath(path, fillColor);
            painter.setPen(QPen(primary, 1.5));
            painter.drawPath(path);
        }
        return;
    }

    if (_dropTargetParent && _dropInsertSlot >= 0)
    {
        const auto children = _dropTargetParent->getChildrenNodes();
        qreal lineY = -1.0;
        if (children.isEmpty())
        {
            const QRect parentRect = visualRect(_dropTargetParent->getModelIndex());
            if (parentRect.isValid())
            {
                lineY = parentRect.bottom() - 1.0;
            }
        }
        else if (_dropInsertSlot < children.count())
        {
            const QRect childRect = visualRect(children[_dropInsertSlot]->getModelIndex());
            if (childRect.isValid())
            {
                lineY = childRect.top() + 1.0;
            }
        }
        else
        {
            ElaNavigationNode* lastVis = _lastVisibleDescendant(children.last());
            const QRect lastRect = lastVis ? visualRect(lastVis->getModelIndex()) : QRect();
            if (lastRect.isValid())
            {
                lineY = lastRect.bottom() - 1.0;
            }
        }
        if (lineY >= 0.0)
        {
            const qreal lineLeft = static_cast<qreal>(_dropTargetParent->getDepth() * indentation() + 11);
            const qreal lineRight = static_cast<qreal>(viewport()->width() - 8);
            if (lineRight > lineLeft)
            {
                painter.setPen(QPen(primary, 2.0));
                painter.drawLine(QPointF(lineLeft, lineY), QPointF(lineRight, lineY));
                painter.setPen(Qt::NoPen);
                painter.setBrush(primary);
                painter.drawEllipse(QPointF(lineLeft, lineY), 3.0, 3.0);
            }
        }
    }
}

void ElaNavigationView::_cancelDrag()
{
    if (_dragAutoScrollTimer && _dragAutoScrollTimer->isActive())
    {
        _dragAutoScrollTimer->stop();
    }
    const bool wasActive = _isDraggingNode || _dropTargetParent != nullptr || _dropIntoNode != nullptr;
    _dragCandidateNode = nullptr;
    _isDraggingNode = false;
    _dropTargetParent = nullptr;
    _dropInsertSlot = -1;
    _dropIntoNode = nullptr;
    if (_navigationStyle)
    {
        _navigationStyle->clearDropIndicator();
    }
    if (wasActive && viewport())
    {
        viewport()->update();
    }
}

ElaNavigationNode* ElaNavigationView::_findCrossContainerDragRoot(ElaNavigationNode* node) const
{
    if (!node || !_pNavigationBarPrivate || _pNavigationBarPrivate->_crossContainerDragRoots.isEmpty())
    {
        return nullptr;
    }
    ElaNavigationNode* cur = node->getParentNode();
    while (cur && !cur->getIsRootNode())
    {
        if (_pNavigationBarPrivate->_crossContainerDragRoots.contains(cur->getNodeKey()))
        {
            return cur;
        }
        cur = cur->getParentNode();
    }
    return nullptr;
}

ElaNavigationNode* ElaNavigationView::_lastVisibleDescendant(ElaNavigationNode* node) const
{
    if (!node)
    {
        return nullptr;
    }
    ElaNavigationNode* cur = node;
    while (cur && cur->getIsExpanderNode() && isExpanded(cur->getModelIndex()) && !cur->getChildrenNodes().isEmpty())
    {
        cur = cur->getChildrenNodes().last();
    }
    return cur;
}

int ElaNavigationView::_expanderChildCount(ElaNavigationNode* parent) const
{
    if (!parent)
    {
        return 0;
    }
    int count = 0;
    for (ElaNavigationNode* child: parent->getChildrenNodes())
    {
        if (child && child->getIsExpanderNode())
        {
            ++count;
        }
    }
    return count;
}

void ElaNavigationView::_updateDragTarget(const QPoint& pos)
{
    _dropIntoNode = nullptr;
    _dropTargetParent = nullptr;
    _dropInsertSlot = -1;
    if (!_dragCandidateNode)
    {
        return;
    }
    ElaNavigationNode* scopeRoot = _findCrossContainerDragRoot(_dragCandidateNode);
    if (scopeRoot)
    {
        const int catCount = _expanderChildCount(scopeRoot);
        const int totalCount = scopeRoot->getChildrenNodes().count();
        const QModelIndex hoverIdx = indexAt(pos);
        ElaNavigationNode* hoverNode = hoverIdx.isValid() ? static_cast<ElaNavigationNode*>(hoverIdx.internalPointer()) : nullptr;

        auto isInsideScope = [&](ElaNavigationNode* candidate) -> bool {
            if (!candidate)
            {
                return false;
            }
            if (candidate == scopeRoot)
            {
                return true;
            }
            ElaNavigationNode* p = candidate->getParentNode();
            if (p == scopeRoot)
            {
                return true;
            }
            return p && p->getParentNode() == scopeRoot;
        };

        if (_dragCandidateNode->getIsExpanderNode())
        {
            // Dragging a category expander node: reorder strictly among sibling categories [0..catCount].
            if (hoverNode && !isInsideScope(hoverNode))
            {
                return;
            }
            const QRect scopeRect = visualRect(scopeRoot->getModelIndex());
            if (!scopeRect.isValid() || pos.y() < scopeRect.top())
            {
                return;
            }
            int slot = catCount;
            const auto children = scopeRoot->getChildrenNodes();
            for (int i = 0; i < catCount && i < children.count(); ++i)
            {
                ElaNavigationNode* cat = children[i];
                const QRect topRect = visualRect(cat->getModelIndex());
                ElaNavigationNode* lastVis = _lastVisibleDescendant(cat);
                const QRect botRect = lastVis ? visualRect(lastVis->getModelIndex()) : topRect;
                const int midY = (topRect.top() + botRect.bottom()) / 2;
                if (pos.y() < midY)
                {
                    slot = i;
                    break;
                }
            }
            _dropTargetParent = scopeRoot;
            _dropInsertSlot = slot;
            return;
        }

        // Dragging a project page node within scopeRoot (across categories and uncategorized).
        if (hoverNode)
        {
            if (!isInsideScope(hoverNode))
            {
                return;
            }
            if (hoverNode == scopeRoot)
            {
                if (_dragCandidateNode->getParentNode() != scopeRoot)
                {
                    _dropIntoNode = scopeRoot;
                }
                return;
            }
            if (hoverNode->getIsExpanderNode() && hoverNode->getParentNode() == scopeRoot)
            {
                if (_dragCandidateNode->getParentNode() != hoverNode)
                {
                    _dropIntoNode = hoverNode;
                }
                return;
            }
            if (!hoverNode->getIsExpanderNode() && hoverNode->getParentNode() && hoverNode->getParentNode()->getParentNode() == scopeRoot)
            {
                ElaNavigationNode* catNode = hoverNode->getParentNode();
                const QRect r = visualRect(hoverIdx);
                const int row = hoverNode->getRow();
                _dropTargetParent = catNode;
                _dropInsertSlot = (pos.y() < r.center().y()) ? row : (row + 1);
                return;
            }
            if (!hoverNode->getIsExpanderNode() && hoverNode->getParentNode() == scopeRoot)
            {
                const QRect r = visualRect(hoverIdx);
                const int row = hoverNode->getRow();
                _dropTargetParent = scopeRoot;
                _dropInsertSlot = std::clamp((pos.y() < r.center().y()) ? row : (row + 1), catCount, totalCount);
                return;
            }
            return;
        }

        // Empty viewport space below the last visible item of scopeRoot -> drop to end of uncategorized.
        ElaNavigationNode* lastVis = _lastVisibleDescendant(scopeRoot);
        const QRect lastRect = lastVis ? visualRect(lastVis->getModelIndex()) : QRect();
        ElaNavigationNode* rootParent = scopeRoot->getParentNode();
        const bool isLastRootChild = rootParent && !rootParent->getChildrenNodes().isEmpty() && rootParent->getChildrenNodes().last() == scopeRoot;
        if (isLastRootChild && lastRect.isValid() && pos.y() >= lastRect.bottom())
        {
            _dropTargetParent = scopeRoot;
            _dropInsertSlot = totalCount;
        }
        return;
    }

    // Fallback: same-parent reorderable node outside cross-container drag roots.
    ElaNavigationNode* parentNode = _dragCandidateNode->getParentNode();
    if (parentNode)
    {
        const auto siblings = parentNode->getChildrenNodes();
        int slot = siblings.count();
        for (int i = 0; i < siblings.count(); ++i)
        {
            const QRect rect = visualRect(siblings[i]->getModelIndex());
            if (pos.y() < rect.center().y())
            {
                slot = i;
                break;
            }
        }
        _dropTargetParent = parentNode;
        _dropInsertSlot = slot;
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
