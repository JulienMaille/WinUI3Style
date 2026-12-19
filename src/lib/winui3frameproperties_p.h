// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include <winui3style/winui3global.h>

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QVariant>

#include <list>

class QObject;

namespace WinUI3::Private {

// A small, private store for transient per-widget frame state.
//
// Qt dynamic properties are deliberately not used here.  The registry owns
// only QVariant values and weakly associates them with QObject addresses;
// entries are removed when the object emits destroyed().  The store is
// bounded so a caller that continually creates objects or property names
// cannot make it grow without limit.
//
// All access is GUI-thread-only.  This is intentional: the registry is read
// from widget paint paths, so it has no mutex.  Callers must not use it from a
// worker thread; debug builds assert this contract and release builds reject
// off-thread accesses without touching the shared state.
//
// Keys are normally GUI-thread widgets. A worker-affinity key is tolerated
// (a pinned test performs a GUI-thread set() on one to exercise deferred
// cleanup), but its destroyed() fires off-thread, so the handler below
// defers the shared-hash removal to the GUI thread via a queued invocation
// on the application object. No mutex is added: all hash mutation stays on
// the GUI thread by construction.
//
// Raw QObject* keys: the registry stores no owning reference, so callers
// must never retain or dereference a key after its destruction. value()
// with a dangling pointer is undefined; lookups after destroyed() simply
// miss because the entry is removed by the destroyed() handler, which is
// disconnected robustly on explicit clearObject()/removeObject().
class WINUI3STYLE_EXPORT FramePropertyRegistry final
{
public:
    static FramePropertyRegistry &instance();

    // value(): the key must be a live QObject owned by the caller; never
    // pass a pointer after its destruction (the entry is removed on
    // destroyed(), so a dangling key is undefined behavior, not a lookup).
    QVariant value(const QObject *object, const QByteArray &name) const;
    QVariant value(const QObject *object, const char *staticName) const;
    qreal real(const QObject *object, const QByteArray &name, qreal fallback = 0.0) const;
    qreal real(const QObject *object, const char *staticName, qreal fallback = 0.0) const;

    // set(): the destroyed() handler is (re)connected here and
    // disconnected on explicit removal. clearObject() disconnects it.
    void set(QObject *object, const QByteArray &name, const QVariant &value);
    void clear(QObject *object, const QByteArray &name);
    void clearObject(QObject *object);

private:
    struct ObjectState
    {
        QPointer<QObject> object;
        quint64 generation = 0;
        QHash<QByteArray, QVariant> values;
        QList<QByteArray> insertionOrder;
        QMetaObject::Connection destroyedConnection;
        // Position in m_objectInsertionOrder for O(1) recency refresh:
        // access splices the entry to the back, so eviction drops the
        // least-recently-used object instead of the oldest-inserted one.
        std::list<QObject *>::iterator orderIt;
    };

    FramePropertyRegistry() = default;
    FramePropertyRegistry(const FramePropertyRegistry &) = delete;
    FramePropertyRegistry &operator=(const FramePropertyRegistry &) = delete;
    FramePropertyRegistry(FramePropertyRegistry &&) = delete;
    FramePropertyRegistry &operator=(FramePropertyRegistry &&) = delete;

    ObjectState *ensureObject(QObject *object);
    void removeObject(QObject *object, bool disconnectDestroyedSignal);
    void trimObject(ObjectState *state);

    // These limits are intentionally conservative.  Frame state consists of
    // a handful of scalar values in normal use, while the limits keep both
    // memory use and cleanup work bounded under hostile/churn-heavy input.
    static constexpr qsizetype MaxObjects = 2048;
    static constexpr qsizetype MaxPropertiesPerObject = 64;

    QHash<QObject *, ObjectState> m_objects;
    quint64 m_nextGeneration = 0;
    // Mutable: const value() reads refresh recency (see ensureObject()).
    mutable std::list<QObject *> m_objectInsertionOrder;
};

inline FramePropertyRegistry &framePropertyRegistry()
{
    return FramePropertyRegistry::instance();
}

} // namespace WinUI3::Private
