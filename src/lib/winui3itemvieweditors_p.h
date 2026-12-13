// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include <winui3style/winui3global.h>

#include <QHash>
#include <QMetaObject>
#include <QObject>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QRect>

class QAbstractItemModel;
class QAbstractItemView;
class QWidget;

namespace WinUI3::Private {

// Tracks live item-view editors by model index so painting a normal cell is
// O(1) in the number of open editors. Geometry is deliberately not cached:
// scrolling and layout changes remain correct without extra signal traffic.
// Lifetime: the tracker is a QObject and the connection context for every
// cleanup connection and the pending index-retry singleShot, so destroying
// the tracker first disconnects/cancels everything (no raw-this functors
// outliving the tracker on an external context).
class WINUI3STYLE_EXPORT ItemViewEditorTracker final : public QObject
{
    Q_OBJECT
public:
    explicit ItemViewEditorTracker(QObject *parent = nullptr);

    void track(QAbstractItemView *view, QWidget *editor);
    void untrackEditor(QWidget *editor, bool clearProperty = true);
    void untrackView(QAbstractItemView *view, bool clearProperties = true);
    bool overlaps(const QAbstractItemView *view, const QModelIndex &index, const QRect &itemRect);

private:
    struct Owner
    {
        QPointer<QAbstractItemView> view;
        QPersistentModelIndex index;
        QMetaObject::Connection destroyedConnection;
    };

    struct ViewState
    {
        QPointer<QAbstractItemModel> model;
        QHash<QPersistentModelIndex, QPointer<QWidget>> editors;
        QMetaObject::Connection aboutToResetConnection;
        QMetaObject::Connection resetConnection;
        QMetaObject::Connection modelDestroyedConnection;
        QMetaObject::Connection viewDestroyedConnection;
    };

    void ensureView(QAbstractItemView *view);
    void clearEditors(QAbstractItemView *view, bool clearProperties);
    void connectModel(QAbstractItemView *view, ViewState &state, QAbstractItemModel *model);
    void reindexMarkedEditors(QAbstractItemView *view);
    void trackOnce(QAbstractItemView *view, QWidget *editor, bool allowRetry);
    QPersistentModelIndex editorIndex(const QAbstractItemView *view, const QWidget *editor) const;

    QHash<QAbstractItemView *, ViewState> m_views;
    QHash<QWidget *, Owner> m_owners;
};

} // namespace WinUI3::Private
