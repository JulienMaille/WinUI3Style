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

    // Compact follows the dock-title rule (32/24): slots shrink with the
    // header, glyphs stay 16 px, close stays flush full-height.
    const int expectedHeight =
            compact ? WinUI3::Private::MdiCompactTitleHeight : WinUI3::Private::MdiTitleHeight;
    const int buttonSize = expectedHeight - 4;
    const int closeWidth = qMin(WinUI3::Private::MdiTitleButtonExtent, expectedHeight);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, fixture->sub), expectedHeight);
    QCOMPARE(WinUI3::Private::MdiTitleHeight, 32);
    QCOMPARE(WinUI3::Private::MdiCompactTitleHeight, 24);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarButtonSize, nullptr, fixture->sub), 32);
    QCOMPARE(style->pixelMetric(QStyle::PM_TitleBarButtonIconSize, nullptr, fixture->sub), 16);
    QCOMPARE(style->pixelMetric(QStyle::PM_MdiSubWindowFrameWidth, nullptr, fixture->sub), 1);
    QCOMPARE(style->styleHint(QStyle::SH_TitleBar_NoBorder, nullptr, fixture->sub), 1);
    QCOMPARE(style->styleHint(QStyle::SH_TitleBar_AutoRaise, nullptr, fixture->sub), 1);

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
    QCOMPARE(sysMenu.size(), QSize(buttonSize, buttonSize));
    QCOMPARE(minButton.size(), QSize(buttonSize, buttonSize));
    QCOMPARE(maxButton.size(), QSize(buttonSize, buttonSize));
    QCOMPARE(closeButton.size(), QSize(closeWidth, expectedHeight));
    QVERIFY(!rectOf(QStyle::SC_TitleBarNormalButton).isValid()
            || rectOf(QStyle::SC_TitleBarNormalButton).isEmpty());
    QVERIFY(!rectOf(QStyle::SC_TitleBarShadeButton).isValid()
            || rectOf(QStyle::SC_TitleBarShadeButton).isEmpty());
    QVERIFY(!rectOf(QStyle::SC_TitleBarUnshadeButton).isValid()
            || rectOf(QStyle::SC_TitleBarUnshadeButton).isEmpty());
    QVERIFY(!rectOf(QStyle::SC_TitleBarContextHelpButton).isValid()
            || rectOf(QStyle::SC_TitleBarContextHelpButton).isEmpty());

    // Trailing stack is flush to the trailing edge, in Min/Max/Close order;
    // the sysmenu slot leads. RTL mirrors the whole row.
    if (!rtl) {
        QCOMPARE(sysMenu.left(), rect.left() + 2);
        QCOMPARE(sysMenu.top(), rect.top() + 2);
        QCOMPARE(closeButton.right(), rect.right());
        QCOMPARE(maxButton.right(), closeButton.left() - 3);
        QCOMPARE(minButton.right(), maxButton.left() - 3);
        QCOMPARE(label.left(), buttonSize + 4);
        QCOMPARE(label.right(), minButton.left() - 1);
    } else {
        QCOMPARE(sysMenu.right(), rect.right() - 2);
        QCOMPARE(closeButton.left(), rect.left());
        QCOMPARE(maxButton.left(), closeButton.right() + 3);
        QCOMPARE(minButton.left(), maxButton.right() + 3);
        QCOMPARE(label.right(), rect.right() - (buttonSize + 4));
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

    const QStyleOptionTitleBar option =
            titleBarOption(fixture->sub, QRect(0, 0, fixture->sub->width(), 32));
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
    {
        QImage glyphs(64, 32, QImage::Format_ARGB32_Premultiplied);
        glyphs.fill(Qt::white);
        QPainter gp(&glyphs);
        WinUI3::icon(WinUI3::Icon::ChevronUp, QColor(Qt::black))
                .paint(&gp, QRect(8, 8, 16, 16), Qt::AlignCenter);
        WinUI3::icon(WinUI3::Icon::ChevronDown, QColor(Qt::black))
                .paint(&gp, QRect(40, 8, 16, 16), Qt::AlignCenter);
        glyphs.save(QStringLiteral("C:/Users/julie/AppData/Local/Temp/opencode/chevrons.png"));
    }
    QCOMPARE(closeHover.pixelColor(closeSlot.left() + 1, closeSlot.center().y()).rgb(),
             t.captionCloseHover.rgb());
    QVERIFY2(inkPixels(closeHover, closeSlot, 1.0, t.captionCloseHover) > 0,
             "close glyph missing on caption red");

    const QImage closePressed = render(QStyle::SC_TitleBarCloseButton, QStyle::State_Sunken);
    QCOMPARE(closePressed.pixelColor(closeSlot.left() + 1, closeSlot.center().y()).rgb(),
             t.captionClosePressed.rgb());
    // The flush close fill follows the 8 px window-frame corner: the extreme
    // corner pixel stays unpainted, the arc interior is caption red.
    QVERIFY(closeHover.pixelColor(399, 0).rgb() != t.captionCloseHover.rgb());
    QCOMPARE(closeHover.pixelColor(399, 8).rgb(), t.captionCloseHover.rgb());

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

void WinUI3MdiTest::mdiTitleBarInteraction()
{
    auto fixture = makeMdiFixture();
    fixture->host->show();
    QVERIFY(QTest::qWaitForWindowExposed(fixture->host.get()));
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QMdiSubWindow *sub = fixture->sub;
    const QStyleOptionTitleBar option = titleBarOption(sub, QRect(0, 0, sub->width(), 32));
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
    QCOMPARE(closeSlot.width(), 32);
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
