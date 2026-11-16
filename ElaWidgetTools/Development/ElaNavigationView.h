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
class ElaNavigationView : public QTreeView
{
    Q_OBJECT
    ELA_VARIABLE(const ElaNavigationBarPrivate*, NavigationBarPrivate)
public:
    explicit ElaNavigationView(QWidget* parent = nullptr);
    ~ElaNavigationView() override;
    void navigationNodeStateChange(const QVariantMap& data);
    void setSpinnerActive(bool active);

    Q_SLOT void onCustomContextMenuRequested(const QPoint& pos);
Q_SIGNALS:
    Q_SIGNAL void navigationClicked(const QModelIndex& index);
    Q_SIGNAL void navigationOpenNewWindow(QString nodeKey);
    Q_SIGNAL void navigationNodeReorderRequested(QString nodeKey, int targetIndex);
    Q_SIGNAL void navigationNodeContextMenuRequested(QString nodeKey, QPoint globalPos);

protected:
    virtual void mousePressEvent(QMouseEvent* event) override;
    virtual void mouseMoveEvent(QMouseEvent* event) override;
    virtual void mouseDoubleClickEvent(QMouseEvent* event) override;
    virtual void mouseReleaseEvent(QMouseEvent* event) override;
    virtual bool eventFilter(QObject* watched, QEvent* event) override;

private:
    ElaNavigationStyle* _navigationStyle{nullptr};
    ElaToolTip* _compactToolTip{nullptr};
    QPoint _pressPos;
    ElaNavigationNode* _dragCandidateNode{nullptr};
    bool _isDraggingNode{false};
    int _dragInsertSlot{-1};
    void _doCompactToolTip();
};

#endif // ELAWORKSPACE_ELAWIDGETTOOLS_DEVELOPERCOMPONENTS_ELANAVIGATIONVIEW_H_

