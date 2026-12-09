// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include <QRect>
#include <QRectF>
#include <QStyle>
#include "winui3density_p.h"
#include <optional>

class QStyleOption;
class QStyleOptionComplex;
class QStyleOptionSlider;
class QWidget;

namespace WinUI3::Private {

// Null contract: option may be null (metric queries commonly arrive with a
// null or default-constructed option, e.g. QMenuBar geometry). A null option
// yields std::nullopt / SC_None rather than dereferencing; callers must
// treat nullopt as "no WinUI override, fall back to base QStyle".
std::optional<int> pixelMetricValue(QStyle::PixelMetric metric, const QStyleOption *option,
                                    const QWidget *widget);

// RadialGauge-derived QDial geometry, shared by paint, subcontrol rects and
// hit testing so the needle and the SC_DialHandle cannot drift apart.
int dialScaleWidth(const QRect &rect);
QRect dialRingRect(const QRect &rect);
qreal dialValueFraction(const QStyleOptionSlider &dial);
QPointF dialNeedleTip(const QRect &rect, const QStyleOptionSlider &dial);

// The toggle track is a fixed 40 x 20 logical-pixel slot.  Keep its layout
// direction math in one place so painting and pointer interaction cannot
// disagree at the inclusive right edge of QRect.
QRect toggleTrackRect(const QRect &bounds, Qt::LayoutDirection direction);
QRect toggleTrackRect(const QRect &bounds, Qt::LayoutDirection direction, DensityMode mode);
// Toggle thumb center/size math beside toggleTrackRect so the paint path and
// any future hit-test consumer share one definition.
QRectF toggleKnobRect(const QRectF &track, qreal position, qreal hover, qreal press,
                      Qt::LayoutDirection direction);
// Inverse of the rest-position knob-centre mapping in toggleKnobRect. Given an
// x relative to toggleTrackRect's left edge, recover the toggle position so
// pointer drag and painting cannot drift apart. The caller clamps the result.
qreal togglePositionFromTrackX(qreal trackX, Qt::LayoutDirection direction);

// Same null contract as pixelMetricValue: a null option returns nullopt
// (no WinUI override) without dereferencing.
std::optional<QRect> complexControlRect(QStyle::ComplexControl control,
                                        const QStyleOptionComplex *option,
                                        QStyle::SubControl subControl, const QWidget *widget);

// Null option or a position outside option->rect returns SC_None without
// dereferencing.
std::optional<QStyle::SubControl> complexControlHitTest(QStyle::ComplexControl control,
                                                        const QStyleOptionComplex *option,
                                                        const QPoint &position,
                                                        const QWidget *widget);

} // namespace WinUI3::Private
