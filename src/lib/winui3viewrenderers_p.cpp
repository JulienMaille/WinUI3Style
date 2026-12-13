// SPDX-License-Identifier: LGPL-2.1-or-later
#include "winui3viewrenderers_p.h"

#include "winui3paint_p.h"
#include "winui3menus_p.h"
#include "winui3frameproperties_p.h"
#include "winui3helpers_p.h"
#include "winui3style_properties_p.h"
#include "winui3surfaces_p.h"
#include "winui3tokens_p.h"
#include "winui3typography_p.h"

#include <winui3style/winui3icons.h>
#include <winui3style/winui3style.h>

#include <QLayout>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QStyle>
#include <QStyleOptionComboBox>
#include <QStyleOptionProgressBar>
#include <QStyleOptionSizeGrip>
#include <QTextBoundaryFinder>
#include <QTextEdit>
#include <QTextLayout>
#include <QtMath>

#include <QAbstractItemView>
#include <QHeaderView>
#include <QApplication>
#include <QCursor>
#include <QCalendarWidget>
#include <QComboBox>
#include <QCompleter>
#include <QLCDNumber>
#include <QListView>
#include <QMdiSubWindow>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionDockWidget>
#include <QStyleOptionFrame>
#include <QStyleOptionHeader>
#include <QStyleOptionProgressBar>
#include <QStyleOptionSizeGrip>
#include <QStyleOptionTab>
#include <QStyleOptionToolBox>
#include <QStyleOptionViewItem>
#include <QTableView>
#include <QTabBar>
#include <QTabWidget>
#include <QTreeView>
#include <QVariant>

namespace WinUI3::Private {
using namespace PaintPrivate;

namespace {

QString elideTableCellLine(QString text, const QFontMetricsF &metrics, Qt::TextElideMode mode,
                           int width, bool hasHiddenLines)
{
    if (!hasHiddenLines)
        return metrics.elidedText(text, mode, width);

    const qreal advance = metrics.horizontalAdvance(text);
    if (advance > width)
        return metrics.elidedText(text, mode, width);

    const QChar ellipsis(0x2026);
    auto position = mode == Qt::ElideLeft ? 0 : text.size();
    if (mode == Qt::ElideMiddle && !text.isEmpty()) {
        QTextBoundaryFinder graphemes(QTextBoundaryFinder::Grapheme, text);
        graphemes.setPosition(text.size() / 2);
        position = graphemes.isAtBoundary() ? graphemes.position() : graphemes.toPreviousBoundary();
    }
    QString marked = text;
    marked.insert(position, ellipsis);
    if (metrics.horizontalAdvance(marked) <= width)
        return marked;

    // Force Qt to elide the original so that only one ellipsis is rendered.
    text = metrics.elidedText(text, mode, qCeil(advance) - 1);
    if (text.isEmpty() && metrics.horizontalAdvance(ellipsis) <= width)
        return QString(ellipsis);
    return text;
}

void drawWrappedTableCellText(QPainter *painter, const QStyleOptionViewItem &option,
                              const QRect &rect, int textFlags)
{
    if (option.textElideMode == Qt::ElideNone) {
        painter->drawText(rect, textFlags, option.text);
        return;
    }
    QString normalized = option.text;
    normalized.replace(QLatin1Char('\n'), QChar::LineSeparator);
    normalized.replace(QLatin1Char('\t'), QLatin1Char(' '));
    normalized.replace(QLatin1Char('\r'), QLatin1Char(' '));
    const QFontMetricsF metrics(option.font);
    const Qt::LayoutDirection direction = painter->layoutDirection();
    const bool reuseFittingLine = direction == Qt::LeftToRight
            && (QStyle::visualAlignment(direction, Qt::Alignment(textFlags)) & Qt::AlignLeft)
            && !(textFlags & Qt::AlignJustify) && normalized == option.text
            && !option.text.contains(QChar(0x009c)) && !option.font.underline()
            && !option.font.overline() && !option.font.strikeOut()
            && metrics == QFontMetricsF(painter->font(), painter->device());
    QTextLayout layout(normalized, option.font);
    layout.setCacheEnabled(reuseFittingLine);
    QTextOption textOption;
    textOption.setWrapMode(QTextOption::WordWrap);
    textOption.setTextDirection(direction);
    textOption.setAlignment(textFlags & Qt::AlignJustify ? Qt::AlignJustify : Qt::AlignLeft);
    layout.setTextOption(textOption);
    QList<QTextLine> lines;
    const qreal leading = metrics.leading();
    qreal height = -leading;
    bool overflow = false;
    layout.beginLayout();
    while (true) {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(rect.width());
        // QPainter rounds line origins, not individual line heights.
        const qreal top = qCeil(height + leading);
        const qreal nextHeight = top + line.ascent() + line.descent();
        if (!lines.isEmpty() && qFloor(nextHeight) > rect.height()) {
            overflow = true;
            break;
        }
        line.setPosition(QPointF(0, top));
        lines.append(line);
        height = nextHeight;
        overflow |= line.naturalTextWidth() > rect.width();
    }
    layout.endLayout();
    if (!overflow) {
        if (reuseFittingLine && lines.size() == 1) {
            // The fit check already shaped this line. Match QPainter's
            // vertical offset using the unrounded ascent plus descent.
            qreal y = rect.top();
            if (textFlags & Qt::AlignBottom)
                y += rect.height() - height;
            else if (textFlags & Qt::AlignVCenter)
                y += (rect.height() - height) / 2;
            lines.front().draw(painter, QPointF(rect.left(), y));
        } else {
            painter->drawText(rect, textFlags, option.text);
        }
        return;
    }
    const qreal top = rect.top()
            + (textFlags & Qt::AlignBottom ? rect.height() - height : (rect.height() - height) / 2);
    const Qt::Alignment alignment = QStyle::visualAlignment(
            painter->layoutDirection(),
            Qt::Alignment(textFlags & (Qt::AlignHorizontal_Mask | Qt::AlignAbsolute)));
    for (int i = 0; i < lines.size(); ++i) {
        const QTextLine line = lines.at(i);
        const bool hiddenLines =
                i == lines.size() - 1 && line.textStart() + line.textLength() < normalized.size();
        if (!hiddenLines && line.naturalTextWidth() <= rect.width()) {
            qreal left = rect.left();
            if (alignment & Qt::AlignRight) {
                left += rect.width() - line.horizontalAdvance();
                if (direction == Qt::RightToLeft
                    || (direction == Qt::LayoutDirectionAuto && normalized.isRightToLeft())) {
                    const int end = line.textStart() + line.textLength();
                    int trailing = end;
                    while (trailing > line.textStart() && normalized.at(trailing - 1).isSpace())
                        --trailing;
                    // Qt's RTL wrap spaces are visually leading, outside horizontalAdvance().
                    left -= metrics.horizontalAdvance(normalized.mid(trailing, end - trailing));
                }
            } else if (alignment & Qt::AlignHCenter)
                left += (rect.width() - line.horizontalAdvance()) / 2;
            line.draw(painter, QPointF(left, top));
            continue;
        }
        const auto start = line.textStart();
        // A soft wrap can continue the same paragraph, but a hard break starts a new one.
        const auto end = hiddenLines ? normalized.indexOf(QChar::LineSeparator, start)
                                     : start + line.textLength();
        QString text = normalized.mid(start, end < 0 ? -1 : end - start);
        if (text.endsWith(QChar::LineSeparator))
            text.chop(1);
        text = elideTableCellLine(text, metrics, option.textElideMode, rect.width(), hiddenLines);
        if (lines.size() == 1) {
            // Elision can remove a fallback font run and change the line height.
            painter->drawText(rect, (textFlags & ~int(Qt::TextWordWrap)) | Qt::TextSingleLine,
                              text);
            return;
        }
        painter->drawText(
                QRectF(rect.left(), top + line.y(), rect.width(), line.ascent() + line.descent()),
                (textFlags & ~int(Qt::TextWordWrap | Qt::AlignVertical_Mask)) | Qt::AlignTop
                        | Qt::TextSingleLine | Qt::TextDontClip,
                text);
    }
}

QFont controlLabelFont(const QWidget *widget)
{
    QFont font = widget ? widget->font() : QApplication::font();
    // The stock WinUI label uses 12 px over the style's 14 px application
    // font. An explicit widget font or a replaced application font belongs
    // to the host application and must not be silently reset here.
    if (!widget || (!widget->testAttribute(Qt::WA_SetFont) && font.pixelSize() == 14))
        font.setPixelSize(12);
    return font;
}

const QAbstractItemView *itemView(const QWidget *widget)
{
    if (const auto *view = qobject_cast<const QAbstractItemView *>(widget))
        return view;
    for (const QWidget *candidate = widget; candidate; candidate = candidate->parentWidget()) {
        if (const auto *view = qobject_cast<const QAbstractItemView *>(candidate))
            return view;
    }
    return nullptr;
}

bool completerPopupView(const QAbstractItemView *view)
{
    return view
            && (view->property(completerOwnerProperty).isValid()
                || qobject_cast<const QCompleter *>(view->parent()));
}

// QCalendarWidget uses a QTableView for its day grid, but that grid is not a
// WinUI flyout list. Applying the flyout's leading checkmark/content gutter to
// each seven-column day cell leaves no room for the date text (the old popup
// renderer starts text at x=42). Keep calendar cells on the regular item-view
// geometry while still allowing the popup surface itself to be prepared.
bool calendarPopupView(const QWidget *widget)
{
    if (!widget)
        return false;
    if (qobject_cast<const QCalendarWidget *>(widget->window()))
        return true;
    for (const QWidget *candidate = widget; candidate; candidate = candidate->parentWidget()) {
        if (qobject_cast<const QCalendarWidget *>(candidate))
            return true;
    }
    return false;
}

constexpr int itemSelectionMarkerWidth = 3;
constexpr int itemSelectionMarkerInset = 2;
constexpr int treeBranchMarkerClearance = 4;
constexpr int comboPopupItemPaddingLeft = 11;
constexpr int comboPopupItemPaddingTop = 5;
constexpr int comboPopupItemPaddingRight = 11;
constexpr int comboPopupItemPaddingBottom = 7;

const QAbstractItemView *selectionMarkerView(const QWidget *widget)
{
    const QAbstractItemView *view = itemView(widget);
    if (!view || (view->window() && view->window()->windowType() == Qt::Popup))
        return nullptr;
    if (qobject_cast<const QTableView *>(view))
        return nullptr;
    if (!qobject_cast<const QListView *>(view) && !qobject_cast<const QTreeView *>(view))
        return nullptr;
    return view;
}

QRect selectionMarkerRect(const QStyleOptionViewItem &option, const QAbstractItemView *view)
{
    if (!view || !view->viewport())
        return {};

    // The TreeView marker belongs to the row's viewport, not to the tree
    // content slot. Keeping it in the leading viewport gutter prevents the
    // hierarchy indentation from moving the selection affordance.
    const QRect viewport = view->viewport()->rect();
    const int y = option.rect.center().y() - 8;
    if (option.direction == Qt::RightToLeft) {
        return QRect(viewport.right() - itemSelectionMarkerInset - itemSelectionMarkerWidth + 1, y,
                     itemSelectionMarkerWidth, 16);
    }
    return QRect(viewport.left() + itemSelectionMarkerInset, y, itemSelectionMarkerWidth, 16);
}

// The pinned DataGrid column header template puts its content in a
// ContentPresenter with HorizontalAlignment="Left" inside a Grid that carries
// Padding="12,0,0,0", with the sort icon in a trailing MinWidth="32" column.
// Qt's horizontal QHeaderView instead defaults to AlignCenter, which leaves a
// sortable header visibly off-centre once the trailing sort column is
// reserved. Keep the template's leading edge unless the model publishes an
// explicit TextAlignmentRole for the section.
Qt::Alignment headerContentAlignment(const QStyleOptionHeader &header, const QWidget *widget)
{
    const auto *view = qobject_cast<const QHeaderView *>(widget);
    if (view && view->model()) {
        const QVariant role = view->model()->headerData(header.section, header.orientation,
                                                        Qt::TextAlignmentRole);
        if (role.isValid()) {
            const Qt::Alignment explicitAlignment = Qt::Alignment(role.toInt())
                    & (Qt::AlignLeft | Qt::AlignRight | Qt::AlignHCenter);
            if (explicitAlignment)
                return explicitAlignment;
        }
    }
    return Qt::AlignLeft;
}

} // namespace

bool calendarNavigationBarWidget(const QWidget *widget)
{
    return widget && widget->objectName() == QStringLiteral("qt_calendar_navigationbar")
            && qobject_cast<const QCalendarWidget *>(widget->parentWidget());
}

bool drawWidgetBackdropPrimitive(const Style *style, const QStyleOption *option, QPainter *painter,
                                 const QWidget *widget)
{
    if (!option || !painter)
        return false;
    if (dockTitleBarWidget(widget)) {
        QStyleOptionDockWidget dock;
        dockTitleStyleOption(widget, &dock);
        style->drawControl(QStyle::CE_DockWidgetTitle, &dock, painter, widget);
        return true;
    }
    if (calendarNavigationBarWidget(widget)) {
        if (widget->window()->windowType() == Qt::Popup) {
            const QPalette popupPalette = widget->window()->palette();
            const QColor surface = popupPalette.color(QPalette::Window);
            if (!clearForBackdropFill(painter, widget, option->rect, surface)) {
                // A non-composited popup can keep the translucent flyout
                // tint in its Window role. SourceOver-painting it over the
                // already opaque calendar surface adds a second layer with
                // square edges (same contour as issue #241 in menus).
                painter->fillRect(option->rect,
                                  surface.alpha() < 255 ? popupSurfaceColor(popupPalette)
                                                        : surface);
            }
            return true;
        }
        // Inline lane under a granted backdrop must read the same
        // single-composite ink as the day cells: Source-fill the resolved bar
        // surface instead of layering a second SourceOver fill over the
        // calendar fill beneath (which drifts toward opaque). Refused and
        // offscreen fallbacks keep the plain fill.
        const QColor lane = widget->palette().color(QPalette::Window);
        if (!clearForBackdropFill(painter, widget, option->rect, lane))
            painter->fillRect(option->rect, lane);
        return true;
    }

    if (isCardViewport(widget) && eraseForBackdrop(painter, widget, option->rect)) {
        // In-card scroll viewport (reviewer 2026-10-06 tree-selection
        // overlay): the viewport's auto-filled Base layer would double over
        // the card veil, so the sync stops the autofill and the viewport
        // repaints the card tone itself here — erase plus Source replace
        // (exact tone, never layered, smear-safe on scroll exposes).
        // Roles stay intact for tone reads; bars and plain containers keep
        // their own paths. Must precede the card-interior guard below,
        // which would otherwise return without painting (stale blits).
        painter->save();
        painter->setCompositionMode(QPainter::CompositionMode_Source);
        painter->fillRect(option->rect, veiledCard(tokens(option->palette).layer, true));
        painter->restore();
        return true;
    }

    if (insideOpaqueCard(widget)) {
        // Card interiors own their surface: the card already painted its
        // veiled fill (CC_GroupBox / PE_FrameTabWidget / the SettingsCard
        // frame), and Qt dispatches PE_Widget here for any child with
        // WA_StyledBackground. The Source-clear below would punch that fill
        // to alpha 0 (the Dialogs-page holes; same guard as the slider and
        // scrollbar erases). Return without painting so the card fill the
        // parent already laid survives, and so this skipped primitive never
        // falls through to the coveredPrimitive assert.
        return true;
    }

    const bool nonPopupWindow = widget && widget->isWindow() && widget->windowType() != Qt::Popup;
    if (eraseForBackdrop(painter, widget, option->rect, nonPopupWindow ? 0.0 : ControlRadius)) {
        // erase is disabled here (StyledBackground, no autofill) and neither
        // the island nor its descendants repaint fully on scroll/hover/page
        // switches, so shifted frames accumulate as permanent smear until a
        // resize reallocates the buffer. DWM composites the material
        // underneath. The island itself (zero-alpha Window role) clears and
        // returns; descendants clear the same way and fall through so their
        // content paints over the freshly erased rect (the island has no
        // fill to punch through). Unrelated widgets keep Qt's default erase
        // path: the paintsDirectlyOnBackdrop gate already excluded opaque
        // islands and non-Composited fallbacks, so this branch never runs
        // for them.
        if (widget->palette().color(QPalette::Window).alpha() == 0)
            return true;
        if (widget->window()->windowType() == Qt::Popup) {
            // Recipe 1 completion for a granted popup backdrop: PE_PanelMenu
            // has already laid the ONE popup tint over the DWM acrylic
            // (preparePopupSurface re-tints Window/Base to it, 178 Dark /
            // 242 Light) and this erase just Source-cleared a child rect
            // inside it. Without the refill the view/viewport tail stays
            // alpha 0 — the fully transparent band behind the last
            // combo-popup rows. Source-fill the SAME tint, clipped to the
            // popup's rounded surface (OverlayRadius, mapped into widget
            // coordinates) so the corner cutouts outside the flyout keep
            // their transparency, then return; NONE never reaches this
            // branch because the gate is false without a granted backdrop.
            const QColor tint = widget->palette().color(QPalette::Window);
            const QWidget *popup = widget->window();
            const QPoint origin = widget->mapTo(popup, QPoint(0, 0));
            const QRect surface(-origin, popup->size());
            painter->save();
            QPainterPath clip;
            clip.addRoundedRect(QRectF(surface), OverlayRadius, OverlayRadius);
            // Intersect, never replace: dirty-region clips arrive already set.
            painter->setClipPath(clip, Qt::IntersectClip);
            painter->setCompositionMode(QPainter::CompositionMode_Source);
            painter->fillRect(option->rect, tint);
            painter->restore();
            return true;
        }
        // The source clear is the complete PE_Widget background on a live
        // material. The widget's content paints in its own subsequent paths.
        return true;
    }

    // PE_Widget's background contract: autofilled widgets keep Qt's own
    // erase path, but a WA_StyledBackground widget without autofill relies
    // on the style alone (Designer gradient-editor defect: its preset list
    // showed backing-store garbage). Fill the widget's background role with
    // Source replacement: a translucent SourceOver fill would accumulate
    // over stale backing-store rows between frames (selection ghosting in
    // Designer trees). Composite over the Window role first so the result
    // is the single-layer color Qt's autofill would produce.
    if (widget && widget->testAttribute(Qt::WA_StyledBackground) && !widget->autoFillBackground()) {
        const QColor bg = widget->palette().color(widget->backgroundRole());
        QColor under = widget->palette().color(QPalette::Window);
        under.setAlpha(255);
        QColor composed = mix(under, bg, bg.alphaF());
        composed.setAlpha(255);
        painter->save();
        painter->setCompositionMode(QPainter::CompositionMode_Source);
        painter->fillRect(option->rect, composed);
        painter->restore();
    }
    return true;
}

// Shared splitter/dock-resize grip: one color and geometry language for
// every resizable split — secondary stroke at rest (visible enough to
// discover, still far from the scrollbar thumb's strong fill), accent
// on hover/press. Trial geometry: three dots, which read nothing like
// the adjacent ScrollBar thumb pill the earlier capsule mimicked; dots
// grow slightly on hover/press. Keyboard focus gets the standard focus
// ring around the handle rect.
static void drawSplitterGrip(const QStyleOption *option, QPainter *painter, const QWidget *widget)
{
    const Tokens t = tokens(option->palette);
    // Hover is handle-local: the painted widget for CE_Splitter is the
    // splitter, whose hover frame also rises over the panes (ancestor
    // Enter), so the grip must key off the pointer being over the handle
    // rect in the painter's own widget. Synthetic paints onto QImage
    // (tests) have no widget device and keep the frame/state fallback.
    const QWidget *gripWidget = painter->device()->devType() == QInternal::Widget
            ? static_cast<const QWidget *>(painter->device())
            : nullptr;
    const qreal hover = gripWidget
            ? (option->rect.contains(gripWidget->mapFromGlobal(QCursor::pos()))
                       ? progress(gripWidget, hoverProperty, 1.0)
                       : 0.0)
            : progress(widget, hoverProperty, option->state & QStyle::State_MouseOver ? 1.0 : 0.0);
    const qreal press =
            progress(widget, pressProperty, option->state & QStyle::State_Sunken ? 1.0 : 0.0);
    const qreal state = qMax(hover, press);
    QColor color = mix(t.splitterStrokeHover, t.accentFill, state);
    const bool horizontal = option->state & QStyle::State_Horizontal;
    const qreal radius = 1.5 + 0.5 * state;
    const qreal axisLength = horizontal ? option->rect.height() : option->rect.width();
    const qreal spacing = qMin(8.0, qMax(0.0, (axisLength - 12.0) / 2.0 - radius));
    const QPointF center = QRectF(option->rect).center();
    for (int i = -1; i <= 1; ++i) {
        const qreal offset = spacing * i;
        QRectF dot(horizontal ? center.x() - radius : center.x() + offset - radius,
                   horizontal ? center.y() + offset - radius : center.y() - radius, 2.0 * radius,
                   2.0 * radius);
        dot = snappedSplitterGrip(dot, horizontal, painter);
        roundedRect(painter, dot, color, Qt::transparent, radius);
    }
    if (widget && (option->state & QStyle::State_HasFocus) && keyboardFocusVisible(widget))
        paintFocusRing(painter, QRectF(option->rect), t.focusOuter, t.focusInner, 1, 3,
                       ControlRadius, ControlRadius - 1);
}

bool drawChromePrimitive(const Style *, QStyle::PrimitiveElement element,
                         const QStyleOption *option, QPainter *painter, const QWidget *widget)
{
    if (!option || !painter)
        return false;
    if (element != QStyle::PE_FrameFocusRect && element != QStyle::PE_PanelTipLabel
        && element != QStyle::PE_PanelStatusBar && element != QStyle::PE_IndicatorArrowDown
        && element != QStyle::PE_IndicatorArrowLeft && element != QStyle::PE_IndicatorArrowRight
        && element != QStyle::PE_IndicatorArrowUp && element != QStyle::PE_Frame
        && element != QStyle::PE_IndicatorToolBarSeparator
        && element != QStyle::PE_IndicatorToolBarHandle)
        return false;
    using namespace WinUI3::Private;
    const WinUI3::Private::Tokens t = tokens(option->palette);
    const bool enabled = option->state & QStyle::State_Enabled;

    if (element == QStyle::PE_FrameFocusRect) {
        if (!keyboardFocusVisible(widget))
            return true;
        const qreal focus =
                progress(widget, focusProperty, option->state & QStyle::State_HasFocus ? 1.0 : 0.0);
        if (focus <= 0.01)
            return true;
        QColor outer = t.focusOuter;
        QColor inner = t.focusInner;
        outer.setAlphaF(outer.alphaF() * focus);
        inner.setAlphaF(inner.alphaF() * focus);
        paintFocusRing(painter, option->rect, outer, inner, 1, 3, ControlRadius + 2, ControlRadius);
        return true;
    }

    if (element == QStyle::PE_PanelTipLabel) {
        // The card owns the whole window rect. Qt fills the tooltip window with
        // QPalette::Window, the surface is clipped by the compositor's rounded
        // corner (with a window region only where DWM has no small radius), and
        // anything the card left unpainted showed as a darker rim around it.
        // The stroke therefore sits on the window edge; where DWM rounds at the
        // default radius instead of the small one, the wedge outside the card's
        // curve is still the card's own fill rather than the window tone.
        const QColor fill = t.tooltipFill;
        // Alpha-backed slider value tips have no native corner clipping.
        // Keep their exterior transparent; opaque QTipLabel windows still
        // require the full fill to avoid a darker native-background rim.
        if (!widget || !widget->testAttribute(Qt::WA_TranslucentBackground))
            painter->fillRect(option->rect, fill);
        else
            roundedRect(painter, QRectF(option->rect), fill, Qt::transparent, ControlRadius);
        // The tooltip outline is the Button outline: the same controlSurface
        // primitive and the same ControlElevationBorderBrush gradient tokens
        // (t.stroke at the top, t.strokeSecondary at the bottom). The live
        // Gallery shows identical outlines, so there is no tooltip-only
        // stroke token and no shadow overlay; the card interior stays clean.
        controlSurface(painter, QRectF(option->rect), fill, t.stroke, t.strokeSecondary,
                       ControlRadius);
        return true;
    }

    if (element == QStyle::PE_PanelStatusBar) {
        // Recipe 2 (mirror PE_PanelMenuBar): reveal the live material under
        // a composited backdrop. Erase first; on a direct backdrop paint
        // only the 1px top stroke and return transparent with no Window
        // fill. The opaque fill below is the non-Composited fallback.
        if (eraseForBackdrop(painter, widget, option->rect)) {
            painter->setPen(QPen(t.stroke, 1));
            painter->drawLine(option->rect.topLeft(), option->rect.topRight());
            return true;
        }
        painter->fillRect(option->rect, option->palette.color(QPalette::Window));
        painter->setPen(QPen(t.stroke, 1));
        painter->drawLine(option->rect.topLeft(), option->rect.topRight());
        return true;
    }

    if (element == QStyle::PE_IndicatorArrowDown || element == QStyle::PE_IndicatorArrowLeft
        || element == QStyle::PE_IndicatorArrowRight || element == QStyle::PE_IndicatorArrowUp) {
        WinUI3::icon(arrowIcon(element), enabled ? t.textPrimary : t.textDisabled)
                .paint(painter, option->rect, Qt::AlignCenter,
                       enabled ? QIcon::Normal : QIcon::Disabled);
        return true;
    }

    if (element == QStyle::PE_Frame && widget && widget->window()
        && widget->window()->windowType() == Qt::Popup) {
        // preparePopupSurface already rebound the popup palette's Window role
        // to the raised translucent-layer stand-in color.
        const QColor popupSurface = option->palette.color(QPalette::Window);
        controlSurface(painter, option->rect, popupSurface, t.flyoutStroke, t.flyoutStroke,
                       OverlayRadius);
        return true;
    }

    if (element == QStyle::PE_Frame && qobject_cast<const QAbstractItemView *>(widget)) {
        roundedRect(painter, QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5), Qt::transparent,
                    t.stroke, ControlRadius);
        return true;
    }

    if (element == QStyle::PE_Frame) {
        if (const QWidget *editor = richTextEditor(widget)) {
            const bool focused = editor->hasFocus();
            const bool editorEnabled = option->state & QStyle::State_Enabled;
            const QColor fill = !editorEnabled ? t.controlDisabled
                    : focused
                    ? t.editorFocusedFill
                    : (option->state & QStyle::State_MouseOver ? t.controlHover : t.control);
            eraseForBackdrop(painter, widget, option->rect, ControlRadius);
            controlSurface(painter, option->rect,
                           veiledCard(fill, paintsDirectlyOnBackdrop(widget)), t.stroke,
                           t.strokeSecondary, ControlRadius);
            if (focused)
                drawEditorFocusUnderline(painter, QRectF(option->rect), t.accentFill,
                                         ControlRadius);
            return true;
        }
        return false;
    }

    if (element == QStyle::PE_IndicatorToolBarHandle) {
        // WinUI's CommandBar has no toolbar grip template, so this is a
        // consistency extension from pinned tokens: the same three-dot
        // grip as the splitter/dock sizer, resting at splitterStrokeHover
        // and strengthening to accent on hover, replacing the base
        // style's bevel double-lines. The SE_ToolBarHandle rect remains
        // the drag affordance with Qt's SizeAll cursor over it. Hover is
        // scoped to the handle rect: the toolbar-wide hover progress
        // would accent the grip while the pointer is over unrelated
        // buttons.
        const bool overHandle =
                widget && option->rect.contains(widget->mapFromGlobal(QCursor::pos()));
        const qreal hover = overHandle ? progress(widget, hoverProperty, 1.0) : 0.0;
        const QColor grip = mix(t.splitterStrokeHover, t.accentFill, hover);
        const bool horizontal = option->state & QStyle::State_Horizontal;
        const qreal radius = 1.5 + 0.5 * hover;
        const qreal axisLength = horizontal ? option->rect.height() : option->rect.width();
        const qreal spacing = qMin(8.0, qMax(0.0, (axisLength - 12.0) / 2.0 - radius));
        const QPointF center = QRectF(option->rect).center();
        for (int i = -1; i <= 1; ++i) {
            const qreal offset = spacing * i;
            QRectF dot(horizontal ? center.x() - radius : center.x() + offset - radius,
                       horizontal ? center.y() + offset - radius : center.y() - radius,
                       2.0 * radius, 2.0 * radius);
            dot = snappedSplitterGrip(dot, horizontal, painter);
            roundedRect(painter, dot, grip, Qt::transparent, radius);
        }
        return true;
    }

    // PE_IndicatorToolBarSeparator
    painter->save();
    painter->setPen(QPen(t.stroke, 1));
    if (option->state & QStyle::State_Horizontal) {
        const int x = option->rect.center().x();
        painter->drawLine(x, option->rect.top() + 8, x, option->rect.bottom() - 8);
    } else {
        const int y = option->rect.center().y();
        painter->drawLine(option->rect.left() + 8, y, option->rect.right() - 8, y);
    }
    painter->restore();
    return true;
}

bool drawChromeControl(const Style *style, QStyle::ControlElement element,
                       const QStyleOption *option, QPainter *painter, const QWidget *widget)
{
    if (!option || !painter)
        return false;
    if (element != QStyle::CE_ShapedFrame && element != QStyle::CE_ComboBoxLabel
        && element != QStyle::CE_ProgressBar && element != QStyle::CE_ProgressBarGroove
        && element != QStyle::CE_ProgressBarContents && element != QStyle::CE_ProgressBarLabel
        && element != QStyle::CE_ToolBar && element != QStyle::CE_SizeGrip
        && element != QStyle::CE_ToolBoxTab)
        return false;
    using namespace WinUI3::Private;
    const Tokens t = tokens(option->palette);

    if (element == QStyle::CE_ShapedFrame && widget
        && widget->objectName() == QLatin1String(calendarPopupBorderObjectName)) {
        // QCalendarPopup's calendar child covers its full client rect. The
        // transparent, input-pass-through stock frame is therefore the only
        // style-owned layer above that child. CalendarView's pinned
        // BorderBrush is ControlStrokeColorDefaultBrush;
        // retain the calendar's already-rendered surface beneath that boundary.
        controlSurface(painter, option->rect, Qt::transparent, t.stroke, t.stroke, OverlayRadius);
        return true;
    }

    if (element == QStyle::CE_ShapedFrame && widget && qobject_cast<const QLCDNumber *>(widget)) {
        // QLCDNumber's default Box|Raised frame would reach the base style's
        // 3D bevel. Paint the Fluent control outline instead; the segment
        // paint below it is the widget's own. NoFrame stays frameless, and
        // shapes with no box outline fall back to the base style.
        const auto *frameOption = qstyleoption_cast<const QStyleOptionFrame *>(option);
        if (!frameOption)
            return false;
        if (frameOption->frameShape == QFrame::NoFrame)
            return true;
        if (frameOption->frameShape != QFrame::Box && frameOption->frameShape != QFrame::Panel
            && frameOption->frameShape != QFrame::StyledPanel)
            return false;
        eraseForBackdrop(painter, widget, option->rect);
        controlSurface(painter, option->rect, Qt::transparent, t.stroke, t.stroke, ControlRadius,
                       frameOption->lineWidth > 0 ? frameOption->lineWidth : 1);
        return true;
    }

    if (element == QStyle::CE_ShapedFrame && widget
        && widget->property(WinUI3::Style::SettingsCardProperty).toBool()) {
        // Card-interactive iff an expandable child is present. The compiled
        // SettingsCard spells it as an expandable host with a layout; the
        // stock composition marks the collapsible child with
        // winuiSettingsCardExpansion. Trailing-only cards (Notifications/
        // Updates) keep the resting control fill and ignore header clicks.
        const bool interactive = settingsCardInteractive(widget);
        const QWidget *expansion = settingsCardExpansionHost(widget);
        const qreal hover = interactive
                ? progress(widget, hoverProperty,
                           option->state & QStyle::State_MouseOver ? 1.0 : 0.0)
                : 0.0;
        const qreal press = interactive ? qMax(progress(widget, pressProperty),
                                               (option->state & QStyle::State_Sunken) ? 1.0 : 0.0)
                                        : 0.0;
        QColor fill = mix(t.control, t.controlHover, hover * (1.0 - press));
        fill = mix(fill, t.controlPressed, press);
        // Cards veil over a live material (VeiledCardAlpha, same recipe as
        // CC_GroupBox): an opaque card bands over Mica. Erase first so
        // hover frames cannot accumulate, then veil; off-material the fill
        // stays opaque as before.
        // SettingsCard.xaml (CommunityToolkit/Windows a2fa47ad) sets
        // CornerRadius={ThemeResource ControlCornerRadius} on DefaultSettings-
        // CardStyle, and CornerRadius_themeresources.xaml (microsoft-ui-xaml
        // 9f89c2da) defines ControlCornerRadius 4,4,4,4 - the control radius,
        // not OverlayCornerRadius 8, which belongs to flyout/popup surfaces
        // (issue #111). The SettingsExpander card and its items inherit the
        // same value, so the erase and the painted surface share it.
        eraseForBackdrop(painter, widget, option->rect, ControlRadius);
        if (paintsDirectlyOnBackdrop(widget))
            fill.setAlpha(qMin(fill.alpha(), VeiledCardAlpha));
        controlSurface(painter, option->rect, fill, t.stroke, t.strokeSecondary, ControlRadius);
        // The header's bottom border remains visible above the expanded
        // content. Both stock and compiled compositions delegate it here.
        const QWidget *content = expansion
                ? expansion
                : widget->findChild<QWidget *>(
                          QStringLiteral("_winui_settings_card_expandableHost"),
                          Qt::FindDirectChildrenOnly);
        if (content && content->isVisible() && content->height() > 0 && content->y() > 0)
            painter->fillRect(
                    QRect(option->rect.left() + 1, content->y() - 1, option->rect.width() - 2, 1),
                    t.cardStroke);
        if (keyboardFocusVisible(widget)) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(t.focusOuter, 2.0));
            painter->drawRoundedRect(QRectF(option->rect).adjusted(2, 2, -3, -3), 6, 6);
            painter->setPen(QPen(t.focusInner, 1.0));
            painter->drawRoundedRect(QRectF(option->rect).adjusted(4, 4, -5, -5), 5, 5);
            painter->restore();
        }
        if (expansion) {
            // SettingsExpander.xaml: SettingsExpanderChevronButtonWidth/Height
            // 32 in a 32 px box whose Margin is 0,0,8,0; the AnimatedIcon is
            // 16x16 and rotates 0 -> 180 deg with IsExpanded. Expanded header
            // corners are top-only (ExpandDown), which the card stroke above
            // already keeps for the frame; the chevron stays centered on the
            // header, not on the whole expanded card.
            constexpr int chevronButtonSize = SettingsExpanderChevronBoxSize;
            constexpr int chevronTrailingMargin =
                    SettingsExpanderChevronMargin + SettingsCardBorderThickness;
            const int headerHeight =
                    qBound(0, settingsCardHeaderHeight(widget), option->rect.height());
            const QRect header(option->rect.left(), option->rect.top(), option->rect.width(),
                               headerHeight);
            const QRect logicalChevron(header.right() - chevronTrailingMargin - chevronButtonSize
                                               + 1,
                                       header.top() + (header.height() - chevronButtonSize) / 2,
                                       chevronButtonSize, chevronButtonSize);
            const QRect chevronBox = QStyle::visualRect(option->direction, header,
                                                        logicalChevron.intersected(header));
            const qreal angle = 180.0 * progress(widget, settingsCardExpansionProgressProperty);
            const bool enabled = option->state & QStyle::State_Enabled;
            const QColor foreground = enabled ? t.textPrimary : t.textDisabled;
            PaintPrivate::paintRotatedIcon(
                    painter, WinUI3::icon(WinUI3::Icon::ChevronDown, foreground),
                    QRectF(chevronBox.center().x() - SettingsExpanderChevronGlyphSize / 2,
                           chevronBox.center().y() - SettingsExpanderChevronGlyphSize / 2,
                           SettingsExpanderChevronGlyphSize, SettingsExpanderChevronGlyphSize),
                    angle, foreground, enabled ? QIcon::Normal : QIcon::Disabled);
        }
        return true;
    }

    if (element == QStyle::CE_ComboBoxLabel) {
        if (const auto *combo = qstyleoption_cast<const QStyleOptionComboBox *>(option)) {
            if (combo->editable)
                return true;
            QRect content = style->subControlRect(QStyle::CC_ComboBox, combo,
                                                  QStyle::SC_ComboBoxEditField, widget);
            // ComboBox_themeresources.xaml (9f89c2da): ComboBoxPadding 12,5,0,7
            // and ComboBoxItemThemePadding 11,5,11,7 put the label one pixel
            // above the geometric centre, just like the Button fix (#119).
            content.translate(0, -WinuiVerticalContentCenterOffset);
            if (!combo->currentIcon.isNull()) {
                const QSize iconSize = combo->iconSize.isValid() ? combo->iconSize : QSize(16, 16);
                const QRect logicalIcon(content.left(),
                                        content.center().y() - iconSize.height() / 2,
                                        iconSize.width(), iconSize.height());
                const QRect iconRect = QStyle::visualRect(option->direction, content, logicalIcon);
                paintThemedIcon(
                        painter, combo->currentIcon, iconRect, Qt::AlignCenter,
                        option->state & QStyle::State_Enabled ? t.textPrimary : t.textDisabled,
                        option->state & QStyle::State_Enabled ? QIcon::Normal : QIcon::Disabled);
                if (option->direction == Qt::RightToLeft)
                    content.setRight(iconRect.left() - 8);
                else
                    content.setLeft(iconRect.right() + 8);
            }
            painter->setPen(option->state & QStyle::State_Enabled ? t.textPrimary : t.textDisabled);
            painter->drawText(
                    content,
                    QStyle::visualAlignment(option->direction, Qt::AlignLeft | Qt::AlignVCenter),
                    option->fontMetrics.elidedText(combo->currentText, Qt::ElideRight,
                                                   content.width()));
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_ToolBoxTab) {
        if (const auto *tab = qstyleoption_cast<const QStyleOptionToolBox *>(option)) {
            const bool enabled = tab->state & QStyle::State_Enabled;
            const bool selected = tab->state & QStyle::State_Selected;
            const bool hovered = tab->state & QStyle::State_MouseOver;
            const bool pressed = hovered && (tab->state & QStyle::State_Sunken);
            // QToolBox is the stock stand-in for a WinUI Expander accordion:
            // each page button is one Expander header. Pinned values from
            // Expander_themeresources.xaml (microsoft-ui-xaml 9f89c2da,
            // schema 2.4): the header is the card itself - CardBackgroundFill-
            // ColorDefault with a 1 px CardStrokeColorDefault border that does
            // not change with state - with a 16 px content inset and a 32 px
            // trailing chevron button 8 px from the trailing edge, whose
            // background is the only surface that reacts to the pointer
            // (SubtleFillColorSecondary / Tertiary). Header typography is Body:
            // Qt's QToolBoxButton bolds the selected page, so the bold is
            // dropped by painting the option font as-is.
            constexpr int headerContentInset = 16; // ExpanderHeaderPadding 16,0,0,0
            constexpr int chevronButtonSize = 32; // ExpanderChevronButtonSize
            constexpr int chevronGlyphSize = 12; // ExpanderChevronGlyphSize
            constexpr int chevronTrailingMargin = 8; // ExpanderChevronMargin trailing 8
            constexpr int chevronContentGap = 20; // ExpanderChevronMargin leading 20
            constexpr qreal chevronRadius = 4.0; // ControlCornerRadius
            // Expander CornerRadius is ControlCornerRadius (4). ExpandDown
            // state keeps only the top corners on the header (TopCornerRadius-
            // FilterConverter), because the expanded content owns the bottom
            // ones; a collapsed header is a whole card.
            constexpr qreal headerRadius = 4.0;
            // Qt recolors each page button's palette from the page widget it
            // follows, so the same card recipe would render the expanded
            // header lighter than the collapsed ones. Resolve header tokens
            // from the toolbox instead: every Expander header is the same card.
            // Card recipe on the option palette, like every other renderer:
            // the option palette carries the widget's theme/layer with opaque
            // tokens, while an app-palette lookup can carry the translucent
            // veil palette and composite over each button's own background.
            const Tokens &ht = t;

            eraseForBackdrop(painter, widget, tab->rect, headerRadius);
            const QColor cardFill = veiledCard(ht.layer, paintsDirectlyOnBackdrop(widget));
            const auto headerPath = [&](const QRectF &r) {
                QPainterPath path;
                if (selected) {
                    path.moveTo(r.left(), r.bottom());
                    path.lineTo(r.left(), r.top() + headerRadius);
                    path.quadTo(r.left(), r.top(), r.left() + headerRadius, r.top());
                    path.lineTo(r.right() - headerRadius, r.top());
                    path.quadTo(r.right(), r.top(), r.right(), r.top() + headerRadius);
                    path.lineTo(r.right(), r.bottom());
                    path.closeSubpath();
                } else {
                    path.addRoundedRect(r, headerRadius, headerRadius);
                }
                return path;
            };
            if (cardFill.alpha() < 255 && !paintsDirectlyOnBackdrop(widget)) {
                // Qt recolors each page button's Window role from the page
                // widget that follows it, so a translucent card fill would
                // composite over a different leftover tone per header and the
                // accordion would show mismatched cards. The toolbox palette
                // is the one surface every header shares; clear to it first.
                // Clip to the header shape: the square tab rect includes the
                // rounded-corner cutouts, and filling those with the surface
                // token leaves darker corner pixels wherever the toolbox body
                // around the header is not the plain surface tone (#189).
                painter->save();
                painter->setClipPath(headerPath(QRectF(tab->rect)));
                painter->fillRect(tab->rect, tokens(widget->palette()).surface);
                painter->restore();
            }
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(cardFill);
            painter->drawPath(headerPath(QRectF(tab->rect)));
            if (ht.stroke.alpha() > 0) {
                // BorderThickness 1 is drawn inside the header bounds and stays
                // on every edge in both states (the content's top edge is 0).
                painter->setBrush(Qt::NoBrush);
                painter->setPen(QPen(ht.stroke, 1.0));
                painter->drawPath(headerPath(QRectF(tab->rect).adjusted(0.5, 0.5, -0.5, -0.5)));
            }
            painter->restore();

            const QRect logicalChevron(
                    tab->rect.right() - chevronTrailingMargin - chevronButtonSize + 1,
                    tab->rect.top() + (tab->rect.height() - chevronButtonSize) / 2,
                    chevronButtonSize, chevronButtonSize);
            if (pressed || hovered) {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing);
                painter->setPen(Qt::NoPen);
                painter->setBrush(pressed ? ht.subtlePressed : ht.subtleHover);
                painter->drawRoundedRect(
                        QStyle::visualRect(tab->direction, tab->rect, logicalChevron),
                        chevronRadius, chevronRadius);
                painter->restore();
            }
            const QColor headerText = enabled ? ht.textPrimary : ht.textDisabled;
            // QToolBoxButton::sizeHint is fontMetrics + 8 with no style hook, so
            // the row is ~27 px tall while ExpanderMinHeight is 48. Clamp the
            // chevron box to the row instead of drawing past it, so the pinned
            // corner radius stays visible.
            const QRect chevronBox = QStyle::visualRect(
                    tab->direction, tab->rect,
                    logicalChevron.intersected(QRect(logicalChevron.left(), tab->rect.top(),
                                                     logicalChevron.width(), tab->rect.height())));
            // QToolBoxButton::paintEvent hands the *toolbox* to the style, not
            // the button, so the per-header animation property is read from
            // the painter's device when that is the button being painted.
            const QWidget *chevronOwner = widget;
            if (const auto *device = dynamic_cast<const QWidget *>(painter->device())) {
                if (device != widget
                    && qstrcmp(device->metaObject()->className(), "QToolBoxButton") == 0)
                    chevronOwner = device;
            }
            const qreal chevronProgress = chevronOwner
                    ? progress(chevronOwner, toolBoxChevronProperty, selected ? 1.0 : 0.0)
                    : (selected ? 1.0 : 0.0);
            PaintPrivate::paintRotatedIcon(
                    painter, WinUI3::icon(WinUI3::Icon::ChevronDown, headerText),
                    QRectF(chevronBox.center().x() - chevronGlyphSize / 2.0,
                           chevronBox.center().y() - chevronGlyphSize / 2.0, chevronGlyphSize,
                           chevronGlyphSize),
                    180.0 * chevronProgress, headerText, enabled ? QIcon::Normal : QIcon::Disabled);

            QRect content(tab->rect.left() + headerContentInset, tab->rect.top(),
                          logicalChevron.left() - chevronContentGap
                                  - (tab->rect.left() + headerContentInset),
                          tab->rect.height());
            content = QStyle::visualRect(tab->direction, tab->rect, content);
            if (!tab->icon.isNull()) {
                const int iconExtent = style->pixelMetric(QStyle::PM_SmallIconSize, tab, widget);
                const QRect logicalIcon(content.left(), content.center().y() - iconExtent / 2,
                                        iconExtent, iconExtent);
                const QRect iconRect = QStyle::visualRect(tab->direction, content, logicalIcon);
                paintThemedIcon(painter, tab->icon, iconRect, Qt::AlignCenter, headerText,
                                enabled ? QIcon::Normal : QIcon::Disabled);
                // 8 px icon/text gap, the same per-site value as CE_ComboBoxLabel.
                content = tab->direction == Qt::RightToLeft
                        ? content.adjusted(0, 0, -(iconRect.width() + 8), 0)
                        : content.adjusted(iconRect.width() + 8, 0, 0, 0);
            }
            const QFont headerFont = widget ? widget->font() : QApplication::font();
            paintGrayscaleText(
                    painter, content,
                    QStyle::visualAlignment(tab->direction, Qt::AlignLeft | Qt::AlignVCenter),
                    headerFont, headerText,
                    QFontMetrics(headerFont).elidedText(tab->text, Qt::ElideRight, content.width()),
                    widget ? widget->style() : nullptr);
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_ProgressBar) {
        if (const auto *bar = qstyleoption_cast<const QStyleOptionProgressBar *>(option)) {
            style->drawControl(QStyle::CE_ProgressBarGroove, bar, painter, widget);
            style->drawControl(QStyle::CE_ProgressBarContents, bar, painter, widget);
            if (bar->textVisible)
                style->drawControl(QStyle::CE_ProgressBarLabel, bar, painter, widget);
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_ProgressBarGroove) {
        const auto *bar = qstyleoption_cast<const QStyleOptionProgressBar *>(option);
        const auto *progressBar = qobject_cast<const QProgressBar *>(widget);
        const bool horizontal = !progressBar || progressBar->orientation() == Qt::Horizontal;
        const bool textAboveLine = horizontal && bar && bar->textVisible && !bar->text.isEmpty();
        const QRect groove = horizontal
                ? (textAboveLine
                           // The label owns the bar's body; the track becomes a thin
                           // underline so the text never overlaps the fill.
                           ? QRect(option->rect.left(), option->rect.bottom() - 2,
                                   option->rect.width(), 3)
                           : QRect(option->rect.left(), option->rect.center().y() - 2,
                                   option->rect.width(), 4))
                : QRect(option->rect.center().x() - 2, option->rect.top(), 4,
                        option->rect.height());
        roundedRect(painter, groove, t.stroke, Qt::transparent, 2);
        return true;
    }

    if (element == QStyle::CE_ProgressBarContents) {
        if (const auto *bar = qstyleoption_cast<const QStyleOptionProgressBar *>(option)) {
            const auto *progressBar = qobject_cast<const QProgressBar *>(widget);
            const bool horizontal = !progressBar || progressBar->orientation() == Qt::Horizontal;
            const bool inverted =
                    progressBar ? progressBar->invertedAppearance() : bar->invertedAppearance;
            const bool textAboveLine =
                    horizontal && bar && bar->textVisible && !bar->text.isEmpty();
            const QRect track = horizontal
                    ? (textAboveLine ? QRect(option->rect.left(), option->rect.bottom() - 2,
                                             option->rect.width(), 3)
                                     : QRect(option->rect.left(), option->rect.center().y() - 2,
                                             option->rect.width(), 4))
                    : QRect(option->rect.center().x() - 2, option->rect.top(), 4,
                            option->rect.height());
            const QColor indicatorColor =
                    bar->state & QStyle::State_Enabled ? t.accentFill : t.accentFillDisabled;
            if (bar->minimum == 0 && bar->maximum == 0) {
                // ProgressRing-style indeterminate progress uses two
                // independently moving indicators.  The phase is advanced
                // by a widget-owned timer, so every repaint is intentional
                // and capture mode can freeze it at a stable value.
                const qreal phase = Style::animationsAllowed()
                        ? qBound<qreal>(0.0, progress(widget, progressPhaseProperty, 0.0), 1.0)
                        : 0.35;
                const int axis = horizontal ? track.width() : track.height();
                const int firstLength = qMax(12, axis / 4);
                const int secondLength = qMax(10, axis / 6);
                const bool reverse = horizontal ? (inverted != (bar->direction == Qt::RightToLeft))
                                                : !bar->invertedAppearance;
                const auto drawIndicator = [&](int length, qreal offset) {
                    const qreal travel = axis + length;
                    const int distance = qRound(travel * std::fmod(phase + offset, 1.0));
                    QRect indicator = track;
                    if (horizontal) {
                        const int left = reverse ? axis - distance : distance - length;
                        indicator.setLeft(track.left() + left);
                        indicator.setWidth(length);
                    } else {
                        const int top = reverse ? axis - distance : distance - length;
                        indicator.setTop(track.top() + top);
                        indicator.setHeight(length);
                    }
                    indicator = indicator.intersected(track);
                    if (!indicator.isEmpty())
                        roundedRect(painter, indicator, indicatorColor, Qt::transparent, 2);
                };
                drawIndicator(firstLength, 0.0);
                drawIndicator(secondLength, 0.5);
                return true;
            }
            const qint64 range = qint64(bar->maximum) - qint64(bar->minimum);
            const qint64 value = qint64(bar->progress) - qint64(bar->minimum);
            // The busy [0, 0] range took the indeterminate branch above. A
            // nonzero range with minimum == maximum is a completed bar: its
            // only valid value equals the bound, so it paints 100% rather
            // than an empty indicator.
            const qreal ratio = range > 0 ? qBound<qreal>(0, qreal(value) / qreal(range), 1)
                                          : (value >= 0 ? 1.0 : 0.0);
            QRect fill = track;
            if (horizontal) {
                const int length = qRound(track.width() * ratio);
                if (inverted != (bar->direction == Qt::RightToLeft))
                    fill.setLeft(track.right() - length + 1);
                else
                    fill.setWidth(length);
            } else {
                // Qt fills a vertical, non-inverted bar from the bottom up
                // (QCommonStyle flips "reverse" for vertical orientation), so
                // invertedAppearance must grow from the top instead.
                const int length = qRound(track.height() * ratio);
                if (inverted)
                    fill.setHeight(length);
                else
                    fill.setTop(track.bottom() - length + 1);
            }
            if (!fill.isEmpty())
                roundedRect(painter, fill, indicatorColor, Qt::transparent, 2);
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_ProgressBarLabel) {
        // WinUI's ProgressBar shows no inline percentage text, but Qt-based
        // applications may render meaningful information there with
        // textVisible=true. Keep their label: paint
        // it centered over the bar using the style's text color.
        if (const auto *bar = qstyleoption_cast<const QStyleOptionProgressBar *>(option)) {
            if (bar->textVisible && !bar->text.isEmpty()) {
                painter->save();
                const QPalette &pal = option->palette;
                const QPalette::ColorGroup group = !(bar->state & QStyle::State_Enabled)
                        ? QPalette::Disabled
                        : (bar->state & QStyle::State_Active ? QPalette::Active
                                                             : QPalette::Inactive);
                const QColor fg = pal.color(group, QPalette::WindowText);
                painter->setPen(QPen(fg));
                const auto *progressBar = qobject_cast<const QProgressBar *>(widget);
                const bool horizontal =
                        !progressBar || progressBar->orientation() == Qt::Horizontal;
                if (horizontal) {
                    // The thin track sits at the bottom of the rect; the label
                    // owns the area above it.  Elide so long transfer strings
                    // (e.g. "2,513,696 (22.0%)") never bleed past the bar.
                    const QRect labelRect = bar->rect.adjusted(0, 0, 0, -6);
                    painter->drawText(labelRect, Qt::AlignCenter,
                                      option->fontMetrics.elidedText(bar->text, Qt::ElideRight,
                                                                     labelRect.width()));
                } else {
                    painter->translate(bar->rect.center());
                    painter->rotate(bar->bottomToTop ? -90 : 90);
                    const QRect label(-bar->rect.height() / 2, -bar->rect.width() / 2,
                                      bar->rect.height(), bar->rect.width());
                    painter->drawText(label, Qt::AlignCenter, bar->text);
                }
                painter->restore();
            }
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_ToolBar) {
        // Recipe 2 (mirror PE_PanelMenuBar): on a direct backdrop the erase
        // reveals the live material, so return with no fill. The
        // SurfaceProperty-gated Window fill below is the non-Composited
        // fallback.
        if (eraseForBackdrop(painter, widget, option->rect))
            return true;
        if (widget && widget->property(Style::SurfaceProperty).isValid())
            painter->fillRect(option->rect, widget->palette().color(QPalette::Window));
        return true;
    }

    // CE_SizeGrip. Reached only for that element: every branch above returns
    // on match (or false on a failed option cast), so unlike the pre-S1
    // facade chain of separate `if (element == …)` blocks, nothing else may
    // fall through here. An unguarded tail once painted these dots on every
    // plain QFrame (CE_ShapedFrame without the settings-card property).
    if (element != QStyle::CE_SizeGrip)
        return false;
    // Issue #110: neither WinUI nor Windows 11 paints a resize-grip affordance,
    // so the diagonal dot triangle the status bar corner used to carry is gone.
    // Qt still owns the QSizeGrip child - PM_SizeGripSize keeps its hit area,
    // the widget stays visible and resizes the window - the style simply
    // consumes the element so the base style cannot draw its own dots.
    Q_UNUSED(painter)
    return true;
}

// Item-view row: calendar day circles, popup pills (combo / menu / AutoSuggest),
// the selection check and the accent marker. Split out of drawViewPrimitive so
// the row contract is readable (and testable) on its own.
static bool drawItemViewItemPrimitive(const QStyleOption *option, QPainter *painter,
                                      const QWidget *widget)
{
    const auto *viewOption = qstyleoption_cast<const QStyleOptionViewItem *>(option);
    const QAbstractItemView *view = itemView(widget);
    const bool calendar = calendarPopupView(widget);
    const bool popup =
            widget && widget->window() && widget->window()->windowType() == Qt::Popup && !calendar;
    const auto *popupCombo = popup && widget->window()->parentWidget()
            ? qobject_cast<const QComboBox *>(widget->window()->parentWidget())
            : nullptr;
    const bool comboPopup = popupCombo;
    const bool autoSuggestPopup = popup && completerPopupView(view);
    const Tokens t = tokens(option->palette);
    const bool enabled = option->state & QStyle::State_Enabled;
    const auto *tree = qobject_cast<const QTreeView *>(view);
    const bool table = qobject_cast<const QTableView *>(view);
    const bool selected = option->state & QStyle::State_Selected;
    const bool hovered = option->state & QStyle::State_MouseOver;
    const bool pressedItem = hovered && (option->state & QStyle::State_Sunken);
    // Keyboard current is hover: arrows move view->currentIndex() with no
    // MouseOver, and QCompleter drives selection the same way. The
    // current row must read exactly like the hovered row.
    const bool keyboardCurrent = popup && view && viewOption && viewOption->index.isValid()
            && viewOption->index == view->currentIndex();
    const bool calendarHeader =
            calendar && viewOption && viewOption->index.isValid() && viewOption->index.row() == 0;
    if (calendar) {
        if (calendarHeader)
            return true;
        QColor calendarFill = Qt::transparent;
        if (selected)
            calendarFill = enabled ? t.accentFill : t.accentFillDisabled;
        else if (pressedItem)
            calendarFill = t.subtlePressed;
        else if (hovered)
            calendarFill = t.subtleHover;
        if (calendarFill.alpha() > 0) {
            const int side = qMin(32, qMin(option->rect.width() - 4, option->rect.height() - 4));
            const QRectF circle(option->rect.center().x() - side / 2.0,
                                option->rect.center().y() - side / 2.0, side, side);
            roundedRect(painter, circle, calendarFill, Qt::transparent, side / 2.0);
        }
        return true;
    }
    QColor fill = Qt::transparent;
    if (pressedItem)
        fill = t.subtlePressed;
    else if (selected && hovered)
        fill = t.subtlePressed;
    else if (selected || hovered || keyboardCurrent)
        fill = t.subtleHover;

    // Pointer events and animation invalidation belong to the viewport.
    // Delegates may invoke the style with either the view or its viewport,
    // so resolve the actual event surface explicitly.
    const QWidget *popupInteractionSurface =
            popupCombo && popupCombo->view() && popupCombo->view()->viewport()
            ? popupCombo->view()->viewport()
            : view && view->viewport() ? view->viewport()
                                       : widget;
    const qreal popupPress = comboPopup
            ? progress(popupInteractionSurface, pressProperty, pressedItem ? 1.0 : 0.0)
            : 0.0;
    // ComboBoxItem LayoutRoot carries the official Margin="5,2,5,2",
    // so the PointerOver/Selected SubtleFill sits 5px inside the row
    // on both sides. Plain MenuFlyoutItem uses Margin="4,2,4,2".
    // Shared with the CE_MenuItem path via popupRowPillRect so the two
    // popup renderers cannot drift apart. Non-popup rows keep their own
    // tree/table/plain geometry untouched.
    QRectF itemRect = popup ? popupRowPillRect(option->rect, comboPopup)
            : tree          ? QRectF(option->rect).adjusted(4, 2, -4, -2)
            : table         ? QRectF(option->rect)
                            : QRectF(option->rect).adjusted(2, 1, -2, -1);
    const QHeaderView *header = tree ? tree->header() : nullptr;
    const bool joinTreeCells = !popup && header && viewOption && viewOption->index.isValid()
            && tree->selectionBehavior() == QAbstractItemView::SelectRows
            && header->count() - header->hiddenSectionCount() > 1
            && !tree->isFirstColumnSpanned(viewOption->index.row(), viewOption->index.parent());
    bool atRowStart = false;
    if (joinTreeCells) {
        const int section = viewOption->index.column();
        const int position = header->sectionPosition(section);
        atRowStart = position == 0;
        const bool atRowEnd = position + header->sectionSize(section) == header->length();
        const bool rtl = option->direction == Qt::RightToLeft;
        // Each delegate paints its own cell. Extend the rounded ends past
        // the shared edges, then clip each slice to its cell so interiors
        // meet without gaps or overpainting its neighbour's content.
        itemRect = QRectF(option->rect)
                           .adjusted((rtl ? atRowEnd : atRowStart) ? 4 : -4, 2,
                                     (rtl ? atRowStart : atRowEnd) ? -4 : 4, -2);
    }
    if (fill.alpha() > 0) {
        // AutoSuggest rows must keep the opaque CE frame under the shared
        // hover pill. Other popup types retain their material erase recipe.
        if (autoSuggestPopup) {
            // Base already owns the resolved flyout RGB. Normalize only
            // alpha: resolving popupSurfaceColor again would lift it twice.
            painter->save();
            painter->setCompositionMode(QPainter::CompositionMode_Source);
            painter->fillRect(option->rect, withAlpha(option->palette.color(QPalette::Base), 255));
            painter->restore();
        } else {
            // Erase-then-rebuild in cards (reviewer 2026-10-06
            // tree-selection overlay): the erase above cleared the card
            // fill across the full row rect but the pill below only
            // covers an inset rounded rect — corners and inter-row seams
            // would read alpha 0 as visible edges. Rebuild the veiled
            // card tone first (the view Base role is never
            // transparentized, only Window is, so the tone is intact),
            // then lay the pill over it. Outside cards the bare erase
            // stands (recipe-2 material reveal).
            eraseForBackdropWithCardRefill(painter, widget, option->rect,
                                           veiledCard(t.layer, true));
        }
        if (joinTreeCells) {
            painter->save();
            painter->setClipRect(option->rect, Qt::IntersectClip);
            paintPopupRowPill(painter, itemRect, fill);
            painter->restore();
        } else {
            paintPopupRowPill(painter, itemRect, fill);
        }
    }
    const bool firstColumn =
            !viewOption || !viewOption->index.isValid() || viewOption->index.column() == 0;
    if (selected && comboPopup && firstColumn) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(enabled ? t.selectionAccent : t.accentFillDisabled);
        // WinUI's selected-item pill compresses to 62.5% while the
        // pointer is held. The interaction controller uses the same
        // 167 ms transition as the current DropdownContent template.
        const qreal indicatorWidth = 3.0;
        const qreal indicatorHeight = 16.0 * (1.0 - 0.375 * popupPress);
        const qreal indicatorX = option->direction == Qt::RightToLeft
                ? itemRect.right() - indicatorWidth
                : itemRect.left();
        // The pill is aligned to the content slot created by the
        // ComboBoxItem's 5px/7px vertical padding.  At the normal 16px
        // height this is visually the same center as the row, while the
        // explicit slot keeps the compressed 0.625 state deterministic
        // at fractional device-pixel ratios.
        const QRectF itemContent =
                itemRect.adjusted(comboPopupItemPaddingLeft, comboPopupItemPaddingTop,
                                  -comboPopupItemPaddingRight, -comboPopupItemPaddingBottom);
        painter->drawRoundedRect(QRectF(indicatorX,
                                        itemContent.center().y() - indicatorHeight / 2.0,
                                        indicatorWidth, indicatorHeight),
                                 1.5, 1.5);
        painter->restore();
    } else if (selected && popup && !autoSuggestPopup && firstColumn) {
        const QRect checkRect = QStyle::visualRect(
                option->direction, option->rect,
                QRect(option->rect.left() + 12, option->rect.center().y() - 8, 16, 16));
        icon(Icon::Check, enabled ? t.textPrimary : t.textDisabled)
                .paint(painter, checkRect, Qt::AlignCenter,
                       enabled ? QIcon::Normal : QIcon::Disabled);
    } else if (selected && viewOption && selectionMarkerView(widget)
               && (joinTreeCells ? atRowStart : firstColumn)) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(enabled ? t.selectionAccent : t.accentFillDisabled);
        const QRectF indicator = selectionMarkerRect(*viewOption, view);
        painter->drawRoundedRect(indicator, 1.5, 1.5);
        painter->restore();
    }
    return true;
}

bool drawViewPrimitive(const Style *, QStyle::PrimitiveElement element, const QStyleOption *option,
                       QPainter *painter, const QWidget *widget)
{
    if (element == QStyle::PE_FrameTabBarBase) {
        const Tokens t = tokens(option->palette);
        painter->setPen(t.strokeSecondary);
        const auto *base = qstyleoption_cast<const QStyleOptionTabBarBase *>(option);
        if (base
            && (base->shape == QTabBar::RoundedSouth || base->shape == QTabBar::TriangularSouth))
            painter->drawLine(option->rect.topLeft(), option->rect.topRight());
        else if (base
                 && (base->shape == QTabBar::RoundedWest || base->shape == QTabBar::TriangularWest))
            painter->drawLine(option->rect.topRight(), option->rect.bottomRight());
        else if (base
                 && (base->shape == QTabBar::RoundedEast || base->shape == QTabBar::TriangularEast))
            painter->drawLine(option->rect.topLeft(), option->rect.bottomLeft());
        else
            painter->drawLine(option->rect.bottomLeft(), option->rect.bottomRight());
        return true;
    }

    if (element == QStyle::PE_FrameTabWidget) {
        const Tokens t = tokens(option->palette);
        if (eraseForBackdrop(painter, widget, option->rect)) {
            // Recipe 1 over a live material: the pane is a card surface
            // (QTabWidget + pages are card-gated in the sync), so erase
            // first, then lay the veiled card tone — the same
            // veiledCard(t.layer) recipe as CC_GroupBox — instead of the
            // recipe-2 Source-clear that left the Collections pane at
            // alpha 0. Keep the hairline stroke so the pane edge still
            // reads.
            roundedRect(painter, QRectF(option->rect).adjusted(0, 0, -1, -1),
                        veiledCard(t.layer, true), t.stroke, ControlRadius);
            return true;
        }
        // Off-material (None/refused/backdrop-never-granted): unchanged
        // opaque t.control pane card, byte-identical for the snapshot
        // matrix baselines.
        roundedRect(painter, QRectF(option->rect).adjusted(0, 0, -1, -1), t.control, t.stroke,
                    ControlRadius);
        return true;
    }

    if (element == QStyle::PE_PanelItemViewItem)
        return drawItemViewItemPrimitive(option, painter, widget);

    if (element == QStyle::PE_IndicatorBranch) {
        const Tokens t = tokens(option->palette);
        const bool enabled = option->state & QStyle::State_Enabled;
        if (!(option->state & QStyle::State_Children))
            return true;
        const bool open = option->state & QStyle::State_Open;
        const Icon glyph = open                        ? Icon::ChevronDown
                : option->direction == Qt::RightToLeft ? Icon::ChevronLeft
                                                       : Icon::ChevronRight;
        // TreeViewItem.xaml renders the disclosure glyph at GlyphSize=8 inside a
        // 12x12 box with Padding=2; a full 12 px glyph reads too large and dark
        // next to the WinUI reference (issue #55).
        const int extent = 8;
        // Keep the disclosure glyph in the branch slot, but leave a small
        // clear separation from the selection pill painted at the viewport's
        // leading edge.  The shift mirrors for RTL and does not alter the
        // tree's hierarchy indentation.
        const int branchCenter = option->rect.center().x()
                + (option->direction == Qt::RightToLeft ? -treeBranchMarkerClearance
                                                        : treeBranchMarkerClearance);
        icon(glyph, enabled ? t.textPrimary : t.textDisabled)
                .paint(painter,
                       QRect(branchCenter - extent / 2, option->rect.center().y() - extent / 2,
                             extent, extent),
                       Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
        return true;
    }

    if (element == QStyle::PE_IndicatorHeaderArrow) {
        const Tokens t = tokens(option->palette);
        const bool enabled = option->state & QStyle::State_Enabled;
        // Pinned DataGrid template: SortIconAscending U+E74A / Descending
        // U+E74B, a 12 px FontIcon in the trailing 32 px sort column.
        const Icon glyph =
                option->state & QStyle::State_UpArrow ? Icon::SortAscending : Icon::SortDescending;
        icon(glyph, enabled ? t.textSecondary : t.textDisabled)
                .paint(painter,
                       QRect(option->rect.center().x() - 6, option->rect.center().y() - 6, 12, 12),
                       Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
        return true;
    }

    if (element == QStyle::PE_IndicatorTabClose) {
        // Qt 5 paints the closable-tab button through this primitive (Qt 6
        // maps the equivalent standard icon instead).  WinUI renders the
        // close button as a square, gently rounded surface (ControlRadius)
        // with a 12px X: subtle fill on hover, pressed lift.
        const Tokens t = tokens(option->palette);
        const bool enabled = option->state & QStyle::State_Enabled;
        const bool hovered = option->state & QStyle::State_MouseOver;
        const bool pressed = option->state & QStyle::State_Sunken;
        // The hit area is the full 22x22 indicator slot; fill it entirely,
        // like WinUI's TabViewItemCloseButton.
        const QRect button = QStyle::visualRect(option->direction, option->rect, option->rect);
        if (pressed && enabled) {
            roundedRect(painter, button, t.subtlePressed, Qt::transparent, ControlRadius);
        } else if (hovered && enabled) {
            roundedRect(painter, button, t.subtleHover, Qt::transparent, ControlRadius);
        }
        icon(Icon::Close,
             enabled ? (hovered || pressed ? t.textPrimary : t.textSecondary) : t.textDisabled)
                .paint(painter, button.adjusted(5, 5, -5, -5), Qt::AlignCenter,
                       enabled ? QIcon::Normal : QIcon::Disabled);
        return true;
    }

    if (element == QStyle::PE_FrameWindow) {
        // Owned only for QMdiSubWindow (partial element, see coveredPrimitive
        // notes): card surface + outline around the whole subwindow. Qt clips
        // the header band out of this call in the normal path (the header
        // paints its top outline itself); the fill only reaches the frame
        // margins and the maximized-without-title-bar case.
        if (!qobject_cast<const QMdiSubWindow *>(widget))
            return false;
        const Tokens t = tokens(option->palette);
        const bool onBackdrop = paintsDirectlyOnBackdrop(widget);
        eraseForBackdrop(painter, widget, option->rect, MdiFrameRadius);
        roundedRect(painter, QRectF(option->rect), veiledCard(t.surface, onBackdrop), t.cardStroke,
                    MdiFrameRadius);
        return true;
    }

    if (element == QStyle::PE_FrameDockWidget) {
        const Tokens t = tokens(option->palette);
        painter->save();
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(t.stroke, 1));
        painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
        painter->restore();
        return true;
    }

    if (element == QStyle::PE_IndicatorDockWidgetResizeHandle) {
        QStyleOption splitter = *option;
        // Qt describes dock separators in the opposite axis to CE_Splitter.
        splitter.state.setFlag(QStyle::State_Horizontal,
                               !(option->state & QStyle::State_Horizontal));
        // Qt passes the dock widget or its main window here, not a splitter
        // handle. Do not let their hover animation drive the grip: a pointer
        // anywhere in the application would light it up. The splitter option
        // carries the real handle state, so resolve hover/press from that.
        drawSplitterGrip(&splitter, painter, nullptr);
        return true;
    }

    return false;
}

// Item-view delegate row (CE_ItemViewItem): background, check/roles, text and
// decoration for list/tree/table rows. Split out of drawViewControl.
static bool drawItemViewItemControl(const Style *style, const QStyleOption *option,
                                    QPainter *painter, const QWidget *widget,
                                    const ItemViewEditorOverlap &itemViewEditorOverlap)
{
    if (const auto *source = qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
        const bool calendar = calendarPopupView(widget);
        const QAbstractItemView *view = itemView(widget);
        const bool popup = widget && widget->window() && widget->window()->windowType() == Qt::Popup
                && !calendar;
        const bool comboPopup = popup && widget->window()->parentWidget()
                && qobject_cast<const QComboBox *>(widget->window()->parentWidget());
        const bool autoSuggestPopup = popup && completerPopupView(view);
        if (calendar || autoSuggestPopup) {
            // Source replaces retained row pixels; SourceOver would blend
            // with the previous frame. AutoSuggest Base already contains
            // the resolved flyout RGB, even when its material tint has
            // alpha. Match PE's opaque frame without a second color lift.
            // Calendar keeps its own Base and material policy unchanged.
            QColor rowBase = source->palette.color(QPalette::Base);
            if (autoSuggestPopup)
                rowBase = withAlpha(rowBase, 255);
            painter->save();
            painter->setCompositionMode(QPainter::CompositionMode_Source);
            painter->fillRect(source->rect, rowBase);
            painter->restore();
        } else if (source->backgroundBrush.style() != Qt::NoBrush) {
            painter->fillRect(source->rect, source->backgroundBrush);
        } else if (!calendar && source->features & QStyleOptionViewItem::Alternate) {
            eraseForBackdrop(painter, widget, source->rect);
            painter->fillRect(source->rect,
                              veiledCard(source->palette.color(QPalette::AlternateBase),
                                         paintsDirectlyOnBackdrop(widget)));
        }
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, source, painter, widget);
        const auto *tableView = qobject_cast<const QTableView *>(view);
        const Tokens t = tokens(option->palette);
        const bool enabled = source->state & QStyle::State_Enabled;
        const bool calendarHeader = calendar && source->index.isValid() && source->index.row() == 0;
        const bool checkedPopupSelection = popup && !comboPopup && !autoSuggestPopup
                && (source->state & QStyle::State_Selected);

        if (source->features & QStyleOptionViewItem::HasCheckIndicator) {
            QStyleOptionButton check;
            check.rect =
                    style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, source, widget);
            check.palette = source->palette;
            check.state = source->state;
            check.state.setFlag(QStyle::State_Selected, false);
            check.state.setFlag(QStyle::State_On, source->checkState == Qt::Checked);
            check.state.setFlag(QStyle::State_NoChange, source->checkState == Qt::PartiallyChecked);
            check.state.setFlag(QStyle::State_Off, source->checkState == Qt::Unchecked);
            style->drawPrimitive(QStyle::PE_IndicatorCheckBox, &check, painter, widget);
        }

        if ((source->features & QStyleOptionViewItem::HasDecoration) && !source->icon.isNull()
            && !checkedPopupSelection) {
            const QRect decoration =
                    style->subElementRect(QStyle::SE_ItemViewItemDecoration, source, widget);
            paintThemedIcon(painter, source->icon, decoration, source->decorationAlignment,
                            enabled ? t.textPrimary : t.textDisabled,
                            enabled ? QIcon::Normal : QIcon::Disabled,
                            source->state & QStyle::State_Selected ? QIcon::On : QIcon::Off);
        }

        // An editor over this cell paints the text itself (inset from the
        // item text rect), so the delegate text must not show through it.
        // Qt omits any editing state for persistent editors on non-editable
        // cells (Qt Designer property editor), hence the tracked overlap.
        const bool editing = view && itemViewEditorOverlap
                && itemViewEditorOverlap(view, source->index, source->rect);
        if ((source->features & QStyleOptionViewItem::HasDisplay) && !editing) {
            const bool hasLeadingContent = (source->features & QStyleOptionViewItem::HasDecoration)
                    || (source->features & QStyleOptionViewItem::HasCheckIndicator);
            // The leading 42px reservation must follow the reading
            // direction, otherwise RTL popup text overlaps the icon and
            // marker zone painted on the right edge.
            const int leading = (comboPopup || autoSuggestPopup) && !hasLeadingContent
                    ? comboPopupItemPaddingLeft + 5
                    : 42;
            const int trailing = (comboPopup || autoSuggestPopup) && !hasLeadingContent
                    ? comboPopupItemPaddingRight + 5
                    : 12;
            QRect textRect = popup
                    ? QStyle::visualRect(source->direction, source->rect,
                                         source->rect.adjusted(leading, 0, -trailing, 0))
                    : style->subElementRect(QStyle::SE_ItemViewItemText, source, widget);
            painter->save();
            painter->setFont(source->font);
            QColor textColor = enabled ? t.textPrimary : t.textDisabled;
            if (calendarHeader) {
                textColor = enabled ? t.textSecondary : t.textDisabled;
            } else if (calendar && (source->state & QStyle::State_Selected)) {
                textColor = enabled ? t.textOnAccentPrimary : t.controlOnAccentDisabled;
            } else if (calendar && source->index.isValid()) {
                // QCalendarWidget injects platform-specific weekday
                // colors (notably red weekends). WinUI uses the normal
                // foreground and only dims days outside the shown month.
                bool numberOk = false;
                const int day = source->text.toInt(&numberOk);
                const int row = source->index.row();
                const bool outsideMonth =
                        numberOk && ((row == 1 && day > 7) || (row >= 5 && day < 15));
                if (outsideMonth)
                    textColor = t.textDisabled;
            }
            painter->setPen(textColor);
            // A delegate's TextAlignmentRole may supply an explicit vertical
            // alignment; centring must only be the default (issue #159).
            Qt::Alignment alignment = Qt::Alignment(source->displayAlignment);
            if (!(alignment & Qt::AlignVertical_Mask))
                alignment |= Qt::AlignVCenter;
            alignment = QStyle::visualAlignment(source->direction, alignment);
            const bool wraps = source->features & QStyleOptionViewItem::WrapText;
            const int textFlags =
                    int(alignment) | (wraps ? int(Qt::TextWordWrap) : int(Qt::TextSingleLine));
            const bool wrappedTableCell = wraps && tableView && !calendar;
            if (wrappedTableCell) {
                painter->setClipRect(textRect, Qt::IntersectClip);
                drawWrappedTableCellText(painter, *source, textRect, textFlags);
            } else {
                const QString text = wraps
                        ? source->text
                        : source->fontMetrics.elidedText(source->text, source->textElideMode,
                                                         textRect.width());
                painter->drawText(textRect, textFlags, text);
            }
            painter->restore();
        }

        if ((source->state & QStyle::State_HasFocus) && keyboardFocusVisible(view)) {
            const bool tree = qobject_cast<const QTreeView *>(view);
            const bool table = qobject_cast<const QTableView *>(view);
            const QRectF focusRect = tree ? QRectF(source->rect).adjusted(4, 2, -4, -2)
                    : table               ? QRectF(source->rect).adjusted(1, 1, -1, -1)
                                          : QRectF(source->rect).adjusted(2, 1, -2, -1);
            paintFocusRing(painter, focusRect, t.focusOuter, t.focusInner, 1, 3, table ? 0.0 : 5.0,
                           table ? 0.0 : 3.0);
        }
        return true;
    }
    return false;
}

bool drawViewControl(const Style *style, QStyle::ControlElement element, const QStyleOption *option,
                     QPainter *painter, const QWidget *widget,
                     const ItemViewEditorOverlap &itemViewEditorOverlap)
{
    if (element == QStyle::CE_RubberBand) {
        if (const auto *band = qstyleoption_cast<const QStyleOptionRubberBand *>(option)) {
            const Tokens t = tokens(option->palette);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, false);
            // No WinUI XAML element covers a marquee: WinUI has no rubber
            // band, and the style's own selection language is the neutral
            // item layer plus the accent marker (QPalette::Highlight). Reuse
            // that accent so the marquee belongs to the same family, at 20%
            // so the rows it sweeps stay readable.
            QColor fill = t.selectionAccent;
            fill.setAlpha(band->opaque ? 255 : 51);
            if (band->shape == QRubberBand::Rectangle) {
                const QRect body = option->rect.adjusted(1, 1, -1, -1);
                if (body.isValid()) {
                    painter->fillRect(body, fill);
                    painter->setPen(QPen(t.selectionAccent, 1));
                    painter->setBrush(Qt::NoBrush);
                    painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
                }
            } else {
                painter->setPen(QPen(t.selectionAccent, 1));
                painter->drawLine(option->rect.topLeft(), option->rect.bottomRight());
            }
            painter->restore();
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_TabBarTab) {
        if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
            style->drawControl(QStyle::CE_TabBarTabShape, tab, painter, widget);
            style->drawControl(QStyle::CE_TabBarTabLabel, tab, painter, widget);
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_ItemViewItem)
        return drawItemViewItemControl(style, option, painter, widget, itemViewEditorOverlap);

    if (element == QStyle::CE_Splitter) {
        // Issue #272: there is no WinUI Splitter template (microsoft-ui-xaml
        // #5346 is still open), so this consistency extension rests on the
        // pinned secondary stroke. The ScrollBar thumb owns
        // ControlStrongFillColorDefaultBrush; reusing it here made a splitter
        // beside a scrolled text view render as an identical second hairline.
        drawSplitterGrip(option, painter, widget);
        return true;
    }

    if (element == QStyle::CE_DockWidgetTitle) {
        if (const auto *dock = qstyleoption_cast<const QStyleOptionDockWidget *>(option)) {
            const Tokens t = tokens(option->palette);
            eraseForBackdrop(painter, widget, dock->rect);
            painter->save();
            // Veil over a live material (VeiledCardAlpha, same recipe as
            // CC_GroupBox): erase-then-opaque still bands over Mica.
            painter->fillRect(dock->rect,
                              cardRefillTone(option->palette, paintsDirectlyOnBackdrop(widget)));
            painter->setPen(t.stroke);
            if (dock->verticalTitleBar)
                painter->drawLine(dock->rect.topRight(), dock->rect.bottomRight());
            else
                painter->drawLine(dock->rect.bottomLeft(), dock->rect.bottomRight());

            QRect titleRect =
                    style->subElementRect(QStyle::SE_DockWidgetTitleBarText, dock, widget);
            if (dock->verticalTitleBar) {
                const QRect transposed = dock->rect.transposed();
                titleRect = QRect(transposed.left() + dock->rect.bottom() - titleRect.bottom(),
                                  transposed.top() + titleRect.left() - dock->rect.left(),
                                  titleRect.height(), titleRect.width());
                painter->translate(transposed.left(), transposed.top() + transposed.width());
                painter->rotate(-90);
                painter->translate(-transposed.left(), -transposed.top());
            }
            QFont font = widget ? widget->font() : QApplication::font();
            painter->setFont(winuiStrongFont(font));
            painter->setPen(dock->state & QStyle::State_Enabled ? t.textPrimary : t.textDisabled);
            // 1 px up: font-line centering reads low in the title bar.
            titleRect.translate(0, -1);
            painter->drawText(
                    titleRect,
                    QStyle::visualAlignment(dock->direction, Qt::AlignLeft | Qt::AlignVCenter),
                    painter->fontMetrics().elidedText(dock->title, Qt::ElideRight,
                                                      titleRect.width()));
            painter->restore();
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_TabBarTabShape) {
        const Tokens t = tokens(option->palette);
        const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option);
        const bool selected = option->state & QStyle::State_Selected;
        const bool south = tab
                && (tab->shape == QTabBar::RoundedSouth || tab->shape == QTabBar::TriangularSouth);
        const bool west = tab
                && (tab->shape == QTabBar::RoundedWest || tab->shape == QTabBar::TriangularWest);
        const bool east = tab
                && (tab->shape == QTabBar::RoundedEast || tab->shape == QTabBar::TriangularEast);
        if (selected) {
            // Selected tab veils over a live material (same card recipe as
            // CC_GroupBox): an opaque selectedTabFill bands against the
            // transparentized pane under Mica. Off-material it stays opaque.
            const QColor selectedFill =
                    veiledCard(t.selectedTabFill, paintsDirectlyOnBackdrop(widget));
            const qreal radius = 8.0;
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            eraseForBackdrop(painter, widget, option->rect, south || west || east ? 0 : radius);
            QRect canonicalRect = option->rect;
            if (south || west || east) {
                const QSize size = west || east ? QSize(option->rect.height(), option->rect.width())
                                                : option->rect.size();
                canonicalRect = QRect(QPoint(0, 0), size);
                if (south) {
                    painter->translate(option->rect.left(),
                                       option->rect.top() + option->rect.height());
                    painter->scale(1, -1);
                } else if (west) {
                    painter->translate(option->rect.left(),
                                       option->rect.top() + option->rect.height());
                    painter->rotate(-90);
                } else {
                    painter->translate(option->rect.left() + option->rect.width(),
                                       option->rect.top());
                    painter->rotate(90);
                }
            }
            const QRectF rect = QRectF(canonicalRect).adjusted(1, 1, -1, 0);
            QPainterPath surface;
            surface.moveTo(rect.left(), rect.bottom());
            surface.lineTo(rect.left(), rect.top() + radius);
            surface.quadTo(rect.left(), rect.top(), rect.left() + radius, rect.top());
            surface.lineTo(rect.right() - radius, rect.top());
            surface.quadTo(rect.right(), rect.top(), rect.right(), rect.top() + radius);
            surface.lineTo(rect.right(), rect.bottom());
            surface.lineTo(rect.left(), rect.bottom());
            painter->fillPath(surface, selectedFill);
            QPainterPath border;
            border.moveTo(rect.left(), rect.bottom());
            border.lineTo(rect.left(), rect.top() + radius);
            border.quadTo(rect.left(), rect.top(), rect.left() + radius, rect.top());
            border.lineTo(rect.right() - radius, rect.top());
            border.quadTo(rect.right(), rect.top(), rect.right(), rect.top() + radius);
            border.lineTo(rect.right(), rect.bottom());
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(t.stroke, 1));
            painter->drawPath(border);
            painter->restore();
        } else {
            // Unselected pill veils its hover fill over a live material so
            // it cannot band or ghost; rest stays transparent. QTabWidget
            // paints its pane stroke under the tab edge (the one-pixel base
            // overlap). Dock tab bars draw their own stroke there before
            // painting the tabs. In either case, keep the pane-facing pixel
            // intact when clearing an unselected tab over material.
            QRect clearRect = option->rect;
            const auto *bar = qobject_cast<const QTabBar *>(widget);
            if (bar && (bar->drawBase() || qobject_cast<const QTabWidget *>(bar->parentWidget()))) {
                if (south && clearRect.height() > 1)
                    clearRect.adjust(0, 1, 0, 0);
                else if (west && clearRect.width() > 1)
                    clearRect.adjust(0, 0, -1, 0);
                else if (east && clearRect.width() > 1)
                    clearRect.adjust(1, 0, 0, 0);
                else if (!south && !west && !east && clearRect.height() > 1)
                    clearRect.adjust(0, 0, 0, -1);
            }
            eraseForBackdrop(painter, widget, clearRect, south || west || east ? 0 : ControlRadius);
            QColor fill = Qt::transparent;
            if (option->state & QStyle::State_Sunken)
                fill = veiledCard(t.controlPressed, paintsDirectlyOnBackdrop(widget));
            else if (option->state & QStyle::State_MouseOver)
                fill = veiledCard(t.layer, paintsDirectlyOnBackdrop(widget));
            roundedRect(painter, QRectF(option->rect).adjusted(2, 2, -2, -2), fill, Qt::transparent,
                        ControlRadius);
            const bool nextTabSelected =
                    tab && tab->selectedPosition == QStyleOptionTab::NextIsSelected;
            if (!selected && !nextTabSelected && !(option->state & QStyle::State_MouseOver)) {
                painter->setPen(t.stroke);
                if (west || east) {
                    painter->drawLine(option->rect.left() + 8, option->rect.bottom(),
                                      option->rect.right() - 8, option->rect.bottom());
                } else {
                    const int separatorX = option->direction == Qt::RightToLeft
                            ? option->rect.left()
                            : option->rect.right();
                    painter->drawLine(separatorX, option->rect.top() + 8, separatorX,
                                      option->rect.bottom() - 8);
                }
            }
        }
        if ((option->state & QStyle::State_HasFocus) && keyboardFocusVisible(widget)) {
            paintFocusRing(painter, QRectF(option->rect), t.focusOuter, t.focusInner, 3, 5,
                           ControlRadius, ControlRadius - 1);
        }
        return true;
    }

    if (element == QStyle::CE_TabBarTabLabel) {
        if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
            const Tokens t = tokens(option->palette);
            const bool enabled = tab->state & QStyle::State_Enabled;
            const bool selected = tab->state & QStyle::State_Selected;
            const bool vertical = tab->shape == QTabBar::RoundedEast
                    || tab->shape == QTabBar::RoundedWest || tab->shape == QTabBar::TriangularEast
                    || tab->shape == QTabBar::TriangularWest;
            painter->save();
            QRect textRect;
            if (vertical) {
                painter->translate(tab->rect.center());
                painter->rotate(tab->shape == QTabBar::RoundedWest
                                                || tab->shape == QTabBar::TriangularWest
                                        ? -90
                                        : 90);
                textRect = QRect(-tab->rect.height() / 2 + 8, -tab->rect.width() / 2,
                                 tab->rect.height() - 16, tab->rect.width());
            } else {
                textRect = tab->rect.adjusted(8, 0, -8, 0);
            }
            if (tab->leftButtonSize.isValid())
                textRect.adjust(tab->leftButtonSize.width() + 4, 0, 0, 0);
            if (tab->rightButtonSize.isValid())
                textRect.adjust(0, 0, -tab->rightButtonSize.width() - 4, 0);
            QFont font = controlLabelFont(widget);
            font.setWeight(selected ? QFont::DemiBold : QFont::Normal);
            painter->setFont(font);
            painter->setPen(enabled ? (selected ? t.textPrimary : t.textSecondary)
                                    : t.textDisabled);
            if (!tab->icon.isNull()) {
                const QSize size = tab->iconSize.isValid() ? tab->iconSize : QSize(16, 16);
                const QRect logicalIcon(
                        QPoint(textRect.left(), textRect.center().y() - size.height() / 2), size);
                const QRect iconRect = vertical
                        ? QStyle::visualRect(tab->direction, textRect, logicalIcon)
                        : QStyle::visualRect(tab->direction, tab->rect, logicalIcon);
                paintThemedIcon(painter, tab->icon, iconRect, Qt::AlignCenter,
                                enabled ? t.textPrimary : t.textDisabled,
                                enabled ? QIcon::Normal : QIcon::Disabled,
                                selected ? QIcon::On : QIcon::Off);
                if (tab->direction == Qt::RightToLeft)
                    textRect.setRight(iconRect.left() - 10);
                else
                    textRect.setLeft(iconRect.right() + 10);
            }
            int flags = Qt::AlignCenter | Qt::TextShowMnemonic;
            if (!style->styleHint(QStyle::SH_UnderlineShortcut, tab, widget))
                flags |= Qt::TextHideMnemonic;
            painter->drawText(textRect, flags,
                              painter->fontMetrics().elidedText(tab->text, Qt::ElideRight,
                                                                textRect.width(),
                                                                Qt::TextShowMnemonic));
            painter->restore();
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_HeaderSection) {
        const Tokens t = tokens(option->palette);
        eraseForBackdrop(painter, widget, option->rect);
        // Rest veils over a live material; hover/pressed are already
        // translucent subtle fills and stay as-is.
        QColor fill = veiledCard(t.tableHeaderFill, paintsDirectlyOnBackdrop(widget));
        if (option->state & QStyle::State_Sunken)
            fill = t.subtlePressed;
        else if (option->state & QStyle::State_MouseOver)
            fill = t.subtleHover;
        painter->fillRect(option->rect, fill);
        painter->save();
        painter->setPen(QPen(t.stroke, 1));
        painter->drawLine(option->rect.bottomLeft(), option->rect.bottomRight());
        const int separatorX =
                option->direction == Qt::RightToLeft ? option->rect.left() : option->rect.right();
        painter->drawLine(separatorX, option->rect.top(), separatorX, option->rect.bottom());
        painter->restore();
        return true;
    }

    if (element == QStyle::CE_Header) {
        if (const auto *header = qstyleoption_cast<const QStyleOptionHeader *>(option)) {
            style->drawControl(QStyle::CE_HeaderSection, header, painter, widget);
            QStyleOptionHeader label = *header;
            label.sortIndicator = QStyleOptionHeader::None;
            // The pinned DataGrid template always lays out a 32 px sort column
            // (the glyph is just Opacity 0 while unsorted), so a sortable
            // header keeps that space reserved for every column. Reserving it
            // only once the glyph appears would shift a centred label by half
            // the claimed width.
            const auto *headerView = qobject_cast<const QHeaderView *>(widget);
            const bool sortable = header->sortIndicator != QStyleOptionHeader::None
                    || (headerView && headerView->isSortIndicatorShown());
            if (sortable) {
                const QRect arrowRect = headerSortIndicatorRect(*header);
                // The template's content column ends where the 32 px sort
                // column starts; the label keeps its own 10 px right inset.
                if (header->direction == Qt::RightToLeft)
                    label.rect.setLeft(qMin(label.rect.right(), arrowRect.right()));
                else
                    label.rect.setRight(qMax(label.rect.left(), arrowRect.left()));
            }
            style->drawControl(QStyle::CE_HeaderLabel, &label, painter, widget);
            if (header->sortIndicator != QStyleOptionHeader::None) {
                QStyleOption arrow;
                arrow.rect = headerSortIndicatorRect(*header);
                arrow.palette = header->palette;
                arrow.state = header->state;
                arrow.state.setFlag(QStyle::State_UpArrow,
                                    header->sortIndicator == QStyleOptionHeader::SortUp);
                style->drawPrimitive(QStyle::PE_IndicatorHeaderArrow, &arrow, painter, widget);
            }
            return true;
        }
        return false;
    }

    if (element == QStyle::CE_HeaderLabel) {
        if (const auto *header = qstyleoption_cast<const QStyleOptionHeader *>(option)) {
            const Tokens t = tokens(option->palette);
            // The template pads the header content only on the leading edge
            // (Padding="12,0,0,0"); the trailing space comes from the reserved
            // sort column, not from an extra header inset.
            QRect content = header->rect;
            if (header->direction == Qt::RightToLeft)
                content.adjust(0, 0, -12, 0);
            else
                content.adjust(12, 0, 0, 0);
            painter->save();
            QFont font = controlLabelFont(widget);
            font.setWeight(QFont::DemiBold);
            painter->setFont(font);
            painter->setPen(header->state & QStyle::State_Enabled ? t.textSecondary
                                                                  : t.textDisabled);
            if (!header->icon.isNull()) {
                const QRect logicalIcon(content.left(), content.center().y() - 8, 16, 16);
                const QRect iconRect =
                        QStyle::visualRect(header->direction, header->rect, logicalIcon);
                paintThemedIcon(
                        painter, header->icon, iconRect, Qt::AlignCenter,
                        header->state & QStyle::State_Enabled ? t.textSecondary : t.textDisabled,
                        header->state & QStyle::State_Enabled ? QIcon::Normal : QIcon::Disabled);
                if (header->direction == Qt::RightToLeft)
                    content.setRight(iconRect.left() - 8);
                else
                    content.setLeft(iconRect.right() + 8);
            }
            const Qt::Alignment horizontal = headerContentAlignment(*header, widget);
            painter->drawText(
                    content,
                    QStyle::visualAlignment(header->direction, horizontal | Qt::AlignVCenter)
                            | Qt::TextSingleLine,
                    painter->fontMetrics().elidedText(header->text, Qt::ElideRight,
                                                      content.width()));
            painter->restore();
            return true;
        }
        return false;
    }

    return false;
}

} // namespace WinUI3::Private
