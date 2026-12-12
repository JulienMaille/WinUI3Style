// SPDX-License-Identifier: LGPL-2.1-or-later
#include "winui3complex_mdi_p.h"

#include "winui3helpers_p.h"
#include "winui3paint_p.h"
#include "winui3tokens_p.h"
#include "winui3typography_p.h"

#include <winui3style/winui3icons.h>
#include <winui3style/winui3style.h>

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionTitleBar>

namespace WinUI3::Private {
using namespace PaintPrivate;
namespace {

enum class TitleButtonState { Rest, Hover, Pressed };

TitleButtonState titleButtonState(const QStyleOptionComplex *option, QStyle::SubControl subControl)
{
    if (!(option->activeSubControls & subControl))
        return TitleButtonState::Rest;
    if (option->state & QStyle::State_Sunken)
        return TitleButtonState::Pressed;
    if (option->state & QStyle::State_MouseOver)
        return TitleButtonState::Hover;
    return TitleButtonState::Rest;
}

QColor titleGlyphColor(const Tokens &t, bool enabled, bool active, TitleButtonState state,
                       bool close)
{
    if (!enabled)
        return t.textDisabled;
    if (close && state != TitleButtonState::Rest)
        return Qt::white;
    if (!active)
        return t.textTertiary;
    if (state == TitleButtonState::Pressed)
        return t.textSecondary;
    return t.textPrimary;
}

// One MDI header button: full-height slot, 16 px glyph centred. Subtle
// buttons fill the slot inset by 2 px (the pinned TitleBar button margin)
// at ControlRadius; the close button fills the whole slot flush with the
// Windows caption reds (issue #275).
void paintTitleButton(QPainter *painter, const QRect &slot, Icon glyph, TitleButtonState state,
                      const Tokens &t, bool enabled, bool active, bool close)
{
    if (close) {
        if (state == TitleButtonState::Hover)
            painter->fillRect(slot, t.captionCloseHover);
        else if (state == TitleButtonState::Pressed)
            painter->fillRect(slot, t.captionClosePressed);
    } else if (state == TitleButtonState::Hover) {
        roundedRect(painter, QRectF(slot).adjusted(2, 2, -2, -2), t.subtleHover, Qt::transparent,
                    ControlRadius);
    } else if (state == TitleButtonState::Pressed) {
        roundedRect(painter, QRectF(slot).adjusted(2, 2, -2, -2), t.subtlePressed, Qt::transparent,
                    ControlRadius);
    }
    const QRect glyphRect(QPoint(slot.center().x() - MdiTitleIconExtent / 2,
                                 slot.center().y() - MdiTitleIconExtent / 2),
                          QSize(MdiTitleIconExtent, MdiTitleIconExtent));
    icon(glyph, titleGlyphColor(t, enabled, active, state, close))
            .paint(painter, glyphRect, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
}

// Rounded-top clip/outline path for the header band: the frame's top
// corners follow ControlRadius, the bottom edge stays square (it is the
// divider against the content, drawn separately).
QPainterPath roundedTopPath(const QRect &rect)
{
    const QRectF r(rect);
    const qreal radius = ControlRadius;
    QPainterPath path;
    path.moveTo(r.left(), r.bottom());
    path.lineTo(r.left(), r.top() + radius);
    path.arcTo(QRectF(r.left(), r.top(), 2 * radius, 2 * radius), 180, 90);
    path.lineTo(r.right() - radius, r.top());
    path.arcTo(QRectF(r.right() - 2 * radius, r.top(), 2 * radius, 2 * radius), 270, 90);
    path.lineTo(r.right(), r.bottom());
    return path;
}

} // namespace

bool drawMdiComplexControl(const Style *style, QStyle::ComplexControl control,
                           const QStyleOptionComplex *option, QPainter *painter,
                           const QWidget *widget, const Tokens &t)
{
    if (control == QStyle::CC_TitleBar) {
        const auto *titleBar = qstyleoption_cast<const QStyleOptionTitleBar *>(option);
        if (!titleBar)
            return true;
        const bool enabled = titleBar->state & QStyle::State_Enabled;
        const bool active = titleBar->state & QStyle::State_Active;
        eraseForBackdrop(painter, widget, titleBar->rect);
        painter->save();
        painter->setClipPath(roundedTopPath(titleBar->rect), Qt::IntersectClip);
        // Veiled card fill over a live material, same recipe as the dock
        // title band (CE_DockWidgetTitle) — but read from the widget
        // palette: Qt's title-bar option palette deliberately maps Base to
        // Highlight (the classic saturated caption), which must not leak
        // into the Fluent header fill.
        painter->fillRect(titleBar->rect,
                          cardRefillTone(widget ? widget->palette() : titleBar->palette,
                                         paintsDirectlyOnBackdrop(widget)));

        if (titleBar->subControls & QStyle::SC_TitleBarLabel) {
            const QRect label =
                    style->subControlRect(control, titleBar, QStyle::SC_TitleBarLabel, widget);
            painter->setPen(QPen(t.cardStroke, 1));
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(roundedTopPath(titleBar->rect));
            painter->setPen(t.stroke);
            painter->drawLine(titleBar->rect.bottomLeft(), titleBar->rect.bottomRight());

            if (!titleBar->text.isEmpty() && label.isValid()) {
                QFont font = widget ? widget->font() : QApplication::font();
                painter->setFont(winuiStrongFont(font));
                painter->setPen(!enabled         ? t.textDisabled
                                        : active ? t.textPrimary
                                                 : t.textTertiary);
                // 1 px up, matching the dock title text (issue #277 follow-up).
                QRect textRect = label;
                textRect.translate(0, -1);
                const Qt::TextElideMode elide =
                        titleBar->direction == Qt::RightToLeft ? Qt::ElideLeft : Qt::ElideRight;
                painter->drawText(
                        textRect,
                        QStyle::visualAlignment(titleBar->direction,
                                                Qt::AlignLeft | Qt::AlignVCenter),
                        painter->fontMetrics().elidedText(titleBar->text, elide, textRect.width()));
            }
        }

        const std::pair<QStyle::SubControl, Icon> glyphs[] = {
            { QStyle::SC_TitleBarMinButton, Icon::Minimize },
            { QStyle::SC_TitleBarMaxButton, Icon::Maximize },
            { QStyle::SC_TitleBarNormalButton, Icon::Restore },
            { QStyle::SC_TitleBarShadeButton, Icon::CaretSolidUp },
            { QStyle::SC_TitleBarUnshadeButton, Icon::CaretSolidDown },
            { QStyle::SC_TitleBarContextHelpButton, Icon::Help },
            { QStyle::SC_TitleBarCloseButton, Icon::ChromeClose },
        };
        for (const auto &[subControl, glyph] : glyphs) {
            if (!(titleBar->subControls & subControl))
                continue;
            const QRect slot = style->subControlRect(control, titleBar, subControl, widget);
            if (!slot.isValid() || slot.isEmpty())
                continue;
            paintTitleButton(painter, slot, glyph, titleButtonState(titleBar, subControl), t,
                             enabled, active, subControl == QStyle::SC_TitleBarCloseButton);
        }

        if (titleBar->subControls & QStyle::SC_TitleBarSysMenu) {
            const QRect slot =
                    style->subControlRect(control, titleBar, QStyle::SC_TitleBarSysMenu, widget);
            if (slot.isValid() && !slot.isEmpty()) {
                const QRect glyphRect(QPoint(slot.center().x() - MdiTitleIconExtent / 2,
                                             slot.center().y() - MdiTitleIconExtent / 2),
                                      QSize(MdiTitleIconExtent, MdiTitleIconExtent));
                painter->save();
                if (!active)
                    painter->setOpacity(0.5);
                if (!titleBar->icon.isNull()) {
                    titleBar->icon.paint(painter, glyphRect, Qt::AlignCenter);
                } else {
                    icon(Icon::ButtonMenu,
                         titleGlyphColor(t, enabled, active, TitleButtonState::Rest, false))
                            .paint(painter, glyphRect, Qt::AlignCenter,
                                   enabled ? QIcon::Normal : QIcon::Disabled);
                }
                painter->restore();
            }
        }
        painter->restore();
        return true;
    }

    if (control == QStyle::CC_MdiControls) {
        // Maximized-subwindow buttons hosted in the menu-bar corners: equal
        // slots across the controller widget, same button paint, no header
        // band behind them (the menu bar owns that surface).
        const bool enabled = option->state & QStyle::State_Enabled;
        const std::pair<QStyle::SubControl, Icon> glyphs[] = {
            { QStyle::SC_MdiMinButton, Icon::Minimize },
            { QStyle::SC_MdiNormalButton, Icon::Restore },
            { QStyle::SC_MdiCloseButton, Icon::ChromeClose },
        };
        for (const auto &[subControl, glyph] : glyphs) {
            if (!(option->subControls & subControl))
                continue;
            const QRect slot = style->subControlRect(control, option, subControl, widget);
            if (!slot.isValid() || slot.isEmpty())
                continue;
            paintTitleButton(painter, slot, glyph, titleButtonState(option, subControl), t, enabled,
                             true, subControl == QStyle::SC_MdiCloseButton);
        }
        return true;
    }

    return false;
}

} // namespace WinUI3::Private
