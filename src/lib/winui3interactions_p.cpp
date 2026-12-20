// SPDX-License-Identifier: LGPL-2.1-or-later
#include "winui3interactions_p.h"
#include "winui3qtcompat_p.h"

#include "winui3backdrop_p.h"
#include "winui3frameproperties_p.h"
#include "winui3geometry_p.h"
#include "winui3helpers_p.h"
#include "winui3style_properties_p.h"
#include "winui3surfaces_p.h"
#include "winui3dialogs_p.h"
#include "winui3slidertooltip_p.h"
#include "winui3lineedithelpers_p.h"
#include "winui3popupsurface_p.h"
#include "winui3tokens_p.h"
#include "winui3settingscardmotion_p.h"

#include <winui3style/winui3style.h>

#include <winui3style/winui3backdrop.h>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDynamicPropertyChangeEvent>
#include <QEasingCurve>
#include <QEvent>
#include <QHelpEvent>
#include <QFocusEvent>
#include <QFrame>
#include <QHoverEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QMessageBox>
#include <QParallelAnimationGroup>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QScreen>
#include <QSlider>
#include <QStyleOptionToolButton>
#include <QStyleOptionComboBox>
#include <QTabBar>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QToolBox>
#include <QVariantAnimation>
#include <QWheelEvent>

#ifdef Q_OS_WIN
#  define NOMINMAX
#  include <windows.h>
#endif

namespace WinUI3::Private {
namespace {

bool comboPressOpensPopup(QComboBox *combo, const QPoint &position)
{
    if (!combo)
        return false;
    if (combo->isEditable()) {
        QStyleOptionComboBox option;
        option.initFrom(combo);
        option.rect = combo->rect();
        option.direction = combo->layoutDirection();
        const QRect arrow = combo->style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                           QStyle::SC_ComboBoxArrow, combo);
        return arrow.contains(position);
    }
    return true;
}

QComboBox *editableComboForEditor(QWidget *widget)
{
    auto *editor = qobject_cast<QLineEdit *>(widget);
    auto *combo = editor ? qobject_cast<QComboBox *>(editor->parentWidget()) : nullptr;
    return combo && combo->isEditable() && combo->lineEdit() == editor ? combo : nullptr;
}

void setEditableComboArrowHover(QComboBox *combo, const QPoint &position)
{
    if (!combo || !combo->isEditable())
        return;
    QStyleOptionComboBox option;
    option.initFrom(combo);
    option.rect = combo->rect();
    option.direction = combo->layoutDirection();
    const QRect arrow = combo->style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                       QStyle::SC_ComboBoxArrow, combo);
    const bool hovered = combo->isEnabled() && arrow.contains(position);
    if (framePropertyRegistry().value(combo, editableComboArrowHoverProperty).toBool() == hovered)
        return;
    framePropertyRegistry().set(combo, editableComboArrowHoverProperty, hovered);
    combo->update();
}

// The toolbar grip paint is scoped to the handle rect (pointer over the
// rect only), but crossing from a button child onto the handle strip
// inside an already-entered toolbar schedules no repaint, so the grip
// stayed at rest when approached from the buttons. Track handle-rect
// crossings and repaint on change, mirroring the combo arrow above.
void setToolBarHandleHover(QToolBar *bar, const QPoint &position)
{
    if (!bar || !bar->isMovable() || !bar->isEnabled())
        return;
    QStyleOptionToolBar option;
    option.initFrom(bar);
    option.features = QStyleOptionToolBar::Movable;
    option.state.setFlag(QStyle::State_Horizontal, bar->orientation() == Qt::Horizontal);
    const QRect handle = bar->style()->subElementRect(QStyle::SE_ToolBarHandle, &option, bar);
    const bool inside = handle.contains(position);
    if (framePropertyRegistry().value(bar, toolBarHandleHoverProperty).toBool() == inside)
        return;
    framePropertyRegistry().set(bar, toolBarHandleHoverProperty, inside);
    bar->update();
}

bool comboPopupItemView(const QWidget *widget)
{
    const QWidget *candidate = widget;
    while (candidate) {
        if (qobject_cast<const QAbstractItemView *>(candidate))
            break;
        candidate = candidate->parentWidget();
    }
    if (!candidate || !candidate->window() || candidate->window()->windowType() != Qt::Popup)
        return false;
    return qobject_cast<const QComboBox *>(candidate->window()->parentWidget());
}

void centerPendingComboPopup(QWidget *popup, QComboBox *combo)
{
    if (!popup || !combo || combo->currentIndex() < 0)
        return;
    QAbstractItemView *view = combo->view();
    if (!view || !view->viewport())
        return;
    const QModelIndex current = combo->model()->index(combo->currentIndex(), combo->modelColumn(),
                                                      combo->rootModelIndex());
    const QRect selected = view->visualRect(current);
    if (!selected.isValid())
        return;
    const QPoint comboCenter = combo->mapToGlobal(combo->rect().center());
    // QComboBox's private popup container can report the viewport's previous
    // global origin during a reused QEvent::Show. Derive the anchor from the
    // stable popup inset and item geometry instead, otherwise later openings
    // drift by the combined 4px top/bottom margin.
    const int selectedCenterInPopup =
            popup->contentsRect().top() + view->frameWidth() + selected.center().y();
    int targetY = comboCenter.y() - selectedCenterInPopup;
    if (QScreen *screen = widgetScreen(popup)) {
        const QRect available = screen->availableGeometry();
        const int maximumY = qMax(available.top(), available.bottom() - popup->height() + 1);
        targetY = qBound(available.top(), targetY, maximumY);
    }
    if (targetY != popup->y())
        popup->move(popup->x(), targetY);
}

void animateMenuPopup(QWidget *popup, const QComboBox *combo)
{
    // WinUI MenuFlyout/ComboBox open animation (PopupThemeTransition: slide
    // from the anchor side with a fade, direction = side the popup extends
    // toward). AnimateWindow was measured as a no-op on the already-visible
    // native HWND (returns FALSE, frames identical), and a hide/show
    // round-trip would break Qt grabs, active-popup state and menu event
    // loops — so the slide runs here instead: window position from the
    // anchor edge plus windowOpacity, fast 167 ms, fast-out-slow-in easing.
    // The window stays visible throughout; geometry ends pixel-exact.
    // Honor the animation kill-switch (deterministic captures), and skip
    // platforms without toplevel window effects: offscreen has no compositor
    // (tests assert exact first-frame geometry), and Wayland implements
    // neither toplevel setOpacity nor a non-popup mouse grab, so the sweep
    // would only log "does not support setting window opacity" while sliding
    // a surface the compositor has not configured yet (first open, #27).
    if (!Style::animationsAllowed() || toplevelWindowEffectsUnsupported())
        return;
    if (!popup || !popup->isWindow() || popup->windowType() != Qt::Popup)
        return;
    if (!popup->isVisible())
        return;
    const QWidget *anchor = nullptr;
    if (combo && combo->isVisible())
        anchor = combo;
    else if (popup->parentWidget() && popup->parentWidget()->isVisible())
        anchor = popup->parentWidget();
    bool aboveAnchor = false;
    if (anchor) {
        const int anchorBottom = anchor->mapToGlobal(QPoint(0, anchor->height())).y();
        aboveAnchor = popup->frameGeometry().bottom() <= anchorBottom;
    }
    // Short sweep from the anchor edge; keep it subtle like the reference.
    // Same ownership contract as the dialog entrance above: parented to the
    // popup (dies with it), deleted on finish.
    // A fast close/reopen (or a click that re-shows before the 167 ms sweep
    // ends) would otherwise nest a second _winui_popup_open_animation group
    // under the still-running first: two groups then drive pos +
    // windowOpacity concurrently, and whichever finished-callback runs last
    // wins — the loser leaves a mid-sweep offset and a windowOpacity < 1.0
    // behind. On a live compositor each reopened frame then composites a
    // leftover translucent layer over the previous one, and the shadow
    // darkens per cycle. Stop + delete any prior popup sweep first so at
    // most one group ever owns the popup geometry/opacity.
    for (QParallelAnimationGroup *prior : popup->findChildren<QParallelAnimationGroup *>(
                 QStringLiteral("_winui_popup_open_animation"), Qt::FindDirectChildrenOnly)) {
        prior->stop();
        delete prior;
    }
    popup->setWindowOpacity(1.0);
    constexpr int slidePixels = 12;
    const QPoint finalPos = popup->pos();
    const QPoint startPos = finalPos + QPoint(0, aboveAnchor ? slidePixels : -slidePixels);
    auto *group = new QParallelAnimationGroup(popup);
    group->setObjectName(QStringLiteral("_winui_popup_open_animation"));
    auto *slide = new QPropertyAnimation(popup, "pos", group);
    slide->setStartValue(startPos);
    slide->setEndValue(finalPos);
    slide->setDuration(FastDuration);
    slide->setEasingCurve(QEasingCurve::OutCubic);
    auto *fade = new QPropertyAnimation(popup, "windowOpacity", group);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setDuration(FastDuration);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(group, &QParallelAnimationGroup::finished, popup, [popup, group, finalPos] {
        if (popup) {
            popup->move(finalPos);
            popup->setWindowOpacity(1.0);
            // The sweep moves the popup under a stationary cursor with no
            // mouse event, so Qt's row hover can freeze on the wrong row
            // (or off-popup) with nothing to correct it until the next
            // physical move. Re-hit-test once from the live cursor position:
            // a move where it actually is, a leave everywhere else. Both
            // are idempotent when the state is already correct.
            QAbstractItemView *view = popup->findChild<QAbstractItemView *>();
            QWidget *viewport = view ? view->viewport() : nullptr;
            QWidget *under = QApplication::widgetAt(QCursor::pos());
            if (under && under->window() == popup && (under == viewport || under == view)) {
                const QPoint local = under->mapFromGlobal(QCursor::pos());
#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
                QHoverEvent move(QEvent::HoverMove, QPointF(local), QPointF(QCursor::pos()),
                                 QPointF(local));
#else
                QHoverEvent move(QEvent::HoverMove, QPointF(local), QPointF(local));
#endif
                QCoreApplication::sendEvent(under, &move);
            } else if (viewport) {
                QEvent leave(QEvent::Leave);
                QCoreApplication::sendEvent(viewport, &leave);
            }
        }
        group->deleteLater();
    });
    popup->move(startPos);
    popup->setWindowOpacity(0.0);
    group->start();
}

bool revealsKeyboardFocus(int key)
{
    switch (key) {
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Home:
    case Qt::Key_End:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return true;
    default:
        return false;
    }
}

// Qt builds a QTipLabel with `1 + PM_ToolTipLabelFrameWidth` on every side and
// a 1 px leading indent, and Qt's tooltip has no maximum width: it only wraps
// rich text or a tip wider than the screen. The pinned WinUI
// `DefaultToolTipStyle` is a 1 px border around `9,6,9,8` padding, 12 px
// content and `MaxWidth` 320. Re-lay the label out whenever it resizes: the
// first Show is still before the window is mapped, and a reused tip (Qt only
// re-sizes it, without a Show) takes the same path, so the template geometry
// never shows as a jump. Resizing to the size the label already has is a
// no-op, so the nested Resize this can trigger converges immediately.
void prepareTooltipLabel(QLabel *label)
{
    if (!label)
        return;
    label->setIndent(0);
    // QLabel keeps a legacy `margin` field *in addition to* contentsMargins
    // and adds 2 x margin to its size hint, so leaving QTipLabel's
    // `1 + PM_ToolTipLabelFrameWidth` there would inflate the tip by 14 px.
    label->setMargin(0);
    label->setContentsMargins(tooltipContentMargins());
    const QScreen *screen = widgetScreen(label);
    const QRect available = screen ? screen->availableGeometry() : QRect();
    const int widthLimit = available.isEmpty() ? TooltipMaximumWidth
                                               : qMin(TooltipMaximumWidth, available.width());
    label->setWordWrap(false);
    QSize surface = label->sizeHint();
    if (surface.width() > widthLimit) {
        label->setWordWrap(true);
        surface = QSize(widthLimit,
                        qMax(label->heightForWidth(widthLimit), label->minimumSizeHint().height()));
    }
    if (label->size() != surface)
        label->resize(surface);
    // Qt's placeTip clamps against the size the label had when it was placed.
    // The template re-layout can grow it afterwards (the label's font is only
    // resolved on show), so keep the surface inside the screen it sits on.
    if (available.isEmpty())
        return;
    QRect placed = label->geometry();
    if (placed.right() > available.right())
        placed.moveRight(available.right());
    if (placed.bottom() > available.bottom())
        placed.moveBottom(available.bottom());
    if (placed.left() < available.left())
        placed.moveLeft(available.left());
    if (placed.top() < available.top())
        placed.moveTop(available.top());
    if (placed.topLeft() != label->geometry().topLeft())
        label->move(placed.topLeft());
}

} // namespace

bool checkedToolbarToggle(const QWidget *widget)
{
    const auto *tool = qobject_cast<const QToolButton *>(widget);
    return tool && tool->isChecked() && qobject_cast<const QToolBar *>(tool->parentWidget());
}

int interactionDuration(const QWidget *widget, InteractionMotion motion, bool active)
{
    if (comboPopupItemView(widget))
        return 167;
    // Re-clicking an already selected toolbar toggle compresses the
    // SelectionIndicator pill; use the same duration as reselecting a combo
    // popup item so the two mapped selection motions agree. This is a press
    // timing only: hover keeps the ordinary brush transition.
    if (motion == InteractionMotion::Press && checkedToolbarToggle(widget))
        return 167;
    // TextBox and NumberBox switch their common visual states through setters;
    // their templates define no timed transition. The TextBox helper button is
    // discrete as well. Other button-like surfaces use WinUI's faster brush
    // transition, while RadioButton's dot uses the normal duration.
    if (qobject_cast<const QLineEdit *>(widget) || qobject_cast<const QAbstractSpinBox *>(widget)
        || qobject_cast<const QTabBar *>(widget) || textBoxHelperButton(widget)) {
        return 0;
    }
    if (qobject_cast<const QRadioButton *>(widget))
        return NormalDuration;
    if (qobject_cast<const QSlider *>(widget)) {
        if (motion == InteractionMotion::Focus)
            return 0;
        return active ? NormalDuration : FastDuration;
    }
    if (qobject_cast<const QScrollBar *>(widget))
        return FastDuration;
    return FasterDuration;
}

StyleInteractionController::StyleInteractionController(Style *style,
                                                       StyleInteractionCallbacks callbacks)
    : m_style(style), m_callbacks(std::move(callbacks)), m_alive(std::make_shared<bool>(true))
{
}

StyleInteractionController::~StyleInteractionController()
{
    // Cards can outlive their style; retain parenting in case the event loop has stopped.
    for (const QPointer<QVariantAnimation> &animation : m_settingsCardExpansions) {
        if (animation) {
            animation->stop();
            animation->deleteLater();
        }
    }
    m_settingsCardExpansions.clear();
}

void StyleInteractionController::stopSettingsCardAnimation(QWidget *card)
{
    if (const auto animation = m_settingsCardExpansions.take(card)) {
        animation->stop();
        animation->deleteLater();
    }
    if (const auto connection = m_settingsCardDestroyConnections.take(card))
        QObject::disconnect(connection);
}

void StyleInteractionController::cancelComboPress(QComboBox *combo, bool releaseMouse)
{
    const auto connection = m_comboPressStates.take(combo);
    if (!connection)
        return;
    QObject::disconnect(connection);
    if (releaseMouse)
        combo->releaseMouse();
    m_callbacks.animate(combo, pressProperty, 0.0,
                        interactionDuration(combo, InteractionMotion::Press, false));
    m_callbacks.releaseComboChevron(combo);
}

void StyleInteractionController::forgetComboPress(QComboBox *combo)
{
    // Style::unpolish path: the event filter is about to be removed, so no
    // Leave/FocusOut/Hide will reach cancelComboPress before destruction
    // and the raw press-state entry would be stranded.
    cancelComboPress(combo, false);
}

bool StyleInteractionController::handleEnter(QWidget *widget)
{
    if (auto *bar = qobject_cast<QToolBar *>(widget))
        framePropertyRegistry().set(bar, toolBarHandleHoverProperty, false);
    if (!widget->isEnabled()) {
        m_callbacks.clearPointerInteraction(widget);
        widget->update();
        return false;
    }
    if (auto *scrollBar = qobject_cast<QScrollBar *>(widget)) {
        const int generation =
                framePropertyRegistry().value(widget, scrollBarGenerationProperty).toInt() + 1;
        framePropertyRegistry().set(widget, scrollBarInsideProperty, true);
        framePropertyRegistry().set(widget, scrollBarGenerationProperty, generation);
        if (!Style::animationsAllowed()) {
            m_callbacks.cancelScrollBarTimer(scrollBar);
            m_callbacks.animate(widget, hoverProperty, 1.0, 0);
        } else if (progress(widget, hoverProperty) > 0.001) {
            // Re-entering during contraction reverses from the current
            // thickness immediately. Waiting for a fresh 400 ms reveal
            // would make the thumb disappear under a stationary pointer.
            m_callbacks.cancelScrollBarTimer(scrollBar);
            m_callbacks.animate(widget, hoverProperty, 1.0, FastDuration);
        } else {
            m_callbacks.scheduleScrollBar(scrollBar, 400);
        }
    } else {
        m_callbacks.animate(widget, hoverProperty, 1.0,
                            interactionDuration(widget, InteractionMotion::Hover, true));
    }
    return false;
}

bool StyleInteractionController::handleLeave(QWidget *widget)
{
    if (auto *bar = qobject_cast<QToolBar *>(widget))
        framePropertyRegistry().set(bar, toolBarHandleHoverProperty, false);
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        if (combo->isEditable()) {
            framePropertyRegistry().set(combo, editableComboArrowHoverProperty, false);
            combo->update();
        }
        // A stolen mouse grab (context menu, modal loop) loses the
        // release that would normally end the press, leaving underMouse
        // stuck: every later paint then falls back to a permanent hover.
        // A Leave means the pointer is genuinely elsewhere, so cancel
        // the pending press here instead of leaving its surface and
        // chevron stuck. With a live grab no Leave arrives, so a
        // legitimate hold-drag is unaffected. Only ever release our own
        // grab (never another widget's): a persistently held grab keeps
        // Qt's underMouse stuck true, which freezes the hover fallback
        // even after every frame has settled to zero.
        cancelComboPress(combo, QWidget::mouseGrabber() == combo);
    }
    if (!widget->isEnabled()) {
        m_callbacks.clearPointerInteraction(widget);
        widget->update();
        return false;
    }
    if (auto *scrollBar = qobject_cast<QScrollBar *>(widget)) {
        const int generation =
                framePropertyRegistry().value(widget, scrollBarGenerationProperty).toInt() + 1;
        framePropertyRegistry().set(widget, scrollBarInsideProperty, false);
        framePropertyRegistry().set(widget, scrollBarGenerationProperty, generation);
        if (!Style::animationsAllowed()) {
            m_callbacks.cancelScrollBarTimer(scrollBar);
            m_callbacks.animate(widget, hoverProperty, 0.0, 0);
        } else {
            m_callbacks.scheduleScrollBar(scrollBar, 500);
        }
    } else {
        m_callbacks.animate(widget, hoverProperty, 0.0,
                            interactionDuration(widget, InteractionMotion::Hover, false));
    }
    if (buttonPressPulse(widget))
        m_callbacks.cancelButtonPress(widget);
    else
        m_callbacks.animate(widget, pressProperty, 0.0,
                            interactionDuration(widget, InteractionMotion::Press, false));
    return false;
}

void StyleInteractionController::setSettingsCardExpanded(QWidget *card, bool expand, bool animate)
{
    QWidget *host = settingsCardExpansionHost(card);
    if (!host)
        return;
    // The target state is the source of truth: a click during the opposite
    // animation reverses from the live height instead of restarting at 0/1.
    const QPointer<QWidget> guardedHost(host);
    const QPointer<QWidget> guardedCard(card);
    m_settingsCardStateWrites.insert(card);
    card->setProperty(Style::SettingsCardExpandedProperty, expand);
    m_settingsCardStateWrites.remove(card);
    // The property dispatch above is synchronous: another filter may have
    // deleted the card or its host during it. Bail out before touching
    // either (the guards already serve the async callbacks below).
    if (!guardedCard || !guardedHost)
        return;
    const qreal current = progress(card, settingsCardExpansionProgressProperty);
    const int contentHeight = qMax(0, host->sizeHint().height());
    stopSettingsCardAnimation(card);
    if (!animate || !Style::animationsAllowed() || contentHeight <= 0) {
        framePropertyRegistry().set(card, settingsCardExpansionProgressProperty,
                                    expand ? 1.0 : 0.0);
        // Expanded content keeps its natural height so a later resize (wrapped
        // description, narrower card) can grow instead of being clipped by the
        // height sampled at click time.
        host->setMaximumHeight(expand ? QWIDGETSIZE_MAX : 0);
        host->update();
        card->update();
        return;
    }
    auto *animation = new QVariantAnimation(card);
    animation->setStartValue(current);
    animation->setEndValue(expand ? 1.0 : 0.0);
    // SettingsExpander.xaml: asymmetric expand/collapse motion is shared with
    // the compiled SettingsCard implementation.
    animation->setDuration(settingsExpanderDuration(expand));
    animation->setEasingCurve(settingsExpanderCurve(expand));
    QObject::connect(animation, QOverload<const QVariant &>::of(&QVariantAnimation::valueChanged),
                     card, [guardedCard, guardedHost, contentHeight](const QVariant &value) {
                         if (!guardedCard || !guardedHost)
                             return;
                         const qreal progressValue = qBound<qreal>(0.0, value.toReal(), 1.0);
                         framePropertyRegistry().set(
                                 guardedCard, settingsCardExpansionProgressProperty, progressValue);
                         guardedHost->setMaximumHeight(qRound(contentHeight * progressValue));
                         guardedHost->update();
                         guardedCard->update();
                     });
    const std::weak_ptr<bool> alive = m_alive;
    QObject::connect(animation, &QVariantAnimation::finished, card, [this, alive, card, animation] {
        // Defer deletion while the sender is emitting finished.
        animation->deleteLater();
        if (alive.expired())
            return;
        if (const auto connection = m_settingsCardDestroyConnections.take(card))
            QObject::disconnect(connection);
        m_settingsCardExpansions.remove(card);
        if (!card->property(Style::SettingsCardExpandedProperty).toBool())
            return;
        if (QWidget *host = settingsCardExpansionHost(card))
            host->setMaximumHeight(QWIDGETSIZE_MAX);
    });
    // The animation is parented to the card, so a mid-animation destruction
    // never emits finished() (the removal above); erase the entry from
    // destroyed() instead of stranding the key in the controller.
    if (const auto previous = m_settingsCardDestroyConnections.take(card))
        QObject::disconnect(previous);
    m_settingsCardDestroyConnections.insert(
            card, QObject::connect(card, &QObject::destroyed, card, [this, alive, card](QObject *) {
                if (!alive.expired()) {
                    m_settingsCardDestroyConnections.remove(card);
                    m_settingsCardExpansions.remove(card);
                }
            }));
    m_settingsCardExpansions.insert(card, animation);
    animation->start();
}

void StyleInteractionController::watchToolBox(QToolBox *box)
{
    if (!box)
        return;
    // Drop entries whose toolbox died while the controller kept running, then
    // keep the watch idempotent across repolish.
    // QList::removeIf is unavailable in Qt 5.12, which remains supported.
    for (int index = m_toolBoxes.size() - 1; index >= 0; --index) {
        if (m_toolBoxes.at(index).isNull())
            m_toolBoxes.removeAt(index);
    }
    for (const QPointer<QToolBox> &watched : std::as_const(m_toolBoxes)) {
        if (watched == box)
            return;
    }
    m_toolBoxes.append(box);
    // The controller is not a QObject, so the connections outlive it when the
    // style is destroyed before the widget. A weak token makes the slots no-ops
    // once the controller is gone.
    const std::weak_ptr<bool> alive = m_alive;
    const auto sync = [this, box, alive](bool animate) {
        if (alive.expired())
            return;
        const int current = box->currentIndex();
        int index = 0;
        const auto children = box->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
        for (QWidget *child : children) {
            // QToolBoxButton is private to Qt; the class name is the stable
            // seam, and direct children keep page order.
            if (child->metaObject()->className() != QLatin1String("QToolBoxButton"))
                continue;
            const qreal target = index == current ? 1.0 : 0.0;
            if (animate)
                m_callbacks.animate(child, toolBoxChevronProperty, target,
                                    target > 0.5 ? 333 : 167);
            else
                framePropertyRegistry().set(child, toolBoxChevronProperty, target);
            ++index;
        }
    };
    sync(false);
    QObject::connect(box, &QToolBox::currentChanged, box, [sync](int) { sync(true); });
}

bool StyleInteractionController::handleMousePress(QWidget *widget, QEvent *event)
{
    *m_callbacks.keyboardInput = false;
    framePropertyRegistry().set(widget, focusVisibleProperty, false);
    if (!widget->isEnabled()) {
        m_callbacks.clearPointerInteraction(widget);
        widget->update();
        return false;
    }
    if (settingsCardExpansionHost(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton
            && mousePositionPoint(mouse).y() < settingsCardHeaderHeight(widget)) {
            // WinUI cards are focusable surfaces: a click moves focus without
            // showing the keyboard focus ring (focusVisible stays false).
            widget->setFocus(Qt::MouseFocusReason);
            m_callbacks.animate(widget, pressProperty, 1.0,
                                interactionDuration(widget, InteractionMotion::Press, true));
            widget->update();
            return true;
        }
    }
    if (auto *viewport = qobject_cast<QAbstractItemView *>(widget->parentWidget());
        viewport && viewport->viewport() == widget) {
        framePropertyRegistry().set(viewport, focusVisibleProperty, false);
        viewport->viewport()->update();
    }
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton
            && comboPressOpensPopup(combo, mousePositionPoint(mouse))) {
            // QComboBox's platform-independent default opens its popup
            // from mousePressEvent. WinUI opens on release, so consume
            // this press and keep a grab until release. The grab is
            // important when the pointer leaves the combo: Qt will then
            // still deliver the release here and we can correctly cancel
            // instead of opening a popup at an unrelated target.
            if (!m_comboPressStates.contains(combo)) {
                const std::weak_ptr<bool> alive = m_alive;
                m_comboPressStates.insert(
                        combo,
                        QObject::connect(combo, &QObject::destroyed, m_style, [this, combo, alive] {
                            if (!alive.expired())
                                m_comboPressStates.remove(combo);
                        }));
            }
            // Wayland only grabs popups (every other call just warns "This
            // plugin supports grabbing the mouse only for popup windows").
            // Its compositor-side implicit pointer grab already routes the
            // release back to the press surface, which is all
            // cancelComboPress() needs.
            if (!waylandPlatform(QGuiApplication::platformName()))
                combo->grabMouse();
            m_callbacks.animate(combo, comboChevronProperty, 1.0, 150);
            m_callbacks.animate(combo, pressProperty, 1.0,
                                interactionDuration(combo, InteractionMotion::Press, true));
            return true;
        }
    }
    if (auto *checkBox = qobject_cast<QCheckBox *>(widget); checkBox && toggleSwitch(checkBox)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton) {
            const QRect track = toggleTrackRect(checkBox->rect(), checkBox->layoutDirection());
            ToggleDragState state;
            state.pressPosition = mousePositionPoint(mouse);
            state.candidate = track.contains(state.pressPosition);
            m_callbacks.toggleDragStates->insert(checkBox, state);
        }
    }
    if (auto *slider = qobject_cast<QSlider *>(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton && slider->isEnabled())
            m_callbacks.scheduleSliderToolTip(slider);
    }
    if (static_cast<const QMouseEvent *>(event)->button() != Qt::LeftButton)
        return false;
    if (buttonPressPulse(widget))
        m_callbacks.beginButtonPress(widget, checkedToolbarToggle(widget) ? FastDuration : 0);
    else
        m_callbacks.animate(widget, pressProperty, 1.0,
                            interactionDuration(widget, InteractionMotion::Press, true));
    return false;
}

bool StyleInteractionController::handleMouseMove(QWidget *widget, QEvent *event)
{
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        setEditableComboArrowHover(combo, mousePositionPoint(mouse));
    }
    if (auto *bar = qobject_cast<QToolBar *>(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        setToolBarHandleHover(bar, mousePositionPoint(mouse));
    }
    if (auto *slider = qobject_cast<QSlider *>(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if ((mouse->buttons() & Qt::LeftButton) && slider->isEnabled())
            m_callbacks.scheduleSliderToolTip(slider);
    }
    if (auto *checkBox = qobject_cast<QCheckBox *>(widget); checkBox && toggleSwitch(checkBox)) {
        auto state = m_callbacks.toggleDragStates->find(checkBox);
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (state != m_callbacks.toggleDragStates->end() && state->candidate
            && (mouse->buttons() & Qt::LeftButton)) {
            if (!state->dragging
                && (mousePositionPoint(mouse) - state->pressPosition).manhattanLength()
                        >= QApplication::startDragDistance()) {
                state->dragging = true;
                framePropertyRegistry().set(checkBox, toggleDraggingProperty, true);
            }
            if (state->dragging) {
                // Use the same track rect and knob-centre mapping as the paint
                // path so drag and rendering cannot disagree, including at
                // the inclusive right edge under RTL.
                const QRect track = toggleTrackRect(checkBox->rect(), checkBox->layoutDirection());
                const qreal position = togglePositionFromTrackX(
                        mousePosition(mouse).x() - track.left(), checkBox->layoutDirection());
                framePropertyRegistry().set(checkBox, togglePositionProperty,
                                            qBound<qreal>(0.0, position, 1.0));
                checkBox->update();
                return true;
            }
        }
    }
    return false;
}

bool StyleInteractionController::handleHoverMove(QWidget *widget, QEvent *event)
{
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        const auto *hover = static_cast<QHoverEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        setEditableComboArrowHover(combo, hover->position().toPoint());
#else
        setEditableComboArrowHover(combo, hover->pos());
#endif
    }
    if (auto *bar = qobject_cast<QToolBar *>(widget)) {
        const auto *hover = static_cast<QHoverEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        setToolBarHandleHover(bar, hover->position().toPoint());
#else
        setToolBarHandleHover(bar, hover->pos());
#endif
    }
    return false;
}

bool StyleInteractionController::handleMouseRelease(QWidget *widget, QEvent *event)
{
    if (QComboBox *combo = editableComboForEditor(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton) {
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
            combo->update();
        }
    }
    if (settingsCardExpansionHost(widget)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton
            && mousePositionPoint(mouse).y() < settingsCardHeaderHeight(widget)) {
            m_callbacks.animate(widget, pressProperty, 0.0,
                                interactionDuration(widget, InteractionMotion::Press, false));
            setSettingsCardExpanded(
                    widget, !widget->property(Style::SettingsCardExpandedProperty).toBool(), true);
            return true;
        }
    }
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        if (combo->isEditable()
            && static_cast<const QMouseEvent *>(event)->button() == Qt::LeftButton) {
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
            combo->update();
        }
        auto pending = m_comboPressStates.find(combo);
        if (pending != m_comboPressStates.end()
            && static_cast<const QMouseEvent *>(event)->button() == Qt::LeftButton) {
            const QPoint position = mousePositionPoint(static_cast<const QMouseEvent *>(event));
            QObject::disconnect(pending.value());
            m_comboPressStates.erase(pending);
            combo->releaseMouse();
            const bool activate = combo->rect().contains(position);
            m_callbacks.animate(combo, pressProperty, 0.0,
                                interactionDuration(combo, InteractionMotion::Press, false));
            if (activate) {
                // Prepare the first selected row immediately before the
                // release-triggered popup is shown. This keeps Qt's
                // keyboard/programmatic path unchanged and avoids a
                // visible press-time popup/layout pass.
                m_callbacks.prepareComboPopupFirstFrame(combo);
                // showPopup() is virtual: a QComboBox subclass may replace the
                // application style from inside it, which synchronously deletes
                // this style and its controller (issue #177). Nothing on this
                // object may be touched afterwards, so bail out exactly like a
                // completed dispatch when the controller did not survive.
                const std::weak_ptr<bool> alive = m_alive;
                const QPointer<QComboBox> guardedCombo = combo;
                combo->showPopup();
                if (alive.expired() || !guardedCombo)
                    return true;
            }
            m_callbacks.releaseComboChevron(combo);
            return true;
        }
    }
    if (!widget->isEnabled()) {
        m_callbacks.clearPointerInteraction(widget);
        widget->update();
        return false;
    }
#if QT_VERSION < QT_VERSION_CHECK(6, 11, 0)
    // QTabBar only gained middle-click tab close in Qt 6.11. Provide the same
    // release-to-close behavior on older Qt so the mapping does not depend on
    // the runtime version; WinUI requests close for a closable tab here too.
    if (auto *tabBar = qobject_cast<QTabBar *>(widget)) {
        const auto *mouse = static_cast<const QMouseEvent *>(event);
        if (mouse->button() == Qt::MiddleButton && tabBar->tabsClosable()) {
            const int index = tabBar->tabAt(mousePositionPoint(mouse));
            if (index != -1) {
                Q_EMIT tabBar->tabCloseRequested(index);
                return true;
            }
        }
    }
#endif
    if (static_cast<const QMouseEvent *>(event)->button() != Qt::LeftButton) {
        if (auto *slider = qobject_cast<QSlider *>(widget)) {
            m_callbacks.cancelSliderToolTip(slider);
            hideSliderValueToolTip(slider);
        }
        return false;
    }
    if (auto *slider = qobject_cast<QSlider *>(widget)) {
        m_callbacks.cancelSliderToolTip(slider);
        hideSliderValueToolTip(slider);
    }
    if (qobject_cast<QComboBox *>(widget))
        m_callbacks.releaseComboChevron(widget);
    if (auto *checkBox = qobject_cast<QCheckBox *>(widget); checkBox && toggleSwitch(checkBox)) {
        const auto state = m_callbacks.toggleDragStates->take(checkBox);
        if (state.dragging) {
            const bool checked = progress(checkBox, togglePositionProperty) >= 0.5;
            framePropertyRegistry().set(checkBox, toggleDraggingProperty, false);
            checkBox->setDown(false);
            const QPointer<QCheckBox> guarded = checkBox;
            const std::weak_ptr<bool> alive = m_alive;
            Q_EMIT checkBox->released();
            if (!guarded || alive.expired())
                return true;
            if (checkBox->isChecked() != checked)
                checkBox->setChecked(checked);
            else
                m_callbacks.animate(checkBox, togglePositionProperty, checked ? 1.0 : 0.0,
                                    FasterDuration);
            if (!guarded || alive.expired())
                return true;
            Q_EMIT checkBox->clicked(checkBox->isChecked());
            if (!guarded || alive.expired())
                return true;
            m_callbacks.animate(checkBox, pressProperty, 0.0, FasterDuration);
            return true;
        }
    }
    if (buttonPressPulse(widget))
        m_callbacks.releaseButtonPress(
                widget, checkedToolbarToggle(widget) ? FastDuration : FasterDuration);
    else
        m_callbacks.animate(widget, pressProperty, 0.0,
                            interactionDuration(widget, InteractionMotion::Press, false));
    return false;
}

bool StyleInteractionController::handleWheel(QWidget *widget, QEvent *event)
{
    auto *tabBar = qobject_cast<QTabBar *>(widget);
    if (!tabBar || !tabBar->isEnabled())
        return false;
    const auto *wheel = static_cast<QWheelEvent *>(event);
    // WinUI TabView's tab strip is a horizontal ScrollViewer: the wheel
    // scrolls it and never changes the selected tab. Qt's QTabBar wheelEvent
    // does the opposite, so drive the strip's own scroll buttons here and let
    // SH_TabBar_AllowWheelScrolling = 0 keep Qt out of it.
    int step = 0;
    if (wheel->angleDelta().y() != 0)
        step = -wheel->angleDelta().y();
    else if (wheel->angleDelta().x() != 0)
        step = wheel->angleDelta().x();
    else if (wheel->pixelDelta().y() != 0)
        step = -wheel->pixelDelta().y();
    else if (wheel->pixelDelta().x() != 0)
        step = wheel->pixelDelta().x();
    if (step == 0)
        return false;
    QToolButton *left = nullptr;
    QToolButton *right = nullptr;
    const auto buttons = tabBar->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton *button : buttons) {
        if (button->objectName() == QLatin1String("ScrollLeftButton"))
            left = button;
        else if (button->objectName() == QLatin1String("ScrollRightButton"))
            right = button;
    }
    // Only QTabBarPrivate's own named scroll buttons are driven here. Guessing
    // by creation order could click an application-supplied tab button.
    // The right button always reveals later tabs (QTabBarPrivate::scrollTabs),
    // also in RTL where it is placed on the visual left.
    QToolButton *target = step > 0 ? right : left;
    if (!target || target->isHidden() || !target->isEnabled()) {
#if QT_VERSION < QT_VERSION_CHECK(6, 1, 0)
        // SH_TabBar_AllowWheelScrolling does not exist before Qt 6.1, so Qt 5
        // would switch tabs in QTabBar::wheelEvent. WinUI never does: swallow
        // the wheel event when the strip cannot scroll any further.
        event->accept();
        return true;
#else
        return false;
#endif
    }
    target->click();
    event->accept();
    return true;
}

bool StyleInteractionController::handleFocusIn(QWidget *widget, QEvent *event)
{
    if (const auto *focus = static_cast<QFocusEvent *>(event)) {
        if (auto *combo = qobject_cast<QComboBox *>(widget); combo && combo->isEditable()
            && focus->reason() == Qt::MouseFocusReason
            && QGuiApplication::mouseButtons().testFlag(Qt::LeftButton)) {
            // Editable QComboBox owns focus through its proxy on XCB. Only a
            // real left-button focus entry defers the editor visual; wheel
            // focus and subsequent text-selection clicks keep it stable.
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, true);
            combo->update();
        }
        const bool keyboard = focus->reason() == Qt::TabFocusReason
                || focus->reason() == Qt::BacktabFocusReason
                || focus->reason() == Qt::ShortcutFocusReason || *m_callbacks.keyboardInput;
        framePropertyRegistry().set(widget, focusVisibleProperty, keyboard);
        if (auto *view = qobject_cast<QAbstractItemView *>(widget->parentWidget());
            view && view->viewport() == widget) {
            if (keyboard) {
                framePropertyRegistry().set(view, focusVisibleProperty, true);
                view->update();
            }
        }
    }
    m_callbacks.animate(widget, focusProperty, 1.0,
                        interactionDuration(widget, InteractionMotion::Focus, true));
    m_callbacks.updateReadOnlyDeleteAffordance(qobject_cast<QLineEdit *>(widget));
    return false;
}

bool StyleInteractionController::handleFocusOut(QWidget *widget)
{
    if (QComboBox *combo = editableComboForEditor(widget)) {
        framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
        combo->update();
    }
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        if (combo->isEditable()) {
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
            combo->update();
        }
        cancelComboPress(combo, true);
    }
    if (auto *slider = qobject_cast<QSlider *>(widget)) {
        m_callbacks.cancelSliderToolTip(slider);
        hideSliderValueToolTip(slider);
    }
    framePropertyRegistry().set(widget, focusVisibleProperty, false);
    if (auto *view = qobject_cast<QAbstractItemView *>(widget->parentWidget());
        view && view->viewport() == widget) {
        framePropertyRegistry().set(view, focusVisibleProperty, false);
        view->update();
    }
    m_callbacks.animate(widget, focusProperty, 0.0,
                        interactionDuration(widget, InteractionMotion::Focus, false));
    m_callbacks.updateReadOnlyDeleteAffordance(qobject_cast<QLineEdit *>(widget));
    return false;
}

bool StyleInteractionController::handleReadOnlyChange(QWidget *widget)
{
    // WinUI TextBox does not expose its delete affordance while it is
    // read-only. QLineEdit keeps the private clear button visible, so
    // suppress it after Qt has processed the property change.
    m_callbacks.updateReadOnlyDeleteAffordance(qobject_cast<QLineEdit *>(widget));
    m_callbacks.prepareLineEditHelperButtons(qobject_cast<QLineEdit *>(widget));
    return false;
}

bool StyleInteractionController::handleLineEditHelperBirth(QWidget *widget)
{
    // Shared by ChildAdded/ChildRemoved: the private QLineEdit clear button
    // is created after the line edit in common construction orders, and Qt
    // may replace its private helper during a style or layout transition,
    // so rebuild the cached clear-button handle on either lifecycle event.
    m_callbacks.prepareLineEditHelperButtons(qobject_cast<QLineEdit *>(widget));
    return false;
}

bool StyleInteractionController::handleKeyPress(QWidget *widget, QEvent *event)
{
    if (settingsCardExpansionHost(widget)) {
        const auto *key = static_cast<QKeyEvent *>(event);
        const bool activates = key->key() == Qt::Key_Space || key->key() == Qt::Key_Enter
                || key->key() == Qt::Key_Return;
        if (activates && !key->isAutoRepeat()) {
            setSettingsCardExpanded(
                    widget, !widget->property(Style::SettingsCardExpandedProperty).toBool(), true);
            return true;
        }
    }
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        const auto *key = static_cast<QKeyEvent *>(event);
        const bool activates = key->key() == Qt::Key_Space || key->key() == Qt::Key_Enter
                || key->key() == Qt::Key_Return || key->key() == Qt::Key_F4
                || (key->key() == Qt::Key_Down && key->modifiers().testFlag(Qt::AltModifier));
        if (activates) {
            m_callbacks.animate(combo, comboChevronProperty, 1.0, 150);
            m_callbacks.prepareComboPopupFirstFrame(combo);
        }
    }
    if (comboPopupItemView(widget)) {
        // Arrow traversal moves the popup view's currentIndex (and its
        // selection follows) while the cursor stays elsewhere. The
        // CE_MenuItem combo path promotes that Selected, non-value row
        // to the hover pill, and the delegate path promotes
        // view->currentIndex() the same way — but only a repaint makes
        // either visible. This filter runs before Qt moves the index, so
        // defer the viewport update past the dispatch; Qt's own
        // currentChanged repaint stays the primary path, this only
        // guarantees the newly current row is never left stale.
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Home || key == Qt::Key_End
            || key == Qt::Key_PageUp || key == Qt::Key_PageDown) {
            if (QComboBox *combo = m_callbacks.comboForPopupWidget(widget)) {
                if (QWidget *viewport = combo->view() ? combo->view()->viewport() : nullptr) {
                    QTimer::singleShot(0, viewport, [viewport] { viewport->update(); });
                }
            }
        }
    }
    if (const auto *key = static_cast<QKeyEvent *>(event); revealsKeyboardFocus(key->key())) {
        *m_callbacks.keyboardInput = true;
        framePropertyRegistry().set(widget, focusVisibleProperty, true);
        widget->update();
    }
    // Windows Alt-reveal contract (QWindowsStyle event filter): Alt press
    // shows mnemonic underlines, release hides them again. Repaint the
    // top levels; each paint site queries SH_UnderlineShortcut live.
    if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Alt)
        Style::setAltMnemonicsVisible(true);
    return false;
}

bool StyleInteractionController::handleKeyRelease(QWidget *widget, QEvent *event)
{
    if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Alt)
        Style::setAltMnemonicsVisible(false);
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Space || key->key() == Qt::Key_Enter
            || key->key() == Qt::Key_Return || key->key() == Qt::Key_F4
            || (key->key() == Qt::Key_Down && key->modifiers().testFlag(Qt::AltModifier))) {
            m_callbacks.releaseComboChevron(combo);
        }
    }
    return false;
}

bool StyleInteractionController::handleEnabledChange(QWidget *widget)
{
    // Qt normally stops delivering pointer events to a disabled widget,
    // but an in-flight style animation has no such protection. Clear the
    // interaction state at the source so disabling during a press cannot
    // leave a stale hover/pressed surface behind.
    m_callbacks.clearPointerInteraction(widget);
    const bool enabled = widget->isEnabled();
    framePropertyRegistry().set(widget, hoverProperty, enabled && widget->underMouse() ? 1.0 : 0.0);
    framePropertyRegistry().set(widget, pressProperty, 0.0);
    framePropertyRegistry().set(widget, focusProperty, enabled && widget->hasFocus() ? 1.0 : 0.0);
    framePropertyRegistry().set(widget, focusVisibleProperty,
                                enabled && widget->hasFocus() && *m_callbacks.keyboardInput);
    if (!enabled) {
        if (QComboBox *combo = editableComboForEditor(widget)) {
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
            combo->update();
        }
    }
    if (auto *checkBox = qobject_cast<QCheckBox *>(widget)) {
        framePropertyRegistry().set(checkBox, checkProperty,
                                    checkBox->checkState() == Qt::Unchecked ? 0.0 : 1.0);
        framePropertyRegistry().set(checkBox, togglePositionProperty,
                                    checkBox->isChecked() ? 1.0 : 0.0);
        if (!enabled && toggleSwitch(checkBox)) {
            // The release path that takes the drag state is gated on the
            // widget being enabled, so a disable mid-press/mid-drag must
            // clear it here or the switch repaints as dragging on re-enable.
            m_callbacks.toggleDragStates->take(checkBox);
            framePropertyRegistry().set(checkBox, toggleDraggingProperty, false);
        }
    } else if (auto *radio = qobject_cast<QRadioButton *>(widget)) {
        framePropertyRegistry().set(radio, checkProperty, radio->isChecked() ? 1.0 : 0.0);
    }
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        if (!enabled && combo->isEditable()) {
            framePropertyRegistry().set(combo, editableComboArrowHoverProperty, false);
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
        }
        if (const auto connection = m_comboPressStates.take(combo)) {
            QObject::disconnect(connection);
            combo->releaseMouse();
            m_callbacks.releaseComboChevron(combo);
        }
    }
    if (auto *scrollBar = qobject_cast<QScrollBar *>(widget))
        m_callbacks.cancelScrollBarTimer(scrollBar);
    if (auto *slider = qobject_cast<QSlider *>(widget)) {
        m_callbacks.cancelSliderToolTip(slider);
        if (!enabled)
            hideSliderValueToolTip(slider);
    }
    if (qobject_cast<QProgressBar *>(widget))
        m_callbacks.refreshProgressTimer();
    m_callbacks.updateReadOnlyDeleteAffordance(qobject_cast<QLineEdit *>(widget));
    widget->update();
    return false;
}

bool StyleInteractionController::handlePaint(QWidget *widget)
{
    if (auto *button = qobject_cast<QToolButton *>(widget); button && textBoxHelperButton(button)) {
        // QLineEditIconButton has a private paintEvent that bypasses
        // QToolButton's CC_ToolButton path. Own its complete rendering so
        // the WinUI DeleteButton surface is refreshed on real pointer
        // transitions, not only during a forced parent render.
        QStyleOptionToolButton option;
        option.initFrom(button);
        option.rect = button->rect();
        option.icon = button->icon();
        option.iconSize = button->iconSize();
        option.text = button->text();
        option.toolButtonStyle = button->toolButtonStyle();
        option.arrowType = button->arrowType();
        option.features = QStyleOptionToolButton::None;
        // initFrom omits QToolButton's pressed/checked flags.
        if (button->isDown())
            option.state |= QStyle::State_Sunken;
        if (button->isChecked())
            option.state |= QStyle::State_On;
        QPainter painter(button);
        const QVariant opacity = button->property("opacity");
        if (opacity.isValid())
            painter.setOpacity(opacity.toReal());
        m_style->drawPrimitive(QStyle::PE_PanelButtonTool, &option, &painter, button);
        m_style->drawControl(QStyle::CE_ToolButtonLabel, &option, &painter, button);
        return true;
    }
    return false;
}

bool StyleInteractionController::handleUpdateRequest(QWidget *widget)
{
    // QProgressBar exposes no rangeChanged signal. Refresh only while the
    // shared clock is stopped, so ordinary timer-driven updates remain
    // O(1) in callbacks and do not rescan the registry per paint.
    if (qobject_cast<QProgressBar *>(widget) && !m_callbacks.progressTimerActive())
        m_callbacks.refreshProgressTimer();
    return false;
}

bool StyleInteractionController::handleShow(QWidget *widget)
{
    // A tooltip HWND keeps the opaque system backing store, so its square
    // corners and the region that used to clip them were both visible: a Win32
    // region is a hard staircase, and Windows draws the window's shadow around
    // that staircase, which is the hard dark rim the surface showed. Take the
    // same road the menus and popups take - ask DWM for native rounded
    // corners, which also restores the composited shadow, and fall back to a
    // region only where that attribute is unavailable.
    if (widget->isWindow() && widget->windowType() == Qt::ToolTip) {
        prepareTooltipLabel(qobject_cast<QLabel *>(widget));
        if (widget->windowHandle())
            applyTooltipRoundedCorners(widget);
    }
    // Establish popup margins before measuring or anchoring any child view.
    // Doing this after ComboBox centering shifts the reused popup by the
    // combined top/bottom inset on its second opening.
    m_callbacks.preparePopupSurface(widget);
    m_callbacks.updateReadOnlyDeleteAffordance(qobject_cast<QLineEdit *>(widget));
    if (textBoxHelperButton(widget))
        m_callbacks.updateReadOnlyDeleteAffordance(
                qobject_cast<QLineEdit *>(widget->parentWidget()));
    m_callbacks.prepareLineEditHelperButtons(qobject_cast<QLineEdit *>(widget));
    // The view is shown before its popup window. Prepare selection and
    // scroll position here so even a programmatic first showPopup() has a
    // stable first composited frame; waiting for the popup Show event is
    // observably too late when the selected item is not row zero.
    if (qobject_cast<QAbstractItemView *>(widget)) {
        if (auto *combo = m_callbacks.comboForPopupWidget(widget)) {
            m_callbacks.prepareComboPopupFirstFrame(combo);
            // A reused popup does not necessarily move or resize when a
            // different row becomes current. Recenter it here, after the
            // view layout is prepared but before the popup is composited.
            centerPendingComboPopup(widget->window(), combo);
        }
    }
    if (widget->isWindow() && widget->windowType() == Qt::Popup) {
        if (auto *combo = qobject_cast<QComboBox *>(widget->parentWidget())) {
            m_callbacks.prepareComboPopupFirstFrame(combo);
            centerPendingComboPopup(widget, combo);
            // animateMenuPopup gates itself per platform (kill-switch,
            // offscreen, Wayland); no caller-side platform check.
            animateMenuPopup(widget, combo);
        } else if (auto *menu = qobject_cast<QMenu *>(widget)) {
            animateMenuPopup(widget, nullptr);
            // Parent-wash lane: hovering a submenu row open delivers
            // row-partial repaints to the parent while the rest keeps
            // the previous backing frame — live that reads as the
            // parent washing lighter. The submenu Show is where the
            // open commits, so repaint the FULL parent surface here
            // (PE_PanelMenu rebuild from its resolved palette; same
            // pattern as ActionChanged below). update() never resizes
            // and changes no palette/recipe.
            if (QMenu *parentMenu = qobject_cast<QMenu *>(menu->parentWidget())) {
                if (parentMenu->isVisible())
                    parentMenu->update();
            }
        }
    }
    if (auto *dialog = qobject_cast<QDialog *>(widget); dialog
        && (qobject_cast<QMessageBox *>(dialog)
            || dialog->property(Style::ContentDialogProperty).toBool())) {
        m_callbacks.prepareContentDialogState(dialog, m_callbacks.dark());
        m_callbacks.stopDialogAnimations(dialog);
        showContentDialogScrim(dialog);
        applyDialogCaptionTheme(dialog);
        // Same platform road as the popup sweep: toplevel windowOpacity has
        // no Wayland implementation, so the entrance fade would only spam
        // "does not support setting window opacity" there. The scrim and
        // caption paths above are palette/geometry-only and keep running.
        if (Style::animationsAllowed() && !toplevelWindowEffectsUnsupported()) {
            widget->setProperty("_winui_dialog_animating", true);
            auto *group = new QParallelAnimationGroup(dialog);
            group->setObjectName(QStringLiteral("_winui_dialog_animation"));
            auto *opacity = new QPropertyAnimation(dialog, "windowOpacity", group);
            opacity->setStartValue(0.0);
            opacity->setEndValue(1.0);
            opacity->setDuration(FasterDuration);
            QObject::connect(group, &QParallelAnimationGroup::finished, dialog, [dialog, group] {
                dialog->setWindowOpacity(1.0);
                dialog->setProperty("_winui_dialog_animating", false);
                group->deleteLater();
            });
            group->start();
        }
    }
    if (qobject_cast<QProgressBar *>(widget))
        m_callbacks.refreshProgressTimer();
    m_callbacks.registerPopupPaletteOwners(widget);
    return false;
}

bool StyleInteractionController::handleHide(QWidget *widget)
{
    if (QComboBox *combo = editableComboForEditor(widget)) {
        framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
        combo->update();
    }
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        if (combo->isEditable())
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
        cancelComboPress(combo, true);
    }
    if (qobject_cast<QProgressBar *>(widget))
        m_callbacks.refreshProgressTimer();
    if (auto *scrollBar = qobject_cast<QScrollBar *>(widget))
        m_callbacks.cancelScrollBarTimer(scrollBar);
    if (auto *slider = qobject_cast<QSlider *>(widget)) {
        m_callbacks.cancelSliderToolTip(slider);
        hideSliderValueToolTip(slider);
    }
    if (widget->isWindow() && widget->windowType() == Qt::Popup)
        m_callbacks.finishComboPopupCycle(widget);
    if (auto *dialog = qobject_cast<QDialog *>(widget)) {
        hideContentDialogScrim(dialog);
        if (dialog->property("_winui_dialog_animating").toBool())
            m_callbacks.stopDialogAnimations(dialog);
    }
    return false;
}

bool StyleInteractionController::handleWinIdChange(QWidget *widget)
{
    // WinIdChange also fires while Qt destroys a platform window. Never
    // call a creating accessor on that path: it can republish the dying
    // HWND into QWidget's cache before Qt finishes destroying it.
    if (!widget->internalWinId())
        return false;
#ifdef Q_OS_WIN
    if (!IsWindow(reinterpret_cast<HWND>(widget->internalWinId())))
        return false;
#endif
    if (widget->isWindow() && widget->isVisible()
        && widget->property("_winui_backdrop").isValid()) {
        applyBackdrop(widget, static_cast<Backdrop>(widget->property("_winui_backdrop").toInt()));
    }
    if (qobject_cast<QDialog *>(widget) && widget->isWindow())
        applyDialogCaptionTheme(widget);
    return false;
}

bool StyleInteractionController::handleResize(QWidget *widget)
{
    // The DWM corner preference is resize-stable, but the legacy region
    // fallback is not. Re-apply it after every native popup resize so a
    // combo/menu cannot retain the old rounded region and clip its new
    // edges. Avoid creating a native handle during pre-show layout.
    if (widget->isWindow() && widget->windowType() == Qt::Popup && widget->windowHandle())
        applyPopupRoundedCorners(widget);
    // The Qt rounded mask is size-built: a post-show resize (actions
    // added/removed while the submenu is visible) would leave the old
    // mask clipping the new edges. Rebuild it here; setMask never
    // resizes, and pre-show resizes are harmless (Show rebuilds the
    // mask at the final size anyway). No handle guard needed: a Qt
    // mask never manufactures a native handle.
    if (auto *menu = qobject_cast<QMenu *>(widget);
        menu && menu->isWindow() && menu->windowType() == Qt::Popup)
        applyMenuRoundedMask(menu);
    if (widget->isWindow() && widget->windowType() == Qt::ToolTip) {
        // Qt only re-sizes a reused tip, so the template layout is applied on
        // every resize, not just the first Show.
        prepareTooltipLabel(qobject_cast<QLabel *>(widget));
        if (widget->windowHandle())
            applyTooltipRoundedCorners(widget);
    }
    return false;
}

bool StyleInteractionController::handleActionChanged(QWidget *widget)
{
    if (auto *menu = qobject_cast<QMenu *>(widget); menu && menu->isVisible()) {
        // Toggling a checkable action (gallery File/autoSave) repaints
        // only the toggled row by default, leaving the PE_PanelMenu
        // stroke region stale; the next reopen then shows a broken
        // edge/shadow. Repaint the full surface and re-apply the rounded
        // region. Neither changes geometry: update() never resizes, and
        // the region call rebuilds the same rounded rect (a no-op
        // offscreen, guarded by windowHandle so a hidden menu never
        // manufactures a native handle).
        menu->update();
        if (menu->windowHandle())
            applyPopupRoundedCorners(menu);
    }
    return false;
}

bool StyleInteractionController::handleDynamicPropertyChange(QWidget *widget, QEvent *event)
{
    const auto *change = static_cast<QDynamicPropertyChangeEvent *>(event);
    if (!change)
        return false;
    const QByteArray name = change->propertyName();
    if (name == Style::ToggleSwitchProperty) {
        if (auto *checkBox = qobject_cast<QCheckBox *>(widget))
            framePropertyRegistry().set(checkBox, togglePositionProperty,
                                        checkBox->isChecked() ? 1.0 : 0.0);
        widget->updateGeometry();
        widget->update();
    } else if (name == Style::ToggleSwitchOnTextProperty
               || name == Style::ToggleSwitchOffTextProperty) {
        widget->updateGeometry();
        widget->update();
    } else if (name == Style::SettingsCardProperty) {
        if (auto *frame = qobject_cast<QFrame *>(widget)) {
            if (widget->property(Style::SettingsCardProperty).toBool()) {
                m_callbacks.remember(frame, originalFrameShapeProperty, int(frame->frameShape()));
                frame->setFrameShape(QFrame::StyledPanel);
            } else if (widget->property(originalFrameShapeProperty).isValid()) {
                frame->setFrameShape(static_cast<QFrame::Shape>(
                        widget->property(originalFrameShapeProperty).toInt()));
                widget->setProperty(originalFrameShapeProperty, {});
            }
        }
        widget->updateGeometry();
        widget->update();
    } else if (name == Style::SettingsCardExpandedProperty) {
        if (settingsCardExpansionHost(widget) && !m_settingsCardStateWrites.contains(widget))
            setSettingsCardExpanded(widget, widget->property(name.constData()).toBool(), true);
    } else if (name == Style::ContentDialogProperty) {
        if (auto *dialog = qobject_cast<QDialog *>(widget);
            dialog && !qobject_cast<QMessageBox *>(dialog)) {
            if (dialog->property(Style::ContentDialogProperty).toBool()) {
                m_callbacks.prepareContentDialogState(dialog, m_callbacks.dark());
                m_callbacks.registerPaletteOwner(dialog);
            } else {
                m_callbacks.unregisterPaletteOwner(dialog);
                m_callbacks.restoreContentDialogState(dialog, true);
            }
        }
    } else if (name == Style::VerticalSpinButtonsProperty) {
        widget->updateGeometry();
        widget->update();
    } else if (name == Style::NavigationViewProperty) {
        if (auto *view = qobject_cast<QAbstractItemView *>(widget)) {
            view->viewport()->setProperty(Style::NavigationViewProperty,
                                          view->property(Style::NavigationViewProperty));
            if (view->property(Style::NavigationViewProperty).toBool())
                m_callbacks.prepareNavigationView(view);
            else
                m_callbacks.restoreNavigationView(view);
            view->viewport()->update();
        }
    }
    return false;
}

bool StyleInteractionController::eventFilter(QObject *watched, QEvent *event)
{
    auto *widget = qobject_cast<QWidget *>(watched);
    if (!widget)
        return false;

    switch (event->type()) {
    case QEvent::EnabledChange:
        return handleEnabledChange(widget);
    case QEvent::Paint:
        return handlePaint(widget);
    case QEvent::UpdateRequest:
        return handleUpdateRequest(widget);
    case QEvent::Enter:
        return handleEnter(widget);
    case QEvent::Leave:
        return handleLeave(widget);
    case QEvent::MouseButtonPress:
    // A rapid second click arrives as MouseButtonDblClick (QAbstractButton
    // still treats it as a press). Drive the same press animation instead of
    // leaving the second click without visual feedback.
    case QEvent::MouseButtonDblClick:
        return handleMousePress(widget, event);
    case QEvent::MouseMove:
        return handleMouseMove(widget, event);
    case QEvent::HoverMove:
        return handleHoverMove(widget, event);
    case QEvent::MouseButtonRelease:
        return handleMouseRelease(widget, event);
    case QEvent::Wheel:
        return handleWheel(widget, event);
    case QEvent::UngrabMouse:
        if (QComboBox *combo = editableComboForEditor(widget)) {
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
            combo->update();
        }
        if (auto *combo = qobject_cast<QComboBox *>(widget); combo && combo->isEditable()) {
            framePropertyRegistry().set(combo, editableComboEditorPressPendingProperty, false);
            combo->update();
        }
        return false;
    case QEvent::FocusIn:
        return handleFocusIn(widget, event);
    case QEvent::FocusOut:
        return handleFocusOut(widget);
    case QEvent::ToolTip:
        return showShortcutOverflowTooltip(widget, *static_cast<QHelpEvent *>(event), m_style);
    case QEvent::ReadOnlyChange:
        return handleReadOnlyChange(widget);
    case QEvent::ChildAdded:
    case QEvent::ChildRemoved:
        return handleLineEditHelperBirth(widget);
    case QEvent::KeyPress:
        return handleKeyPress(widget, event);
    case QEvent::KeyRelease:
        return handleKeyRelease(widget, event);
    case QEvent::Show:
        return handleShow(widget);
    case QEvent::WinIdChange:
        return handleWinIdChange(widget);
    case QEvent::Move:
        break;
    case QEvent::Resize:
        return handleResize(widget);
    case QEvent::ActionChanged:
        return handleActionChanged(widget);
    case QEvent::Hide:
        return handleHide(widget);
    case QEvent::DynamicPropertyChange:
        return handleDynamicPropertyChange(widget, event);
    default:
        break;
    }
    return false;
}

} // namespace WinUI3::Private
