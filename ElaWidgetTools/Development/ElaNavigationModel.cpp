#include "ElaNavigationModel.h"

#include <QIcon>
#include <QJsonObject>
#include <algorithm>

#include "ElaNavigationNode.h"
ElaNavigationModel::ElaNavigationModel(QObject* parent)
    : QAbstractItemModel{parent}
{
    _rootNode = new ElaNavigationNode("root");
    _rootNode->setIsRootNode(true);
    _rootNode->setIsExpanderNode(true);
    _pSelectedNode = nullptr;
    _pSelectedExpandedNode = nullptr;
}

ElaNavigationModel::~ElaNavigationModel()
{
    _rootNode->deleteLater();
}

void ElaNavigationModel::setIsMaximalMode(bool isMaximal)
{
    auto rootNodes = _rootNode->getChildrenNodes();
    for (int i = 0; i < rootNodes.count(); i++)
    {
        auto childNode = rootNodes[i];
        if (childNode->getIsCategoryNode())
        {
            if (!isMaximal)
            {
                beginRemoveRows({}, i, i);
                _isMaximalMode = isMaximal;
                endRemoveRows();
            }
            else
            {
                beginInsertRows({}, i, i);
                _isMaximalMode = isMaximal;
                endInsertRows();
            }
        }
    }
}

bool ElaNavigationModel::getIsMaximalMode()
{
    return _isMaximalMode;
}

QModelIndex ElaNavigationModel::parent(const QModelIndex& child) const
{
    if (!child.isValid())
    {
        return {};
    }
    ElaNavigationNode* childNode = static_cast<ElaNavigationNode*>(child.internalPointer());
    ElaNavigationNode* parentNode = childNode->getParentNode();
    if (parentNode == _rootNode)
    {
        return {};
    }
    if (parentNode == nullptr)
    {
        return {};
    }
    return createIndex(parentNode->getRow(), 0, parentNode);
}

QModelIndex ElaNavigationModel::index(int row, int column, const QModelIndex& parent) const
{
    if (!hasIndex(row, column, parent))
    {
        return {};
    }
    ElaNavigationNode* parentNode;
    if (!parent.isValid())
    {
        parentNode = _rootNode;
    }
    else
    {
        parentNode = static_cast<ElaNavigationNode*>(parent.internalPointer());
    }
    ElaNavigationNode* childNode = nullptr;
    if (parentNode->getChildrenNodes().count() > row)
    {
        if (parentNode == _rootNode && !_isMaximalMode)
        {
            childNode = parentNode->getExceptCategoryNodes().at(row);
        }
        else
        {
            childNode = parentNode->getChildrenNodes().at(row);
        }
    }
    if (childNode)
    {
        childNode->setModelIndex(createIndex(row, column, childNode));
        return childNode->getModelIndex();
    }
    return {};
}

int ElaNavigationModel::rowCount(const QModelIndex& parent) const
{
    ElaNavigationNode* parentNode;
    if (parent.column() > 0)
    {
        return 0;
    }
    if (!parent.isValid())
    {
        parentNode = _rootNode;
    }
    else
    {
        parentNode = static_cast<ElaNavigationNode*>(parent.internalPointer());
    }
    if (parentNode == _rootNode && !_isMaximalMode)
    {
        return _rootNode->getExceptCategoryNodes().count();
    }
    return parentNode->getChildrenNodes().count();
};

int ElaNavigationModel::columnCount(const QModelIndex& parent) const
{
    Q_UNUSED(parent)
    return 1;
}

QVariant ElaNavigationModel::data(const QModelIndex& index, int role) const
{
    Q_UNUSED(index)
    Q_UNUSED(role)
    return QVariant();
}

ElaNavigationType::NodeResult ElaNavigationModel::addExpanderNode(const QString& expanderTitle, QString& expanderKey, ElaIconType::IconName awesome)
{
    ElaNavigationNode* node = new ElaNavigationNode(expanderTitle, _rootNode);
    node->setDepth(1);
    node->setIsVisible(true);
    node->setIsExpanderNode(true);
    node->setAwesome(awesome);
    beginInsertRows(QModelIndex(), _rootNode->getChildrenNodes().count(), _rootNode->getChildrenNodes().count());
    _rootNode->appendChildNode(node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    expanderKey = node->getNodeKey();
    return ElaNavigationType::NodeResult::Success;
}

ElaNavigationType::NodeResult ElaNavigationModel::addExpanderNode(const QString& expanderTitle, QString& expanderKey, const QString& targetExpanderKey, ElaIconType::IconName awesome)
{
    if (!_nodesMap.contains(targetExpanderKey))
    {
        return ElaNavigationType::NodeResult::TargetNodeInvalid;
    }
    ElaNavigationNode* parentNode = _nodesMap.value(targetExpanderKey);
    return insertExpanderNode(expanderTitle, expanderKey, targetExpanderKey, parentNode->getChildrenNodes().count(), awesome);
}

ElaNavigationType::NodeResult ElaNavigationModel::insertExpanderNode(const QString& expanderTitle, QString& expanderKey, const QString& targetExpanderKey, int insertIndex, ElaIconType::IconName awesome)
{
    if (!_nodesMap.contains(targetExpanderKey))
    {
        return ElaNavigationType::NodeResult::TargetNodeInvalid;
    }
    ElaNavigationNode* parentNode = _nodesMap.value(targetExpanderKey);
    if (!parentNode->getIsExpanderNode())
    {
        return ElaNavigationType::NodeResult::TargetNodeTypeError;
    }
    if (parentNode->getDepth() > 10)
    {
        return ElaNavigationType::NodeResult::TargetNodeDepthLimit;
    }
    ElaNavigationNode* node = new ElaNavigationNode(expanderTitle, parentNode);
    node->setDepth(parentNode->getDepth() + 1);
    node->setIsExpanderNode(true);
    node->setAwesome(awesome);
    if (parentNode->getIsVisible() && parentNode->getIsExpanded())
    {
        node->setIsVisible(true);
    }
    const int clampedIndex = std::clamp(insertIndex, 0, static_cast<int>(parentNode->getChildrenNodes().count()));
    beginInsertRows(parentNode->getModelIndex(), clampedIndex, clampedIndex);
    parentNode->insertChildNode(clampedIndex, node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    expanderKey = node->getNodeKey();
    return ElaNavigationType::NodeResult::Success;
}

ElaNavigationType::NodeResult ElaNavigationModel::addPageNode(const QString& pageTitle, QString& pageKey, ElaIconType::IconName awesome)
{
    ElaNavigationNode* node = new ElaNavigationNode(pageTitle, _rootNode);
    node->setAwesome(awesome);
    node->setDepth(1);
    node->setIsVisible(true);
    beginInsertRows(QModelIndex(), _rootNode->getChildrenNodes().count(), _rootNode->getChildrenNodes().count());
    _rootNode->appendChildNode(node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    pageKey = node->getNodeKey();
    if (!_pSelectedNode)
    {
        _pSelectedNode = node;
    }
    return ElaNavigationType::NodeResult::Success;
}

ElaNavigationType::NodeResult ElaNavigationModel::addPageNode(const QString& pageTitle, QString& pageKey, const QString& targetExpanderKey, ElaIconType::IconName awesome)
{
    if (!_nodesMap.contains(targetExpanderKey))
    {
        return ElaNavigationType::NodeResult::TargetNodeInvalid;
    }
    ElaNavigationNode* parentNode = _nodesMap.value(targetExpanderKey);
    if (!parentNode->getIsExpanderNode())
    {
        return ElaNavigationType::NodeResult::TargetNodeTypeError;
    }
    if (parentNode->getDepth() > 10)
    {
        return ElaNavigationType::NodeResult::TargetNodeDepthLimit;
    }
    ElaNavigationNode* node = new ElaNavigationNode(pageTitle, parentNode);
    node->setDepth(parentNode->getDepth() + 1);
    node->setAwesome(awesome);
    if (parentNode->getIsVisible() && parentNode->getIsExpanded())
    {
        node->setIsVisible(true);
    }
    beginInsertRows(parentNode->getModelIndex(), parentNode->getChildrenNodes().count(), parentNode->getChildrenNodes().count());
    parentNode->appendChildNode(node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    pageKey = node->getNodeKey();
    if (!_pSelectedNode)
    {
        _pSelectedNode = node;
    }
    return ElaNavigationType::NodeResult::Success;
}

ElaNavigationType::NodeResult ElaNavigationModel::addPageNode(const QString& pageTitle, QString& pageKey, int keyPoints, ElaIconType::IconName awesome)
{
    ElaNavigationNode* node = new ElaNavigationNode(pageTitle, _rootNode);
    node->setAwesome(awesome);
    node->setDepth(1);
    node->setIsVisible(true);
    node->setKeyPoints(keyPoints);
    beginInsertRows(QModelIndex(), _rootNode->getChildrenNodes().count(), _rootNode->getChildrenNodes().count());
    _rootNode->appendChildNode(node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    pageKey = node->getNodeKey();
    if (!_pSelectedNode)
    {
        _pSelectedNode = node;
    }
    return ElaNavigationType::NodeResult::Success;
}

ElaNavigationType::NodeResult ElaNavigationModel::addPageNode(const QString& pageTitle, QString& pageKey, const QString& targetExpanderKey, int keyPoints, ElaIconType::IconName awesome)
{
    if (!_nodesMap.contains(targetExpanderKey))
    {
        return ElaNavigationType::NodeResult::TargetNodeInvalid;
    }
    ElaNavigationNode* parentNode = _nodesMap.value(targetExpanderKey);
    if (!parentNode->getIsExpanderNode())
    {
        return ElaNavigationType::NodeResult::TargetNodeTypeError;
    }
    if (parentNode->getDepth() > 10)
    {
        return ElaNavigationType::NodeResult::TargetNodeDepthLimit;
    }
    ElaNavigationNode* node = new ElaNavigationNode(pageTitle, parentNode);
    node->setDepth(parentNode->getDepth() + 1);
    node->setAwesome(awesome);
    node->setKeyPoints(keyPoints);
    if (parentNode->getIsVisible() && parentNode->getIsExpanded())
    {
        node->setIsVisible(true);
    }
    beginInsertRows(parentNode->getModelIndex(), parentNode->getChildrenNodes().count(), parentNode->getChildrenNodes().count());
    parentNode->appendChildNode(node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    pageKey = node->getNodeKey();
    if (!_pSelectedNode)
    {
        _pSelectedNode = node;
    }
    return ElaNavigationType::NodeResult::Success;
}

ElaNavigationType::NodeResult ElaNavigationModel::addCategoryNode(const QString& categoryTitle, QString& categoryKey)
{
    ElaNavigationNode* node = new ElaNavigationNode(categoryTitle, _rootNode);
    node->setDepth(1);
    node->setIsVisible(true);
    node->setIsCategoryNode(true);
    beginInsertRows(QModelIndex(), _rootNode->getChildrenNodes().count(), _rootNode->getChildrenNodes().count());
    _rootNode->appendChildNode(node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    categoryKey = node->getNodeKey();
    return ElaNavigationType::NodeResult::Success;
}

ElaNavigationType::NodeResult ElaNavigationModel::addCategoryNode(const QString& categoryTitle, QString& categoryKey, const QString& targetExpanderKey)
{
    if (!_nodesMap.contains(targetExpanderKey))
    {
        return ElaNavigationType::NodeResult::TargetNodeInvalid;
    }
    ElaNavigationNode* parentNode = _nodesMap.value(targetExpanderKey);
    if (!parentNode->getIsExpanderNode())
    {
        return ElaNavigationType::NodeResult::TargetNodeTypeError;
    }
    if (parentNode->getDepth() > 10)
    {
        return ElaNavigationType::NodeResult::TargetNodeDepthLimit;
    }
    ElaNavigationNode* node = new ElaNavigationNode(categoryTitle, parentNode);
    node->setDepth(parentNode->getDepth() + 1);
    node->setIsCategoryNode(true);
    if (parentNode->getIsVisible() && parentNode->getIsExpanded())
    {
        node->setIsVisible(true);
    }
    beginInsertRows(parentNode->getModelIndex(), parentNode->getChildrenNodes().count(), parentNode->getChildrenNodes().count());
    parentNode->appendChildNode(node);
    _nodesMap.insert(node->getNodeKey(), node);
    endInsertRows();
    categoryKey = node->getNodeKey();
    return ElaNavigationType::NodeResult::Success;
}

QStringList ElaNavigationModel::removeNavigationNode(const QString& nodeKey)
{
    QList<QString> removeKeyList;
    if (!_nodesMap.contains(nodeKey))
    {
        return removeKeyList;
    }
    ElaNavigationNode* node = _nodesMap.value(nodeKey);
    ElaNavigationNode* parentNode = node->getParentNode();
    if (node->getIsExpanderNode())
    {
        QList<ElaNavigationNode*> childNodeList = node->getChildrenNodes();
        for (int i = 0; i < childNodeList.count(); i++)
        {
            ElaNavigationNode* childNode = childNodeList[i];
            QList<QString> childRemoveKeyList = removeNavigationNode(childNode->getNodeKey());
            removeKeyList.append(childRemoveKeyList);
        }
    }
    else
    {
        removeKeyList.append(node->getNodeKey());
    }
    if (_pSelectedNode == node)
    {
        _pSelectedNode = nullptr;
    }
    if (_pSelectedExpandedNode == node)
    {
        _pSelectedExpandedNode = nullptr;
    }
    Q_EMIT nodeAboutToBeRemoved(node);
    _nodesMap.remove(node->getNodeKey());
    int removeRow = parentNode->getChildrenNodes().indexOf(node);
    beginRemoveRows(parentNode->getModelIndex(), removeRow, removeRow);
    parentNode->removeChildNode(node);
    endRemoveRows();
    node->deleteLater();
    return removeKeyList;
}

bool ElaNavigationModel::movePageNode(const QString& nodeKey, int targetIndex, int* outFromIndex, int* outToIndex)
{
    return moveNode(nodeKey, QString(), targetIndex, nullptr, nullptr, outFromIndex, outToIndex);
}

bool ElaNavigationModel::moveNode(const QString& nodeKey, const QString& targetParentKey, int targetIndex, QString* outFromParentKey, QString* outToParentKey, int* outFromIndex, int* outToIndex)
{
    if (!_nodesMap.contains(nodeKey))
    {
        return false;
    }
    ElaNavigationNode* node = _nodesMap.value(nodeKey);
    if (!node || node->getIsRootNode() || node->getIsCategoryNode())
    {
        return false;
    }
    ElaNavigationNode* sourceParent = node->getParentNode();
    if (!sourceParent || !sourceParent->getIsExpanderNode() || sourceParent->getIsRootNode())
    {
        return false;
    }
    ElaNavigationNode* destParent = targetParentKey.isEmpty() ? sourceParent : _nodesMap.value(targetParentKey, nullptr);
    if (!destParent || !destParent->getIsExpanderNode() || destParent->getIsRootNode())
    {
        return false;
    }
    if (node == destParent || node->getIsChildNode(destParent))
    {
        return false;
    }
    // Nested expanders (categories) may only reorder within their own parent, never nest into another expander.
    if (node->getIsExpanderNode() && destParent != sourceParent)
    {
        return false;
    }
    const int fromIndex = sourceParent->getChildrenNodes().indexOf(node);
    if (fromIndex < 0)
    {
        return false;
    }
    if (destParent == sourceParent)
    {
        const int count = sourceParent->getChildrenNodes().count();
        if (count <= 1)
        {
            return false;
        }
        targetIndex = std::clamp(targetIndex, 0, count - 1);
        if (fromIndex == targetIndex)
        {
            return false;
        }
        const int destRow = targetIndex > fromIndex ? targetIndex + 1 : targetIndex;
        beginMoveRows(sourceParent->getModelIndex(), fromIndex, fromIndex, destParent->getModelIndex(), destRow);
        sourceParent->moveChildNode(fromIndex, targetIndex);
        endMoveRows();
    }
    else
    {
        const int destCount = destParent->getChildrenNodes().count();
        targetIndex = std::clamp(targetIndex, 0, destCount);
        beginMoveRows(sourceParent->getModelIndex(), fromIndex, fromIndex, destParent->getModelIndex(), targetIndex);
        sourceParent->removeChildNode(node);
        node->setParentNode(destParent);
        destParent->insertChildNode(targetIndex, node);
        node->setDepth(destParent->getDepth() + 1);
        node->setIsVisible(destParent->getIsVisible() && destParent->getIsExpanded());
        endMoveRows();
    }
    if (outFromParentKey)
    {
        *outFromParentKey = sourceParent->getNodeKey();
    }
    if (outToParentKey)
    {
        *outToParentKey = destParent->getNodeKey();
    }
    if (outFromIndex)
    {
        *outFromIndex = fromIndex;
    }
    if (outToIndex)
    {
        *outToIndex = targetIndex;
    }
    return true;
}

bool ElaNavigationModel::hasAnyRunningNode() const
{
    for (ElaNavigationNode* node: _nodesMap)
    {
        if (node && node->getIsRunning())
        {
            return true;
        }
    }
    return false;
}

ElaNavigationNode* ElaNavigationModel::getNavigationNode(const QString& nodeKey) const
{
    if (_nodesMap.contains(nodeKey))
    {
        return _nodesMap.value(nodeKey);
    }
    return nullptr;
}

QList<ElaNavigationNode*> ElaNavigationModel::getRootExpanderNodes() const
{
    QList<ElaNavigationNode*> expandedNodeList;
    for (auto node: _rootNode->getChildrenNodes())
    {
        if (node->getIsExpanderNode())
        {
            expandedNodeList.append(node);
        }
    }
    return expandedNodeList;
}

QList<ElaNavigationNode*> ElaNavigationModel::getRootExpandedNodes() const
{
    QList<ElaNavigationNode*> expandedNodeList;
    for (auto node: _rootNode->getChildrenNodes())
    {
        if (node->getIsExpanderNode() && node->getIsExpanded())
        {
            expandedNodeList.append(node);
        }
    }
    return expandedNodeList;
}

QList<ElaNavigationNode*> ElaNavigationModel::getRootCategoryNodes() const
{
    QList<ElaNavigationNode*> categoryNodeList;
    for (auto node: _rootNode->getChildrenNodes())
    {
        if (node->getIsCategoryNode())
        {
            categoryNodeList.append(node);
        }
    }
    return categoryNodeList;
}
