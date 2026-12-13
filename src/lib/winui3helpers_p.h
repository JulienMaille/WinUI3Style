// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

// Small, pure widget-classification and frame-state helpers shared by the
// per-element renderer translation units. Previously every TU kept its own
// copy in an anonymous namespace; the copies had started to drift, so they
// now live here as the single definition.

#include "winui3backdrop_p.h"
#include "winui3frameproperties_p.h"
#include "winui3paintmemo_p.h"
#include "winui3style_properties_p.h"
#include "winui3tokens_p.h"

#include <winui3style/winui3style.h>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QDockWidget>
#include <QStyleOptionDockWidget>
#include <QGuiApplication>
#include <QKeySequenceEdit>
#include <QLayout>
#include <QLineEdit>
#include <QPalette>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadioButton>
#include <QRect>
#include <QString>
#include <QTabWidget>
#include <QToolButton>
#include <QWidget>

namespace WinUI3::Private {

// Animated progress for a transient frame state (hover, press, focus...).
inline qreal progress(const QWidget *widget, const char *name, qreal fallback = 0.0)
{
    return framePropertyRegistry().real(widget, name, fallback);
}
// Qt reports the Wayland frontend as "wayland", "wayland-egl" or
// "wayland/xcb" depending on how the platform plugin was loaded, so the
// capability gate below matches the family, never one spelling.
inline bool waylandPlatform(const QString &platformName)
{
    return platformName.startsWith(QLatin1String("wayland"));
}

// Toplevel effects the open animations (and the combo press-to-release
// handoff) depend on, and which not every compositor implements:
//   * windowOpacity: QPlatformWindow::setOpacity warns "This plugin does not
//     support setting window opacity"; XCB implements it, Wayland does not.
//   * grabMouse() on a non-popup surface: QWaylandWindow warns "This plugin
//     supports grabbing the mouse only for popup windows".
// Skipping the popup slide also keeps the style from calling move() before
// the compositor delivered the first configure, which is where the first open
// landed on the wrong height (issue #27, Wayland only, second open correct).
// Offscreen takes the same road: no compositor, and captures/tests assert
// exact first-frame geometry.
inline bool toplevelWindowEffectsUnsupported(const QString &platformName)
{
    return waylandPlatform(platformName) || platformName == QLatin1String("offscreen");
}

inline bool toplevelWindowEffectsUnsupported()
{
    return toplevelWindowEffectsUnsupported(QGuiApplication::platformName());
}

// A QCheckBox promoted to WinUI's ToggleSwitch control.
inline bool toggleSwitch(const QWidget *widget)
{
    return qobject_cast<const QCheckBox *>(widget)
            && widget->property(Style::ToggleSwitchProperty).toBool();
}

inline bool verticalSpinButtons(const QWidget *widget)
{
    return qobject_cast<const QAbstractSpinBox *>(widget)
            && widget->property(Style::VerticalSpinButtonsProperty).toBool();
}

inline bool spinBoxEditor(const QWidget *widget)
{
    return qobject_cast<const QLineEdit *>(widget)
            && qobject_cast<const QAbstractSpinBox *>(widget->parentWidget());
}

inline bool comboBoxEditor(const QWidget *widget)
{
    return qobject_cast<const QLineEdit *>(widget)
            && qobject_cast<const QComboBox *>(widget->parentWidget());
}

inline bool dockTitleBarWidget(const QWidget *widget)
{
    return widget && widget->property(dockTitleBarProperty).toBool()
            && qobject_cast<const QDockWidget *>(widget->parentWidget());
}

inline void dockTitleStyleOption(const QWidget *title, QStyleOptionDockWidget *option)
{
    const auto *dock = qobject_cast<const QDockWidget *>(title->parentWidget());
    option->initFrom(dock);
    option->rect = title->rect();
    option->title = dock->windowTitle();
    const QString marker = QStringLiteral("[*]");
    const QString modified = dock->isWindowModified()
                    && dock->style()->styleHint(QStyle::SH_TitleBar_ModifyNotification, nullptr,
                                                dock)
            ? QWidget::tr("*")
            : QString();
    for (int start = option->title.indexOf(marker); start != -1;) {
        int end = start + marker.size();
        while (option->title.indexOf(marker, end) == end)
            end += marker.size();
        const int count = (end - start) / marker.size();
        const QString replacement = marker.repeated(count / 2) + (count % 2 ? modified : QString());
        option->title.replace(start, end - start, replacement);
        start = option->title.indexOf(marker, start + replacement.size());
    }
    option->closable = dock->features() & QDockWidget::DockWidgetClosable;
    option->floatable = dock->features() & QDockWidget::DockWidgetFloatable;
    option->movable = dock->features() & QDockWidget::DockWidgetMovable;
    option->verticalTitleBar = dock->features() & QDockWidget::DockWidgetVerticalTitleBar;
}

// The private QLineEdit that QKeySequenceEdit lays over its whole surface.
// The recorder exposes no style entry for the sequence text, so the TextBox
// panel paints the keycaps itself and SE_LineEditContents returns an empty
// slot for this editor. Detected by parent class, not by the private child
// object name, so it survives Qt version changes.
inline bool keySequenceEditor(const QWidget *widget)
{
    return qobject_cast<const QLineEdit *>(widget)
            && qobject_cast<const QKeySequenceEdit *>(widget->parentWidget());
}

// The trailing clear/completer button inside a QLineEdit.
inline bool textBoxHelperButton(const QWidget *widget)
{
    if (!widget)
        return false;
    return qobject_cast<const QAbstractButton *>(widget)
            && qobject_cast<const QLineEdit *>(widget->parentWidget());
}
// Whether a button-like surface pulses on press (all of them except the
// discrete TextBox helper button).
inline bool buttonPressPulse(const QWidget *widget)
{
    return !textBoxHelperButton(widget)
            && (qobject_cast<const QPushButton *>(widget)
                || qobject_cast<const QToolButton *>(widget)
                // A 250 ms RadioButton state transition can otherwise be
                // reversed before producing a painted frame during rapid clicks.
                || qobject_cast<const QRadioButton *>(widget));
}

// Stock SettingsExpander composition (no compiled widget): the card is a
// QFrame carrying winuiSettingsCard, and its collapsible content is the direct
// child that carries winuiSettingsCardExpansion. The QToolBox/Expander header
// chevron is painted by the style, so the card needs no child label for it.
// The expansion child stays visible at height 0 when collapsed, which keeps
// its layout position (and thus the header's bottom edge) stable for hit
// testing and painting.
inline QWidget *settingsCardExpansionHost(const QWidget *card)
{
    if (!card || !card->property(Style::SettingsCardProperty).toBool())
        return nullptr;
    const auto children = card->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget *child : children) {
        if (child->property(Style::SettingsCardExpansionProperty).toBool())
            return child;
    }
    return nullptr;
}

// Height of the clickable/painted header: the expansion child sits directly
// below it, so its y position is the header's bottom edge in both states.
inline int settingsCardHeaderHeight(const QWidget *card)
{
    const QWidget *host = settingsCardExpansionHost(card);
    if (!host)
        return 0;
    if (host->isVisible() && host->y() > 0)
        return host->y();
    return card->height();
}

// The compiled SettingsCard exposes the same seam through its private host
// name; keep both paths interactive so existing compositions are unchanged.
inline bool settingsCardInteractive(const QWidget *card)
{
    if (!card || !card->property(Style::SettingsCardProperty).toBool())
        return false;
    if (settingsCardExpansionHost(card))
        return true;
    const QWidget *host =
            card->findChild<QWidget *>(QStringLiteral("_winui_settings_card_expandableHost"));
    return host && host->layout() && host->layout()->count() > 0;
}

// Backdrop erase policy (single strategy; mapping first per METHODOLOGY section 1).
// Every painter that covers a live material with a fill follows one recipe below.
// The gate (paintsDirectlyOnBackdrop) is shared; only the recipe differs by
// surface kind. New painters must pick a recipe here, never hand-roll a
// CompositionMode_Source path at the call site.
//
// Recipe 1, erase-then-fill (default): eraseForBackdrop, then paint the fill.
//   Buttons, combo/spin/slider/scrollbar frames, PE_Widget islands, CE labels,
//   CC_ToolButton/CC_GroupBox, item rows, dock panels, navigation rows,
//   tab-pane cards (PE_FrameTabWidget lays veiledCard(t.layer) over the
//   material, the group-card recipe).
// Recipe 2, erase-means-transparent: eraseForBackdrop, then return with no
//   fill. Menu-bar rest state, subtle-at-rest buttons outside group cards.
// Recipe 3, Source-composite of the translucent surface (acrylic popups only):
//   clearForBackdropFill. Menu item hover/pressed pills over a composited
//   acrylic presenter: the native erase is a no-op there, so the already
//   translucent surface roles are Source-blended explicitly and the pill
//   composites exactly one SubtleFill layer.
// Focus visuals only appear after actual keyboard interaction.
inline bool keyboardFocusVisible(const QWidget *widget)
{
    return widget && framePropertyRegistry().value(widget, focusVisibleProperty).toBool();
}

// Preserve QVariant's existing bool conversion as well as the named surfaces.
inline bool isContentLayerSurface(const QVariant &surface, const QString &name)
{
    return surface.toBool() || name.compare(QLatin1String("content"), Qt::CaseInsensitive) == 0
            || name.compare(QLatin1String("layer"), Qt::CaseInsensitive) == 0;
}

inline bool isContentLayerSurface(const QVariant &surface)
{
    return isContentLayerSurface(surface, surface.toString());
}

// Card surfaces that own their fill by design: the backdrop sync never
// transparentizes them, and a child that paints straight onto the material by
// the shared gate must never Source-clear their fill (the slider/scrollbar
// card guard, extended to the PE_Widget erase path and the sync). Structural
// only — no Window-alpha check: group cards inherit the island's zero-alpha
// Window role while still painting their Base-derived fill, so an alpha test
// would misread a live card as translucent and let the erase through.
inline bool isCardSurface(const QWidget *widget)
{
    if (!widget)
        return false;
    if (qobject_cast<const QGroupBox *>(widget))
        return true;
    // WinUI3::SettingsCard derives from QFrame; both the promoted widget and
    // any .ui-declared winuiSettingsCard marker stay opaque.
    if (widget->property(Style::SettingsCardProperty).toBool())
        return true;
    const QString name = widget->objectName();
    if (qobject_cast<const QCalendarWidget *>(widget))
        return true;
    if (name.compare(QStringLiteral("persistentCalendar"), Qt::CaseSensitive) == 0)
        return true;
    // TabView card: the QTabWidget pane frame is a card (PE_FrameTabWidget
    // lays veiledCard(t.layer)), and each direct page inherits that surface.
    if (qobject_cast<const QTabWidget *>(widget))
        return true;
    return qobject_cast<const QTabWidget *>(widget->parentWidget()) != nullptr;
}

// Shared ancestor walk to the widget's own window for the backdrop-scope
// predicates below. One traversal, no per-site hand-rolled loop: callers
// only supply the predicate. includeWindow preserves the two historical
// stop rules (card walks test the window itself, scope walks stop before
// it); the window-differ break keeps popups on their own surface.
template <typename Predicate>
inline bool anyAncestorToWindow(const QWidget *widget, Predicate predicate,
                                bool includeWindow = false)
{
    if (!widget)
        return false;
    const QWidget *surface = widget->window();
    if (!surface)
        return false;
    for (const QWidget *ancestor = widget->parentWidget(); ancestor;
         ancestor = ancestor->parentWidget()) {
        if (ancestor->window() != surface)
            break;
        if (!includeWindow && ancestor == surface)
            break;
        if (predicate(ancestor))
            return true;
    }
    return false;
}

// True when an ancestor card owns the surface this widget would erase. The
// walk is structural for the same reason as isCardSurface above: a group
// card under a transparentized island carries the island's zero-alpha Window
// role, yet its Base-derived fill still has to survive every child paint
// (the mica-mode hole in the Collections/Dialogs cards). The walk stops at
// the widget's own window: a popup (menu parented to an in-card widget) is
// a separate backing-store surface and never inherits the main window's
// card decision.
inline bool insideOpaqueCard(const QWidget *widget)
{
    return anyAncestorToWindow(
            widget, [](const QWidget *ancestor) { return isCardSurface(ancestor); }, true);
}

// Tone a child must Source-rebuild after erasing its rect over an opaque card.
// Group cards and tab panes use the Base veil. SettingsCard uses Button
// (see CE_ShapedFrame). The nearest painted card determines the refill.
inline QColor cardRefillToneFor(const QWidget *widget, bool onBackdrop)
{
    if (!widget)
        return QColor();
    const QWidget *window = widget->window();
    for (const QWidget *card = widget->parentWidget(); card && card->window() == window;
         card = card->parentWidget()) {
        if (card->property(WinUI3::Style::SettingsCardProperty).toBool())
            return veiledCard(card->palette().color(QPalette::Active, QPalette::Button),
                              onBackdrop);
        if (qobject_cast<const QGroupBox *>(card))
            return cardRefillTone(card->palette(), onBackdrop);
        if (const auto *tabs = qobject_cast<const QTabWidget *>(card);
            tabs && !tabs->documentMode())
            return cardRefillTone(tabs->palette(), onBackdrop);
    }
    return cardRefillTone(widget->palette(), onBackdrop);
}

// True when the widget is a delegate editor hosted by an item-view
// viewport (Designer property-editor value column, table editors): its
// translucent fill would otherwise composite over the stale cell glyphs
// painted underneath it in the same frame.
inline bool insideItemViewViewport(const QWidget *widget)
{
    if (!widget)
        return false;
    for (const QWidget *ancestor = widget->parentWidget(); ancestor;
         ancestor = ancestor->parentWidget()) {
        if (const auto *view = qobject_cast<const QAbstractItemView *>(ancestor->parentWidget());
            view && view->viewport() == ancestor)
            return true;
    }
    return false;
}

// Surface a delegate editor sits on, for Source-erasing its rect before the
// translucent editor fill: without the erase, stale cell glyphs ghost
// through the fill between frames. Cards rebuild their veil; item-view
// cells sit on the Base-over-Window composite.
inline QColor editorBackingColor(const QWidget *widget, const QPalette &palette)
{
    QColor window = palette.color(QPalette::Window);
    window.setAlpha(255);
    if (insideOpaqueCard(widget)) {
        const QColor tone = cardRefillToneFor(widget, false);
        QColor composed = mix(window, tone, tone.alphaF());
        composed.setAlpha(255);
        return composed;
    }
    const QColor base = palette.color(QPalette::Base);
    QColor composed = mix(window, base, base.alphaF());
    composed.setAlpha(255);
    return composed;
}

inline void eraseEditorRect(QPainter *painter, const QWidget *widget, const QRect &rect,
                            const QPalette &palette)
{
    // Clip to the editor's rounded surface: corners keep whatever surface
    // the parent painted there (transparent in widget grabs).
    QPainterPath clip;
    clip.addRoundedRect(QRectF(rect), ControlRadius, ControlRadius);
    painter->save();
    painter->setClipPath(clip, Qt::IntersectClip);
    painter->setCompositionMode(QPainter::CompositionMode_Source);
    painter->fillRect(rect, editorBackingColor(widget, palette));
    painter->restore();
}

// True for the viewport of a scroll area inside an opaque card
// (reviewer 2026-10-06 tree-selection overlay): the viewport's auto-filled
// Base layer would double over the card veil (white@128 over white@128
// reads 192), so the sync stops the autofill and the viewport repaints the
// card tone itself (erase + Source refill, smear-safe). Roles stay intact
// for tone reads; popups never match (separate windows). NavigationView
// views keep their own opaque recipe and are excluded here as in the sync.
inline bool isCardViewport(const QWidget *widget)
{
    if (!widget)
        return false;
    const auto *area = qobject_cast<const QAbstractScrollArea *>(widget->parentWidget());
    if (!area || area->viewport() != widget)
        return false;
    if (area->property(Style::NavigationViewProperty).toBool())
        return false;
    return insideOpaqueCard(widget);
}

// True only when the widget paints straight onto the window surface: either
// a live DWM material or an opaque window fill. Walk the parent chain for an
// intervening opaque content/layer surface and stop there: a child control
// must never Source-clear over an opaque island fill, otherwise it punches a
// hole through that surface. A translucent island (zero-alpha Window role)
// has no fill to punch through, so the walk continues past it: children
// above a live material must clear to transparent on every paint, otherwise
// scroll/hover/animation frames accumulate as permanent smear (the island
// itself almost never repaints, so its own erase cannot cover them). The
// walk starts at the parent, so the translucent island's own PE_Widget clear
// (the island erase, gated on its zero-alpha Window role) is unaffected.
// Critical subtlety: an opaque window ignores the backing store's alpha
// channel at presentation, so clearing there is always safe and required for
// animation frames not to accumulate. On a translucent window the alpha is
// presented, so clearing is allowed strictly when the compositor owns the
// material (Composited): clearing over a painted fallback, a failed DWM
// call, or pre-composited first frames reveals black or stale pixels instead
// of wallpaper tint.
inline bool paintsDirectlyOnBackdrop(const QWidget *widget)
{
    if (!widget)
        return false;
    const QWidget *win = widget->window();
    if (!win)
        return false;
    // Explicit enabled check: a present-but-None (0) "_winui_backdrop"
    // property means the backdrop is disabled and must never enable
    // Source-clear (isValid alone would still punch holes). The raw value is
    // memoized only when the style's event filter observes the window.
    int backdropValue = 0;
    if (std::optional<int> memoized = Private::memoizedWindowBackdrop(win))
        backdropValue = *memoized;
    else {
        backdropValue = win->property(Private::backdropStateProperty).toInt();
        Private::memoizeWindowBackdrop(win, backdropValue);
    }
    if (backdropValue <= static_cast<int>(Backdrop::None))
        return false;
    if (win->testAttribute(Qt::WA_TranslucentBackground)
        && backdropEffectiveSurface(win) != BackdropSurface::Composited)
        return false;
    // Self-check: the ancestor walk below starts at parentWidget(), so
    // without this an opaque content/layer island reports true for itself
    // and Source-clears over its own opaque fill (hole punch). Opaque
    // self never paints directly on the backdrop; a translucent self
    // (zero-alpha Window role, the island erase) falls through so the
    // walk above still resolves the backdrop source.
    if (isContentLayerSurface(widget->property(Style::SurfaceProperty))) {
        if (widget->palette().color(QPalette::Window).alpha() != 0)
            return false;
    }
    for (const QWidget *parent = widget->parentWidget(); parent && parent != win;
         parent = parent->parentWidget()) {
        if (isContentLayerSurface(parent->property(Style::SurfaceProperty))) {
            // Translucent islands are the material surface itself: no fill to
            // punch through, keep walking so children clear every frame.
            if (parent->palette().color(QPalette::Window).alpha() == 0)
                continue;
            return false;
        }
    }
    return true;
}
// Source-clear one rect over a live material, gated on paintsDirectlyOnBackdrop.
// Every painter below that lays a fill over a translucent island must call this
// first: Qt keeps backing-store rows between frames (blit + partial expose),
// so a fill without erase re-blends over stale rows (white hover fields,
// gray bands, retained scroll rows; only a resize heals). Returns true when
// the erase ran. painters that only lay text/glyphs over an already-erased
// rect (labels, item delegates) must NOT call it. Pass the fill radius to
// clip the clear inside the painted shape (antialiased corners outside the
// rounded rect would otherwise keep transparent-black dots).
inline bool eraseForBackdrop(QPainter *painter, const QWidget *widget, const QRect &rect,
                             qreal radius = 0.0)
{
    if (!painter || !paintsDirectlyOnBackdrop(widget))
        return false;
    painter->save();
    if (radius > 0.0) {
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect), radius, radius);
        // Intersect, never replace: hover/scroll repaints arrive with a
        // dirty-region clip already set. Replacing it widens the Source
        // clear to the full widget rect and wipes sibling content (the
        // hover-vanish: backpanel painted over widgets on live Mica).
        painter->setClipPath(clip, Qt::IntersectClip);
    }
    painter->setCompositionMode(QPainter::CompositionMode_Source);
    painter->fillRect(rect, Qt::transparent);
    painter->restore();
    return true;
}

// Card branch of recipe 1 (erase-then-fill): Source-clear the rect over the
// live material, then rebuild the card tone the erase just dropped so a
// translucent fill composites over the veil instead of alpha 0. Outside a
// card the bare erase stands (recipe-2 material reveal) and the function
// still returns true: every caller below branches on "erase ran" first and
// decides itself whether to return or fall through. The tone is a parameter:
// control surfaces rebuild cardRefillTone (Active Base, never a faint
// Disabled role), faint roles keep their own alpha. Source (not SourceOver):
// the rect was just cleared, so replacing is exact and can never double a
// card fill the parent already laid (128 over 128 would read 192).
inline bool eraseForBackdropWithCardRefill(QPainter *painter, const QWidget *widget,
                                           const QRect &rect, const QColor &tone)
{
    if (!eraseForBackdrop(painter, widget, rect))
        return false;
    if (!insideOpaqueCard(widget))
        return true;
    painter->save();
    painter->setCompositionMode(QPainter::CompositionMode_Source);
    painter->fillRect(rect, tone);
    painter->restore();
    return true;
}

inline void eraseForBackdropWithCardRefill(QPainter *painter, const QWidget *widget,
                                           const QRect &rect)
{
    if (!eraseForBackdrop(painter, widget, rect) || !insideOpaqueCard(widget))
        return;
    painter->save();
    painter->setCompositionMode(QPainter::CompositionMode_Source);
    painter->fillRect(rect, cardRefillToneFor(widget, true));
    painter->restore();
}

// Recipe 3 implementation: Source-blend the translucent popup surface so a
// state pill composites exactly one layer over acrylic. Gated the same way
// as eraseForBackdrop; returns true when the fill ran. Pass the popup
// surface radius to clip the Source fill inside the rounded surface: the
// row rect is square, so an unclipped fill overpaints the surface corner
// cutouts with a square halo. Same intersect-not-replace clip contract as
// eraseForBackdrop.
inline bool clearForBackdropFill(QPainter *painter, const QWidget *widget, const QRect &rect,
                                 const QColor &fill, qreal radius = 0.0)
{
    if (!painter || !paintsDirectlyOnBackdrop(widget))
        return false;
    painter->save();
    if (radius > 0.0) {
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect), radius, radius);
        // Intersect, never replace: see eraseForBackdrop.
        painter->setClipPath(clip, Qt::IntersectClip);
    }
    painter->setCompositionMode(QPainter::CompositionMode_Source);
    painter->fillRect(rect, fill);
    painter->restore();
    return true;
}
} // namespace WinUI3::Private
