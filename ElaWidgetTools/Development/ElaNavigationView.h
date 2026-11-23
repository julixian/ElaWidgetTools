#ifndef ELAWORKSPACE_ELAWIDGETTOOLS_DEVELOPERCOMPONENTS_ELANAVIGATIONVIEW_H_
#define ELAWORKSPACE_ELAWIDGETTOOLS_DEVELOPERCOMPONENTS_ELANAVIGATIONVIEW_H_

#include "ElaNavigationBarPrivate.h"
#include "ElaPropertyMacro.h"
#include "ElaWidgetToolsDef.h"
#include <QObject>
#include <QTreeView>
class ElaScrollBar;
class ElaNavigationNode;
class ElaNavigationStyle;
class ElaToolTip;
class QTimer;
class QKeyEvent;
class ElaNavigationView : public QTreeView
{
    Q_OBJECT
    ELA_VARIABLE(const ElaNavigationBarPrivate*, NavigationBarPrivate)
public:
    explicit ElaNavigationView(QWidget* parent = nullptr);
    ~ElaNavigationView() override;
    void navigationNodeStateChange(const QVariantMap& data);
    void setSpinnerActive(bool active);
    void clearNodeReferences(ElaNavigationNode* node);

    Q_SLOT void onCustomContextMenuRequested(const QPoint& pos);
Q_SIGNALS:
    Q_SIGNAL void navigationClicked(const QModelIndex& index);
    Q_SIGNAL void navigationOpenNewWindow(QString nodeKey);
    Q_SIGNAL void navigationNodeReorderRequested(QString nodeKey, int targetIndex);
    Q_SIGNAL void navigationNodeReparentRequested(QString nodeKey, QString targetParentKey, int targetIndex, bool expandTargetParent);
    Q_SIGNAL void navigationNodeContextMenuRequested(QString nodeKey, QPoint globalPos);

protected:
    virtual void mousePressEvent(QMouseEvent* event) override;
    virtual void mouseMoveEvent(QMouseEvent* event) override;
    virtual void mouseDoubleClickEvent(QMouseEvent* event) override;
    virtual void mouseReleaseEvent(QMouseEvent* event) override;
    virtual void keyPressEvent(QKeyEvent* event) override;
    virtual void paintEvent(QPaintEvent* event) override;
    virtual bool eventFilter(QObject* watched, QEvent* event) override;

private:
    ElaNavigationStyle* _navigationStyle{nullptr};
    ElaToolTip* _compactToolTip{nullptr};
    QPoint _pressPos;
    ElaNavigationNode* _dragCandidateNode{nullptr};
    bool _isDraggingNode{false};
    ElaNavigationNode* _dropTargetParent{nullptr};
    int _dropInsertSlot{-1};
    ElaNavigationNode* _dropIntoNode{nullptr};
    QTimer* _dragAutoScrollTimer{nullptr};
    void _doCompactToolTip();
    void _cancelDrag();
    ElaNavigationNode* _findCrossContainerDragRoot(ElaNavigationNode* node) const;
    ElaNavigationNode* _lastVisibleDescendant(ElaNavigationNode* node) const;
    int _expanderChildCount(ElaNavigationNode* parent) const;
    void _updateDragTarget(const QPoint& pos);
};

#endif // ELAWORKSPACE_ELAWIDGETTOOLS_DEVELOPERCOMPONENTS_ELANAVIGATIONVIEW_H_

