// SPDX-License-Identifier: LGPL-2.1-or-later
// QMdiSubWindow header contracts (issue #275): the floating title bar is a
// consistency extension from the pinned WinUI TitleBar metrics (32 px
// header, 16 px glyphs, subtle button states, caption-red close). Qt retains
// subwindow management, hit testing and activation; these tests cover only
// the style-owned header paint, metrics and subcontrol geometry.
#include <winui3style/winui3style.h>

#include "../src/lib/winui3helpers_p.h"
#include "../src/lib/winui3tokens_p.h"

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QImage>
#include <QLabel>
#include <memory>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QPainter>
#include <QPointer>
#include <QStyle>
#include <QStyleOptionComplex>
#include <QStyleOptionTitleBar>
#include <QTest>

#include "winui3testhelpers.h"

class WinUI3MdiTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void mdiTitleBarGeometry_data();
    void mdiTitleBarGeometry();
    void mdiTitleBarPainted();
    void mdiTitleBarButtonStates();
    void mdiTitleBarFeatureFlags();
    void mdiFrameWindowPainted();
    void mdiBackdropVeilAndClear();
    void mdiMaximizedControlsInMenuBar();
    void mdiTitleBarInteraction();
    void mdiLargeFontTitleBar();
};

void WinUI3MdiTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3MdiTest::init()
{
    resetStandardWinUI3TestStyle();
    if (auto *style = qobject_cast<WinUI3::Style *>(qApp->style()))
        style->setDensityMode(WinUI3::DensityMode::Standard);
}

void WinUI3MdiTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

namespace {

constexpr Qt::WindowFlags mdiFlags = Qt::WindowSystemMenuHint | Qt::WindowMinimizeButtonHint
        | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint;

struct MdiFixture
{
    std::unique_ptr<QMainWindow> host;
    QMdiArea *area = nullptr;
    QMdiSubWindow *sub = nullptr;
};

std::unique_ptr<MdiFixture> makeMdiFixture(Qt::WindowFlags flags = mdiFlags)
{
    auto result = std::make_unique<MdiFixture>();
    result->host = std::make_unique<QMainWindow>();
    result->area = new QMdiArea(result->host.get());
    result->host->setCentralWidget(result->area);
    result->sub = new QMdiSubWindow;
    result->sub->setWidget(new QLabel(QStringLiteral("Dock content")));
    result->sub->setWindowTitle(QStringLiteral("Inspector"));
    result->sub->setWindowFlags(flags);
    result->area->addSubWindow(result->sub);
    result->sub->resize(400, 300);
    result->host->resize(640, 420);
    return result;
}

QStyleOptionTitleBar titleBarOption(const QMdiSubWindow *sub, const QRect &rect)
{
    QStyleOptionTitleBar option;
    option.initFrom(sub);
    option.rect = rect;
    option.text = sub->windowTitle();
    option.icon = sub->windowIcon();
    option.titleBarFlags = sub->windowFlags();
    option.titleBarState = sub->windowState();
    option.subControls = QStyle::SC_All;
    return option;
}

QColor compositeOver(const QColor &bottom, const QColor &top)
{
    QImage image(1, 1, QImage::Format_ARGB32_Premultiplied);
    image.fill(bottom);
    QPainter painter(&image);
    painter.fillRect(image.rect(), top);
    painter.end();
    return image.pixelColor(0, 0);
}

} // namespace

void WinUI3MdiTest::mdiTitleBarGeometry_data()
{
    QTest::addColumn<bool>("compact");
    QTest::addColumn<bool>("rtl");
    QTest::newRow("standard-ltr") << false << false;
    QTest::newRow("standard-rtl") << false << true;
    QTest::newRow("compact-ltr") << true << false;
    QTest::newRow("compact-rtl") << true << true;
}

void WinUI3MdiTest::mdiTitleBarGeometry()
{
    QFETCH(bool, compact);
    QFETCH(bool, rtl);
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    style->setDensityMode(compact ? WinUI3::DensityMode::Compact : WinUI3::DensityMode::Standard);
    auto fixture = makeMdiFixture();
    fixture->host->setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    fixture->sub->setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    fixture->host->show();
    QVERIFY(QTest::qWaitForWindowExposed(fixture->host.get()));

    // No-border model like the default Windows style (SH_TitleBar_NoBorder = 1):
    // PM is the full header height (32 Standard / 24 Compact, matching dock
    // titles); trailing buttons are caption-width slots, glyphs stay 16 px.
    const int expectedHeight =
            compact ? WinUI3::Private::MdiCompactTitleHeight : WinUI3::Private::MdiTitleHeight;
    const int captionWidth = compact ? WinUI3::Private::MdiCompactCaptionButtonWidth
                                     : WinUI3::Private::MdiCaptionButtonWidth;
    const int closeWidth = compact ? WinUI3::Private::MdiCompactCloseButtonWidth
                                   : WinUI3::Private::MdiCloseButtonWidth;
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, fixture->sub), expectedHeight);
    QCOMPARE(WinUI3::Private::MdiTitleHeight, 32);
    QCOMPARE(WinUI3::Private::MdiCompactTitleHeight, 24);
    QCOMPARE(WinUI3::Private::MdiCaptionButtonWidth, 46);
    QCOMPARE(WinUI3::Private::MdiCompactCaptionButtonWidth, 34);
    QCOMPARE(WinUI3::Private::MdiCloseButtonWidth, 42);
    QCOMPARE(WinUI3::Private::MdiCompactCloseButtonWidth, 32);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarButtonSize, nullptr, fixture->sub), 32);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarButtonIconSize, nullptr, fixture->sub), 16);
    QCOMPARE(style->pixelMetric(QStyle::PM_MdiSubWindowFrameWidth, nullptr, fixture->sub), 4);
    QCOMPARE(style->styleHint(QStyle::SH_TitleBar_NoBorder, nullptr, fixture->sub), 1);
    QCOMPARE(style->styleHint(QStyle::SH_TitleBar_AutoRaise, nullptr, fixture->sub), 1);
    QVERIFY(!fixture->sub->autoFillBackground());

    const QRect rect(0, 0, 400, expectedHeight);
    const QStyleOptionTitleBar option = titleBarOption(fixture->sub, rect);
    const auto rectOf = [&](QStyle::SubControl subControl) {
        return style->subControlRect(QStyle::CC_TitleBar, &option, subControl, fixture->sub);
    };
    const QRect sysMenu = rectOf(QStyle::SC_TitleBarSysMenu);
    const QRect minButton = rectOf(QStyle::SC_TitleBarMinButton);
    const QRect maxButton = rectOf(QStyle::SC_TitleBarMaxButton);
    const QRect closeButton = rectOf(QStyle::SC_TitleBarCloseButton);
    const QRect label = rectOf(QStyle::SC_TitleBarLabel);
    QCOMPARE(sysMenu.size(), QSize(24, expectedHeight));
    QCOMPARE(minButton.size(), QSize(captionWidth, expectedHeight));
    QCOMPARE(maxButton.size(), QSize(captionWidth, expectedHeight));
    QCOMPARE(closeButton.size(), QSize(closeWidth, expectedHeight));
    QVERIFY(!rectOf(QStyle::SC_TitleBarNormalButton).isValid()
            || rectOf(QStyle::SC_TitleBarNormalButton).isEmpty());
    QVERIFY(!rectOf(QStyle::SC_TitleBarShadeButton).isValid()
            || rectOf(QStyle::SC_TitleBarShadeButton).isEmpty());
    QVERIFY(!rectOf(QStyle::SC_TitleBarUnshadeButton).isValid()
            || rectOf(QStyle::SC_TitleBarUnshadeButton).isEmpty());
    QVERIFY(!rectOf(QStyle::SC_TitleBarContextHelpButton).isValid()
            || rectOf(QStyle::SC_TitleBarContextHelpButton).isEmpty());

    // Trailing stack is flush to the trailing edge, contiguous caption-width
    // slots in Min/Max/Close order; the sysmenu slot leads. RTL mirrors.
    if (!rtl) {
        QCOMPARE(sysMenu.left(), rect.left() + 2);
        QCOMPARE(sysMenu.top(), rect.top());
        QCOMPARE(closeButton.right(), rect.right());
        QCOMPARE(maxButton.right(), closeButton.left() - 1);
        QCOMPARE(minButton.right(), maxButton.left() - 1);
        QCOMPARE(label.left(), rect.left() + 37);
        QCOMPARE(label.right(), minButton.left() - 1);
    } else {
        QCOMPARE(sysMenu.right(), rect.right() - 2);
        QCOMPARE(closeButton.left(), rect.left());
        QCOMPARE(maxButton.left(), closeButton.right() + 1);
        QCOMPARE(minButton.left(), maxButton.right() + 1);
        QCOMPARE(label.right(), rect.right() - 37);
        QCOMPARE(label.left(), minButton.right() + 1);
    }
    QCOMPARE(label.top(), 0);
    QCOMPARE(label.height(), expectedHeight);

    const QRect parts[] = { sysMenu, minButton, maxButton, closeButton, label };
    for (int i = 0; i < 5; ++i)
        for (int j = i + 1; j < 5; ++j)
            QVERIFY2(!parts[i].intersects(parts[j]),
                     qPrintable(QStringLiteral("subcontrols %1 and %2 overlap").arg(i).arg(j)));

    // Hit testing follows the same rects.
    const QPoint closeCenter = closeButton.center();
    QCOMPARE(style->hitTestComplexControl(QStyle::CC_TitleBar, &option, closeCenter, fixture->sub),
             QStyle::SC_TitleBarCloseButton);
    QCOMPARE(style->hitTestComplexControl(QStyle::CC_TitleBar, &option, label.center(),
                                          fixture->sub),
             QStyle::SC_TitleBarLabel);
}

void WinUI3MdiTest::mdiTitleBarPainted()
{
    auto fixture = makeMdiFixture();
    fixture->host->show();
    QVERIFY(QTest::qWaitForWindowExposed(fixture->host.get()));
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarButtonIconSize, nullptr, fixture->sub), 16);

    const QStyleOptionTitleBar option = titleBarOption(
            fixture->sub,
            QRect(0, 0, fixture->sub->width(),
                  style->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, fixture->sub)));
    const QRect label = style->subControlRect(QStyle::CC_TitleBar, &option,
                                              QStyle::SC_TitleBarLabel, fixture->sub);
    const QColor headerFill =
            compositeOver(fixture->sub->palette().color(QPalette::Window),
                          WinUI3::Private::cardRefillTone(
                                  fixture->sub->palette(),
                                  WinUI3::Private::paintsDirectlyOnBackdrop(fixture->sub)));

    const QImage image = fixture->sub->grab().toImage();
    const qreal dpr = fixture->sub->devicePixelRatioF();
    QVERIFY(!image.isNull());
    const QPoint sample(qRound((label.right() - 4) * dpr), qRound(16 * dpr));
    QCOMPARE(image.pixelColor(sample), headerFill);
    QVERIFY2(inkPixels(image, label, dpr, headerFill) > 0, "title text painted no ink");
    for (QStyle::SubControl button : { QStyle::SC_TitleBarMinButton, QStyle::SC_TitleBarMaxButton,
                                       QStyle::SC_TitleBarCloseButton }) {
        const QRect slot =
                style->subControlRect(QStyle::CC_TitleBar, &option, button, fixture->sub);
        QVERIFY2(slot.isValid() && !slot.isEmpty(), "title button slot missing");
        QVERIFY2(inkPixels(image, slot, dpr, headerFill) > 0, "title button glyph painted no ink");
    }
    // Untouched content below the header keeps the card frame stroke token.
    const auto t = WinUI3::Private::tokens(fixture->sub->palette());
    QCOMPARE(t.cardStroke, QColor(0, 0, 0, 15));

    // Rounded top corners must reveal the QMdiArea workspace background rather
    // than painting a square autoFillBackground corner behind the header, and
    // the 4 px frame keeps the child widget strictly inside the 8 px bottom
    // corner arcs so the cardStroke border remains visible around them.
    fixture->area->setBackground(QColor(0x11, 0x77, 0x44));
    fixture->sub->move(20, 20);
    QCoreApplication::processEvents();
    const QImage areaImage = fixture->area->viewport()->grab().toImage();
    const QPoint cornerPixel(qRound(fixture->sub->x() * dpr), qRound(fixture->sub->y() * dpr));
    QCOMPARE(areaImage.pixelColor(cornerPixel), QColor(0x11, 0x77, 0x44));
    const QImage subWithBorder = fixture->sub->grab().toImage();
    const QColor expectedBottomArc = compositeOver(t.surface, t.cardStroke);
    int bestBottomArc = 999;
    const int bLeft = 0;
    const int bTop = subWithBorder.height() - qRound(WinUI3::Private::MdiFrameRadius * dpr);
    for (int y = bTop; y < subWithBorder.height(); ++y) {
        for (int x = bLeft; x < qRound(WinUI3::Private::MdiFrameRadius * dpr); ++x) {
            if (x == 0 || y == subWithBorder.height() - 1)
                continue;
            bestBottomArc = qMin(bestBottomArc,
                                 colorDistance(subWithBorder.pixelColor(x, y), expectedBottomArc));
        }
    }
    QVERIFY2(bestBottomArc <= 4,
             qPrintable(QStringLiteral("bottom-left rounded corner lost cardStroke (best %1)")
                                .arg(bestBottomArc)));
}

void WinUI3MdiTest::mdiTitleBarButtonStates()
{
    auto fixture = makeMdiFixture();
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    const auto t = WinUI3::Private::tokens(fixture->sub->palette());
    const QColor headerFill =
            compositeOver(fixture->sub->palette().color(QPalette::Window),
                          WinUI3::Private::cardRefillTone(
                                  fixture->sub->palette(),
                                  WinUI3::Private::paintsDirectlyOnBackdrop(fixture->sub)));

    auto render = [&](QStyle::SubControl active, QStyle::State extra) {
        QStyleOptionTitleBar option = titleBarOption(fixture->sub, QRect(0, 0, 400, 32));
        option.state |= QStyle::State_Active | QStyle::State_Enabled | extra;
        option.activeSubControls = active;
        return renderComplex(style, QStyle::CC_TitleBar, &option, fixture->sub, 1.0);
    };
    const QStyleOptionTitleBar base = titleBarOption(fixture->sub, QRect(0, 0, 400, 32));
    const QRect closeSlot = style->subControlRect(QStyle::CC_TitleBar, &base,
                                                  QStyle::SC_TitleBarCloseButton, fixture->sub);
    const QRect minSlot = style->subControlRect(QStyle::CC_TitleBar, &base,
                                                QStyle::SC_TitleBarMinButton, fixture->sub);
    const QRect label = style->subControlRect(QStyle::CC_TitleBar, &base, QStyle::SC_TitleBarLabel,
                                              fixture->sub);
    QVERIFY(!closeSlot.isEmpty() && !minSlot.isEmpty() && !label.isEmpty());

    const QImage rest = render(QStyle::SC_None, QStyle::State_None);
    QCOMPARE(rest.pixelColor(closeSlot.left() + 1, closeSlot.center().y()), headerFill);
    QCOMPARE(rest.pixelColor(minSlot.left() + 3, minSlot.center().y()), headerFill);

    const QImage closeHover = render(QStyle::SC_TitleBarCloseButton, QStyle::State_MouseOver);
    QCOMPARE(closeHover.pixelColor(closeSlot.left() + 1, closeSlot.center().y()).rgb(),
             t.captionCloseHover.rgb());
    QVERIFY2(inkPixels(closeHover, closeSlot, 1.0, t.captionCloseHover) > 0,
             "close glyph missing on caption red");

    const QImage closePressed = render(QStyle::SC_TitleBarCloseButton, QStyle::State_Sunken);
    QCOMPARE(closePressed.pixelColor(closeSlot.left() + 1, closeSlot.center().y()).rgb(),
             t.captionClosePressed.rgb());
    // The flush close fill follows the square inset header rect; the outer
    // frame corner rounding belongs to PE_FrameWindow (tested below).

    const QImage minHover = render(QStyle::SC_TitleBarMinButton, QStyle::State_MouseOver);
    QCOMPARE(minHover.pixelColor(minSlot.left() + 3, minSlot.center().y()),
             compositeOver(headerFill, t.subtleHover));
    const QImage minPressed = render(QStyle::SC_TitleBarMinButton, QStyle::State_Sunken);
    QCOMPARE(minPressed.pixelColor(minSlot.left() + 3, minSlot.center().y()),
             compositeOver(headerFill, t.subtlePressed));

    // Inactive: the closest label ink lands on the deactivated foreground
    // composited over the header fill (TextFillColorTertiaryBrush).
    QStyleOptionTitleBar inactive = titleBarOption(fixture->sub, QRect(0, 0, 400, 32));
    inactive.state &= ~QStyle::State_Active;
    inactive.state |= QStyle::State_Enabled;
    const QImage inactiveImage =
            renderComplex(style, QStyle::CC_TitleBar, &inactive, fixture->sub, 1.0);
    const QColor expectedInk = compositeOver(headerFill, t.textTertiary);
    int best = 999;
    for (int y = label.top(); y <= label.bottom(); ++y)
        for (int x = label.left(); x <= label.right(); ++x)
            best = qMin(best, colorDistance(inactiveImage.pixelColor(x, y), expectedInk));
    QVERIFY2(best <= 2,
             qPrintable(QStringLiteral("no deactivated ink near %1 (best %2)")
                                .arg(expectedInk.name())
                                .arg(best)));
}

void WinUI3MdiTest::mdiTitleBarFeatureFlags()
{
    auto fixture = makeMdiFixture();
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    const QRect rect(0, 0, 400, 32);
    auto optionFor = [&](Qt::WindowFlags flags, Qt::WindowStates state) {
        QStyleOptionTitleBar option = titleBarOption(fixture->sub, rect);
        option.titleBarFlags = flags;
        option.titleBarState = state;
        return option;
    };
    const auto rectOf = [&](const QStyleOptionTitleBar &option, QStyle::SubControl subControl) {
        return style->subControlRect(QStyle::CC_TitleBar, &option, subControl, fixture->sub);
    };

    // No min/max hints: only the close slot remains, label reaches it.
    const QStyleOptionTitleBar minimal =
            optionFor(Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint, {});
    QVERIFY(rectOf(minimal, QStyle::SC_TitleBarMinButton).isEmpty());
    QVERIFY(rectOf(minimal, QStyle::SC_TitleBarMaxButton).isEmpty());
    QCOMPARE(rectOf(minimal, QStyle::SC_TitleBarCloseButton).right(), rect.right());
    QCOMPARE(rectOf(minimal, QStyle::SC_TitleBarLabel).right(),
             rectOf(minimal, QStyle::SC_TitleBarCloseButton).left() - 1);

    // CustomizeWindowHint without WindowSystemMenuHint keeps the close button
    // (the flag that asks for it), so the header never loses its exit.
    const QStyleOptionTitleBar custom = optionFor(
            Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint, {});
    QCOMPARE(rectOf(custom, QStyle::SC_TitleBarCloseButton).right(), rect.right());

    // Minimized + shade hint: unshade and normal replace min/max.
    const QStyleOptionTitleBar minimized =
            optionFor(mdiFlags | Qt::WindowShadeButtonHint, Qt::WindowMinimized);
    QVERIFY(rectOf(minimized, QStyle::SC_TitleBarMinButton).isEmpty());
    QVERIFY(!rectOf(minimized, QStyle::SC_TitleBarNormalButton).isEmpty());
    QVERIFY(!rectOf(minimized, QStyle::SC_TitleBarUnshadeButton).isEmpty());
    QVERIFY(rectOf(minimized, QStyle::SC_TitleBarShadeButton).isEmpty());

    // Maximized: normal replaces max.
    const QStyleOptionTitleBar maximized = optionFor(mdiFlags, Qt::WindowMaximized);
    QVERIFY(rectOf(maximized, QStyle::SC_TitleBarMaxButton).isEmpty());
    QVERIFY(!rectOf(maximized, QStyle::SC_TitleBarNormalButton).isEmpty());
    QVERIFY(!rectOf(maximized, QStyle::SC_TitleBarMinButton).isEmpty());

    // Context-help joins the trailing stack at its left end.
    const QStyleOptionTitleBar help = optionFor(mdiFlags | Qt::WindowContextHelpButtonHint, {});
    QVERIFY(!rectOf(help, QStyle::SC_TitleBarContextHelpButton).isEmpty());
    QCOMPARE(rectOf(help, QStyle::SC_TitleBarLabel).right(),
             rectOf(help, QStyle::SC_TitleBarContextHelpButton).left() - 1);
}

void WinUI3MdiTest::mdiFrameWindowPainted()
{
    auto fixture = makeMdiFixture();
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    const auto t = WinUI3::Private::tokens(fixture->sub->palette());
    QCOMPARE(WinUI3::Private::MdiFrameRadius, 8.0);

    QImage image(400, 200, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::red);
    QStyleOptionFrame option;
    option.initFrom(fixture->sub);
    option.rect = QRect(0, 0, 400, 200);
    option.lineWidth = 1;
    QPainter painter(&image);
    style->drawPrimitive(QStyle::PE_FrameWindow, &option, &painter, fixture->sub);
    painter.end();
    // Card surface + rounded outline around the subwindow; the extreme corners
    // stay untouched so the host background shows cleanly behind the radius.
    QCOMPARE(image.pixelColor(200, 100), t.surface);
    QCOMPARE(image.pixelColor(399, 0).rgb(), QColor(Qt::red).rgb());
    QCOMPARE(image.pixelColor(0, 0).rgb(), QColor(Qt::red).rgb());
    QCOMPARE(image.pixelColor(0, 199).rgb(), QColor(Qt::red).rgb());
    QCOMPARE(image.pixelColor(399, 199).rgb(), QColor(Qt::red).rgb());

    // Opaque child widget (like Designer's FormWindow) sits inside the 4 px
    // frame margin, so the bottom-left 8 px corner keeps the smooth antialiased
    // frame arc without being covered or stair-stepped by a 1-bit mask.
    auto *opaqueChild = new SolidPage(QColor(0x22, 0x44, 0x88), QStringLiteral("Opaque"));
    opaqueChild->setAutoFillBackground(true);
    fixture->sub->setWidget(opaqueChild);
    fixture->host->show();
    QVERIFY(QTest::qWaitForWindowExposed(fixture->host.get()));
    const qreal dpr = fixture->sub->devicePixelRatioF();
    const QImage subImage = fixture->sub->grab().toImage();
    QVERIFY(fixture->sub->mask().isEmpty());
    QCOMPARE(subImage.pixelColor(qRound(10 * dpr), qRound(50 * dpr)).rgb(),
             QColor(0x22, 0x44, 0x88).rgb());
    const QColor expectedBottomArc = compositeOver(t.surface, t.cardStroke);
    int bestBottomArc = 999;
    const int radiusPx = qRound(WinUI3::Private::MdiFrameRadius * dpr);
    for (int y = subImage.height() - radiusPx; y < subImage.height(); ++y) {
        for (int x = 0; x < radiusPx; ++x) {
            if (x == 0 || y == subImage.height() - 1)
                continue;
            bestBottomArc = qMin(bestBottomArc,
                                 colorDistance(subImage.pixelColor(x, y), expectedBottomArc));
        }
    }
    QVERIFY2(bestBottomArc <= 4,
             qPrintable(QStringLiteral("opaque child clipped bottom-left cardStroke (best %1)")
                                .arg(bestBottomArc)));
}

void WinUI3MdiTest::mdiBackdropVeilAndClear()
{
    auto fixture = makeMdiFixture();
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    fixture->host->setProperty("_winui_backdrop", 1);
    fixture->host->setProperty("_winui_backdrop_effective", 2);
    fixture->host->show();
    QVERIFY(QTest::qWaitForWindowExposed(fixture->host.get()));
    QVERIFY(WinUI3::Private::paintsDirectlyOnBackdrop(fixture->sub));

    const auto t = WinUI3::Private::tokens(fixture->sub->palette());
    const QColor expectedHeader = WinUI3::Private::cardRefillTone(fixture->sub->palette(), true);
    const QColor expectedFrame = WinUI3::Private::veiledCard(t.surface, true);

    // Paint CC_TitleBar over stale red pixels: the top-only rounded shape
    // (including the bottom 8x8 wedges above the divider) must Source-clear
    // and refill with the veiled card tone without leaving red behind or
    // touching the extreme top corners.
    const QRect titleRect(0, 0, 400, 32);
    QStyleOptionTitleBar titleOption = titleBarOption(fixture->sub, titleRect);
    titleOption.state |= QStyle::State_Active | QStyle::State_Enabled;
    QImage headerImage(titleRect.size(), QImage::Format_ARGB32_Premultiplied);
    headerImage.fill(Qt::red);
    {
        QPainter painter(&headerImage);
        style->drawComplexControl(QStyle::CC_TitleBar, &titleOption, &painter, fixture->sub);
    }
    QCOMPARE(headerImage.pixelColor(0, 0).rgb(), QColor(Qt::red).rgb());
    QCOMPARE(headerImage.pixelColor(399, 0).rgb(), QColor(Qt::red).rgb());
    // (Row 30/31 is the divider stroke, so sample clear of it.)
    QCOMPARE(headerImage.pixelColor(3, 20).rgb(), expectedHeader.rgb());
    QCOMPARE(headerImage.pixelColor(396, 20).rgb(), expectedHeader.rgb());
    QCOMPARE(headerImage.pixelColor(4, 28).rgb(), expectedHeader.rgb());
    QCOMPARE(headerImage.pixelColor(395, 28).rgb(), expectedHeader.rgb());
    QCOMPARE(headerImage.pixelColor(200, 16).rgb(), expectedHeader.rgb());
    QVERIFY(headerImage.pixelColor(200, 16).alpha() < 255);

    // Paint PE_FrameWindow over stale red pixels: it must Source-clear and
    // veil the frame surface while keeping the 8 px extreme corners untouched.
    QStyleOptionFrame frameOption;
    frameOption.initFrom(fixture->sub);
    frameOption.rect = QRect(0, 0, 400, 200);
    frameOption.lineWidth = 1;
    QImage frameImage(frameOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
    frameImage.fill(Qt::red);
    {
        QPainter painter(&frameImage);
        style->drawPrimitive(QStyle::PE_FrameWindow, &frameOption, &painter, fixture->sub);
    }
    QCOMPARE(frameImage.pixelColor(0, 0).rgb(), QColor(Qt::red).rgb());
    QCOMPARE(frameImage.pixelColor(399, 199).rgb(), QColor(Qt::red).rgb());
    // Premultiplied storage rounds one step per channel, so allow 3/255.
    QVERIFY2(colorDistance(frameImage.pixelColor(200, 100), expectedFrame) <= 4,
             qPrintable(QStringLiteral("frame veil %1 != %2")
                                .arg(frameImage.pixelColor(200, 100).name(QColor::HexArgb),
                                     expectedFrame.name(QColor::HexArgb))));
    QVERIFY(frameImage.pixelColor(200, 100).alpha() < 255);
}

void WinUI3MdiTest::mdiMaximizedControlsInMenuBar()
{
    auto fixture = makeMdiFixture();
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QMenuBar *menuBar = fixture->host->menuBar();
    menuBar->addMenu(QStringLiteral("&File"));
    fixture->host->show();
    QVERIFY(QTest::qWaitForWindowExposed(fixture->host.get()));

    fixture->sub->showMaximized();
    QCoreApplication::processEvents();
    QVERIFY(fixture->sub->isMaximized());

    QWidget *controls = menuBar->cornerWidget(Qt::TopRightCorner);
    QVERIFY2(controls, "maximized QMdiSubWindow did not install CC_MdiControls in menuBar");
    QTRY_VERIFY(controls->isVisible());
    QVERIFY(controls->width() > 0 && controls->height() >= 32);

    QStyleOptionComplex opt;
    opt.initFrom(controls);
    opt.rect = controls->rect();
    opt.subControls =
            QStyle::SC_MdiMinButton | QStyle::SC_MdiNormalButton | QStyle::SC_MdiCloseButton;
    const QRect minRect =
            style->subControlRect(QStyle::CC_MdiControls, &opt, QStyle::SC_MdiMinButton, controls);
    const QRect normalRect = style->subControlRect(QStyle::CC_MdiControls, &opt,
                                                   QStyle::SC_MdiNormalButton, controls);
    const QRect closeRect = style->subControlRect(QStyle::CC_MdiControls, &opt,
                                                  QStyle::SC_MdiCloseButton, controls);
    QVERIFY(!minRect.isEmpty() && !normalRect.isEmpty() && !closeRect.isEmpty());
    QCOMPARE(closeRect.right(), opt.rect.right());
    QCOMPARE(normalRect.right(), closeRect.left() - 1);
    QCOMPARE(minRect.right(), normalRect.left() - 1);
    QCOMPARE(style->hitTestComplexControl(QStyle::CC_MdiControls, &opt, closeRect.center(),
                                          controls),
             QStyle::SC_MdiCloseButton);

    // Real pointer hover over the menu-bar close slot must paint caption red.
    const auto t = WinUI3::Private::tokens(controls->palette());
    QTest::mouseMove(controls, closeRect.center());
    QCoreApplication::processEvents();
    const qreal dpr = controls->devicePixelRatioF();
    const QImage hoverGrab = controls->grab().toImage();
    QCOMPARE(hoverGrab
                     .pixelColor(qRound((closeRect.left() + 1) * dpr),
                                 qRound(closeRect.center().y() * dpr))
                     .rgb(),
             t.captionCloseHover.rgb());

    // Clicking Restore returns the subwindow to normal and removes the corner controls.
    QTest::mouseClick(controls, Qt::LeftButton, Qt::NoModifier, normalRect.center());
    QCoreApplication::processEvents();
    QVERIFY(!fixture->sub->isMaximized());
}

void WinUI3MdiTest::mdiTitleBarInteraction()
{
    auto fixture = makeMdiFixture();
    fixture->host->show();
    QVERIFY(QTest::qWaitForWindowExposed(fixture->host.get()));
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QMdiSubWindow *sub = fixture->sub;
    const QStyleOptionTitleBar option = titleBarOption(
            sub,
            QRect(0, 0, sub->width(), style->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, sub)));
    const auto centerOf = [&](QStyle::SubControl subControl) {
        return style->subControlRect(QStyle::CC_TitleBar, &option, subControl, sub).center();
    };
    auto clickButton = [&](QStyle::SubControl subControl) {
        const QPoint center = centerOf(subControl);
        QTest::mouseMove(sub, center);
        QTest::mouseClick(sub, Qt::LeftButton, Qt::NoModifier, center);
        QCoreApplication::processEvents();
    };

    clickButton(QStyle::SC_TitleBarMinButton);
    QVERIFY2(sub->isMinimized(), "minimize button did not minimize");
    sub->showNormal();
    QCoreApplication::processEvents();

    clickButton(QStyle::SC_TitleBarMaxButton);
    QVERIFY2(sub->isMaximized(), "maximize button did not maximize");
    sub->showNormal();
    QCoreApplication::processEvents();

    const QPoint labelCenter = centerOf(QStyle::SC_TitleBarLabel);
    const QPoint before = sub->pos();
    QTest::mouseMove(sub, labelCenter);
    QTest::mousePress(sub, Qt::LeftButton, Qt::NoModifier, labelCenter);
    QTest::mouseMove(sub, labelCenter + QPoint(40, 25));
    QTest::mouseRelease(sub, Qt::LeftButton, Qt::NoModifier, labelCenter + QPoint(40, 25));
    QCoreApplication::processEvents();
    QVERIFY2(sub->pos().x() > before.x() + 5 && sub->pos().y() > before.y() + 3,
             qPrintable(QStringLiteral("title drag did not move subwindow: %1 -> %2")
                                .arg(before.x(), sub->pos().x())
                                .arg(before.y(), sub->pos().y())));

    QTest::mouseMove(sub, labelCenter + QPoint(40, 0));
    QTest::mouseDClick(sub, Qt::LeftButton, Qt::NoModifier, labelCenter + QPoint(40, 0));
    QCoreApplication::processEvents();
    QVERIFY2(sub->isMaximized(), "title double-click did not maximize");
    sub->showNormal();
    QCoreApplication::processEvents();

    QPointer<QMdiSubWindow> guard(sub);
    // Real hover: moving over the close button must paint the caption red
    // (Qt only reports it with SH_TitleBar_AutoRaise on).
    {
        const QRect closeSlot = style->subControlRect(QStyle::CC_TitleBar, &option,
                                                      QStyle::SC_TitleBarCloseButton, sub);
        QTest::mouseMove(sub, closeSlot.center());
        QCoreApplication::processEvents();
        const auto t = WinUI3::Private::tokens(sub->palette());
        const QImage hoverGrab = sub->grab().toImage();
        const qreal dpr = sub->devicePixelRatioF();
        QCOMPARE(hoverGrab
                         .pixelColor(qRound((closeSlot.left() + 1) * dpr),
                                     qRound(closeSlot.center().y() * dpr))
                         .rgb(),
                 t.captionCloseHover.rgb());
    }
    clickButton(QStyle::SC_TitleBarCloseButton);
    QVERIFY2(guard.isNull() || !guard->isVisible(), "close button did not close the subwindow");
}

void WinUI3MdiTest::mdiLargeFontTitleBar()
{
    auto fixture = makeMdiFixture();
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QFont font = fixture->sub->font();
    font.setPixelSize(40);
    font.setWeight(QFont::DemiBold);
    fixture->sub->setFont(font);
    const int expected = qMax(WinUI3::Private::MdiTitleHeight, QFontMetrics(font).height() + 12);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, fixture->sub), expected);

    QStyleOptionTitleBar option = titleBarOption(fixture->sub, QRect(0, 0, 400, expected));
    const QRect closeSlot = style->subControlRect(QStyle::CC_TitleBar, &option,
                                                  QStyle::SC_TitleBarCloseButton, fixture->sub);
    QCOMPARE(closeSlot.height(), expected);
    QCOMPARE(closeSlot.width(), WinUI3::Private::MdiCloseButtonWidth);
    const QRect label = style->subControlRect(QStyle::CC_TitleBar, &option,
                                              QStyle::SC_TitleBarLabel, fixture->sub);
    QVERIFY(!label.intersects(closeSlot));
    QCOMPARE(label.height(), expected);

    style->setDensityMode(WinUI3::DensityMode::Compact);
    const int expectedCompact =
            qMax(WinUI3::Private::MdiCompactTitleHeight, QFontMetrics(font).height() + 4);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, fixture->sub), expectedCompact);
}

QTEST_MAIN(WinUI3MdiTest)
#include "tst_winui3mdi.moc"
