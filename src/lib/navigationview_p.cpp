// SPDX-License-Identifier: LGPL-2.1-or-later
#include "navigationview_p.h"

#include "winui3paint_p.h"
#include "winui3frameproperties_p.h"
#include "winui3density_p.h"
#include "winui3helpers_p.h"
#include "winui3style_properties_p.h"
#include "winui3surfaces_p.h"
#include "winui3tokens_p.h"

#include <winui3style/winui3icons.h>
#include <winui3style/winui3style.h>

#include <QAbstractItemDelegate>
#include <QAbstractItemView>
#include <QFrame>
#include <QItemSelectionModel>
#include <QPainter>
#include <QPointer>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QVariantAnimation>

namespace WinUI3::NavigationPrivate {
namespace {

using namespace WinUI3::PaintPrivate;
using WinUI3::Private::keyboardFocusVisible;
using WinUI3::Private::progress;

constexpr auto navigationIndicatorProperty = "_winui_navigation_indicator_y";
constexpr auto navigationDelegateProperty = "_winui_navigation_delegate";
constexpr auto navigationOriginalDelegateProperty = "_winui_navigation_original_delegate";
// Marks the delegate installed by this style so destruction recovery can
// leave an application-owned replacement alone.
constexpr auto navigationOwnedDelegateProperty = "_winui_navigation_owned_delegate";
constexpr auto navigationStateProperty = "_winui_navigation_state";
constexpr auto originalMouseTrackingProperty = "_winui_original_mouse_tracking";

bool animationsAllowed()
{
    return Style::animationsAllowed();
}

const QEasingCurve &fluentCurve()
{
    static const QEasingCurve curve = [] {
        QEasingCurve result(QEasingCurve::BezierSpline);
        result.addCubicBezierSegment(QPointF(0.0, 0.0), QPointF(0.0, 1.0), QPointF(1.0, 1.0));
        return result;
    }();
    return curve;
}

class NavigationItemDelegate final : public QStyledItemDelegate
{
public:
    explicit NavigationItemDelegate(QAbstractItemView *view, QAbstractItemDelegate *original)
        : QStyledItemDelegate(view), m_view(view), m_original(original), m_indicatorAnimation(this)
    {
        if (original) {
            connect(original, &QAbstractItemDelegate::commitData, this,
                    &QAbstractItemDelegate::commitData);
            connect(original, &QAbstractItemDelegate::closeEditor, this,
                    &QAbstractItemDelegate::closeEditor);
        }
        QObject::connect(&m_indicatorAnimation, &QVariantAnimation::valueChanged, this,
                         [this](const QVariant &value) {
                             m_indicatorY = value.toReal();
                             if (!m_view)
                                 return;
                             // The viewport can be torn down while an
                             // indicator animation is still running (window
                             // close / view destructor, Finding B).
                             QWidget *viewport = m_view->viewport();
                             if (!viewport)
                                 return;
                             WinUI3::Private::framePropertyRegistry().set(
                                     viewport, navigationIndicatorProperty, m_indicatorY);
                             viewport->update();
                         });
        attachSelectionModel();
        // Custom views may return null scrollbars; guard them (Finding B).
        if (QScrollBar *vertical = view->verticalScrollBar()) {
            m_verticalConnection = QObject::connect(vertical, &QScrollBar::valueChanged, this,
                                                    [this] { syncIndicatorToViewport(); });
        }
        if (QScrollBar *horizontal = view->horizontalScrollBar()) {
            m_horizontalConnection = QObject::connect(horizontal, &QScrollBar::valueChanged, this,
                                                      [this] { syncIndicatorToViewport(); });
        }
    }

    ~NavigationItemDelegate() override { shutdown(false); }
    QAbstractItemDelegate *originalDelegate() const { return m_original.data(); }

    bool eventFilter(QObject *editor, QEvent *event) override
    {
        return m_original ? static_cast<QObject *>(m_original.data())->eventFilter(editor, event)
                          : QStyledItemDelegate::eventFilter(editor, event);
    }

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override
    {
        return m_original ? m_original->createEditor(parent, option, index)
                          : QStyledItemDelegate::createEditor(parent, option, index);
    }

    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        if (m_original)
            m_original->setEditorData(editor, index);
        else
            QStyledItemDelegate::setEditorData(editor, index);
    }

    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override
    {
        if (m_original)
            m_original->setModelData(editor, model, index);
        else
            QStyledItemDelegate::setModelData(editor, model, index);
    }

    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override
    {
        if (m_original)
            m_original->updateEditorGeometry(editor, option, index);
        else
            QStyledItemDelegate::updateEditorGeometry(editor, option, index);
    }

    void destroyEditor(QWidget *editor, const QModelIndex &index) const override
    {
        if (m_original)
            m_original->destroyEditor(editor, index);
        else
            QStyledItemDelegate::destroyEditor(editor, index);
    }

    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override
    {
        return m_original ? m_original->editorEvent(event, model, option, index)
                          : QStyledItemDelegate::editorEvent(event, model, option, index);
    }

    bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option,
                   const QModelIndex &index) override
    {
        return m_original ? m_original->helpEvent(event, view, option, index)
                          : QStyledItemDelegate::helpEvent(event, view, option, index);
    }

    void shutdown(bool clearViewport = true)
    {
        if (m_shutdown)
            return;
        m_shutdown = true;
        m_indicatorAnimation.stop();
        QObject::disconnect(m_selectionConnection);
        QObject::disconnect(m_verticalConnection);
        QObject::disconnect(m_horizontalConnection);
        m_selectionConnection = {};
        m_verticalConnection = {};
        m_horizontalConnection = {};
        // Finding B: the viewport may already be torn down when shutdown
        // runs from the delegate destructor or a mid-animation close.
        if (clearViewport && m_view) {
            if (QWidget *viewport = m_view->viewport()) {
                WinUI3::Private::framePropertyRegistry().clear(viewport,
                                                               navigationIndicatorProperty);
                viewport->update();
            }
        }
        m_selectionModel.clear();
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        // Layout-time (never paint-time) re-attachment point. The view
        // exposes no selectionModelChanged signal, so a model or
        // selection-model swap after construction is picked up here and on
        // scroll (Finding D). Connecting signals here schedules no paint;
        // paint() itself must stay side-effect free.
        const_cast<NavigationItemDelegate *>(this)->attachSelectionModel();
        return { 220, Private::densityMetricsFor(m_view).navigationItemHeight };
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        // Paint stays side-effect free (Finding D): selection-model and
        // scrollbar wiring happens in sizeHint() before any paint, and
        // indicator changes arrive through those connections (plus the
        // read-only launch seed below, which performs no registry,
        // signal, or update calls).
        if (m_shutdown)
            return;
        const auto t = Private::tokens(option.palette);
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;
        const qreal press = progress(option.widget, "_winui_press_progress",
                                     option.state & QStyle::State_Sunken ? 1.0 : 0.0);
        // A transparent NavigationView is composited over the window backdrop.
        // QAbstractItemView does not erase transparent rows before asking the
        // delegate to repaint them, so the previous selection fill/indicator
        // otherwise remains in the backing store after currentRow changes.
        // Clear this row's pixels with Source composition before rebuilding it.
        // In-card samples keep the card's veiled fill (never transparentized
        // by prepareNavigationSurface): a Source-clear there would punch the
        // card tone to alpha 0, so skip the erase inside an opaque card.
        if (m_view && !Private::insideOpaqueCard(m_view)
            && m_view->palette().color(QPalette::Base).alpha() == 0)
            Private::eraseForBackdrop(painter, m_view, option.rect);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QColor restFill = selected ? t.subtleHover : Qt::transparent;
        const QColor hoverFill = selected ? t.subtlePressed : t.subtleHover;
        const QColor pressedFill = selected ? t.subtleHover : t.subtlePressed;
        QColor fill = restFill;
        if (hovered)
            fill = Private::mix(fill, hoverFill, 1.0 - press);
        fill = Private::mix(fill, pressedFill, press);
        if (fill.alpha() > 0)
            roundedRect(painter, QRectF(option.rect).adjusted(2, 2, -2, -2), fill, Qt::transparent,
                        Private::ControlRadius);
        const QIcon itemIcon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        if (!itemIcon.isNull()) {
            const QRect logicalIcon(option.rect.left() + 14, option.rect.center().y() - 8, 16, 16);
            paintThemedIcon(painter, itemIcon,
                            QStyle::visualRect(option.direction, option.rect, logicalIcon),
                            Qt::AlignCenter,
                            option.state & QStyle::State_Enabled ? t.textPrimary : t.textDisabled,
                            option.state & QStyle::State_Enabled ? QIcon::Normal : QIcon::Disabled);
        }
        painter->setPen(option.state & QStyle::State_Enabled ? t.textPrimary : t.textDisabled);
        // WinUI's IconCollapsed state narrows IconColumn to 8 px; preserve
        // the mapped content inset and RTL mirroring at both sites.
        const int textInset = itemIcon.isNull() ? 18 : 42;
        const QRect textRect = QStyle::visualRect(option.direction, option.rect,
                                                  option.rect.adjusted(textInset, 0, -12, 0));
        painter->drawText(
                textRect,
                QStyle::visualAlignment(option.direction, Qt::AlignLeft | Qt::AlignVCenter),
                option.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight,
                                              textRect.width()));
        // The launch target may not be scrolled into view yet: seed a
        // local copy from the current index without touching member
        // state or issuing registry, signal, or update calls (Finding D).
        qreal indicatorY = m_indicatorY;
        if (m_view && indicatorY < 0.0 && m_view->currentIndex().isValid())
            indicatorY = m_view->visualRect(m_view->currentIndex()).top();
        if (indicatorY >= 0.0) {
            const qreal indicatorX = option.direction == Qt::RightToLeft ? option.rect.right() - 5.0
                                                                         : option.rect.left() + 2.0;
            const int rowHeight = Private::densityMetricsFor(m_view).navigationItemHeight;
            const QRectF indicator(indicatorX, indicatorY + (rowHeight - 16.0) / 2.0, 3.0, 16.0);
            if (indicator.intersects(option.rect))
                roundedRect(painter, indicator, t.selectionAccent, Qt::transparent, 1.5);
        }
        if ((option.state & QStyle::State_HasFocus) && keyboardFocusVisible(m_view))
            paintFocusRing(painter, option.rect, t.focusOuter, t.focusInner, 3, 5, 4, 3);
        painter->restore();
    }

private:
    void attachSelectionModel()
    {
        if (m_shutdown || !m_view || m_selectionModel == m_view->selectionModel())
            return;
        QObject::disconnect(m_selectionConnection);
        m_selectionModel = m_view->selectionModel();
        if (!m_selectionModel)
            return;
        m_selectionConnection = QObject::connect(
                m_selectionModel, &QItemSelectionModel::currentChanged, this,
                [this](const QModelIndex &current) { setIndicatorTarget(current, true); });
        setIndicatorTarget(m_selectionModel->currentIndex(), false);
    }

    void setIndicatorTarget(const QModelIndex &current, bool animate)
    {
        if (m_shutdown || !m_view)
            return;
        // Finding B: the viewport can be mid-destruction while selection
        // or scroll callbacks run. Resolve it once and bail out cleanly.
        QWidget *viewport = m_view->viewport();
        if (!viewport)
            return;
        if (!current.isValid()) {
            m_indicatorAnimation.stop();
            m_indicatorY = -1.0;
            WinUI3::Private::framePropertyRegistry().clear(viewport, navigationIndicatorProperty);
            viewport->update();
            return;
        }
        const qreal target = m_view->visualRect(current).top();
        if (m_indicatorY < 0.0 || !animate || !animationsAllowed()) {
            m_indicatorAnimation.stop();
            m_indicatorY = target;
            WinUI3::Private::framePropertyRegistry().set(viewport, navigationIndicatorProperty,
                                                         m_indicatorY);
            viewport->update();
            return;
        }
        m_indicatorAnimation.stop();
        m_indicatorAnimation.setStartValue(m_indicatorY);
        m_indicatorAnimation.setEndValue(target);
        m_indicatorAnimation.setDuration(Private::NormalDuration);
        m_indicatorAnimation.setEasingCurve(fluentCurve());
        m_indicatorAnimation.start();
    }

    void syncIndicatorToViewport()
    {
        attachSelectionModel();
        if (m_selectionModel)
            setIndicatorTarget(m_selectionModel->currentIndex(), false);
    }

    QPointer<QAbstractItemView> m_view;
    QPointer<QItemSelectionModel> m_selectionModel;
    QPointer<QAbstractItemDelegate> m_original;
    QMetaObject::Connection m_selectionConnection, m_verticalConnection, m_horizontalConnection;
    qreal m_indicatorY = -1.0;
    QVariantAnimation m_indicatorAnimation;
    bool m_shutdown = false;
};

class NavigationViewState final : public QObject
{
public:
    explicit NavigationViewState(QAbstractItemView *view) : QObject(view)
    {
        setObjectName(QString::fromLatin1(navigationStateProperty));
    }
    QPointer<NavigationItemDelegate> delegate;
    QPointer<QAbstractItemDelegate> original;
    // Bumped on every install/retire. destroyed() handlers from a retired
    // installation must not mutate the state of its replacement. A QPointer is
    // still non-null inside QObject::destroyed() handlers (it only clears once
    // ~QObject finishes), so this generation is the only reliable identity
    // left at that point.
    quint64 installation = 0;
    // The surface snapshot (pre-material palette, explicit flags, autofill
    // and backdrop attributes) lives in the shared backdrop-surface keys
    // (rememberBackdropSurfaceState), not here: a view armed by both the
    // navigation prepare and the scroll chain keeps one snapshot, so both
    // restores stay idempotent in either order. Only the frame shape has no
    // shared key and stays in this state object.
    QFrame::Shape frameShape = QFrame::NoFrame;
    bool surfaceStateSaved = false;
};

void restoreNavigationSurface(QAbstractItemView *view, NavigationViewState *state);

void prepareNavigationSurface(QAbstractItemView *view, NavigationViewState *state)
{
    if (!view || !view->viewport() || !state)
        return;
    // In-card samples sit on the card's veiled fill, never on the bare
    // material: never transparentize them. Restore a previously saved surface
    // (a no-op when nothing was saved) so a reparented view converges.
    if (Private::insideOpaqueCard(view)) {
        restoreNavigationSurface(view, state);
        return;
    }
    // An explicit surface is an application override (for example a list on
    // an opaque content card).  Only the default NavigationView surface is
    // transparent so a top-level Mica backdrop can show through.
    if (view->property(Style::SurfaceProperty).isValid())
        return;
    const QString backdrop = view->window()
            ? view->window()->property(Style::BackdropProperty).toString()
            : QString();
    const bool translucentBackdrop =
            backdrop.compare(QLatin1String("mica"), Qt::CaseInsensitive) == 0
            || backdrop.compare(QLatin1String("mica-alt"), Qt::CaseInsensitive) == 0
            || backdrop.compare(QLatin1String("micaalt"), Qt::CaseInsensitive) == 0
            || backdrop.compare(QLatin1String("acrylic"), Qt::CaseInsensitive) == 0;
    if (!translucentBackdrop) {
        restoreNavigationSurface(view, state);
        return;
    }
    if (state->surfaceStateSaved)
        return;
    state->frameShape = view->frameShape();
    state->surfaceStateSaved = true;
    // Shared snapshot (first write wins): a later scroll-chain arm of the
    // same view keeps this pre-material state instead of snapshotting the
    // nav-armed palette, so either restore order converges opaque.
    Private::rememberBackdropSurfaceState(view);
    Private::rememberBackdropSurfaceState(view->viewport());

    QPalette transparent = view->palette();
    transparent.setColor(QPalette::Base, Private::withAlpha(transparent.color(QPalette::Base), 0));
    transparent.setColor(QPalette::Window,
                         Private::withAlpha(transparent.color(QPalette::Window), 0));
    Private::setBackdropPalette(view, transparent);
    view->setFrameShape(QFrame::NoFrame);
    Private::setBackdropPalette(view->viewport(), transparent);
    view->viewport()->setAutoFillBackground(false);
    view->viewport()->setAttribute(Qt::WA_OpaquePaintEvent, false);
}

void restoreNavigationSurface(QAbstractItemView *view, NavigationViewState *state)
{
    if (!view || !state || !state->surfaceStateSaved)
        return;
    // Shared snapshot restore (no-op when a chain restore already consumed
    // it: that restore converged the same opaque recipe). The flag clears on
    // every attempt so a consumed snapshot cannot resurrect transparency.
    Private::restoreTransparentizedForBackdrop(view);
    if (view->viewport())
        Private::restoreTransparentizedForBackdrop(view->viewport());
    view->setFrameShape(state->frameShape);
    state->surfaceStateSaved = false;
}

NavigationViewState *navigationState(QAbstractItemView *view, bool create)
{
    if (!view)
        return nullptr;
    QObject *object = view->findChild<QObject *>(QString::fromLatin1(navigationStateProperty),
                                                 Qt::FindDirectChildrenOnly);
    auto *state = dynamic_cast<NavigationViewState *>(object);
    if (!state && create)
        state = new NavigationViewState(view);
    return state;
}

void clearNavigationProperties(QAbstractItemView *view)
{
    if (!view)
        return;
    view->setProperty(navigationDelegateProperty, {});
    view->setProperty(navigationOriginalDelegateProperty, {});
    if (view->viewport())
        WinUI3::Private::framePropertyRegistry().clear(view->viewport(),
                                                       navigationIndicatorProperty);
}

void retireNavigationDelegate(QAbstractItemView *view, NavigationViewState *state)
{
    if (!view || !state)
        return;
    // Invalidate destroyed() handlers belonging to this installation before
    // its delegate is deferred for deletion.
    ++state->installation;
    // Finding C: compare through the tracked QPointer state. Reading
    // view->itemDelegate() (a raw pointer) inside a destroyed() handler
    // risks touching a dangling pointer; installation status was already
    // decided here while both objects were alive.
    NavigationItemDelegate *delegate = state->delegate.data();
    const bool installed = delegate && view->itemDelegate() == delegate;
    QAbstractItemDelegate *original = state->original.data();
    if (delegate)
        delegate->shutdown();
    state->delegate.clear();
    state->original.clear();
    clearNavigationProperties(view);
    // The Finding-C fallback (tracked in state->original by the
    // destroyed() handler) flows back through `original` here, so the
    // owned fallback is restored instead of a dangling pointer.
    if (installed)
        view->setItemDelegate(original ? original : new QStyledItemDelegate(view));
    if (delegate)
        delegate->deleteLater();
}

} // namespace

void refreshNavigationPalette(QAbstractItemView *view, const QPalette &palette)
{
    if (!view || !view->viewport())
        return;
    auto *state = navigationState(view, false);
    if (!state || !state->surfaceStateSaved) {
        // A restored style-owned palette remains explicit and must follow
        // later theme changes. Keep inherited surfaces inherited: installing
        // their palette here changes WA_SetPalette and breaks restoration.
        if (view->property(Private::ownedPaletteProperty).toBool()
            && view->testAttribute(Qt::WA_SetPalette))
            Private::setBackdropPalette(view, palette);
        if (view->viewport()->property(Private::ownedPaletteProperty).toBool()
            && view->viewport()->testAttribute(Qt::WA_SetPalette))
            Private::setBackdropPalette(view->viewport(), palette);
        return;
    }
    // In-card samples were never transparentized (see prepare above): a
    // rebase must not arm them here (e.g. a view moved into a card after a
    // top-level transparentize).
    if (Private::insideOpaqueCard(view))
        return;
    // Keep the saved ownership flags: rebasing a temporary material palette
    // must not turn inherited colors into application overrides on restore.
    // The saved recipe is rebased to the new theme below so a later restore
    // still converges opaque instead of resurrecting stale RGB.
    if (view->property(WinUI3::Private::ownedPaletteProperty).toBool())
        Private::rebaseBackdropSurfaceSnapshotPalette(view, palette);
    if (view->viewport()->property(WinUI3::Private::ownedPaletteProperty).toBool())
        Private::rebaseBackdropSurfaceSnapshotPalette(view->viewport(), palette);
    const auto refresh = [&palette](QWidget *widget, const QPalette &saved) {
        QPalette transparent =
                widget->property(WinUI3::Private::ownedPaletteProperty).toBool() ? palette : saved;
        transparent.setColor(QPalette::Base,
                             Private::withAlpha(transparent.color(QPalette::Base), 0));
        transparent.setColor(QPalette::Window,
                             Private::withAlpha(transparent.color(QPalette::Window), 0));
        Private::setBackdropPalette(widget, transparent);
    };
    refresh(view, Private::backdropSurfaceSnapshotPalette(view));
    refresh(view->viewport(), Private::backdropSurfaceSnapshotPalette(view->viewport()));
}

void prepareNavigationView(QAbstractItemView *view)
{
    if (!view || !view->property(Style::NavigationViewProperty).toBool())
        return;
    NavigationViewState *state = navigationState(view, true);
    prepareNavigationSurface(view, state);
    if (state->delegate && view->itemDelegate() == state->delegate)
        return;
    if (state->delegate)
        retireNavigationDelegate(view, state);
    ++state->installation;
    QAbstractItemDelegate *original = view->itemDelegate();
    auto *delegate = new NavigationItemDelegate(view, original);
    state->original = original;
    state->delegate = delegate;
    view->setProperty(navigationOriginalDelegateProperty, QVariant::fromValue<QObject *>(original));
    delegate->setProperty(navigationOwnedDelegateProperty, true);
    view->setProperty(navigationDelegateProperty, QVariant::fromValue<QObject *>(delegate));
    // QPointer stays non-null inside QObject::destroyed() handlers and only
    // clears once ~QObject finishes (Qt 6.10), so neither a QPointer to the
    // dying delegate nor a raw sender comparison can identify the
    // installation. Capture the generation instead;
    // retireNavigationDelegate() bumps it before a retired delegate is
    // deleted, making that handler a no-op.
    const quint64 generation = state->installation;
    // Guarded as QWidget: the delegate is a child of the view, so its
    // destroyed() handler can run while the view destructor is already past
    // QAbstractItemView. QPointer<QAbstractItemView>::data() downcasts
    // through that half-destroyed subobject (UB downcast report, #187).
    const QPointer<QWidget> guardedView(view);
    const QPointer<NavigationViewState> guardedState(state);
    QObject::connect(delegate, &QObject::destroyed, state, [guardedView, guardedState, generation] {
        if (!guardedView || !guardedState || guardedState->installation != generation)
            return;
        guardedState->delegate.clear();
        // The view stays reachable as an item view only while it is fully
        // alive; during its child-deletion loop the derived subobjects are
        // gone, so skip every recovery step instead of constructing a
        // fallback delegate inside the dying view. The dying view carries
        // the properties away, and the state dies with it.
        QAbstractItemView *liveView = qobject_cast<QAbstractItemView *>(guardedView.data());
        if (!liveView)
            return;
        // The destroyed delegate is already detached from
        // here; only replace what the view still holds. The
        // fallback is tracked in state->original so
        // restoreNavigationView() restores an owned object.
        auto *fallback = new QStyledItemDelegate(liveView);
        guardedState->original = fallback;
        liveView->setProperty(navigationOriginalDelegateProperty,
                              QVariant::fromValue<QObject *>(fallback));
        // A retired generation is excluded above. Also leave an
        // application-owned replacement installed: only recover when the
        // view has no delegate or still holds one this style installed.
        if (QAbstractItemDelegate *current = liveView->itemDelegate()) {
            if (!current->property(navigationOwnedDelegateProperty).toBool()) {
                // The cached wrapper points at the delegate being destroyed;
                // clear it before returning so no later install consults a
                // dangling cached pointer (#134).
                liveView->setProperty(navigationDelegateProperty, {});
                return;
            }
        }
        liveView->setItemDelegate(fallback);
        liveView->setProperty(navigationDelegateProperty, {});
    });
    if (original) {
        QObject::connect(
                original, &QObject::destroyed, state, [guardedView, guardedState, generation] {
                    if (!guardedView || !guardedState || guardedState->installation != generation)
                        return;
                    guardedState->original.clear();
                    if (qobject_cast<QAbstractItemView *>(guardedView.data()))
                        guardedView->setProperty(navigationOriginalDelegateProperty, {});
                });
    }
    view->setItemDelegate(delegate);
    if (original) {
        // Qt 6.8.3 disconnects the incoming delegate instead of the outgoing
        // one in setItemDelegate. Keep only the relay through our wrapper.
        QObject::disconnect(original, &QAbstractItemDelegate::commitData, view, nullptr);
        QObject::disconnect(original, &QAbstractItemDelegate::closeEditor, view, nullptr);
    }
    view->viewport()->setProperty(Style::NavigationViewProperty, true);
    if (!view->viewport()->property(originalMouseTrackingProperty).isValid())
        view->viewport()->setProperty(originalMouseTrackingProperty,
                                      view->viewport()->hasMouseTracking());
    view->viewport()->setMouseTracking(true);
}

void restoreNavigationView(QAbstractItemView *view)
{
    if (!view)
        return;
    NavigationViewState *state = navigationState(view, false);
    if (state) {
        retireNavigationDelegate(view, state);
        restoreNavigationSurface(view, state);
    } else
        clearNavigationProperties(view);
    // Finding A: the viewport can already be gone when the view is being
    // torn down. Guard once with a local instead of dereferencing
    // view->viewport() on every line.
    QWidget *viewport = view->viewport();
    if (!viewport)
        return;
    if (viewport->property(originalMouseTrackingProperty).isValid())
        viewport->setMouseTracking(viewport->property(originalMouseTrackingProperty).toBool());
    viewport->setProperty(originalMouseTrackingProperty, {});
    viewport->setProperty(Style::NavigationViewProperty, {});
    WinUI3::Private::framePropertyRegistry().clear(viewport, navigationIndicatorProperty);
}

} // namespace WinUI3::NavigationPrivate
