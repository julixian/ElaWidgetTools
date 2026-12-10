#include "ElaNavigationStyle.h"

#include "ElaApplication.h"
#include "ElaNavigationModel.h"
#include "ElaNavigationNode.h"
#include "ElaNavigationView.h"
#include "ElaTheme.h"
#include <QDebug>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QStyleOption>
#include <QTimer>
#include <algorithm>
#include <cmath>
ElaNavigationStyle::ElaNavigationStyle(QStyle* style)
{
    _pOpacity = 1;
    _pItemHeight = 38;
    _pLastSelectMarkTop = 10.5;
    _pLastSelectMarkBottom = 10.5;
    _pSelectMarkTop = 10.5;
    _pSelectMarkBottom = 10.5;

    // Mark向上
    _lastSelectMarkTopAnimation = new QPropertyAnimation(this, "pLastSelectMarkTop");
    connect(_lastSelectMarkTopAnimation, &QPropertyAnimation::valueChanged, this, [=](const QVariant& value) {
        _pNavigationView->viewport()->update();
    });
    _lastSelectMarkTopAnimation->setDuration(300);
    _lastSelectMarkTopAnimation->setEasingCurve(QEasingCurve::InOutSine);

    _selectMarkBottomAnimation = new QPropertyAnimation(this, "pSelectMarkBottom");
    connect(_selectMarkBottomAnimation, &QPropertyAnimation::valueChanged, this, [=](const QVariant& value) {
        _pNavigationView->viewport()->update();
    });
    _selectMarkBottomAnimation->setDuration(300);
    _selectMarkBottomAnimation->setEasingCurve(QEasingCurve::InOutSine);
    connect(_lastSelectMarkTopAnimation, &QPropertyAnimation::finished, this, [=]() {
        _isSelectMarkDisplay = true;
        _lastSelectedNode = nullptr;
        _selectMarkBottomAnimation->setStartValue(0);
        _selectMarkBottomAnimation->setEndValue(10.5);
        _selectMarkBottomAnimation->start();
    });

    // Mark向下
    _lastSelectMarkBottomAnimation = new QPropertyAnimation(this, "pLastSelectMarkBottom");
    connect(_lastSelectMarkBottomAnimation, &QPropertyAnimation::valueChanged, this, [=](const QVariant& value) {
        _pNavigationView->viewport()->update();
    });
    _lastSelectMarkBottomAnimation->setDuration(300);
    _lastSelectMarkBottomAnimation->setEasingCurve(QEasingCurve::InOutSine);

    _selectMarkTopAnimation = new QPropertyAnimation(this, "pSelectMarkTop");
    connect(_selectMarkTopAnimation, &QPropertyAnimation::valueChanged, this, [=](const QVariant& value) {
        _pNavigationView->viewport()->update();
    });
    _selectMarkTopAnimation->setDuration(300);
    _selectMarkTopAnimation->setEasingCurve(QEasingCurve::InOutSine);
    connect(_lastSelectMarkBottomAnimation, &QPropertyAnimation::finished, this, [=]() {
        _isSelectMarkDisplay = true;
        _lastSelectedNode = nullptr;
        _selectMarkTopAnimation->setStartValue(0.0);
        _selectMarkTopAnimation->setEndValue(10.5);
        _selectMarkTopAnimation->start();
    });
    _themeMode = eTheme->getThemeMode();
    connect(eTheme, &ElaTheme::themeModeChanged, this, [=](ElaThemeType::ThemeMode themeMode) {
        _themeMode = themeMode;
    });

    _runningSpinnerTimer = new QTimer(this);
    _runningSpinnerTimer->setInterval(33);
    connect(_runningSpinnerTimer, &QTimer::timeout, this, [this]() {
        _runningSpinAngle = std::fmod(_runningSpinAngle + 12.0, 360.0);
        if (_pNavigationView)
        {
            _pNavigationView->viewport()->update();
        }
    });
}

ElaNavigationStyle::~ElaNavigationStyle()
{
}

void ElaNavigationStyle::setSpinnerActive(bool active)
{
    if (active)
    {
        if (!_runningSpinnerTimer->isActive())
        {
            _runningSpinnerTimer->start();
        }
    }
    else
    {
        _runningSpinnerTimer->stop();
        _runningSpinAngle = 0.0;
    }
    if (_pNavigationView)
    {
        _pNavigationView->viewport()->update();
    }
}

void ElaNavigationStyle::setDropIndicator(const QModelIndex& parent, int row)
{
    _dropTargetParent = parent;
    _dropIndicatorRow = row;
}

void ElaNavigationStyle::clearDropIndicator()
{
    _dropTargetParent = QModelIndex();
    _dropIndicatorRow = -1;
}

void ElaNavigationStyle::clearNodeReferences(ElaNavigationNode* node)
{
    if (!node)
    {
        return;
    }
    if (_lastSelectedNode == node)
    {
        _lastSelectMarkTopAnimation->stop();
        _lastSelectMarkBottomAnimation->stop();
        _selectMarkTopAnimation->stop();
        _selectMarkBottomAnimation->stop();
        _lastSelectedNode = nullptr;
        _isSelectMarkDisplay = true;
    }
    if (_opacityAnimationTargetNode == node)
    {
        _opacityAnimationTargetNode = nullptr;
        _pOpacity = 1;
    }
    if (_expandAnimationTargetNode == node)
    {
        _expandAnimationTargetNode = nullptr;
    }
}

void ElaNavigationStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    switch (element)
    {
    case QStyle::PE_PanelItemViewItem:
    {
        // Item背景
        if (const QStyleOptionViewItem* vopt = qstyleoption_cast<const QStyleOptionViewItem*>(option))
        {
            QModelIndex index = vopt->index;
            ElaNavigationNode* node = static_cast<ElaNavigationNode*>(index.internalPointer());
            if (node->getIsCategoryNode())
            {
                return;
            }
            painter->save();
            if (this->_opacityAnimationTargetNode && node->getParentNode() == this->_opacityAnimationTargetNode)
            {
                painter->setOpacity(_pOpacity);
            }
            painter->setRenderHint(QPainter::Antialiasing);
            QRect itemRect = vopt->rect;
            itemRect.setTop(itemRect.top() + 2);
            itemRect.setBottom(itemRect.bottom() - 2);
            QPainterPath path;
            path.addRoundedRect(itemRect, 5, 5);
            if (vopt->state & QStyle::State_Selected)
            {
                if (index == _pPressIndex)
                {
                    // 选中时点击
                    painter->fillPath(path, ElaThemeColor(_themeMode, BasicHoverAlpha));
                }
                else
                {
                    if (vopt->state & QStyle::State_MouseOver)
                    {
                        // 选中时覆盖
                        painter->fillPath(path, ElaThemeColor(_themeMode, BasicSelectedHoverAlpha));
                    }
                    else
                    {
                        // 选中
                        painter->fillPath(path, ElaThemeColor(_themeMode, BasicSelectedAlpha));
                    }
                }
            }
            else
            {
                if (index == _pPressIndex)
                {
                    // 点击时颜色
                    painter->fillPath(path, ElaThemeColor(_themeMode, BasicPressAlpha));
                }
                else
                {
                    if (vopt->state & QStyle::State_MouseOver)
                    {
                        // 覆盖时颜色
                        painter->fillPath(path, ElaThemeColor(_themeMode, BasicHoverAlpha));
                    }
                }
            }
            painter->restore();
        }
        return;
    }
    case QStyle::PE_PanelItemViewRow:
    {
        // 行背景
        return;
    }
    case QStyle::PE_IndicatorBranch:
    {
        // Branch指示器
        return;
    }
    default:
    {
        break;
    }
    }
    QProxyStyle::drawPrimitive(element, option, painter, widget);
}

void ElaNavigationStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    int fontPixelSize = eApp->getFontPixelSize();
    switch (element)
    {
    case QStyle::CE_ShapedFrame:
    {
        // viewport视口外的其他区域背景
        return;
    }
    case QStyle::CE_ItemViewItem:
    {
        if (const QStyleOptionViewItem* vopt = qstyleoption_cast<const QStyleOptionViewItem*>(option))
        {
            // 背景绘制
            this->drawPrimitive(QStyle::PE_PanelItemViewItem, option, painter, widget);

            // 内容绘制
            QRect itemRect = option->rect;
            painter->save();
            painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
            ElaNavigationNode* node = static_cast<ElaNavigationNode*>(vopt->index.internalPointer());
            ElaNavigationModel* model = dynamic_cast<ElaNavigationModel*>(const_cast<QAbstractItemModel*>(vopt->index.model()));

            if (this->_opacityAnimationTargetNode && node->getParentNode() == this->_opacityAnimationTargetNode)
            {
                painter->setOpacity(_pOpacity);
            }

            // 选中特效
            if (_isSelectMarkDisplay && (node == model->getSelectedNode() || node == model->getSelectedExpandedNode()))
            {
                painter->setPen(Qt::NoPen);
                painter->setBrush(ElaThemeColor(_themeMode, PrimaryNormal));
                painter->drawRoundedRect(QRectF(itemRect.x() + 3, itemRect.y() + _pSelectMarkTop, 3, itemRect.height() - _pSelectMarkTop - _pSelectMarkBottom), 1.5, 1.5);
            }
            if (node == _lastSelectedNode)
            {
                painter->setPen(Qt::NoPen);
                painter->setBrush(ElaThemeColor(_themeMode, PrimaryNormal));
                painter->drawRoundedRect(QRectF(itemRect.x() + 3, itemRect.y() + _pLastSelectMarkTop, 3, itemRect.height() - _pLastSelectMarkTop - _pLastSelectMarkBottom), 1.5, 1.5);
            }

            const bool isRunningPage = !node->getIsExpanderNode() && !node->getIsCategoryNode() && node->getIsRunning();
            const bool showRunningPercent = isRunningPage && node->getKeyPoints() == 0 && node->getProgress() >= 0.0;

            // 图标绘制
            painter->setPen(vopt->index == _pPressIndex ? ElaThemeColor(_themeMode, BasicTextPress) : ElaThemeColor(_themeMode, BasicText));
            if (isRunningPage)
            {
                painter->save();
                QRect iconRect(itemRect.x(), itemRect.y(), _iconAreaWidth, itemRect.height());
                QFont iconFont = QFont("ElaAwesome");
                iconFont.setPixelSize(fontPixelSize + 4);
                painter->setFont(iconFont);
                painter->setPen(ElaThemeColor(_themeMode, PrimaryNormal));
                painter->translate(iconRect.center());
                painter->rotate(_runningSpinAngle);
                painter->translate(-iconRect.center());
                painter->drawText(iconRect, Qt::AlignCenter, QChar((unsigned short)ElaIconType::SpinnerThird));
                painter->restore();
            }
            else if (node->getAwesome() != ElaIconType::None)
            {
                painter->save();
                QFont iconFont = QFont("ElaAwesome");
                iconFont.setPixelSize(fontPixelSize + 4);
                painter->setFont(iconFont);
                painter->drawText(QRect(itemRect.x(), itemRect.y(), _iconAreaWidth, itemRect.height()), Qt::AlignCenter, QChar((unsigned short)node->getAwesome()));
                painter->restore();
            }

            int viewWidth = widget->width();
            // 文字绘制
            if (node->getIsCategoryNode())
            {
                QFont categoryFont = painter->font();
                categoryFont.setBold(true);
                painter->setFont(categoryFont);
                painter->setPen(ElaThemeColor(_themeMode, BasicTextCategory));
            }
            else
            {
                painter->setPen((vopt->index == _pPressIndex) ? ElaThemeColor(_themeMode, BasicTextPress) : ElaThemeColor(_themeMode, BasicText));
            }
            QRect textRect;
            const int extraRightMargin = showRunningPercent ? 8 : 0;
            if (node->getAwesome() != ElaIconType::None || isRunningPage)
            {
                textRect = QRect(itemRect.x() + _iconAreaWidth, itemRect.y(), itemRect.width() - _textRightSpacing - _indicatorIconAreaWidth - _iconAreaWidth - extraRightMargin, itemRect.height());
            }
            else
            {
                textRect = QRect(itemRect.x() + _leftPadding, itemRect.y(), itemRect.width() - _textRightSpacing - _indicatorIconAreaWidth - _leftPadding - extraRightMargin, itemRect.height());
            }
            QString text = painter->fontMetrics().elidedText(node->getNodeTitle(), Qt::ElideRight, textRect.width());
            painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);

            if (viewWidth > _pNavigationView->getNavigationBarPrivate()->_effectiveNavigationBarWidth() - _indicatorIconAreaWidth)
            {
                // 展开图标 KeyPoints
                if (node->getIsExpanderNode())
                {
                    if (node->getIsHasChild())
                    {
                        QRectF expandIconRect(itemRect.right() - _indicatorIconAreaWidth, itemRect.y(), 17, itemRect.height());
                        painter->save();
                        QFont iconFont = QFont("ElaAwesome");
                        iconFont.setPixelSize(fontPixelSize + 4);
                        painter->setFont(iconFont);
                        painter->translate(expandIconRect.x() + (qreal)expandIconRect.width() / 2, expandIconRect.y() + (qreal)expandIconRect.height() / 2);
                        if (node == _expandAnimationTargetNode)
                        {
                            painter->rotate(_pRotate);
                        }
                        else
                        {
                            if (node->getIsExpanded())
                            {
                                //展开
                                painter->rotate(-180);
                            }
                            else
                            {
                                // 未展开
                                painter->rotate(0);
                            }
                        }
                        painter->translate(-expandIconRect.x() - (qreal)expandIconRect.width() / 2 + 1, -expandIconRect.y() - (qreal)expandIconRect.height() / 2);
                        painter->drawText(expandIconRect, Qt::AlignVCenter, QChar((unsigned short)ElaIconType::AngleDown));
                        painter->restore();
                    }
                    if (node->getIsChildHasKeyPoints())
                    {
                        painter->save();
                        painter->setPen(Qt::NoPen);
                        painter->setBrush(ElaThemeColor(_themeMode, PrimaryNormal));
                        painter->drawEllipse(QPoint(itemRect.right() - 17, itemRect.y() + 12), 3, 3);
                        painter->restore();
                    }
                    if (!node->getIsExpanded() && node->getIsChildRunning())
                    {
                        painter->save();
                        QRectF childRunRect(itemRect.right() - _indicatorIconAreaWidth - 18, itemRect.y(), 16, itemRect.height());
                        QFont spinFont("ElaAwesome");
                        spinFont.setPixelSize(fontPixelSize + 1);
                        painter->setFont(spinFont);
                        painter->setPen(ElaThemeColor(_themeMode, PrimaryNormal));
                        painter->translate(childRunRect.center());
                        painter->rotate(_runningSpinAngle);
                        painter->translate(-childRunRect.center());
                        painter->drawText(childRunRect, Qt::AlignCenter, QChar((unsigned short)ElaIconType::SpinnerThird));
                        painter->restore();
                    }
                }
                else
                {
                    int keyPoints = node->getKeyPoints();
                    if (keyPoints)
                    {
                        // KeyPoints
                        painter->save();
                        painter->setPen(Qt::NoPen);
                        painter->setBrush(ElaThemeColor(_themeMode, PrimaryNormal));
                        int keyPointRadius = 8;
                        painter->drawEllipse(QPoint(itemRect.right() - 26, itemRect.y() + itemRect.height() / 2), keyPointRadius, keyPointRadius);
                        painter->setPen(QPen(ElaThemeColor(_themeMode, BasicTextInvert), 2));
                        QFont font = painter->font();
                        font.setBold(true);
                        if (keyPoints > 99)
                        {
                            keyPoints = 99;
                        }
                        if (keyPoints > 9)
                        {
                            font.setPixelSize(fontPixelSize - 3);
                        }
                        else
                        {
                            font.setPixelSize(fontPixelSize - 2);
                        }
                        painter->setFont(font);
                        painter->drawText(QRect(QPoint(itemRect.right() - 26 - keyPointRadius, itemRect.y() + itemRect.height() / 2 - keyPointRadius), QSize(2 * keyPointRadius, 2 * keyPointRadius)), Qt::AlignCenter, QString::number(keyPoints));
                        painter->restore();
                    }
                    else if (showRunningPercent)
                    {
                        painter->save();
                        QFont pctFont = painter->font();
                        pctFont.setPixelSize(std::max(10, fontPixelSize - 3));
                        pctFont.setBold(true);
                        painter->setFont(pctFont);
                        painter->setPen(ElaThemeColor(_themeMode, PrimaryNormal));
                        const int pct = static_cast<int>(std::clamp(node->getProgress(), 0.0, 1.0) * 100.0);
                        painter->drawText(QRect(itemRect.right() - 42, itemRect.y(), 34, itemRect.height()),
                            Qt::AlignRight | Qt::AlignVCenter, QString::number(pct) + QLatin1Char('%'));
                        painter->restore();
                    }
                }
            }

            if (isRunningPage && itemRect.width() > 24)
            {
                painter->save();
                painter->setPen(Qt::NoPen);
                const QRectF trackRect(itemRect.x() + 8, itemRect.bottom() - 3.0, std::max(0, itemRect.width() - 16), 2.0);
                painter->setBrush(ElaThemeColor(_themeMode, BasicBaseLine));
                painter->drawRoundedRect(trackRect, 1.0, 1.0);
                painter->setBrush(ElaThemeColor(_themeMode, PrimaryNormal));
                if (node->getProgress() >= 0.0)
                {
                    const qreal ratio = std::clamp(node->getProgress(), 0.0, 1.0);
                    if (ratio > 0.0)
                    {
                        painter->drawRoundedRect(QRectF(trackRect.left(), trackRect.top(), trackRect.width() * ratio, trackRect.height()), 1.0, 1.0);
                    }
                }
                else
                {
                    constexpr qreal kPi = 3.14159265358979323846;
                    const qreal phase = _runningSpinAngle / 360.0;
                    const qreal pos = 0.5 - 0.5 * std::cos(phase * 2.0 * kPi);
                    const qreal segWidth = trackRect.width() * 0.3;
                    const qreal segLeft = trackRect.left() + (trackRect.width() - segWidth) * pos;
                    painter->drawRoundedRect(QRectF(segLeft, trackRect.top(), segWidth, trackRect.height()), 1.0, 1.0);
                }
                painter->restore();
            }

            if (_dropIndicatorRow >= 0 && node->getParentNode() && node->getParentNode()->getModelIndex() == _dropTargetParent)
            {
                const int row = node->getRow();
                const int childCount = node->getParentNode()->getChildrenNodes().count();
                const bool drawTop = (row == _dropIndicatorRow);
                const bool drawBottom = (_dropIndicatorRow == childCount && row == childCount - 1);
                if (drawTop || drawBottom)
                {
                    const qreal lineY = drawTop ? itemRect.top() + 1.0 : itemRect.bottom() - 1.0;
                    const qreal lineLeft = itemRect.x() + _leftPadding;
                    const qreal lineRight = itemRect.right() - 8;
                    if (lineRight > lineLeft)
                    {
                        painter->save();
                        const QColor indicatorColor = ElaThemeColor(_themeMode, PrimaryNormal);
                        painter->setPen(QPen(indicatorColor, 2.0));
                        painter->drawLine(QPointF(lineLeft, lineY), QPointF(lineRight, lineY));
                        painter->setPen(Qt::NoPen);
                        painter->setBrush(indicatorColor);
                        painter->drawEllipse(QPointF(lineLeft, lineY), 3.0, 3.0);
                        painter->restore();
                    }
                }
            }

            painter->restore();
        }

        return;
    }
    default:
    {
        break;
    }
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

QSize ElaNavigationStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const
{
    switch (type)
    {
    case QStyle::CT_ItemViewItem:
    {
        QSize itemSize = QProxyStyle::sizeFromContents(type, option, size, widget);
        itemSize.setHeight(_pItemHeight);
        return itemSize;
    }
    default:
    {
        break;
    }
    }
    return QProxyStyle::sizeFromContents(type, option, size, widget);
}

void ElaNavigationStyle::navigationNodeStateChange(const QVariantMap& data)
{
    if (data.contains("Expand"))
    {
        ElaNavigationNode* lastExpandNode = _expandAnimationTargetNode;
        _opacityAnimationTargetNode = data.value("Expand").value<ElaNavigationNode*>();
        _expandAnimationTargetNode = _opacityAnimationTargetNode;
        QPropertyAnimation* nodeOpacityAnimation = new QPropertyAnimation(this, "pOpacity");
        connect(nodeOpacityAnimation, &QPropertyAnimation::finished, this, [=]() {
            _opacityAnimationTargetNode = nullptr;
        });
        connect(nodeOpacityAnimation, &QPropertyAnimation::valueChanged, this, [=](const QVariant& value) {
            _pNavigationView->viewport()->update();
        });
        nodeOpacityAnimation->setDuration(480);
        nodeOpacityAnimation->setEasingCurve(QEasingCurve::InOutSine);
        nodeOpacityAnimation->setKeyValueAt(0.5, 0);
        nodeOpacityAnimation->setStartValue(0);
        nodeOpacityAnimation->setEndValue(1);
        nodeOpacityAnimation->start(QAbstractAnimation::DeleteWhenStopped);

        QPropertyAnimation* rotateAnimation = new QPropertyAnimation(this, "pRotate");
        connect(rotateAnimation, &QPropertyAnimation::finished, this, [=]() {
            _expandAnimationTargetNode = nullptr;
        });
        connect(rotateAnimation, &QPropertyAnimation::valueChanged, this, [=](const QVariant& value) {
            _pNavigationView->viewport()->update();
        });
        rotateAnimation->setDuration(300);
        rotateAnimation->setEasingCurve(QEasingCurve::InOutSine);
        if (lastExpandNode == _expandAnimationTargetNode)
        {
            rotateAnimation->setStartValue(_pRotate);
        }
        else
        {
            rotateAnimation->setStartValue(0);
        }
        rotateAnimation->setEndValue(-180);
        rotateAnimation->start(QAbstractAnimation::DeleteWhenStopped);
    }
    else if (data.contains("Collapse"))
    {
        ElaNavigationNode* lastExpandNode = _expandAnimationTargetNode;
        _opacityAnimationTargetNode = data.value("Collapse").value<ElaNavigationNode*>();
        _expandAnimationTargetNode = _opacityAnimationTargetNode;
        _pOpacity = 0;

        QPropertyAnimation* rotateAnimation = new QPropertyAnimation(this, "pRotate");
        connect(rotateAnimation, &QPropertyAnimation::finished, this, [=]() {
            _pOpacity = 1;
            _expandAnimationTargetNode = nullptr;
        });
        connect(rotateAnimation, &QPropertyAnimation::valueChanged, this, [=](const QVariant& value) {
            _pNavigationView->viewport()->update();
        });
        rotateAnimation->setDuration(300);
        rotateAnimation->setEasingCurve(QEasingCurve::InOutSine);
        if (lastExpandNode == _expandAnimationTargetNode)
        {
            rotateAnimation->setStartValue(_pRotate);
        }
        else
        {
            rotateAnimation->setStartValue(-180);
        }
        rotateAnimation->setEndValue(0);
        rotateAnimation->start(QAbstractAnimation::DeleteWhenStopped);
    }
    else if (data.contains("SelectMarkChanged"))
    {
        _lastSelectedNode = data.value("LastSelectedNode").value<ElaNavigationNode*>();
        ElaNavigationNode* selectedNode = data.value("SelectedNode").value<ElaNavigationNode*>();
        bool direction = _compareItemY(selectedNode, _lastSelectedNode);
        _pLastSelectMarkTop = 10.5;
        _pLastSelectMarkBottom = 10.5;
        _pSelectMarkTop = 10.5;
        _pSelectMarkBottom = 10.5;
        if (direction)
        {
            _lastSelectMarkTopAnimation->setStartValue(10.5);
            _lastSelectMarkTopAnimation->setEndValue(0.0);
            _lastSelectMarkTopAnimation->start();
            _lastSelectMarkBottomAnimation->stop();
            _selectMarkTopAnimation->stop();
            _isSelectMarkDisplay = false;
        }
        else
        {
            _lastSelectMarkBottomAnimation->setStartValue(10.5);
            _lastSelectMarkBottomAnimation->setEndValue(0.0);
            _lastSelectMarkBottomAnimation->start();
            _lastSelectMarkTopAnimation->stop();
            _selectMarkBottomAnimation->stop();
            _isSelectMarkDisplay = false;
        }
    }
}

bool ElaNavigationStyle::_compareItemY(ElaNavigationNode* node1, ElaNavigationNode* node2)
{
    // 返回true 即node1 高于 node2
    if (!node1)
    {
        return false;
    }
    if (!node2)
    {
        return true;
    }
    // 同一父节点
    if (node1->getParentNode() == node2->getParentNode())
    {
        if (node1->getModelIndex().row() < node2->getModelIndex().row())
        {
            return true;
        }
        else
        {
            return false;
        }
    }
    else
    {
        ElaNavigationNode* node1OriginalNode = node1->getOriginalNode();
        ElaNavigationNode* node2OriginalNode = node2->getOriginalNode();
        // 不同父节点  相同起源节点
        if (node1OriginalNode == node2OriginalNode)
        {
            int node1Depth = node1->getDepth();
            int node2Depth = node2->getDepth();
            // 相同深度
            if (node1Depth == node2Depth)
            {
                ElaNavigationNode* node1ParentNode = node1->getParentNode();
                ElaNavigationNode* node2ParentNode = node2->getParentNode();
                if (node1ParentNode->getModelIndex().row() < node2ParentNode->getModelIndex().row())
                {
                    return true;
                }
                else
                {
                    return false;
                }
            }
            else
            {
                if (node1Depth < node2Depth)
                {
                    ElaNavigationNode* node2ParentNode = node2->getParentNode();
                    while (node2ParentNode && node2ParentNode->getDepth() != node1Depth)
                    {
                        node2ParentNode = node2ParentNode->getParentNode();
                    }
                    if (!node2ParentNode)
                    {
                        return false;
                    }
                    // 父子节点关系
                    if (node1 == node2ParentNode)
                    {
                        return true;
                    }
                    if (node1->getModelIndex().row() < node2ParentNode->getModelIndex().row())
                    {
                        return true;
                    }
                    else
                    {
                        return false;
                    }
                }
                else
                {
                    ElaNavigationNode* node1ParentNode = node1->getParentNode();
                    while (node1ParentNode && node1ParentNode->getDepth() != node2Depth)
                    {
                        node1ParentNode = node1ParentNode->getParentNode();
                    }
                    if (!node1ParentNode)
                    {
                        return false;
                    }
                    if (node2 == node1ParentNode)
                    {
                        return false;
                    }
                    if (node1ParentNode->getModelIndex().row() < node2->getModelIndex().row())
                    {
                        return true;
                    }
                    else
                    {
                        return false;
                    }
                }
            }
        }
        else
        {
            if (node1OriginalNode->getModelIndex().row() < node2OriginalNode->getModelIndex().row())
            {
                return true;
            }
            else
            {
                return false;
            }
        }
    }
}
