// SPDX-License-Identifier: LGPL-2.1-or-later
#include "winui3complex_mdi_p.h"

#include "winui3helpers_p.h"
#include "winui3paint_p.h"
#include "winui3tokens_p.h"
#include "winui3typography_p.h"

#include <winui3style/winui3icons.h>
#include <winui3style/winui3style.h>

#include <QGuiApplication>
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

// One MDI header button: full-height caption slot, glyph centred. Subtle
// buttons fill the whole slot square (the default Windows style's measured
// hover backplates); the close button fills its slot flush with the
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
        painter->fillRect(slot, t.subtleHover);
    } else if (state == TitleButtonState::Pressed) {
        painter->fillRect(slot, t.subtlePressed);
    }
    // ChromeClose fills its em box; the reference caption cross measures
    // ~14 px of ink, so it paints at 14 px while the other Chrome glyphs
    // keep the 16 px box (their ink is naturally ~10 px).
    const int glyphExtent = close ? 14 : MdiTitleIconExtent;
    const QRect glyphRect(
            QPoint(slot.center().x() - glyphExtent / 2, slot.center().y() - glyphExtent / 2),
            QSize(glyphExtent, glyphExtent));
    icon(glyph, titleGlyphColor(t, enabled, active, state, close))
            .paint(painter, glyphRect, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
}

// Rounded-top clip/outline path for the header band: the frame's top
// corners follow MdiFrameRadius, the bottom edge stays square (it meets
// PE_FrameWindow seamlessly at the divider). Built as the union of the full
// rounded rect with the square-bottomed lower half so the arcs are true
// circular segments matching roundedRect().
QPainterPath roundedTopPath(const QRectF &rect, qreal radius)
{
    QPainterPath path;
    path.addRoundedRect(rect, radius, radius);
    if (rect.height() > radius) {
        QPainterPath bottom;
        bottom.addRect(
                QRectF(rect.left(), rect.top() + radius, rect.width(), rect.height() - radius));
        return path.united(bottom);
    }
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
        const bool allCornersRounded = (titleBar->titleBarState & Qt::WindowMinimized) != 0;
        const QRectF bounds(titleBar->rect);
        QPainterPath fillShape;
        if (allCornersRounded)
            fillShape.addRoundedRect(bounds, MdiFrameRadius, MdiFrameRadius);
        else
            fillShape = roundedTopPath(bounds, MdiFrameRadius);

        const bool onBackdrop = paintsDirectlyOnBackdrop(widget);
        if (onBackdrop) {
            // Source-clear the exact header shape (top-only rounded normally,
            // 4-corner rounded when minimized) intersected with any dirty clip
            // so the bottom 8x8 wedges above the divider are cleared too.
            painter->save();
            painter->setClipPath(fillShape, Qt::IntersectClip);
            painter->setCompositionMode(QPainter::CompositionMode_Source);
            painter->fillRect(titleBar->rect, Qt::transparent);
            painter->restore();
        }
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setClipPath(fillShape, Qt::IntersectClip);
        // Veiled card fill over a live material, same recipe as the dock
        // title band (CE_DockWidgetTitle) — but read from the widget
        // palette: Qt's title-bar option palette deliberately maps Base to
        // Highlight (the classic saturated caption), which must not leak
        // into the Fluent header fill. Hosted QMdiSubWindows disable
        // autoFillBackground so rounded top corners reveal the workspace, so
        // in opaque mode prime the clipped shape with t.surface before
        // compositing the translucent Base tone (otherwise Base blends with
        // QMdiArea's grey workspace).
        if (!onBackdrop)
            painter->fillRect(titleBar->rect, t.surface);
        painter->fillRect(
                titleBar->rect,
                cardRefillTone(widget ? widget->palette() : titleBar->palette, onBackdrop));

        if (titleBar->subControls & QStyle::SC_TitleBarLabel) {
            const QRect label =
                    style->subControlRect(control, titleBar, QStyle::SC_TitleBarLabel, widget);
            if (!allCornersRounded) {
                painter->setPen(t.stroke);
                painter->drawLine(titleBar->rect.left() + 1, titleBar->rect.bottom(),
                                  titleBar->rect.right() - 1, titleBar->rect.bottom());
            }

            if (!titleBar->text.isEmpty() && label.isValid()) {
                // Caption text keeps the painter font Qt set for the title
                // bar (CaptionTextBlockStyle metrics): the strong dock-title
                // font read low against the divider in Designer.
                painter->setPen(!enabled         ? t.textDisabled
                                        : active ? t.textPrimary
                                                 : t.textTertiary);
                const Qt::TextElideMode elide =
                        titleBar->direction == Qt::RightToLeft ? Qt::ElideLeft : Qt::ElideRight;
                painter->drawText(
                        label,
                        QStyle::visualAlignment(titleBar->direction,
                                                Qt::AlignLeft | Qt::AlignVCenter),
                        painter->fontMetrics().elidedText(titleBar->text, elide, label.width()));
            }
        }

        const std::pair<QStyle::SubControl, Icon> glyphs[] = {
            { QStyle::SC_TitleBarMinButton, Icon::Minimize },
            { QStyle::SC_TitleBarMaxButton, Icon::Maximize },
            { QStyle::SC_TitleBarNormalButton, Icon::Restore },
            { QStyle::SC_TitleBarShadeButton, Icon::ChevronUp },
            { QStyle::SC_TitleBarUnshadeButton, Icon::ChevronDown },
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
                // Prefer the live window icon: option.icon is the menu icon
                // cached at subwindow creation (the SP_TitleBarMenuButton
                // fallback when no icon existed yet), which misses icons
                // Designer assigns afterwards; the application icon and
                // then Qt's bundled fallback logo follow (the same fallback
                // QCommonStyle's SP_TitleBarMenuButton icon carries).
                const QIcon liveIcon = widget ? widget->windowIcon() : QIcon();
                QIcon sysIcon = liveIcon;
                if (sysIcon.isNull())
                    sysIcon = QGuiApplication::windowIcon();
                if (sysIcon.isNull())
                    sysIcon = QIcon(
                            QStringLiteral(":/qt-project.org/qmessagebox/images/qtlogo-64.png"));
                if (sysIcon.isNull())
                    sysIcon = titleBar->icon;
                if (!sysIcon.isNull()) {
                    sysIcon.paint(painter, glyphRect, Qt::AlignCenter);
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
        if (allCornersRounded) {
            roundedRect(painter, bounds, Qt::transparent, t.cardStroke, MdiFrameRadius);
        } else {
            // Paint the 1 px outer cardStroke inset by 0.5 px (matching
            // roundedRect's PE_FrameWindow stroke below) outside the fill
            // clip so the outer half of the antialiased corner arc is never
            // clipped away, while clipping bottom at titleBar->rect.bottom().
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setClipRect(titleBar->rect, Qt::IntersectClip);
            painter->setPen(QPen(t.cardStroke, 1.0));
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(roundedTopPath(bounds.adjusted(0.5, 0.5, -0.5, 1.0), MdiFrameRadius));
            painter->restore();
        }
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
