// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include <winui3style/winui3global.h>

#include <QHash>
#include <QList>
#include <QPoint>
#include <QPointer>
#include <QSet>
#include <QVariant>

#include <functional>
#include <memory>

class QCheckBox;
class QDialog;
class QFrame;
class QLineEdit;
class QComboBox;
class QProgressBar;
class QScrollBar;
class QSlider;
class QAbstractItemView;
class QObject;
class QEvent;
class QToolBox;
class QToolBar;
class QToolButton;
class QVariantAnimation;
class QWidget;

namespace WinUI3 {

class Style;

namespace Private {

struct ToggleDragState
{
    QPoint pressPosition;
    bool candidate = false;
    bool dragging = false;
};

enum class InteractionMotion { Hover, Press, Focus };

// Exposed for the toolbar-toggle timing contract: the checked toolbar toggle
// shares the combo-popup item reselect duration.
WINUI3STYLE_EXPORT bool checkedToolbarToggle(const QWidget *widget);
WINUI3STYLE_EXPORT int interactionDuration(const QWidget *widget, InteractionMotion motion,
                                           bool active);

// The event filter is intentionally kept out of Style's rendering unit.  The
// callbacks are the small seam to StylePrivate: interaction code owns event
// routing, while StylePrivate continues to own animation and lifecycle state.
struct StyleInteractionCallbacks
{
    std::function<void(QWidget *, const char *, qreal, int)> animate;
    std::function<void(QWidget *, int)> beginButtonPress;
    std::function<void(QWidget *, int)> releaseButtonPress;
    std::function<void(QWidget *)> cancelButtonPress;
    std::function<void(QWidget *)> stopAnimations;
    std::function<void(QWidget *)> clearPointerInteraction;
    std::function<void(QScrollBar *)> cancelScrollBarTimer;
    std::function<void(QScrollBar *, int)> scheduleScrollBar;
    std::function<void(QSlider *)> scheduleSliderToolTip;
    std::function<void(QSlider *)> cancelSliderToolTip;
    std::function<void()> refreshProgressTimer;
    std::function<bool()> progressTimerActive;
    std::function<void(QComboBox *)> prepareComboPopupFirstFrame;
    std::function<void(QWidget *)> releaseComboChevron;
    std::function<void(QWidget *)> finishComboPopupCycle;
    std::function<QComboBox *(QWidget *)> comboForPopupWidget;
    std::function<void(QLineEdit *)> updateReadOnlyDeleteAffordance;
    std::function<void(QLineEdit *)> prepareLineEditHelperButtons;
    std::function<void(QDialog *, bool)> prepareContentDialogState;
    std::function<void(QDialog *)> stopDialogAnimations;
    std::function<void(QWidget *)> preparePopupSurface;
    std::function<void(QWidget *)> registerPopupPaletteOwners;
    std::function<void(QDialog *)> registerPaletteOwner;
    std::function<void(QDialog *)> unregisterPaletteOwner;
    std::function<void(QDialog *, bool)> restoreContentDialogState;
    std::function<void(QWidget *, const char *, const QVariant &)> remember;
    std::function<void(QAbstractItemView *)> prepareNavigationView;
    std::function<void(QAbstractItemView *)> restoreNavigationView;
    std::function<bool()> dark;

    bool *keyboardInput = nullptr;
    QHash<QCheckBox *, ToggleDragState> *toggleDragStates = nullptr;
};

class StyleInteractionController final
{
public:
    StyleInteractionController(Style *style, StyleInteractionCallbacks callbacks);
    ~StyleInteractionController();

    bool eventFilter(QObject *watched, QEvent *event);
    void watchToolBox(QToolBox *box);
    void forgetComboPress(QComboBox *combo);
    void stopSettingsCardAnimation(QWidget *card);

private:
    void cancelComboPress(QComboBox *combo, bool releaseMouse);
    // R1 pointer group: one handler per pointer event type, extracted from
    // the eventFilter switch by pure code motion. Each returns true when the
    // event is consumed, false to let Qt continue the dispatch.
    bool handleEnter(QWidget *widget);
    bool handleLeave(QWidget *widget);
    bool handleMousePress(QWidget *widget, QEvent *event);
    bool handleMouseMove(QWidget *widget, QEvent *event);
    bool handleHoverMove(QWidget *widget, QEvent *event);
    bool handleMouseRelease(QWidget *widget, QEvent *event);
    bool handleWheel(QWidget *widget, QEvent *event);
    // R2 focus/key group: same pure-motion extraction for focus, read-only
    // affordance, line-edit helper lifecycle and key handling.
    bool handleFocusIn(QWidget *widget, QEvent *event);
    bool handleFocusOut(QWidget *widget);
    bool handleReadOnlyChange(QWidget *widget);
    bool handleLineEditHelperBirth(QWidget *widget);
    bool handleKeyPress(QWidget *widget, QEvent *event);
    bool handleKeyRelease(QWidget *widget, QEvent *event);
    // R3 lifecycle group: state resets, paint takeover, show/hide surface
    // sync, native-handle tracking and dynamic property routing.
    bool handleEnabledChange(QWidget *widget);
    bool handlePaint(QWidget *widget);
    bool handleUpdateRequest(QWidget *widget);
    bool handleShow(QWidget *widget);
    bool handleHide(QWidget *widget);
    bool handleWinIdChange(QWidget *widget);
    bool handleResize(QWidget *widget);
    bool handleActionChanged(QWidget *widget);
    bool handleDynamicPropertyChange(QWidget *widget, QEvent *event);
    // Stock SettingsExpander: click/keyboard collapse, with the animation
    // owned here so no compiled SettingsCard widget is required.
    void setSettingsCardExpanded(QWidget *card, bool expand, bool animate);

    Style *m_style = nullptr;
    StyleInteractionCallbacks m_callbacks;
    QHash<QComboBox *, QMetaObject::Connection> m_comboPressStates;
    QHash<QWidget *, QPointer<QVariantAnimation>> m_settingsCardExpansions;
    QHash<QWidget *, QMetaObject::Connection> m_settingsCardDestroyConnections;
    QSet<QWidget *> m_settingsCardStateWrites;
    // QPointer, not raw: a QToolBox can outlive the controller when the style
    // is torn down before the gallery's widgets, and the destroyed() signal
    // would otherwise remove from freed memory.
    QList<QPointer<QToolBox>> m_toolBoxes;
    std::shared_ptr<bool> m_alive;
};

} // namespace Private
} // namespace WinUI3
