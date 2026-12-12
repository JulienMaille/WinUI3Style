// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include <winui3style/winui3global.h>

#include <QColor>
#include <QIcon>
#include <QPainterPath>
#include <QRectF>
#include <QStyleOption>

class QPainter;

namespace WinUI3::PaintPrivate {

// Private style entry used by the compiled SettingsCard to delegate its
// continuously rotating chevron to QStyle without constructing rotated
// pixmaps or adding a custom child widget.
inline constexpr QStyle::PrimitiveElement SettingsCardChevronPrimitive =
        static_cast<QStyle::PrimitiveElement>(QStyle::PE_CustomBase + 1);

// Stateless drawing and device-pixel alignment primitives shared by the
// style facade and private item delegates. Keeping these here avoids each
// rendering path growing a subtly different copy of the same operation.
//
// Pointer contract: every helper taking a QPainter* requires a non-null,
// active painter. Callers pass the painter they received from Qt's paint
// dispatch (never null there); the implementations assert rather than
// silently no-op so a contract violation fails loudly in debug builds
// instead of producing a silently unpainted frame in release.
void roundedRect(QPainter *painter, const QRectF &rect, const QColor &fill, const QColor &stroke,
                 qreal radius, qreal strokeWidth = 1.0);

void paintThemedIcon(QPainter *painter, const QIcon &source, const QRectF &rect,
                     Qt::Alignment alignment, const QColor &foreground,
                     QIcon::Mode mode = QIcon::Normal, QIcon::State state = QIcon::Off);

// Draws a themed icon rotated in place around its own center. The
// SettingsExpander/SettingsCard chevron rotates with expansion progress
// (0 deg collapsed, 180 deg expanded) instead of swapping Down/Up artwork.
void paintRotatedIcon(QPainter *painter, const QIcon &source, const QRectF &rect,
                      qreal angleDegrees, const QColor &foreground,
                      QIcon::Mode mode = QIcon::Normal, QIcon::State state = QIcon::Off);

QRectF visualRectF(Qt::LayoutDirection direction, const QRectF &bounds, const QRectF &logical);

WINUI3STYLE_EXPORT void controlSurface(QPainter *painter, const QRectF &rect, const QColor &fill,
                                       const QColor &strokeTop, const QColor &strokeBottom,
                                       qreal radius, qreal strokeWidth = 1.0);

WINUI3STYLE_EXPORT void buttonSurface(QPainter *painter, const QRect &rect, const QColor &fill,
                                      const QColor &strokeTop, const QColor &strokeBottom,
                                      bool cacheable);

// TextControlElevationBorderBrush: default stroke until the bottom 2 DIP,
// strong stroke over the final DIP. Disabled uses the uniform default brush.
void editorSurface(QPainter *painter, const QRectF &rect, const QColor &fill, const QColor &stroke,
                   const QColor &strokeStrong, qreal radius, bool enabled);

// Draw the WinUI editor focus underline: a 2 px accent line along the bottom
// edge, clipped to the control's rounded-corner path so the ends follow the
// chamfer instead of running edge-to-edge. Shared by TextBox and NumberBox.
void drawEditorFocusUnderline(QPainter *painter, const QRectF &rect, const QColor &accent,
                              qreal radius);

// WinUI keyboard focus ring: 2 px outer + 1 px inner rounded rects. The
// per-site adjusted() insets and radii are copied into the call args, never
// unified by judgment; visual diffs hide there. Per-site contract (checked
// with Q_ASSERT in debug, clamped in release): non-negative radii, and the
// inner ring must sit inside the outer ring (innerInset >= outerInset,
// innerRadius <= outerRadius); uncorrelated doubles would silently invert
// the rings or paint at negative radius.
void paintFocusRing(QPainter *painter, const QRectF &rect, const QColor &outer, const QColor &inner,
                    qreal outerInset, qreal innerInset, qreal outerRadius, qreal innerRadius);

// WinUI text antialiases in grayscale (DirectWrite neutral coverage); Qt's
// default LCD subpixel rendering leaves R/B fringes that read as color halos
// on non-RGB-striped outputs (measured 2026-09-10: #bd855d/#4c85e8 fringes vs
// official #8685a5/#4e4d60 neutrals). One helper owns font+pen+grayscale for
// every style-painted label so call sites cannot drift back to ClearType.
void paintGrayscaleText(QPainter *painter, const QRect &rect, int flags, const QFont &font,
                        const QColor &color, const QString &text, const QStyle *style);
// Centers a fixed-diameter circle on the bounds center, snapping only the
// center to a device pixel. Use for circular glyphs (radio dot, toggle knob)
// whose size must stay fractional during animated growth. For rects whose
// flat edges must be crisp on device pixels, use snappedRect below instead.
QRectF snappedEllipseRect(const QRectF &logicalBounds, qreal logicalDiameter,
                          const QPainter *painter);

// Snap a rect's origin to a whole device pixel while preserving its logical
// size. Unlike snappedEllipseRect, the rect's edges (not just the center) are
// aligned, giving crisp flat segments on pill-shaped surfaces.
QRectF snappedRect(const QRectF &logicalRect, const QPainter *painter);

QPointF animatedAcceptPoint(const QRectF &indicator, qreal x, qreal y);
QPainterPath animatedAcceptPath(const QRectF &indicator);
QPainterPath animatedAcceptTrimmedPath(const QRectF &indicator, qreal progress);

QRect headerSortIndicatorRect(const QStyleOptionHeader &header);

QRectF snappedSplitterGrip(const QRectF &grip, bool horizontal, const QPainter *painter);

// WinUI's 12 px dropdown chevron: 10 px Segoe Fluent artwork centered in a
// 12 px box. For full-width buttons the box sits 14 px from the trailing
// edge; inside a split-button dropdown half it centers in the half
// (official SplitButton: chevron horizontally centered, right padding 0).
// One definition for the ComboBox arrow, PushButton/ToolButton menu
// indicators and submenu chevrons so every dropdown glyph renders
// identically.
void paintDropdownChevron(QPainter *painter, const QIcon &source, const QRect &bounds,
                          Qt::LayoutDirection direction, const QColor &foreground,
                          QIcon::Mode mode = QIcon::Normal, QIcon::State state = QIcon::Off,
                          bool centerInBounds = false);

} // namespace WinUI3::PaintPrivate
