// SPDX-License-Identifier: LGPL-2.1-or-later
#include "winui3paint_p.h"

#include "winui3qtcompat_p.h"
#include "winui3tokens_p.h"

#include <winui3style/winui3icons.h>

#include <QApplication>
#include <QCache>
#include <QImage>
#include <QLineF>
#include <QLinearGradient>
#include <QPaintEngine>
#include <QPainter>
#include <QStyle>
#include <QThread>

#include <cmath>
#include <cstring>

namespace WinUI3::PaintPrivate {

void roundedRect(QPainter *painter, const QRectF &rect, const QColor &fill, const QColor &stroke,
                 qreal radius, qreal strokeWidth)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    // WinUI ButtonBorder sits inside the control bounds: fill to the rect
    // edge, then stroke fully inside it. A centered 1px QPen straddles the
    // edge and its outer half blends outside as a soft halo (the fuzzy zoom).
    painter->setPen(Qt::NoPen);
    painter->setBrush(fill);
    painter->drawRoundedRect(rect, radius, radius);
    if (stroke.alpha() > 0) {
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(stroke, strokeWidth));
        painter->drawRoundedRect(rect.adjusted(strokeWidth / 2.0, strokeWidth / 2.0,
                                               -strokeWidth / 2.0, -strokeWidth / 2.0),
                                 radius, radius);
    }
    painter->restore();
}

void paintThemedIcon(QPainter *painter, const QIcon &source, const QRectF &rect,
                     Qt::Alignment alignment, const QColor &foreground, QIcon::Mode mode,
                     QIcon::State state)
{
    if (source.isNull() || rect.isEmpty())
        return;
    const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
    const QSize requestedSize(qMax(1, qRound(rect.width())), qMax(1, qRound(rect.height())));
    const QPixmap pixmap = iconPixmap(source, requestedSize, dpr, foreground, mode, state);
    if (pixmap.isNull())
        return;
    const QSizeF logicalSize = Private::deviceIndependentSize(pixmap);
    QPointF topLeft = rect.topLeft();
    if (alignment & Qt::AlignRight)
        topLeft.setX(rect.right() - logicalSize.width());
    else if (alignment & Qt::AlignHCenter)
        topLeft.setX(rect.center().x() - logicalSize.width() / 2.0);
    if (alignment & Qt::AlignBottom)
        topLeft.setY(rect.bottom() - logicalSize.height());
    else if (alignment & Qt::AlignVCenter)
        topLeft.setY(rect.center().y() - logicalSize.height() / 2.0);
    painter->drawPixmap(topLeft, pixmap);
}

void paintRotatedIcon(QPainter *painter, const QIcon &source, const QRectF &rect,
                      qreal angleDegrees, const QColor &foreground, QIcon::Mode mode,
                      QIcon::State state)
{
    if (source.isNull() || rect.isEmpty())
        return;
    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    const QPointF center = rect.center();
    painter->translate(center);
    painter->rotate(angleDegrees);
    painter->translate(-center);
    paintThemedIcon(painter, source, rect, Qt::AlignCenter, foreground, mode, state);
    painter->restore();
}

QRectF visualRectF(Qt::LayoutDirection direction, const QRectF &bounds, const QRectF &logical)
{
    if (direction == Qt::LeftToRight)
        return logical;
    return QRectF(bounds.left() + bounds.right() - logical.right(), logical.top(), logical.width(),
                  logical.height());
}

void paintDropdownChevron(QPainter *painter, const QIcon &source, const QRect &bounds,
                          Qt::LayoutDirection direction, const QColor &foreground, QIcon::Mode mode,
                          QIcon::State state, bool centerInBounds)
{
    // WinUI places a 12 px AnimatedIcon box 14 px from the trailing edge.
    // Its AnimatedChevronDownSmall artwork is narrower than the 12 px Segoe
    // Fluent fallback, so render that fallback at 10 px while preserving
    // the official box position. Inside a split-button dropdown half the
    // box centers instead (official template: right padding 0).
    constexpr int glyphBoxSize = 12;
    constexpr int glyphTrailingMargin = 14;
    constexpr int fallbackGlyphSize = 10;
    const QRect logicalGlyphBox(
            centerInBounds ? bounds.center().x() - glyphBoxSize / 2
                           : bounds.right() - glyphTrailingMargin - glyphBoxSize + 1,
            bounds.top() + (bounds.height() - glyphBoxSize) / 2, glyphBoxSize, glyphBoxSize);
    const QRect logicalChevron(logicalGlyphBox.left() + (glyphBoxSize - fallbackGlyphSize) / 2,
                               logicalGlyphBox.top() + (glyphBoxSize - fallbackGlyphSize) / 2,
                               fallbackGlyphSize, fallbackGlyphSize);
    const QRect chevronRect = QStyle::visualRect(direction, bounds, logicalChevron);
    paintThemedIcon(painter, source, chevronRect, Qt::AlignCenter, foreground, mode, state);
}

static void borderedSurface(QPainter *painter, const QRectF &rect, const QColor &fill,
                            const QBrush &border, qreal radius, qreal strokeWidth, bool cosmetic)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    // XAML Border insets the background inside the border ring, so the
    // translucent stroke composites over the parent surface, not the fill.
    qreal insetX = strokeWidth;
    qreal insetY = strokeWidth;
    if (cosmetic) {
        const QTransform transform = painter->deviceTransform();
        const qreal areaScale = qAbs(transform.determinant());
        if (transform.isAffine() && areaScale > 0.0) {
            // The area scale divided by an edge's length scale gives the
            // perpendicular scale, including device DPR and painter zoom.
            insetX *= std::hypot(transform.m21(), transform.m22()) / areaScale;
            insetY *= std::hypot(transform.m11(), transform.m12()) / areaScale;
        } else {
            insetX = insetY = strokeWidth / painter->device()->devicePixelRatioF();
        }
    }
    painter->setPen(Qt::NoPen);
    painter->setBrush(fill);
    const QRectF fillRect = rect.adjusted(insetX, insetY, -insetX, -insetY);
    if (!fillRect.isEmpty())
        painter->drawRoundedRect(fillRect, qMax(0.0, radius - insetX), qMax(0.0, radius - insetY));
    QPen borderPen(border, strokeWidth);
    borderPen.setCosmetic(cosmetic);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(borderPen);
    painter->drawRoundedRect(
            rect.adjusted(insetX / 2.0, insetY / 2.0, -insetX / 2.0, -insetY / 2.0), radius,
            radius);
    painter->restore();
}

void controlSurface(QPainter *painter, const QRectF &rect, const QColor &fill,
                    const QColor &strokeTop, const QColor &strokeBottom, qreal radius,
                    qreal strokeWidth)
{
    struct ControlBorder
    {
        qreal x = 0.0;
        qreal top = 0.0;
        qreal bottom = 0.0;
        QColor strokeTop;
        QColor strokeBottom;
        QBrush brush;
    };
    // Consecutive buttons of the same height and palette can share the
    // brush while Qt rasterizes each border against its actual backdrop.
    static thread_local ControlBorder cached;
    if (cached.brush.style() == Qt::NoBrush || cached.x != rect.x() || cached.top != rect.top()
        || cached.bottom != rect.bottom() || cached.strokeTop != strokeTop
        || cached.strokeBottom != strokeBottom) {
        QLinearGradient border(rect.topLeft(), rect.bottomLeft());
        border.setColorAt(0.0, strokeTop);
        border.setColorAt(1.0, strokeBottom);
        cached = { rect.x(), rect.top(), rect.bottom(), strokeTop, strokeBottom, QBrush(border) };
    }
    const QBrush border = cached.brush;
    borderedSurface(painter, rect, fill, border, radius, strokeWidth, true);
}

namespace {

struct ButtonSurfaceKey
{
    QSize size;
    quint64 scaleBits;
    quint64 fill;
    quint64 strokeTop;
    quint64 strokeBottom;

    bool operator==(const ButtonSurfaceKey &other) const
    {
        return size == other.size && scaleBits == other.scaleBits && fill == other.fill
                && strokeTop == other.strokeTop && strokeBottom == other.strokeBottom;
    }
};

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
using CacheHash = size_t;
#else
using CacheHash = uint;
#endif

CacheHash qHash(const ButtonSurfaceKey &key, CacheHash seed = 0)
{
    seed = ::qHash(key.size.width() | key.size.height() << 9, seed);
    seed ^= ::qHash(key.scaleBits, seed);
    seed ^= ::qHash(key.fill, seed);
    seed ^= ::qHash(key.strokeTop, seed);
    return seed ^ ::qHash(key.strokeBottom, seed);
}

bool drawCachedButtonSurface(QPainter *painter, const QRect &rect, const QColor &fill,
                             const QColor &strokeTop, const QColor &strokeBottom)
{
    if (rect.isEmpty() || rect.width() > 256 || rect.height() > 128 || !qApp
        || QThread::currentThread() != qApp->thread()
        || painter->compositionMode() != QPainter::CompositionMode_SourceOver
        || painter->opacity() != 1.0 || painter->paintEngine()->type() != QPaintEngine::Raster
        || fill.spec() != QColor::Rgb || strokeTop.spec() != QColor::Rgb
        || strokeBottom.spec() != QColor::Rgb)
        return false;

    const QPaintDevice *device = painter->device();
    if (device->devType() == QInternal::Image) {
        const auto format = static_cast<const QImage *>(device)->format();
        if (format != QImage::Format_ARGB32_Premultiplied && format != QImage::Format_RGB32)
            return false;
    } else if (device->devType() != QInternal::Widget) {
        return false;
    }

    const qreal scale = device->devicePixelRatioF();
    const QTransform transform = painter->deviceTransform();
    if (scale < 1.0 || scale > 2.5 || transform.type() > QTransform::TxScale
        || transform.m11() != scale || transform.m22() != scale)
        return false;
    const QPointF origin = transform.map(QPointF(rect.topLeft()));
    if (origin.x() != std::floor(origin.x()) || origin.y() != std::floor(origin.y()))
        return false;

    // Keep a separate byte-bounded cache for button panels. Paint the source
    // at device resolution so the destination's backdrop still shows through.
    constexpr int maxCacheBytes = 4 * 1024 * 1024;
    static QCache<ButtonSurfaceKey, QImage> images(maxCacheBytes);
    quint64 scaleBits = 0;
    std::memcpy(&scaleBits, &scale, sizeof(scaleBits));
    const ButtonSurfaceKey key{ rect.size(), scaleBits, quint64(fill.rgba64()),
                                quint64(strokeTop.rgba64()), quint64(strokeBottom.rgba64()) };
    if (const QImage *cached = images.object(key)) {
        painter->drawImage(rect.topLeft(), *cached);
        return true;
    }

    QImage image(QSize(qRound(rect.width() * scale), qRound(rect.height() * scale)),
                 QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return false;
    image.setDevicePixelRatio(scale);
    image.fill(Qt::transparent);
    QPainter buffer(&image);
    controlSurface(&buffer, QRectF(QPointF(), rect.size()), fill, strokeTop, strokeBottom,
                   Private::ControlRadius);
    buffer.end();
    painter->drawImage(rect.topLeft(), image);
    const int bytes = image.bytesPerLine() * image.height();
    images.insert(key, new QImage(std::move(image)), bytes);
    return true;
}

} // namespace

void buttonSurface(QPainter *painter, const QRect &rect, const QColor &fill,
                   const QColor &strokeTop, const QColor &strokeBottom, bool cacheable)
{
    if (!cacheable || !drawCachedButtonSurface(painter, rect, fill, strokeTop, strokeBottom))
        controlSurface(painter, rect, fill, strokeTop, strokeBottom, Private::ControlRadius);
}

void editorSurface(QPainter *painter, const QRectF &rect, const QColor &fill, const QColor &stroke,
                   const QColor &strokeStrong, qreal radius, bool enabled)
{
    QLinearGradient border(rect.bottomLeft() - QPointF(0, Private::EditorElevationGradientHeight),
                           rect.bottomLeft());
    border.setColorAt(0.0, stroke);
    border.setColorAt(Private::EditorElevationStrongStop, enabled ? strokeStrong : stroke);
    border.setColorAt(1.0, enabled ? strokeStrong : stroke);
    borderedSurface(painter, rect, fill, QBrush(border), radius, Private::EditorBorderThickness,
                    false);
}

void drawEditorFocusUnderline(QPainter *painter, const QRectF &rect, const QColor &accent,
                              qreal radius)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter->setClipPath(clip);
    painter->setPen(QPen(accent, 2.0, Qt::SolidLine, Qt::FlatCap));
    painter->drawLine(rect.left(), rect.bottom() - 1, rect.right(), rect.bottom() - 1);
    painter->restore();
}

void paintFocusRing(QPainter *painter, const QRectF &rect, const QColor &outer, const QColor &inner,
                    qreal outerInset, qreal innerInset, qreal outerRadius, qreal innerRadius)
{
    Q_ASSERT(painter && painter->isActive());
    // Per-site contract, see header: the inner ring sits inside the outer
    // ring with non-negative radii. Clamp in release so uncorrelated doubles
    // degrade to coincident rings instead of inverted/negative painting.
    Q_ASSERT(outerRadius >= 0.0 && innerRadius >= 0.0);
    Q_ASSERT(innerInset >= outerInset && innerRadius <= outerRadius);
    outerRadius = qMax<qreal>(outerRadius, 0.0);
    innerRadius = qMin<qreal>(qMax<qreal>(innerRadius, 0.0), outerRadius);
    innerInset = qMax(innerInset, outerInset);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(outer, 2));
    painter->drawRoundedRect(rect.adjusted(outerInset, outerInset, -outerInset, -outerInset),
                             outerRadius, outerRadius);
    painter->setPen(QPen(inner, 1));
    painter->drawRoundedRect(rect.adjusted(innerInset, innerInset, -innerInset, -innerInset),
                             innerRadius, innerRadius);
    painter->restore();
}

void paintGrayscaleText(QPainter *painter, const QRect &rect, int flags, const QFont &font,
                        const QColor &color, const QString &text, const QStyle *style)
{
    if (!painter || text.isEmpty())
        return;
    painter->save();
    // QFont::NoSubpixelAntialias caps the rasterizer to neutral grayscale
    // coverage: no LCD-stripe R/B fringes. Lives on the font copy used for
    // this paint only; the widget font is never mutated.
    if (font.styleStrategy() & QFont::NoSubpixelAntialias) {
        painter->setFont(font);
    } else {
        struct DerivedFont
        {
            QFont source;
            QFont result;
            bool initialized = false;
        };
        // A single entry retains at most two fonts. Reuse only when the
        // inputs share the actual Qt font data, including device attributes.
        static thread_local DerivedFont cached;
        const auto resolveMask = [](const QFont &value) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            return value.resolveMask();
#else
            return value.resolve();
#endif
        };
        if (!cached.initialized || !font.isCopyOf(cached.source)
            || resolveMask(font) != resolveMask(cached.source)) {
            cached.source = font;
            cached.result = font;
            cached.result.setStyleStrategy(static_cast<QFont::StyleStrategy>(
                    font.styleStrategy() | QFont::NoSubpixelAntialias));
            cached.initialized = true;
        }
        painter->setFont(cached.result);
    }
    painter->setPen(color);
    painter->setRenderHint(QPainter::TextAntialiasing, true);
    // Same Alt-reveal as menus: hide the mnemonic underline until the style
    // hint says underlines show (Windows hides them until Alt).
    int textFlags = flags;
    const QStyle *hintStyle = style ? style : QApplication::style();
    if ((flags & Qt::TextShowMnemonic) && hintStyle->styleHint(QStyle::SH_UnderlineShortcut) == 0)
        textFlags |= Qt::TextHideMnemonic;
    painter->drawText(rect, textFlags, text);
    painter->restore();
}

QRectF snappedEllipseRect(const QRectF &logicalBounds, qreal logicalDiameter,
                          const QPainter *painter)
{
    if (!painter || !painter->device())
        return QRectF(logicalBounds.center().x() - logicalDiameter / 2.0,
                      logicalBounds.center().y() - logicalDiameter / 2.0, logicalDiameter,
                      logicalDiameter);
    const QTransform device = painter->deviceTransform();
    const qreal sx = qAbs(device.m11());
    const qreal sy = qAbs(device.m22());
    if (sx <= 0.0 || sy <= 0.0 || !std::isfinite(sx) || !std::isfinite(sy))
        return QRectF(logicalBounds.center().x() - logicalDiameter / 2.0,
                      logicalBounds.center().y() - logicalDiameter / 2.0, logicalDiameter,
                      logicalDiameter);

    // Snap the center to a whole device pixel but keep the diameter
    // fractional: quantizing the size during an animated grow (e.g. the radio
    // dot's 12 -> 14 px hover expansion) makes it lurch in discrete steps
    // while the surrounding brushes ease continuously.
    const QPointF physicalCenter = device.map(logicalBounds.center());
    const QPointF snappedCenter(qRound(physicalCenter.x()), qRound(physicalCenter.y()));
    const QPointF logicalCenter = device.inverted().map(snappedCenter);
    return QRectF(logicalCenter.x() - logicalDiameter / 2.0,
                  logicalCenter.y() - logicalDiameter / 2.0, logicalDiameter, logicalDiameter);
}

QRectF snappedRect(const QRectF &logicalRect, const QPainter *painter)
{
    if (!painter || !painter->device())
        return logicalRect;

    const QTransform device = painter->deviceTransform();
    const qreal sx = qAbs(device.m11());
    const qreal sy = qAbs(device.m22());
    if (sx <= 0.0 || sy <= 0.0 || !std::isfinite(sx) || !std::isfinite(sy))
        return logicalRect;

    const QPointF physicalTopLeft = device.map(logicalRect.topLeft());
    const QPointF snappedTopLeft(qRound(physicalTopLeft.x()), qRound(physicalTopLeft.y()));
    const QPointF logicalTopLeft = device.inverted().map(snappedTopLeft);
    return QRectF(logicalTopLeft.x(), logicalTopLeft.y(), logicalRect.width(),
                  logicalRect.height());
}

QPointF animatedAcceptPoint(const QRectF &indicator, qreal x, qreal y)
{
    constexpr qreal canvas = 48.0;
    constexpr qreal sourceScale = 0.7;
    return QPointF(indicator.left() + indicator.width() * (24.0 + sourceScale * x) / canvas,
                   indicator.top() + indicator.height() * (23.0 + sourceScale * y) / canvas);
}

QPainterPath animatedAcceptPath(const QRectF &indicator)
{
    QPainterPath path;
    path.moveTo(animatedAcceptPoint(indicator, -15.172, 0.016));
    path.lineTo(animatedAcceptPoint(indicator, -5.0, 10.188));
    path.lineTo(animatedAcceptPoint(indicator, 15.337, -10.337));
    return path;
}

QPainterPath animatedAcceptTrimmedPath(const QRectF &indicator, qreal progress)
{
    const QPainterPath full = animatedAcceptPath(indicator);
    const QPointF start = full.elementAt(0);
    const QPointF middle = full.elementAt(1);
    const QPointF end = full.elementAt(2);
    const qreal firstLength = QLineF(start, middle).length();
    const qreal secondLength = QLineF(middle, end).length();
    const qreal totalLength = firstLength + secondLength;
    const qreal visible = qBound<qreal>(0.0, progress, 1.0) * totalLength;

    QPainterPath result;
    result.moveTo(start);
    if (visible <= firstLength) {
        result.lineTo(QPointF(start.x() + (middle.x() - start.x()) * visible / firstLength,
                              start.y() + (middle.y() - start.y()) * visible / firstLength));
    } else {
        result.lineTo(middle);
        const qreal second = visible - firstLength;
        result.lineTo(QPointF(middle.x() + (end.x() - middle.x()) * second / secondLength,
                              middle.y() + (end.y() - middle.y()) * second / secondLength));
    }
    return result;
}

QRect headerSortIndicatorRect(const QStyleOptionHeader &header)
{
    // WinUI DataGrid column header template: the SortIcon sits in a trailing
    // column with MinWidth="32", the 12 px glyph centred in that column, and
    // the header's right padding ends at the section's trailing edge.
    constexpr int sortIconColumn = 32;
    return QStyle::alignedRect(header.direction, Qt::AlignRight | Qt::AlignVCenter,
                               QSize(sortIconColumn, header.rect.height()), header.rect);
}

QRectF snappedSplitterGrip(const QRectF &grip, bool horizontal, const QPainter *painter)
{
    if (!painter || !painter->device())
        return grip;

    const QTransform device = painter->deviceTransform();
    const qreal signedScale = horizontal ? device.m11() : device.m22();
    const qreal scale = qAbs(signedScale);
    if (scale <= 0.0 || !std::isfinite(scale) || !std::isfinite(signedScale))
        return grip;

    const qreal origin = horizontal ? device.dx() : device.dy();
    const qreal center = horizontal ? grip.center().x() : grip.center().y();
    const qreal physicalCenter = origin + center * signedScale;
    const qreal snappedCenter = qRound(physicalCenter - 0.5) + 0.5;
    const qreal physicalOffset = snappedCenter - physicalCenter;
    if (qAbs(physicalOffset) < 0.001)
        return grip;
    const qreal logicalOffset = physicalOffset / signedScale;
    QRectF result = grip;
    if (horizontal)
        result.translate(logicalOffset, 0.0);
    else
        result.translate(0.0, logicalOffset);
    return result;
}

} // namespace WinUI3::PaintPrivate
