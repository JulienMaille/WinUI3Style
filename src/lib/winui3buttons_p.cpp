// SPDX-License-Identifier: LGPL-2.1-or-later
#include "winui3buttons_p.h"

#include "winui3paint_p.h"
#include "winui3frameproperties_p.h"
#include "winui3geometry_p.h"
#include "winui3helpers_p.h"
#include "winui3style_properties_p.h"
#include "winui3surfaces_p.h"
#include "winui3lineedithelpers_p.h"
#include "winui3tokens_p.h"

#include <winui3style/winui3icons.h>
#include <winui3style/winui3style.h>

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QCommandLinkButton>
#include <QFontMetrics>
#include <QGroupBox>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QStyleOptionButton>
#include <QStyleOptionFrame>
#include <QStyleOptionToolButton>
#include <QThread>
#include <QToolBar>
#include <QToolButton>
#include <QVariant>

#include <array>
#include <cmath>
#include <optional>

namespace WinUI3::Private {
using namespace PaintPrivate;

namespace {

QRectF devicePixelCenteredRect(const QPainter *painter, const QRectF &rect)
{
    if (!painter || rect.isEmpty())
        return rect;
    bool invertible = false;
    const QTransform device = painter->deviceTransform();
    const QTransform logical = device.inverted(&invertible);
    if (!invertible)
        return rect;
    QRectF pixels = device.mapRect(rect);
    pixels.setLeft(std::floor(pixels.left()) + 0.5);
    pixels.setTop(std::floor(pixels.top()) + 0.5);
    pixels.setRight(std::ceil(pixels.right()) - 0.5);
    pixels.setBottom(std::ceil(pixels.bottom()) - 0.5);
    return logical.mapRect(pixels);
}

// The combo-popup selection marker is rasterized on whole device pixels in
// its thin axis: three fully covered rows with a soft 1.5 px cap at each
// long-axis end. The toolbar surface rect is device-pixel-*centred*, which
// would smear the marker's 3 px thickness over four half-covered rows. Shift
// only the thin axis back to a whole device pixel and leave the long axis on
// centres, exactly as the popup marker does.
QRectF snapSelectionMarkerThinAxis(const QPainter *painter, const QRectF &rect)
{
    if (!painter || rect.isEmpty())
        return rect;
    bool invertible = false;
    const QTransform device = painter->deviceTransform();
    const QTransform logical = device.inverted(&invertible);
    if (!invertible)
        return rect;
    QRectF pixels = device.mapRect(rect);
    pixels.translate(0.0, std::floor(pixels.top()) - pixels.top());
    return logical.mapRect(pixels);
}

QRectF editorClearSurfaceRect(const QRect &editorRect, const QRect &buttonRect,
                              Qt::LayoutDirection direction)
{
    const qreal left = direction == Qt::RightToLeft ? buttonRect.left() : buttonRect.right() - 25.0;
    return QRectF(editorRect.left() + left, editorRect.top() + 4.0, 26.0,
                  editorRect.height() - 8.0);
}

void drawEditorScopedClearSurface(const QStyleOption *option, QPainter *painter,
                                  const QLineEdit *lineEdit, const QColor &fill)
{
    const auto *button = lineEditClearButton(lineEdit);
    if (!option || !painter || !lineEdit || !button)
        return;
    const QRectF surface =
            editorClearSurfaceRect(option->rect, button->geometry(), option->direction);
    if (!surface.isEmpty())
        roundedRect(painter, surface, fill, Qt::transparent, ControlRadius);
}

} // namespace

bool eraseButtonFamilyBackdrop(QStyle::ControlElement element, const QStyleOption *option,
                               QPainter *painter, const QWidget *widget)
{
    if (element != QStyle::CE_PushButton && element != QStyle::CE_PushButtonLabel
        && element != QStyle::CE_CheckBox && element != QStyle::CE_CheckBoxLabel
        && element != QStyle::CE_RadioButton && element != QStyle::CE_RadioButtonLabel
        && element != QStyle::CE_ToolButtonLabel)
        return false;
    if (!option || !painter)
        return false;
    // Same erase as the PE_Widget path: any control painting straight onto the
    // live material through a translucent island must rebuild from
    // transparent first. CE paths never reach the PE_Widget branch, so the
    // scroll-shifted pixels they leave behind smear exactly like the
    // unguarded viewport case. The gate excludes opaque islands and
    // non-Composited fallbacks, so unrelated controls are untouched.
    //
    // This must run even when the widget sits inside an opaque card, because
    // the card tone it just cleared is rebuilt here (the button Fix-B
    // mirror): without the refill the indicator/text paint leaves alpha 0.
    eraseForBackdropWithCardRefill(painter, widget, option->rect);
    return true;
}

// Button panels (PushButton / ToolButton): role-driven fill, backdrop
// recipes, toolbar/text-helper surface geometry.
static bool drawButtonPanelPrimitive(QStyle::PrimitiveElement element, const QStyleOption *option,
                                     QPainter *painter, const QWidget *widget, const Tokens &t,
                                     ControlRole role)
{
    const bool enabled = option->state & QStyle::State_Enabled;
    const bool hovered = enabled && (option->state & QStyle::State_MouseOver);
    const bool pressed = enabled && (option->state & QStyle::State_Sunken);
    const qreal hover = enabled ? progress(widget, hoverProperty, hovered ? 1.0 : 0.0) : 0.0;
    // State_Sunken is the authoritative instantaneous state. The property is
    // an animation/pulse cache and can briefly still contain zero when Qt has
    // entered the pressed state (notably on rapid press/reversal sequences).
    const qreal press = enabled
            ? qMax(progress(widget, pressProperty, pressed ? 1.0 : 0.0), pressed ? 1.0 : 0.0)
            : 0.0;

    // Qt carries the flat affordance in the style option, not in the role:
    // QPushButton sets QStyleOptionButton::Flat from isFlat(), while
    // QToolButton sets State_AutoRaise from autoRaise(). A flat QPushButton
    // already resolves to the Subtle role through controlRole; the option
    // path covers explicit-Standard flat buttons and option-only painting
    // with no widget to inspect.
    //
    // autoRaise is different: it is frameless until the pointer enters,
    // then draws the normal Standard button frame (rest fill and stroke,
    // pressed while held) exactly as a non-autoRaise button does. An
    // explicit winuiControlRole keeps its own chrome.
    //
    // State_AutoRaise alone is not enough: Qt's internal
    // QDockWidgetTitleButton also sets it while intentionally keeping the
    // Fluent dock chrome at rest. Only a real QToolButton (or an option-only
    // paint that has no widget to inspect) opts into the frameless surface.
    const auto *buttonOption = qstyleoption_cast<const QStyleOptionButton *>(option);
    const bool autoRaise = (option->state & QStyle::State_AutoRaise)
            && (!widget || qobject_cast<const QToolButton *>(widget));
    const bool autoRaiseSurface = autoRaise && role == ControlRole::Standard;
    const bool flatSurface = !autoRaise && role == ControlRole::Standard && buttonOption
            && (buttonOption->features & QStyleOptionButton::Flat);
    const QWidget *parent = widget ? widget->parentWidget() : nullptr;
    const bool calendarPopupButton = parent
            && parent->objectName() == QStringLiteral("qt_calendar_navigationbar")
            && parent->parentWidget() && parent->parentWidget()->inherits("QCalendarWidget")
            && role == ControlRole::Subtle;
    // Calendar buttons sit on a tinted popup, not bare Mica. Restore
    // exactly one effective surface layer before the unchanged state
    // overlay; an idle Source-clear would punch a button-shaped hole.
    if (calendarPopupButton) {
        const QColor surface = widget->window()->windowType() == Qt::Popup
                ? widget->window()->palette().color(QPalette::Window)
                : parent->palette().color(QPalette::Window);
        if (!clearForBackdropFill(painter, widget, option->rect, surface))
            painter->fillRect(option->rect, surface);
    }
    // Generic Subtle clearing would punch a command-shaped hole through a veiled dock title.
    const bool dockTitleButton = dockTitleBarWidget(parent);
    if (dockTitleButton)
        clearForBackdropFill(painter, widget, option->rect,
                             cardRefillTone(parent->palette(), paintsDirectlyOnBackdrop(parent)));
    // Subtle-at-rest is the WinUI no-fill case: the parent surface must
    // show straight through. Erase the hover ghost, then repaint the
    // parent card tone when inside a group card (directly on the
    // material transparent is correct). Interactive states keep the
    // standard erase-then-fill path below.
    if (!calendarPopupButton && !dockTitleButton
        && (flatSurface || autoRaiseSurface || role == ControlRole::Subtle
            || role == ControlRole::Navigation)
        && paintsDirectlyOnBackdrop(widget)
        && !(option->state & (QStyle::State_MouseOver | QStyle::State_Sunken | QStyle::State_On))
        && progress(widget, hoverProperty, 0.0) < 0.01
        && progress(widget, pressProperty, 0.0) < 0.01) {
        eraseForBackdrop(painter, widget, option->rect, ControlRadius);
        for (const QWidget *ancestor = widget ? widget->parentWidget() : nullptr; ancestor;
             ancestor = ancestor->parentWidget()) {
            if (!qobject_cast<const QGroupBox *>(ancestor))
                continue;
            roundedRect(painter, QRectF(option->rect), cardRefillToneFor(widget, true),
                        Qt::transparent, ControlRadius);
            break;
        }
        return true;
    }
    // The private clear button of a QLineEdit must not paint its own
    // small hover surface: PE_PanelLineEdit already paints the
    // editor-scoped full-height clear surface, so a per-button surface
    // shows up as an unwanted little square around the glyph.
    if (const auto *widgetButton = qobject_cast<const QAbstractButton *>(widget)) {
        if (const auto *lineEdit = qobject_cast<const QLineEdit *>(widgetButton->parentWidget())) {
            if (lineEditClearButton(lineEdit) == widgetButton)
                return true;
        }
    }
    // A translucent QWidget backing store retains previous SourceOver
    // pixels. Rebuild button frames from transparent when the button sits
    // directly on DWM Mica; otherwise repeated hover frames accumulate
    // into a visible ghost. Opaque content/layer ancestors are excluded.
    // No radius clip: the fill below repaints the full frame shape every
    // pass, so a clipped erase would leave stale hover pixels outside
    // the rounded path (the accumulate-contract failure).
    // Card-tone rebuild after the erase (Dialogs-page band defect):
    // eraseForBackdropWithCardRefill covers the erase, the in-card
    // refill and the erased/unerased fallthrough below.
    if (!calendarPopupButton && !dockTitleButton)
        eraseForBackdropWithCardRefill(painter, widget, option->rect);
    const bool textHelper = textBoxHelperButton(widget);
    const bool toolbarButton = element == QStyle::PE_PanelButtonTool && widget
            && qobject_cast<const QToolBar *>(widget->parentWidget());
    // Subtle toolbar buttons intentionally have a transparent resting
    // fill. On a native backdrop that transparency cannot erase the
    // previous animated hover frame, so restore the declared opaque
    // parent surface before painting the new state.
    if (element == QStyle::PE_PanelButtonTool && widget && widget->parentWidget()
        && widget->parentWidget()->property(Style::SurfaceProperty).isValid()) {
        painter->fillRect(option->rect, widget->parentWidget()->palette().color(QPalette::Window));
    }
    QColor fill = t.control;
    QColor stroke = t.stroke;

    if (role == ControlRole::Accent) {
        fill = enabled ? t.accentFill : t.accentFillDisabled;
        fill = mix(fill, t.accentFillHover, hover);
        fill = mix(fill, t.accentFillPressed, press);
        stroke = fill;
    } else if (role == ControlRole::Destructive) {
        fill = enabled ? t.danger : mix(t.surface, t.danger, 0.35);
        fill = mix(fill, fill.lighter(112), hover);
        fill = mix(fill, fill.darker(112), press);
        stroke = fill;
    } else if (flatSurface || role == ControlRole::Subtle || role == ControlRole::Navigation
               || (element == QStyle::PE_PanelButtonTool && widget
                   && (toolbarButton || textHelper))) {
        if (option->state & QStyle::State_On) {
            if (toolbarButton) {
                // Issue #244: the toolbar toggle reuses the NavigationView
                // selected-item surface verbatim (SubtleFill at rest, its
                // tertiary ramp while pointed) and carries the selection with
                // the accent pill painted below; WinUI's light SubtleFill is
                // deliberately faint, exactly as selected navigation rows are.
                fill = t.subtleHover;
                if (hover > 0.0)
                    fill = mix(fill, t.subtlePressed, 1.0 - press);
                fill = mix(fill, t.subtleHover, press);
            } else {
                // Command-bar toggle buttons retain a quiet selected surface,
                // but PointerOver/Pressed remain distinct visual states.  The
                // previous late assignment erased both interaction states.
                const QColor checked = mix(t.subtleHover, t.accentFill, 0.14);
                const QColor checkedHover = mix(t.subtleHover, t.accentFillHover, 0.14);
                const QColor checkedPressed = mix(t.subtlePressed, t.accentFillPressed, 0.14);
                fill = mix(checked, checkedHover, hover);
                fill = mix(fill, checkedPressed, press);
            }
        } else {
            fill = Qt::transparent;
            fill = mix(fill, t.subtleHover, hover);
            fill = mix(fill, t.subtlePressed, press);
        }
        stroke = Qt::transparent;
    } else {
        if (option->state & QStyle::State_On) {
            fill = enabled ? t.accentFill : t.accentFillDisabled;
            fill = mix(fill, t.accentFillHover, hover);
            fill = mix(fill, t.accentFillPressed, press);
            stroke = fill;
        } else {
            fill = enabled ? fill : t.controlDisabled;
            fill = mix(fill, t.controlHover, hover);
            fill = mix(fill, t.controlPressed, press);
        }
    }

    if (autoRaiseSurface && !(option->state & QStyle::State_On)) {
        // Qt's autoRaise contract draws the normal button frame only while
        // the pointer is inside; it is not a second hover tint. Match the
        // resting Standard surface (the same fill/stroke a non-autoRaise
        // button shows), with the pressed surface while held.
        //
        // Fade by scaling alpha only: mixing from transparent black would
        // interpolate through a gray/silver tint and flash dark edges on
        // every enter/leave. Checked buttons keep the accent selected
        // surface above.
        const QColor frameFill = enabled ? t.control : t.controlDisabled;
        fill = withAlpha(frameFill, qRound(frameFill.alpha() * hover));
        fill = mix(fill, t.controlPressed, press);
        stroke = withAlpha(t.stroke, qRound(t.stroke.alpha() * qMax(hover, press)));
    }

    if (stroke.alpha() == 0 && fill.alpha() == 0
        && painter->compositionMode() == QPainter::CompositionMode_SourceOver)
        return true;

    QRectF surfaceRect = option->rect;
    if (textHelper) {
        // Keep a local fallback for the private child and action-backed
        // helpers; the private clear button also gets its full-height
        // editor-scoped surface from PE_PanelLineEdit above.
        const QRect logical = option->rect.adjusted(0, 3, -3, -3);
        surfaceRect = QStyle::visualRect(option->direction, option->rect, logical);
    } else if (toolbarButton) {
        // A fill-only rounded rect drawn exactly on a QWidget backing-
        // store boundary can lose the antialiased half-pixel on one side,
        // making one pair of corners look square.  Keep the 4 px WinUI
        // radius but place all four edges on equivalent device-pixel
        // centres at fractional scaling factors.
        surfaceRect = devicePixelCenteredRect(painter, surfaceRect);
    }
    // Raster-cache the settled endpoints of the hover/press animations too.
    // Intermediate progress values still go through the vector path; the
    // derived fill and stroke colours are already part of the cache key, so
    // a settled state cannot reuse another state's pixels.
    const bool settled = (hover == 0.0 || hover == 1.0) && (press == 0.0 || press == 1.0);
    const bool cacheable = element == QStyle::PE_PanelButtonCommand && settled;
    if (stroke.alpha() == 0) {
        roundedRect(painter, surfaceRect, fill, Qt::transparent, ControlRadius);
    } else if (role == ControlRole::Accent || role == ControlRole::Destructive
               || ((option->state & QStyle::State_On) && role == ControlRole::Standard)) {
        buttonSurface(painter, surfaceRect.toRect(), fill, t.accentStroke, t.accentStrokeSecondary,
                      cacheable);
    } else {
        buttonSurface(painter, surfaceRect.toRect(), fill, t.stroke, t.strokeSecondary, cacheable);
    }
    if (toolbarButton && (option->state & QStyle::State_On)) {
        // Issue #244: the SelectionIndicator of the mapped NavigationView
        // selected row, rotated for the horizontal command row. The pill is
        // the selection carrier, so it keeps the selection accent and
        // compresses exactly like the combo popup's selection marker: the
        // long axis shrinks to 62.5% with the animated press progress (the
        // same 167 ms transition), staying centered, and a disabled toggle
        // drops to the disabled accent like the marker does.
        const qreal pillLength = ToolbarTogglePillWidth * (1.0 - 0.375 * press);
        const QRectF pillRect(surfaceRect.center().x() - pillLength / 2.0,
                              surfaceRect.bottom() - ToolbarTogglePillHeight - 1.0, pillLength,
                              ToolbarTogglePillHeight);
        // Same primitive as the combo-popup marker and the NavigationView
        // indicator: roundedRect enables Antialiasing so the 1.5 px ends
        // read as arcs instead of a one-pixel square step.
        roundedRect(painter, snapSelectionMarkerThinAxis(painter, pillRect),
                    enabled ? t.selectionAccent : t.accentFillDisabled, Qt::transparent,
                    ToolbarTogglePillRadius);
    }
    return true;
}

// CheckBox / RadioButton indicators: discrete state keyframes plus the
// animated accept glyph (CheckBox) and the growing dot (RadioButton).
static bool drawIndicatorPrimitive(const Style *, QStyle::PrimitiveElement element,
                                   const QStyleOption *option, QPainter *painter,
                                   const QWidget *widget)
{
    const Tokens t = tokens(option->palette);
    const bool enabled = option->state & QStyle::State_Enabled;
    const bool hovered = enabled && (option->state & QStyle::State_MouseOver);
    const bool checked = option->state & (QStyle::State_On | QStyle::State_NoChange);
    const qreal checkAmount = progress(widget, checkProperty, checked ? 1.0 : 0.0);
    // WinUI's template sets the indicator brushes with discrete keyframes at
    // state entry and animates only the glyph/dot size. Mixing the brushes by
    // the hover/press progress made the whole control feel slower than WinUI.
    const qreal stateAmount = checked ? 1.0 : 0.0;
    // WinUI's template owns a 20 x 20 logical indicator. Do not shrink
    // that layout slot before painting it: the one-pixel border is part
    // of the template geometry and UseLayoutRounding is disabled there.
    const QRectF indicator(option->rect);
    const qreal indicatorHover = progress(widget, hoverProperty, hovered ? 1.0 : 0.0);
    const qreal indicatorPress =
            progress(widget, pressProperty, option->state & QStyle::State_Sunken ? 1.0 : 0.0);
    const bool pressed = enabled && (option->state & QStyle::State_Sunken);
    QColor fill;
    QColor stroke;
    if (!enabled) {
        fill = mix(t.controlDisabled, t.accentFillDisabled, stateAmount);
        stroke = mix(t.textDisabled, t.accentFillDisabled, stateAmount);
    } else if (checked) {
        // CheckedNormal/PointerOver/Pressed map stroke and fill to the same
        // AccentFillColorDefault/Secondary/Tertiary brush.
        const QColor accent = pressed ? t.accentFillPressed
                : hovered             ? t.accentFillHover
                                      : t.accentFill;
        fill = accent;
        stroke = accent;
    } else if (pressed) {
        fill = t.controlPressed;
        stroke = t.textDisabled;
    } else if (hovered) {
        fill = mix(t.layer, t.textPrimary, 0.05);
        stroke = t.strokeStrong;
    } else {
        fill = t.layer;
        stroke = t.strokeStrong;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setBrush(fill);
    painter->setPen(QPen(stroke, 1));
    if (element == QStyle::PE_IndicatorRadioButton)
        // Inset the centered one-pixel border inside the 20 px slot,
        // matching the CheckBox ring for equal edge sharpness.
        painter->drawEllipse(indicator.adjusted(0.5, 0.5, -0.5, -0.5));
    else
        // Keep the template slot at 20 px while keeping the centered
        // one-pixel border inside that slot, as the XAML Rectangle does.
        painter->drawRoundedRect(indicator.adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);

    if (checkAmount > 0.001) {
        const QColor onAccent = enabled ? t.controlOnAccentPrimary : t.controlOnAccentDisabled;
        if (element == QStyle::PE_IndicatorRadioButton) {
            painter->setBrush(onAccent);
            painter->setPen(Qt::NoPen);
            // WinUI: 12 px at rest, 14 px on pointer-over, 10 px pressed.
            const qreal diameter =
                    ((12.0 + 2.0 * indicatorHover) * (1.0 - indicatorPress) + 10.0 * indicatorPress)
                    * checkAmount;
            painter->drawEllipse(snappedEllipseRect(indicator, diameter, painter));
        } else if (option->state & QStyle::State_NoChange) {
            painter->setPen(QPen(onAccent, 1.1666667, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const qreal halfWidth = 5.0 * checkAmount;
            painter->drawLine(QPointF(indicator.center().x() - halfWidth, indicator.center().y()),
                              QPointF(indicator.center().x() + halfWidth, indicator.center().y()));
        } else {
            // Port the generated AnimatedAcceptVisualSource geometry:
            // a 48 px canvas, 0.7 scale, (24,23) offset, rounded 4-unit
            // stroke. AnimatedIcon jumps to the Start marker (frame 15)
            // before playback, so the visible frame-15..34 reveal maps
            // directly onto this transition with no additional hold.
            const qreal reveal = checkAmount;
            painter->setPen(QPen(onAccent, 4.0 * 0.7 * 20.0 / 48.0, Qt::SolidLine, Qt::RoundCap,
                                 Qt::RoundJoin));
            if (reveal > 0.0) {
                // The generated accept glyph is anchored slightly above the
                // indicator's geometric center; nudge it down one logical
                // pixel to match WinUI's optical centering.
                painter->translate(0.0, 1.0);
                painter->drawPath(animatedAcceptTrimmedPath(indicator, reveal));
            }
        }
    }
    painter->restore();
    return true;
}

// TextBox panels (QLineEdit standalone; suppressed for spin-box and editable
// combo editors, whose owners paint the whole surface).
static bool drawLineEditPanelPrimitive(const Style *, const QStyleOption *option, QPainter *painter,
                                       const QWidget *widget)
{
    const Tokens t = tokens(option->palette);
    const bool enabled = option->state & QStyle::State_Enabled;
    // QAbstractSpinBox owns the complete NumberBox surface. Its private
    // QLineEdit must paint only text, cursor and selection; painting a
    // second TextBox panel here creates a nested rectangular "cell" on
    // hover and focus.
    if (spinBoxEditor(widget))
        return true;
    // The same applies to the QLineEdit embedded in an editable
    // QComboBox: CC_ComboBox paints the whole surface (including the
    // focus underline), so a second panel here shows up as a nested
    // "double outline".
    if (comboBoxEditor(widget))
        return true;
    // Same erase as buttons/combos/groups: the editor sits directly
    // on the live material and Qt keeps backing-store rows between
    // repaints (blit + partial expose). Without a clear the fill
    // re-blends over stale light rows: white field on hover in dark,
    // and a stuck light fossil after a Light->Dark switch (only a
    // resize reallocates and heals).
    // Same erase/card-refill recipe as CC_ComboBox and CC_SpinBox: both map
    // to TextControlBackground in the pinned WinUI templates, so the three
    // editors must composite that translucent fill over the same rebuilt
    // surface tone (issue #256). Without the card refill a line edit over a
    // card composites over alpha 0 while its spin-box sibling rebuilds the
    // card veil, giving two different backdrops for one brush.
    const bool erased = eraseForBackdropWithCardRefill(painter, widget, option->rect,
                                                       cardRefillToneFor(widget, true));
    if (!erased && insideItemViewViewport(widget))
        // Delegate editor: Source-replace with the cell surface beneath so
        // stale cell glyphs cannot ghost through the translucent fill.
        eraseEditorRect(painter, widget, option->rect, option->palette);
    const bool focused = option->state & QStyle::State_HasFocus;
    const qreal lineEditHover =
            progress(widget, hoverProperty, option->state & QStyle::State_MouseOver ? 1.0 : 0.0);
    // Keep the focused surface opaque (see CC_ComboBox): the old
    // translucent dark fill washed out toward white over a light
    // material.
    QColor fill = !enabled ? t.controlDisabled : focused ? t.editorFocusedFill : t.control;
    if (enabled && !focused)
        fill = mix(fill, t.controlHover, lineEditHover);
    // QLineEdit::initStyleOption reports a disabled frame as a zero-width
    // frame line: a standalone editor with setFrame(false) must paint only
    // the fill surface (issue #176). Non-frame options keep the bordered
    // surface. Fill, hover and the focus underline stay; only the border
    // frame is dropped.
    const auto *frameOption = qstyleoption_cast<const QStyleOptionFrame *>(option);
    const bool framed = !frameOption || frameOption->lineWidth > 0;
    if (!framed)
        roundedRect(painter, option->rect, fill, Qt::transparent, ControlRadius);
    else if (focused)
        controlSurface(painter, option->rect, fill, t.stroke, t.strokeSecondary, ControlRadius);
    else
        editorSurface(painter, option->rect, fill, t.stroke, t.strokeStrong, ControlRadius,
                      enabled);
    if (const auto *lineEdit = qobject_cast<const QLineEdit *>(widget)) {
        const auto *clearButton = lineEditClearButton(lineEdit);
        const qreal clearHover = progress(clearButton, hoverProperty, 0.0);
        const qreal clearPress = progress(clearButton, pressProperty, 0.0);
        QColor clearFill = mix(Qt::transparent, t.subtleHover, clearHover);
        clearFill = mix(clearFill, t.subtlePressed, clearPress);
        if (clearHover > 0.001 || clearPress > 0.001)
            drawEditorScopedClearSurface(option, painter, lineEdit, clearFill);
    }
    if (focused)
        drawEditorFocusUnderline(painter, QRectF(option->rect), t.accentFill, ControlRadius);
    // A QKeySequenceEdit has no style entry for its sequence text: the TextBox
    // panel paints the keycaps over the field it just drew, and
    // SE_LineEditContents returns an empty slot so Qt's line control cannot
    // paint the raw sequence on top of them.
    if (const auto *lineEdit = qobject_cast<const QLineEdit *>(widget);
        lineEdit && keySequenceEditor(lineEdit))
        paintShortcutKeycaps(painter, option, lineEdit);
    return true;
}

bool drawButtonPrimitive(const Style *, QStyle::PrimitiveElement element,
                         const QStyleOption *option, QPainter *painter, const QWidget *widget)
{
    if (element != QStyle::PE_PanelButtonCommand && element != QStyle::PE_PanelButtonTool
        && element != QStyle::PE_IndicatorCheckBox && element != QStyle::PE_IndicatorRadioButton
        && element != QStyle::PE_PanelLineEdit && element != QStyle::PE_FrameLineEdit) {
        return false;
    }

    if (element == QStyle::PE_PanelButtonCommand || element == QStyle::PE_PanelButtonTool) {
        return drawButtonPanelPrimitive(element, option, painter, widget, tokens(option->palette),
                                        Style::controlRole(widget));
    }

    if (element == QStyle::PE_IndicatorCheckBox || element == QStyle::PE_IndicatorRadioButton)
        return drawIndicatorPrimitive(nullptr, element, option, painter, widget);

    return drawLineEditPanelPrimitive(nullptr, option, painter, widget);
}

static bool drawPushButtonLabelControl(const Style *style, const QStyleOption *option,
                                       QPainter *painter, const QWidget *widget, const Tokens &t,
                                       ControlRole role);

static bool drawPushButtonControl(const Style *style, const QStyleOption *option, QPainter *painter,
                                  const QWidget *widget)
{
    if (const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option)) {
        const Tokens t = tokens(button->palette);
        const ControlRole role = Style::controlRole(widget);
        drawButtonPanelPrimitive(QStyle::PE_PanelButtonCommand, button, painter, widget, t, role);
        drawPushButtonLabelControl(style, button, painter, widget, t, role);
        if (button->features & QStyleOptionButton::HasMenu) {
            paintDropdownChevron(
                    painter, WinUI3::icon(Icon::ChevronDown), button->rect, button->direction,
                    button->state & QStyle::State_Enabled ? t.textPrimary : t.textDisabled,
                    button->state & QStyle::State_Enabled ? QIcon::Normal : QIcon::Disabled,
                    button->state & QStyle::State_On ? QIcon::On : QIcon::Off);
        }
        return true;
    }
    return false;
}

static bool drawCheckRadioControl(const Style *style, QStyle::ControlElement element,
                                  const QStyleOption *option, QPainter *painter,
                                  const QWidget *widget)
{
    const Tokens t = tokens(option->palette);
    if (const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option)) {
        const bool radio = element == QStyle::CE_RadioButton;
        QStyleOptionButton indicator = *button;
        indicator.rect = style->subElementRect(radio ? QStyle::SE_RadioButtonIndicator
                                                     : QStyle::SE_CheckBoxIndicator,
                                               button, widget);
        style->drawPrimitive(radio ? QStyle::PE_IndicatorRadioButton : QStyle::PE_IndicatorCheckBox,
                             &indicator, painter, widget);

        QRect contents = style->subElementRect(radio ? QStyle::SE_RadioButtonContents
                                                     : QStyle::SE_CheckBoxContents,
                                               button, widget);
        const bool enabled = button->state & QStyle::State_Enabled;
        if (!button->icon.isNull()) {
            const QSize iconSize = button->iconSize.isValid() ? button->iconSize : QSize(16, 16);
            const QRect logical(contents.left(), contents.center().y() - iconSize.height() / 2,
                                iconSize.width(), iconSize.height());
            const QRect iconRect = QStyle::visualRect(button->direction, contents, logical);
            paintThemedIcon(painter, button->icon, iconRect, Qt::AlignCenter,
                            enabled ? t.textPrimary : t.textDisabled,
                            enabled ? QIcon::Normal : QIcon::Disabled,
                            button->state & QStyle::State_On ? QIcon::On : QIcon::Off);
            if (button->direction == Qt::RightToLeft)
                contents.setRight(iconRect.left() - 6);
            else
                contents.setLeft(iconRect.right() + 6);
        }
        paintGrayscaleText(
                painter, contents,
                QStyle::visualAlignment(button->direction, Qt::AlignLeft | Qt::AlignVCenter)
                        | Qt::TextShowMnemonic,
                widget ? widget->font() : QApplication::font(),
                enabled ? t.textPrimary : t.textDisabled, button->text,
                widget ? widget->style() : nullptr);
        painter->save();
        if ((button->state & QStyle::State_HasFocus) && keyboardFocusVisible(widget)) {
            paintFocusRing(painter, QRectF(button->rect), t.focusOuter, t.focusInner, 1, 3, 5, 3);
        }
        painter->restore();
        return true;
    }
    return false;
}

static bool drawToggleSwitchControl(const Style *, const QStyleOption *option, QPainter *painter,
                                    const QWidget *widget)
{
    const Tokens t = tokens(option->palette);
    if (const auto *check = qstyleoption_cast<const QStyleOptionButton *>(option)) {
        const bool enabled = check->state & QStyle::State_Enabled;
        const bool checked = check->state & (QStyle::State_On | QStyle::State_NoChange);
        const qreal hover =
                progress(widget, hoverProperty, check->state & QStyle::State_MouseOver ? 1.0 : 0.0);
        const qreal press =
                progress(widget, pressProperty, check->state & QStyle::State_Sunken ? 1.0 : 0.0);
        const qreal position = progress(widget, togglePositionProperty, checked ? 1.0 : 0.0);
        const bool dragging =
                framePropertyRegistry().value(widget, toggleDraggingProperty).toBool();

        // WinUI's template owns a 40 x 20 track. Snap the slot to whole
        // device pixels so the pill's flat top/bottom edges render as one
        // solid pixel row instead of splitting ~50/50 across two rows.
        QRectF track = toggleTrackRect(check->rect, check->direction);
        track = snappedRect(track, painter);
        QColor trackFill;
        QColor trackStroke;
        QColor knob;
        if (!enabled) {
            trackFill = checked ? t.accentFillDisabled : Qt::transparent;
            trackStroke = withAlpha(t.strokeStrong, 40);
            knob = withAlpha(checked ? t.controlOnAccentDisabled : t.textDisabled, 150);
        } else if (dragging) {
            trackFill = mix(t.toggleOff, t.accentFillPressed, position);
            trackStroke = mix(t.strokeStrong, t.accentFillPressed, position);
            knob = mix(t.textSecondary, t.controlOnAccentPrimary, position);
        } else if (checked) {
            trackFill = mix(t.accentFill, t.accentFillHover, hover * (1.0 - press));
            trackFill = mix(trackFill, t.accentFillPressed, press);
            trackStroke = trackFill;
            knob = t.controlOnAccentPrimary;
        } else {
            trackFill = mix(t.toggleOff, t.toggleOffHover, hover * (1.0 - press));
            trackFill = mix(trackFill, t.toggleOffPressed, press);
            trackStroke = t.strokeStrong;
            knob = t.textSecondary;
        }
        roundedRect(painter, track, trackFill, trackStroke, 10.0);

        const QRectF knobRect = toggleKnobRect(track, position, hover, press, check->direction);
        // SwitchKnobOn/Off keep a fixed CornerRadius of 7 while the template
        // animates 12x12 -> 14x14 -> 17x14, so the pressed knob is a stadium
        // (pill), not an ellipse inscribed in the same box.
        roundedRect(painter, knobRect, knob, Qt::transparent, 7.0);

        const QVariant stateText = widget
                ? widget->property(checked ? Style::ToggleSwitchOnTextProperty
                                           : Style::ToggleSwitchOffTextProperty)
                : QVariant();
        const QString label = stateText.isValid() ? stateText.toString() : check->text;
        if (!label.isEmpty()) {
            const QFont labelFont = widget ? widget->font() : QApplication::font();
            painter->setFont(labelFont);
            painter->setPen(enabled ? t.textPrimary : t.textDisabled);
            const QRect labelRect = check->direction == Qt::RightToLeft
                    ? check->rect.adjusted(0, 0, -50, 0)
                    : check->rect.adjusted(50, 0, 0, 0);
            const Qt::Alignment horizontal =
                    check->direction == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft;
            paintGrayscaleText(painter, labelRect,
                               horizontal | Qt::AlignVCenter | Qt::TextShowMnemonic, labelFont,
                               enabled ? t.textPrimary : t.textDisabled, label,
                               widget ? widget->style() : nullptr);
        }
        if (keyboardFocusVisible(widget))
            paintFocusRing(painter, track, t.focusOuter, t.focusInner, -3, -1, 12, 11);
        return true;
    }
    return false;
}

static QColor buttonRoleTextColor(const QPalette &palette, const Tokens &tokens, bool enabled,
                                  bool pressed)
{
    if (!enabled)
        return tokens.textDisabled;
    const QColor roleInk = palette.color(QPalette::ButtonText);
    if (roleInk == palette.color(QPalette::WindowText))
        return pressed ? tokens.textSecondary : tokens.textPrimary;
    if (!pressed)
        return roleInk;
    QColor pressedInk = roleInk;
    pressedInk.setAlpha(qMin(roleInk.alpha(), tokens.textSecondary.alpha()));
    return pressedInk;
}

static bool calendarHeaderNavigationButton(const QWidget *widget)
{
    if (!widget
        || (widget->objectName() != QStringLiteral("qt_calendar_monthbutton")
            && widget->objectName() != QStringLiteral("qt_calendar_yearbutton")))
        return false;
    const QWidget *bar = widget->parentWidget();
    return bar && bar->objectName() == QStringLiteral("qt_calendar_navigationbar")
            && bar->parentWidget() && bar->parentWidget()->inherits("QCalendarWidget");
}

static int pushButtonTextWidth(const QStyleOptionButton &button)
{
    const auto &text = button.text;
    const auto &metrics = button.fontMetrics;
    if (text.isEmpty())
        return 0;
    if (text.size() > 128 || !qApp || QThread::currentThread() != qApp->thread())
        return metrics.horizontalAdvance(text);

    struct Measurement
    {
        QString text;
        QFontMetrics metrics;
        int width;
    };
    // Keep the layout's original font metrics and width. The cache only
    // lives on the GUI thread, and font database changes can alter shaping
    // even for an otherwise unchanged font and label.
    constexpr size_t cacheSize = 256;
    static std::array<std::optional<Measurement>, cacheSize> widths;
    static QPointer<QApplication> application;
    if (application != qApp) {
        application = qApp;
        widths = {};
        QObject::connect(qApp, &QGuiApplication::fontDatabaseChanged, qApp, [] { widths = {}; });
    }
    auto &measurement = widths[qHash(text) % widths.size()];
    if (measurement && measurement->text == text && measurement->metrics == metrics)
        return measurement->width;
    const int width = metrics.horizontalAdvance(text);
    // A style option is also allowed to contain an externally backed string.
    measurement = Measurement{ QString(text.constData(), text.size()), metrics, width };
    return width;
}

static bool drawPushButtonLabelControl(const Style *style, const QStyleOption *option,
                                       QPainter *painter, const QWidget *widget, const Tokens &t,
                                       ControlRole role)
{
    if (const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option)) {
        const bool enabled = button->state & QStyle::State_Enabled;
        const bool accent = role == ControlRole::Accent || role == ControlRole::Destructive
                || ((button->state & QStyle::State_On) && role == ControlRole::Standard);
        const bool pressed = enabled && (button->state & QStyle::State_Sunken);
        const QColor textColor = accent ? (!enabled          ? t.textDisabled
                                                   : pressed ? t.textOnAccentSecondary
                                                             : t.textOnAccentPrimary)
                                        : buttonRoleTextColor(button->palette, t, enabled, pressed);
        QRect content = style->subElementRect(QStyle::SE_PushButtonContents, button, widget);
        if (qobject_cast<const QCommandLinkButton *>(widget)) {
            // QCommandLinkButton paints its title and description
            // after asking the style for CE_PushButtonLabel. Drawing
            // its icon or either string here duplicates the
            // widget-owned command-link contents. The surrounding
            // Fluent surface remains entirely style-owned.
            return true;
        }
        if (button->features & QStyleOptionButton::HasMenu) {
            const QRect logical = content.adjusted(0, 0, -22, 0);
            content = QStyle::visualRect(button->direction, button->rect, logical);
        }
        const int textWidth = pushButtonTextWidth(*button);
        const QSize iconSize = button->iconSize.isValid() ? button->iconSize : QSize(16, 16);
        const bool hasIcon = !button->icon.isNull();
        const int gap = hasIcon && textWidth > 0 ? 8 : 0;
        const int totalWidth = (hasIcon ? iconSize.width() : 0) + gap + textWidth;
        const int logicalStart = content.left() + qMax(0, (content.width() - totalWidth) / 2);
        if (hasIcon) {
            const QRect iconRect = QStyle::visualRect(
                    button->direction, content,
                    QRect(logicalStart, content.center().y() - iconSize.height() / 2,
                          iconSize.width(), iconSize.height()));
            paintThemedIcon(painter, button->icon, iconRect, Qt::AlignCenter, textColor,
                            enabled ? QIcon::Normal : QIcon::Disabled,
                            button->state & QStyle::State_On ? QIcon::On : QIcon::Off);
        }
        if (textWidth > 0) {
            const QRect textRect =
                    QStyle::visualRect(button->direction, content,
                                       QRect(logicalStart + (hasIcon ? iconSize.width() + gap : 0),
                                             content.top(), textWidth, content.height()));
            paintGrayscaleText(painter, textRect, Qt::AlignCenter | Qt::TextShowMnemonic,
                               widget ? widget->font() : QApplication::font(), textColor,
                               button->text, widget ? widget->style() : nullptr);
        }
        return true;
    }
    return false;
}

static bool drawToolButtonLabelControl(const Style *style, const QStyleOption *option,
                                       QPainter *painter, const QWidget *widget)
{
    const Tokens t = tokens(option->palette);
    if (const auto *tool = qstyleoption_cast<const QStyleOptionToolButton *>(option)) {
        const bool enabled = tool->state & QStyle::State_Enabled;
        const ControlRole role = Style::controlRole(widget);
        const bool accent = role == ControlRole::Accent || role == ControlRole::Destructive
                || ((tool->state & QStyle::State_On) && role == ControlRole::Standard);
        const bool textHelper = textBoxHelperButton(widget);
        const auto *helperEditor =
                widget ? qobject_cast<const QLineEdit *>(widget->parentWidget()) : nullptr;
        const bool clearHelper = helperEditor && lineEditClearButton(helperEditor) == widget;
        const bool pressed = tool->state & QStyle::State_Sunken;
        // QCalToolButton rewrites ButtonText from HighlightedText at rest.
        // CalendarViewHeaderNavigationButton is neutral, never accent text:
        // primary at rest/hover, secondary pressed, disabled when disabled.
        const QColor textColor = calendarHeaderNavigationButton(widget)
                ? (!enabled          ? t.textDisabled
                           : pressed ? t.textSecondary
                                     : t.textPrimary)
                : textHelper ? (!enabled          ? t.textDisabled
                                        : pressed ? t.textTertiary
                                                  : t.textSecondary)
                : accent     ? (!enabled          ? t.textDisabled
                                        : pressed ? t.textOnAccentSecondary
                                                  : t.textOnAccentPrimary)
                             : buttonRoleTextColor(tool->palette, t, enabled, pressed);
        const QRectF buttonRect(
                style->subControlRect(QStyle::CC_ToolButton, tool, QStyle::SC_ToolButton, widget));
        // Qt's private button stays 22x18 when the editor's density changes.
        const QRectF content = clearHelper
                ? editorClearSurfaceRect(helperEditor->rect(), widget->geometry(), tool->direction)
                          .translated(-widget->pos())
                : buttonRect.adjusted(4.0, 2.0, -4.0, -2.0);
        // The option is the authoritative input: QStyle must paint the same
        // layout when called with a null widget as when called from a live
        // QToolButton (QStyleOptionToolButton::initFrom copies the widget's
        // toolButtonStyle).
        Qt::ToolButtonStyle buttonStyle = tool->toolButtonStyle;
        if (buttonStyle == Qt::ToolButtonFollowStyle)
            buttonStyle = Qt::ToolButtonIconOnly;
        const bool hasIcon = !tool->icon.isNull();
        // QStyleOptionToolButton defaults arrowType to DownArrow even when no
        // arrow was requested, and an icon/text option must keep its own
        // layout. Only a content-free button with an explicit arrow type is
        // an arrow-only tool button.
        const bool hasArrow = tool->arrowType != Qt::NoArrow && !hasIcon && tool->text.isEmpty();
        const QSize iconSize = clearHelper
                ? QSize(12, 12)
                : (tool->iconSize.isValid() ? tool->iconSize : QSize(16, 16));
        const bool needsTextWidth = hasIcon
                && (buttonStyle == Qt::ToolButtonTextBesideIcon
                    || buttonStyle == Qt::ToolButtonTextUnderIcon);
        const int textWidth = needsTextWidth && !tool->text.isEmpty()
                ? tool->fontMetrics.horizontalAdvance(tool->text)
                : 0;
        if (hasArrow) {
            // Stock QToolButton::setArrowType() carries no QIcon; map the
            // requested standard arrow to the matching Fluent chevron.
            Icon glyph = Icon::ChevronUp;
            switch (tool->arrowType) {
            case Qt::DownArrow:
                glyph = Icon::ChevronDown;
                break;
            case Qt::LeftArrow:
                glyph = Icon::ChevronLeft;
                break;
            case Qt::RightArrow:
                glyph = Icon::ChevronRight;
                break;
            default:
                break;
            }
            const QRectF arrowRect(content.center().x() - iconSize.width() / 2.0,
                                   content.center().y() - iconSize.height() / 2.0, iconSize.width(),
                                   iconSize.height());
            paintThemedIcon(painter, icon(glyph), arrowRect, Qt::AlignCenter, textColor,
                            enabled ? QIcon::Normal : QIcon::Disabled, QIcon::Off);
        } else if (buttonStyle == Qt::ToolButtonTextOnly || !hasIcon) {
            paintGrayscaleText(painter, content.toRect(), Qt::AlignCenter | Qt::TextShowMnemonic,
                               tool->font, textColor, tool->text,
                               widget ? widget->style() : nullptr);
        } else if (buttonStyle == Qt::ToolButtonTextBesideIcon && textWidth > 0) {
            const qreal total = iconSize.width() + 6.0 + textWidth;
            const qreal logicalStart =
                    content.left() + qMax<qreal>(0.0, (content.width() - total) / 2.0);
            // A toolbar tool button is not a 56 px CommandBar AppBarButton:
            // the pinned 16/10 label-on-right margins do not transfer to its
            // short content box (issue #263). Keep the icon and label
            // vertically centred; only the stacked TextUnderIcon layout
            // needed a geometry change.
            const QRectF iconRect =
                    visualRectF(tool->direction, content,
                                QRectF(logicalStart, content.center().y() - iconSize.height() / 2.0,
                                       iconSize.width(), iconSize.height()));
            paintThemedIcon(painter, tool->icon, iconRect, Qt::AlignCenter, textColor,
                            enabled ? QIcon::Normal : QIcon::Disabled,
                            tool->state & QStyle::State_On ? QIcon::On : QIcon::Off);
            const QRectF textRect = visualRectF(tool->direction, content,
                                                QRectF(logicalStart + iconSize.width() + 6.0,
                                                       content.top(), textWidth, content.height()));
            paintGrayscaleText(painter, textRect.toRect(), Qt::AlignCenter | Qt::TextShowMnemonic,
                               tool->font, textColor, tool->text,
                               widget ? widget->style() : nullptr);
        } else if (buttonStyle == Qt::ToolButtonTextUnderIcon && textWidth > 0) {
            // The icon and label form one stacked group. Pinning the icon to
            // content.top() left a tall button with a tiny top inset and all
            // the spare height below the label (#263); centre the whole
            // stack in the content box instead, as the AppBarButton template
            // centres its ContentRoot rows.
            const qreal textHeight = tool->fontMetrics.height();
            const qreal stackTop = content.top()
                    + qMax<qreal>(0.0, (content.height() - iconSize.height() - textHeight) / 2.0);
            paintThemedIcon(painter, tool->icon,
                            QRectF(content.center().x() - iconSize.width() / 2.0, stackTop,
                                   iconSize.width(), iconSize.height()),
                            Qt::AlignCenter, textColor, enabled ? QIcon::Normal : QIcon::Disabled,
                            tool->state & QStyle::State_On ? QIcon::On : QIcon::Off);
            paintGrayscaleText(painter,
                               QRectF(content.left(), stackTop + iconSize.height(), content.width(),
                                      textHeight)
                                       .toRect(),
                               Qt::AlignCenter | Qt::TextShowMnemonic, tool->font, textColor,
                               tool->text, widget ? widget->style() : nullptr);
        } else if (hasIcon) {
            QRectF iconRect(content.center().x() - iconSize.width() / 2.0,
                            content.center().y() - iconSize.height() / 2.0, iconSize.width(),
                            iconSize.height());
            paintThemedIcon(painter, tool->icon, iconRect, Qt::AlignCenter, textColor,
                            enabled ? QIcon::Normal : QIcon::Disabled,
                            tool->state & QStyle::State_On ? QIcon::On : QIcon::Off);
        }
        if (tool->features & QStyleOptionToolButton::MenuButtonPopup) {
            // Center the shared chevron in the dropdown half (official
            // SplitButton: centered, right padding 0), never on the
            // divider line.
            const QRect menuZone = style->subControlRect(QStyle::CC_ToolButton, tool,
                                                         QStyle::SC_ToolButtonMenu, widget);
            paintDropdownChevron(painter, WinUI3::icon(Icon::ChevronDown), menuZone,
                                 tool->direction, textColor,
                                 enabled ? QIcon::Normal : QIcon::Disabled,
                                 tool->state & QStyle::State_On ? QIcon::On : QIcon::Off, true);
        }
        return true;
    }
    return false;
}

bool drawButtonControl(const Style *style, QStyle::ControlElement element,
                       const QStyleOption *option, QPainter *painter, const QWidget *widget)
{
    switch (element) {
    case QStyle::CE_PushButton:
        return drawPushButtonControl(style, option, painter, widget);
    case QStyle::CE_CheckBox:
        if (toggleSwitch(widget))
            return drawToggleSwitchControl(style, option, painter, widget);
        return drawCheckRadioControl(style, element, option, painter, widget);
    case QStyle::CE_RadioButton:
        return drawCheckRadioControl(style, element, option, painter, widget);
    case QStyle::CE_PushButtonLabel:
        return drawPushButtonLabelControl(style, option, painter, widget, tokens(option->palette),
                                          Style::controlRole(widget));
    case QStyle::CE_ToolButtonLabel:
        return drawToolButtonLabelControl(style, option, painter, widget);
    default:
        return false;
    }
}

} // namespace WinUI3::Private
