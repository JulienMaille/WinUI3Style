// SPDX-License-Identifier: LGPL-2.1-or-later
#include "winui3itemvieweditors_p.h"

#include "winui3style_properties_p.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QTimer>
#include <QWidget>

namespace WinUI3::Private {

ItemViewEditorTracker::ItemViewEditorTracker(QObject *parent) : QObject(parent) { }

QPersistentModelIndex ItemViewEditorTracker::editorIndex(const QAbstractItemView *view,
                                                         const QWidget *editor) const
{
    if (!view || !view->viewport() || !view->model() || !editor)
        return {};
    const QRect geometry(editor->mapTo(view->viewport(), QPoint()), editor->size());
    // The leading edge identifies the owning cell more reliably than the
    // centre for custom delegates whose editor deliberately spans neighbours.
    QModelIndex index = view->indexAt(geometry.topLeft() + QPoint(1, 1));
    if (!index.isValid()) {
        const QPoint candidates[] = { geometry.center(), geometry.topLeft(), geometry.topRight(),
                                      geometry.bottomLeft(), geometry.bottomRight() };
        for (const QPoint &point : candidates) {
            index = view->indexAt(point);
            if (index.isValid())
                break;
        }
    }
    return QPersistentModelIndex(index);
}

void ItemViewEditorTracker::connectModel(QAbstractItemView *view, ViewState &state,
                                         QAbstractItemModel *model)
{
    state.model = model;
    if (!model)
        return;
    const QPointer<QAbstractItemView> guardedView(view);
    state.aboutToResetConnection = QObject::connect(model, &QAbstractItemModel::modelAboutToBeReset,
                                                    this, [this, guardedView] {
                                                        if (guardedView)
                                                            clearEditors(guardedView, false);
                                                    });
    state.resetConnection =
            QObject::connect(model, &QAbstractItemModel::modelReset, this, [this, guardedView] {
                if (!guardedView)
                    return;
                reindexMarkedEditors(guardedView);
                if (guardedView->viewport())
                    guardedView->viewport()->update();
            });
    state.modelDestroyedConnection =
            QObject::connect(model, &QObject::destroyed, this, [this, guardedView] {
                if (guardedView)
                    clearEditors(guardedView, true);
            });
}

void ItemViewEditorTracker::ensureView(QAbstractItemView *view)
{
    if (!view)
        return;
    auto it = m_views.find(view);
    if (it == m_views.end()) {
        ViewState state;
        state.viewDestroyedConnection = QObject::connect(
                view, &QObject::destroyed, this, [this, view] { untrackView(view, false); });
        it = m_views.insert(view, state);
        connectModel(view, it.value(), view->model());
        return;
    }
    if (it->model.data() == view->model())
        return;

    clearEditors(view, true);
    it = m_views.find(view);
    if (it == m_views.end())
        return;
    QObject::disconnect(it->aboutToResetConnection);
    QObject::disconnect(it->resetConnection);
    QObject::disconnect(it->modelDestroyedConnection);
    connectModel(view, it.value(), view->model());
}

void ItemViewEditorTracker::track(QAbstractItemView *view, QWidget *editor)
{
    trackOnce(view, editor, true);
}

void ItemViewEditorTracker::trackOnce(QAbstractItemView *view, QWidget *editor, bool allowRetry)
{
    if (!view || !editor || !view->viewport() || editor->parentWidget() != view->viewport())
        return;
    editor->setProperty(itemViewEditorProperty, true);
    ensureView(view);
    const QPersistentModelIndex index = editorIndex(view, editor);
    if (!index.isValid() && allowRetry) {
        const QPointer<QAbstractItemView> guardedView(view);
        const QPointer<QWidget> guardedEditor(editor);
        QTimer::singleShot(0, this, [this, guardedView, guardedEditor] {
            if (guardedView && guardedEditor)
                trackOnce(guardedView, guardedEditor, false);
        });
        return;
    }
    if (!index.isValid())
        return;

    if (const auto owner = m_owners.constFind(editor);
        owner != m_owners.constEnd() && owner->view == view && owner->index == index) {
        return;
    }
    untrackEditor(editor, false);
    auto viewIt = m_views.find(view);
    if (viewIt == m_views.end())
        return;
    if (QWidget *previous = viewIt->editors.value(index).data(); previous && previous != editor)
        untrackEditor(previous, true);
    viewIt = m_views.find(view);
    if (viewIt == m_views.end())
        return;
    viewIt->editors.insert(index, editor);
    Owner owner{ view, index, {} };
    owner.destroyedConnection = QObject::connect(editor, &QObject::destroyed, this,
                                                 [this, editor] { untrackEditor(editor, false); });
    m_owners.insert(editor, owner);
}

void ItemViewEditorTracker::untrackEditor(QWidget *editor, bool clearProperty)
{
    if (!editor)
        return;
    const auto ownerIt = m_owners.find(editor);
    if (ownerIt != m_owners.end()) {
        const Owner owner = ownerIt.value();
        m_owners.erase(ownerIt);
        QObject::disconnect(owner.destroyedConnection);
        if (owner.view) {
            auto viewIt = m_views.find(owner.view);
            if (viewIt != m_views.end() && viewIt->editors.value(owner.index).data() == editor)
                viewIt->editors.remove(owner.index);
        }
    }
    if (clearProperty)
        editor->setProperty(itemViewEditorProperty, {});
}

void ItemViewEditorTracker::clearEditors(QAbstractItemView *view, bool clearProperties)
{
    auto viewIt = m_views.find(view);
    if (viewIt == m_views.end())
        return;
    const auto editors = viewIt->editors;
    viewIt->editors.clear();
    for (const QPointer<QWidget> &guarded : editors) {
        QWidget *editor = guarded.data();
        if (!editor)
            continue;
        const auto ownerIt = m_owners.find(editor);
        if (ownerIt != m_owners.end()) {
            QObject::disconnect(ownerIt->destroyedConnection);
            m_owners.erase(ownerIt);
        }
        if (clearProperties)
            editor->setProperty(itemViewEditorProperty, {});
    }
}

void ItemViewEditorTracker::reindexMarkedEditors(QAbstractItemView *view)
{
    if (!view || !view->viewport())
        return;
    const auto children =
            view->viewport()->findChildren<QWidget *>(QString{}, Qt::FindDirectChildrenOnly);
    for (QWidget *child : children) {
        if (child->property(itemViewEditorProperty).toBool())
            track(view, child);
    }
}

void ItemViewEditorTracker::untrackView(QAbstractItemView *view, bool clearProperties)
{
    if (!view)
        return;
    clearEditors(view, clearProperties);
    const auto it = m_views.find(view);
    if (it == m_views.end())
        return;
    QObject::disconnect(it->aboutToResetConnection);
    QObject::disconnect(it->resetConnection);
    QObject::disconnect(it->modelDestroyedConnection);
    QObject::disconnect(it->viewDestroyedConnection);
    m_views.erase(it);
}

bool ItemViewEditorTracker::overlaps(const QAbstractItemView *view, const QModelIndex &index,
                                     const QRect &itemRect)
{
    if (!view || !view->viewport() || !index.isValid())
        return false;
    auto *mutableView = const_cast<QAbstractItemView *>(view);
    ensureView(mutableView);
    const auto viewIt = m_views.constFind(mutableView);
    if (viewIt == m_views.constEnd() || viewIt->editors.isEmpty())
        return false;
    QWidget *editor = viewIt->editors.value(QPersistentModelIndex(index)).data();
    if (!editor || !editor->isVisible() || !editor->property(itemViewEditorProperty).toBool())
        return false;
    const QRect editorRect(editor->mapTo(view->viewport(), QPoint()), editor->size());
    return editorRect.intersects(itemRect);
}

} // namespace WinUI3::Private
